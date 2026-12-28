/* Swift lines in Aether's words.
 *
 * A hurried model with Swift habits (a model tester's Swift series, round
 * 1362, 2026-12-10) writes `import Foundation`, `struct Team { let name:
 * String; var played = 0; ...; var points: Int { won * 3 + drawn } }` over
 * several lines, `var table: [String: Team] = [:]`, an optional tuple (`var
 * best: (home: String, hg: Int)? = nil`), `func record(_ name: String, _ gf:
 * Int)`, `table[name] ?? Team(name: name)`, `switch (a, b) { case _ where a >
 * b: ... default: ... }`, `line.split(separator: ",").map {
 * $0.trimmingCharacters(in: .whitespaces) }`, `guard c1, c2 else { skipped +=
 * 1; continue }`, `.compactMap { Int($0) }`, `(0...20).contains(x)`,
 * `table.keys.sorted()`, `table[name]!`, `print("\(a): \(b)")` with
 * `String(format: "%.2f", x)`, a sort by a closure that compares fields and
 * computed values, `xs.map { $0.name }.joined(separator: ", ")` and `if let b
 * = best { ... }`. The build said only that `import` is not Aether. When the
 * program is plainly Swift, every Swift line this file can tell and the lines
 * Aether does without are told in Aether (the error line and up to eight more
 * from the top until round 1414): an optional is a value and a `Bool` that says it is
 * there, a computed property is a function, a closure is the loop it stands
 * for, and a sort by a closure is a sort by fields (with a row type when a key
 * is computed).
 *
 * aetherSwiftLineHint(line) gives that hint, or NULL when the program is not
 * Swift or the line is not one this file can tell. AETHER_SWIFT_DEBUG=1 prints
 * the module's reading of each line to stderr, for its tests. */

#include "aether/swift_hints.h"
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

/* the program is Kotlin, read in Swift's words (the Kotlin section below) */
static PSCAL_THREAD_LOCAL bool g_kt;

/* ---- text ---- */

typedef struct {
    char *s;
    size_t n, u;
    bool ok;
} SBuf;

static void binit(SBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = n > 0;
    if (n) s[0] = '\0';
}

static void bputn(SBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(SBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bputf(SBuf *b, const char *fmt, ...) {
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


/* past the closing quote of a Swift string whose opening quote is q (a
 * `\(...)` in it may hold strings of its own), or NULL */
static const char *swStrEnd(const char *q, const char *b) {
    if (pscalStackLow()) return NULL;
    for (const char *c = q + 1; c < b; c++) {
        if (*c == '\n') return NULL;
        if (*c == '\\' && c + 1 < b) {
            if (c[1] == '(') {
                int d = 0;
                const char *e = c + 1;
                for (; e < b; e++) {
                    if (*e == '"') {
                        const char *se = swStrEnd(e, b);
                        if (!se) return NULL;
                        e = se - 1;
                        continue;
                    }
                    if (*e == '(') d++;
                    else if (*e == ')' && --d == 0) break;
                }
                if (e >= b) return NULL;
                c = e;
                continue;
            }
            c++;
            continue;
        }
        if (*c == '"') return c + 1;
    }
    return NULL;
}

/* ---- tokens ---- */

enum { SW_K_ID, SW_K_NUM, SW_K_STR, SW_K_OP, SW_K_END };

typedef struct {
    int k;
    const char *a, *b; /* the text; for a string, its contents */
    bool real;
    bool nl; /* the first token on its line */
} STok;

#define SMAXT 1500
static PSCAL_THREAD_LOCAL STok g_t[SMAXT + 1];
static PSCAL_THREAD_LOCAL int g_nt, g_p, g_lim, g_end;

/* tokens of a..b after those there are */
static bool lexCore(const char *a, const char *b) {
    const char *c = a;
    bool nl = true;
    while (c < b) {
        if (*c == '\n') {
            nl = true;
            c++;
            continue;
        }
        if (isspace((unsigned char)*c)) {
            c++;
            continue;
        }
        if (c + 1 < b && c[0] == '/' && c[1] == '/') {
            while (c < b && *c != '\n') c++;
            continue;
        }
        if (c + 1 < b && c[0] == '/' && c[1] == '*') {
            const char *e = c + 2;
            while (e + 1 < b && !(e[0] == '*' && e[1] == '/')) e++;
            if (e + 1 >= b) return false;
            c = e + 2;
            continue;
        }
        if (g_nt >= SMAXT) return false;
        STok *t = &g_t[g_nt];
        memset(t, 0, sizeof(*t));
        t->nl = nl;
        nl = false;
        if (*c == '"') {
            if (c + 2 < b && c[1] == '"' && c[2] == '"') return false;
            const char *e = swStrEnd(c, b);
            if (!e) return false;
            t->k = SW_K_STR;
            t->a = c + 1;
            t->b = e - 1;
            c = e;
            g_nt++;
            continue;
        }
        if (identStart(*c) || (*c == '$' && c + 1 < b && isdigit((unsigned char)c[1]))) {
            const char *s = c++;
            while (c < b && wordCh(*c)) c++;
            t->k = SW_K_ID;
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
                while (c < b && (isdigit((unsigned char)*c) || *c == '_')) c++;
            }
            if (c + 1 < b && (*c == 'e' || *c == 'E') &&
                (isdigit((unsigned char)c[1]) || ((c[1] == '-' || c[1] == '+') && c + 2 < b && isdigit((unsigned char)c[2])))) {
                t->real = true;
                c += 2;
                while (c < b && isdigit((unsigned char)*c)) c++;
            }
            t->k = SW_K_NUM;
            t->a = s;
            t->b = c;
            g_nt++;
            continue;
        }
        static const char *const ops[] = { "...", "..<", "..", "->", "==", "!=", "<=", ">=", "&&", "||", "??",
                                           "+=",  "-=",  "*=", "/=", "%=", NULL };
        int len = 1;
        for (int i = 0; ops[i]; i++)
            if (startsWith(c, b, ops[i])) {
                len = (int)strlen(ops[i]);
                break;
            }
        t->k = SW_K_OP;
        t->a = c;
        t->b = c + len;
        c += len;
        g_nt++;
    }
    g_t[g_nt].k = SW_K_END;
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
    return i >= 0 && i < g_end && (g_t[i].k == SW_K_ID || g_t[i].k == SW_K_OP) && spanIs(g_t[i].a, g_t[i].b, w);
}
static bool at(const char *w) { return g_p < g_lim && tIs(g_p, w); }
static bool atEnd(void) { return g_p >= g_lim; }
static void tokText(int i, char *o, size_t n) { snprintf(o, n, "%.*s", (int)(g_t[i].b - g_t[i].a), g_t[i].a); }

static bool isOpen(int k) { return g_t[k].k == SW_K_OP && g_t[k].b - g_t[k].a == 1 && strchr("([{", *g_t[k].a); }
static bool isClose(int k) { return g_t[k].k == SW_K_OP && g_t[k].b - g_t[k].a == 1 && strchr(")]}", *g_t[k].a); }

/* the token that closes the bracket at i, or -1 */
static int closeOf(int i) {
    int d = 0;
    for (int k = i; k < g_end; k++) {
        if (isOpen(k)) d++;
        else if (isClose(k)) {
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
        if (d == 0 && tIs(k, w)) return k;
        if (isOpen(k)) d++;
        else if (isClose(k)) d--;
    }
    return -1;
}

/* the next statement's end from i to e: a `;` or a new line at depth 0 */
static int stmtEnd(int i, int e) {
    int d = 0;
    for (int k = i; k < e; k++) {
        /* a chain goes on at a line that begins with `.` (Kotlin's, round 1394, and Swift's) */
        if (k > i && d == 0 && g_t[k].nl && !tIs(k, ".")) return k;
        if (d == 0 && tIs(k, ";")) return k;
        if (isOpen(k)) d++;
        else if (isClose(k)) d--;
    }
    return e;
}

static const char *const kKeywords[] = { "let", "var", "if", "else", "for", "in", "while", "func", "return", "guard",
                                         "switch", "case", "default", "struct", "class", "import", "true", "false",
                                         "nil", "break", "continue", "where", "repeat", "do", "try", "catch",
                                         "throw", "self", "init", "enum", NULL };

static bool isKeyword(int i) {
    if (i < 0 || i >= g_end || g_t[i].k != SW_K_ID) return false;
    for (int k = 0; kKeywords[k]; k++)
        if (spanIs(g_t[i].a, g_t[i].b, kKeywords[k])) return true;
    return false;
}

/* ---- the program's plan ---- */

#define SMAXL 800
#define SXL 1500

enum { SW_L_BLANK, SW_L_CMT, SW_L_CODE };
enum { SW_R_SAME, SW_R_OK, SW_R_DEL, SW_R_FAIL };

enum {
    SW_F_IMPORT = 1u << 0, SW_F_BLOCK = 1u << 1, SW_F_DECL = 1u << 2, SW_F_TYPE = 1u << 3, SW_F_MAP = 1u << 4,
    SW_F_LIST = 1u << 5, SW_F_OPT = 1u << 6, SW_F_PRINT = 1u << 7, SW_F_SWITCH = 1u << 8, SW_F_PARSE = 1u << 9,
    SW_F_FUN = 1u << 10, SW_F_METHOD = 1u << 11, SW_F_SORT = 1u << 12, SW_F_SORTKEY = 1u << 13, SW_F_FMT = 1u << 14,
    SW_F_CONV = 1u << 15, SW_F_GUARD = 1u << 16, SW_F_CLOSURE = 1u << 17, SW_F_PROP = 1u << 18, SW_F_RANGE = 1u << 19,
    SW_F_STMT = 1u << 20, SW_F_ENUM = 1u << 21, SW_F_GROUP = 1u << 22
};

typedef struct {
    char name[48];
    char ty[64];
    int line, end;
    char has[48];   /* an optional: the `Bool` that says it is there */
    char alias[48]; /* `$0`: the loop's name for it */
} SVar;

typedef struct {
    char name[48];
    int nf;
    char fn[16][32];
    char ft[16][64];
    char fd[16][48]; /* a default that is not zero */
    int nc; /* computed properties, told as functions */
    char cn[6][32];
    char ct[6][64];
    char cf[6][32]; /* the function's name */
    bool cext[6];   /* from an `extension`: kept when the struct is read again */
} STy;

typedef struct {
    char name[48];
    int np;
    char pn[8][32];
    char pt[8][64];
    char ret[64];
    bool opt; /* it gives `T?`: in Aether a pair, `(T, Bool)` */
    int line, end;
    char owner[48]; /* a method's type */
    char tdecl[400]; /* `-> (lo: Double, hi: Double)`: the record type it gives, declared before it */
} SFn;

typedef struct {
    const char *ls, *le; /* the line */
    const char *a, *b;   /* its code, trimmed, without a comment */
    int ind, kind, res;
    int spanEnd;  /* the last line of the statement it starts */
    int inSpan;   /* the line whose statement holds it */
    bool opener;  /* it opens a block */
    int blockEnd; /* an opener's `}` line */
    int parent;   /* the opener whose block holds it */
    bool aeth;
    bool tyBlk;        /* a struct or class whose block holds methods: a type with its fields and methods inside */
    bool extBlk;       /* `extension Student {`: its computed properties are functions of the record */
    char tyName[48];
    unsigned forms;
    char xl[SXL];
    char why[200];
} SLine;

/* an enum: its cases are texts, its static functions top-level functions */
typedef struct {
    char name[48];
    int nc;
    char cn[24][32];
    char cr[24][48]; /* the case's text, quoted */
    int nfn;
    char fs[6][32]; /* the Swift name */
    char fa[6][48]; /* the Aether function */
    int line;
} SEnum;

typedef struct {
    const char *src;
    int n;
    SLine *L;
    SVar v[600];
    int nv;
    STy ty[24];
    int nty;
    SFn f[32];
    int nf;
    SEnum en[8];
    int nen;
    int line, curFn;
    char pre[1500];     /* statements that go before the line's own */
    char declName[48];  /* a declaration's name, for the loop that builds its value */
    char built[48];     /* the list the last closure step built */
    char selfTy[48];    /* a computed property's type and its parameter */
    char selfVar[48];
    unsigned forms;
} SCx;

static PSCAL_THREAD_LOCAL SCx g_scx;
static PSCAL_THREAD_LOCAL char g_swHint[9000];
static PSCAL_THREAD_LOCAL const char *g_swLastSrc;
static PSCAL_THREAD_LOCAL size_t g_swLastLen;
static PSCAL_THREAD_LOCAL int g_swLastLine;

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
    if (!isMap(t) || k < 11) {
        o[0] = '\0';
        return;
    }
    snprintf(o, n, "%.*s", (int)(k - 11), t + 10);
}

static bool isNum(const char *t) { return !strcmp(t, "Int") || !strcmp(t, "Real"); }

static STy *findTy(SCx *cx, const char *nm) {
    for (int i = 0; i < cx->nty; i++)
        if (!strcmp(cx->ty[i].name, nm)) return &cx->ty[i];
    return NULL;
}

static const char *fieldTy(STy *t, const char *f) {
    for (int i = 0; i < t->nf; i++)
        if (!strcmp(t->fn[i], f)) return t->ft[i];
    return NULL;
}

static SFn *findFn(SCx *cx, const char *nm) {
    for (int i = 0; i < cx->nf; i++)
        if (!strcmp(cx->f[i].name, nm)) return &cx->f[i];
    return NULL;
}

static SFn *findMethod(SCx *cx, const char *ty, const char *nm) {
    for (int i = 0; i < cx->nf; i++)
        if (!strcmp(cx->f[i].owner, ty) && !strcmp(cx->f[i].name, nm)) return &cx->f[i];
    return NULL;
}

static SEnum *findEnum(SCx *cx, const char *nm) {
    for (int i = 0; i < cx->nen; i++)
        if (!strcmp(cx->en[i].name, nm)) return &cx->en[i];
    return NULL;
}

/* `.a`: the case's text, from the enum that has it */
static const char *enumCase(SCx *cx, SEnum *only, const char *c) {
    for (int i = 0; i < cx->nen; i++) {
        SEnum *E = &cx->en[i];
        if (only && E != only) continue;
        for (int k = 0; k < E->nc; k++)
            if (!strcmp(E->cn[k], c)) return E->cr[k];
    }
    return NULL;
}

/* a Swift type in Aether's words: `String` is `Text`, `[Int]` is `Int[]`,
 * `[String: T]` is `Map[Text, T]` */
static bool swType(SCx *cx, const char *a, const char *b, char *o, size_t n) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (a >= b) return false;
    static const struct {
        const char *f, *t;
    } base[] = { { "Int", "Int" },       { "Int64", "Int" },     { "Int32", "Int" },   { "UInt", "Int" },
                 { "Double", "Real" },   { "Float", "Real" },    { "CGFloat", "Real" }, { "String", "Text" },
                 { "Substring", "Text" }, { "Character", "Text" }, { "Bool", "Bool" },  { "Text", "Text" },
                 { "Real", "Real" } };
    for (size_t i = 0; i < sizeof(base) / sizeof(base[0]); i++)
        if (spanIs(a, b, base[i].f)) {
            snprintf(o, n, "%s", base[i].t);
            return true;
        }
    char e[64], v[64];
    if (*a == '[' && b[-1] == ']') {
        const char *ia = a + 1, *ib = b - 1;
        int d = 0;
        const char *col = NULL;
        for (const char *c = ia; c < ib; c++) {
            if (*c == '[' || *c == '(') d++;
            else if (*c == ']' || *c == ')') d--;
            else if (*c == ':' && d == 0 && !col) col = c;
        }
        if (col) {
            if (!swType(cx, ia, col, e, sizeof(e)) || strcmp(e, "Text") || !swType(cx, col + 1, ib, v, sizeof(v)))
                return false;
            snprintf(o, n, "Map[Text, %s]", v);
            return true;
        }
        if (!swType(cx, ia, ib, e, sizeof(e)) || isMap(e)) return false;
        snprintf(o, n, "%s[]", e);
        return true;
    }
    const char *lt = memchr(a, '<', (size_t)(b - a));
    if (lt && b[-1] == '>') {
        const char *ia = lt + 1, *ib = b - 1;
        if (spanIs(a, lt, "Array") || spanIs(a, lt, "Set")) {
            /* a `Set<String>` is a list that holds each text once: `insert` adds it when it is not there (a model
               tester's Swift series, walked ahead of round 1464) */
            if (!swType(cx, ia, ib, e, sizeof(e)) || isMap(e)) return false;
            snprintf(o, n, "%s[]", e);
            return true;
        }
        if (spanIs(a, lt, "Dictionary")) {
            const char *cm = memchr(ia, ',', (size_t)(ib - ia));
            if (!cm || !swType(cx, ia, cm, e, sizeof(e)) || strcmp(e, "Text") || !swType(cx, cm + 1, ib, v, sizeof(v)))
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
    if (findEnum(cx, nm)) {
        snprintf(o, n, "Text");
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
    else snprintf(o, n, "new %s { }", t);
}

/* the end of the block that holds line l */
static int scopeEnd(SCx *cx, int l) {
    int p = cx->L[l].parent;
    return p && cx->L[p].blockEnd ? cx->L[p].blockEnd : cx->n;
}

static SVar *findV(SCx *cx, const char *a, const char *b) {
    SVar *best = NULL;
    for (int i = 0; i < cx->nv; i++) {
        SVar *v = &cx->v[i];
        if (!spanIs(a, b, v->name) || v->line > cx->line || v->end < cx->line) continue;
        best = v;
    }
    return best;
}

static SVar *findVs(SCx *cx, const char *s) { return findV(cx, s, s + strlen(s)); }

static SVar *addVs(SCx *cx, const char *s, const char *ty, int end) {
    size_t len = strlen(s);
    if (!len || len >= 48) return NULL;
    for (int i = cx->nv - 1; i >= 0; i--)
        if (cx->v[i].line == cx->line && !strcmp(s, cx->v[i].name)) {
            snprintf(cx->v[i].ty, sizeof(cx->v[i].ty), "%s", ty);
            cx->v[i].end = end > 0 ? end : cx->n;
            cx->v[i].has[0] = cx->v[i].alias[0] = '\0';
            return &cx->v[i];
        }
    if (cx->nv >= 600) return NULL;
    SVar *v = &cx->v[cx->nv++];
    memset(v, 0, sizeof(*v));
    snprintf(v->name, sizeof(v->name), "%s", s);
    snprintf(v->ty, sizeof(v->ty), "%s", ty);
    v->line = cx->line;
    v->end = end > 0 ? end : cx->n;
    return v;
}

static bool wordOnly(const char *s) {
    if (!*s) return false;
    for (; *s; s++)
        if (!wordCh(*s)) return false;
    return true;
}

/* a name no variable has here: `base`, else `base2`, `base3` */
static void freshName(SCx *cx, const char *base, char *o, size_t n) {
    snprintf(o, n, "%s", base);
    for (int k = 2; k < 9 && (findVs(cx, o) || findFn(cx, o) || findTy(cx, o)); k++) snprintf(o, n, "%s%d", base, k);
}

/* the name for one of a list's items: `parts` gives `part` */
static void singular(SCx *cx, const char *plural, char *o, size_t n) {
    size_t k = strlen(plural);
    char base[48];
    if (k > 2 && k < 40 && plural[k - 1] == 's' && wordOnly(plural)) {
        /* `entries` is `entry`, `matches` is `match` */
        if (k > 4 && !strcmp(plural + k - 3, "ies")) snprintf(base, sizeof(base), "%.*sy", (int)(k - 3), plural);
        else if (k > 4 && (!strcmp(plural + k - 4, "ches") || !strcmp(plural + k - 4, "shes") ||
                           !strcmp(plural + k - 4, "sses") || !strcmp(plural + k - 3, "xes")))
            snprintf(base, sizeof(base), "%.*s", (int)(k - 2), plural);
        else snprintf(base, sizeof(base), "%.*s", (int)(k - 1), plural);
    } else snprintf(base, sizeof(base), "x");
    if (!strcmp(base, plural)) snprintf(base, sizeof(base), "x");
    freshName(cx, base, o, n);
}

static void capFirst(const char *s, char *o, size_t n) {
    snprintf(o, n, "%s", s);
    if (o[0]) o[0] = (char)toupper((unsigned char)o[0]);
}

static void lowFirst(const char *s, char *o, size_t n) {
    snprintf(o, n, "%s", s);
    if (o[0]) o[0] = (char)tolower((unsigned char)o[0]);
}

static bool renameWord(char *s, size_t n, const char *from, const char *to) {
    char out[1500];
    size_t k = 0, fl = strlen(from), tl = strlen(to);
    bool inStr = false;
    for (const char *c = s; *c;) {
        if (*c == '"' && (c == s || c[-1] != '\\')) inStr = !inStr;
        if (!inStr && !strncmp(c, from, fl) && (c == s || !wordCh(c[-1])) && !wordCh(c[fl])) {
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

static bool preAdd(SCx *cx, const char *fmt, ...) {
    char tmp[1500];
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    size_t u = strlen(cx->pre);
    if (r < 0 || u + (size_t)r + 2 >= sizeof(cx->pre)) return false;
    snprintf(cx->pre + u, sizeof(cx->pre) - u, "%s ", tmp);
    return true;
}

/* ---- expressions ---- */

enum { SW_P_LOW = 0, SW_P_TERN = 1, SW_P_OR = 2, SW_P_AND = 3, SW_P_CMP = 4, SW_P_ADD = 5, SW_P_MUL = 6, SW_P_UN = 7, SW_P_ATOM = 8 };

typedef struct {
    char s[1300];
    char t[64];
    int pr;
    /* a closure, `{ a, b in ... }` or `{ $0.name }`: its body's tokens and its parameters */
    bool clo;
    int cloFrom, cloTo, ncp;
    char cp[2][32];
    /* an optional: s is the value, has the test that it is there */
    bool opt;
    char has[300];
    bool nil;
    /* a tuple, `(a, b)`: its tokens */
    bool tup;
    int tupFrom, tupTo;
    /* a range, `a..<b` or `a...b`: lo and hi as Aether bounds, hi excluded */
    bool rng;
    char lo[160], hi[160], hiIn[160];
    /* a list built by a loop: `loop ev in src { body }` where body holds `@@` for
     * the step that keeps cur */
    bool pipe;
    char src[300], ev[32], body[700], cur[300];
    /* `.whitespaces`, `>` as an argument */
    bool sym;
    /* `m[k, default: d]`: has makes the entry, src is the entry */
    bool dfl;
    /* a function passed by name, `compactMap(parseJob)` or `map(String.init)`: a closure `{ f($0) }` (clo is set) */
    char fnref[48];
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
    v->clo = v->opt = v->nil = v->tup = v->rng = v->pipe = v->sym = v->dfl = false;
    v->has[0] = '\0';
    v->fnref[0] = '\0';
    return true;
}

static void paren(XV *v, int need) {
    if (v->pr >= need) return;
    char tmp[1300];
    snprintf(tmp, sizeof(tmp), "(%s)", v->s);
    snprintf(v->s, sizeof(v->s), "%s", tmp);
    v->pr = SW_P_ATOM;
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
        v->pr = SW_P_ATOM;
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
    v->pr = SW_P_ATOM;
    return true;
}

/* an optional's value where Swift unwraps it (`x!`) */
static void unwrap(XV *v) {
    v->opt = false;
    v->has[0] = '\0';
}

static bool xE(SCx *cx, XV *v);
static bool xTern(SCx *cx, XV *v);

/* the expression from token `from` to `to`, exactly */
static bool xSub(SCx *cx, int from, int to, XV *v) {
    int sp = g_p, sl = g_lim;
    g_p = from;
    g_lim = to;
    bool ok = from < to && xE(cx, v) && g_p == to;
    g_p = sp;
    g_lim = sl;
    return ok;
}

/* an expression in source text a..b (a string's `\(...)`) */
static bool xText(SCx *cx, const char *a, const char *b, XV *v) {
    int snt = g_nt, sp = g_p, sl = g_lim, se = g_end;
    bool ok = lexCore(a, b);
    int to = g_nt;
    if (ok) {
        g_end = to;
        ok = xSub(cx, snt, to, v);
    }
    g_nt = snt;
    g_t[g_nt].k = SW_K_END;
    g_p = sp;
    g_lim = sl;
    g_end = se;
    return ok;
}

/* a temporary name for a closure's parameter: `$0` or `a` reads as `alias` */
static int bindAlias(SCx *cx, const char *name, const char *ty, const char *alias) {
    int mark = cx->nv;
    /* a new entry always: an inner closure's `$0` must not take over the outer one's */
    if (cx->nv >= 600 || strlen(name) >= 48) return mark;
    SVar *v = &cx->v[cx->nv++];
    memset(v, 0, sizeof(*v));
    snprintf(v->name, sizeof(v->name), "%s", name);
    snprintf(v->ty, sizeof(v->ty), "%s", ty);
    v->line = v->end = cx->line;
    snprintf(v->alias, sizeof(v->alias), "%s", alias);
    return mark;
}

static void dropAliases(SCx *cx, int mark) {
    if (mark >= 0 && mark <= cx->nv) cx->nv = mark;
}

/* a closure's body as one expression, its parameters read as a1 (and a2) */
typedef struct {
    char lab[32];
    XV v;
} XArg;

static bool xCall(SCx *cx, const char *nm, XArg *a, int na, XV *v);

static bool xCloBody(SCx *cx, const XV *f, const char *ty1, const char *a1, const char *ty2, const char *a2, XV *out) {
    if (pscalStackLow()) return false;
    if (f->fnref[0]) {
        /* `map(String.init)` on texts is the texts; `compactMap(parseJob)` is `parseJob` of each (a model tester's Swift
           series, walked ahead of round 1462) */
        if (a2) return false;
        if (!strcmp(f->fnref, "String.init")) {
            if (!strcmp(ty1, "Text")) return xset(out, "Text", SW_P_ATOM, "%s", a1);
            if (!strcmp(ty1, "Int")) return xset(out, "Text", SW_P_ATOM, "int_to_text(%s)", a1);
            return false;
        }
        SFn *F = findFn(cx, f->fnref);
        if (!F || F->np != 1 || strcmp(F->pt[0], ty1)) return false;
        XArg *arg = (XArg *)calloc(1, sizeof(XArg));
        if (!arg) return false;
        xset(&arg->v, ty1, SW_P_ATOM, "%s", a1);
        char dn[48], nb[48];
        snprintf(dn, sizeof(dn), "%s", cx->declName);
        /* `let (job, jobOk) = parseJob(line);`: named after the program's type it gives */
        snprintf(nb, sizeof(nb), "%s", findTy(cx, F->ret) ? F->ret : "value");
        nb[0] = (char)tolower((unsigned char)nb[0]);
        if (wordOnly(nb)) snprintf(cx->declName, sizeof(cx->declName), "%s", nb);
        bool ok = xCall(cx, f->fnref, arg, 1, out);
        snprintf(cx->declName, sizeof(cx->declName), "%s", dn);
        free(arg);
        return ok;
    }
    int mark = cx->nv;
    STy *E = findTy(cx, ty1);
    if (f->ncp == 2 && !a2 && E && E->nf == 2 && !strcmp(E->fn[0], "key") && !strcmp(E->fn[1], "value")) {
        /* `{ (k, v) in ... }` on a map's entry: its key and its value */
        char ka[64], va[64];
        snprintf(ka, sizeof(ka), "%s.key", a1);
        snprintf(va, sizeof(va), "%s.value", a1);
        bindAlias(cx, f->cp[0], "Text", ka);
        bindAlias(cx, f->cp[1], E->ft[1], va);
        int from = f->cloFrom, to = f->cloTo;
        if (tIs(from, "return")) from++;
        bool ok = xSub(cx, from, to, out);
        dropAliases(cx, mark);
        return ok;
    }
    if (f->ncp >= 1) bindAlias(cx, f->cp[0], ty1, a1);
    else bindAlias(cx, "$0", ty1, a1);
    if (f->ncp >= 2) bindAlias(cx, f->cp[1], ty2 ? ty2 : ty1, a2 ? a2 : a1);
    else if (a2) bindAlias(cx, "$1", ty2 ? ty2 : ty1, a2);
    int from = f->cloFrom, to = f->cloTo;
    if (tIs(from, "return")) from++;
    bool ok = xSub(cx, from, to, out);
    dropAliases(cx, mark);
    return ok;
}

/* the list a pipe builds, into the variable `name` (declared when decl) */
static bool pipeInto(SCx *cx, XV *v, const char *name, bool decl, char *o, size_t n) {
    char keep[600], body[1300];
    snprintf(keep, sizeof(keep), "%s = %s + [%s];", name, name, v->cur);
    const char *at = strstr(v->body, "@@");
    if (!at) return false;
    snprintf(body, sizeof(body), "%.*s%s%s", (int)(at - v->body), v->body, keep, at + 2);
    (void)cx;
    int r = decl ? snprintf(o, n, "let %s: %s[] = []; loop %s in %s { %s }", name, v->t, v->ev, v->src, body)
                 : snprintf(o, n, "%s = []; loop %s in %s { %s }", name, v->ev, v->src, body);
    return r > 0 && (size_t)r < n;
}

/* a pipe made a plain list: built into a new variable before the statement */
static bool settle(SCx *cx, XV *v, const char *hint) {
    if (!v->pipe) return true;
    char nm[48], st[1500];
    freshName(cx, hint && *hint ? hint : "items", nm, sizeof(nm));
    if (!pipeInto(cx, v, nm, true, st, sizeof(st)) || !preAdd(cx, "%s", st)) return false;
    char t[64];
    snprintf(t, sizeof(t), "%s[]", v->t);
    addVs(cx, nm, t, scopeEnd(cx, cx->line));
    return xset(v, t, SW_P_ATOM, "%s", nm);
}

/* a list as a pipe's source: `loop ev in xs` */
static bool toPipe(SCx *cx, XV *v, const char *evHint) {
    if (v->pipe) return true;
    if (!isList(v->t)) return false;
    char et[64], ev[48];
    elemOf(v->t, et, sizeof(et));
    size_t sl = strlen(v->s);
    if (evHint && *evHint) freshName(cx, evHint, ev, sizeof(ev));
    else if (wordOnly(v->s) && sl > 2 && v->s[sl - 1] == 's') singular(cx, v->s, ev, sizeof(ev));
    else if (findTy(cx, et)) {
        char b[48];
        lowFirst(et, b, sizeof(b));
        freshName(cx, b, ev, sizeof(ev));
    } else if (cx->declName[0]) singular(cx, cx->declName, ev, sizeof(ev));
    else freshName(cx, "x", ev, sizeof(ev));
    char src[300];
    snprintf(src, sizeof(src), "%s", v->s);
    SVar *iv = addVs(cx, ev, et, cx->line);
    if (iv) iv->line = cx->line;
    xset(v, et, SW_P_ATOM, "%s", ev);
    v->pipe = true;
    snprintf(v->src, sizeof(v->src), "%s", src);
    snprintf(v->ev, sizeof(v->ev), "%s", ev);
    snprintf(v->body, sizeof(v->body), "@@");
    snprintf(v->cur, sizeof(v->cur), "%s", ev);
    return true;
}

/* put `step` where the pipe keeps its item: `@@` becomes step, which holds its own `@@` */
static bool pipeWrap(XV *v, const char *step) {
    char nb[700];
    const char *at = strstr(v->body, "@@");
    if (!at) return false;
    int r = snprintf(nb, sizeof(nb), "%.*s%s%s", (int)(at - v->body), v->body, step, at + 2);
    if (r < 0 || (size_t)r >= sizeof(nb)) return false;
    memcpy(v->body, nb, (size_t)r + 1);
    return true;
}

/* the pipe's item as a closure's parameter: a word, or bound to one first */
static bool pipeItem(SCx *cx, XV *v, char *o, size_t n) {
    if (wordOnly(v->cur)) {
        snprintf(o, n, "%s", v->cur);
        return true;
    }
    char nm[48], st[400];
    freshName(cx, "item", nm, sizeof(nm));
    snprintf(st, sizeof(st), "let %s: %s = %s; @@", nm, v->t, v->cur);
    if (!pipeWrap(v, st)) return false;
    snprintf(v->cur, sizeof(v->cur), "%s", nm);
    snprintf(o, n, "%s", nm);
    return true;
}

/* `.map { f }`, `.filter { f }`, `.compactMap { f }` on a pipe */
static bool pipeStep(SCx *cx, XV *v, const char *m, XV *f) {
    char item[48];
    if (!pipeItem(cx, v, item, sizeof(item))) return false;
    char sp[1500], dn[48];
    snprintf(sp, sizeof(sp), "%s", cx->pre);
    snprintf(dn, sizeof(dn), "%s", cx->declName);
    cx->pre[0] = '\0';
    cx->declName[0] = '\0';
    XV b;
    bool ok = xCloBody(cx, f, v->t, item, NULL, NULL, &b);
    snprintf(cx->declName, sizeof(cx->declName), "%s", dn);
    char inner[1500];
    snprintf(inner, sizeof(inner), "%s", cx->pre);
    snprintf(cx->pre, sizeof(cx->pre), "%s", sp);
    if (!ok || b.pipe || b.clo) return false;
    char st[700];
    if (!strcmp(m, "filter")) {
        if (strcmp(b.t, "Bool")) return false;
        snprintf(st, sizeof(st), "%sif %s { @@ }", inner, b.s);
        return pipeWrap(v, st);
    }
    if (!strcmp(m, "compactMap")) {
        if (!b.opt) return false;
        snprintf(st, sizeof(st), "%sif %s { @@ }", inner, b.has);
        if (!pipeWrap(v, st)) return false;
        snprintf(v->cur, sizeof(v->cur), "%s", b.s);
        snprintf(v->t, sizeof(v->t), "%s", b.t);
        return true;
    }
    if (b.opt) return false;
    if (*inner) {
        /* the statements the step needs go before the item is kept */
        snprintf(st, sizeof(st), "%s@@", inner);
        if (!pipeWrap(v, st)) return false;
    }
    snprintf(v->cur, sizeof(v->cur), "%s", b.s);
    snprintf(v->t, sizeof(v->t), "%s", b.t);
    return true;
}

static int xArgs(SCx *cx, int open, XArg *a, int max);

/* the sort keys of a comparator: `{ a, b in if a.x != b.x { return a.x > b.x }; return a.n < b.n }` */
typedef struct {
    char expr[300]; /* in the item's name */
    char field[32];
    char t[64];
    bool desc, plain;
} SKey;

static bool cmpKey(SCx *cx, const XV *f, const char *et, const char *ev, int from, int to, SKey *k) {
    int op = -1;
    static const char *const ops[] = { "<", ">", "<=", ">=", NULL };
    for (int i = 0; ops[i] && op < 0; i++) op = findTop(from, to, ops[i]);
    if (op < 0) return false;
    bool gt = tIs(op, ">") || tIs(op, ">=");
    int mark = cx->nv;
    const char *pa = f->ncp >= 1 ? f->cp[0] : "$0", *pb = f->ncp >= 2 ? f->cp[1] : "$1";
    bindAlias(cx, pa, et, "zzA");
    bindAlias(cx, pb, et, "zzB");
    XV l, r;
    bool ok = xSub(cx, from, op, &l) && xSub(cx, op + 1, to, &r);
    dropAliases(cx, mark);
    if (!ok || l.opt || r.opt) return false;
    bool la = hasWord(l.s, l.s + strlen(l.s), "zzA"), lb = hasWord(l.s, l.s + strlen(l.s), "zzB");
    if (la == lb) return false;
    char ls[300], rs[300];
    snprintf(ls, sizeof(ls), "%s", l.s);
    snprintf(rs, sizeof(rs), "%s", r.s);
    renameWord(ls, sizeof(ls), la ? "zzA" : "zzB", ev);
    renameWord(rs, sizeof(rs), la ? "zzB" : "zzA", ev);
    if (strcmp(ls, rs)) return false;
    snprintf(k->expr, sizeof(k->expr), "%s", ls);
    snprintf(k->t, sizeof(k->t), "%s", l.t);
    k->desc = la ? gt : !gt;
    /* `a.name`: a field; `points(a)`: a computed one */
    k->plain = false;
    k->field[0] = '\0';
    size_t evn = strlen(ev);
    if (!strncmp(ls, ev, evn) && ls[evn] == '.' && wordOnly(ls + evn + 1)) {
        snprintf(k->field, sizeof(k->field), "%s", ls + evn + 1);
        k->plain = true;
    } else {
        const char *pp = strchr(ls, '(');
        if (pp && pp > ls && !strcmp(pp + 1 + evn, ")") && !strncmp(pp + 1, ev, evn))
            snprintf(k->field, sizeof(k->field), "%.*s", (int)(pp - ls), ls);
        else if (strstr(ls, " - ")) snprintf(k->field, sizeof(k->field), "diff");
        else if (strstr(ls, " + ")) snprintf(k->field, sizeof(k->field), "total");
        else snprintf(k->field, sizeof(k->field), "key");
    }
    return true;
}

/* the keys of a comparator closure, the first key first */
static int cmpKeys(SCx *cx, const XV *f, const char *et, const char *ev, SKey *k, int max) {
    int i = f->cloFrom, e = f->cloTo, n = 0;
    while (i < e && n < max) {
        if (tIs(i, ";")) {
            i++;
            continue;
        }
        if (tIs(i, "if")) {
            int ob = findTop(i + 1, e, "{");
            if (ob < 0) return 0;
            int cb = closeOf(ob);
            if (cb < 0 || cb > e) return 0;
            int ne = findTop(i + 1, ob, "!=");
            if (ne < 0) return 0;
            int rf = ob + 1;
            if (tIs(rf, "return")) rf++;
            if (!cmpKey(cx, f, et, ev, rf, cb, &k[n])) return 0;
            n++;
            i = cb + 1;
            continue;
        }
        int rf = i;
        if (tIs(rf, "return")) rf++;
        int se = stmtEnd(rf, e);
        /* a chain of `c ? key : rest` */
        int q = findTop(rf, se, "?");
        while (q > 0 && n < max) {
            int colon = findTop(q + 1, se, ":");
            if (colon < 0 || findTop(rf, q, "!=") < 0) return 0;
            if (!cmpKey(cx, f, et, ev, q + 1, colon, &k[n])) return 0;
            n++;
            rf = colon + 1;
            q = findTop(rf, se, "?");
        }
        if (n >= max || !cmpKey(cx, f, et, ev, rf, se, &k[n])) return 0;
        n++;
        i = se;
        if (i < e && !tIs(i, ";")) return n;
    }
    return n;
}

/* xs.sorted { comparator } */
static bool xSortClo(SCx *cx, XV *r, XV *f, XV *v) {
    if (r->pipe && !settle(cx, r, cx->declName[0] ? cx->declName : "items")) return false;
    if (!isList(r->t)) return false;
    char et[64];
    elemOf(r->t, et, sizeof(et));
    char ev[48];
    if (findTy(cx, et)) {
        char b[48];
        lowFirst(et, b, sizeof(b));
        freshName(cx, b, ev, sizeof(ev));
    } else freshName(cx, "x", ev, sizeof(ev));
    SKey k[6];
    int nk = cmpKeys(cx, f, et, ev, k, 6);
    if (!nk) {
        /* `{ $0 > $1 }` */
        return false;
    }
    bool plain = findTy(cx, et) != NULL;
    for (int i = 0; i < nk; i++)
        if (!k[i].plain) plain = false;
    if (!findTy(cx, et)) {
        /* a list of numbers or texts by itself */
        if (nk == 1 && !strcmp(k[0].expr, ev)) return xset(v, r->t, SW_P_ATOM, "%s(%s)", k[0].desc ? "sorted_desc" : "sorted", r->s);
        return false;
    }
    char cur[1300];
    char base[300];
    if (plain) snprintf(base, sizeof(base), "%s", r->s);
    else {
        /* a row type that holds the item and its keys */
        char rt[48], rtb[48], rows[48], rowsb[48];
        snprintf(rtb, sizeof(rtb), "%sRow", et);
        snprintf(rt, sizeof(rt), "%s", rtb);
        for (int q = 2; q < 9 && findTy(cx, rt); q++) snprintf(rt, sizeof(rt), "%s%d", rtb, q);
        if (cx->declName[0]) snprintf(rowsb, sizeof(rowsb), "%sRows", cx->declName);
        else snprintf(rowsb, sizeof(rowsb), "%sRows", ev);
        freshName(cx, rowsb, rows, sizeof(rows));
        char tyd[600], lit[700];
        SBuf tb, lb;
        binit(&tb, tyd, sizeof(tyd));
        binit(&lb, lit, sizeof(lit));
        bputf(&tb, "type %s { %s: %s;", rt, ev, et);
        bputf(&lb, "new %s { %s: %s", rt, ev, ev);
        for (int i = 0; i < nk; i++) {
            /* two keys may share a name */
            for (int j = 0; j < i; j++)
                if (!strcmp(k[j].field, k[i].field)) {
                    size_t fl = strlen(k[i].field);
                    snprintf(k[i].field + fl, sizeof(k[i].field) - fl, "%d", i + 1);
                    break;
                }
            if (!strcmp(k[i].field, ev)) snprintf(k[i].field, sizeof(k[i].field), "key%d", i + 1);
            bputf(&tb, " %s: %s;", k[i].field, k[i].t);
            bputf(&lb, ", %s: %s", k[i].field, k[i].expr);
        }
        bput(&tb, " }");
        bput(&lb, " }");
        if (!tb.ok || !lb.ok) return false;
        char rowv[48];
        freshName(cx, "row", rowv, sizeof(rowv));
        if (!preAdd(cx, "%s let %s: %s[] = []; loop %s in %s { %s = %s + [%s]; }", tyd, rows, rt, ev, r->s, rows, rows, lit))
            return false;
        if (cx->nty < 24) {
            STy *T = &cx->ty[cx->nty++];
            memset(T, 0, sizeof(*T));
            snprintf(T->name, sizeof(T->name), "%s", rt);
        }
        char rlt[64];
        snprintf(rlt, sizeof(rlt), "%s[]", rt);
        addVs(cx, rows, rlt, scopeEnd(cx, cx->line));
        cx->forms |= SW_F_SORTKEY;
        snprintf(base, sizeof(base), "%s", rows);
        for (int i = 0; i < nk; i++) k[i].plain = true;
        SBuf c;
        binit(&c, cur, sizeof(cur));
        for (int i = 0; i < nk; i++) bput(&c, k[i].desc ? "sorted_by_desc(" : "sorted_by(");
        bput(&c, base);
        for (int i = nk - 1; i >= 0; i--) bputf(&c, ", \"%s\")", k[i].field);
        if (!c.ok) return false;
        /* the sort is written first, apart */
        char srt[1300];
        snprintf(srt, sizeof(srt), "%s", cur);
        binit(&c, cur, sizeof(cur));
        if (!preAdd(cx, "%s = %s;", rows, srt)) return false;
        /* the list of items in the rows' order */
        xset(v, et, SW_P_ATOM, "%s.%s", rowv, ev);
        v->pipe = true;
        snprintf(v->src, sizeof(v->src), "%s", rows);
        snprintf(v->ev, sizeof(v->ev), "%s", rowv);
        snprintf(v->body, sizeof(v->body), "@@");
        snprintf(v->cur, sizeof(v->cur), "%s.%s", rowv, ev);
        return true;
    }
    SBuf c;
    binit(&c, cur, sizeof(cur));
    /* the last key is sorted first: the sorts are stable */
    for (int i = 0; i < nk; i++) bput(&c, k[i].desc ? "sorted_by_desc(" : "sorted_by(");
    bput(&c, base);
    for (int i = nk - 1; i >= 0; i--) bputf(&c, ", \"%s\")", k[i].field);
    if (!c.ok) return false;
    cx->forms |= SW_F_SORT;
    return xset(v, r->t, SW_P_ATOM, "%s", cur);
}

static const struct {
    const char *name, *ret;
} kBuiltins[] = { { "length", "Int" },        { "has", "Bool" },          { "keys", "Text[]" },
                  { "lower", "Text" },        { "upper", "Text" },        { "trim", "Text" },
                  { "split", "Text[]" },      { "join", "Text" },         { "contains", "Bool" },
                  { "int_to_text", "Text" },  { "real_to_text", "Text" }, { "format_float", "Text" },
                  { "real", "Real" },         { "int", "Int" },           { "starts_with", "Bool" },
                  { "ends_with", "Bool" },    { "parse_int", "Int" },     { "parse_float", "Real" },
                  { "replace", "Text" },      { "round", "Int" },         { "floor", "Int" },
                  { "ceil", "Int" },          { "trunc", "Int" },         { "sqrt", "Real" },
                  { NULL, NULL } };

/* an Aether builtin left as it is: `length(xs)`, `sorted(keys(m))` */
static bool xBuiltin(SCx *cx, const char *nm, XArg *a, int na, XV *v) {
    char args[1300];
    SBuf b;
    binit(&b, args, sizeof(args));
    for (int i = 0; i < na; i++) {
        if (a[i].v.pipe && !settle(cx, &a[i].v, cx->declName)) return false;
        bputf(&b, "%s%s", i ? ", " : "", a[i].v.s);
    }
    if (!b.ok) return false;
    if (!strcmp(nm, "sorted") || !strcmp(nm, "sorted_desc") || !strcmp(nm, "reversed") || !strcmp(nm, "values") ||
        !strcmp(nm, "sorted_by") || !strcmp(nm, "sorted_by_desc")) {
        if (na < 1) return false;
        char t[64];
        if (!strcmp(nm, "values")) {
            char vt[64];
            valOf(a[0].v.t, vt, sizeof(vt));
            if (!vt[0]) return false;
            snprintf(t, sizeof(t), "%s[]", vt);
        } else snprintf(t, sizeof(t), "%s", a[0].v.t);
        return xset(v, t, SW_P_ATOM, "%s(%s)", nm, args);
    }
    if (!strcmp(nm, "abs") || !strcmp(nm, "sum") || !strcmp(nm, "min_of") || !strcmp(nm, "max_of")) {
        if (na < 1) return false;
        char t[64];
        if (isList(a[0].v.t)) elemOf(a[0].v.t, t, sizeof(t));
        else snprintf(t, sizeof(t), "%s", a[0].v.t);
        return xset(v, t, SW_P_ATOM, "%s(%s)", nm, args);
    }
    if (!strcmp(nm, "try_parse_int") || !strcmp(nm, "try_parse_real")) return false;
    for (int i = 0; kBuiltins[i].name; i++)
        if (!strcmp(nm, kBuiltins[i].name)) return xset(v, kBuiltins[i].ret, SW_P_ATOM, "%s(%s)", nm, args);
    return false;
}

/* `String(format: "%.2f", x)` */
static bool xFormat(SCx *cx, XArg *a, int na, XV *v) {
    (void)cx;
    if (na != 2 || strcmp(a[0].lab, "format") || a[0].v.s[0] != '"') return false;
    const char *f = a[0].v.s + 1;
    int prec = -1;
    if (!strncmp(f, "%.", 2) && isdigit((unsigned char)f[2]) && f[3] == 'f' && f[4] == '"' && !f[5]) prec = f[2] - '0';
    else if (!strcmp(f, "%f\"")) prec = 6;
    else if (!strcmp(f, "%d\"")) {
        if (strcmp(a[1].v.t, "Int")) return false;
        return xset(v, "Text", SW_P_ATOM, "int_to_text(%s)", a[1].v.s);
    }
    if (prec < 0) return false;
    XV x = a[1].v;
    asReal(&x);
    if (strcmp(x.t, "Real")) return false;
    return xset(v, "Text", SW_P_ATOM, "format_float(%s, %d)", x.s, prec);
}

/* a call of a type, a function or a conversion: `Team(name: n)`, `record(a, b)`, `Double(x)` */
static bool xCall(SCx *cx, const char *nm, XArg *a, int na, XV *v) {
    for (int i = 0; i < na; i++)
        if (a[i].v.fnref[0]) return false;
    SEnum *En = findEnum(cx, nm);
    if (En && na == 1 && !strcmp(a[0].lab, "rawValue") && !strcmp(a[0].v.t, "Text") && !a[0].v.opt && !a[0].v.pipe &&
        !strchr(a[0].v.s, '(') && En->nc > 0) {
        /* `Kind(rawValue: s)`: s, there when it is one of the cases' texts (a model tester's Swift series, walked ahead
           of round 1462) */
        char has[300];
        SBuf b;
        binit(&b, has, sizeof(has));
        XV x = a[0].v;
        paren(&x, SW_P_ADD);
        bput(&b, "(");
        for (int k = 0; k < En->nc; k++) bputf(&b, "%s%s == %s", k ? " || " : "", x.s, En->cr[k]);
        bput(&b, ")");
        if (!b.ok || !xset(v, "Text", SW_P_ATOM, "%s", a[0].v.s)) return false;
        v->opt = true;
        snprintf(v->has, sizeof(v->has), "%s", has);
        cx->forms |= SW_F_ENUM;
        return true;
    }
    STy *T = findTy(cx, nm);
    if (T) {
        char lit[1300];
        SBuf b;
        binit(&b, lit, sizeof(lit));
        bputf(&b, "new %s { ", nm);
        int put = 0;
        for (int i = 0; i < na; i++) {
            if (!a[i].lab[0] || !fieldTy(T, a[i].lab)) return false;
            if (a[i].v.pipe && !settle(cx, &a[i].v, a[i].lab)) return false;
            bputf(&b, "%s%s: %s", put++ ? ", " : "", a[i].lab, a[i].v.s);
        }
        /* a field whose default is not zero */
        for (int f = 0; f < T->nf; f++) {
            if (!T->fd[f][0]) continue;
            bool given = false;
            for (int i = 0; i < na; i++)
                if (!strcmp(a[i].lab, T->fn[f])) given = true;
            if (!given) bputf(&b, "%s%s: %s", put++ ? ", " : "", T->fn[f], T->fd[f]);
        }
        bput(&b, put ? " }" : "}");
        if (!b.ok) return false;
        return xset(v, nm, SW_P_ATOM, "%s", lit);
    }
    if (!strcmp(nm, "Double") || !strcmp(nm, "Float") || !strcmp(nm, "CGFloat")) {
        if (na != 1) return false;
        if (!strcmp(a[0].v.t, "Text")) {
            char nv[48], ok[48];
            freshName(cx, cx->declName[0] ? cx->declName : "r", nv, sizeof(nv));
            char okb[64];
            snprintf(okb, sizeof(okb), "%sOk", nv);
            freshName(cx, okb, ok, sizeof(ok));
            if (!preAdd(cx, "let (%s, %s) = try_parse_real(%s);", nv, ok, a[0].v.s)) return false;
            addVs(cx, ok, "Bool", scopeEnd(cx, cx->line));
            cx->forms |= SW_F_CONV;
            xset(v, "Real", SW_P_ATOM, "%s", nv);
            v->opt = true;
            snprintf(v->has, sizeof(v->has), "%s", ok);
            return true;
        }
        XV x = a[0].v;
        asReal(&x);
        if (strcmp(x.t, "Real")) return false;
        *v = x;
        return true;
    }
    if (!strcmp(nm, "Int")) {
        if (na != 1) return false;
        if (!strcmp(a[0].v.t, "Text")) {
            char nv[48], ok[48], okb[64];
            freshName(cx, cx->declName[0] ? cx->declName : "n", nv, sizeof(nv));
            if (cx->declName[0]) snprintf(okb, sizeof(okb), "%sOk", nv);
            else snprintf(okb, sizeof(okb), "ok");
            freshName(cx, okb, ok, sizeof(ok));
            if (!preAdd(cx, "let (%s, %s) = try_parse_int(%s);", nv, ok, a[0].v.s)) return false;
            if (cx->declName[0]) addVs(cx, ok, "Bool", scopeEnd(cx, cx->line));
            cx->forms |= SW_F_CONV;
            xset(v, "Int", SW_P_ATOM, "%s", nv);
            v->opt = true;
            snprintf(v->has, sizeof(v->has), "%s", ok);
            return true;
        }
        if (!strcmp(a[0].v.t, "Real")) return xset(v, "Int", SW_P_ATOM, "int(%s)", a[0].v.s);
        if (!strcmp(a[0].v.t, "Int")) {
            *v = a[0].v;
            return true;
        }
        return false;
    }
    if (!strcmp(nm, "String")) {
        if (na == 2 && !strcmp(a[0].lab, "repeating") && !strcmp(a[1].lab, "count") && !strcmp(a[0].v.t, "Text") &&
            !strcmp(a[1].v.t, "Int"))
            /* `String(repeating: "*", count: n)` (a model tester's Swift series, walked ahead of round 1464) */
            return xset(v, "Text", SW_P_ATOM, "repeat(%s, %s)", a[0].v.s, a[1].v.s);
        if (na == 2) return xFormat(cx, a, na, v);
        if (na != 1 || a[0].lab[0]) return false;
        XV x = a[0].v;
        if (!asText(&x)) return false;
        *v = x;
        return true;
    }
    if (!strcmp(nm, "max") || !strcmp(nm, "min")) {
        if (na < 2) return false;
        char lst[1300];
        SBuf b;
        binit(&b, lst, sizeof(lst));
        bool real = false;
        for (int i = 0; i < na; i++)
            if (!strcmp(a[i].v.t, "Real")) real = true;
        for (int i = 0; i < na; i++) {
            if (real) asReal(&a[i].v);
            bputf(&b, "%s%s", i ? ", " : "", a[i].v.s);
        }
        if (!b.ok) return false;
        return xset(v, a[0].v.t, SW_P_ATOM, "%s_of([%s])", nm, lst);
    }
    if (!strcmp(nm, "abs") && na == 1) return xset(v, a[0].v.t, SW_P_ATOM, "abs(%s)", a[0].v.s);
    if (!strcmp(nm, "Dictionary") && na == 2 && !strcmp(a[0].lab, "grouping") && !strcmp(a[1].lab, "by") && a[1].v.clo) {
        /* `Dictionary(grouping: xs, by: { $0.k })`: a map of lists, filled by a loop */
        XV s = a[0].v;
        if (s.pipe && !settle(cx, &s, "items")) return false;
        if (!isList(s.t) || !wordOnly(s.s)) return false;
        char et[64], ev[48], gn[48];
        elemOf(s.t, et, sizeof(et));
        size_t sl = strlen(s.s);
        if (sl > 2 && s.s[sl - 1] == 's') singular(cx, s.s, ev, sizeof(ev));
        else if (findTy(cx, et)) {
            char b[48];
            lowFirst(et, b, sizeof(b));
            freshName(cx, b, ev, sizeof(ev));
        } else freshName(cx, "x", ev, sizeof(ev));
        XV k;
        if (!xCloBody(cx, &a[1].v, et, ev, NULL, NULL, &k) || strcmp(k.t, "Text") || k.pipe || k.opt) return false;
        /* a step of a chain, `Dictionary(grouping: ...).mapValues { ... }`, is not the declared value: `byStudent` */
        const char *kd = strrchr(k.s, '.');
        char byk[48] = "groups";
        if (kd && wordOnly(kd + 1) && strlen(kd + 1) < 40) snprintf(byk, sizeof(byk), "by%c%s", toupper((unsigned char)kd[1]), kd + 2);
        bool chained = g_p < g_lim && tIs(g_p, ".");
        freshName(cx, cx->declName[0] && !chained ? cx->declName : byk, gn, sizeof(gn));
        if (!preAdd(cx, "let %s: Map[Text, %s[]] = {}; loop %s in %s { %s[%s] = get(%s, %s, []) + [%s]; }", gn, et, ev, s.s,
                    gn, k.s, gn, k.s, ev))
            return false;
        char mt[64];
        snprintf(mt, sizeof(mt), "Map[Text, %s[]]", et);
        addVs(cx, gn, mt, scopeEnd(cx, cx->line));
        cx->forms |= SW_F_GROUP;
        return xset(v, mt, SW_P_ATOM, "%s", gn);
    }
    SFn *F = findFn(cx, nm);
    if (F && F->opt) {
        char args[1300];
        SBuf b;
        binit(&b, args, sizeof(args));
        if (na != F->np) return false;
        for (int i = 0; i < na; i++) {
            if (a[i].v.pipe || a[i].v.opt) return false;
            XV x = a[i].v;
            if (!strcmp(F->pt[i], "Real")) asReal(&x);
            bputf(&b, "%s%s", i ? ", " : "", x.s);
        }
        if (!b.ok) return false;
        char nv[48], ok[48], okb[64];
        freshName(cx, cx->declName[0] ? cx->declName : "value", nv, sizeof(nv));
        snprintf(okb, sizeof(okb), "%sOk", nv);
        freshName(cx, okb, ok, sizeof(ok));
        if (!preAdd(cx, "let (%s, %s) = %s(%s);", nv, ok, nm, args)) return false;
        addVs(cx, ok, "Bool", scopeEnd(cx, cx->line));
        xset(v, F->ret, SW_P_ATOM, "%s", nv);
        v->opt = true;
        snprintf(v->has, sizeof(v->has), "%s", ok);
        cx->forms |= SW_F_OPT;
        return true;
    }
    if (F) {
        char args[1300];
        SBuf b;
        binit(&b, args, sizeof(args));
        if (na != F->np) return false;
        for (int i = 0; i < na; i++) {
            if (a[i].v.pipe && !settle(cx, &a[i].v, F->pn[i])) return false;
            XV x = a[i].v;
            if (!strcmp(F->pt[i], "Real")) asReal(&x);
            bputf(&b, "%s%s", i ? ", " : "", x.s);
        }
        if (!b.ok) return false;
        return xset(v, F->ret[0] ? F->ret : "Void", SW_P_ATOM, "%s(%s)", nm, args);
    }
    return xBuiltin(cx, nm, a, na, v);
}

/* a map's entries as a list of `<M>Entry { key; value }` records, made before the line */
static bool mapEntries(SCx *cx, XV *r, XV *l) {
    if (!wordOnly(r->s)) return false;
    char vt[64];
    valOf(r->t, vt, sizeof(vt));
    char et[48], eb[48], ev[48], lst[48], lb[64];
    capFirst(r->s, eb, sizeof(eb));
    size_t el = strlen(eb);
    snprintf(eb + el, sizeof(eb) - el, "Entry");
    snprintf(et, sizeof(et), "%s", eb);
    STy *E = findTy(cx, et);
    if (!E) {
        if (cx->nty >= 24) return false;
        E = &cx->ty[cx->nty++];
        memset(E, 0, sizeof(*E));
        snprintf(E->name, sizeof(E->name), "%s", et);
        E->nf = 2;
        snprintf(E->fn[0], sizeof(E->fn[0]), "key");
        snprintf(E->ft[0], sizeof(E->ft[0]), "Text");
        snprintf(E->fn[1], sizeof(E->fn[1]), "value");
        snprintf(E->ft[1], sizeof(E->ft[1]), "%s", vt);
        if (!preAdd(cx, "type %s { key: Text; value: %s; }", et, vt)) return false;
    }
    snprintf(lb, sizeof(lb), "%sEntries", r->s);
    freshName(cx, lb, lst, sizeof(lst));
    freshName(cx, "key", ev, sizeof(ev));
    if (!preAdd(cx, "let %s: %s[] = []; loop %s in keys(%s) { %s = %s + [new %s { key: %s, value: %s[%s] }]; }", lst, et,
                ev, r->s, lst, lst, et, ev, r->s, ev))
        return false;
    char lt[64];
    snprintf(lt, sizeof(lt), "%s[]", et);
    addVs(cx, lst, lt, scopeEnd(cx, cx->line));
    xset(l, lt, SW_P_ATOM, "%s", lst);
    cx->forms |= SW_F_MAP;
    return true;
}

static bool isEntryTy(SCx *cx, const char *t) {
    STy *E = findTy(cx, t);
    return E && E->nf == 2 && !strcmp(E->fn[0], "key") && !strcmp(E->fn[1], "value");
}

/* `.member` or `.member(args)` on r */
static bool xMember(SCx *cx, XV *r, const char *m, XArg *a, int na, bool call, XV *v) {
    if (pscalStackLow()) return false;
    if (r->opt) return false;
    for (int i = 0; i < na; i++)
        if (a[i].v.fnref[0] && strcmp(m, "map") && strcmp(m, "filter") && strcmp(m, "compactMap")) return false;
    if (r->rng) {
        if (strcmp(m, "contains") || !call || na != 1 || !isNum(a[0].v.t)) return false;
        if (!strcmp(r->t, "Int") && strcmp(a[0].v.t, "Int")) return false;
        XV x = a[0].v;
        paren(&x, SW_P_ADD);
        cx->forms |= SW_F_RANGE;
        if (r->hiIn[0]) return xset(v, "Bool", SW_P_AND, "%s >= %s && %s <= %s", x.s, r->lo, x.s, r->hiIn);
        return xset(v, "Bool", SW_P_AND, "%s >= %s && %s < %s", x.s, r->lo, x.s, r->hi);
    }
    /* a pipe goes on, or becomes a list */
    if (r->pipe) {
        if (na == 1 && a[0].v.clo && (!strcmp(m, "map") || !strcmp(m, "filter") || !strcmp(m, "compactMap"))) {
            *v = *r;
            return pipeStep(cx, v, m, &a[0].v);
        }
        if (!call && (!strcmp(m, "keys") || !strcmp(m, "values")) && isEntryTy(cx, r->t)) {
            /* a filtered map's keys: the entries' keys */
            STy *E = findTy(cx, r->t);
            *v = *r;
            char item[48];
            if (!pipeItem(cx, v, item, sizeof(item))) return false;
            bool k = m[0] == 'k';
            snprintf(v->cur, sizeof(v->cur), "%s.%s", item, k ? "key" : "value");
            snprintf(v->t, sizeof(v->t), "%s", k ? "Text" : E->ft[1]);
            return true;
        }
        char hint[48];
        snprintf(hint, sizeof(hint), "%s", cx->declName[0] ? cx->declName : "items");
        if (cx->declName[0] && strcmp(m, "sorted") && strcmp(m, "reversed") && strcmp(m, "prefix") &&
            strcmp(m, "suffix") && strcmp(m, "dropFirst"))
            /* the declared value is not this list: `let line = xs.map { ... }.joined(...)` */
            snprintf(hint, sizeof(hint), "%s%s", cx->declName, !strcmp(m, "joined") ? "Parts" : "List");
        if (!strcmp(m, "joined") && r->cur[0]) {
            /* `xs.map { $0.name }.joined(...)`: the list of names */
            const char *dot = strrchr(r->cur, '.');
            if (dot && wordOnly(dot + 1)) {
                char base[48];
                snprintf(base, sizeof(base), "%.*s", (int)(dot - r->cur), r->cur);
                if (wordOnly(base) && !strcmp(base, r->ev) && wordOnly(r->src))
                    snprintf(hint, sizeof(hint), "%s%c%ss", r->src, toupper((unsigned char)dot[1]), dot + 2);
                else snprintf(hint, sizeof(hint), "%ss", dot + 1);
            }
        }
        if (!settle(cx, r, hint)) return false;
    }
    const char *t = r->t;
    STy *T = findTy(cx, t);
    if (T && call) {
        /* a method of the program's type: `s.apply(op, n)` (round 1396) */
        SFn *F = findMethod(cx, T->name, m);
        if (!F || F->opt || na != F->np) return false;
        char args[900];
        SBuf ab;
        binit(&ab, args, sizeof(args));
        for (int i = 0; i < na; i++) {
            XV x = a[i].v;
            if (x.opt || x.clo || a[i].lab[0]) return false;
            if (x.pipe && !settle(cx, &x, F->pn[i])) return false;
            if (!strcmp(F->pt[i], "Real") && !strcmp(x.t, "Int")) asReal(&x);
            else if (strcmp(F->pt[i], x.t)) return false;
            bputf(&ab, "%s%s", i ? ", " : "", x.s);
        }
        if (!ab.ok) return false;
        paren(r, SW_P_ATOM);
        cx->forms |= SW_F_METHOD;
        return xset(v, F->ret[0] ? F->ret : "Void", SW_P_ATOM, "%s.%s(%s)", r->s, m, args);
    }
    if (g_kt && !strcmp(t, "Text") && call && (na == 1 || na == 2) && (!strcmp(m, "padEnd") || !strcmp(m, "padStart")) &&
        !strcmp(a[0].v.t, "Int") && !a[0].v.opt && (na == 1 || !strcmp(a[1].v.t, "Text"))) {
        /* Kotlin's `s.padEnd(5)`: the text and `repeat(" ", 5 - length(s))` (round 1396) */
        const char *ch = na == 2 ? a[1].v.s : "\" \"";
        XV w = a[0].v;
        paren(&w, SW_P_ADD);
        cx->forms |= SW_F_FMT;
        if (!strcmp(m, "padEnd")) return xset(v, "Text", SW_P_ADD, "%s + repeat(%s, %s - length(%s))", r->s, ch, w.s, r->s);
        return xset(v, "Text", SW_P_ADD, "repeat(%s, %s - length(%s)) + %s", ch, w.s, r->s, r->s);
    }
    if (g_kt && !strcmp(t, "Text") && call && na == 1 && !strcmp(m, "repeat") && !strcmp(a[0].v.t, "Int") && !a[0].v.opt &&
        !a[0].v.pipe && !r->pipe && !r->opt) {
        /* Kotlin's `"*".repeat(n)` is `repeat("*", n)` (a model tester's Kotlin series, walked ahead of round 1444) */
        cx->forms |= SW_F_FMT;
        return xset(v, "Text", SW_P_ATOM, "repeat(%s, %s)", r->s, a[0].v.s);
    }
    if (g_kt && !strcmp(t, "Text") && call && na == 1 &&
        (!strcmp(m, "substringBefore") || !strcmp(m, "substringAfter")) && !strcmp(a[0].v.t, "Text") && !a[0].v.opt &&
        !a[0].v.pipe && !r->pipe && !r->opt) {
        /* Kotlin's `s.substringBefore(":")` is `split(s, ":")[0]`, and `s.substringAfter(":")`, of one letter, is
           `s[index_of(s, ":") + 1..length(s)]`: both the whole text when it has no `:` (a model tester's Kotlin series,
           walked ahead of round 1442) */
        cx->forms |= SW_F_FMT;
        if (m[9] == 'B') return xset(v, "Text", SW_P_ATOM, "split(%s, %s)[0]", r->s, a[0].v.s);
        const char *d = a[0].v.s;
        if (!wordOnly(r->s) || strlen(d) != 3 || d[0] != '"' || d[1] == '\\' || d[1] == '"') return false;
        return xset(v, "Text", SW_P_ATOM, "%s[index_of(%s, %s) + 1..length(%s)]", r->s, r->s, d, r->s);
    }
    if (T && !call) {
        const char *ft = fieldTy(T, m);
        if (ft) {
            paren(r, SW_P_ATOM);
            return xset(v, ft, SW_P_ATOM, "%s.%s", r->s, m);
        }
        for (int i = 0; i < T->nc; i++)
            if (!strcmp(T->cn[i], m)) return xset(v, T->ct[i], SW_P_ATOM, "%s(%s)", T->cf[i], r->s);
        return false;
    }
    if (isMap(t)) {
        char vt[64];
        valOf(t, vt, sizeof(vt));
        if (g_kt && !strcmp(m, "getOrPut") && call && na == 2 && wordOnly(r->s) && !a[0].v.opt && !a[1].v.opt &&
            !a[0].v.pipe && !a[1].v.clo) {
            /* Kotlin's `m.getOrPut(k) { v }`: put it when it is missing, then read it (round 1396) */
            XV d = a[1].v;
            if (d.pipe && !settle(cx, &d, "value")) return false;
            if (strcmp(d.t, vt) || strcmp(a[0].v.t, "Text")) return false;
            if (!preAdd(cx, "if !has(%s, %s) { %s[%s] = %s; }", r->s, a[0].v.s, r->s, a[0].v.s, d.s)) return false;
            cx->forms |= SW_F_MAP;
            return xset(v, vt, SW_P_ATOM, "%s[%s]", r->s, a[0].v.s);
        }
        if (!strcmp(m, "keys") && !call) return xset(v, "Text[]", SW_P_ATOM, "keys(%s)", r->s);
        if (!strcmp(m, "values") && !call) {
            char lt[64];
            snprintf(lt, sizeof(lt), "%s[]", vt);
            return xset(v, lt, SW_P_ATOM, "values(%s)", r->s);
        }
        if (!strcmp(m, "sorted") && call && na == 1 && a[0].v.clo && (!a[0].lab[0] || !strcmp(a[0].lab, "by"))) {
            /* `m.sorted { $0.value > $1.value }`: the entries as records, then sorted */
            XV l;
            if (!mapEntries(cx, r, &l)) return false;
            return xSortClo(cx, &l, &a[0].v, v);
        }
        if ((!strcmp(m, "min") || !strcmp(m, "max")) && call && na == 1 && a[0].v.clo &&
            (!a[0].lab[0] || !strcmp(a[0].lab, "by"))) {
            /* `m.max(by: { $0.value < $1.value })` (Kotlin's `m.maxByOrNull { it.value }`): over its entries as records,
               the first of the most kept (a model tester's Kotlin series, walked ahead of round 1444) */
            XV l;
            if (!mapEntries(cx, r, &l)) return false;
            return xMember(cx, &l, m, a, na, call, v);
        }
        if (!strcmp(m, "filter") && call && na == 1 && a[0].v.clo) {
            /* `m.filter { $0.value > 1 }`: its entries, kept by the test */
            XV l;
            if (!mapEntries(cx, r, &l)) return false;
            *v = l;
            if (!toPipe(cx, v, "entry")) return false;
            return pipeStep(cx, v, m, &a[0].v);
        }
        if (!strcmp(m, "mapValues") && call && na == 1 && a[0].v.clo && wordOnly(r->s)) {
            /* `m.mapValues { l in f(l) }`: a map of the same keys, filled by a loop (a model tester's Kotlin series,
               round 1394, read through Swift's words) */
            char gn[48], kn[48], vn[48];
            bool chained = g_p < g_lim && tIs(g_p, ".");
            freshName(cx, cx->declName[0] && !chained ? cx->declName : "values", gn, sizeof(gn));
            freshName(cx, "key", kn, sizeof(kn));
            const char *pn = a[0].v.ncp >= 1 && strcmp(a[0].v.cp[0], "_") ? a[0].v.cp[0] : "value";
            freshName(cx, pn, vn, sizeof(vn));
            char sp[1500], dn[48];
            snprintf(sp, sizeof(sp), "%s", cx->pre);
            snprintf(dn, sizeof(dn), "%s", cx->declName);
            cx->pre[0] = '\0';
            cx->declName[0] = '\0';
            XV b;
            bool ok = xCloBody(cx, &a[0].v, vt, vn, NULL, NULL, &b);
            snprintf(cx->declName, sizeof(cx->declName), "%s", dn);
            char inner[1500];
            snprintf(inner, sizeof(inner), "%s", cx->pre);
            snprintf(cx->pre, sizeof(cx->pre), "%s", sp);
            if (!ok || b.pipe || b.clo || b.opt || b.tup || b.rng || !b.t[0]) return false;
            if (!preAdd(cx, "let %s: Map[Text, %s] = {}; loop %s in keys(%s) { let %s: %s = %s[%s]; %s%s[%s] = %s; }", gn,
                        b.t, kn, r->s, vn, vt, r->s, kn, inner, gn, kn, b.s))
                return false;
            char mt[64];
            snprintf(mt, sizeof(mt), "Map[Text, %s]", b.t);
            addVs(cx, gn, mt, scopeEnd(cx, cx->line));
            cx->forms |= SW_F_MAP | SW_F_CLOSURE;
            return xset(v, mt, SW_P_ATOM, "%s", gn);
        }
        if (!strcmp(m, "count") && !call) return xset(v, "Int", SW_P_ATOM, "length(keys(%s))", r->s);
        if (!strcmp(m, "isEmpty") && !call) return xset(v, "Bool", SW_P_CMP, "length(keys(%s)) == 0", r->s);
        return false;
    }
    if (!strcmp(t, "Text")) {
        if (!strcmp(m, "rawValue") && !call && cx->nen) {
            /* an enum's value is its text already */
            *v = *r;
            return true;
        }
        if (!strcmp(m, "count") && !call) return xset(v, "Int", SW_P_ATOM, "length(%s)", r->s);
        if (!strcmp(m, "isEmpty") && !call) {
            paren(r, SW_P_ADD);
            return xset(v, "Bool", SW_P_CMP, "%s == \"\"", r->s);
        }
        if (!strcmp(m, "lowercased") && call && !na) return xset(v, "Text", SW_P_ATOM, "lower(%s)", r->s);
        if (!strcmp(m, "padding") && call && na == 3 && !strcmp(a[0].lab, "toLength") && !strcmp(a[0].v.t, "Int") &&
            !strcmp(a[1].lab, "withPad") && !strcmp(a[1].v.s, "\" \"") && !strcmp(a[2].lab, "startingAt") &&
            !strcmp(a[2].v.s, "0")) {
            /* `s.padding(toLength: 5, withPad: " ", startingAt: 0)`: cut to 5, or spaces after it to 5 (a model tester's
               Swift series, walked ahead of round 1462) */
            XV n = a[0].v;
            paren(&n, SW_P_ADD);
            XV w = *r;
            paren(&w, SW_P_ATOM);
            return xset(v, "Text", SW_P_ADD, "%s[0..%s] + repeat(\" \", %s - length(%s))", w.s, n.s, n.s, r->s);
        }
        if (!strcmp(m, "uppercased") && call && !na) return xset(v, "Text", SW_P_ATOM, "upper(%s)", r->s);
        if (!strcmp(m, "trimmingCharacters") && call && na == 1) return xset(v, "Text", SW_P_ATOM, "trim(%s)", r->s);
        if ((!strcmp(m, "hasPrefix") || !strcmp(m, "hasSuffix")) && call && na == 1)
            return xset(v, "Bool", SW_P_ATOM, "%s(%s, %s)", m[3] == 'P' ? "starts_with" : "ends_with", r->s, a[0].v.s);
        if (!strcmp(m, "contains") && call && na == 1 && !strcmp(a[0].v.t, "Text"))
            return xset(v, "Bool", SW_P_ATOM, "contains(%s, %s)", r->s, a[0].v.s);
        if (!strcmp(m, "replacingOccurrences") && call && na == 2)
            return xset(v, "Text", SW_P_ATOM, "replace(%s, %s, %s)", r->s, a[0].v.s, a[1].v.s);
        if (!strcmp(m, "components") && call && na == 1 && !strcmp(a[0].lab, "separatedBy"))
            return xset(v, "Text[]", SW_P_ATOM, "split(%s, %s)", r->s, a[0].v.s);
        if (!strcmp(m, "split") && call && na == 3 && !strcmp(a[0].lab, "separator") && !strcmp(a[1].lab, "maxSplits") &&
            !strcmp(a[1].v.s, "1") && !strcmp(a[2].lab, "omittingEmptySubsequences") && !strcmp(a[2].v.s, "false") &&
            !strchr(r->s, '(') && a[0].v.s[0] == '"' && strlen(a[0].v.s) == 3) {
            /* `line.split(separator: ":", maxSplits: 1, omittingEmptySubsequences: false)`: before the first `:` and
               after it, or the whole line (a model tester's Swift series, walked ahead of round 1464) */
            char at[48];
            freshName(cx, "at", at, sizeof(at));
            if (!preAdd(cx, "let %s: Int = index_of(%s, %s);", at, r->s, a[0].v.s)) return false;
            addVs(cx, at, "Int", scopeEnd(cx, cx->line));
            XV w = *r;
            paren(&w, SW_P_ATOM);
            return xset(v, "Text[]", SW_P_ATOM, "if %s < 0 { [%s] } else { [%s[0..%s], %s[%s + 1..length(%s)]] }", at, r->s, w.s,
                        at, w.s, at, r->s);
        }
        if (!strcmp(m, "split") && call && na >= 1 && !strcmp(a[0].lab, "separator")) {
            bool keepEmpty = false;
            for (int i = 1; i < na; i++) {
                if (!strcmp(a[i].lab, "omittingEmptySubsequences") && !strcmp(a[i].v.s, "false")) keepEmpty = true;
                else if (strcmp(a[i].lab, "omittingEmptySubsequences")) return false;
            }
            if (!xset(v, "Text[]", SW_P_ATOM, "split(%s, %s)", r->s, a[0].v.s)) return false;
            if (keepEmpty) return true;
            /* Swift leaves out the empty pieces */
            if (!toPipe(cx, v, NULL)) return false;
            char st[200];
            snprintf(st, sizeof(st), "if %s != \"\" { @@ }", v->ev);
            return pipeWrap(v, st);
        }
        return false;
    }
    if (isList(t)) {
        char et[64];
        elemOf(t, et, sizeof(et));
        if (!strcmp(m, "count") && !call) return xset(v, "Int", SW_P_ATOM, "length(%s)", r->s);
        if (!strcmp(m, "isEmpty") && !call) return xset(v, "Bool", SW_P_CMP, "length(%s) == 0", r->s);
        if (!strcmp(m, "first") && !call) {
            if (!xset(v, et, SW_P_ATOM, "%s[0]", r->s)) return false;
            v->opt = true;
            snprintf(v->has, sizeof(v->has), "length(%s) > 0", r->s);
            return true;
        }
        if (!strcmp(m, "last") && !call) {
            if (!xset(v, et, SW_P_ATOM, "%s[length(%s) - 1]", r->s, r->s)) return false;
            v->opt = true;
            snprintf(v->has, sizeof(v->has), "length(%s) > 0", r->s);
            return true;
        }
        if (g_kt && !strcmp(m, "groupingBy") && call && na == 1 && a[0].v.clo && wordOnly(r->s) && g_p + 3 < g_lim &&
            tIs(g_p, ".") && tIs(g_p + 1, "eachCount") && tIs(g_p + 2, "(") && tIs(g_p + 3, ")")) {
            /* Kotlin's `xs.groupingBy { it.k }.eachCount()`: a map of counts, filled by a loop (a model tester's Kotlin
               series, walked ahead of round 1444) */
            char ev[48], gn[48];
            if (findTy(cx, et)) {
                char b[48];
                lowFirst(et, b, sizeof(b));
                freshName(cx, b, ev, sizeof(ev));
            } else freshName(cx, "x", ev, sizeof(ev));
            XV k;
            if (!xCloBody(cx, &a[0].v, et, ev, NULL, NULL, &k) || strcmp(k.t, "Text") || k.pipe || k.opt) return false;
            g_p += 4;
            bool chained = g_p < g_lim && tIs(g_p, ".");
            freshName(cx, cx->declName[0] && !chained ? cx->declName : "counts", gn, sizeof(gn));
            if (!preAdd(cx, "let %s: Map[Text, Int] = {}; loop %s in %s { %s[%s] = get(%s, %s, 0) + 1; }", gn, ev, r->s, gn,
                        k.s, gn, k.s))
                return false;
            addVs(cx, gn, "Map[Text, Int]", scopeEnd(cx, cx->line));
            cx->forms |= SW_F_MAP | SW_F_CLOSURE;
            return xset(v, "Map[Text, Int]", SW_P_ATOM, "%s", gn);
        }
        if ((!strcmp(m, "min") || !strcmp(m, "max")) && call && na == 1 && a[0].v.clo &&
            (!a[0].lab[0] || !strcmp(a[0].lab, "by"))) {
            /* `xs.max { a, b in a.n < b.n }`: the loop Swift runs, from the first item */
            bool mx = m[1] == 'a';
            if (!wordOnly(r->s)) return false;
            char bn[48], ev[48];
            freshName(cx, cx->declName[0] ? cx->declName : (mx ? "best" : "least"), bn, sizeof(bn));
            if (findTy(cx, et)) {
                char b[48];
                lowFirst(et, b, sizeof(b));
                freshName(cx, b, ev, sizeof(ev));
            } else freshName(cx, "x", ev, sizeof(ev));
            if (!strcmp(ev, bn)) freshName(cx, "item", ev, sizeof(ev));
            XV c;
            if (!xCloBody(cx, &a[0].v, et, mx ? bn : ev, et, mx ? ev : bn, &c) || strcmp(c.t, "Bool") || c.pipe || c.opt)
                return false;
            /* Swift's is nil for no items, where `xs[0]` would stop the program */
            char z[200];
            zeroOf(et, z, sizeof(z));
            if (!preAdd(cx, "let %s: %s = %s; if length(%s) > 0 { %s = %s[0]; } loop %s in %s { if %s { %s = %s; } }", bn, et, z,
                        r->s, bn, r->s, ev, r->s, c.s, bn, ev))
                return false;
            addVs(cx, bn, et, scopeEnd(cx, cx->line));
            cx->forms |= SW_F_CLOSURE;
            if (!xset(v, et, SW_P_ATOM, "%s", bn)) return false;
            v->opt = true;
            snprintf(v->has, sizeof(v->has), "length(%s) > 0", r->s);
            return true;
        }
        if ((!strcmp(m, "min") || !strcmp(m, "max")) && call && !na) {
            if (!xset(v, et, SW_P_ATOM, "%s_of(%s)", m, r->s)) return false;
            v->opt = true;
            snprintf(v->has, sizeof(v->has), "length(%s) > 0", r->s);
            return true;
        }
        if (!strcmp(m, "sorted") && call) {
            if (!na) return xset(v, t, SW_P_ATOM, "sorted(%s)", r->s);
            if (na == 1 && a[0].v.sym && !strcmp(a[0].v.s, ">")) return xset(v, t, SW_P_ATOM, "sorted_desc(%s)", r->s);
            if (na == 1 && a[0].v.sym && !strcmp(a[0].v.s, "<")) return xset(v, t, SW_P_ATOM, "sorted(%s)", r->s);
            if (na == 1 && a[0].v.clo) return xSortClo(cx, r, &a[0].v, v);
            return false;
        }
        if (!strcmp(m, "reversed") && call && !na) return xset(v, t, SW_P_ATOM, "reversed(%s)", r->s);
        if (!strcmp(m, "prefix") && call && na == 1 && !strcmp(a[0].v.t, "Int") && !a[0].lab[0])
            return xset(v, t, SW_P_ATOM, "%s[0..min_of([%s, length(%s)])]", r->s, a[0].v.s, r->s);
        if (!strcmp(m, "suffix") && call && na == 1 && !strcmp(a[0].v.t, "Int") && !a[0].lab[0]) {
            paren(&a[0].v, SW_P_ADD + 1);
            return xset(v, t, SW_P_ATOM, "%s[max_of([0, length(%s) - %s])..length(%s)]", r->s, r->s, a[0].v.s, r->s);
        }
        if (!strcmp(m, "dropFirst") && call && na <= 1) {
            const char *k = na ? a[0].v.s : "1";
            return xset(v, t, SW_P_ATOM, "%s[min_of([%s, length(%s)])..length(%s)]", r->s, k, r->s, r->s);
        }
        if (!strcmp(m, "joined") && call && g_kt && !strcmp(et, "Int") && !r->pipe &&
            ((na == 1 && !strcmp(a[0].lab, "separator")) || !na)) {
            /* Kotlin's `xs.joinToString(",")` of Ints: each as text first, in a loop before the line (a model tester's
               Kotlin series, walked ahead of round 1442) */
            char pn[48], ev[48];
            freshName(cx, cx->declName[0] ? cx->declName : "parts", pn, sizeof(pn));
            if (cx->declName[0]) {
                char b[48];
                snprintf(b, sizeof(b), "%sParts", cx->declName);
                freshName(cx, b, pn, sizeof(pn));
            }
            freshName(cx, "n", ev, sizeof(ev));
            if (!preAdd(cx, "let %s: Text[] = []; loop %s in %s { %s = %s + [int_to_text(%s)]; }", pn, ev, r->s, pn, pn, ev))
                return false;
            addVs(cx, pn, "Text[]", scopeEnd(cx, cx->line));
            cx->forms |= SW_F_FMT;
            return xset(v, "Text", SW_P_ATOM, "join(%s, %s)", pn, na ? a[0].v.s : "\"\"");
        }
        if (!strcmp(m, "joined") && call) {
            if (strcmp(et, "Text")) return false;
            if (!na) return xset(v, "Text", SW_P_ATOM, "join(%s, \"\")", r->s);
            if (na == 1 && !strcmp(a[0].lab, "separator")) return xset(v, "Text", SW_P_ATOM, "join(%s, %s)", r->s, a[0].v.s);
            return false;
        }
        if (!strcmp(m, "contains") && call && na == 1 && !a[0].v.clo)
            return xset(v, "Bool", SW_P_ATOM, "contains(%s, %s)", r->s, a[0].v.s);
        if ((!strcmp(m, "allSatisfy") || !strcmp(m, "contains")) && call && na == 1 && a[0].v.clo && !a[0].v.fnref[0] &&
            (!a[0].lab[0] || !strcmp(a[0].lab, "where")) && !r->pipe) {
            /* `xs.allSatisfy { $0.average >= 60 }` is `(all s in xs: ...)`, `xs.contains { ... }` `(any ...)` (a model
               tester's Swift series, walked ahead of round 1464) */
            char ev[48];
            if (findTy(cx, et)) {
                char b[48];
                lowFirst(et, b, sizeof(b));
                freshName(cx, b, ev, sizeof(ev));
            } else freshName(cx, "x", ev, sizeof(ev));
            XV c;
            if (!xCloBody(cx, &a[0].v, et, ev, NULL, NULL, &c) || strcmp(c.t, "Bool") || c.pipe || c.opt || cx->pre[0])
                return false;
            cx->forms |= SW_F_CLOSURE;
            return xset(v, "Bool", SW_P_ATOM, "(%s %s in %s: %s)", m[0] == 'a' ? "all" : "any", ev, r->s, c.s);
        }
        if (!strcmp(m, "first") && call && na == 1 && a[0].v.clo && !a[0].v.fnref[0] && !strcmp(a[0].lab, "where") &&
            wordOnly(r->s)) {
            /* `xs.first(where: { $0.average < 60 })`: the loop Swift runs, to the first that passes */
            char bn[48], fn[64], ev[48];
            freshName(cx, cx->declName[0] ? cx->declName : "found", bn, sizeof(bn));
            char fb[64];
            snprintf(fb, sizeof(fb), "%sFound", bn);
            freshName(cx, fb, fn, sizeof(fn));
            if (findTy(cx, et)) {
                char b[48];
                lowFirst(et, b, sizeof(b));
                freshName(cx, b, ev, sizeof(ev));
            } else freshName(cx, "x", ev, sizeof(ev));
            if (!strcmp(ev, bn)) freshName(cx, "item", ev, sizeof(ev));
            XV c;
            if (!xCloBody(cx, &a[0].v, et, ev, NULL, NULL, &c) || strcmp(c.t, "Bool") || c.pipe || c.opt) return false;
            char z[200];
            zeroOf(et, z, sizeof(z));
            if (!z[0]) return false;
            if (!preAdd(cx, "let %s: %s = %s; let %s: Bool = false; loop %s in %s { if %s { %s = %s; %s = true; break; } }", bn,
                        et, z, fn, ev, r->s, c.s, bn, ev, fn))
                return false;
            addVs(cx, bn, et, scopeEnd(cx, cx->line));
            addVs(cx, fn, "Bool", scopeEnd(cx, cx->line));
            cx->forms |= SW_F_CLOSURE;
            if (!xset(v, et, SW_P_ATOM, "%s", bn)) return false;
            v->opt = true;
            snprintf(v->has, sizeof(v->has), "%s", fn);
            return true;
        }
        if (!strcmp(m, "reduce") && call && na == 2 && a[1].v.sym && !strcmp(a[1].v.s, "+"))
            return xset(v, et, SW_P_ATOM, "sum(%s)", r->s);
        if (!strcmp(m, "reduce") && call && na == 2 && a[1].v.clo && !a[1].v.fnref[0] &&
            (!strcmp(a[0].v.s, "0") || !strcmp(a[0].v.s, "0.0"))) {
            /* `xs.reduce(0) { $0 + $1.pages }`: a total kept by a loop (a model tester's Swift series, walked ahead of
               round 1462) */
            const XV *f = &a[1].v;
            int from = f->cloFrom, to = f->cloTo;
            if (tIs(from, "return")) from++;
            const char *acc = f->ncp >= 1 ? f->cp[0] : "$0";
            if (to - from < 3 || !tIs(from, acc) || !tIs(from + 1, "+")) return false;
            for (int k = from + 2; k < to; k++)
                if (tIs(k, acc)) return false;
            XV f2 = *f;
            f2.cloFrom = from + 2;
            f2.ncp = 1;
            snprintf(f2.cp[0], sizeof(f2.cp[0]), "%s", f->ncp >= 2 ? f->cp[1] : "$1");
            char dn[48];
            snprintf(dn, sizeof(dn), "%s", cx->declName);
            *v = *r;
            if (!toPipe(cx, v, NULL) || !pipeStep(cx, v, "map", &f2) || !isNum(v->t)) return false;
            if (!strcmp(a[0].v.s, "0.0") && strcmp(v->t, "Real")) return false;
            char nm[48], keep[400], body[1300], st[1500], t[16];
            snprintf(t, sizeof(t), "%s", v->t);
            freshName(cx, dn[0] ? dn : "total", nm, sizeof(nm));
            snprintf(keep, sizeof(keep), "%s += %s;", nm, v->cur);
            const char *at = strstr(v->body, "@@");
            if (!at) return false;
            snprintf(body, sizeof(body), "%.*s%s%s", (int)(at - v->body), v->body, keep, at + 2);
            int w = snprintf(st, sizeof(st), "let %s: %s = %s; loop %s in %s { %s }", nm, t, !strcmp(t, "Real") ? "0.0" : "0",
                             v->ev, v->src, body);
            if (w < 0 || (size_t)w >= sizeof(st) || !preAdd(cx, "%s", st)) return false;
            addVs(cx, nm, t, scopeEnd(cx, cx->line));
            return xset(v, t, SW_P_ATOM, "%s", nm);
        }
        if (g_kt && !strcmp(m, "average") && call && !na && isNum(et))
            /* Kotlin's `xs.average()` (round 1394) */
            return xset(v, "Real", SW_P_MUL, !strcmp(et, "Real") ? "sum(%s) / real(length(%s))" : "real(sum(%s)) / real(length(%s))",
                        r->s, r->s);
        if (na == 1 && a[0].v.clo && (!strcmp(m, "map") || !strcmp(m, "filter") || !strcmp(m, "compactMap"))) {
            *v = *r;
            if (!toPipe(cx, v, NULL)) return false;
            return pipeStep(cx, v, m, &a[0].v);
        }
        return false;
    }
    return false;
}

/* arguments from the `(` at open: `label: value` or `value` */
static int xArgs(SCx *cx, int open, XArg *a, int max) {
    int close = closeOf(open);
    if (close < 0 || close > g_lim) return -1;
    int n = 0, i = open + 1;
    while (i < close) {
        int e = findTop(i, close, ",");
        if (e < 0) e = close;
        if (n >= max) return -1;
        a[n].lab[0] = '\0';
        int s = i;
        if (g_t[s].k == SW_K_ID && tIs(s + 1, ":") && s + 2 < e) {
            tokText(s, a[n].lab, sizeof(a[n].lab));
            s += 2;
        }
        char fr[48] = "";
        if (e - s == 1 && g_t[s].k == SW_K_ID) {
            tokText(s, fr, sizeof(fr));
            if (!findFn(cx, fr) || findVs(cx, fr)) fr[0] = '\0';
        } else if (e - s == 3 && tIs(s, "String") && tIs(s + 1, ".") && tIs(s + 2, "init"))
            snprintf(fr, sizeof(fr), "String.init");
        if (e - s == 1 && g_t[s].k == SW_K_OP && (tIs(s, ">") || tIs(s, "<") || tIs(s, "+"))) {
            xset(&a[n].v, "", SW_P_ATOM, "%.*s", (int)(g_t[s].b - g_t[s].a), g_t[s].a);
            a[n].v.sym = true;
        } else if (fr[0]) {
            /* a function passed by name: read only by `map`, `filter` and `compactMap` */
            xset(&a[n].v, "", SW_P_ATOM, "closure");
            a[n].v.clo = true;
            a[n].v.ncp = 1;
            a[n].v.cloFrom = a[n].v.cloTo = s;
            snprintf(a[n].v.cp[0], sizeof(a[n].v.cp[0]), "$0");
            snprintf(a[n].v.fnref, sizeof(a[n].v.fnref), "%s", fr);
        } else if (!xSub(cx, s, e, &a[n].v)) return -1;
        n++;
        i = e + 1;
    }
    g_p = close + 1;
    return n;
}

/* a closure literal at `{` */
static bool xClosure(int open, XV *v) {
    int close = closeOf(open);
    if (close < 0 || close > g_lim) return false;
    xset(v, "", SW_P_ATOM, "closure");
    v->clo = true;
    v->ncp = 0;
    int in = findTop(open + 1, close, "in");
    int from = open + 1;
    if (in > 0) {
        for (int k = open + 1; k < in; k++) {
            if (tIs(k, ",") || tIs(k, "(") || tIs(k, ")")) continue;
            if (g_t[k].k != SW_K_ID || v->ncp >= 2) return false;
            tokText(k, v->cp[v->ncp], sizeof(v->cp[0]));
            v->ncp++;
        }
        from = in + 1;
    }
    v->cloFrom = from;
    v->cloTo = close;
    g_p = close + 1;
    return true;
}

/* a string literal with `\(...)` parts */
static bool xString(SCx *cx, int i, XV *v) {
    const char *a = g_t[i].a, *b = g_t[i].b;
    char out[1300];
    SBuf o;
    binit(&o, out, sizeof(out));
    const char *lit = a;
    int parts = 0;
    bool any = false;
    for (const char *c = a; c < b; c++) {
        if (*c != '\\' || c + 1 >= b) continue;
        if (c[1] != '(') {
            c++;
            continue;
        }
        any = true;
        const char *e = c + 1;
        int d = 0;
        for (; e < b; e++) {
            if (*e == '"') {
                const char *se = swStrEnd(e, b + 1);
                if (!se) return false;
                e = se - 1;
                continue;
            }
            if (*e == '(') d++;
            else if (*e == ')' && --d == 0) break;
        }
        if (e >= b) return false;
        if (c > lit) {
            bputf(&o, "%s\"%.*s\"", parts++ ? ", " : "", (int)(c - lit), lit);
        }
        XV x;
        if (!xText(cx, c + 2, e, &x) || x.opt || x.pipe || x.clo) return false;
        bputf(&o, "%s%s", parts++ ? ", " : "", x.s);
        /* the parts' types, for a text made of them */
        if (strcmp(x.t, "Text") && strcmp(x.t, "Int") && strcmp(x.t, "Real") && strcmp(x.t, "Bool")) return false;
        lit = e + 1;
        c = e;
    }
    if (!any) return xset(v, "Text", SW_P_ATOM, "\"%.*s\"", (int)(b - a), a);
    if (b > lit) bputf(&o, "%s\"%.*s\"", parts++ ? ", " : "", (int)(b - lit), lit);
    if (!o.ok) return false;
    /* `parts` holds the pieces in println's words; as a value they are joined by `+` */
    xset(v, "Text", SW_P_ATOM, "%s", out);
    v->sym = true; /* an interpolation: println takes it as is */
    return true;
}

/* an interpolation's pieces joined into one text */
static bool interpText(SCx *cx, int i, XV *v) {
    const char *a = g_t[i].a, *b = g_t[i].b;
    char out[1300];
    SBuf o;
    binit(&o, out, sizeof(out));
    const char *lit = a;
    int parts = 0;
    for (const char *c = a; c < b; c++) {
        if (*c != '\\' || c + 1 >= b) continue;
        if (c[1] != '(') {
            c++;
            continue;
        }
        const char *e = c + 1;
        int d = 0;
        for (; e < b; e++) {
            if (*e == '(') d++;
            else if (*e == ')' && --d == 0) break;
        }
        if (e >= b) return false;
        if (c > lit) bputf(&o, "%s\"%.*s\"", parts++ ? " + " : "", (int)(c - lit), lit);
        XV x;
        if (!xText(cx, c + 2, e, &x) || x.opt || x.pipe || x.clo || !asText(&x)) return false;
        paren(&x, SW_P_MUL);
        bputf(&o, "%s%s", parts++ ? " + " : "", x.s);
        lit = e + 1;
        c = e;
    }
    if (b > lit) bputf(&o, "%s\"%.*s\"", parts++ ? " + " : "", (int)(b - lit), lit);
    if (!o.ok) return false;
    return xset(v, "Text", parts > 1 ? SW_P_ADD : SW_P_ATOM, "%s", out);
}

static bool xPost(SCx *cx, XV *v);

static bool xAtom(SCx *cx, XV *v) {
    if (atEnd()) return false;
    int i = g_p;
    STok *t = &g_t[i];
    if (t->k == SW_K_NUM) {
        g_p++;
        char s[64];
        int n = 0;
        for (const char *c = t->a; c < t->b && n < 60; c++)
            if (*c != '_') s[n++] = *c;
        s[n] = '\0';
        return xset(v, t->real ? "Real" : "Int", SW_P_ATOM, "%s", s);
    }
    if (t->k == SW_K_STR) {
        g_p++;
        size_t pl = strlen(cx->pre);
        int nv0 = cx->nv;
        if (!xString(cx, i, v)) return false;
        if (v->sym) {
            /* as a value, the pieces are joined: read once more, so once only */
            cx->pre[pl] = '\0';
            cx->nv = nv0;
            XV w;
            if (!interpText(cx, i, &w)) return false;
            *v = w;
        }
        return true;
    }
    if (tIs(i, "(")) {
        int c = closeOf(i);
        if (c < 0 || c > g_lim) return false;
        if (findTop(i + 1, c, ",") > 0) {
            xset(v, "", SW_P_ATOM, "tuple");
            v->tup = true;
            v->tupFrom = i + 1;
            v->tupTo = c;
            g_p = c + 1;
            return true;
        }
        XV in;
        if (!xSub(cx, i + 1, c, &in)) return false;
        g_p = c + 1;
        *v = in;
        if (v->rng || v->opt || v->pipe) return true;
        paren(v, SW_P_ATOM);
        return true;
    }
    if (tIs(i, "Set") && i + 5 < g_lim && tIs(i + 1, "<") && tIs(i + 3, ">") && tIs(i + 4, "(") && tIs(i + 5, ")")) {
        /* `Set<String>()` */
        char ty[64];
        if (!swType(cx, g_t[i].a, g_t[i + 3].b, ty, sizeof(ty))) return false;
        g_p = i + 6;
        return xset(v, ty, SW_P_ATOM, "[]");
    }
    if (tIs(i, "[")) {
        int c = closeOf(i);
        if (c < 0 || c > g_lim) return false;
        if (c + 2 < g_lim && tIs(c + 1, "(") && tIs(c + 2, ")")) {
            /* `[String: Int]()`, `[Int]()` */
            char ty[64];
            if (!swType(cx, g_t[i].a, g_t[c].b, ty, sizeof(ty))) return false;
            g_p = c + 3;
            return xset(v, ty, SW_P_ATOM, isMap(ty) ? "{}" : "[]");
        }
        if (c == i + 1) {
            g_p = c + 1;
            return xset(v, "", SW_P_ATOM, "[]");
        }
        if (c == i + 2 && tIs(i + 1, ":")) {
            g_p = c + 1;
            return xset(v, "", SW_P_ATOM, "{}");
        }
        /* a dictionary literal, `["a": 1]`, or a list */
        int col = findTop(i + 1, c, ":");
        char out[1300];
        SBuf o;
        binit(&o, out, sizeof(out));
        char et[64] = "";
        int k = i + 1;
        bput(&o, col > 0 ? "{" : "[");
        int n = 0;
        while (k < c) {
            int e = findTop(k, c, ",");
            if (e < 0) e = c;
            if (e == k) break; /* a trailing comma */
            XV x, y;
            if (col > 0) {
                int cc = findTop(k, e, ":");
                if (cc < 0 || !xSub(cx, k, cc, &x) || !xSub(cx, cc + 1, e, &y) || strcmp(x.t, "Text")) return false;
                bputf(&o, "%s%s: %s", n++ ? ", " : "", x.s, y.s);
                if (!et[0] || (!strcmp(et, "Int") && !strcmp(y.t, "Real"))) snprintf(et, sizeof(et), "%s", y.t);
            } else {
                if (!xSub(cx, k, e, &x) || x.opt || x.pipe) return false;
                bputf(&o, "%s%s", n++ ? ", " : "", x.s);
                if (!et[0] || (!strcmp(et, "Int") && !strcmp(x.t, "Real"))) snprintf(et, sizeof(et), "%s", x.t);
            }
            k = e + 1;
        }
        bput(&o, col > 0 ? "}" : "]");
        if (!o.ok || !et[0]) return false;
        g_p = c + 1;
        char ty[64];
        if (col > 0) snprintf(ty, sizeof(ty), "Map[Text, %s]", et);
        else snprintf(ty, sizeof(ty), "%s[]", et);
        return xset(v, ty, SW_P_ATOM, "%s", out);
    }
    if (tIs(i, "{")) return xClosure(i, v);
    if (tIs(i, ".") && g_t[i + 1].k == SW_K_ID && i + 1 < g_lim) {
        char cn[48];
        tokText(i + 1, cn, sizeof(cn));
        const char *raw = enumCase(cx, NULL, cn);
        if (raw && !(i + 2 < g_lim && tIs(i + 2, "("))) {
            /* an enum's case is its text */
            g_p = i + 2;
            cx->forms |= SW_F_ENUM;
            return xset(v, "Text", SW_P_ATOM, "%s", raw);
        }
        /* `.whitespaces` */
        g_p = i + 2;
        xset(v, "", SW_P_ATOM, "%.*s", (int)(g_t[i + 1].b - g_t[i + 1].a), g_t[i + 1].a);
        v->sym = true;
        return true;
    }
    if (t->k != SW_K_ID) return false;
    char nm[64];
    tokText(i, nm, sizeof(nm));
    if (!strcmp(nm, "true") || !strcmp(nm, "false")) {
        g_p++;
        return xset(v, "Bool", SW_P_ATOM, "%s", nm);
    }
    if (!strcmp(nm, "nil")) {
        g_p++;
        xset(v, "", SW_P_ATOM, "nil");
        v->nil = true;
        return true;
    }
    if (!strcmp(nm, "self")) {
        /* a method's record */
        SVar *sv = findVs(cx, "self");
        if (!sv || strcmp(sv->alias, "self")) return false;
        g_p++;
        return xset(v, sv->ty, SW_P_ATOM, "self");
    }
    if (isKeyword(i)) return false;
    SEnum *En = findEnum(cx, nm);
    if (En && i + 2 < g_lim && tIs(i + 1, ".") && g_t[i + 2].k == SW_K_ID) {
        char mn[48];
        tokText(i + 2, mn, sizeof(mn));
        const char *raw = enumCase(cx, En, mn);
        cx->forms |= SW_F_ENUM;
        if (raw && !(i + 3 < g_lim && tIs(i + 3, "("))) {
            g_p = i + 3;
            return xset(v, "Text", SW_P_ATOM, "%s", raw);
        }
        for (int k = 0; k < En->nfn; k++)
            if (!strcmp(En->fs[k], mn) && i + 3 < g_lim && tIs(i + 3, "(")) {
                g_p = i + 3;
                XArg *a = (XArg *)calloc(8, sizeof(XArg));
                if (!a) return false;
                int na = xArgs(cx, g_p, a, 8);
                bool ok = na >= 0 && xCall(cx, En->fa[k], a, na, v);
                free(a);
                return ok;
            }
        return false;
    }
    g_p++;
    if (at("(")) {
        XArg *a = (XArg *)calloc(8, sizeof(XArg));
        if (!a) return false;
        int na = xArgs(cx, g_p, a, 8);
        /* a trailing closure */
        if (na >= 0 && at("{") && na < 8) {
            a[na].lab[0] = '\0';
            if (!xClosure(g_p, &a[na].v)) na = -1;
            else na++;
        }
        bool ok = na >= 0 && xCall(cx, nm, a, na, v);
        free(a);
        return ok;
    }
    SVar *var = findVs(cx, nm);
    if (var) {
        if (var->alias[0]) {
            xset(v, var->ty, strchr(var->alias, ' ') ? SW_P_ADD : SW_P_ATOM, "%s", var->alias);
            paren(v, SW_P_ATOM);
            return true;
        }
        xset(v, var->ty, SW_P_ATOM, "%s", nm);
        if (var->has[0]) {
            v->opt = true;
            snprintf(v->has, sizeof(v->has), "%s", var->has);
        }
        return true;
    }
    return false;
}

/* postfix: `.m`, `.m(args)`, `[i]`, `!`, `?.`, a trailing closure */
static bool xPost(SCx *cx, XV *v) {
    if (!xAtom(cx, v)) return false;
    for (;;) {
        if (at("!") && !(g_p + 1 < g_lim && tIs(g_p + 1, "=")) && !(g_kt && g_p + 1 < g_lim && tIs(g_p + 1, "in"))) {
            /* `x!`, not `x != y` (the lexer gives `!=` whole), nor Kotlin's `x !in xs` */
            g_p++;
            unwrap(v);
            continue;
        }
        if (at("?") && g_p + 1 < g_lim && tIs(g_p + 1, ".")) {
            g_p++;
            unwrap(v);
            continue;
        }
        if (at(".") && g_p + 1 < g_lim && g_t[g_p + 1].k == SW_K_ID) {
            char m[48];
            tokText(g_p + 1, m, sizeof(m));
            g_p += 2;
            XArg *a = (XArg *)calloc(8, sizeof(XArg));
            if (!a) return false;
            int na = 0;
            bool call = false;
            if (at("(")) {
                call = true;
                na = xArgs(cx, g_p, a, 8);
            }
            if (na >= 0 && at("{") && na < 8) {
                call = true;
                a[na].lab[0] = '\0';
                if (!xClosure(g_p, &a[na].v)) na = -1;
                else na++;
            }
            XV r = *v;
            bool ok = na >= 0 && xMember(cx, &r, m, a, na, call, v);
            free(a);
            if (!ok) return false;
            continue;
        }
        if (at("[")) {
            int c = closeOf(g_p);
            if (c < 0 || c > g_lim) return false;
            int comma = findTop(g_p + 1, c, ",");
            XV k, d;
            bool dflt = false;
            if (comma > 0) {
                if (!tIs(comma + 1, "default") || !tIs(comma + 2, ":")) return false;
                if (!xSub(cx, g_p + 1, comma, &k) || !xSub(cx, comma + 3, c, &d)) return false;
                dflt = true;
            } else if (!xSub(cx, g_p + 1, c, &k)) return false;
            g_p = c + 1;
            if (v->pipe && !settle(cx, v, cx->declName)) return false;
            if (isMap(v->t)) {
                char vt[64];
                valOf(v->t, vt, sizeof(vt));
                if (strcmp(k.t, "Text")) return false;
                char m[300];
                snprintf(m, sizeof(m), "%s", v->s);
                if (dflt) {
                    xset(v, vt, SW_P_TERN, "if has(%s, %s) { %s[%s] } else { %s }", m, k.s, m, k.s, d.s);
                    v->dfl = true;
                    /* as a target: the map's entry, made first */
                    snprintf(v->has, sizeof(v->has), "if !has(%s, %s) { %s[%s] = %s; }", m, k.s, m, k.s, d.s);
                    snprintf(v->src, sizeof(v->src), "%s[%s]", m, k.s);
                    return true;
                }
                xset(v, vt, SW_P_ATOM, "%s[%s]", m, k.s);
                v->opt = true;
                snprintf(v->has, sizeof(v->has), "has(%s, %s)", m, k.s);
                continue;
            }
            if (isList(v->t) || !strcmp(v->t, "Text")) {
                char et[64];
                if (isList(v->t)) elemOf(v->t, et, sizeof(et));
                else snprintf(et, sizeof(et), "Text");
                if (strcmp(k.t, "Int")) return false;
                paren(v, SW_P_ATOM);
                char m[1300], lt[64];
                snprintf(m, sizeof(m), "%s", v->s);
                snprintf(lt, sizeof(lt), "%s", v->t);
                xset(v, k.rng ? lt : et, SW_P_ATOM, "%s[%s]", m, k.s);
                continue;
            }
            return false;
        }
        break;
    }
    return true;
}

static bool xUn(SCx *cx, XV *v) {
    if (pscalStackLow()) return false;
    if (at("!")) {
        g_p++;
        if (!xUn(cx, v) || strcmp(v->t, "Bool")) return false;
        paren(v, SW_P_UN);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "!%s", v->s);
        return xset(v, "Bool", SW_P_UN, "%s", tmp);
    }
    if (at("-")) {
        g_p++;
        if (!xUn(cx, v) || !isNum(v->t)) return false;
        paren(v, SW_P_UN);
        char tmp[1300], t[16];
        snprintf(tmp, sizeof(tmp), "-%s", v->s);
        snprintf(t, sizeof(t), "%s", v->t);
        return xset(v, t, SW_P_UN, "%s", tmp);
    }
    return xPost(cx, v);
}

static bool xMul(SCx *cx, XV *v) {
    if (!xUn(cx, v)) return false;
    while (at("*") || at("/") || at("%")) {
        char op = *g_t[g_p].a;
        g_p++;
        XV r;
        if (!xUn(cx, &r) || !isNum(v->t) || !isNum(r.t) || v->opt || r.opt) return false;
        const char *o = op == '*' ? "*" : op == '%' ? "%" : "/";
        char t[16];
        if (!strcmp(v->t, "Real") || !strcmp(r.t, "Real")) {
            if (op == '%') return false;
            asReal(v);
            asReal(&r);
            snprintf(t, sizeof(t), "Real");
        } else {
            snprintf(t, sizeof(t), "Int");
            /* Swift divides Ints whole; Aether's `/` gives a Real */
            if (op == '/') o = "div";
        }
        paren(v, SW_P_MUL);
        paren(&r, SW_P_MUL + 1);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s %s %s", v->s, o, r.s);
        if (!xset(v, t, SW_P_MUL, "%s", tmp)) return false;
    }
    return true;
}

static bool xAdd(SCx *cx, XV *v) {
    if (!xMul(cx, v)) return false;
    while (at("+") || at("-")) {
        char op = *g_t[g_p].a;
        g_p++;
        XV r;
        if (!xMul(cx, &r) || v->opt || r.opt || v->pipe || r.pipe) return false;
        char t[64];
        if (!strcmp(v->t, "Text") && !strcmp(r.t, "Text") && op == '+') snprintf(t, sizeof(t), "Text");
        else if (isList(v->t) && !strcmp(v->t, r.t) && op == '+') snprintf(t, sizeof(t), "%s", v->t);
        else if (isNum(v->t) && isNum(r.t)) {
            if (!strcmp(v->t, "Real") || !strcmp(r.t, "Real")) {
                asReal(v);
                asReal(&r);
            }
            snprintf(t, sizeof(t), "%s", v->t);
        } else return false;
        paren(v, SW_P_ADD);
        paren(&r, SW_P_ADD + 1);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s %c %s", v->s, op, r.s);
        if (!xset(v, t, SW_P_ADD, "%s", tmp)) return false;
    }
    return true;
}

static bool xRange(SCx *cx, XV *v) {
    if (!xAdd(cx, v)) return false;
    if (at("..<") || at("...") || at("..")) {
        bool incl = at("...");
        g_p++;
        XV r;
        if (!xAdd(cx, &r) || !isNum(v->t) || !isNum(r.t)) return false;
        char lo[160], hi[160], hiIn[160];
        if (strcmp(v->t, "Int") || strcmp(r.t, "Int")) {
            /* `10.0..<25.0`: a range of reals is a test, never a loop or an index (round 1416) */
            asReal(v);
            asReal(&r);
            snprintf(lo, sizeof(lo), "%s", v->s);
            snprintf(hi, sizeof(hi), "%s", r.s);
            if (!xset(v, "Real", SW_P_ATOM, "%s..%s", lo, hi)) return false;
            v->rng = true;
            snprintf(v->lo, sizeof(v->lo), "%s", lo);
            snprintf(v->hi, sizeof(v->hi), "%s", hi);
            snprintf(v->hiIn, sizeof(v->hiIn), "%s", incl ? hi : "");
            return true;
        }
        snprintf(lo, sizeof(lo), "%s", v->s);
        if (incl) {
            if (isIntLit(r.s)) snprintf(hi, sizeof(hi), "%ld", hintPlus(strtol(r.s, NULL, 10), 1));
            else {
                paren(&r, SW_P_ADD);
                snprintf(hi, sizeof(hi), "%s + 1", r.s);
            }
        } else snprintf(hi, sizeof(hi), "%s", r.s);
        snprintf(hiIn, sizeof(hiIn), "%s", incl ? r.s : "");
        xset(v, "Int", SW_P_ATOM, "%s..%s", lo, hi);
        v->rng = true;
        snprintf(v->lo, sizeof(v->lo), "%s", lo);
        snprintf(v->hi, sizeof(v->hi), "%s", hi);
        snprintf(v->hiIn, sizeof(v->hiIn), "%s", hiIn);
    }
    return true;
}

static bool xCoal(SCx *cx, XV *v) {
    if (pscalStackLow()) return false;
    if (!xRange(cx, v)) return false;
    if (at("??")) {
        g_p++;
        XV d;
        if (!xCoal(cx, &d) || !v->opt || d.opt || d.pipe) return false;
        /* `xs.min() ?? 0` of reals: the default is a real (round 1416) */
        if (!strcmp(v->t, "Real")) asReal(&d);
        else if (d.t[0] && strcmp(d.t, v->t) && !(isNum(v->t) && isNum(d.t))) return false;
        char tmp[1300], t[64];
        snprintf(t, sizeof(t), "%s", v->t);
        snprintf(tmp, sizeof(tmp), "if %s { %s } else { %s }", v->has, v->s, d.s);
        return xset(v, t, SW_P_TERN, "%s", tmp);
    }
    return true;
}

static bool xCmp(SCx *cx, XV *v) {
    if (!xCoal(cx, v)) return false;
    if (g_kt && (at("in") || (at("!") && g_p + 1 < g_lim && tIs(g_p + 1, "in")))) {
        /* Kotlin's `x in 0..100`, `k in m`, `x !in xs` (round 1394) */
        bool neg = at("!");
        g_p += neg ? 2 : 1;
        XV r;
        if (!xCoal(cx, &r) || v->opt || v->pipe || r.opt) return false;
        char tmp[1300];
        if (r.rng) {
            XV x = *v;
            paren(&x, SW_P_ADD);
            if (r.hiIn[0]) snprintf(tmp, sizeof(tmp), "%s >= %s && %s <= %s", x.s, r.lo, x.s, r.hiIn);
            else snprintf(tmp, sizeof(tmp), "%s >= %s && %s < %s", x.s, r.lo, x.s, r.hi);
            cx->forms |= SW_F_RANGE;
            return neg ? xset(v, "Bool", SW_P_UN, "!(%s)", tmp) : xset(v, "Bool", SW_P_AND, "%s", tmp);
        }
        if (r.pipe && !settle(cx, &r, "items")) return false;
        if (isMap(r.t)) snprintf(tmp, sizeof(tmp), "has(%s, %s)", r.s, v->s);
        else if (isList(r.t) || !strcmp(r.t, "Text")) snprintf(tmp, sizeof(tmp), "contains(%s, %s)", r.s, v->s);
        else return false;
        return xset(v, "Bool", neg ? SW_P_UN : SW_P_ATOM, neg ? "!%s" : "%s", tmp);
    }
    static const char *const ops[] = { "==", "!=", "<=", ">=", "<", ">", NULL };
    for (int i = 0; ops[i]; i++) {
        if (!at(ops[i])) continue;
        g_p++;
        XV r;
        if (!xCoal(cx, &r)) return false;
        bool eq = !strcmp(ops[i], "=="), ne = !strcmp(ops[i], "!=");
        /* `x == nil` */
        if ((eq || ne) && (r.nil || v->nil)) {
            XV *o = r.nil ? v : &r;
            if (!o->opt) return false;
            char h[300];
            snprintf(h, sizeof(h), "%s", o->has);
            bool simple = wordOnly(h) || (strchr(h, '(') && h[strlen(h) - 1] == ')' && !strchr(h, ' '));
            if (eq) return xset(v, "Bool", SW_P_UN, simple ? "!%s" : "!(%s)", h);
            return xset(v, "Bool", wordOnly(h) ? SW_P_ATOM : SW_P_CMP, "%s", h);
        }
        if (v->opt || r.opt || v->pipe || r.pipe) return false;
        if (isNum(v->t) && isNum(r.t) && strcmp(v->t, r.t)) {
            asReal(v);
            asReal(&r);
        } else if (strcmp(v->t, r.t)) return false;
        paren(v, SW_P_CMP + 1);
        paren(&r, SW_P_CMP + 1);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s %s %s", v->s, ops[i], r.s);
        return xset(v, "Bool", SW_P_CMP, "%s", tmp);
    }
    return true;
}

static bool xAnd(SCx *cx, XV *v) {
    if (!xCmp(cx, v)) return false;
    while (at("&&")) {
        g_p++;
        XV r;
        if (!xCmp(cx, &r) || strcmp(v->t, "Bool") || strcmp(r.t, "Bool")) return false;
        paren(v, SW_P_AND);
        paren(&r, SW_P_AND + 1);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s && %s", v->s, r.s);
        if (!xset(v, "Bool", SW_P_AND, "%s", tmp)) return false;
    }
    return true;
}

static bool xOr(SCx *cx, XV *v) {
    if (!xAnd(cx, v)) return false;
    while (at("||")) {
        g_p++;
        XV r;
        if (!xAnd(cx, &r) || strcmp(v->t, "Bool") || strcmp(r.t, "Bool")) return false;
        paren(v, SW_P_OR);
        paren(&r, SW_P_OR + 1);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s || %s", v->s, r.s);
        if (!xset(v, "Bool", SW_P_OR, "%s", tmp)) return false;
    }
    return true;
}

/* `c ? a : b` */
static bool xTern(SCx *cx, XV *v) {
    if (pscalStackLow()) return false;
    if (!xOr(cx, v)) return false;
    if (at("?")) {
        g_p++;
        int colon = findTop(g_p, g_lim, ":");
        if (colon < 0 || strcmp(v->t, "Bool")) return false;
        XV a, b;
        if (!xSub(cx, g_p, colon, &a)) return false;
        g_p = colon + 1;
        if (!xTern(cx, &b) || a.opt || b.opt) return false;
        if (isNum(a.t) && isNum(b.t) && strcmp(a.t, b.t)) {
            asReal(&a);
            asReal(&b);
        }
        if (strcmp(a.t, b.t) && !(a.s[0] == '[' && !a.t[0]) && !(b.s[0] == '[' && !b.t[0])) return false;
        char tmp[1300], t[64];
        snprintf(t, sizeof(t), "%s", a.t[0] ? a.t : b.t);
        snprintf(tmp, sizeof(tmp), "if %s { %s } else { %s }", v->s, a.s, b.s);
        return xset(v, t, SW_P_TERN, "%s", tmp);
    }
    return true;
}

static bool xE(SCx *cx, XV *v) { return xTern(cx, v); }

/* ---- statements ---- */

static bool xStmt(SCx *cx, int from, int to, SBuf *o);

/* statements from `from` to `to`, each on its own line or after a `;` */
static bool xStmts(SCx *cx, int from, int to, SBuf *o) {
    if (pscalStackLow()) return false;
    int i = from, n = 0;
    while (i < to) {
        if (tIs(i, ";")) {
            i++;
            continue;
        }
        int e = stmtEnd(i, to);
        if (e <= i) return false;
        if (n++) bput(o, " ");
        if (!xStmt(cx, i, e, o)) return false;
        i = e;
    }
    return o->ok;
}

/* `{ ... }` at open: its statements, in braces */
static bool xBlock(SCx *cx, int open, const char *binds, SBuf *o) {
    int close = closeOf(open);
    if (close < 0) return false;
    char in[1500];
    SBuf b;
    binit(&b, in, sizeof(in));
    if (!xStmts(cx, open + 1, close, &b)) return false;
    if (in[0] || (binds && *binds)) bputf(o, "{ %s%s%s }", binds ? binds : "", binds && *binds && in[0] ? " " : "", in);
    else bput(o, "{ }");
    return o->ok;
}

/* s is one `( ... )` from its first character to its last */
static bool wrappedWhole(const char *s) {
    size_t n = strlen(s);
    if (n < 2 || s[0] != '(' || s[n - 1] != ')') return false;
    int d = 0;
    bool q = false;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '"' && (i == 0 || s[i - 1] != '\\')) q = !q;
        if (q) continue;
        if (s[i] == '(') d++;
        else if (s[i] == ')' && --d == 0 && i != n - 1) return false;
    }
    return d == 0;
}

/* `has(counts, letter)`: one call, its parentheses around all the rest */
static bool callWhole(const char *s) {
    const char *p = s;
    while (*p && (isalnum((unsigned char)*p) || *p == '_')) p++;
    return p > s && *p == '(' && wrappedWhole(p);
}

/* a condition negated: `a == b` is `a != b`, `!c` is `c`, else `!(c)` */
static bool xNeg(SCx *cx, int from, int to, XV *v) {
    static const char *const ops[] = { "==", "!=", "<=", ">=", "<", ">", NULL };
    static const char *const neg[] = { "!=", "==", ">", "<", ">=", "<=", NULL };
    if (findTop(from, to, "&&") < 0 && findTop(from, to, "||") < 0 && findTop(from, to, "?") < 0 &&
        findTop(from, to, "??") < 0) {
        for (int i = 0; ops[i]; i++) {
            int k = findTop(from, to, ops[i]);
            if (k < 0) continue;
            XV l, r;
            if (!xSub(cx, from, k, &l) || !xSub(cx, k + 1, to, &r)) return false;
            if ((r.nil || l.nil) && (l.opt || r.opt)) {
                XV *op = r.nil ? &l : &r;
                bool simple = wordOnly(op->has) || (strchr(op->has, '(') && !strchr(op->has, ' ')) || callWhole(op->has);
                /* `x == nil` negated is `hasX` */
                if (!strcmp(ops[i], "==")) return xset(v, "Bool", wordOnly(op->has) ? SW_P_ATOM : SW_P_CMP, "%s", op->has);
                return xset(v, "Bool", SW_P_UN, simple ? "!%s" : "!(%s)", op->has);
            }
            if (l.opt || r.opt || l.pipe || r.pipe) return false;
            if (isNum(l.t) && isNum(r.t) && strcmp(l.t, r.t)) {
                asReal(&l);
                asReal(&r);
            } else if (strcmp(l.t, r.t)) return false;
            paren(&l, SW_P_CMP + 1);
            paren(&r, SW_P_CMP + 1);
            return xset(v, "Bool", SW_P_CMP, "%s %s %s", l.s, neg[i], r.s);
        }
        if (tIs(from, "!")) {
            XV x;
            if (!xSub(cx, from + 1, to, &x) || strcmp(x.t, "Bool")) return false;
            *v = x;
            return true;
        }
    }
    XV x;
    if (!xSub(cx, from, to, &x) || strcmp(x.t, "Bool")) return false;
    paren(&x, SW_P_UN);
    return xset(v, "Bool", SW_P_UN, "!%s", x.s);
}

/* an `if` or `guard` condition: parts joined by `,`, each a test or `let x = e`;
 * binds gets the `let`s the block starts with; scope is the bound names' last line */
/* A part of a condition made `let (n, nOk) = try_parse_int(parts[2]);` before the line, but the
 * parts before it come first in Swift (`guard parts.count == 3, let n = Int(parts[2])`): the
 * parse runs only when they hold. */
static bool orderPre(SCx *cx, size_t pl, SBuf *c, bool negate) {
    char added[700];
    snprintf(added, sizeof(added), "%s", cx->pre + pl);
    size_t al = strlen(added);
    while (al && added[al - 1] == ' ') added[--al] = '\0';
    const char *p = added;
    while (*p == ' ') p++;
    if (strncmp(p, "let (", 5)) return false;
    const char *cm = strchr(p + 5, ',');
    const char *cp = cm ? strchr(cm, ')') : NULL;
    if (!cm || !cp || strncmp(cp, ") = ", 4)) return false;
    const char *rest = cp + 4;
    size_t rl = strlen(rest);
    if (rl < 2 || rest[rl - 1] != ';' || memchr(rest, ';', rl - 1)) return false;
    char A[48], B[48], ty[64];
    snprintf(A, sizeof(A), "%.*s", (int)(cm - (p + 5)), p + 5);
    const char *bs = cm + 1;
    while (*bs == ' ') bs++;
    snprintf(B, sizeof(B), "%.*s", (int)(cp - bs), bs);
    if (!strncmp(rest, "try_parse_int(", 14)) snprintf(ty, sizeof(ty), "Int");
    else if (!strncmp(rest, "try_parse_real(", 15)) snprintf(ty, sizeof(ty), "Real");
    else {
        const char *lp = strchr(rest, '(');
        char fnm[48];
        if (!lp || lp - rest >= (long)sizeof(fnm)) return false;
        snprintf(fnm, sizeof(fnm), "%.*s", (int)(lp - rest), rest);
        SFn *F = findFn(cx, fnm);
        if (!F || !F->opt) return false;
        snprintf(ty, sizeof(ty), "%s", F->ret);
    }
    char ok[48], a2[48], b2[48], t[64], zero[64];
    freshName(cx, "fieldsOk", ok, sizeof(ok));
    snprintf(t, sizeof(t), "%sTry", A);
    freshName(cx, t, a2, sizeof(a2));
    snprintf(t, sizeof(t), "%sTryOk", A);
    freshName(cx, t, b2, sizeof(b2));
    zeroOf(ty, zero, sizeof(zero));
    cx->pre[pl] = '\0';
    bool good = negate ? preAdd(cx, "let %s: Bool = !(%s);", ok, c->s) : preAdd(cx, "let %s: Bool = %s;", ok, c->s);
    if (!good || !preAdd(cx, "let %s: %s = %s; let %s: Bool = false; if %s { let (%s, %s) = %.*s; %s = %s; %s = %s; }", A,
                         ty, zero, B, ok, a2, b2, (int)(rl - 1), rest, A, a2, B, b2))
        return false;
    addVs(cx, ok, "Bool", scopeEnd(cx, cx->line));
    c->u = 0;
    c->s[0] = '\0';
    bputf(c, negate ? "!%s" : "%s", ok);
    return c->ok;
}

static bool xCond(SCx *cx, int from, int to, bool negate, char *cond, size_t cn, char *binds, size_t bn, int scope) {
    SBuf c, b;
    binit(&c, cond, cn);
    binit(&b, binds, bn);
    int i = from, n = 0;
    int mark = cx->nv;
    while (i < to) {
        int e = findTop(i, to, ",");
        if (e < 0) e = to;
        XV x;
        if (tIs(i, "let") || tIs(i, "var")) {
            if (g_t[i + 1].k != SW_K_ID || !tIs(i + 2, "=")) return false;
            char nm[48], dn[48];
            tokText(i + 1, nm, sizeof(nm));
            snprintf(dn, sizeof(dn), "%s", cx->declName);
            snprintf(cx->declName, sizeof(cx->declName), "%s", nm);
            size_t pl = strlen(cx->pre);
            bool got = xSub(cx, i + 3, e, &x);
            snprintf(cx->declName, sizeof(cx->declName), "%s", dn);
            if (!got || !x.opt) return false;
            if (n && strlen(cx->pre) > pl && !orderPre(cx, pl, &c, negate)) return false;
            if (n++) bput(&c, negate ? " || " : " && ");
            bool simple = wordOnly(x.has) || (strchr(x.has, '(') && !strchr(x.has, ' ')) || wrappedWhole(x.has);
            if (negate) bputf(&c, simple ? "!%s" : "!(%s)", x.has);
            else bputf(&c, simple || !strchr(x.has, '|') ? "%s" : "(%s)", x.has);
            if (!strcmp(x.s, nm)) {
                /* `let (n, nOk) = try_parse_int(s);` came first: n is there */
                addVs(cx, nm, x.t, scopeEnd(cx, cx->line));
                cx->forms |= SW_F_OPT;
                i = e + 1;
                continue;
            }
            bputf(&b, "%slet %s: %s = %s;", b.u ? " " : "", nm, x.t, x.s);
            /* later parts read it as its value; the block reads the name */
            SVar *v = addVs(cx, nm, x.t, scope);
            if (v) {
                v->line = cx->line;
                snprintf(v->alias, sizeof(v->alias), "%s", strlen(x.s) < sizeof(v->alias) ? x.s : nm);
            }
            cx->forms |= SW_F_OPT;
        } else {
            size_t pl = strlen(cx->pre);
            if (negate) {
                if (!xNeg(cx, i, e, &x)) return false;
            } else if (!xSub(cx, i, e, &x) || strcmp(x.t, "Bool") || x.opt) return false;
            if (n && strlen(cx->pre) > pl && !orderPre(cx, pl, &c, negate)) return false;
            if (n++) {
                bput(&c, negate ? " || " : " && ");
                paren(&x, negate ? SW_P_OR + 1 : SW_P_AND + 1);
            }
            bput(&c, x.s);
        }
        i = e + 1;
    }
    /* the names are plain in the block */
    for (int k = mark; k < cx->nv; k++) cx->v[k].alias[0] = '\0';
    return n > 0 && c.ok && b.ok;
}

/* `if c { ... } else ...` on one line */
static bool xIf(SCx *cx, int from, int to, SBuf *o) {
    if (pscalStackLow()) return false;
    int ob = findTop(from + 1, to, "{");
    if (ob < 0) return false;
    int cb = closeOf(ob);
    if (cb < 0 || cb >= to + 1) return false;
    char cond[900], binds[600];
    int sl = g_lim;
    g_lim = ob;
    bool ok = xCond(cx, from + 1, ob, false, cond, sizeof(cond), binds, sizeof(binds), cx->line);
    g_lim = sl;
    if (!ok) return false;
    bputf(o, "if %s ", cond);
    if (!xBlock(cx, ob, binds, o)) return false;
    int k = cb + 1;
    if (k < to && tIs(k, "else")) {
        bput(o, " else ");
        if (tIs(k + 1, "if")) return xIf(cx, k + 1, to, o);
        if (!tIs(k + 1, "{")) return false;
        if (!xBlock(cx, k + 1, NULL, o)) return false;
        k = closeOf(k + 1) + 1;
    }
    return k == to && o->ok;
}

/* `guard c else { ... }` */
static bool xGuard(SCx *cx, int from, int to, SBuf *o) {
    int el = findTop(from + 1, to, "else");
    if (el < 0 || !tIs(el + 1, "{") || closeOf(el + 1) != to - 1) return false;
    char cond[900], binds[600];
    int sl = g_lim;
    g_lim = el;
    bool ok = xCond(cx, from + 1, el, true, cond, sizeof(cond), binds, sizeof(binds), scopeEnd(cx, cx->line));
    g_lim = sl;
    if (!ok) return false;
    bputf(o, "if %s ", cond);
    if (!xBlock(cx, el + 1, NULL, o)) return false;
    if (binds[0]) bputf(o, " %s", binds);
    cx->forms |= SW_F_GUARD;
    return o->ok;
}

/* `print(a, b)`, `print("\(x): \(y)")` */
static bool xPrint(SCx *cx, int from, int to, SBuf *o) {
    if (!tIs(from + 1, "(") || closeOf(from + 1) != to - 1) return false;
    int close = to - 1;
    char args[1300];
    SBuf b;
    binit(&b, args, sizeof(args));
    int i = from + 2, n = 0;
    bool nl = true;
    while (i < close) {
        int e = findTop(i, close, ",");
        if (e < 0) e = close;
        if (g_t[i].k == SW_K_ID && tIs(i + 1, ":")) {
            if (tIs(i, "terminator") && e == i + 3 && g_t[i + 2].k == SW_K_STR && g_t[i + 2].a == g_t[i + 2].b) nl = false;
            else return false;
            i = e + 1;
            continue;
        }
        XV x;
        if (e == i + 1 && g_t[i].k == SW_K_STR) {
            if (!xString(cx, i, &x)) return false;
        } else {
            if (!xSub(cx, i, e, &x) || x.opt || x.clo || x.tup || x.rng) return false;
            if (x.pipe && !settle(cx, &x, "items")) return false;
            if (x.pr == SW_P_TERN) paren(&x, SW_P_ATOM);
        }
        if (n++) bput(&b, ", \" \", ");
        bput(&b, x.s);
        i = e + 1;
    }
    if (!n) bput(&b, "\"\"");
    if (!b.ok) return false;
    bputf(o, "fx { %s(%s); }", nl ? "println" : "print", args);
    cx->forms |= SW_F_PRINT;
    return o->ok;
}

/* a record built from a tuple: `(a, b)` for `T { x; y }` is `new T { x: a, y: b }` */
static bool tupleRecord(SCx *cx, XV *tu, const char *ty, XV *v) {
    STy *T = findTy(cx, ty);
    if (!T || !tu->tup) return false;
    char lit[1300];
    SBuf b;
    binit(&b, lit, sizeof(lit));
    bputf(&b, "new %s { ", ty);
    int i = tu->tupFrom, f = 0;
    while (i < tu->tupTo) {
        int e = findTop(i, tu->tupTo, ",");
        if (e < 0) e = tu->tupTo;
        if (f >= T->nf) return false;
        int s = i;
        if (g_t[s].k == SW_K_ID && tIs(s + 1, ":")) s += 2;
        XV x;
        if (!xSub(cx, s, e, &x) || x.opt || x.pipe) return false;
        if (!strcmp(T->ft[f], "Real")) asReal(&x);
        bputf(&b, "%s%s: %s", f ? ", " : "", T->fn[f], x.s);
        f++;
        i = e + 1;
    }
    bput(&b, " }");
    if (f != T->nf || !b.ok) return false;
    return xset(v, ty, SW_P_ATOM, "%s", lit);
}

/* a Swift type for a declaration, `T?` and `(a: T, b: U)?` too; a tuple
 * becomes a record type named after the variable, declared in tdecl */
static bool declType(SCx *cx, int from, int to, const char *var, char *ty, size_t tn, bool *optional, char *tdecl,
                     size_t dn) {
    *optional = false;
    tdecl[0] = '\0';
    if (to > from && tIs(to - 1, "?")) {
        *optional = true;
        to--;
    }
    if (to <= from) return false;
    if (tIs(from, "(") && closeOf(from) == to - 1) {
        /* a named tuple */
        char nm[48];
        capFirst(var, nm, sizeof(nm));
        if (findTy(cx, nm) || cx->nty >= 24) return false;
        STy *T = &cx->ty[cx->nty];
        memset(T, 0, sizeof(*T));
        snprintf(T->name, sizeof(T->name), "%s", nm);
        SBuf d;
        binit(&d, tdecl, dn);
        bputf(&d, "type %s {", nm);
        int i = from + 1, e;
        while (i < to - 1) {
            e = findTop(i, to - 1, ",");
            if (e < 0) e = to - 1;
            if (g_t[i].k != SW_K_ID || !tIs(i + 1, ":") || T->nf >= 16) return false;
            tokText(i, T->fn[T->nf], sizeof(T->fn[0]));
            if (!swType(cx, g_t[i + 2].a, g_t[e - 1].b, T->ft[T->nf], sizeof(T->ft[0]))) return false;
            bputf(&d, " %s: %s;", T->fn[T->nf], T->ft[T->nf]);
            T->nf++;
            i = e + 1;
        }
        bput(&d, " }");
        if (!d.ok || !T->nf) return false;
        cx->nty++;
        snprintf(ty, tn, "%s", nm);
        return true;
    }
    return swType(cx, g_t[from].a, g_t[to - 1].b, ty, tn);
}

/* `let x = e`, `var x: T = e`, `var best: (a: T)? = nil` */
static bool xDecl(SCx *cx, int from, int to, SBuf *o) {
    int i = from + 1;
    if (g_t[i].k != SW_K_ID || isKeyword(i)) return false;
    char nm[48];
    tokText(i, nm, sizeof(nm));
    int eq = findTop(i + 1, to, "=");
    char ty[64] = "", tdecl[400] = "";
    bool optional = false;
    if (tIs(i + 1, ":")) {
        if (!declType(cx, i + 2, eq > 0 ? eq : to, nm, ty, sizeof(ty), &optional, tdecl, sizeof(tdecl))) return false;
    } else if (eq != i + 1) return false;
    snprintf(cx->declName, sizeof(cx->declName), "%s", nm);
    XV x;
    bool have = false;
    if (eq > 0) {
        if (!xSub(cx, eq + 1, to, &x)) return false;
        have = true;
    }
    cx->forms |= SW_F_DECL;
    if (tdecl[0]) bputf(o, "%s ", tdecl);
    if (have && x.tup) {
        XV r;
        if (!ty[0] || !tupleRecord(cx, &x, ty, &r)) return false;
        x = r;
    }
    if (have && !x.nil && !x.opt && !x.pipe && !x.t[0]) {
        /* `[]`, `[:]` */
        if (!ty[0]) return false;
        if (!strcmp(x.s, "{}") && !isMap(ty)) return false;
        if (!strcmp(x.s, "[]") && !isList(ty)) return false;
    }
    char xt[64];
    if (have && x.pipe) snprintf(xt, sizeof(xt), "%s[]", x.t);
    else snprintf(xt, sizeof(xt), "%s", have ? x.t : "");
    if (xt[0] && !ty[0]) snprintf(ty, sizeof(ty), "%s", xt);
    if (have && x.opt && !optional) optional = true;
    if (!ty[0]) return false;
    if (xt[0] && strcmp(ty, xt)) {
        if (!strcmp(ty, "Real") && !strcmp(x.t, "Int")) asReal(&x);
        else return false;
    }
    if (isMap(ty) || (isList(ty) && x.s[0] == '[')) cx->forms |= isMap(ty) ? SW_F_MAP : SW_F_LIST;
    char zero[64];
    zeroOf(ty, zero, sizeof(zero));
    if (optional && have && x.opt && !strcmp(x.s, nm)) {
        /* `let n = Int(s)`: `let (n, nOk) = try_parse_int(s);` says it all */
        SVar *v = addVs(cx, nm, ty, scopeEnd(cx, cx->line));
        if (v) snprintf(v->has, sizeof(v->has), "%s", x.has);
        return o->ok;
    }
    if (optional) {
        char hn[48], hb[64];
        snprintf(hb, sizeof(hb), "has%c%s", toupper((unsigned char)nm[0]), nm + 1);
        freshName(cx, hb, hn, sizeof(hn));
        cx->forms |= SW_F_OPT;
        if (!have || x.nil) bputf(o, "let %s: %s = %s; let %s: Bool = false;", nm, ty, zero, hn);
        else if (x.opt) bputf(o, "let %s: Bool = %s; let %s: %s = %s; if %s { %s = %s; }", hn, x.has, nm, ty, zero, hn, nm, x.s);
        else bputf(o, "let %s: %s = %s; let %s: Bool = true;", nm, ty, x.s, hn);
        SVar *v = addVs(cx, nm, ty, scopeEnd(cx, cx->line));
        addVs(cx, hn, "Bool", scopeEnd(cx, cx->line));
        if (v) snprintf(v->has, sizeof(v->has), "%s", hn);
        return o->ok;
    }
    char made[64];
    snprintf(made, sizeof(made), "let %s: ", nm);
    const char *mp = have && !x.pipe ? strstr(cx->pre, made) : NULL;
    if (mp && (mp == cx->pre || mp[-1] == ' ')) {
        /* `let best = xs.max { ... }!`: the loop before the line made `best` */
        if (strcmp(x.s, nm)) bputf(o, "%s = %s;", nm, x.s);
        addVs(cx, nm, ty, scopeEnd(cx, cx->line));
        return o->ok;
    }
    if (!have) bputf(o, "let %s: %s = %s;", nm, ty, zero);
    else if (x.pipe) {
        char st[1500];
        if (!pipeInto(cx, &x, nm, true, st, sizeof(st))) return false;
        bput(o, st);
        cx->forms |= SW_F_CLOSURE;
    } else bputf(o, "let %s: %s = %s;", nm, ty, x.s);
    addVs(cx, nm, ty, scopeEnd(cx, cx->line));
    return o->ok;
}

/* `x = e`, `x += e`, `m[k, default: 0] += 1`, `best = (a, b)` */
static bool xAssign(SCx *cx, int from, int to, int op, SBuf *o) {
    char ops[4];
    tokText(op, ops, sizeof(ops));
    XV l, r;
    if (!xSub(cx, from, op, &l)) return false;
    if (!xSub(cx, op + 1, to, &r)) return false;
    char target[300];
    if (l.dfl) {
        bputf(o, "%s ", l.has);
        snprintf(target, sizeof(target), "%s", l.src);
        cx->forms |= SW_F_MAP;
    } else snprintf(target, sizeof(target), "%s", l.s);
    /* an optional variable */
    SVar *ov = NULL;
    if (l.opt && wordOnly(l.s)) {
        ov = findVs(cx, l.s);
        if (ov && !ov->has[0]) ov = NULL;
    }
    if (r.nil) {
        if (!ov || strcmp(ops, "=")) return false;
        bputf(o, "%s = false;", ov->has);
        return o->ok;
    }
    if (r.tup) {
        XV rr;
        if (!tupleRecord(cx, &r, l.t, &rr)) return false;
        r = rr;
    }
    if (r.pipe) {
        if (strcmp(ops, "=")) {
            if (!settle(cx, &r, "items")) return false;
        } else {
            char st[1500];
            if (!pipeInto(cx, &r, target, false, st, sizeof(st))) return false;
            bput(o, st);
            return o->ok;
        }
    }
    if (r.opt) return false;
    if (isNum(l.t) && isNum(r.t) && strcmp(l.t, r.t)) {
        if (!strcmp(l.t, "Real")) asReal(&r);
        else return false;
    } else if (r.t[0] && strcmp(l.t, r.t)) return false;
    if (!strcmp(ops, "/=") && !strcmp(l.t, "Int")) {
        paren(&r, SW_P_MUL + 1);
        bputf(o, "%s = %s div %s;", target, target, r.s);
    } else if (!strcmp(ops, "+=") && isList(l.t)) bputf(o, "%s = %s + %s;", target, target, r.s);
    else bputf(o, "%s %s %s;", target, ops, r.s);
    if (ov) bputf(o, " %s = true;", ov->has);
    return o->ok;
}

/* `xs.append(x)`, `xs.sort()`, `f(a)` */
static bool xCallStmt(SCx *cx, int from, int to, SBuf *o) {
    /* the last `.m(...)` */
    if (tIs(to - 1, ")")) {
        int open = -1;
        for (int k = to - 1, d = 0; k >= from; k--) {
            if (isClose(k)) d++;
            else if (isOpen(k) && --d == 0) {
                open = k;
                break;
            }
        }
        if (open > from + 1 && tIs(open - 2, ".") && g_t[open - 1].k == SW_K_ID) {
            char m[32];
            tokText(open - 1, m, sizeof(m));
            XV r;
            if (!strcmp(m, "append") || !strcmp(m, "sort") || !strcmp(m, "removeAll") ||
                (!strcmp(m, "insert") && findTop(open + 1, to - 1, ",") < 0)) {
                if (!xSub(cx, from, open - 2, &r) || !isList(r.t)) return false;
                if (r.dfl) {
                    /* `m[k, default: []].append(x)`: the entry made first, then the entry itself */
                    bputf(o, "%s ", r.has);
                    snprintf(r.s, sizeof(r.s), "%s", r.src);
                    r.dfl = false;
                    cx->forms |= SW_F_MAP;
                }
                if (!strcmp(m, "removeAll") && open + 1 == to - 1) {
                    bputf(o, "%s = [];", r.s);
                    return o->ok;
                }
                if (!strcmp(m, "sort") && open + 1 == to - 1) {
                    bputf(o, "%s = sorted(%s);", r.s, r.s);
                    return o->ok;
                }
                if (!strcmp(m, "insert")) {
                    /* a set's `seen.insert(x)` (Kotlin's `seen.add(x)`): put only when it is not there (a model
                       tester's Kotlin series, walked ahead of round 1442) */
                    XV x;
                    if (r.dfl || !wordOnly(r.s)) return false;
                    if (!xSub(cx, open + 1, to - 1, &x) || x.opt || x.pipe || x.clo || strchr(x.s, '(')) return false;
                    char et[64];
                    elemOf(r.t, et, sizeof(et));
                    if (strcmp(et, x.t)) return false;
                    bputf(o, "if !contains(%s, %s) { %s = %s + [%s]; }", r.s, x.s, r.s, r.s, x.s);
                    cx->forms |= SW_F_METHOD;
                    return o->ok;
                }
                if (!strcmp(m, "append")) {
                    int s = open + 1;
                    bool many = false;
                    if (tIs(s, "contentsOf") && tIs(s + 1, ":")) {
                        s += 2;
                        many = true;
                    }
                    XV x;
                    if (!xSub(cx, s, to - 1, &x) || x.opt) return false;
                    if (x.pipe && !settle(cx, &x, "items")) return false;
                    char et[64];
                    elemOf(r.t, et, sizeof(et));
                    if (!many && !strcmp(et, "Real")) asReal(&x);
                    bputf(o, many ? "%s = %s + %s;" : "%s = %s + [%s];", r.s, r.s, x.s);
                    cx->forms |= SW_F_METHOD;
                    return o->ok;
                }
                return false;
            }
        }
    }
    XV v;
    if (!xSub(cx, from, to, &v) || v.opt || v.pipe || v.clo) return false;
    bputf(o, "%s;", v.s);
    return o->ok;
}

/* `switch s { case ...: ... default: ... }` as an if chain */
static bool xSwitch(SCx *cx, int from, int to, SBuf *o) {
    int ob = findTop(from + 1, to, "{");
    if (ob < 0) return false;
    int cb = closeOf(ob);
    if (cb < 0) return false;
    /* the subject: one value, or a tuple of them */
    XV subj[4];
    int ns = 0;
    if (tIs(from + 1, "(") && closeOf(from + 1) == ob - 1 && findTop(from + 2, ob - 1, ",") > 0) {
        int i = from + 2;
        while (i < ob - 1) {
            int e = findTop(i, ob - 1, ",");
            if (e < 0) e = ob - 1;
            if (ns >= 4 || !xSub(cx, i, e, &subj[ns])) return false;
            ns++;
            i = e + 1;
        }
    } else {
        if (!xSub(cx, from + 1, ob, &subj[0]) || subj[0].opt || subj[0].pipe) return false;
        ns = 1;
    }
    for (int k = 0; k < ns; k++)
        if (strchr(subj[k].s, '(') && !subj[k].opt && !subj[k].pipe && subj[k].t[0]) {
            /* `switch Int(average) {`: worked out once, before the tests (a model tester's Swift series, walked ahead
               of round 1464) */
            char nm[48];
            freshName(cx, "value", nm, sizeof(nm));
            bputf(o, "let %s: %s = %s; ", nm, subj[k].t, subj[k].s);
            addVs(cx, nm, subj[k].t, scopeEnd(cx, cx->line));
            xset(&subj[k], subj[k].t, SW_P_ATOM, "%s", nm);
        }
    int i = ob + 1, arms = 0;
    bool dflt = false;
    while (i < cb) {
        bool isDef = tIs(i, "default");
        if (!isDef && !tIs(i, "case")) return false;
        int colon = findTop(i + 1, cb, ":");
        if (colon < 0) return false;
        /* the arm's body runs to the next `case` or `default` */
        int e = colon + 1;
        for (int d = 0; e < cb; e++) {
            if (d == 0 && (tIs(e, "case") || tIs(e, "default"))) break;
            if (isOpen(e)) d++;
            else if (isClose(e)) d--;
        }
        char cond[900] = "";
        if (!isDef) {
            SBuf c;
            binit(&c, cond, sizeof(cond));
            int wh = findTop(i + 1, colon, "where");
            int pe = wh > 0 ? wh : colon;
            int mark = cx->nv;
            int alts = 0;
            int k = i + 1;
            while (k < pe) {
                int ae = ns == 1 ? findTop(k, pe, ",") : -1;
                if (ae < 0) ae = pe;
                char one[400] = "";
                SBuf a;
                binit(&a, one, sizeof(one));
                if (ae == k + 1 && tIs(k, "_")) {
                    /* anything */
                } else if (tIs(k, "let") && ae == k + 2 && g_t[k + 1].k == SW_K_ID && ns == 1) {
                    char nm[48];
                    tokText(k + 1, nm, sizeof(nm));
                    bindAlias(cx, nm, subj[0].t, subj[0].s);
                } else if (ns > 1 && tIs(k, "(") && closeOf(k) == ae - 1) {
                    int q = k + 1, si = 0, put = 0;
                    while (q < ae - 1) {
                        int qe = findTop(q, ae - 1, ",");
                        if (qe < 0) qe = ae - 1;
                        if (si >= ns) return false;
                        if (!(qe == q + 1 && tIs(q, "_"))) {
                            XV pv;
                            if (!xSub(cx, q, qe, &pv) || strcmp(pv.t, subj[si].t)) return false;
                            bputf(&a, "%s%s == %s", put++ ? " && " : "", subj[si].s, pv.s);
                        }
                        si++;
                        q = qe + 1;
                    }
                } else if (ns == 1 && ae - k >= 2 && (tIs(ae - 1, "...") || tIs(k, "...") || tIs(k, "..<"))) {
                    /* `case 3...:`, `case ..<0:` */
                    XV pv;
                    bool low = tIs(ae - 1, "...");
                    if (low ? !xSub(cx, k, ae - 1, &pv) : !xSub(cx, k + 1, ae, &pv)) return false;
                    if (strcmp(pv.t, subj[0].t) && !(!strcmp(subj[0].t, "Real") && !strcmp(pv.t, "Int"))) return false;
                    bputf(&a, "%s %s %s", subj[0].s, low ? ">=" : tIs(k, "...") ? "<=" : "<", pv.s);
                } else if (ns == 1) {
                    XV pv;
                    if (!xSub(cx, k, ae, &pv)) return false;
                    if (pv.rng) {
                        if (pv.hiIn[0]) bputf(&a, "%s >= %s && %s <= %s", subj[0].s, pv.lo, subj[0].s, pv.hiIn);
                        else bputf(&a, "%s >= %s && %s < %s", subj[0].s, pv.lo, subj[0].s, pv.hi);
                    } else {
                        if (strcmp(pv.t, subj[0].t)) return false;
                        bputf(&a, "%s == %s", subj[0].s, pv.s);
                    }
                } else return false;
                if (one[0]) {
                    if (alts++) bput(&c, " || ");
                    bput(&c, one);
                }
                k = ae + 1;
            }
            if (wh > 0) {
                XV w;
                if (!xSub(cx, wh + 1, colon, &w) || strcmp(w.t, "Bool")) return false;
                if (cond[0]) {
                    char tmp[900];
                    snprintf(tmp, sizeof(tmp), "(%s) && ", cond);
                    snprintf(cond, sizeof(cond), "%s", tmp);
                    paren(&w, SW_P_AND + 1);
                    size_t u = strlen(cond);
                    snprintf(cond + u, sizeof(cond) - u, "%s", w.s);
                } else snprintf(cond, sizeof(cond), "%s", w.s);
            } else if (alts > 1 && !cond[0]) return false;
            /* the arm's statements; a lone `break` does nothing */
            char body[1300];
            SBuf bb;
            binit(&bb, body, sizeof(body));
            if (!(e == colon + 2 && tIs(colon + 1, "break")) && !xStmts(cx, colon + 1, e, &bb)) return false;
            dropAliases(cx, mark);
            if (!cond[0]) {
                isDef = true;
                snprintf(cond, sizeof(cond), "%s", body);
                /* `case _:` is the default */
                if (arms) bputf(o, " else { %s }", body);
                else bputf(o, "%s", body);
                dflt = true;
                i = e;
                continue;
            }
            if (dflt) return false;
            bputf(o, "%sif %s { %s }", arms ? " else " : "", cond, body);
            arms++;
        } else {
            char body[1300];
            SBuf bb;
            binit(&bb, body, sizeof(body));
            if (!(e == colon + 2 && tIs(colon + 1, "break")) && !xStmts(cx, colon + 1, e, &bb)) return false;
            if (dflt) return false;
            if (arms) bputf(o, " else { %s }", body);
            else bput(o, body);
            dflt = true;
        }
        i = e;
    }
    if (cb + 1 != to) return false;
    cx->forms |= SW_F_SWITCH;
    return arms > 0 && o->ok;
}

/* `return e` in the function the line is in */
static bool xReturn(SCx *cx, int from, int to, SBuf *o) {
    if (from + 1 == to) {
        bput(o, "ret;");
        return o->ok;
    }
    XV x;
    SFn *F = cx->curFn >= 0 ? &cx->f[cx->curFn] : NULL;
    if (F && F->opt) {
        /* `return (c ? Rating(...) : nil)` (Kotlin's `return if (c) Rating(...) else null`): `if c { ret (v, true); }
           ret (zero, false);` (a model tester's Kotlin series, walked ahead of round 1444) */
        int s0 = from + 1, s1 = to;
        if (tIs(s0, "(") && closeOf(s0) == s1 - 1) {
            s0++;
            s1--;
        }
        int q = findTop(s0, s1, "?");
        int c = q > s0 ? findTop(q + 1, s1, ":") : -1;
        if (q > s0 && c > q + 1 && (c + 2 == s1 && tIs(c + 1, "nil"))) {
            XV cv, xv;
            if (!xSub(cx, s0, q, &cv) || strcmp(cv.t, "Bool") || cv.opt || cv.pipe) return false;
            if (!xSub(cx, q + 1, c, &xv) || xv.opt || xv.nil || xv.tup) return false;
            if (xv.pipe && !settle(cx, &xv, "items")) return false;
            if (!strcmp(F->ret, "Real")) asReal(&xv);
            if (strcmp(xv.t, F->ret)) return false;
            char zero[64];
            zeroOf(F->ret, zero, sizeof(zero));
            cx->forms |= SW_F_OPT | SW_F_FUN;
            bputf(o, "if %s { ret (%s, true); } ret (%s, false);", cv.s, xv.s, zero);
            return o->ok;
        }
    }
    if (!xSub(cx, from + 1, to, &x)) return false;
    if (F && F->opt) {
        if (x.tup) return false;
        /* a function that gives `T?` gives a pair */
        char zero[64];
        zeroOf(F->ret, zero, sizeof(zero));
        cx->forms |= SW_F_OPT | SW_F_FUN;
        if (x.nil) bputf(o, "ret (%s, false);", zero);
        else if (x.opt) bputf(o, "ret (if %s { %s } else { %s }, %s);", x.has, x.s, zero, x.has);
        else {
            if (x.pipe && !settle(cx, &x, "items")) return false;
            if (!strcmp(F->ret, "Real")) asReal(&x);
            bputf(o, "ret (%s, true);", x.s);
        }
        return o->ok;
    }
    if (x.tup) {
        /* `return (lo, hi)` for `-> (lo: Double, hi: Double)`: the record (round 1416); it was `ret tuple;` */
        XV r;
        if (!F || !tupleRecord(cx, &x, F->ret, &r)) return false;
        x = r;
    }
    if (x.opt || x.nil) return false;
    if (x.pipe && !settle(cx, &x, "items")) return false;
    if (F && !strcmp(F->ret, "Real")) asReal(&x);
    bputf(o, "ret %s;", x.s);
    cx->forms |= SW_F_FUN;
    return o->ok;
}

/* `for x in xs { ... }` on one line, or its head */
static bool xForHead(SCx *cx, int from, int ob, int scope, SBuf *o, char *binds, size_t bn) {
    if (pscalStackLow()) return false;
    int in = findTop(from + 1, ob, "in");
    if (in < 0) return false;
    int wh = findTop(in + 1, ob, "where");
    if (wh > 0) {
        /* `for x in xs where c {`: the loop, and `if !c { continue; }` first in it (a model tester's Swift series, walked
           ahead of round 1464) */
        if (!xForHead(cx, from, wh, scope, o, binds, bn)) return false;
        int sl = g_lim;
        g_lim = ob;
        XV c;
        size_t pl = strlen(cx->pre);
        bool ok = xNeg(cx, wh + 1, ob, &c) && !c.opt && !c.pipe && strlen(cx->pre) == pl;
        g_lim = sl;
        if (!ok) return false;
        size_t bl = strlen(binds);
        int r = snprintf(binds + bl, bn - bl, "%sif %s { continue; }", bl ? " " : "", c.s);
        return r > 0 && (size_t)r < bn - bl;
    }
    binds[0] = '\0';
    char p1[48] = "", p2[48] = "";
    bool pair = false;
    if (in == from + 2 && g_t[from + 1].k == SW_K_ID) tokText(from + 1, p1, sizeof(p1));
    else if (tIs(from + 1, "(") && in == from + 6 && tIs(from + 3, ",") && tIs(from + 5, ")")) {
        tokText(from + 2, p1, sizeof(p1));
        tokText(from + 4, p2, sizeof(p2));
        pair = true;
    } else return false;
    if (!strcmp(p1, "_")) freshName(cx, "i", p1, sizeof(p1));
    int sl = g_lim;
    g_lim = ob;
    /* `xs.enumerated()` */
    if (pair && ob - in >= 5 && tIs(ob - 1, ")") && tIs(ob - 2, "(") && tIs(ob - 3, "enumerated") && tIs(ob - 4, ".")) {
        XV xs;
        bool ok = xSub(cx, in + 1, ob - 4, &xs) && isList(xs.t);
        g_lim = sl;
        if (!ok) return false;
        char et[64];
        elemOf(xs.t, et, sizeof(et));
        bputf(o, "loop %s in 0..length(%s) {", p1, xs.s);
        snprintf(binds, bn, "let %s: %s = %s[%s];", p2, et, xs.s, p1);
        addVs(cx, p1, "Int", scope);
        addVs(cx, p2, et, scope);
        cx->forms |= SW_F_BLOCK;
        return o->ok;
    }
    /* `for (k, v) in m.sorted(by: { $0.key < $1.key })`: the keys in order */
    if (pair && g_t[in + 1].k == SW_K_ID && tIs(in + 2, ".") && tIs(in + 3, "sorted")) {
        int cf = tIs(in + 4, "(") && tIs(in + 5, "by") && tIs(in + 6, ":") && tIs(in + 7, "{") ? in + 7
                 : tIs(in + 4, "{") ? in + 4 : -1;
        int cc = cf > 0 ? closeOf(cf) : -1;
        char mn[48];
        tokText(in + 1, mn, sizeof(mn));
        SVar *mv = findVs(cx, mn);
        if (cc > 0 && (cc == ob - 1 || (cc == ob - 2 && tIs(ob - 1, ")"))) && mv && isMap(mv->ty) && !mv->alias[0]) {
            /* the closure: `$0.key < $1.key`, or `a, b in a.key < b.key` */
            char c0[32] = "$0", c1[32] = "$1";
            int b = cf + 1;
            if (g_t[b].k == SW_K_ID && tIs(b + 1, ",") && g_t[b + 2].k == SW_K_ID && tIs(b + 3, "in")) {
                tokText(b, c0, sizeof(c0));
                tokText(b + 2, c1, sizeof(c1));
                b += 4;
            }
            if (tIs(b, "return")) b++;
            if (cc == b + 7 && tIs(b, c0) && tIs(b + 1, ".") && tIs(b + 2, "key") && (tIs(b + 3, "<") || tIs(b + 3, ">")) &&
                tIs(b + 4, c1) && tIs(b + 5, ".") && tIs(b + 6, "key")) {
                g_lim = sl;
                char vt[64];
                valOf(mv->ty, vt, sizeof(vt));
                bputf(o, "loop %s in %s(keys(%s)) {", p1, tIs(b + 3, "<") ? "sorted" : "sorted_desc", mn);
                snprintf(binds, bn, "let %s: %s = %s[%s];", p2, vt, mn, p1);
                addVs(cx, p1, "Text", scope);
                addVs(cx, p2, vt, scope);
                cx->forms |= SW_F_BLOCK | SW_F_MAP;
                return o->ok;
            }
        }
    }
    XV s;
    bool ok = xSub(cx, in + 1, ob, &s);
    g_lim = sl;
    if (!ok || s.opt) return false;
    char lh[64];
    snprintf(lh, sizeof(lh), "%ss", p1);
    if (s.pipe && !settle(cx, &s, lh)) return false;
    cx->forms |= SW_F_BLOCK;
    if (s.rng) {
        if (pair || strcmp(s.t, "Int")) return false;
        bputf(o, "loop %s in %s {", p1, s.s);
        addVs(cx, p1, "Int", scope);
        return o->ok;
    }
    if (isMap(s.t)) {
        if (!pair) return false;
        char vt[64];
        valOf(s.t, vt, sizeof(vt));
        bputf(o, "loop %s in keys(%s) {", p1, s.s);
        snprintf(binds, bn, "let %s: %s = %s[%s];", p2, vt, s.s, p1);
        addVs(cx, p1, "Text", scope);
        addVs(cx, p2, vt, scope);
        cx->forms |= SW_F_MAP;
        return o->ok;
    }
    if (!isList(s.t)) return false;
    char et[64];
    elemOf(s.t, et, sizeof(et));
    if (s.s[0] == '[') {
        /* Aether types a list literal from its `let` */
        char ln[48];
        if (strlen(p1) > 2) freshName(cx, lh, ln, sizeof(ln));
        else freshName(cx, "items", ln, sizeof(ln));
        if (!preAdd(cx, "let %s: %s = %s;", ln, s.t, s.s)) return false;
        addVs(cx, ln, s.t, scopeEnd(cx, cx->line));
        char lt[64];
        snprintf(lt, sizeof(lt), "%s", s.t);
        xset(&s, lt, SW_P_ATOM, "%s", ln);
    }
    if (pair) {
        /* a map's entries, sorted: `for (k, v) in m.sorted { ... }` */
        STy *E = findTy(cx, et);
        if (!E || E->nf != 2 || strcmp(E->fn[0], "key") || strcmp(E->fn[1], "value")) return false;
        char ev[48];
        freshName(cx, "entry", ev, sizeof(ev));
        bputf(o, "loop %s in %s {", ev, s.s);
        snprintf(binds, bn, "let %s: Text = %s.key; let %s: %s = %s.value;", p1, ev, p2, E->ft[1], ev);
        addVs(cx, ev, et, scope);
        addVs(cx, p1, "Text", scope);
        addVs(cx, p2, E->ft[1], scope);
        return o->ok;
    }
    bputf(o, "loop %s in %s {", p1, s.s);
    addVs(cx, p1, et, scope);
    return o->ok;
}

static bool xStmt(SCx *cx, int from, int to, SBuf *o) {
    char sp[1500];
    snprintf(sp, sizeof(sp), "%s", cx->pre);
    cx->pre[0] = '\0';
    char dn[48];
    snprintf(dn, sizeof(dn), "%s", cx->declName);
    cx->declName[0] = '\0';
    char out[2000];
    SBuf b;
    binit(&b, out, sizeof(out));
    int sl = g_lim;
    g_lim = to;
    bool ok;
    while (to > from && tIs(to - 1, ";")) to--;
    if (tIs(from, "let") || tIs(from, "var")) ok = xDecl(cx, from, to, &b);
    else if (tIs(from, "print") && tIs(from + 1, "(")) ok = xPrint(cx, from, to, &b);
    else if (tIs(from, "return")) ok = xReturn(cx, from, to, &b);
    else if ((tIs(from, "break") || tIs(from, "continue")) && to == from + 1) {
        bputf(&b, "%.*s;", (int)(g_t[from].b - g_t[from].a), g_t[from].a);
        ok = true;
    } else if (tIs(from, "if")) ok = xIf(cx, from, to, &b);
    else if (tIs(from, "guard")) ok = xGuard(cx, from, to, &b);
    else if (tIs(from, "switch")) ok = xSwitch(cx, from, to, &b);
    else if (tIs(from, "for") || tIs(from, "while")) {
        int ob = findTop(from + 1, to, "{");
        ok = ob > 0 && closeOf(ob) == to - 1;
        if (ok && tIs(from, "for")) {
            char binds[400];
            ok = xForHead(cx, from, ob, cx->line, &b, binds, sizeof(binds));
            if (ok) {
                /* the head ends with `{`: the block's statements follow */
                b.u--;
                b.s[b.u] = '\0';
                ok = xBlock(cx, ob, binds, &b);
            }
        } else if (ok) {
            int sl2 = g_lim;
            g_lim = ob;
            XV c;
            ok = xSub(cx, from + 1, ob, &c) && !strcmp(c.t, "Bool");
            g_lim = sl2;
            if (ok) {
                bputf(&b, "while %s ", c.s);
                ok = xBlock(cx, ob, NULL, &b);
            }
        }
    } else {
        int op = -1;
        static const char *const aops[] = { "=", "+=", "-=", "*=", "/=", "%=", NULL };
        for (int i = 0; aops[i] && op < 0; i++) op = findTop(from, to, aops[i]);
        if (op > from) ok = xAssign(cx, from, to, op, &b);
        else ok = xCallStmt(cx, from, to, &b);
    }
    g_lim = sl;
    snprintf(cx->declName, sizeof(cx->declName), "%s", dn);
    if (ok && b.ok) {
        if (cx->pre[0]) bputf(o, "%s", cx->pre);
        bput(o, out);
    }
    snprintf(cx->pre, sizeof(cx->pre), "%s", sp);
    return ok && b.ok && o->ok;
}

/* ---- lines ---- */

/* the code of a line without its comment */
static void codeOf(const char *a, const char *b, const char **ca, const char **cb) {
    const char *c = a;
    while (c < b) {
        if (*c == '"') {
            const char *e = swStrEnd(c, b);
            c = e ? e : b;
            continue;
        }
        if (c + 1 < b && c[0] == '/' && c[1] == '/') break;
        c++;
    }
    *ca = a;
    *cb = c;
    trim(ca, cb);
}

/* bracket depth change over a..b, strings and comments left out */
static int netBrackets(const char *a, const char *b, int *braces) {
    int n = 0;
    if (braces) *braces = 0;
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            const char *e = swStrEnd(c, b);
            if (!e) break;
            c = e - 1;
            continue;
        }
        if (c + 1 < b && c[0] == '/' && c[1] == '/') break;
        if (*c == '(' || *c == '[' || *c == '{') n++;
        else if (*c == ')' || *c == ']' || *c == '}') n--;
        if (braces && *c == '{') (*braces)++;
        else if (braces && *c == '}') (*braces)--;
    }
    return n;
}

static bool firstWord(SLine *L, const char *w) { return startsWord(L->a, L->b, w); }

static bool isOpenerLine(SLine *L) {
    if (L->b <= L->a || L->b[-1] != '{') return false;
    static const char *const kw[] = { "if", "for", "while", "guard", "func", "else", "switch", "struct", "class",
                                      "enum", "repeat", "init", "do", "extension", "protocol", "private", "static",
                                      "mutating", "fileprivate", "final", "loop", "fn", "type", NULL };
    if (*L->a == '}') return true;
    for (int i = 0; kw[i]; i++)
        if (firstWord(L, kw[i])) return true;
    return false;
}

/* a line already in Aether's words */
static bool aethLine(SLine *L) {
    if (L->b <= L->a) return false;
    if (L->b[-1] == ';') return true;
    static const char *const kw[] = { "loop", "fn", "fx", "ret", "type", NULL };
    for (int i = 0; kw[i]; i++)
        if (firstWord(L, kw[i])) return true;
    /* `;` before each `}` */
    bool semi = false;
    for (const char *c = L->a; c < L->b; c++) {
        if (*c == '"') {
            const char *e = swStrEnd(c, L->b);
            if (!e) return false;
            c = e - 1;
            continue;
        }
        if (*c == ';') semi = true;
        if (*c == '}' && c > L->a) {
            const char *p = c - 1;
            while (p > L->a && isspace((unsigned char)*p)) p--;
            if (*p != ';' && *p != '{' && *p != '}') return false;
        }
    }
    return semi;
}

/* an Aether type: `Int`, `Text[]`, `Map[Text, T]`, a record */
static bool aethType(SCx *cx, const char *a, const char *b, char *o, size_t n) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (a >= b) return false;
    if (b - a > 2 && b[-1] == ']' && b[-2] == '[') {
        char e[64];
        if (!aethType(cx, a, b - 2, e, sizeof(e))) return false;
        snprintf(o, n, "%s[]", e);
        return true;
    }
    if (startsWith(a, b, "Map[") && b[-1] == ']') {
        const char *cm = memchr(a, ',', (size_t)(b - a));
        char k[64], v[64];
        if (!cm || !aethType(cx, a + 4, cm, k, sizeof(k)) || strcmp(k, "Text") || !aethType(cx, cm + 1, b - 1, v, sizeof(v)))
            return false;
        snprintf(o, n, "Map[Text, %s]", v);
        return true;
    }
    if (spanIs(a, b, "Int") || spanIs(a, b, "Real") || spanIs(a, b, "Text") || spanIs(a, b, "Bool")) {
        snprintf(o, n, "%.*s", (int)(b - a), a);
        return true;
    }
    char nm[64];
    if (b - a >= (long)sizeof(nm)) return false;
    snprintf(nm, sizeof(nm), "%.*s", (int)(b - a), a);
    if (!findTy(cx, nm)) return false;
    snprintf(o, n, "%s", nm);
    return true;
}

/* what an Aether line declares: `type`, `fn`, `let x: T`, `let (n, ok)`, `loop x in e {` */
static void learnAeth(SCx *cx, int l) {
    SLine *L = &cx->L[l];
    if (!lexRange(L->a, L->b)) return;
    int braces = 0;
    netBrackets(L->a, L->b, &braces);
    int d = 0;
    for (int i = 0; i < g_nt; i++) {
        if (tIs(i, "{")) d++;
        else if (tIs(i, "}")) d--;
        /* a name's scope: the block this line opens, or the line's own */
        int scope = d == 0 ? scopeEnd(cx, l) : (braces > 0 && L->blockEnd ? L->blockEnd : l);
        if (tIs(i, "type") && g_t[i + 1].k == SW_K_ID && tIs(i + 2, "{") && cx->nty < 24) {
            int c = closeOf(i + 2);
            if (c < 0) continue;
            char nm[48];
            tokText(i + 1, nm, sizeof(nm));
            STy *T = findTy(cx, nm);
            if (!T) {
                T = &cx->ty[cx->nty++];
                memset(T, 0, sizeof(*T));
                snprintf(T->name, sizeof(T->name), "%s", nm);
            }
            T->nf = 0;
            for (int k = i + 3; k < c && T->nf < 16;) {
                int e = findTop(k, c, ";");
                if (e < 0) e = c;
                if (g_t[k].k == SW_K_ID && tIs(k + 1, ":") && e > k + 2) {
                    tokText(k, T->fn[T->nf], sizeof(T->fn[0]));
                    if (aethType(cx, g_t[k + 2].a, g_t[e - 1].b, T->ft[T->nf], sizeof(T->ft[0]))) {
                        T->fd[T->nf][0] = '\0';
                        T->nf++;
                    }
                }
                k = e + 1;
            }
            i = c;
            continue;
        }
        if (tIs(i, "fn") && g_t[i + 1].k == SW_K_ID && tIs(i + 2, "(") && cx->nf < 32) {
            int c = closeOf(i + 2);
            if (c < 0) continue;
            char nm[48];
            tokText(i + 1, nm, sizeof(nm));
            SFn *F = findFn(cx, nm);
            if (!F) F = &cx->f[cx->nf++];
            memset(F, 0, sizeof(*F));
            snprintf(F->name, sizeof(F->name), "%s", nm);
            F->line = l;
            int ob = findTop(c + 1, g_nt, "{");
            F->end = ob > 0 && closeOf(ob) > 0 ? l : (L->blockEnd ? L->blockEnd : l);
            for (int k = i + 3; k < c && F->np < 8;) {
                int e = findTop(k, c, ",");
                if (e < 0) e = c;
                if (g_t[k].k == SW_K_ID && tIs(k + 1, ":")) {
                    tokText(k, F->pn[F->np], sizeof(F->pn[0]));
                    if (aethType(cx, g_t[k + 2].a, g_t[e - 1].b, F->pt[F->np], sizeof(F->pt[0]))) F->np++;
                }
                k = e + 1;
            }
            if (tIs(c + 1, "->") && ob > c + 2 && tIs(c + 2, "(") && closeOf(c + 2) == ob - 1 && tIs(ob - 2, "Bool") &&
                tIs(ob - 3, ",")) {
                /* `-> (T, Bool)`: Swift's `T?` */
                if (aethType(cx, g_t[c + 3].a, g_t[ob - 4].b, F->ret, sizeof(F->ret))) F->opt = true;
            } else if (tIs(c + 1, "->") && ob > c + 2 && !tIs(c + 2, "Void"))
                aethType(cx, g_t[c + 2].a, g_t[ob - 1].b, F->ret, sizeof(F->ret));
            for (int p = 0; p < F->np; p++) {
                SVar *v = addVs(cx, F->pn[p], F->pt[p], F->end);
                if (v) v->line = l;
            }
            /* a function of one record is its computed property */
            STy *T = F->np == 1 ? findTy(cx, F->pt[0]) : NULL;
            if (T && F->ret[0] && T->nc < 6 && !fieldTy(T, nm)) {
                bool have = false;
                for (int q = 0; q < T->nc; q++)
                    if (!strcmp(T->cn[q], nm)) have = true;
                if (!have) {
                    snprintf(T->cn[T->nc], sizeof(T->cn[0]), "%s", nm);
                    snprintf(T->ct[T->nc], sizeof(T->ct[0]), "%s", F->ret);
                    snprintf(T->cf[T->nc], sizeof(T->cf[0]), "%s", nm);
                    T->nc++;
                }
            }
            continue;
        }
        if (tIs(i, "let") && tIs(i + 1, "(") && g_t[i + 2].k == SW_K_ID && tIs(i + 3, ",") && g_t[i + 4].k == SW_K_ID &&
            tIs(i + 5, ")") && tIs(i + 6, "=")) {
            char a[48], b[48];
            tokText(i + 2, a, sizeof(a));
            tokText(i + 4, b, sizeof(b));
            bool real = tIs(i + 7, "try_parse_real");
            char fn[48];
            tokText(i + 7, fn, sizeof(fn));
            SFn *F = findFn(cx, fn);
            addVs(cx, a, F && F->opt ? F->ret : real ? "Real" : "Int", scope);
            addVs(cx, b, "Bool", scope);
            continue;
        }
        if (tIs(i, "let") && g_t[i + 1].k == SW_K_ID && tIs(i + 2, ":")) {
            int eq = findTop(i + 3, g_nt, "=");
            int se = findTop(i + 3, g_nt, ";");
            int e = eq > 0 && (se < 0 || eq < se) ? eq : se;
            if (e < 0) continue;
            char nm[48], ty[64];
            tokText(i + 1, nm, sizeof(nm));
            if (!aethType(cx, g_t[i + 3].a, g_t[e - 1].b, ty, sizeof(ty))) continue;
            SVar *v = addVs(cx, nm, ty, scope);
            /* `let hasBest: Bool` makes best an optional again */
            if (v && !strcmp(ty, "Bool") && !strncmp(nm, "has", 3) && isupper((unsigned char)nm[3])) {
                char base[48];
                lowFirst(nm + 3, base, sizeof(base));
                SVar *o = findVs(cx, base);
                if (o) snprintf(o->has, sizeof(o->has), "%s", nm);
            }
            continue;
        }
        if (tIs(i, "loop") && g_t[i + 1].k == SW_K_ID && tIs(i + 2, "in")) {
            int ob = findTop(i + 3, g_nt, "{");
            if (ob < 0) continue;
            char nm[48];
            tokText(i + 1, nm, sizeof(nm));
            XV s;
            int sl = g_lim;
            g_lim = ob;
            bool ok = xSub(cx, i + 3, ob, &s);
            g_lim = sl;
            int lscope = closeOf(ob) > 0 ? l : (L->blockEnd ? L->blockEnd : l);
            if (ok && s.rng && strcmp(s.t, "Int")) ok = false;
            if (ok && s.rng) addVs(cx, nm, "Int", lscope);
            else if (ok && isList(s.t)) {
                char et[64];
                elemOf(s.t, et, sizeof(et));
                addVs(cx, nm, et, lscope);
            }
            continue;
        }
    }
}

static bool readStructBody(SCx *cx, STy *T, int ob, int cb);

/* a struct: its fields, their defaults and its computed properties */
static bool readStruct(SCx *cx, int from, int to, STy **out) {
    if (!tIs(from, "struct") && !tIs(from, "class")) return false;
    if (g_t[from + 1].k != SW_K_ID || cx->nty >= 24) return false;
    int ob = findTop(from + 2, to, "{");
    if (ob < 0) return false;
    int cb = closeOf(ob);
    if (cb < 0) return false;
    char nm[48];
    tokText(from + 1, nm, sizeof(nm));
    STy *T = findTy(cx, nm);
    if (!T) {
        T = &cx->ty[cx->nty++];
        memset(T, 0, sizeof(*T));
        snprintf(T->name, sizeof(T->name), "%s", nm);
    }
    /* an extension's computed properties stay, after the struct's own */
    STy ext;
    int ne = 0;
    for (int c = 0; c < T->nc; c++)
        if (T->cext[c]) {
            snprintf(ext.cn[ne], sizeof(ext.cn[0]), "%s", T->cn[c]);
            snprintf(ext.ct[ne], sizeof(ext.ct[0]), "%s", T->ct[c]);
            snprintf(ext.cf[ne], sizeof(ext.cf[0]), "%s", T->cf[c]);
            ne++;
        }
    T->nf = T->nc = 0;
    memset(T->cext, 0, sizeof(T->cext));
    *out = T;
    bool ok = readStructBody(cx, T, ob, cb);
    for (int c = 0; c < ne && T->nc < 6; c++) {
        snprintf(T->cn[T->nc], sizeof(T->cn[0]), "%s", ext.cn[c]);
        snprintf(T->ct[T->nc], sizeof(T->ct[0]), "%s", ext.ct[c]);
        snprintf(T->cf[T->nc], sizeof(T->cf[0]), "%s", ext.cf[c]);
        T->cext[T->nc++] = true;
    }
    return ok;
}

static bool readStructBody(SCx *cx, STy *T, int ob, int cb) {
    int i = ob + 1;
    while (i < cb) {
        if (tIs(i, ";")) {
            i++;
            continue;
        }
        int e = stmtEnd(i, cb);
        int k = i;
        while (tIs(k, "private") || tIs(k, "public") || tIs(k, "fileprivate")) k++;
        if (!(tIs(k, "let") || tIs(k, "var")) || g_t[k + 1].k != SW_K_ID) return false;
        char f[32];
        tokText(k + 1, f, sizeof(f));
        int ob2 = findTop(k + 2, e, "{");
        int eq = findTop(k + 2, e, "=");
        if (tIs(k + 2, ":") && ob2 > 0 && eq < 0) {
            /* computed */
            if (T->nc >= 6 || tIs(k, "let")) return false;
            snprintf(T->cn[T->nc], sizeof(T->cn[0]), "%s", f);
            if (!swType(cx, g_t[k + 3].a, g_t[ob2 - 1].b, T->ct[T->nc], sizeof(T->ct[0]))) return false;
            snprintf(T->cf[T->nc], sizeof(T->cf[0]), "%s", f);
            T->nc++;
            i = e;
            continue;
        }
        if (T->nf >= 16) return false;
        snprintf(T->fn[T->nf], sizeof(T->fn[0]), "%s", f);
        T->fd[T->nf][0] = '\0';
        if (tIs(k + 2, ":")) {
            if (!swType(cx, g_t[k + 3].a, g_t[(eq > 0 ? eq : e) - 1].b, T->ft[T->nf], sizeof(T->ft[0]))) return false;
        } else if (eq != k + 2) return false;
        if (eq > 0) {
            /* a literal default */
            int d = eq + 1;
            bool neg = tIs(d, "-");
            if (neg) d++;
            if (e != d + 1 && !(tIs(d, "[") && (e == d + 2 || (e == d + 3 && tIs(d + 1, ":"))))) return false;
            const char *dt = NULL;
            char dv[48] = "";
            if (g_t[d].k == SW_K_NUM) {
                dt = g_t[d].real ? "Real" : "Int";
                snprintf(dv, sizeof(dv), "%s%.*s", neg ? "-" : "", (int)(g_t[d].b - g_t[d].a), g_t[d].a);
                if (!strcmp(dv, "0") || !strcmp(dv, "0.0")) dv[0] = '\0';
            } else if (g_t[d].k == SW_K_STR && !neg) {
                dt = "Text";
                if (g_t[d].b > g_t[d].a) snprintf(dv, sizeof(dv), "\"%.*s\"", (int)(g_t[d].b - g_t[d].a), g_t[d].a);
            } else if (tIs(d, "true") || tIs(d, "false")) {
                dt = "Bool";
                if (tIs(d, "true")) snprintf(dv, sizeof(dv), "true");
            } else if (tIs(d, "[")) {
                if (!tIs(k + 2, ":")) return false;
            } else return false;
            if (!tIs(k + 2, ":")) snprintf(T->ft[T->nf], sizeof(T->ft[0]), "%s", dt);
            else if (dt && strcmp(dt, T->ft[T->nf]) && !(!strcmp(dt, "Int") && !strcmp(T->ft[T->nf], "Real")))
                return false;
            snprintf(T->fd[T->nf], sizeof(T->fd[0]), "%s", dv);
        }
        T->nf++;
        i = e;
    }
    return true;
}

/* a type with methods: its fields, from the head's parentheses (Kotlin's constructor) and the block's `let` and `var`
 * lines, read as one struct */
static PSCAL_THREAD_LOCAL char g_tyBuf[4000];

static void readTyBlock(SCx *cx, int l) {
    SLine *L = &cx->L[l];
    if (!lexRange(L->a, L->b) || g_nt < 3 || g_t[1].k != SW_K_ID) return;
    char nm[48];
    tokText(1, nm, sizeof(nm));
    SBuf b;
    binit(&b, g_tyBuf, sizeof(g_tyBuf));
    bputf(&b, "struct %s {", nm);
    if (tIs(2, "(")) {
        int c = closeOf(2);
        if (c < 0 || !tIs(c + 1, "{")) return;
        /* the text inside the parentheses, its commas `;` */
        const char *p = g_t[2].a + 1, *e = g_t[c].a;
        int d = 0;
        bput(&b, " ");
        for (; p < e; p++) {
            if (*p == '"') {
                const char *se = swStrEnd(p, e);
                if (!se) return;
                bputn(&b, p, (size_t)(se - p));
                p = se - 1;
                continue;
            }
            if (*p == '(' || *p == '[') d++;
            else if (*p == ')' || *p == ']') d--;
            if (*p == ',' && !d) bput(&b, ";");
            else bputn(&b, p, 1);
        }
        bput(&b, ";");
    } else if (!tIs(2, "{")) return;
    for (int k = l + 1; k < L->blockEnd; k++) {
        SLine *K = &cx->L[k];
        if (K->parent != l || K->kind != SW_L_CODE) continue;
        if (firstWord(K, "let") || firstWord(K, "var")) {
            bput(&b, " ");
            bputn(&b, K->a, (size_t)(K->b - K->a));
            bput(&b, ";");
        } else if (!firstWord(K, "func") && !(K->b == K->a + 1 && *K->a == '}'))
            return;
    }
    bput(&b, " }");
    if (!b.ok || !lexRange(g_tyBuf, g_tyBuf + strlen(g_tyBuf))) return;
    STy *T;
    if (!readStruct(cx, 0, g_nt, &T)) return;
    snprintf(L->tyName, sizeof(L->tyName), "%s", nm);
}

/* the struct in Aether: the type, and a function for each computed property */
static bool xStruct(SCx *cx, int from, int to, SBuf *o) {
    STy *T = NULL;
    if (!readStruct(cx, from, to, &T)) return false;
    bputf(o, "type %s {", T->name);
    for (int f = 0; f < T->nf; f++) bputf(o, " %s: %s;", T->fn[f], T->ft[f]);
    bput(o, " }");
    if (!T->nc) return o->ok;
    char pn[48];
    lowFirst(T->name, pn, sizeof(pn));
    int ob = findTop(from + 2, to, "{");
    int cb = closeOf(ob);
    int ci = 0;
    for (int i = ob + 1; i < cb;) {
        int e = stmtEnd(i, cb);
        int k = i;
        while (tIs(k, "private") || tIs(k, "public") || tIs(k, "fileprivate")) k++;
        int ob2 = findTop(k + 2, e, "{");
        if (tIs(k, "var") && tIs(k + 2, ":") && ob2 > 0 && findTop(k + 2, e, "=") < 0) {
            int cb2 = closeOf(ob2);
            if (cb2 < 0 || cb2 > e) return false;
            int bf = ob2 + 1;
            if (tIs(bf, "return")) bf++;
            int mark = cx->nv;
            char al[80];
            for (int f = 0; f < T->nf; f++) {
                snprintf(al, sizeof(al), "%s.%s", pn, T->fn[f]);
                bindAlias(cx, T->fn[f], T->ft[f], al);
            }
            for (int c = 0; c < T->nc; c++) {
                snprintf(al, sizeof(al), "%s(%s)", T->cf[c], pn);
                bindAlias(cx, T->cn[c], T->ct[c], al);
            }
            XV x;
            int sl = g_lim;
            g_lim = cb2;
            bool ok = xSub(cx, bf, cb2, &x);
            g_lim = sl;
            dropAliases(cx, mark);
            if (!ok || x.opt || x.pipe) return false;
            if (!strcmp(T->ct[ci], "Real")) asReal(&x);
            bputf(o, " fn %s(%s: %s) -> %s { ret %s; }", T->cf[ci], pn, T->name, T->ct[ci], x.s);
            ci++;
            cx->forms |= SW_F_PROP;
        }
        i = e;
    }
    cx->forms |= SW_F_TYPE;
    return o->ok;
}

/* a function's head at token fi (`func`), as readFunc reads one */
static bool parseSig(SCx *cx, int fi, int lim, const char *name, int line, int end, SFn *F) {
    if (!tIs(fi, "func") || g_t[fi + 1].k != SW_K_ID || !tIs(fi + 2, "(")) return false;
    int c = closeOf(fi + 2);
    if (c < 0 || c > lim) return false;
    memset(F, 0, sizeof(*F));
    snprintf(F->name, sizeof(F->name), "%s", name);
    F->line = line;
    F->end = end;
    for (int k = fi + 3; k < c;) {
        int e = findTop(k, c, ",");
        if (e < 0) e = c;
        int col = findTop(k, e, ":");
        if (col < 0 || F->np >= 8 || g_t[col - 1].k != SW_K_ID) return false;
        int de = findTop(col + 1, e, "=");
        tokText(col - 1, F->pn[F->np], sizeof(F->pn[0]));
        if (tIs(col + 1, "inout") ||
            !swType(cx, g_t[col + 1].a, g_t[(de > 0 ? de : e) - 1].b, F->pt[F->np], sizeof(F->pt[0])))
            return false;
        F->np++;
        k = e + 1;
    }
    int ob = findTop(c + 1, lim, "{");
    if (ob < 0) return false;
    if (tIs(c + 1, "->")) {
        int re = ob - 1;
        if (tIs(re, "?")) {
            F->opt = true;
            re--;
        }
        if (re < c + 2 || !swType(cx, g_t[c + 2].a, g_t[re].b, F->ret, sizeof(F->ret))) return false;
    }
    return true;
}

/* `enum Grade: String { case a = "A", b = "B"; static func from(_ x: Double) -> Grade { ... } }`:
 * its cases are texts, its static functions top-level functions named for it */
static void readEnum(SCx *cx, int l) {
    SLine *L = &cx->L[l];
    if (cx->nen >= 8 || !lexRange(L->a, cx->L[L->spanEnd].b) || !tIs(0, "enum") || g_t[1].k != SW_K_ID) return;
    int ob = findTop(2, g_nt, "{");
    if (ob < 0) return;
    int cb = closeOf(ob);
    if (cb < 0) return;
    if (ob > 2) {
        /* a raw type: texts only */
        if (!tIs(2, ":") || ob != 4 || !(tIs(3, "String") || tIs(3, "Character"))) return;
    }
    SEnum E;
    memset(&E, 0, sizeof(E));
    tokText(1, E.name, sizeof(E.name));
    E.line = l;
    /* the names first, so a function may give the enum */
    if (findEnum(cx, E.name)) return;
    cx->en[cx->nen] = E;
    cx->nen++;
    SEnum *P = &cx->en[cx->nen - 1];
    int nf0 = cx->nf;
    bool ok = true;
    for (int i = ob + 1; i < cb && ok;) {
        if (tIs(i, ";")) {
            i++;
            continue;
        }
        int e = stmtEnd(i, cb);
        if (tIs(i, "case")) {
            for (int k = i + 1; k < e && ok;) {
                int ce = findTop(k, e, ",");
                if (ce < 0) ce = e;
                if (g_t[k].k != SW_K_ID || P->nc >= 24) {
                    ok = false;
                    break;
                }
                tokText(k, P->cn[P->nc], sizeof(P->cn[0]));
                if (ce == k + 1) snprintf(P->cr[P->nc], sizeof(P->cr[0]), "\"%s\"", P->cn[P->nc]);
                else if (ce == k + 3 && tIs(k + 1, "=") && g_t[k + 2].k == SW_K_STR)
                    snprintf(P->cr[P->nc], sizeof(P->cr[0]), "\"%.*s\"", (int)(g_t[k + 2].b - g_t[k + 2].a), g_t[k + 2].a);
                else ok = false;
                P->nc++;
                k = ce + 1;
            }
        } else if (tIs(i, "static") && tIs(i + 1, "func") && g_t[i + 2].k == SW_K_ID && P->nfn < 6 && cx->nf < 32) {
            char fs[32], fa[48], cap[32];
            tokText(i + 2, fs, sizeof(fs));
            capFirst(fs, cap, sizeof(cap));
            lowFirst(E.name, fa, sizeof(fa));
            size_t fl = strlen(fa);
            snprintf(fa + fl, sizeof(fa) - fl, "%s", cap);
            if (findFn(cx, fa) || !parseSig(cx, i + 1, e, fa, l, L->spanEnd, &cx->f[cx->nf])) ok = false;
            else {
                cx->nf++;
                snprintf(P->fs[P->nfn], sizeof(P->fs[0]), "%s", fs);
                snprintf(P->fa[P->nfn], sizeof(P->fa[0]), "%s", fa);
                P->nfn++;
            }
        } else ok = false;
        i = e;
    }
    if (!ok || !P->nc) {
        cx->nen--;
        cx->nf = nf0;
    }
}

/* the enum in Aether: its static functions; with none, nothing */
static int xEnum(SCx *cx, int l, SBuf *o, char *why, size_t wn) {
    char nm[48];
    tokText(1, nm, sizeof(nm));
    SEnum *E = findEnum(cx, nm);
    if (!E) return SW_R_FAIL;
    cx->forms |= SW_F_ENUM;
    if (!E->nfn) {
        snprintf(why, wn, "Aether has no `enum`: its cases are texts, `.%s` is `%s`", E->cn[0], E->cr[0]);
        return SW_R_DEL;
    }
    int ob = findTop(2, g_nt, "{");
    int cb = closeOf(ob);
    int n = 0;
    for (int i = ob + 1; i < cb;) {
        if (tIs(i, ";")) {
            i++;
            continue;
        }
        int e = stmtEnd(i, cb);
        if (tIs(i, "static") && tIs(i + 1, "func")) {
            char fs[32];
            tokText(i + 2, fs, sizeof(fs));
            SFn *F = NULL;
            for (int k = 0; k < E->nfn; k++)
                if (!strcmp(E->fs[k], fs)) F = findFn(cx, E->fa[k]);
            if (!F) return SW_R_FAIL;
            int c = closeOf(i + 3);
            int ob2 = findTop(c + 1, e, "{");
            int cb2 = ob2 > 0 ? closeOf(ob2) : -1;
            if (cb2 < 0 || cb2 >= e) return SW_R_FAIL;
            if (n++) bput(o, " ");
            bputf(o, "fn %s(", F->name);
            for (int p = 0; p < F->np; p++) bputf(o, "%s%s: %s", p ? ", " : "", F->pn[p], F->pt[p]);
            if (F->opt) bputf(o, ") -> (%s, Bool) { ", F->ret);
            else bputf(o, ") -> %s { ", F->ret[0] ? F->ret : "Void");
            int mark = cx->nv;
            for (int p = 0; p < F->np; p++) addVs(cx, F->pn[p], F->pt[p], cx->L[l].spanEnd);
            int sf = cx->curFn;
            cx->curFn = (int)(F - cx->f);
            bool ok = xStmts(cx, ob2 + 1, cb2, o);
            cx->curFn = sf;
            cx->nv = mark;
            if (!ok) return SW_R_FAIL;
            bput(o, " }");
            cx->forms |= SW_F_FUN;
        }
        i = e;
    }
    return o->ok ? SW_R_OK : SW_R_FAIL;
}

/* `func f(_ a: Int, b: String) -> T {` */
static bool xFuncHead(SCx *cx, int l, SBuf *o) {
    if (!tIs(0, "func") || g_t[1].k != SW_K_ID || !tIs(2, "(")) return false;
    int c = closeOf(2);
    if (c < 0) return false;
    char nm[48];
    tokText(1, nm, sizeof(nm));
    SFn *F = findFn(cx, nm);
    if (!F) return false;
    if (F->tdecl[0]) {
        bputf(o, "%s ", F->tdecl);
        cx->forms |= SW_F_TYPE;
    }
    bputf(o, "fn %s(", nm);
    for (int p = 0; p < F->np; p++) bputf(o, "%s%s: %s", p ? ", " : "", F->pn[p], F->pt[p]);
    if (F->opt) bputf(o, ") -> (%s, Bool) {", F->ret);
    else bputf(o, ") -> %s {", F->ret[0] ? F->ret : "Void");
    STy *OT = F->owner[0] ? findTy(cx, F->owner) : NULL;
    if (OT) {
        /* in a method a field is `self.field` (round 1396); the parameters, read after, come first */
        char al[64];
        bindAlias(cx, "self", OT->name, "self");
        cx->v[cx->nv - 1].end = F->end;
        for (int f = 0; f < OT->nf; f++) {
            snprintf(al, sizeof(al), "self.%s", OT->fn[f]);
            bindAlias(cx, OT->fn[f], OT->ft[f], al);
            cx->v[cx->nv - 1].end = F->end;
        }
        cx->forms |= SW_F_TYPE;
    }
    for (int p = 0; p < F->np; p++) {
        SVar *v = addVs(cx, F->pn[p], F->pt[p], F->end);
        if (v) v->line = l;
    }
    cx->forms |= SW_F_FUN;
    return o->ok;
}

/* `var letter: String {` in `extension Student {`, a block of its own: `fn letter(student: Student) -> Text {` */
static void readExtProp(SCx *cx, int l) {
    SLine *L = &cx->L[l];
    STy *T = findTy(cx, cx->L[L->parent].tyName);
    if (!T || L->blockEnd <= l || !lexRange(L->a, L->b) || g_nt < 5 || !tIs(0, "var") || g_t[1].k != SW_K_ID ||
        !tIs(2, ":") || !tIs(g_nt - 1, "{") || cx->nf >= 32 || T->nc >= 6)
        return;
    char nm[48], rt[64];
    tokText(1, nm, sizeof(nm));
    if (findFn(cx, nm) || fieldTy(T, nm) || !swType(cx, g_t[3].a, g_t[g_nt - 2].b, rt, sizeof(rt))) return;
    for (int q = 0; q < T->nc; q++)
        if (!strcmp(T->cn[q], nm)) return;
    SFn *F = &cx->f[cx->nf++];
    memset(F, 0, sizeof(*F));
    snprintf(F->name, sizeof(F->name), "%s", nm);
    F->np = 1;
    lowFirst(T->name, F->pn[0], sizeof(F->pn[0]));
    snprintf(F->pt[0], sizeof(F->pt[0]), "%s", T->name);
    snprintf(F->ret, sizeof(F->ret), "%s", rt);
    F->line = l;
    F->end = L->blockEnd;
    snprintf(T->cn[T->nc], sizeof(T->cn[0]), "%s", nm);
    snprintf(T->ct[T->nc], sizeof(T->ct[0]), "%s", rt);
    snprintf(T->cf[T->nc], sizeof(T->cf[0]), "%s", nm);
    T->cext[T->nc++] = true;
}

/* the functions' heads, before the lines are read */
static void readFunc(SCx *cx, int l) {
    SLine *L = &cx->L[l];
    if (!lexRange(L->a, L->b) || !tIs(0, "func") || g_t[1].k != SW_K_ID || !tIs(2, "(") || cx->nf >= 32) return;
    int c = closeOf(2);
    if (c < 0) return;
    char nm[48];
    tokText(1, nm, sizeof(nm));
    if (findFn(cx, nm)) return;
    SFn *F = &cx->f[cx->nf];
    memset(F, 0, sizeof(*F));
    snprintf(F->name, sizeof(F->name), "%s", nm);
    F->line = l;
    F->end = L->blockEnd ? L->blockEnd : l;
    for (int k = 3; k < c;) {
        int e = findTop(k, c, ",");
        if (e < 0) e = c;
        int col = findTop(k, e, ":");
        if (col < 0 || F->np >= 8 || g_t[col - 1].k != SW_K_ID) return;
        int de = findTop(col + 1, e, "=");
        tokText(col - 1, F->pn[F->np], sizeof(F->pn[0]));
        if (tIs(col + 1, "inout") || !swType(cx, g_t[col + 1].a, g_t[(de > 0 ? de : e) - 1].b, F->pt[F->np], sizeof(F->pt[0])))
            return;
        F->np++;
        k = e + 1;
    }
    int ob = findTop(c + 1, g_nt, "{");
    if (tIs(c + 1, "->")) {
        int re = ob - 1;
        if (ob > 0 && tIs(re, "?")) {
            F->opt = true;
            re--;
        }
        if (ob < 0 || re < c + 2) return;
        if (tIs(c + 2, "(") && closeOf(c + 2) == re && g_t[c + 3].k == SW_K_ID && tIs(c + 4, ":")) {
            /* a tuple with labels is a record type named after the function: `stats` gives `Stats` (round 1416) */
            char tn[48];
            capFirst(nm, tn, sizeof(tn));
            if (findTy(cx, tn) || cx->nty >= 24) return;
            STy *T = &cx->ty[cx->nty];
            memset(T, 0, sizeof(*T));
            snprintf(T->name, sizeof(T->name), "%s", tn);
            SBuf d;
            binit(&d, F->tdecl, sizeof(F->tdecl));
            bputf(&d, "type %s {", tn);
            for (int i = c + 3; i < re;) {
                int e = findTop(i, re, ",");
                if (e < 0) e = re;
                if (g_t[i].k != SW_K_ID || !tIs(i + 1, ":") || e < i + 3 || T->nf >= 16) return;
                tokText(i, T->fn[T->nf], sizeof(T->fn[0]));
                if (!swType(cx, g_t[i + 2].a, g_t[e - 1].b, T->ft[T->nf], sizeof(T->ft[0]))) return;
                bputf(&d, " %s: %s;", T->fn[T->nf], T->ft[T->nf]);
                T->nf++;
                i = e + 1;
            }
            bput(&d, " }");
            if (!d.ok || F->opt) return;
            cx->nty++;
            snprintf(F->ret, sizeof(F->ret), "%s", tn);
        } else if (!swType(cx, g_t[c + 2].a, g_t[re].b, F->ret, sizeof(F->ret))) return;
    }
    cx->nf++;
}

static int curFnOf(SCx *cx, int l) {
    int best = -1;
    for (int i = 0; i < cx->nf; i++)
        if (cx->f[i].line < l && cx->f[i].end >= l && (best < 0 || cx->f[i].line > cx->f[best].line)) best = i;
    return best;
}

/* one line, or the statement that starts on it, in Aether */
static int xLine(SCx *cx, int l, SBuf *o, char *why, size_t wn) {
    SLine *L = &cx->L[l];
    cx->line = l;
    cx->curFn = curFnOf(cx, l);
    cx->pre[0] = '\0';
    cx->declName[0] = '\0';
    if (firstWord(L, "import")) {
        snprintf(why, wn, "Aether's builtins need no import");
        return SW_R_DEL;
    }
    if (aethLine(L)) {
        learnAeth(cx, l);
        return SW_R_SAME;
    }
    const char *end = L->spanEnd > l ? cx->L[L->spanEnd].b : L->b;
    if (!lexRange(L->a, end)) return SW_R_FAIL;
    if (!g_nt) return SW_R_SAME;
    if (L->extBlk) {
        snprintf(why, wn, "Aether has no `extension`: its computed property is a function of the record");
        return SW_R_DEL;
    }
    /* `}`, `} else {` */
    if (tIs(0, "}")) {
        if (g_nt == 1)
            for (int k = l - 1; k >= 1; k--)
                if (cx->L[k].extBlk && cx->L[k].blockEnd == l) {
                    snprintf(why, wn, "it closes the `extension` of line %d", k);
                    return SW_R_DEL;
                }
        if (g_nt == 1) return SW_R_SAME;
        if (g_nt == 3 && tIs(1, "else") && tIs(2, "{")) return SW_R_SAME;
        if (tIs(1, "else") && tIs(2, "if") && tIs(g_nt - 1, "{")) {
            char cond[900], binds[600];
            g_lim = g_nt - 1;
            if (!xCond(cx, 3, g_nt - 1, false, cond, sizeof(cond), binds, sizeof(binds), L->blockEnd ? L->blockEnd : l))
                return SW_R_FAIL;
            if (cx->pre[0]) return SW_R_FAIL;
            bputf(o, "} else if %s {%s%s", cond, binds[0] ? " " : "", binds);
            return o->ok ? SW_R_OK : SW_R_FAIL;
        }
        return SW_R_FAIL;
    }
    if (tIs(0, "else") && g_nt == 2 && tIs(1, "{")) return SW_R_SAME;
    if (L->tyBlk) {
        /* `struct Stock(let sku: String) {`: `type Stock { sku: Text;` (round 1396) */
        STy *T = L->tyName[0] ? findTy(cx, L->tyName) : NULL;
        if (!T) return SW_R_FAIL;
        bputf(o, "type %s {", T->name);
        if (tIs(2, "(")) {
            int c = closeOf(2);
            for (int k = 3; k < c;) {
                int e = findTop(k, c, ",");
                if (e < 0) e = c;
                int q = k;
                if (tIs(q, "let") || tIs(q, "var")) q++;
                char f[32];
                tokText(q, f, sizeof(f));
                const char *ft = fieldTy(T, f);
                if (!ft || findTop(q, e, "=") > 0) return SW_R_FAIL;
                bputf(o, " %s: %s;", f, ft);
                k = e + 1;
            }
        }
        cx->forms |= SW_F_TYPE;
        return o->ok ? SW_R_OK : SW_R_FAIL;
    }
    if (L->parent && cx->L[L->parent].extBlk) {
        /* `var letter: String {`: `fn letter(student: Student) -> Text {`, the record's fields and computed properties read
           through its parameter in the block */
        SFn *F = NULL;
        for (int i = 0; i < cx->nf && !F; i++)
            if (cx->f[i].line == l && cx->f[i].np == 1) F = &cx->f[i];
        STy *T = F ? findTy(cx, F->pt[0]) : NULL;
        if (!T || !tIs(0, "var")) return SW_R_FAIL;
        bputf(o, "fn %s(%s: %s) -> %s {", F->name, F->pn[0], T->name, F->ret);
        char al[80];
        for (int f = 0; f < T->nf; f++) {
            snprintf(al, sizeof(al), "%s.%s", F->pn[0], T->fn[f]);
            bindAlias(cx, T->fn[f], T->ft[f], al);
            cx->v[cx->nv - 1].end = F->end;
        }
        for (int c = 0; c < T->nc; c++) {
            snprintf(al, sizeof(al), "%s(%s)", T->cf[c], F->pn[0]);
            bindAlias(cx, T->cn[c], T->ct[c], al);
            cx->v[cx->nv - 1].end = F->end;
        }
        SVar *v = addVs(cx, F->pn[0], T->name, F->end);
        if (v) v->line = l;
        cx->forms |= SW_F_PROP;
        return o->ok ? SW_R_OK : SW_R_FAIL;
    }
    if (L->parent && cx->L[L->parent].tyBlk && (tIs(0, "let") || tIs(0, "var")) && g_t[1].k == SW_K_ID) {
        /* a field: `var qty = 0` is `qty: Int = 0;` */
        STy *T = cx->L[L->parent].tyName[0] ? findTy(cx, cx->L[L->parent].tyName) : NULL;
        char f[32];
        tokText(1, f, sizeof(f));
        const char *ft = T ? fieldTy(T, f) : NULL;
        if (!ft) return SW_R_FAIL;
        int eq = findTop(2, g_nt, "=");
        if (eq < 0) bputf(o, "%s: %s;", f, ft);
        else {
            XV d;
            if (!xSub(cx, eq + 1, g_nt, &d) || d.opt || d.pipe) return SW_R_FAIL;
            if (!strcmp(ft, "Real")) asReal(&d);
            bputf(o, "%s: %s = %s;", f, ft, d.s);
        }
        cx->forms |= SW_F_TYPE;
        return o->ok ? SW_R_OK : SW_R_FAIL;
    }
    if (tIs(0, "struct") || tIs(0, "class")) {
        if (!xStruct(cx, 0, g_nt, o)) return SW_R_FAIL;
        return SW_R_OK;
    }
    if (tIs(0, "enum")) return xEnum(cx, l, o, why, wn);
    if (tIs(0, "func")) {
        if (L->spanEnd > l || !L->opener) return SW_R_FAIL;
        return xFuncHead(cx, l, o) ? SW_R_OK : SW_R_FAIL;
    }
    if (L->opener) {
        /* a block's head: `if c {`, `for x in xs {`, `while c {`, `guard c else {` */
        int ob = g_nt - 1;
        int scope = L->blockEnd ? L->blockEnd : l;
        g_lim = ob;
        bool ok = false;
        char binds[600] = "";
        if (tIs(0, "if")) {
            char cond[900];
            ok = xCond(cx, 1, ob, false, cond, sizeof(cond), binds, sizeof(binds), scope);
            if (ok) bputf(o, "if %s {", cond);
        } else if (tIs(0, "for")) {
            char head[1500];
            SBuf h;
            binit(&h, head, sizeof(head));
            ok = xForHead(cx, 0, ob, scope, &h, binds, sizeof(binds));
            if (ok) bputf(o, "%s", head);
        } else if (tIs(0, "while")) {
            XV c;
            ok = xSub(cx, 1, ob, &c) && !strcmp(c.t, "Bool") && !cx->pre[0];
            if (ok) bputf(o, "while %s {", c.s);
        } else if (tIs(0, "guard") && tIs(ob - 1, "else")) {
            char cond[900];
            ok = xCond(cx, 1, ob - 1, true, cond, sizeof(cond), binds, sizeof(binds), scope);
            if (ok && binds[0]) ok = false;
            if (ok) bputf(o, "if %s {", cond);
            cx->forms |= SW_F_GUARD;
        }
        g_lim = g_nt;
        if (!ok) return SW_R_FAIL;
        if (binds[0]) bputf(o, " %s", binds);
        cx->forms |= SW_F_BLOCK;
        return o->ok ? SW_R_OK : SW_R_FAIL;
    }
    if (!xStmts(cx, 0, g_nt, o)) return SW_R_FAIL;
    return o->ok ? SW_R_OK : SW_R_FAIL;
}

/* An enum already told is gone from the program: its function, `fn gradeFrom(...) -> Text`, says
 * that `Grade.from(x)` is `gradeFrom(x)`, and its `ret "A"` that `.a` is `"A"`. */
static void reviveEnums(SCx *cx) {
    for (int i = 0; i < cx->nf && cx->nen < 8; i++) {
        SFn *F = &cx->f[i];
        if (F->line < 1 || F->line > cx->n || !aethLine(&cx->L[F->line]) || strcmp(F->ret, "Text")) continue;
        const char *nm = F->name;
        int u = 1;
        while (nm[u] && !isupper((unsigned char)nm[u])) u++;
        if (!nm[u]) continue;
        char en[48], fs[48], pat[112];
        snprintf(en, sizeof(en), "%c%.*s", toupper((unsigned char)nm[0]), u - 1, nm + 1);
        snprintf(fs, sizeof(fs), "%c%s", tolower((unsigned char)nm[u]), nm + u + 1);
        snprintf(pat, sizeof(pat), "%s.%s(", en, fs);
        if (findEnum(cx, en) || !strstr(cx->src, pat)) continue;
        SEnum *E = &cx->en[cx->nen++];
        memset(E, 0, sizeof(*E));
        snprintf(E->name, sizeof(E->name), "%s", en);
        E->line = F->line;
        snprintf(E->fs[0], sizeof(E->fs[0]), "%s", fs);
        snprintf(E->fa[0], sizeof(E->fa[0]), "%s", nm);
        E->nfn = 1;
        int last = F->end > F->line ? F->end : F->line;
        for (int l = F->line; l <= last; l++)
            for (const char *c = cx->L[l].a; c && c + 5 < cx->L[l].b && E->nc < 24; c++) {
                if (strncmp(c, "ret \"", 5)) continue;
                const char *s = c + 5, *e = s;
                while (e < cx->L[l].b && (isalnum((unsigned char)*e) || *e == '_')) e++;
                if (e == s || e - s > 30 || *e != '"') continue;
                snprintf(E->cn[E->nc], sizeof(E->cn[0]), "%.*s", (int)(e - s), s);
                for (char *q = E->cn[E->nc]; *q; q++) *q = (char)tolower((unsigned char)*q);
                snprintf(E->cr[E->nc], sizeof(E->cr[0]), "\"%.*s\"", (int)(e - s), s);
                E->nc++;
            }
    }
}

static SCx *planFor(const char *src) {
    SCx *cx = &g_scx;
    free(cx->L);
    memset(cx, 0, sizeof(*cx));
    cx->src = src;
    int n = 1;
    for (const char *c = src; *c; c++)
        if (*c == '\n') n++;
    if (n > SMAXL) return NULL;
    cx->L = (SLine *)calloc((size_t)n + 2, sizeof(SLine));
    if (!cx->L) return NULL;
    cx->n = n;
    const char *c = src;
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        L->ls = c;
        while (*c && *c != '\n') c++;
        L->le = c;
        if (*c) c++;
        codeOf(L->ls, L->le, &L->a, &L->b);
        L->ind = 0;
        for (const char *p = L->ls; p < L->le && (*p == ' ' || *p == '\t'); p++) L->ind += *p == '\t' ? 4 : 1;
        if (L->a < L->b) L->kind = SW_L_CODE;
        else {
            const char *p = L->ls;
            while (p < L->le && isspace((unsigned char)*p)) p++;
            L->kind = p < L->le ? SW_L_CMT : SW_L_BLANK;
        }
    }
    /* blocks: each `{` line's `}` line, and the block that holds each line */
    int stack[256], sp = 0;
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        const char *p = L->a;
        bool lead = true;
        L->parent = 0;
        for (; p < L->b; p++) {
            if (*p == '"') {
                const char *e = swStrEnd(p, L->b);
                if (!e) break;
                p = e - 1;
                lead = false;
                continue;
            }
            if (*p == '}') {
                if (sp > 0) cx->L[stack[--sp]].blockEnd = l;
                if (lead) continue;
            } else if (!isspace((unsigned char)*p)) {
                if (lead) {
                    L->parent = sp ? stack[sp - 1] : 0;
                    lead = false;
                }
                if (*p == '{' && sp < 256) stack[sp++] = l;
            }
        }
        if (lead) L->parent = sp ? stack[sp - 1] : 0;
    }
    /* statements over several lines */
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        L->spanEnd = l;
        if (L->kind != SW_L_CODE || L->inSpan) continue;
        if ((firstWord(L, "struct") || firstWord(L, "class")) && isOpenerLine(L) && L->blockEnd > l) {
            /* a type with methods: its lines are read one by one, inside `type Name { ... }` (round 1396) */
            for (int k = l + 1; k < L->blockEnd && !L->tyBlk; k++)
                if (cx->L[k].parent == l && cx->L[k].kind == SW_L_CODE && firstWord(&cx->L[k], "func")) L->tyBlk = true;
            if (L->tyBlk) {
                L->opener = true;
                continue;
            }
        }
        if (firstWord(L, "extension") && isOpenerLine(L) && L->blockEnd > l && lexRange(L->a, L->b) && g_nt == 3 &&
            g_t[1].k == SW_K_ID && tIs(2, "{")) {
            /* `extension Student {` over computed properties (a model tester's Swift series, walked ahead of round 1464) */
            L->extBlk = true;
            tokText(1, L->tyName, sizeof(L->tyName));
            L->opener = true;
            continue;
        }
        if (L->parent && cx->L[L->parent].extBlk && firstWord(L, "var") && L->b > L->a && L->b[-1] == '{' &&
            L->blockEnd > l) {
            /* an extension's computed property opens the block of its function */
            L->opener = true;
            continue;
        }
        L->opener = isOpenerLine(L) && !firstWord(L, "struct") && !firstWord(L, "class") && !firstWord(L, "switch") &&
                    !firstWord(L, "enum") && !aethLine(L);
        int net = netBrackets(L->a, L->b, NULL);
        if (L->opener || aethLine(L) || net <= 0) continue;
        int d = net, m = l;
        while (d > 0 && m < n) {
            m++;
            d += netBrackets(cx->L[m].a, cx->L[m].b, NULL);
        }
        if (d != 0) continue;
        L->spanEnd = m;
        for (int k = l + 1; k <= m; k++) cx->L[k].inSpan = l;
    }
    /* a chain over several lines: a line that begins with `.` goes on with the one before (Kotlin's in round 1394;
     * Swift's the same) */
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        if (L->kind != SW_L_CODE || L->inSpan || L->opener) continue;
        int m = L->spanEnd;
        while (m < n) {
            /* a line the rewrite left empty, `.toList()`, does not end the chain */
            int nx = m + 1;
            while (nx < n && cx->L[nx].kind == SW_L_BLANK) nx++;
            SLine *N = &cx->L[nx];
            if (N->kind != SW_L_CODE || N->a >= N->b || N->a[0] != '.' || (N->a + 1 < N->b && N->a[1] == '.')) break;
            int e = nx, d = netBrackets(N->a, N->b, NULL);
            while (d > 0 && e < n) {
                e++;
                d += netBrackets(cx->L[e].a, cx->L[e].b, NULL);
            }
            if (d != 0) break;
            m = e;
        }
        if (m == L->spanEnd) continue;
        L->spanEnd = m;
        for (int k = l + 1; k <= m; k++) {
            cx->L[k].inSpan = l;
            cx->L[k].spanEnd = k;
        }
    }
    /* the types and functions first */
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        if (L->kind != SW_L_CODE || L->inSpan) continue;
        if (L->tyBlk) readTyBlock(cx, l);
        else if (firstWord(L, "struct") || firstWord(L, "class")) {
            if (lexRange(L->a, cx->L[L->spanEnd].b)) {
                STy *T;
                readStruct(cx, 0, g_nt, &T);
            }
        } else if (firstWord(L, "enum")) readEnum(cx, l);
        else if (L->parent && cx->L[L->parent].extBlk && firstWord(L, "var")) readExtProp(cx, l);
        else if (firstWord(L, "func")) {
            int before = cx->nf;
            readFunc(cx, l);
            if (cx->nf > before && L->parent && cx->L[L->parent].tyBlk)
                snprintf(cx->f[cx->nf - 1].owner, sizeof(cx->f[0].owner), "%s", cx->L[L->parent].tyName);
        }
        else if (aethLine(L) && (firstWord(L, "type") || firstWord(L, "fn"))) learnAeth(cx, l);
    }
    reviveEnums(cx);
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        if (L->kind != SW_L_CODE || L->inSpan) {
            L->res = SW_R_SAME;
            continue;
        }
        SBuf o;
        binit(&o, L->xl, sizeof(L->xl));
        cx->forms = 0;
        L->res = xLine(cx, l, &o, L->why, sizeof(L->why));
        if (L->res == SW_R_OK && !o.ok) L->res = SW_R_FAIL;
        if (L->res == SW_R_OK && cx->pre[0]) {
            /* statements that go first */
            char tmp[SXL];
            snprintf(tmp, sizeof(tmp), "%s", L->xl);
            int r = snprintf(L->xl, sizeof(L->xl), "%s%s", cx->pre, tmp);
            if (r < 0 || (size_t)r >= sizeof(L->xl)) L->res = SW_R_FAIL;
        }
        size_t xn = strlen(L->xl);
        while (xn && L->xl[xn - 1] == ' ') L->xl[--xn] = '\0';
        /* a line that reads the same in both */
        if (L->res == SW_R_OK && L->spanEnd == l && spanIs(L->a, L->b, L->xl)) L->res = SW_R_SAME;
        if (L->res == SW_R_OK && !xn) L->res = SW_R_FAIL;
        L->forms = cx->forms;
    }
    return cx;
}

/* ---- whether the program is Swift ---- */

bool aetherLooksLikeSwift(const char *src) {
    if (!src) return false;
    int strong = 0, weak = 0;
    for (const char *ls = src; *ls;) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *a = ls, *b = le;
        trim(&a, &b);
        ls = *le ? le + 1 : le;
        if (a >= b || startsWith(a, b, "//")) continue;
        /* other languages' own */
        if (startsWord(a, b, "package") || hasText(a, b, ":=") || hasText(a, b, "fmt.") || hasText(a, b, "println!") ||
            hasText(a, b, "let mut ") || hasText(a, b, "console.log") || startsWord(a, b, "function") ||
            startsWord(a, b, "def") || startsWord(a, b, "fun") || startsWord(a, b, "val") ||
            startsWith(a, b, "#include") || hasText(a, b, "System.out") || hasText(a, b, "using System") ||
            hasText(a, b, "printfn") || startsWord(a, b, "proc") || startsWord(a, b, "echo") || spanIs(a, b, "end") ||
            hasText(a, b, "fn main(") || startsWord(a, b, "local") || hasText(a, b, "public static"))
            return false;
        if (startsWord(a, b, "import") &&
            (hasWord(a, b, "Foundation") || hasWord(a, b, "Swift") || hasWord(a, b, "UIKit") || hasWord(a, b, "SwiftUI") ||
             hasWord(a, b, "Darwin") || hasWord(a, b, "Glibc"))) {
            strong += 2;
            continue;
        }
        if (startsWord(a, b, "func") && hasText(a, b, "(")) {
            /* Swift's `func f(_ a: Int) -> T`, not Go's `func f(a int) int` */
            const char *op = memchr(a, '(', (size_t)(b - a));
            const char *cp = op ? memchr(op, ')', (size_t)(b - op)) : NULL;
            if (hasText(a, b, "->") || (cp && memchr(op, ':', (size_t)(cp - op)))) strong++;
            continue;
        }
        if (startsWord(a, b, "guard") && hasWord(a, b, "else")) {
            strong += 2;
            continue;
        }
        /* `"\(x)"`: Swift's own */
        bool interp = false, inStr = false;
        for (const char *c = a; c + 1 < b && !interp; c++) {
            if (*c == '"') inStr = !inStr;
            else if (inStr && c[0] == '\\' && c[1] == '(') interp = true;
            else if (inStr && c[0] == '\\') c++;
        }
        if (interp) {
            strong += 2;
            continue;
        }
        static const char *const sm[] = { "[:]", "if let ", "guard let ", ".joined(separator:", ".lowercased()",
                                          ".uppercased()", ".trimmingCharacters(", ".compactMap", ".isEmpty",
                                          "String(format:", "omittingEmptySubsequences", ".keys.sorted()", NULL };
        bool st = false;
        for (int i = 0; sm[i] && !st; i++)
            if (hasText(a, b, sm[i])) st = true;
        if (st) {
            strong++;
            continue;
        }
        static const char *const wm[] = { "$0", " ?? ", ".count", ".append(", "print(", "]!", ").map {", NULL };
        for (int i = 0; wm[i]; i++)
            if (hasText(a, b, wm[i])) {
                weak++;
                break;
            }
    }
    return strong >= 2 || (strong >= 1 && weak >= 1);
}

/* ---- Kotlin, in Swift's words ----
 *
 * A hurried model with Kotlin habits (a model tester's Kotlin series, round 1394, 2026-12-10) writes `data class
 * Grade(val student: String, ...)`, `val lines = listOf(...)` over several lines, `fun parse(line: String): Grade? {`,
 * `parts[2].trim().toIntOrNull() ?: return null`, `score !in 0..100`, `for (line in lines)`, `if (g == null) {
 * skipped++; continue }` and then `grades.add(g)`, `grades.groupBy { it.course }`, `byCourse.toSortedMap()`,
 * `list.map { it.score }.average()`, `list.maxByOrNull { it.score }!!`, `"%.1f".format(avg)` in a `"$x ${e}"`
 * template, and a chain over several lines ending `.sortedWith(compareBy({ -it.second }, { it.first }))`. The build
 * said only that `data` is not Aether. Kotlin is read as Swift is, after a rewrite into Swift's words that keeps
 * each line where it was (as cs_hints.c reads TypeScript in Rust's), and the hint tells the lines in Aether. */

typedef struct {
    int k; /* 'i' a word, 'n' a number, 's' a string, 'c' a character, 'o' an operator, 0 the end */
    const char *a, *b;
    int line, match;
    const char *pre, *rep, *post;
    bool gone;
} KTok;

static PSCAL_THREAD_LOCAL KTok *g_kk;
static PSCAL_THREAD_LOCAL int g_kn;
static PSCAL_THREAD_LOCAL const char *g_kSrc, *g_kEnd;
static PSCAL_THREAD_LOCAL char *g_kPool;
static PSCAL_THREAD_LOCAL size_t g_kPoolU, g_kPoolN;
static PSCAL_THREAD_LOCAL bool g_kBad;
static PSCAL_THREAD_LOCAL bool g_kSub; /* the rewrite is a template's `${...}` */
static PSCAL_THREAD_LOCAL char g_kCls[16][48];
static PSCAL_THREAD_LOCAL char g_kClsF[16][12][48];
static PSCAL_THREAD_LOCAL int g_kClsN[16], g_kNcls;
/* the names made `mutableSetOf<T>()`: a list in Swift's words, whose `add` is `insert`, put only when it is not there */
static PSCAL_THREAD_LOCAL char g_kSetN[8][32];
static PSCAL_THREAD_LOCAL int g_kNset;

static const char *ktDup(const char *s) {
    size_t l = strlen(s);
    if (!g_kPool || g_kPoolU + l + 1 > g_kPoolN) {
        g_kBad = true;
        return "";
    }
    char *d = g_kPool + g_kPoolU;
    memcpy(d, s, l + 1);
    g_kPoolU += l + 1;
    return d;
}

static const char *ktFmt(const char *fmt, ...) {
    char tmp[3000];
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (r < 0 || (size_t)r >= sizeof(tmp)) {
        g_kBad = true;
        return "";
    }
    return ktDup(tmp);
}

static bool ktIs(int i, const char *w) {
    if (i < 0 || i >= g_kn) return false;
    size_t l = strlen(w);
    return (size_t)(g_kk[i].b - g_kk[i].a) == l && !strncmp(g_kk[i].a, w, l);
}

static bool ktCtl(int i) {
    static const char *const kw[] = { "if",   "else",  "for",  "while", "when",  "return", "val",   "var",  "fun",
                                      "in",   "is",    "as",   "do",    "class", "data",   "break", "continue",
                                      "throw", "object", "import", "package", "try", "catch", "until", NULL };
    for (int k = 0; kw[k]; k++)
        if (ktIs(i, kw[k])) return true;
    return false;
}

static bool ktId(int i) { return i >= 0 && i < g_kn && g_kk[i].k == 'i'; }
static bool ktName(int i) { return ktId(i) && !ktCtl(i); }
static void ktText(int i, char *o, size_t n) {
    snprintf(o, n, "%.*s", i >= 0 && i < g_kn ? (int)(g_kk[i].b - g_kk[i].a) : 0, i >= 0 && i < g_kn ? g_kk[i].a : "");
}

static bool ktLex(const char *a, const char *b) {
    int cap = 512, n = 0, line = 1;
    KTok *t = (KTok *)malloc(sizeof(KTok) * (size_t)(cap + 1));
    if (!t) return false;
    const char *p = a;
    while (p < b) {
        char c = *p;
        if (c == '\n') {
            line++;
            p++;
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r') {
            p++;
            continue;
        }
        if (c == '/' && p + 1 < b && p[1] == '/') {
            while (p < b && *p != '\n') p++;
            continue;
        }
        if (c == '/' && p + 1 < b && p[1] == '*') {
            p += 2;
            while (p + 1 < b && !(p[0] == '*' && p[1] == '/')) {
                if (*p == '\n') line++;
                p++;
            }
            p = p + 2 <= b ? p + 2 : b;
            continue;
        }
        if (n >= cap) {
            cap *= 2;
            KTok *nt = (KTok *)realloc(t, sizeof(KTok) * (size_t)(cap + 1));
            if (!nt) {
                free(t);
                return false;
            }
            t = nt;
        }
        KTok *k = &t[n++];
        memset(k, 0, sizeof(*k));
        k->a = p;
        k->line = line;
        k->match = -1;
        if (isalpha((unsigned char)c) || c == '_') {
            while (p < b && wordCh(*p)) p++;
            k->k = 'i';
        } else if (isdigit((unsigned char)c)) {
            while (p < b && (isalnum((unsigned char)*p) || *p == '_' || (*p == '.' && p + 1 < b && isdigit((unsigned char)p[1]))))
                p++;
            k->k = 'n';
        } else if (c == '"') {
            if (p + 2 < b && p[1] == '"' && p[2] == '"') {
                free(t);
                return false;
            }
            p++;
            int d = 0;
            while (p < b) {
                if (*p == '\n') {
                    free(t);
                    return false;
                }
                if (*p == '\\' && p + 1 < b) {
                    p += 2;
                    continue;
                }
                if (*p == '$' && p + 1 < b && p[1] == '{') {
                    d++;
                    p += 2;
                    continue;
                }
                if (d > 0 && *p == '{') d++;
                else if (d > 0 && *p == '}') d--;
                else if (d > 0 && *p == '"') {
                    p++;
                    while (p < b && *p != '"' && *p != '\n') p += *p == '\\' ? 2 : 1;
                } else if (*p == '"') break;
                p++;
            }
            if (p >= b) {
                free(t);
                return false;
            }
            p++;
            k->k = 's';
        } else if (c == '\'') {
            p++;
            while (p < b && *p != '\'' && *p != '\n') p += *p == '\\' ? 2 : 1;
            if (p >= b || *p != '\'') {
                free(t);
                return false;
            }
            p++;
            k->k = 'c';
        } else {
            static const char *const ops[] = { "!in", "!is", "===", "!==", "..<", "?:", "?.", "!!", "==", "!=", "<=",
                                               ">=",  "&&",  "||",  "->",  "::",  "..", "++", "--", "+=", "-=", "*=",
                                               "/=",  "%=",  NULL };
            int len = 1;
            for (int i = 0; ops[i]; i++) {
                size_t ol = strlen(ops[i]);
                if ((size_t)(b - p) < ol || strncmp(p, ops[i], ol)) continue;
                if ((!strcmp(ops[i], "!in") || !strcmp(ops[i], "!is")) && p + ol < b && wordCh(p[ol])) continue;
                len = (int)ol;
                break;
            }
            p += len;
            k->k = 'o';
        }
        k->b = p;
    }
    memset(&t[n], 0, sizeof(t[n]));
    t[n].a = t[n].b = b;
    t[n].line = line + 1;
    t[n].match = -1;
    int st[512], sp = 0;
    for (int i = 0; i < n; i++) {
        if (t[i].k != 'o' || t[i].b - t[i].a != 1) continue;
        char ch = *t[i].a;
        if (ch == '(' || ch == '[' || ch == '{') {
            if (sp < 512) st[sp++] = i;
        } else if ((ch == ')' || ch == ']' || ch == '}') && sp > 0) {
            int o = st[--sp];
            t[o].match = i;
            t[i].match = o;
        }
    }
    free(g_kk);
    g_kk = t;
    g_kn = n;
    g_kSrc = a;
    g_kEnd = b;
    return true;
}

/* tokens from..to-1 as they now read; `sub` (a word) reads as `by` where it is given */
static void ktEmitSub(int from, int to, const char *sub, const char *by, SBuf *o) {
    for (int i = from; i < to && i < g_kn; i++) {
        KTok *k = &g_kk[i];
        if (i > from) {
            const char *gs = g_kk[i - 1].b;
            if (k->gone) {
                for (const char *g = gs; g < k->a; g++)
                    if (*g == '\n') bputn(o, "\n", 1);
            } else bputn(o, gs, (size_t)(k->a - gs));
        }
        if (k->gone) continue;
        if (k->pre) bput(o, k->pre);
        if (sub && k->k == 'i' && ktIs(i, sub)) bput(o, by);
        else if (k->rep) bput(o, k->rep);
        else bputn(o, k->a, (size_t)(k->b - k->a));
        if (k->post) bput(o, k->post);
    }
}

static const char *ktRange(int from, int to, const char *sub, const char *by) {
    char tmp[2500];
    SBuf o;
    binit(&o, tmp, sizeof(tmp));
    ktEmitSub(from, to, sub, by, &o);
    if (!o.ok) {
        g_kBad = true;
        return "";
    }
    return ktDup(tmp);
}

static void ktPre(int i, const char *s) {
    /* a token the rewrite dropped, `Math` of `Math.round(x)`, gives its text before to the next (a model tester's Kotlin
       series, walked ahead of round 1444) */
    while (i >= 0 && i + 1 < g_kn && g_kk[i].gone) i++;
    if (i < 0 || i >= g_kn) return;
    g_kk[i].pre = g_kk[i].pre ? ktFmt("%s%s", s, g_kk[i].pre) : ktDup(s);
}
static void ktPost(int i, const char *s) {
    if (i < 0 || i >= g_kn) return;
    g_kk[i].post = g_kk[i].post ? ktFmt("%s%s", g_kk[i].post, s) : ktDup(s);
}
static void ktRep(int i, const char *s) {
    if (i >= 0 && i < g_kn) g_kk[i].rep = ktDup(s);
}
static void ktGone(int from, int to) {
    for (int i = from; i < to && i < g_kn; i++) g_kk[i].gone = true;
}

/* tokens from..to-1 as one text, on one line */
static bool ktSet(int from, int to, const char *s) {
    if (from < 0 || to > g_kn || from >= to || g_kk[from].line != g_kk[to - 1].line) return false;
    ktRep(from, s);
    g_kk[from].pre = g_kk[from].post = NULL;
    ktGone(from + 1, to);
    return true;
}

/* the first token of the value that ends at token last: `parts[2].trim()` */
static int ktChainStart(int last) {
    int j = last;
    for (int guard = 0; guard < 200 && j >= 0; guard++) {
        if (ktIs(j, "!!")) {
            j--;
            continue;
        }
        if (ktIs(j, ")") || ktIs(j, "]") || ktIs(j, "}")) {
            int m = g_kk[j].match;
            if (m < 0) return -1;
            if (m > 0 && (ktName(m - 1) || ktIs(m - 1, ")") || ktIs(m - 1, "]") || ktIs(m - 1, "!!") ||
                          (ktIs(m - 1, ">") && *g_kk[m].a == '('))) {
                j = m - 1;
                if (ktIs(j, ">")) return -1;
                continue;
            }
            j = m;
        } else if (!(ktName(j) || g_kk[j].k == 's' || g_kk[j].k == 'n' || g_kk[j].k == 'c' || ktIs(j, "this")))
            return -1;
        if (j > 0 && (ktIs(j - 1, ".") || ktIs(j - 1, "?."))) {
            j -= 2;
            continue;
        }
        return j;
    }
    return -1;
}

/* the token after the statement that starts at i: to its line's end, a `;`, the `}` or `else` that ends it */
static int ktStmtEnd(int i) {
    int d = 0, j = i;
    for (; j < g_kn; j++) {
        if (j > i && d == 0 && g_kk[j].line != g_kk[j - 1].line) break;
        if (d == 0 && (ktIs(j, ";") || ktIs(j, "else"))) break;
        if (ktIs(j, "(") || ktIs(j, "[") || ktIs(j, "{")) d++;
        else if (ktIs(j, ")") || ktIs(j, "]") || ktIs(j, "}")) {
            if (d == 0) break;
            d--;
        }
    }
    return j;
}

/* the token after an operand that starts at i: `0..100` in `x !in 0..100 && ...` */
static int ktOperandEnd(int i) {
    int d = 0, j = i;
    for (; j < g_kn; j++) {
        if (j > i && d == 0 && g_kk[j].line != g_kk[j - 1].line) break;
        if (d == 0 && (ktIs(j, "&&") || ktIs(j, "||") || ktIs(j, ",") || ktIs(j, "->") || ktIs(j, ";") ||
                       ktIs(j, "?:") || ktIs(j, "==") || ktIs(j, "!=") || ktIs(j, "else") || ktIs(j, "{")))
            break;
        if (ktIs(j, "(") || ktIs(j, "[") || (ktIs(j, "{") && d > 0)) d++;
        else if (ktIs(j, ")") || ktIs(j, "]") || ktIs(j, "}")) {
            if (d == 0) break;
            d--;
        }
    }
    return j;
}

/* a Kotlin type from token i in Swift's words; the token after it, or -1 */
static int ktType(int i, char *o, size_t n) {
    if (pscalStackLow()) return -1;
    if (!ktId(i)) return -1;
    char nm[48];
    ktText(i, nm, sizeof(nm));
    int j = i + 1;
    char ar[3][200];
    int na = 0;
    if (ktIs(j, "<")) {
        j++;
        for (;;) {
            if (na >= 3) return -1;
            j = ktType(j, ar[na], sizeof(ar[na]));
            if (j < 0) return -1;
            na++;
            if (ktIs(j, ",")) {
                j++;
                continue;
            }
            if (ktIs(j, ">")) {
                j++;
                break;
            }
            return -1;
        }
    }
    bool q = ktIs(j, "?");
    if (q) j++;
    static const char *const lists[] = { "List", "MutableList", "ArrayList", "Collection", "Iterable", "Array",
                                         "Sequence", "MutableCollection", NULL };
    static const char *const maps[] = { "Map", "MutableMap", "HashMap", "LinkedHashMap", "TreeMap", "SortedMap", NULL };
    static const char *const sets[] = { "Set", "MutableSet", "HashSet", "LinkedHashSet", "TreeSet", NULL };
    char s[400];
    s[0] = '\0';
    if (!na) {
        if (!strcmp(nm, "Int") || !strcmp(nm, "Long") || !strcmp(nm, "Short") || !strcmp(nm, "Byte")) snprintf(s, sizeof(s), "Int");
        else if (!strcmp(nm, "Double") || !strcmp(nm, "Float") || !strcmp(nm, "Number")) snprintf(s, sizeof(s), "Double");
        else if (!strcmp(nm, "String") || !strcmp(nm, "CharSequence")) snprintf(s, sizeof(s), "String");
        else if (!strcmp(nm, "Boolean")) snprintf(s, sizeof(s), "Bool");
        else if (!strcmp(nm, "Unit")) snprintf(s, sizeof(s), "Void");
        else if (!strcmp(nm, "IntArray") || !strcmp(nm, "LongArray")) snprintf(s, sizeof(s), "[Int]");
        else if (!strcmp(nm, "DoubleArray") || !strcmp(nm, "FloatArray")) snprintf(s, sizeof(s), "[Double]");
        else if (!strcmp(nm, "Char")) return -1;
        else snprintf(s, sizeof(s), "%s", nm);
    }
    for (int k = 0; lists[k] && !s[0]; k++)
        if (!strcmp(nm, lists[k]) && na == 1) snprintf(s, sizeof(s), "[%s]", ar[0]);
    for (int k = 0; maps[k] && !s[0]; k++)
        if (!strcmp(nm, maps[k]) && na == 2) snprintf(s, sizeof(s), "[%s: %s]", ar[0], ar[1]);
    for (int k = 0; sets[k] && !s[0]; k++)
        if (!strcmp(nm, sets[k]) && na == 1) snprintf(s, sizeof(s), "Set<%s>", ar[0]);
    if (!s[0] && !strcmp(nm, "Pair") && na == 2) snprintf(s, sizeof(s), "(%s, %s)", ar[0], ar[1]);
    if (!s[0] && !strcmp(nm, "Triple") && na == 3) snprintf(s, sizeof(s), "(%s, %s, %s)", ar[0], ar[1], ar[2]);
    if (!s[0]) return -1;
    if (snprintf(o, n, "%s%s", s, q ? "?" : "") >= (int)n) return -1;
    return j;
}

/* a type at token i, in place: the token after it, or -1 */
static int ktTypeAt(int i) {
    char s[400];
    int e = ktType(i, s, sizeof(s));
    if (e < 0 || !ktSet(i, e, s)) return -1;
    return e;
}

/* a string with `$x` and `${e}`: Swift's `\(x)` and `\(e)` */
static bool ktRewriteExpr(const char *a, const char *b, char *o, size_t n);

static const char *ktString(int i) {
    const char *a = g_kk[i].a + 1, *b = g_kk[i].b - 1;
    if (!memchr(a, '$', (size_t)(b - a))) return NULL;
    char out[2500];
    SBuf o;
    binit(&o, out, sizeof(out));
    bput(&o, "\"");
    for (const char *p = a; p < b;) {
        if (*p == '\\' && p + 1 < b) {
            if (p[1] == '$') bput(&o, "$");
            else bputn(&o, p, 2);
            p += 2;
            continue;
        }
        if (*p == '$' && p + 1 < b && p[1] == '{') {
            const char *e = p + 2;
            int d = 1;
            while (e < b && d > 0) {
                if (*e == '"') {
                    e++;
                    while (e < b && *e != '"') e += *e == '\\' ? 2 : 1;
                } else if (*e == '{') d++;
                else if (*e == '}') d--;
                if (d > 0) e++;
            }
            if (e >= b) return NULL;
            char ex[1500];
            if (!ktRewriteExpr(p + 2, e, ex, sizeof(ex))) return NULL;
            bputf(&o, "\\(%s)", ex);
            p = e + 1;
            continue;
        }
        if (*p == '$' && p + 1 < b && identStart(p[1])) {
            const char *e = p + 1;
            while (e < b && wordCh(*e)) e++;
            if (e - p - 1 == 2 && !strncmp(p + 1, "it", 2)) bput(&o, "\\($0)");
            else bputf(&o, "\\(%.*s)", (int)(e - p - 1), p + 1);
            p = e;
            continue;
        }
        bputn(&o, p, 1);
        p++;
    }
    bput(&o, "\"");
    return o.ok ? ktDup(out) : NULL;
}

/* the words of a lambda `{ [params ->] body }` at the `{` open: its parameter (or `it`) and its body */
static bool ktLambda(int open, char *param, size_t pn, int *bodyFrom, int *bodyTo) {
    int close = g_kk[open].match;
    if (close < 0) return false;
    snprintf(param, pn, "it");
    *bodyFrom = open + 1;
    *bodyTo = close;
    for (int j = open + 1; j < close; j++) {
        if (ktIs(j, "->")) {
            if (j == open + 2 && ktName(open + 1)) {
                ktText(open + 1, param, pn);
                *bodyFrom = j + 1;
            } else return false;
            break;
        }
        if (!(ktName(j) || ktIs(j, ",") || ktIs(j, "(") || ktIs(j, ")") || ktIs(j, "_") || ktIs(j, ":"))) break;
    }
    return *bodyFrom < *bodyTo;
}

/* the first pass: words, strings and operators, each in Swift's words */
static void ktWords(void) {
    if (pscalStackLow()) {
        g_kBad = true;
        return;
    }
    for (int i = 0; i < g_kn && !g_kBad; i++) {
        KTok *k = &g_kk[i];
        if (k->k == 's') {
            const char *s = ktString(i);
            if (s) k->rep = s;
            else if (memchr(k->a, '$', (size_t)(k->b - k->a))) g_kBad = true;
            continue;
        }
        if (k->k == 'c') {
            k->rep = ktFmt("\"%.*s\"", (int)(k->b - k->a - 2), k->a + 1);
            continue;
        }
        if (k->k == 'n') {
            size_t l = (size_t)(k->b - k->a);
            if (l > 1 && strchr("LlfFdD", k->a[l - 1]) && !(k->a[l - 1] == 'f' && l > 2 && k->a[0] == '0' && (k->a[1] == 'x' || k->a[1] == 'X')))
                k->rep = ktFmt("%.*s", (int)(l - 1), k->a);
            continue;
        }
        if (k->k == 'o') {
            if (ktIs(i, "?:")) k->rep = "??";
            else if (ktIs(i, "!!")) k->rep = "!";
            else if (ktIs(i, "===")) k->rep = "==";
            else if (ktIs(i, "!==")) k->rep = "!=";
            else if (ktIs(i, "..")) k->rep = "...";
            else if ((ktIs(i, "++") || ktIs(i, "--")) && i > 0 && (ktName(i - 1) || ktIs(i - 1, "]") || ktIs(i - 1, ")")) &&
                     g_kk[i - 1].b == k->a)
                k->rep = ktIs(i, "++") ? " += 1" : " -= 1";
            else if (ktIs(i, "!in")) k->rep = "!in";
            continue;
        }
        bool member = i > 0 && (ktIs(i - 1, ".") || ktIs(i - 1, "?."));
        bool call = ktIs(i + 1, "(");
        bool empty = call && ktIs(i + 2, ")");
        bool lam = ktIs(i + 1, "{");
        if (!member) {
            if (ktIs(i, "fun")) k->rep = "func";
            else if (ktIs(i, "val")) k->rep = "let";
            else if (ktIs(i, "null")) k->rep = "nil";
            else if (ktIs(i, "it")) k->rep = "$0";
            else if (ktIs(i, "this")) k->rep = "self";
            else if (ktIs(i, "until")) k->rep = "..<";
            else if ((ktIs(i, "const") || ktIs(i, "lateinit") || ktIs(i, "private") || ktIs(i, "public") ||
                      ktIs(i, "internal") || ktIs(i, "protected") || ktIs(i, "override") || ktIs(i, "open") ||
                      ktIs(i, "inline")) &&
                     ktId(i + 1) && g_kk[i + 1].line == k->line)
                k->gone = true;
            else if ((ktIs(i, "package") || ktIs(i, "import")) && (i == 0 || g_kk[i - 1].line != k->line)) {
                int e = i + 1;
                while (e < g_kn && g_kk[e].line == k->line) e++;
                ktSet(i, e, "import Foundation");
            } else if (ktIs(i, "println") && call) {
                k->rep = "print";
                if (empty) ktPost(i + 1, "\"\"");
            } else if (ktIs(i, "print") && call && g_kk[i + 1].match > 0)
                ktPre(g_kk[i + 1].match, ", terminator: \"\"");
            else if ((ktIs(i, "maxOf") || ktIs(i, "minOf")) && call) k->rep = ktIs(i, "maxOf") ? "max" : "min";
            else if (ktIs(i, "Math") && ktIs(i + 1, ".") && ktId(i + 2)) {
                k->gone = true;
                g_kk[i + 1].gone = true;
            } else if (ktIs(i, "Pair") && call) k->rep = "";
            else if (ktIs(i, "String") && ktIs(i + 1, ".") && ktIs(i + 2, "format") && ktIs(i + 3, "(")) {
                ktSet(i, i + 4, "String(format: ");
            } else if (call || ktIs(i + 1, "<")) {
                /* `listOf(...)`, `mutableListOf<Grade>()`, `mutableMapOf<String, Int>()`, `mapOf(a to b)` */
                static const char *const lst[] = { "listOf", "mutableListOf", "arrayListOf", "arrayOf", "emptyList",
                                                   "intArrayOf", "doubleArrayOf", "ArrayList", NULL };
                static const char *const mp[] = { "mapOf", "mutableMapOf", "hashMapOf", "linkedMapOf", "emptyMap",
                                                  "HashMap", "LinkedHashMap", "sortedMapOf", NULL };
                static const char *const st[] = { "setOf", "mutableSetOf", "hashSetOf", "emptySet", "HashSet",
                                                  "linkedSetOf", NULL };
                int kind = 0;
                for (int q = 0; lst[q] && !kind; q++)
                    if (ktIs(i, lst[q])) kind = 1;
                for (int q = 0; mp[q] && !kind; q++)
                    if (ktIs(i, mp[q])) kind = 2;
                for (int q = 0; st[q] && !kind; q++)
                    if (ktIs(i, st[q])) kind = 3;
                if (!kind) continue;
                int j = i + 1;
                char ta[3][200];
                int nta = 0;
                if (ktIs(j, "<")) {
                    j++;
                    for (;;) {
                        if (nta >= 2) break;
                        j = ktType(j, ta[nta], sizeof(ta[nta]));
                        if (j < 0) break;
                        nta++;
                        if (ktIs(j, ",")) {
                            j++;
                            continue;
                        }
                        break;
                    }
                    if (j < 0 || !ktIs(j, ">")) continue;
                    j++;
                }
                if (!ktIs(j, "(") || g_kk[j].match < 0) continue;
                int c = g_kk[j].match;
                if (c == j + 1) {
                    const char *s = NULL;
                    if (kind == 1) s = nta == 1 ? ktFmt("[%s]()", ta[0]) : "[]";
                    else if (kind == 2) s = nta == 2 ? ktFmt("[%s: %s]()", ta[0], ta[1]) : "[:]";
                    else if (nta == 1 && ktIs(i - 1, "=") && ktName(i - 2) && (ktIs(i - 3, "val") || ktIs(i - 3, "var")) &&
                             g_kNset < 8) {
                        /* `val seen = mutableSetOf<Int>()`: a list, `[Int]()`, whose `add` puts what is not there yet
                           (a model tester's Kotlin series, walked ahead of round 1442) */
                        ktText(i - 2, g_kSetN[g_kNset++], sizeof(g_kSetN[0]));
                        s = ktFmt("[%s]()", ta[0]);
                    } else
                        s = nta == 1 ? ktFmt("Set<%s>()", ta[0]) : NULL;
                    if (s) ktSet(i, c + 1, s);
                    continue;
                }
                ktGone(i, j);
                g_kk[i].gone = false;
                ktRep(i, kind == 3 ? "Set([" : "[");
                g_kk[j].gone = true;
                ktRep(c, kind == 3 ? "])" : "]");
                if (kind == 2)
                    for (int q = j + 1, d = 0; q < c; q++) {
                        if (ktIs(q, "(") || ktIs(q, "[") || ktIs(q, "{")) d++;
                        else if (ktIs(q, ")") || ktIs(q, "]") || ktIs(q, "}")) d--;
                        else if (!d && ktIs(q, "to")) ktRep(q, ":");
                    }
            }
            continue;
        }
        /* `.member` */
        int c = call ? g_kk[i + 1].match : -1;
        if (ktIs(i, "size") || ktIs(i, "length")) {
            if (!call) k->rep = "count";
        } else if (ktIs(i, "add") && call) {
            bool set = false;
            if (ktIs(i - 1, ".") && ktName(i - 2) && !ktIs(i - 3, ".")) {
                char rn[32];
                ktText(i - 2, rn, sizeof(rn));
                for (int q = 0; q < g_kNset && !set; q++) set = !strcmp(g_kSetN[q], rn);
            }
            k->rep = set ? "insert" : "append";
        }
        else if (ktIs(i, "addAll") && call) {
            k->rep = "append";
            ktPost(i + 1, "contentsOf: ");
        } else if (ktIs(i, "isEmpty") && empty) {
            ktGone(i + 1, i + 3);
        } else if (ktIs(i, "isNotEmpty") && empty) {
            int s = ktChainStart(i - 2);
            if (s < 0) continue;
            k->rep = "isEmpty";
            ktGone(i + 1, i + 3);
            ktPre(s, "!");
        } else if (ktIs(i, "isBlank") && empty) {
            k->rep = "trimmingCharacters(in: .whitespaces).isEmpty";
            ktGone(i + 1, i + 3);
        } else if (ktIs(i, "trim") && empty) {
            k->rep = "trimmingCharacters";
            ktPost(i + 1, "in: .whitespaces");
        } else if ((ktIs(i, "lowercase") || ktIs(i, "toLowerCase")) && empty) k->rep = "lowercased";
        else if ((ktIs(i, "uppercase") || ktIs(i, "toUpperCase")) && empty) k->rep = "uppercased";
        else if (ktIs(i, "startsWith") && call) k->rep = "hasPrefix";
        else if (ktIs(i, "endsWith") && call) k->rep = "hasSuffix";
        else if (ktIs(i, "split") && call && !empty) {
            k->rep = "components";
            ktPost(i + 1, "separatedBy: ");
        } else if (ktIs(i, "replace") && call && c > 0) {
            int cm = -1;
            for (int q = i + 2, d = 0; q < c && cm < 0; q++) {
                if (ktIs(q, "(") || ktIs(q, "[")) d++;
                else if (ktIs(q, ")") || ktIs(q, "]")) d--;
                else if (!d && ktIs(q, ",")) cm = q;
            }
            if (cm < 0) continue;
            k->rep = "replacingOccurrences";
            ktPost(i + 1, "of: ");
            ktPost(cm, " with:");
        } else if (ktIs(i, "containsKey") && call) k->rep = "keys.contains";
        else if ((ktIs(i, "getOrDefault") || ktIs(i, "get") || ktIs(i, "getValue")) && call && c > 0) {
            g_kk[i - 1].gone = true;
            k->gone = true;
            ktRep(i + 1, "[");
            ktRep(c, ktIs(i, "getValue") ? "]!" : "]");
            if (ktIs(i, "getOrDefault"))
                for (int q = i + 2, d = 0; q < c; q++) {
                    if (ktIs(q, "(") || ktIs(q, "[")) d++;
                    else if (ktIs(q, ")") || ktIs(q, "]")) d--;
                    else if (!d && ktIs(q, ",")) {
                        ktPost(q, " default:");
                        break;
                    }
                }
        } else if (ktIs(i, "getOrPut") && call && c > 0 && ktIs(c + 1, "{") && g_kk[c + 1].match > 0) {
            /* `m.getOrPut(k) { v }`: `m.getOrPut(k, v)`, which the reader tells (round 1396) */
            ktRep(c, ",");
            g_kk[c + 1].gone = true;
            ktRep(g_kk[c + 1].match, ")");
        } else if (ktIs(i, "getOrElse") && call && c > 0 && ktIs(c + 1, "{") && g_kk[c + 1].match > 0) {
            g_kk[i - 1].gone = true;
            k->gone = true;
            ktRep(i + 1, "[");
            ktRep(c, ",");
            ktRep(c + 1, " default:");
            ktRep(g_kk[c + 1].match, "]");
        } else if ((ktIs(i, "toList") || ktIs(i, "toMutableList") || ktIs(i, "toMap") || ktIs(i, "toMutableMap") ||
                    ktIs(i, "toTypedArray") || ktIs(i, "asSequence") || ktIs(i, "asIterable")) &&
                   empty) {
            ktGone(i - 1, i + 3);
        } else if (ktIs(i, "entries") && !call) {
            ktGone(i - 1, i + 1);
        } else if ((ktIs(i, "first") || ktIs(i, "second")) && !call) k->rep = ktIs(i, "first") ? "key" : "value";
        else if (ktIs(i, "toSortedMap") && empty) {
            k->rep = "sorted";
            ktPost(i + 1, "by: { $0.key < $1.key }");
        } else if (ktIs(i, "sum") && empty) {
            k->rep = "reduce";
            ktPost(i + 1, "0, +");
        } else if (ktIs(i, "sumOf") && lam && g_kk[i + 1].match > 0) {
            k->rep = "map";
            ktPost(g_kk[i + 1].match, ".reduce(0, +)");
        } else if (ktIs(i, "count") && lam && g_kk[i + 1].match > 0) {
            k->rep = "filter";
            ktPost(g_kk[i + 1].match, ".count");
        } else if (ktIs(i, "count") && empty) ktGone(i + 1, i + 3);
        else if ((ktIs(i, "maxOrNull") || ktIs(i, "minOrNull")) && empty) k->rep = ktIs(i, "maxOrNull") ? "max" : "min";
        else if ((ktIs(i, "max") || ktIs(i, "min")) && empty) ktPost(i + 2, "!");
        else if (ktIs(i, "sortedDescending") && empty) {
            k->rep = "sorted";
            ktPost(i + 1, "by: >");
        } else if (ktIs(i, "mapNotNull") && lam) k->rep = "compactMap";
        else if (ktIs(i, "fold") && call) k->rep = "reduce";
        else if (ktIs(i, "withIndex") && empty) k->rep = "enumerated";
        else if (ktIs(i, "take") && call) k->rep = "prefix";
        else if (ktIs(i, "takeLast") && call) k->rep = "suffix";
        else if (ktIs(i, "drop") && call) k->rep = "dropFirst";
        else if ((ktIs(i, "first") || ktIs(i, "last")) && empty) {
            ktGone(i + 1, i + 3);
            ktPost(i, "!");
        } else if ((ktIs(i, "firstOrNull") || ktIs(i, "lastOrNull")) && empty) {
            k->rep = ktIs(i, "firstOrNull") ? "first" : "last";
            ktGone(i + 1, i + 3);
        } else if (ktIs(i, "joinToString") && ((call && c > 0 && ktIs(c + 1, "{") && g_kk[c + 1].match > 0) ||
                                                (lam && g_kk[i + 1].match > 0))) {
            /* `xs.joinToString(", ") { ... }`: `xs.map { ... }.joined(separator: ", ")` (round 1396) */
            int lb = call ? c + 1 : i + 1;
            const char *sep = call && c > i + 2 ? ktRange(i + 2, c, NULL, NULL) : "\", \"";
            k->rep = "map";
            if (call) ktGone(i + 1, c + 1);
            ktPost(g_kk[lb].match, ktFmt(".joined(separator: %s)", sep));
        } else if (ktIs(i, "joinToString") && call && !ktIs(c + 1, "{")) {
            k->rep = "joined";
            if (empty) ktPost(i + 1, "separator: \", \"");
            else ktPost(i + 1, "separator: ");
        } else if ((ktIs(i, "toInt") || ktIs(i, "toIntOrNull") || ktIs(i, "toDouble") || ktIs(i, "toDoubleOrNull") ||
                    ktIs(i, "toLong") || ktIs(i, "toLongOrNull") || ktIs(i, "toFloat") || ktIs(i, "toString")) &&
                   empty) {
            int s = ktChainStart(i - 2);
            if (s < 0) continue;
            bool dbl = ktIs(i, "toDouble") || ktIs(i, "toDoubleOrNull") || ktIs(i, "toFloat");
            bool orNull = ktIs(i, "toIntOrNull") || ktIs(i, "toDoubleOrNull") || ktIs(i, "toLongOrNull");
            ktPre(s, ktIs(i, "toString") ? "String(" : dbl ? "Double(" : "Int(");
            ktGone(i - 1, i + 2);
            ktRep(i + 2, orNull || ktIs(i, "toString") ? ")" : ")!");
        } else if (ktIs(i, "format") && call && i >= 2 && g_kk[i - 2].k == 's') {
            ktPre(i - 2, "String(format: ");
            g_kk[i - 1].gone = true;
            k->gone = true;
            ktRep(i + 1, ", ");
            if (empty) ktRep(i + 1, "");
        }
    }
}

static int ktFindCls(int i) {
    char nm[48];
    ktText(i, nm, sizeof(nm));
    for (int c = 0; c < g_kNcls; c++)
        if (!strcmp(g_kCls[c], nm)) return c;
    return -1;
}

/* `data class Grade(val student: String, ...)`: `struct Grade { let student: String; ... }` */
static void ktClasses(void) {
    for (int i = 0; i + 2 < g_kn && !g_kBad; i++) {
        if (!ktIs(i, "class") || !ktName(i + 1) || g_kNcls >= 16) continue;
        if (i > 0 && g_kk[i - 1].line == g_kk[i].line && !ktIs(i - 1, "data")) continue;
        if (ktIs(i + 2, "{")) {
            /* `class Stock {`: a type with a body (round 1396) */
            ktRep(i, "struct");
            continue;
        }
        if (!ktIs(i + 2, "(")) continue;
        int c = g_kk[i + 2].match;
        if (c < 0) continue;
        /* `class Stock(val sku: String) {`: the constructor's fields stay in their parentheses, and the Swift reader
         * reads the type with its methods (round 1396) */
        bool body = ktIs(c + 1, "{") && g_kk[c + 1].line == g_kk[c].line;
        int ci = g_kNcls;
        ktText(i + 1, g_kCls[ci], sizeof(g_kCls[ci]));
        g_kClsN[ci] = 0;
        bool ok = true;
        for (int p = i + 3; p < c && ok;) {
            int q = p;
            if (ktIs(q, "val") || ktIs(q, "var")) q++;
            else ok = false;
            if (!ok || !ktName(q) || !ktIs(q + 1, ":") || g_kClsN[ci] >= 12) {
                ok = false;
                break;
            }
            ktText(q, g_kClsF[ci][g_kClsN[ci]++], 48);
            int e = ktTypeAt(q + 2);
            if (e < 0) {
                ok = false;
                break;
            }
            int d = 0;
            while (e < c && !(d == 0 && ktIs(e, ","))) {
                if (ktIs(e, "(") || ktIs(e, "[")) d++;
                else if (ktIs(e, ")") || ktIs(e, "]")) d--;
                e++;
            }
            if (e < c && !body) ktRep(e, ";");
            p = e + 1;
        }
        if (!ok) {
            g_kBad = true;
            return;
        }
        g_kNcls++;
        if (i > 0 && ktIs(i - 1, "data")) g_kk[i - 1].gone = true;
        ktRep(i, "struct");
        if (body) continue;
        ktRep(i + 2, " { ");
        ktRep(c, " }");
    }
}

/* the parameters of `fun f(a: Int, b: String = "")` take `_`, and their types Swift's words */
static void ktFunHeads(void) {
    for (int i = 0; i + 2 < g_kn && !g_kBad; i++) {
        if (!ktIs(i, "fun")) continue;
        int j = i + 1;
        if (ktIs(j, "<") ) {
            g_kBad = true;
            return;
        }
        if (!ktName(j) || !ktIs(j + 1, "(")) {
            g_kBad = true;
            return;
        }
        int o = j + 1, c = g_kk[o].match;
        if (c < 0) {
            g_kBad = true;
            return;
        }
        if (ktIs(j, "main") && c > o + 1) ktGone(o + 1, c);
        else
            for (int p = o + 1; p < c;) {
                if (ktIs(p, "vararg")) {
                    g_kBad = true;
                    return;
                }
                if (!ktName(p) || !ktIs(p + 1, ":")) {
                    g_kBad = true;
                    return;
                }
                ktPre(p, "_ ");
                int e = ktTypeAt(p + 2);
                if (e < 0) {
                    g_kBad = true;
                    return;
                }
                int d = 0;
                while (e < c && !(d == 0 && ktIs(e, ","))) {
                    if (ktIs(e, "(") || ktIs(e, "[")) d++;
                    else if (ktIs(e, ")") || ktIs(e, "]")) d--;
                    e++;
                }
                p = e + 1;
            }
        int r = c + 1;
        if (ktIs(r, ":")) {
            ktRep(r, " ->");
            r = ktTypeAt(r + 1);
            if (r < 0) {
                g_kBad = true;
                return;
            }
        }
        if (ktIs(r, "=")) {
            int e = ktStmtEnd(r + 1);
            ktRep(r, "{ return");
            ktPost(e - 1, " }");
        }
    }
}

/* `val x: Int = 0`, and `val n = s.toIntOrNull() ?: continue`: Swift's `guard let n = Int(s) else { continue }` */
static void ktDecls(void) {
    for (int i = 0; i + 1 < g_kn && !g_kBad; i++) {
        if (!(ktIs(i, "val") || ktIs(i, "var"))) continue;
        int j = i + 1;
        if (ktName(j) && ktIs(j + 1, ":")) {
            if (ktTypeAt(j + 2) < 0) {
                g_kBad = true;
                return;
            }
        }
        int e = ktStmtEnd(i);
        for (int q = i + 1, d = 0; q < e; q++) {
            if (ktIs(q, "(") || ktIs(q, "[") || ktIs(q, "{")) d++;
            else if (ktIs(q, ")") || ktIs(q, "]") || ktIs(q, "}")) d--;
            else if (!d && ktIs(q, "?:") &&
                     (ktIs(q + 1, "return") || ktIs(q + 1, "continue") || ktIs(q + 1, "break"))) {
                ktRep(i, "guard let");
                ktRep(q, "else {");
                ktPost(e - 1, " }");
                break;
            }
        }
    }
}

/* `if (c) x`, `while (c) {`, `for (x in xs) x`: Swift's heads, and a lone statement in braces */
static void ktBody(int from) {
    if (from >= g_kn || ktIs(from, "{")) return;
    if (ktIs(from, "if")) {
        /* `else if (c)`: its own head */
        return;
    }
    int e = ktStmtEnd(from);
    if (e <= from) return;
    ktPre(from, "{ ");
    ktPost(e - 1, " }");
}

static void ktHeads(void) {
    for (int i = 0; i + 1 < g_kn && !g_kBad; i++) {
        if ((ktIs(i, "if") || ktIs(i, "while") || ktIs(i, "for")) && ktIs(i + 1, "(")) {
            int c = g_kk[i + 1].match;
            if (c < 0) continue;
            bool expr = ktIs(i, "if") && ((i == 0 && g_kSub) || (i > 0 &&
                        (ktIs(i - 1, "=") || ktIs(i - 1, "return") || ktIs(i - 1, "(") || ktIs(i - 1, ",") ||
                         ktIs(i - 1, "->") || ktIs(i - 1, "+") || ktIs(i - 1, "?:"))));
            if (expr) {
                int el = -1;
                for (int q = c + 1, d = 0; q < g_kn; q++) {
                    if (ktIs(q, "(") || ktIs(q, "[") || ktIs(q, "{")) d++;
                    else if (ktIs(q, ")") || ktIs(q, "]") || ktIs(q, "}")) {
                        if (!d) break;
                        d--;
                    } else if (!d && ktIs(q, "else")) {
                        el = q;
                        break;
                    } else if (!d && g_kk[q].line != g_kk[c].line) break;
                }
                if (el < 0 || ktIs(c + 1, "{") || ktIs(el + 1, "{")) continue;
                int e = ktOperandEnd(el + 1);
                ktRep(i, "(");
                ktRep(i + 1, "");
                ktRep(c, " ?");
                ktRep(el, ":");
                ktPost(e - 1, ")");
                continue;
            }
            ktRep(i + 1, "");
            ktRep(c, "");
            ktBody(c + 1);
        } else if (ktIs(i, "else") && !ktIs(i + 1, "{") && !ktIs(i + 1, "if") && g_kk[i].rep == NULL)
            ktBody(i + 1);
        else if (ktIs(i, "do") && ktIs(i + 1, "{"))
            ktRep(i, "repeat");
    }
}

/* `when (op) {` with `"in" -> ...` arms on their own lines: Swift's `switch op {` and `case "in": ...`; `else ->` is
 * `default:`, an arm's `{ }` goes, and `when {` with conditions is `switch true {` with `case _ where c:` (round 1396).
 * A `when` that gives a value is left as it is. */
/* `val label = when {` over arms `skipped == 0 -> "clean"` and `else -> "many skipped"`, one to a line: a value, Swift's
   `(skipped == 0 ? "clean" : ... "many skipped")` over the same lines; with a subject, `when (x) {` and `1 -> "one"`,
   each arm `x == 1 ?` (a model tester's Kotlin series, walked ahead of round 1444) */
static bool ktWhenValue(int i) {
    if (!(ktIs(i - 1, "=") || ktIs(i - 1, "return")) || g_kk[i - 1].line != g_kk[i].line) return false;
    bool subj = ktIs(i + 1, "(");
    int sc = subj ? g_kk[i + 1].match : -1;
    if (subj && sc < i + 3) return false;
    int ob = subj ? sc + 1 : i + 1;
    if (!ktIs(ob, "{") || g_kk[ob].match < 0 || g_kk[ob].line != g_kk[i].line) return false;
    int cb = g_kk[ob].match;
    int arms[16][3], na = 0; /* the arm's first token, its `->`, and the token after its value */
    bool hasElse = false;
    for (int q = ob + 1; q < cb;) {
        if (g_kk[q].line == g_kk[q - 1].line || na >= 16 || hasElse) return false;
        int ar = -1, e = q;
        for (int d = 0; e < cb && g_kk[e].line == g_kk[q].line; e++) {
            if (ktIs(e, "(") || ktIs(e, "[") || ktIs(e, "{")) d++;
            else if (ktIs(e, ")") || ktIs(e, "]") || ktIs(e, "}")) d--;
            else if (!d && ar < 0 && ktIs(e, "->")) ar = e;
            else if (!d && (ktIs(e, ",") || ktIs(e, ";"))) return false;
        }
        if (ar <= q || ar + 1 >= e || ktIs(ar + 1, "{")) return false;
        if (ktIs(q, "is") || ktIs(q, "!is") || ktIs(q, "in") || ktIs(q, "!in")) return false;
        if (ktIs(q, "else")) {
            if (ar != q + 1) return false;
            hasElse = true;
        }
        arms[na][0] = q;
        arms[na][1] = ar;
        arms[na][2] = e;
        na++;
        q = e;
    }
    if (!hasElse || na < 2 || g_kk[cb].line == g_kk[arms[na - 1][0]].line) return false;
    const char *sv = subj ? ktRange(i + 2, sc, NULL, NULL) : NULL;
    if (subj && !sv) return false;
    ktRep(i, "(");
    if (subj) ktGone(i + 1, sc + 1);
    g_kk[ob].gone = true;
    for (int a = 0; a < na; a++) {
        int q = arms[a][0], ar = arms[a][1], e = arms[a][2];
        if (a == na - 1) {
            ktRep(q, "");
            ktRep(ar, "");
            continue;
        }
        if (subj) {
            ktPre(q, ktFmt("%s == (", sv));
            ktPost(ar - 1, ")");
        }
        ktRep(ar, "?");
        ktPost(e - 1, " :");
    }
    ktRep(cb, ")");
    return true;
}

static void ktWhens(void) {
    for (int i = 0; i + 1 < g_kn && !g_kBad; i++) {
        if (ktIs(i, "when") && i > 0 && g_kk[i - 1].line == g_kk[i].line) {
            ktWhenValue(i);
            continue;
        }
        if (!ktIs(i, "when") || (i > 0 && g_kk[i - 1].line == g_kk[i].line)) continue;
        bool subj = ktIs(i + 1, "(");
        int ob = subj ? g_kk[i + 1].match + 1 : i + 1;
        if (ob <= i || !ktIs(ob, "{") || g_kk[ob].match < 0) continue;
        int cb = g_kk[ob].match;
        bool ok = true;
        /* first see that every arm reads */
        for (int pass = 0; pass < 2 && ok; pass++) {
            int q = ob + 1;
            while (q < cb && ok) {
                if (g_kk[q].line == g_kk[q - 1].line) {
                    ok = false;
                    break;
                }
                int ar = -1;
                for (int j = q, d = 0; j < cb && g_kk[j].line == g_kk[q].line; j++) {
                    if (ktIs(j, "(") || ktIs(j, "[") || ktIs(j, "{")) d++;
                    else if (ktIs(j, ")") || ktIs(j, "]") || ktIs(j, "}")) d--;
                    else if (!d && ktIs(j, "->")) {
                        ar = j;
                        break;
                    }
                }
                if (ar < 0 || ar == q || ktIs(q, "is") || ktIs(q, "!is") || ktIs(q, "in") || ktIs(q, "!in")) {
                    ok = false;
                    break;
                }
                int bq = ar + 1, next;
                if (ktIs(bq, "{") && g_kk[bq].match > 0) next = g_kk[bq].match + 1;
                else {
                    next = ktStmtEnd(bq);
                    if (next <= bq || ktIs(next, ";") || ktIs(next, "else")) {
                        ok = false;
                        break;
                    }
                }
                if (pass == 1) {
                    if (ktIs(q, "else") && ar == q + 1) ktSet(q, ar + 1, "default:");
                    else {
                        ktPre(q, subj ? "case " : "case _ where ");
                        ktRep(ar, ":");
                    }
                    if (ktIs(bq, "{") && g_kk[bq].match > 0) {
                        g_kk[bq].gone = true;
                        g_kk[g_kk[bq].match].gone = true;
                    }
                }
                q = next;
            }
        }
        if (!ok) continue;
        if (subj) {
            ktRep(i, "switch");
            ktRep(i + 1, "");
            ktRep(ob - 1, "");
        } else ktRep(i, "switch true");
    }
}

/* `in` and `!in` as operators: Swift's reader takes them (g_kt), the range in parentheses */
static void ktIns(void) {
    for (int i = 1; i + 1 < g_kn && !g_kBad; i++) {
        if (!ktIs(i, "in") && !ktIs(i, "!in")) continue;
        /* not a `for` head's */
        bool head = false;
        for (int q = i - 1, d = 0; q >= 0 && q >= i - 30; q--) {
            if (ktIs(q, ")") || ktIs(q, "]")) d++;
            else if (ktIs(q, "(") || ktIs(q, "[")) {
                if (!d) {
                    head = q > 0 && ktIs(q - 1, "for");
                    break;
                }
                d--;
            }
            if (g_kk[q].line != g_kk[i].line) break;
        }
        if (head) continue;
        int e = ktOperandEnd(i + 1);
        bool rng = false;
        for (int q = i + 1, d = 0; q < e; q++) {
            if (ktIs(q, "(") || ktIs(q, "[")) d++;
            else if (ktIs(q, ")") || ktIs(q, "]")) d--;
            else if (!d && (ktIs(q, "..") || ktIs(q, "until") || ktIs(q, "..<"))) rng = true;
        }
        if (rng) {
            ktPre(i + 1, "(");
            ktPost(e - 1, ")");
        } else if ((ktIs(i + 1, "setOf") || ktIs(i + 1, "listOf")) && ktIs(i + 2, "(") && g_kk[i + 2].match == e - 1) {
            /* `op !in setOf("in", "out")`: a list the reader looks in (round 1396) */
            ktRep(i + 1, "[");
            ktRep(e - 1, "]");
        }
    }
}

/* a lambda's `x ->` is Swift's `x in`; `mapValues { (_, l) -> ... }` takes the value alone */
static void ktLambdas(void) {
    for (int i = 0; i < g_kn && !g_kBad; i++) {
        if (!ktIs(i, "{") || g_kk[i].match < 0) continue;
        int c = g_kk[i].match;
        if (i > 0 && ktIs(i - 1, ")") && g_kk[i - 1].match > 0 && ktIs(g_kk[i - 1].match - 1, "when")) continue;
        int ar = -1;
        bool okp = true;
        for (int j = i + 1; j < c; j++) {
            if (ktIs(j, "->")) {
                ar = j;
                break;
            }
            if (!(ktName(j) || ktIs(j, ",") || ktIs(j, "(") || ktIs(j, ")") || ktIs(j, "_") || ktIs(j, ":"))) {
                okp = false;
                break;
            }
            if (g_kk[j].line != g_kk[i].line) {
                okp = false;
                break;
            }
        }
        bool mv = i > 0 && ktIs(i - 1, "mapValues");
        if (okp && ar > 0) {
            ktRep(ar, "in");
            if (mv && ktIs(i + 1, "(") && ktIs(i + 2, "_") && ktIs(i + 3, ",") && ktName(i + 4) && ktIs(i + 5, ")") &&
                ar == i + 6) {
                ktGone(i + 1, i + 4);
                g_kk[i + 5].gone = true;
            } else if (mv) g_kBad = true;
        } else if (mv) {
            /* `mapValues { it.value.size }`: Swift gives the value itself */
            for (int j = i + 1; j < c; j++)
                if (ktIs(j, "it")) {
                    if (ktIs(j + 1, ".") && ktIs(j + 2, "value")) ktGone(j + 1, j + 3);
                    else g_kBad = true;
                }
        }
    }
}

/* a selector's key in two items' words: `it.score` as `$0.score` and `$1.score`; a leading `-` turns it about */
static bool ktKey(int open, const char **k0, const char **k1, bool *desc) {
    char p[48];
    int bf, bt;
    if (!ktLambda(open, p, sizeof(p), &bf, &bt)) return false;
    if (g_kk[open].line != g_kk[g_kk[open].match].line) return false;
    *desc = false;
    if (ktIs(bf, "-")) {
        *desc = true;
        bf++;
    }
    *k0 = ktRange(bf, bt, p, "$0");
    *k1 = ktRange(bf, bt, p, "$1");
    return !g_kBad;
}

/* `sortedBy { it.x }`, `maxByOrNull { it.x }`, `sortedWith(compareBy({ -it.second }, { it.first }))`, `groupBy` */
static void ktSorts(void) {
    for (int i = 1; i + 1 < g_kn && !g_kBad; i++) {
        if (!ktIs(i - 1, ".") || !ktId(i)) continue;
        bool by = ktIs(i, "sortedBy") || ktIs(i, "sortedByDescending"), mx = ktIs(i, "maxByOrNull") || ktIs(i, "maxBy"),
             mn = ktIs(i, "minByOrNull") || ktIs(i, "minBy");
        if ((by || mx || mn) && ktIs(i + 1, "{")) {
            const char *k0, *k1;
            bool desc;
            int close = g_kk[i + 1].match;
            if (!ktKey(i + 1, &k0, &k1, &desc)) continue;
            bool gt = (ktIs(i, "sortedByDescending")) != desc;
            const char *s = by ? ktFmt("sorted(by: { %s %s %s })", k0, gt ? ">" : "<", k1)
                               : ktFmt("%s(by: { %s %s %s })%s", mx ? "max" : "min", k0, desc ? ">" : "<", k1,
                                       ktIs(i, "maxBy") || ktIs(i, "minBy") ? "!" : "");
            ktSet(i, close + 1, s);
            continue;
        }
        if (ktIs(i, "sortedWith") && ktIs(i + 1, "(") && g_kk[i + 1].match > 0) {
            int c = g_kk[i + 1].match;
            const char *k0[4], *k1[4];
            bool desc[4];
            int nk = 0, j = i + 2;
            bool ok = true;
            if (ktIs(j, "compareBy") || ktIs(j, "compareByDescending")) {
                bool d0 = ktIs(j, "compareByDescending");
                j++;
                if (ktIs(j, "<")) {
                    int d = 0;
                    while (j < c) {
                        if (ktIs(j, "<")) d++;
                        else if (ktIs(j, ">")) d--;
                        j++;
                        if (!d) break;
                    }
                }
                if (ktIs(j, "(") && g_kk[j].match > 0) {
                    int cc = g_kk[j].match;
                    for (int q = j + 1; q < cc && ok;) {
                        if (!ktIs(q, "{") || nk >= 4 || !ktKey(q, &k0[nk], &k1[nk], &desc[nk])) {
                            ok = false;
                            break;
                        }
                        desc[nk] = desc[nk] != d0;
                        nk++;
                        q = g_kk[q].match + 1;
                        if (ktIs(q, ",")) q++;
                    }
                    j = cc + 1;
                } else if (ktIs(j, "{") && nk < 4 && ktKey(j, &k0[nk], &k1[nk], &desc[nk])) {
                    desc[nk] = desc[nk] != d0;
                    nk++;
                    j = g_kk[j].match + 1;
                } else ok = false;
                while (ok && ktIs(j, ".") && (ktIs(j + 1, "thenBy") || ktIs(j + 1, "thenByDescending")) && ktIs(j + 2, "{") &&
                       nk < 4) {
                    bool dd = ktIs(j + 1, "thenByDescending");
                    if (!ktKey(j + 2, &k0[nk], &k1[nk], &desc[nk])) ok = false;
                    else {
                        desc[nk] = desc[nk] != dd;
                        nk++;
                        j = g_kk[j + 2].match + 1;
                    }
                }
                if (j != c) ok = false;
            } else ok = false;
            if (!ok || !nk) continue;
            char body[2400];
            SBuf b;
            binit(&b, body, sizeof(body));
            for (int q = 0; q < nk; q++) {
                if (q + 1 < nk) bputf(&b, "%s != %s ? %s %s %s : ", k0[q], k1[q], k0[q], desc[q] ? ">" : "<", k1[q]);
                else bputf(&b, "%s %s %s", k0[q], desc[q] ? ">" : "<", k1[q]);
            }
            if (!b.ok) continue;
            ktSet(i, c + 1, ktFmt("sorted(by: { %s })", body));
            continue;
        }
        if (ktIs(i, "groupBy") && ktIs(i + 1, "{") && g_kk[i + 1].match > 0) {
            int s = ktChainStart(i - 2);
            if (s < 0) continue;
            ktPre(s, "Dictionary(grouping: ");
            ktRep(i - 1, ", by:");
            g_kk[i].gone = true;
            ktPost(g_kk[i + 1].match, ")");
        }
    }
}

/* `Grade(student, parts[1].trim(), score)`: Swift's labels, `Grade(student: student, ...)` */
static void ktCtors(void) {
    for (int i = 0; i + 1 < g_kn && !g_kBad; i++) {
        if (!ktName(i) || !ktIs(i + 1, "(")) continue;
        int ci = ktFindCls(i);
        if (ci < 0 || (i > 0 && (ktIs(i - 1, "class") || ktIs(i - 1, ".") || ktIs(i - 1, ":")))) continue;
        int c = g_kk[i + 1].match;
        if (c < 0) continue;
        int a = i + 2, n = 0;
        while (a < c) {
            int e = a, d = 0;
            while (e < c && !(d == 0 && ktIs(e, ","))) {
                if (ktIs(e, "(") || ktIs(e, "[") || ktIs(e, "{")) d++;
                else if (ktIs(e, ")") || ktIs(e, "]") || ktIs(e, "}")) d--;
                e++;
            }
            if (ktName(a) && ktIs(a + 1, "=")) ktRep(a + 1, ":");
            else if (n < g_kClsN[ci]) ktPre(a, ktFmt("%s: ", g_kClsF[ci][n]));
            n++;
            a = e + 1;
        }
    }
}

/* Kotlin's smart cast: after `if (g == null) { ...; continue }` a use of `g` is Swift's `g!` */
static void ktSmart(void) {
    for (int i = 0; i + 5 < g_kn && !g_kBad; i++) {
        if (!ktIs(i, "if") || !ktIs(i + 1, "(") || g_kk[i + 1].match < 0) continue;
        int pc = g_kk[i + 1].match;
        /* `x == null` as a whole operand of the condition's `||` (round 1396: `|| n == null || n <= 0 ||`) */
        int xn = -1;
        for (int q = i + 2, d = 0; q + 2 < pc && xn < 0; q++) {
            if (ktIs(q, "(") || ktIs(q, "[")) d++;
            else if (ktIs(q, ")") || ktIs(q, "]")) d--;
            else if (!d && ktName(q) && ktIs(q + 1, "==") && ktIs(q + 2, "null") && (q == i + 2 || ktIs(q - 1, "||")) &&
                     (q + 3 == pc || ktIs(q + 3, "||")))
                xn = q;
        }
        if (xn < 0) continue;
        int body = pc + 1, be = ktIs(body, "{") ? g_kk[body].match : ktStmtEnd(body) - 1;
        if (be < 0) continue;
        bool jumps = false;
        for (int q = body; q <= be; q++)
            if (ktIs(q, "continue") || ktIs(q, "return") || ktIs(q, "break")) jumps = true;
        if (!jumps) continue;
        /* the block that holds the `if` */
        int end = g_kn;
        for (int q = i - 1, d = 0; q >= 0; q--) {
            if (ktIs(q, "}")) d++;
            else if (ktIs(q, "{")) {
                if (!d) {
                    end = g_kk[q].match > 0 ? g_kk[q].match : g_kn;
                    break;
                }
                d--;
            }
        }
        char nm[48];
        ktText(xn, nm, sizeof(nm));
        size_t nl = strlen(nm);
        for (int q = xn + 3; q < end; q++) {
            if (q > pc && q <= be) continue;
            if (g_kk[q].k == 's' && g_kk[q].rep) {
                /* in a template, `"${sc.name}"` after the test: `\(sc!.name)` (a model tester's Kotlin series, walked
                   ahead of round 1444) */
                const char *rs = g_kk[q].rep;
                char out[2500];
                SBuf o;
                binit(&o, out, sizeof(out));
                bool any = false;
                for (const char *p = rs; *p;) {
                    if (p[0] == '\\' && p[1] == '(' && !strncmp(p + 2, nm, nl) && (p[2 + nl] == ')' || p[2 + nl] == '.')) {
                        bputn(&o, p, 2 + nl);
                        bput(&o, "!");
                        p += 2 + nl;
                        any = true;
                        continue;
                    }
                    bputn(&o, p, 1);
                    p++;
                }
                if (any && o.ok) g_kk[q].rep = ktDup(out);
                continue;
            }
            if (g_kk[q].k != 'i' || !ktIs(q, nm)) continue;
            if ((q > 0 && (ktIs(q - 1, ".") || ktIs(q - 1, "?.") || ktIs(q - 1, "val") || ktIs(q - 1, "var"))) ||
                ktIs(q + 1, "=") || ktIs(q + 1, "==") || ktIs(q + 1, "!=") || ktIs(q + 1, "!!") || ktIs(q + 1, "?.") ||
                ktIs(q + 1, "?:"))
                continue;
            if (ktIs(q + 1, "in") || (ktIs(q + 1, "!") && ktIs(q + 2, "in"))) {
                /* `id in seen`: `(id!) in seen`, as `id! in seen` reads as Kotlin's `id !in seen` (a model tester's
                   Kotlin series, walked ahead of round 1442) */
                ktPre(q, "(");
                ktPost(q, "!)");
            } else
                ktPost(q, "!");
        }
    }
}

/* the rewrite: the same lines in Swift's words, or NULL */
static PSCAL_THREAD_LOCAL char *g_ktOut;

static bool ktRun(const char *a, const char *b, bool whole) {
    if (!ktLex(a, b)) return false;
    ktWords();
    if (whole) {
        ktClasses();
        ktFunHeads();
        ktDecls();
        ktWhens();
        ktHeads();
        ktIns();
        ktLambdas();
        ktSorts();
        ktCtors();
        ktSmart();
    } else {
        /* a template's `${if (c) a else b}` is a value */
        g_kSub = true;
        ktHeads();
        g_kSub = false;
        ktIns();
        ktLambdas();
        ktSorts();
    }
    return !g_kBad;
}

static bool ktRewriteExpr(const char *a, const char *b, char *o, size_t n) {
    /* a template's `${...}`: its own tokens, the outer ones kept */
    KTok *sk = g_kk;
    int sn = g_kn;
    const char *ss = g_kSrc, *se = g_kEnd;
    g_kk = NULL;
    g_kn = 0;
    bool ok = ktRun(a, b, false);
    if (ok) {
        SBuf ob;
        binit(&ob, o, n);
        ktEmitSub(0, g_kn, NULL, NULL, &ob);
        ok = ob.ok;
    }
    free(g_kk);
    g_kk = sk;
    g_kn = sn;
    g_kSrc = ss;
    g_kEnd = se;
    return ok;
}

static const char *ktRewrite(const char *src) {
    size_t sl = strlen(src);
    free(g_kPool);
    g_kPoolN = sl * 8 + 65536;
    g_kPool = (char *)malloc(g_kPoolN);
    g_kPoolU = 0;
    g_kBad = false;
    g_kNcls = 0;
    g_kNset = 0;
    if (!g_kPool) return NULL;
    bool ok = ktRun(src, src + sl, true);
    free(g_ktOut);
    g_ktOut = NULL;
    if (ok) {
        size_t cap = sl * 4 + 4096;
        g_ktOut = (char *)malloc(cap);
        if (g_ktOut) {
            SBuf o;
            binit(&o, g_ktOut, cap);
            const char *head = g_kn ? g_kk[0].a : src + sl;
            bputn(&o, src, (size_t)(head - src));
            ktEmitSub(0, g_kn, NULL, NULL, &o);
            if (g_kn) bputn(&o, g_kk[g_kn - 1].b, (size_t)(src + sl - g_kk[g_kn - 1].b));
            int l0 = 0, l1 = 0;
            for (const char *c = src; *c; c++) l0 += *c == '\n';
            for (const char *c = g_ktOut; o.ok && *c; c++) l1 += *c == '\n';
            if (!o.ok || l0 != l1) {
                free(g_ktOut);
                g_ktOut = NULL;
            }
        }
    }
    free(g_kk);
    g_kk = NULL;
    g_kn = 0;
    return g_ktOut;
}

/* a program in Kotlin's words: `fun`, `val`, `listOf`, `println("$x")`, and no Aether line yet */
bool aetherLooksLikeKotlin(const char *src) {
    if (!src) return false;
    int strong = 0, fun = 0;
    for (const char *ls = src; *ls;) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *a = ls, *b = le;
        trim(&a, &b);
        ls = *le ? le + 1 : le;
        if (a >= b || startsWith(a, b, "//")) continue;
        if (startsWord(a, b, "func") || startsWord(a, b, "def") || startsWord(a, b, "fn") || hasText(a, b, ":=") ||
            hasText(a, b, "let mut ") || hasText(a, b, "console.log") || startsWord(a, b, "function") ||
            startsWith(a, b, "#include") || hasText(a, b, "System.out") || hasText(a, b, "printfn") ||
            hasText(a, b, " <- ") || startsWord(a, b, "case class") || hasText(a, b, "fx {") || startsWord(a, b, "loop") ||
            startsWord(a, b, "ret") || startsWord(a, b, "let") || startsWord(a, b, "type") || hasText(a, b, "import Foundation") ||
            startsWord(a, b, "object") || startsWord(a, b, "guard"))
            return false;
        if (startsWord(a, b, "fun") && hasText(a, b, "(")) {
            fun++;
            continue;
        }
        static const char *const sm[] = { "data class ", "listOf(", "mutableListOf", "mapOf(", "mutableMapOf", "println(\"",
                                          " ?: ", "!!", ".size", "it.", "toIntOrNull", "toDoubleOrNull", ".groupBy",
                                          "when (", "when {", "for (", ".lowercase()", ".trim()", NULL };
        for (int i = 0; sm[i]; i++)
            if (hasText(a, b, sm[i])) {
                strong++;
                break;
            }
        if (startsWord(a, b, "val")) strong++;
    }
    return fun >= 1 && strong >= 3;
}

/* ---- the hint ---- */

/* The program's own sort by computed keys, for the lines the hint does not
 * tell: a generic example read `"points"` ascending once (round 1363). */
static bool sortKeyForm(SBuf *h, SCx *cx, const bool *told, const char *lead) {
    for (int l = 1; l <= cx->n; l++) {
        SLine *L = &cx->L[l];
        if (told[l] || L->res != SW_R_OK || L->inSpan || !(L->forms & SW_F_SORTKEY)) continue;
        const char *eq = strstr(L->xl, " = sorted_by");
        if (!eq) continue;
        const char *s = eq;
        while (s > L->xl && (wordCh(s[-1]))) s--;
        const char *e = strchr(eq, ';');
        if (!e || s == eq || e - s > 400) continue;
        if (h->u + (size_t)(e - s) + 200 > 8200u) return false;
        bputf(h, "%sa sort by computed keys sorts rows that hold them, last key first, `sorted_by_desc` where the "
                 "closure has `>`: ", lead);
        if (L->spanEnd > l) bputf(h, "lines %d to %d are `... %.*s; ...`", l, L->spanEnd, (int)(e - s), s);
        else bputf(h, "line %d is `... %.*s; ...`", l, (int)(e - s), s);
        return true;
    }
    return false;
}

/* the forms for lines the hint does not tell, most needed first */
static const struct {
    unsigned bit;
    const char *text;
} kForms[] = {
    { SW_F_PRINT, "`print(\"\\(a): \\(b)\")` is `fx { println(a, \": \", b); }`" },
    { SW_F_OPT, "an optional is a value and a `Bool` that says it is there: `var best: T? = nil` is `let best: T = "
             "new T { }; let hasBest: Bool = false;`, `best == nil` is `!hasBest`, `best!.x` is `best.x` and "
             "`if let b = best {` is `if hasBest { let b: T = best;`" },
    { SW_F_TYPE, "`struct T { var n = 0 }` is `type T { n: Int; }`, `T(n: 1)` is `new T { n: 1 }`, and a computed "
              "property is a function: `var p: Int { n * 2 }` is `fn p(t: T) -> Int { ret t.n * 2; }`" },
    { SW_F_FUN, "`func f(_ a: Int) -> Int {` is `fn f(a: Int) -> Int {` (`-> Void` when it gives nothing) and `return` "
             "is `ret`" },
    { SW_F_MAP, "`[String: Int]` is `Map[Text, Int]`, `[:]` is `{}`, `m[k] ?? d` is `if has(m, k) { m[k] } else { d }` "
             "and `m[k]!` is `m[k]`" },
    { SW_F_GUARD, "`guard a, b else { ...; continue }` is `if !a || !b { ...; continue; }`" },
    { SW_F_SWITCH, "`switch` is an `if` chain: `case _ where c:` is `if c {` and `default:` is `else {`" },
    { SW_F_CLOSURE, "a closure is the loop it stands for: `let ys = xs.map { f($0) }` is `let ys: T[] = []; loop x in "
                 "xs { ys = ys + [f(x)]; }`" },
    { SW_F_SORT, "`xs.sorted { $0.n > $1.n }` is `sorted_by_desc(xs, \"n\")`, and a computed key goes in a row type "
              "first" },
    { SW_F_SORTKEY, "a sort by computed keys sorts rows that hold them, last key first, `sorted_by_desc` where the "
                 "closure has `>`: `sorted_by_desc(sorted_by(rows, \"name\"), \"points\")`" },
    { SW_F_METHOD, "`s.lowercased()` is `lower(s)`, `xs.count` is `length(xs)`, `s.isEmpty` is `s == \"\"`, "
                "`xs.joined(separator: \", \")` is `join(xs, \", \")` and `m.keys.sorted()` is `sorted(keys(m))`" },
    { SW_F_FMT, "`String(format: \"%.2f\", x)` is `format_float(x, 2)`" },
    { SW_F_ENUM, "an `enum` with text cases is texts: `.a` and `Grade.a` are `\"A\"`, `g.rawValue` is `g`, and its `static "
              "func from(...)` is `fn gradeFrom(...)`" },
    { SW_F_GROUP, "`Dictionary(grouping: xs, by: { $0.k })` is `let m: Map[Text, T[]] = {}; loop x in xs { m[x.k] = get(m, "
               "x.k, []) + [x]; }`" },
    { SW_F_CONV, "`Double(n)` is `real(n)`, `Int(s)` is `let (n, ok) = try_parse_int(s);`, and `/` on two Ints is `div`" },
    { SW_F_BLOCK, "`for x in xs {` is `loop x in xs {` and `for i in 0..<n {` is `loop i in 0..n {`" },
    { SW_F_RANGE, "`(0...20).contains(x)` is `x >= 0 && x <= 20`" },
    { SW_F_DECL, "`let x = 0` and `var x = 0` are `let x: Int = 0;`" },
    { SW_F_LIST, "`[Int]` is `Int[]`" },
    { SW_F_PROP, "a computed property is a function of its record" },
};

/* the same forms in Kotlin's words */
static const struct {
    unsigned bit;
    const char *text;
} kFormsKt[] = {
    { SW_F_PRINT, "`println(\"$a: ${b}\")` is `fx { println(a, \": \", b); }`" },
    { SW_F_OPT, "a nullable is a value and a `Bool` that says it is there: `fun f(): T?` is `fn f() -> (T, Bool)`, `return "
             "null` is `ret (new T { }, false);`, `val x = f()` is `let (x, xOk) = f();` and `x == null` is `!xOk`" },
    { SW_F_TYPE, "`data class T(val n: Int)` is `type T { n: Int; }`, and `T(1)` is `new T { n: 1 }`" },
    { SW_F_FUN, "`fun f(a: Int): Int {` is `fn f(a: Int) -> Int {` (`-> Void` when it gives nothing) and `return` is "
             "`ret`" },
    { SW_F_MAP, "`MutableMap<String, Int>` is `Map[Text, Int]`, `mutableMapOf()` is `{}`, `m[k] ?: d` is `get(m, k, d)` "
             "and `k in m` is `has(m, k)`" },
    { SW_F_GUARD, "`val n = s.toIntOrNull() ?: continue` is `let (n, ok) = try_parse_int(s); if !ok { continue; }`" },
    { SW_F_SWITCH, "`when` is an `if` chain: `x > 0 ->` is `if x > 0 {` and `else ->` is `else {`" },
    { SW_F_CLOSURE, "a lambda is the loop it stands for: `val ys = xs.map { f(it) }` is `let ys: T[] = []; loop x in xs "
                 "{ ys = ys + [f(x)]; }`" },
    { SW_F_SORT, "`xs.sortedByDescending { it.n }` is `sorted_by_desc(xs, \"n\")`, and a computed key goes in a row type "
              "first" },
    { SW_F_SORTKEY, "a sort by computed keys sorts rows that hold them, last key first, `sorted_by_desc` for a key "
                 "that goes down: `sorted_by_desc(sorted_by(rows, \"name\"), \"points\")`" },
    { SW_F_METHOD, "`s.lowercase()` is `lower(s)`, `xs.size` is `length(xs)`, `s.isEmpty()` is `s == \"\"`, "
                "`xs.joinToString(\", \")` is `join(xs, \", \")` and `m.keys.sorted()` is `sorted(keys(m))`" },
    { SW_F_FMT, "`\"%.2f\".format(x)` is `format_float(x, 2)`" },
    { SW_F_ENUM, "an `enum class` of names is texts" },
    { SW_F_GROUP, "`xs.groupBy { it.k }` is `let m: Map[Text, T[]] = {}; loop x in xs { m[x.k] = get(m, x.k, []) + "
               "[x]; }`" },
    { SW_F_CONV, "`n.toDouble()` is `real(n)`, `s.toIntOrNull()` is `let (n, ok) = try_parse_int(s);`, and `/` on two "
              "Ints is `div`" },
    { SW_F_BLOCK, "`for (x in xs) {` is `loop x in xs {` and `for (i in 0 until n) {` is `loop i in 0..n {`" },
    { SW_F_RANGE, "`x in 0..20` is `x >= 0 && x <= 20`" },
    { SW_F_DECL, "`val x = 0` and `var x = 0` are `let x: Int = 0;`" },
    { SW_F_LIST, "`List<Int>` is `Int[]` and `listOf(1, 2)` is `[1, 2]`" },
    { SW_F_PROP, "a computed property is a function of its record" },
};

typedef struct {
    int line;
    bool del;
} STold;

static int unitOf(SCx *cx, int l) {
    while (cx->L[l].inSpan) l = cx->L[l].inSpan;
    return l;
}

static void putLines(SBuf *h, SCx *cx, int l) {
    if (cx->L[l].spanEnd > l) bputf(h, "%d to %d", l, cx->L[l].spanEnd);
    else bputf(h, "%d", l);
}

static const char *swHintIn(int line, const char *src, bool kt) {
    const char *lang = kt ? "Kotlin" : "Swift";
    if (src == g_swLastSrc && strlen(src) == g_swLastLen && line == g_swLastLine) {
        snprintf(g_swHint, sizeof(g_swHint), "this is %s: the hint above tells line %d.", lang, line);
        return g_swHint;
    }
    const char *text = src;
    if (kt) {
        /* Kotlin in Swift's words, line for line */
        text = ktRewrite(src);
        if (!text) return NULL;
        if (getenv("AETHER_SWIFT_DEBUG")) fprintf(stderr, "kt rewrite:\n%s\n", text);
    }
    SCx *cx = planFor(text);
    if (!cx || line > cx->n) return NULL;
    if (getenv("AETHER_SWIFT_DEBUG"))
        for (int l = 1; l <= cx->n; l++)
            fprintf(stderr, "sw %3d %c %s\n", l, "SODF"[cx->L[l].res & 3],
                    cx->L[l].res == SW_R_OK ? cx->L[l].xl : cx->L[l].res == SW_R_DEL ? cx->L[l].why : "");
    int target = line;
    int delLead = 0;
    if (cx->L[line].inSpan) {
        target = unitOf(cx, line);
        if (cx->L[target].res != SW_R_OK) target = 0;
    }
    if (target && cx->L[target].res == SW_R_DEL) {
        delLead = target;
        target = 0;
        for (int k = 1; k <= cx->n && !target; k++)
            if (cx->L[k].res == SW_R_OK && !cx->L[k].inSpan) target = k;
    } else if (target && cx->L[target].res != SW_R_OK) {
        int was = target;
        target = 0;
        for (int l = was - 1; l >= 1 && l >= was - 2; l--) {
            if (cx->L[l].kind == SW_L_BLANK) continue;
            if (cx->L[l].res == SW_R_OK && !cx->L[l].inSpan) target = l;
            break;
        }
        if (!target)
            for (int l = 1; l <= cx->n && !target; l++)
                if (cx->L[l].res == SW_R_OK && !cx->L[l].inSpan) target = l;
        if (!target && cx->L[was].res != SW_R_FAIL) return NULL;
    } else if (!target) {
        for (int l = 1; l <= cx->n && !target; l++)
            if (cx->L[l].res == SW_R_OK && !cx->L[l].inSpan) target = l;
    }
    bool *told = (bool *)calloc((size_t)cx->n + 2, sizeof(bool));
    if (!told) return NULL;
    if (delLead) told[delLead] = true;
    STold items[72];
    int ni = 0, nk = 0;
    size_t total = 0;
    if (target) {
        items[0].line = target;
        items[0].del = false;
        ni = nk = 1;
        total = strlen(cx->L[target].xl);
        told[target] = true;
    }
    for (int l = 1; l <= cx->n && ni < 70; l++) {
        SLine *L = &cx->L[l];
        if (told[l] || L->res == SW_R_SAME || L->res == SW_R_FAIL || L->inSpan) continue;
        if (L->res == SW_R_DEL) {
            items[ni].line = l;
            items[ni].del = true;
            ni++;
            told[l] = true;
            continue;
        }
        /* the hint tells every line it can, as the TypeScript one does (cs_hints.c): Kotlin's since round 1394, Swift's
           since round 1414 */
        if (nk >= 64 || total + strlen(L->xl) > 5000u) continue;
        items[ni].line = l;
        items[ni].del = false;
        ni++;
        nk++;
        total += strlen(L->xl);
        told[l] = true;
    }
    SBuf h;
    binit(&h, g_swHint, sizeof(g_swHint));
    SLine *F = &cx->L[target];
    if (delLead) {
        /* all of a statement over several lines, `enum Grade: String {` to its `}` (a model tester's Swift series,
           walked ahead of round 1462) */
        bputf(&h, "this is %s: delete line%s ", lang, cx->L[delLead].spanEnd > delLead ? "s" : "");
        putLines(&h, cx, delLead);
        bputf(&h, ": %s.", cx->L[delLead].why);
    }
    else if (!target) bputf(&h, "this is %s:", lang);
    else if (target == line && F->spanEnd <= target) bputf(&h, "this is %s: in Aether the line is `%s`.", lang, F->xl);
    else {
        bputf(&h, "this is %s: in Aether line", lang);
        if (F->spanEnd > target) bput(&h, "s");
        bput(&h, " ");
        putLines(&h, cx, target);
        bputf(&h, " %s `%s`.", F->spanEnd > target ? "are" : "is", F->xl);
    }
    int rest[72], nr = 0;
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
        bputf(&h, " %s %s %s: in Aether %s `%s`.", cx->L[l].spanEnd > l ? "are" : "is", lang, delLead ? "as well" : "too",
              cx->L[l].spanEnd > l ? "they are" : "it is", cx->L[l].xl);
    } else if (nr > 1) {
        bput(&h, " Lines ");
        for (int i = 0; i < nr; i++) {
            bput(&h, i == 0 ? "" : i == nr - 1 ? " and " : ", ");
            putLines(&h, cx, items[rest[i]].line);
        }
        bputf(&h, " are %s %s: in Aether they are ", lang, delLead ? "as well" : "too");
        for (int i = 0; i < nr; i++)
            bputf(&h, "%s`%s`", i == 0 ? "" : i == nr - 1 ? " and " : ", ", cx->L[items[rest[i]].line].xl);
        bput(&h, ".");
    }
    bool done[72] = { false };
    for (int i = 0; i < ni; i++) {
        if (!items[i].del || done[i] || items[i].line == delLead) continue;
        const char *why = cx->L[items[i].line].why;
        int grp[72], ng = 0;
        for (int k = i; k < ni; k++)
            if (items[k].del && !done[k] && !strcmp(cx->L[items[k].line].why, why)) {
                grp[ng++] = k;
                done[k] = true;
            }
        bput(&h, ng > 1 || cx->L[items[grp[0]].line].spanEnd > items[grp[0]].line ? " Delete lines " : " Delete line ");
        for (int k = 0; k < ng; k++) {
            bput(&h, k == 0 ? "" : k == ng - 1 ? " and " : ", ");
            putLines(&h, cx, items[grp[k]].line);
        }
        bputf(&h, ": %s.", why);
    }
    int more = 0, firstMore = 0, lastMore = 0;
    unsigned toldForms = 0, pending = 0;
    for (int l = 1; l <= cx->n; l++) {
        SLine *L = &cx->L[l];
        if (told[l]) {
            toldForms |= L->forms;
            continue;
        }
        if (L->kind != SW_L_CODE || L->inSpan || (L->res != SW_R_OK && L->res != SW_R_FAIL)) continue;
        more++;
        if (!firstMore) firstMore = l;
        lastMore = l;
        pending |= L->forms;
    }
    if (more) {
        bool only = !target && !delLead && !ni;
        if (more == 1 && cx->L[firstMore].spanEnd > firstMore)
            bputf(&h, only ? " lines %d to %d are still %s" : " Lines %d to %d are still %s", firstMore,
                  cx->L[firstMore].spanEnd, lang);
        else if (more == 1) bputf(&h, only ? " line %d is still %s" : " Line %d is still %s", firstMore, lang);
        else bputf(&h, only ? " %d lines, %d to %d, are still %s" : " %d more lines, %d to %d, are still %s", more,
                   firstMore, lastMore, lang);
        /* a line this file cannot tell still has the forms its words name */
        for (int l = 1; l <= cx->n; l++) {
            SLine *L = &cx->L[l];
            if (told[l] || L->res != SW_R_FAIL || L->inSpan) continue;
            const char *e = L->spanEnd > l ? cx->L[L->spanEnd].b : L->b;
            if (hasText(L->a, e, "print(")) pending |= SW_F_PRINT;
            if (startsWord(L->a, e, "enum")) pending |= SW_F_ENUM;
            if (hasText(L->a, e, "Dictionary(grouping")) pending |= SW_F_GROUP;
            if (hasText(L->a, e, "?")) pending |= SW_F_OPT;
            if (hasText(L->a, e, "sorted")) pending |= SW_F_SORT;
            if (hasText(L->a, e, "$0") || hasText(L->a, e, " in\n") || hasText(L->a, e, ".map")) pending |= SW_F_CLOSURE;
            if (hasText(L->a, e, "String(format")) pending |= SW_F_FMT;
            if (hasText(L->a, e, "Int(") || hasText(L->a, e, "Double(")) pending |= SW_F_CONV;
            if (hasText(L->a, e, ".count") || hasText(L->a, e, "ed()")) pending |= SW_F_METHOD;
        }
        int nf = 0;
        unsigned shown = 0;
        for (int pass = 0; pass < 2 && nf < 5; pass++)
            for (size_t i = 0; i < sizeof(kForms) / sizeof(kForms[0]) && i < sizeof(kFormsKt) / sizeof(kFormsKt[0]) && nf < 5;
                 i++) {
                unsigned bit = kt ? kFormsKt[i].bit : kForms[i].bit;
                const char *ftext = kt ? kFormsKt[i].text : kForms[i].text;
                if (!(pending & bit) || (shown & bit) || (pass == 0 && (toldForms & bit))) continue;
                if (h.u + strlen(ftext) + 60 > 8200u) continue;
                if (bit == SW_F_SORTKEY && sortKeyForm(&h, cx, told, nf == 0 ? ": in Aether, " : "; ")) {
                    shown |= bit;
                    nf++;
                    continue;
                }
                bputf(&h, "%s%s", nf == 0 ? ": in Aether, " : "; ", ftext);
                shown |= bit;
                nf++;
            }
        bput(&h, nf ? "; and each statement ends with `;`." : ".");
    }
    free(told);
    if (!h.ok) return NULL;
    if (!aetherStderrMuted()) {
        g_swLastSrc = src;
        g_swLastLen = strlen(src);
        g_swLastLine = line;
    }
    return g_swHint;
}

static const char *swHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line < 1) return NULL;
    bool kt = false;
    if (!aetherLooksLikeSwift(src)) {
        if (!aetherLooksLikeKotlin(src)) return NULL;
        kt = true;
    }
    g_kt = kt;
    const char *h = swHintIn(line, src, kt);
    g_kt = false;
    return h;
}

const char *aetherSwiftLineHint(int line) { return swHint(line); }
