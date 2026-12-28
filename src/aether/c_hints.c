/* C lines in Aether's words.
 *
 * A hurried model with C habits writes `#include <stdio.h>`, `struct Total {
 * char name[16]; double sum; int count; };` with global arrays of it and
 * their counts, a `find` helper that hands back a pointer into the array and
 * appends a missing name, a `qsort` comparator, `int main(void)`, `const
 * char *sales[] = {...}`, `sizeof(a) / sizeof(a[0])`, `for (int i = 0; i <
 * n; i++)`, `strtok`, `strtol(qs, &end, 10)` checked by `*end != '\0'`,
 * `t->sum += q * pr;` and `printf("%s: %.2f\n", ...)` (a model tester's C
 * series, round 952, 2026-12-08). Past the `#include`s each was told in no C
 * word: "records are `type Name { field: Type; }`; there is no struct
 * keyword". When the program is plainly C, an error on a C line is told the
 * statement as Aether writes it: a struct as a `type`, its arrays as lists,
 * the pointer helper as one that returns an index (the caller appends), the
 * comparator as `sorted_by`, `strtok` as `split`, `strtol` as
 * `try_parse_int`, `printf` as `println` in an `fx` block.
 *
 * A whole program pasted in stops at its first `#include` (a model tester's C
 * series, round 1402, 2026-12-10), and a line a round took a round per line:
 * there the hint tells every unit at once, the lines to delete grouped by why
 * (the `#include`s, a `trim` helper Aether's `trim` replaces, a comparator,
 * `main`'s frame) and any line still C. A record pointer reads as the record,
 * since a record in a list is shared: `&stations[i]` is `stations[i]`,
 * `&stations[n++]` appends a new one, and `NULL` is a Bool beside it.
 *
 * The series' second task (round 1404) brought `typedef struct {...} Item;`
 * used as `Item *`, an `enum`, a global `Item *items` grown with `realloc`, a
 * `strchr` loop that cuts a line into `parts[np++]`, `else` lines below their
 * `if`, a `switch` and `free`: the array is an Aether array that grows as it
 * is added to, the loop is `split`, and the `switch` an if chain.
 *
 * aetherCLineHint(line) gives that hint, or NULL when the program is not C or
 * the line is not one this file knows. */

#include "aether/c_hints.h"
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
} CBuf;

static void binit(CBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = n > 0;
    if (n) s[0] = '\0';
}

static void bputn(CBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(CBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bfmt(CBuf *b, const char *fmt, ...) {
    char tmp[2400];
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

static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }

static void trim(const char **a, const char **b) {
    while (*a < *b && (**a == ' ' || **a == '\t')) (*a)++;
    while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t' || (*b)[-1] == '\r')) (*b)--;
}

static bool startsWith(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) >= wl && strncmp(a, w, wl) == 0;
}

static bool startsWord(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return startsWith(a, b, w) && (a + wl == b || !wordCh(a[wl]));
}

static bool hasText(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    for (const char *c = a; c + wl <= b; c++)
        if (strncmp(c, w, wl) == 0) return true;
    return false;
}

static bool hasWord(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    for (const char *c = a; c + wl <= b; c++)
        if (strncmp(c, w, wl) == 0 && (c == a || !wordCh(c[-1])) && (c + wl == b || !wordCh(c[wl]))) return true;
    return false;
}

/* past a "..." or '...' literal starting at c (not past b) */
static const char *skipLit(const char *c, const char *b) {
    char q = *c++;
    while (c < b && *c != q) {
        if (*c == '\\' && c + 1 < b) c++;
        c++;
    }
    return c < b ? c + 1 : b;
}

/* ---- lines and units ---- */

#define CMAXL 3000
static PSCAL_THREAD_LOCAL const char *g_src;
static PSCAL_THREAD_LOCAL int g_nl;
static PSCAL_THREAD_LOCAL short g_us[CMAXL + 2];    /* the first line of a line's unit, 0 when blank */
static PSCAL_THREAD_LOCAL short g_ue[CMAXL + 2];    /* a unit's last line, at its first */
static PSCAL_THREAD_LOCAL short g_dep[CMAXL + 2];   /* the block depth a unit starts at, at its first */
static PSCAL_THREAD_LOCAL short g_outer[CMAXL + 2]; /* the depth-0 unit whose block holds it, at its first */
static PSCAL_THREAD_LOCAL short g_close[CMAXL + 2]; /* for a unit that opens a block: the line of its `}` */
static PSCAL_THREAD_LOCAL char g_hint[2600];
static PSCAL_THREAD_LOCAL unsigned long g_lastSum;
static PSCAL_THREAD_LOCAL int g_lastLine;
static PSCAL_THREAD_LOCAL bool g_stmtLv;
/* what cHint told a unit, for the whole program's hint: g_tKind 1 told (as
 * g_tOut), 2 left out (for g_tWhy); g_tAlso one more line left out for it */
static PSCAL_THREAD_LOCAL int g_tKind, g_tFrom, g_tTo, g_tAlso;
static PSCAL_THREAD_LOCAL char g_tOut[2400], g_tWhy[400];
static PSCAL_THREAD_LOCAL char g_endName[32]; /* the `&end` of the last strtol or strtod read */
static PSCAL_THREAD_LOCAL char g_whole[12000];

static const char *lineAt(int l) { return hintLineAt(g_src, l); }

static const char *lineEndOf(const char *ls) {
    const char *e = strchr(ls, '\n');
    return e ? e : ls + strlen(ls);
}

/* the end of a line's code: before a `//` note */
static const char *codeEnd(const char *a, const char *b) {
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            c = skipLit(c, b) - 1;
            continue;
        }
        if (c[0] == '/' && c + 1 < b && c[1] == '/') return c;
    }
    return b;
}

static void lineCode(int l, const char **a, const char **b) {
    const char *ls = lineAt(l);
    if (!ls) {
        *a = *b = "";
        return;
    }
    *a = ls;
    *b = codeEnd(ls, lineEndOf(ls));
    trim(a, b);
}

static unsigned long srcSum(const char *src) {
    unsigned long h = 5381;
    for (const char *c = src; *c; c++) h = h * 33 + (unsigned char)*c;
    return h;
}

static bool buildUnits(void) {
    int n = 1;
    for (const char *c = g_src; *c; c++)
        if (*c == '\n') n++;
    g_nl = n;
    if (g_nl > CMAXL) return false;
    for (int l = 0; l <= g_nl + 1; l++) g_us[l] = g_ue[l] = g_dep[l] = g_outer[l] = g_close[l] = 0;
    short stack[160];
    int sp = 0, paren = 0, init = 0, cur = 0;
    bool structHead = false, sawParen = false;
    char prev = 0;
    for (int l = 1; l <= g_nl; l++) {
        const char *a, *b;
        lineCode(l, &a, &b);
        if (!cur) {
            if (a >= b) continue;
            cur = l;
            g_dep[cur] = (short)sp;
            g_outer[cur] = sp > 0 ? stack[0] : 0;
            structHead = startsWord(a, b, "struct") || startsWord(a, b, "typedef") || startsWord(a, b, "enum") ||
                         startsWord(a, b, "union");
            sawParen = false;
            prev = 0;
        }
        g_us[l] = (short)cur;
        for (const char *c = a; c < b; c++) {
            if (*c == '"' || *c == '\'') {
                c = skipLit(c, b) - 1;
                prev = 'x';
                continue;
            }
            if (*c == '(' || *c == '[') {
                paren++;
                if (*c == '(') sawParen = true;
            } else if ((*c == ')' || *c == ']') && paren > 0) {
                paren--;
            } else if (*c == '{') {
                if (init > 0 || prev == '=' || prev == ',' || (structHead && !sawParen && paren == 0)) init++;
                else if (sp < 160) stack[sp++] = (short)cur;
            } else if (*c == '}') {
                if (init > 0) init--;
                else if (sp > 0) {
                    int opener = stack[--sp];
                    g_close[opener] = (short)l;
                }
            }
            if (!isspace((unsigned char)*c)) prev = *c;
        }
        char last = b > a ? b[-1] : 0;
        if (paren == 0 && init == 0 && (last == ';' || last == '{' || last == '}' || *a == '#')) {
            g_ue[cur] = (short)l;
            cur = 0;
        }
    }
    if (cur) g_ue[cur] = (short)g_nl;
    return true;
}

/* the next unit's first line after unit s, or 0 */
static int nextUnit(int s) {
    for (int l = g_ue[s] + 1; l <= g_nl; l++)
        if (g_us[l] == l) return l;
    return 0;
}

/* ---- tokens ---- */

enum { C_K_END, C_K_ID, C_K_NUM, C_K_STR, C_K_CHR, C_K_OP };
typedef struct {
    int k;
    const char *s;
    int n;
    int line;
} CTok;

#define CMAXT 1600
static PSCAL_THREAD_LOCAL CTok g_tk[CMAXT + 1];
static PSCAL_THREAD_LOCAL int g_ntk, g_pos;

static bool lexSpan(const char *a, const char *b, int line) {
    const char *c = a;
    while (c < b) {
        if (isspace((unsigned char)*c)) {
            c++;
            continue;
        }
        if (c[0] == '/' && c + 1 < b && c[1] == '*') {
            const char *e = c + 2;
            while (e + 1 < b && !(e[0] == '*' && e[1] == '/')) e++;
            if (e + 1 >= b) return false;
            c = e + 2;
            continue;
        }
        if (g_ntk >= CMAXT) return false;
        CTok *t = &g_tk[g_ntk++];
        t->s = c;
        t->line = line;
        if (isalpha((unsigned char)*c) || *c == '_') {
            while (c < b && wordCh(*c)) c++;
            t->k = C_K_ID;
        } else if (isdigit((unsigned char)*c) || (*c == '.' && c + 1 < b && isdigit((unsigned char)c[1]))) {
            while (c < b && (isalnum((unsigned char)*c) || *c == '.')) c++;
            t->k = C_K_NUM;
        } else if (*c == '"' || *c == '\'') {
            t->k = *c == '"' ? C_K_STR : C_K_CHR;
            const char *e = skipLit(c, b);
            if (e[-1] != *c || e == c + 1) return false;
            c = e;
        } else {
            static const char *const ops[] = {"->", "++", "--", "<<=", ">>=", "<<", ">>", "<=", ">=", "==", "!=", "&&",
                                        "||", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "...", NULL};
            int len = 1;
            for (int i = 0; ops[i]; i++) {
                size_t ol = strlen(ops[i]);
                if ((size_t)(b - c) >= ol && strncmp(c, ops[i], ol) == 0) {
                    len = (int)ol;
                    break;
                }
            }
            c += len;
            t->k = C_K_OP;
        }
        t->n = (int)(c - t->s);
    }
    return true;
}

/* the tokens of lines from..to, each line's code alone */
static bool lexLines(int from, int to) {
    g_ntk = 0;
    for (int l = from; l <= to; l++) {
        const char *a, *b;
        lineCode(l, &a, &b);
        if (a < b && *a == '#') return false;
        if (!lexSpan(a, b, l)) return false;
    }
    g_tk[g_ntk].k = C_K_END;
    g_tk[g_ntk].s = "";
    g_tk[g_ntk].n = 0;
    g_tk[g_ntk].line = to;
    g_pos = 0;
    return true;
}

static bool tIs(int i, const char *w) {
    if (i < 0 || i >= g_ntk) return false;
    size_t l = strlen(w);
    return g_tk[i].n == (int)l && strncmp(g_tk[i].s, w, l) == 0;
}
static bool at(const char *w) { return tIs(g_pos, w); }
static bool eat(const char *w) {
    if (!at(w)) return false;
    g_pos++;
    return true;
}
static bool atK(int k) { return g_pos < g_ntk ? g_tk[g_pos].k == k : k == C_K_END; }
static bool atEnd(void) { return g_pos >= g_ntk; }

static void tokText(int i, char *out, size_t n) {
    if (i < 0 || i >= g_ntk) {
        if (n) out[0] = '\0';
        return;
    }
    snprintf(out, n, "%.*s", g_tk[i].n, g_tk[i].s);
}

/* ---- types, records, variables, functions ---- */

enum { TU = 0, TI, TR, TT, TB, TREC, TARR, TIDX, TCMP, TNULL, TPOS };
typedef struct {
    int k, ek, rec;
    char arr[32];  /* TIDX: the array; TREC: the Bool that says a `NULL` pointer was set; TPOS: the text it is in */
    char rest[32]; /* TPOS: the text after it, kept when `*p = '\0';` cut the text there */
} CT;

typedef struct {
    char name[32];
    char f[12][32];
    CT ft[12];
    int nf;
} CSt;

typedef struct {
    char name[32];
    CT t;
} CVar;

enum { FN_PLAIN, FN_FIND, FN_CMP, FN_TRIM };
typedef struct {
    char name[32];
    int kind;
    CT ret;
    int rec;             /* FN_FIND: the record of the array */
    int arrP, cntP, keyP; /* FN_FIND (C): which parameters */
    char keyField[32];
    char key[3][32];
    bool desc[3];
    int nkey; /* FN_CMP */
    bool comp[3];        /* FN_CMP: a key the comparator works out, `double ax = x->total / x->laps` */
    char cExpr[3][200];  /* its value in Aether's words, of the first side: `x.total / real(x.laps)` */
    CT cT[3];
    char side[32];       /* the first side, `x` of `const Runner *x = (const Runner *)a;` */
    int from, to;
    bool isC;
    bool inPlace; /* FN_TRIM: `void trim(char *s)` */
} CFn;

static PSCAL_THREAD_LOCAL CSt g_st[16];
static PSCAL_THREAD_LOCAL int g_nst;
static PSCAL_THREAD_LOCAL CVar g_var[256];
static PSCAL_THREAD_LOCAL int g_nvar;
static PSCAL_THREAD_LOCAL CFn g_fns[32];
static PSCAL_THREAD_LOCAL int g_nfn;
static PSCAL_THREAD_LOCAL int g_curFn; /* the header line of the function a statement is in, 0 none */

static CT mk(int k) {
    CT t;
    memset(&t, 0, sizeof(t));
    t.k = k;
    return t;
}

static int stFind(const char *s, int n) {
    for (int i = 0; i < g_nst; i++)
        if ((int)strlen(g_st[i].name) == n && strncmp(g_st[i].name, s, (size_t)n) == 0) return i;
    return -1;
}

static void varSet(const char *s, int n, CT t) {
    if (n <= 0 || n >= 32) return;
    for (int i = g_nvar - 1; i >= 0; i--)
        if ((int)strlen(g_var[i].name) == n && strncmp(g_var[i].name, s, (size_t)n) == 0) {
            g_var[i].t = t;
            return;
        }
    if (g_nvar == 256) return;
    snprintf(g_var[g_nvar].name, sizeof(g_var[g_nvar].name), "%.*s", n, s);
    g_var[g_nvar++].t = t;
}

static CT varGet(const char *s, int n) {
    for (int i = g_nvar - 1; i >= 0; i--)
        if ((int)strlen(g_var[i].name) == n && strncmp(g_var[i].name, s, (size_t)n) == 0) return g_var[i].t;
    return mk(TU);
}

static CFn *fnFind(const char *s, int n) {
    for (int i = 0; i < g_nfn; i++)
        if ((int)strlen(g_fns[i].name) == n && strncmp(g_fns[i].name, s, (size_t)n) == 0) return &g_fns[i];
    return NULL;
}

/* `name2`, `name3`, ...: a name the program does not use */
/* a word of the program's that is the name but for case: Aether refuses two names that differ only by case,
 * `tOk` beside a loop's `tok` (a model tester's C series, walked ahead of round 1450) */
static bool wordUsedAnyCase(const char *w) {
    size_t wl = strlen(w);
    for (const char *c = g_src; *c; c++)
        if (strncasecmp(c, w, wl) == 0 && (c == g_src || !wordCh(c[-1])) && !wordCh(c[wl])) return true;
    return false;
}

static bool freshName(const char *base, char *out, size_t n) {
    snprintf(out, n, "%s", base);
    if (!wordUsedAnyCase(out)) return true;
    for (int k = 2; k < 10; k++) {
        snprintf(out, n, "%s%d", base, k);
        if (!wordUsedAnyCase(out)) return true;
    }
    return false;
}

static const char *typeName(CT t, char *buf, size_t n) {
    if (pscalStackLow()) return NULL;
    switch (t.k) {
    case TI: return "Int";
    case TR: return "Real";
    case TT: return "Text";
    case TB: return "Bool";
    case TREC: return t.rec >= 0 && t.rec < g_nst ? g_st[t.rec].name : NULL;
    case TARR: {
        CT e = mk(t.ek);
        e.rec = t.rec;
        char eb[48];
        const char *en = typeName(e, eb, sizeof(eb));
        if (!en) return NULL;
        snprintf(buf, n, "%s[]", en);
        return buf;
    }
    default: return NULL;
    }
}

static const char *zeroOf(CT t) {
    switch (t.k) {
    case TI: return "0";
    case TR: return "0.0";
    case TT: return "\"\"";
    case TB: return "false";
    default: return NULL;
    }
}

/* an Aether type's text: `Int`, `Real[]`, `Total` */
static CT aetherType(const char *a, const char *b) {
    trim(&a, &b);
    bool arr = false;
    if (b - a > 2 && b[-1] == ']' && b[-2] == '[') {
        arr = true;
        b -= 2;
    }
    CT e = mk(TU);
    if (b - a == 3 && !strncmp(a, "Int", 3)) e.k = TI;
    else if (b - a == 4 && !strncmp(a, "Real", 4)) e.k = TR;
    else if (b - a == 4 && !strncmp(a, "Text", 4)) e.k = TT;
    else if (b - a == 4 && !strncmp(a, "Bool", 4)) e.k = TB;
    else {
        int r = stFind(a, (int)(b - a));
        if (r >= 0) {
            e.k = TREC;
            e.rec = r;
        }
    }
    if (!arr || e.k == TU) return e;
    CT t = mk(TARR);
    t.ek = e.k;
    t.rec = e.rec;
    return t;
}

/* ---- C types ---- */

static bool intWord(int i) {
    return tIs(i, "int") || tIs(i, "long") || tIs(i, "short") || tIs(i, "unsigned") || tIs(i, "signed") ||
           tIs(i, "size_t");
}
static bool realWord(int i) { return tIs(i, "double") || tIs(i, "float"); }

/* a C base type at g_pos: `const char`, `unsigned long`, `struct Total`;
 * *base is TI, TR, TT (char), TB or TREC */
static bool cBase(CT *base) {
    int p = g_pos;
    while (tIs(p, "const") || tIs(p, "static") || tIs(p, "inline") || tIs(p, "extern")) p++;
    CT t = mk(TU);
    if (tIs(p, "struct")) {
        if (g_tk[p + 1].k != C_K_ID) return false;
        int r = stFind(g_tk[p + 1].s, g_tk[p + 1].n);
        if (r < 0) return false;
        t.k = TREC;
        t.rec = r;
        p += 2;
    } else if (tIs(p, "char")) {
        t.k = TT;
        p++;
    } else if (tIs(p, "bool") || tIs(p, "_Bool")) {
        t.k = TB;
        p++;
    } else if (intWord(p) || realWord(p)) {
        bool real = false;
        while (intWord(p) || realWord(p)) {
            if (realWord(p)) real = true;
            p++;
        }
        if (tIs(p, "int")) p++;
        t.k = real ? TR : TI;
    } else if (g_tk[p].k == C_K_ID && stFind(g_tk[p].s, g_tk[p].n) >= 0 &&
               (g_tk[p + 1].k == C_K_ID || tIs(p + 1, "*"))) {
        /* a typedef'd record: `Total t;`, `Item *find(...)` */
        t.k = TREC;
        t.rec = stFind(g_tk[p].s, g_tk[p].n);
        p++;
    } else {
        return false;
    }
    while (tIs(p, "const")) p++;
    g_pos = p;
    *base = t;
    return true;
}

/* the Aether type of a declarator: `char *x` Text, `char x[64]` Text,
 * `const char *x[]` Text[], `int x[16]` Int[], `struct T x[16]` T[] */
static bool declType(CT base, int ptr, bool arr, CT *out) {
    CT t = base;
    if (base.k == TT) {
        if (ptr + (arr ? 1 : 0) == 1) t = mk(TT);
        else if (ptr == 1 && arr) {
            t = mk(TARR);
            t.ek = TT;
        } else
            return false;
    } else if (ptr == 0) {
        if (arr) {
            t = mk(TARR);
            t.ek = base.k;
            t.rec = base.rec;
        }
    } else {
        return false;
    }
    *out = t;
    return true;
}

/* ---- expressions ---- */

static bool xE(char *out, size_t n, CT *t);

static bool isIntLit(const char *s) {
    if (*s == '-') s++;
    if (!*s) return false;
    for (; *s; s++)
        if (!isdigit((unsigned char)*s)) return false;
    return true;
}

static void toReal(const char *s, char *out, size_t n) {
    if (isIntLit(s)) snprintf(out, n, "%s.0", s);
    else snprintf(out, n, "real(%s)", s);
}

/* a call's arguments: `(a, b)` at g_pos, each in Aether */
static int xArgs(char args[][400], CT *types, int max) {
    if (!eat("(")) return -1;
    int na = 0;
    if (eat(")")) return 0;
    for (;;) {
        if (na == max) return -1;
        if (!xE(args[na], sizeof(args[na]), &types[na])) return -1;
        na++;
        if (eat(")")) return na;
        if (!eat(",")) return -1;
    }
}

/* `sscanf(...)` in an `if`'s condition: the count it gives, worked out before the `if` (a model tester's C series,
 * walked ahead of round 1452) */
static PSCAL_THREAD_LOCAL int g_scanAt = -1, g_scanEnd = -1;
static PSCAL_THREAD_LOCAL char g_scanN[40];

static bool xPrimary(char *out, size_t n, CT *t) {
    if (atEnd()) return false;
    if (g_scanAt >= 0 && g_pos == g_scanAt) {
        snprintf(out, n, "%s", g_scanN);
        g_pos = g_scanEnd + 1;
        *t = mk(TI);
        return true;
    }
    CTok tk = g_tk[g_pos];
    if (tk.k == C_K_NUM) {
        g_pos++;
        char num[64];
        int len = tk.n < 60 ? tk.n : 60;
        snprintf(num, sizeof(num), "%.*s", len, tk.s);
        bool real = strpbrk(num, ".eE") && !(num[0] == '0' && (num[1] == 'x' || num[1] == 'X'));
        size_t l = strlen(num);
        while (l > 0 && strchr("uUlLfF", num[l - 1]) && !(real && (num[l - 1] == 'e'))) num[--l] = '\0';
        if (real && num[0] == '.') snprintf(out, n, "0%s", num);
        else if (real && num[l - 1] == '.') snprintf(out, n, "%s0", num);
        else snprintf(out, n, "%s", num);
        *t = mk(real ? TR : TI);
        return true;
    }
    if (tk.k == C_K_STR) {
        g_pos++;
        if (atK(C_K_STR)) return false;
        snprintf(out, n, "%.*s", tk.n, tk.s);
        *t = mk(TT);
        return true;
    }
    if (tk.k == C_K_CHR) {
        g_pos++;
        if (tk.n == 3 && tk.s[1] != '\\' && tk.s[1] != '"') snprintf(out, n, "\"%c\"", tk.s[1]);
        else if (tk.n == 4 && tk.s[1] == '\\' && strchr("nt\\", tk.s[2])) snprintf(out, n, "\"\\%c\"", tk.s[2]);
        else return false;
        *t = mk(TT);
        return true;
    }
    if (tk.k == C_K_OP && tIs(g_pos, "(")) {
        g_pos++;
        char in[600];
        CT it;
        if (!xE(in, sizeof(in), &it) || !eat(")")) return false;
        snprintf(out, n, "(%s)", in);
        *t = it;
        return true;
    }
    if (tk.k != C_K_ID) return false;
    char name[64];
    tokText(g_pos, name, sizeof(name));
    if (!strcmp(name, "true") || !strcmp(name, "false")) {
        g_pos++;
        snprintf(out, n, "%s", name);
        *t = mk(TB);
        return true;
    }
    if (!strcmp(name, "NULL") || !strcmp(name, "nullptr")) {
        /* only beside a record pointer that has its Bool */
        g_pos++;
        snprintf(out, n, "NULL");
        *t = mk(TNULL);
        return true;
    }
    if (!strcmp(name, "sizeof")) {
        /* `sizeof(a) / sizeof(a[0])` */
        int p = g_pos;
        if (tIs(p + 1, "(") && g_tk[p + 2].k == C_K_ID && tIs(p + 3, ")") && tIs(p + 4, "/") && tIs(p + 5, "sizeof") &&
            tIs(p + 6, "(") && g_tk[p + 7].n == g_tk[p + 2].n &&
            !strncmp(g_tk[p + 7].s, g_tk[p + 2].s, (size_t)g_tk[p + 2].n) && tIs(p + 8, "[") && tIs(p + 9, "0") &&
            tIs(p + 10, "]") && tIs(p + 11, ")")) {
            snprintf(out, n, "length(%.*s)", g_tk[p + 2].n, g_tk[p + 2].s);
            g_pos = p + 12;
            *t = mk(TI);
            return true;
        }
        return false;
    }
    if (tIs(g_pos + 1, "(")) {
        g_pos++;
        char args[6][400];
        CT at6[6];
        int na = xArgs(args, at6, 6);
        if (na < 0) return false;
        if (!strcmp(name, "strcmp") && na == 2) {
            snprintf(out, n, "%s\x01%s", args[0], args[1]);
            *t = mk(TCMP);
            return true;
        }
        if (!strcmp(name, "strlen") && na == 1) {
            snprintf(out, n, "string_len(%s)", args[0]);
            *t = mk(TI);
            return true;
        }
        if ((!strcmp(name, "atoi") || !strcmp(name, "atol")) && na == 1) {
            snprintf(out, n, "parse_int(%s)", args[0]);
            *t = mk(TI);
            return true;
        }
        if ((!strcmp(name, "abs") || !strcmp(name, "fabs")) && na == 1) {
            snprintf(out, n, "abs(%s)", args[0]);
            *t = at6[0];
            return true;
        }
        CFn *f = fnFind(name, (int)strlen(name));
        if (f && f->kind == FN_TRIM && !f->inPlace && na == 1) {
            snprintf(out, n, "trim(%s)", args[0]);
            *t = mk(TT);
            return true;
        }
        if (!f || f->kind != FN_PLAIN) return false;
        CBuf o;
        binit(&o, out, n);
        bfmt(&o, "%s(", name);
        for (int i = 0; i < na; i++) bfmt(&o, "%s%s", i ? ", " : "", args[i]);
        bput(&o, ")");
        *t = f->ret;
        return o.ok;
    }
    g_pos++;
    snprintf(out, n, "%s", name);
    *t = varGet(name, (int)strlen(name));
    return true;
}

static bool xPostfix(char *out, size_t n, CT *t) {
    bool stmtLv = g_stmtLv; /* only this level, not an index inside it */
    g_stmtLv = false;
    char base[700];
    CT bt;
    if (!xPrimary(base, sizeof(base), &bt)) return false;
    for (;;) {
        if (eat("[")) {
            char idx[400];
            CT it;
            if (!xE(idx, sizeof(idx), &it) || !eat("]")) return false;
            char nb[700];
            if (snprintf(nb, sizeof(nb), "%s[%s]", base, idx) >= (int)sizeof(nb)) return false;
            snprintf(base, sizeof(base), "%s", nb);
            if (bt.k == TARR) {
                CT e = mk(bt.ek);
                e.rec = bt.rec;
                bt = e;
            } else if (bt.k != TT) {
                bt = mk(TU);
            }
            continue;
        }
        bool arrow = at("->");
        if (arrow || at(".")) {
            g_pos++;
            if (!atK(C_K_ID)) return false;
            char f[40];
            tokText(g_pos, f, sizeof(f));
            g_pos++;
            char nb[700];
            int rec = -1;
            if (arrow && bt.k == TIDX) {
                if (snprintf(nb, sizeof(nb), "%s[%s].%s", bt.arr, base, f) >= (int)sizeof(nb)) return false;
                rec = bt.rec;
            } else if (bt.k == TREC || (arrow && bt.k == TU) || (!arrow && bt.k == TU)) {
                if (snprintf(nb, sizeof(nb), "%s.%s", base, f) >= (int)sizeof(nb)) return false;
                rec = bt.k == TREC ? bt.rec : -1;
            } else {
                return false;
            }
            snprintf(base, sizeof(base), "%s", nb);
            bt = mk(TU);
            if (rec >= 0 && rec < g_nst)
                for (int i = 0; i < g_st[rec].nf; i++)
                    if (!strcmp(g_st[rec].f[i], f)) bt = g_st[rec].ft[i];
            continue;
        }
        break;
    }
    if (!stmtLv && (at("++") || at("--"))) return false;
    snprintf(out, n, "%s", base);
    *t = bt;
    return true;
}

static bool simpleText(const char *s) {
    for (const char *c = s; *c; c++)
        if (*c == ' ') return false;
    return true;
}

static bool xUnary(char *out, size_t n, CT *t) {
    if (pscalStackLow()) return false;
    if (eat("!")) {
        char in[700];
        CT it;
        if (!xUnary(in, sizeof(in), &it)) return false;
        if (it.k == TCMP) {
            char *sep = strchr(in, '\x01');
            *sep = '\0';
            snprintf(out, n, "%s == %s", in, sep + 1);
        } else if (it.k == TREC && it.arr[0]) {
            snprintf(out, n, "!%s", it.arr);
        } else if (it.k == TB || it.k == TU) {
            snprintf(out, n, simpleText(in) ? "!%s" : "!(%s)", in);
        } else if (it.k == TI) {
            snprintf(out, n, "%s == 0", in);
        } else {
            return false;
        }
        *t = mk(TB);
        return true;
    }
    if (eat("-")) {
        char in[700];
        CT it;
        if (!xUnary(in, sizeof(in), &it) || it.k == TCMP) return false;
        snprintf(out, n, "-%s", in);
        *t = it;
        return true;
    }
    /* a cast: `(int)x`, `(double)n` */
    if (at("(") && (intWord(g_pos + 1) || realWord(g_pos + 1))) {
        int p = g_pos + 1;
        bool real = false;
        while (intWord(p) || realWord(p)) {
            if (realWord(p)) real = true;
            p++;
        }
        if (!tIs(p, ")")) return false;
        g_pos = p + 1;
        char in[700];
        CT it;
        if (!xUnary(in, sizeof(in), &it)) return false;
        if (real) {
            if (it.k == TI) toReal(in, out, n);
            else snprintf(out, n, "%s", in);
            *t = mk(TR);
        } else {
            if (it.k == TR) snprintf(out, n, "int(%s)", in);
            else snprintf(out, n, "%s", in);
            *t = mk(TI);
        }
        return true;
    }
    /* `&stations[i]`: a record in a list is shared, so its address is the record */
    if (at("&") && g_tk[g_pos + 1].k == C_K_ID) {
        int save = g_pos++;
        char in[700];
        CT it;
        if (xPostfix(in, sizeof(in), &it) && it.k == TREC) {
            snprintf(out, n, "%s", in);
            *t = it;
            return true;
        }
        g_pos = save;
        return false;
    }
    /* `colon[1] == '\0'` of a place in a text: past its end (a model tester's C series, walked ahead of round 1450) */
    if (g_tk[g_pos].k == C_K_ID && tIs(g_pos + 1, "[") && g_tk[g_pos + 2].k == C_K_NUM && tIs(g_pos + 3, "]") &&
        (tIs(g_pos + 4, "==") || tIs(g_pos + 4, "!=")) && tIs(g_pos + 5, "'\\0'")) {
        CT pt = varGet(g_tk[g_pos].s, g_tk[g_pos].n);
        if (pt.k == TPOS && !pt.rest[0]) {
            snprintf(out, n, "%.*s + %.*s %s length(%s)", g_tk[g_pos].n, g_tk[g_pos].s, g_tk[g_pos + 2].n,
                     g_tk[g_pos + 2].s, tIs(g_pos + 4, "==") ? ">=" : "<", pt.arr);
            g_pos += 6;
            *t = mk(TB);
            return true;
        }
    }
    /* `*name == '\0'`: the text is empty */
    if (at("*") && g_tk[g_pos + 1].k == C_K_ID && (tIs(g_pos + 2, "==") || tIs(g_pos + 2, "!=")) &&
        tIs(g_pos + 3, "'\\0'") && varGet(g_tk[g_pos + 1].s, g_tk[g_pos + 1].n).k == TT) {
        snprintf(out, n, "%.*s %s \"\"", g_tk[g_pos + 1].n, g_tk[g_pos + 1].s, tIs(g_pos + 2, "==") ? "==" : "!=");
        g_pos += 4;
        *t = mk(TB);
        return true;
    }
    /* `*sep ? "" : "none"`: a text's first char as a truth value is the text
     * not being empty (a model tester's C series, round 1404) */
    if (at("*") && g_tk[g_pos + 1].k == C_K_ID && varGet(g_tk[g_pos + 1].s, g_tk[g_pos + 1].n).k == TT &&
        (tIs(g_pos + 2, "?") || tIs(g_pos + 2, ")") || tIs(g_pos + 2, "&&") || tIs(g_pos + 2, "||"))) {
        snprintf(out, n, "%.*s != \"\"", g_tk[g_pos + 1].n, g_tk[g_pos + 1].s);
        g_pos += 2;
        *t = mk(TB);
        return true;
    }
    if (at("&") || at("*") || at("++") || at("--") || at("~")) return false;
    return xPostfix(out, n, t);
}

static int binPrec(int i) {
    if (tIs(i, "||")) return 1;
    if (tIs(i, "&&")) return 2;
    if (tIs(i, "==") || tIs(i, "!=")) return 3;
    if (tIs(i, "<") || tIs(i, "<=") || tIs(i, ">") || tIs(i, ">=")) return 4;
    if (tIs(i, "+") || tIs(i, "-")) return 5;
    if (tIs(i, "*") || tIs(i, "/") || tIs(i, "%")) return 6;
    return 0;
}

static bool truthy(char *s, size_t n, CT t) {
    if (t.k == TREC && t.arr[0]) {
        snprintf(s, n, "%s", t.arr);
        return true;
    }
    if (t.k == TB || t.k == TU) return true;
    if (t.k == TI) {
        char tmp[700];
        snprintf(tmp, sizeof(tmp), "%s != 0", s);
        snprintf(s, n, "%s", tmp);
        return true;
    }
    return false;
}

static bool combine(const char *op, char *l, CT lt, char *r, CT rt, char *out, size_t n, CT *t) {
    bool cmpOp = !strcmp(op, "==") || !strcmp(op, "!=") || !strcmp(op, "<") || !strcmp(op, "<=") ||
                 !strcmp(op, ">") || !strcmp(op, ">=");
    if (lt.k == TCMP) {
        if (!cmpOp || strcmp(r, "0") != 0) return false;
        char *sep = strchr(l, '\x01');
        *sep = '\0';
        snprintf(out, n, "%s %s %s", l, op, sep + 1);
        *t = mk(TB);
        return true;
    }
    if (rt.k == TCMP) return false;
    /* a place in a text: `colon == NULL` is `colon < 0`, and `colon + 1` the text after it (a model tester's C
     * series, walked ahead of round 1450) */
    if ((lt.k == TPOS && rt.k == TNULL) || (lt.k == TNULL && rt.k == TPOS)) {
        if (strcmp(op, "==") && strcmp(op, "!=")) return false;
        snprintf(out, n, "%s %s", lt.k == TPOS ? l : r, strcmp(op, "==") ? ">= 0" : "< 0");
        *t = mk(TB);
        return true;
    }
    if (lt.k == TPOS && !strcmp(op, "+") && rt.k == TI && isdigit((unsigned char)r[0])) {
        if (lt.rest[0] && strcmp(r, "1")) return false;
        if (lt.rest[0]) snprintf(out, n, "%s", lt.rest);
        else snprintf(out, n, "%s[%s + %s..]", lt.arr, l, r);
        *t = mk(TT);
        return true;
    }
    if (lt.k == TPOS || rt.k == TPOS) return false;
    if (rt.k == TNULL || lt.k == TNULL) {
        /* `best == NULL`: its Bool */
        CT rec = rt.k == TNULL ? lt : rt;
        if (rec.k != TREC || !rec.arr[0] || (strcmp(op, "==") && strcmp(op, "!="))) return false;
        snprintf(out, n, "%s%s", strcmp(op, "==") ? "" : "!", rec.arr);
        *t = mk(TB);
        return true;
    }
    if (!strcmp(op, "&&") || !strcmp(op, "||")) {
        if (!truthy(l, 700, lt) || !truthy(r, 700, rt)) return false;
        snprintf(out, n, "%s %s %s", l, op, r);
        *t = mk(TB);
        return true;
    }
    char lr[720], rr[720];
    snprintf(lr, sizeof(lr), "%s", l);
    snprintf(rr, sizeof(rr), "%s", r);
    if (lt.k == TI && rt.k == TR) toReal(l, lr, sizeof(lr));
    if (lt.k == TR && rt.k == TI) toReal(r, rr, sizeof(rr));
    if (cmpOp) {
        snprintf(out, n, "%s %s %s", lr, op, rr);
        *t = mk(TB);
        return true;
    }
    if (lt.k == TT || rt.k == TT || lt.k == TB || rt.k == TB) return false;
    bool idiv = !strcmp(op, "/") && lt.k == TI && rt.k == TI;
    if (snprintf(out, n, "%s %s %s", lr, idiv ? "div" : op, rr) >= (int)n) return false;
    *t = mk(lt.k == TR || rt.k == TR ? TR : (lt.k == TI && rt.k == TI ? TI : TU));
    return true;
}

static bool xBin(int minPrec, char *out, size_t n, CT *t) {
    if (pscalStackLow()) return false;
    char lb[700];
    CT lt;
    if (!xUnary(lb, sizeof(lb), &lt)) return false;
    for (;;) {
        int pr = binPrec(g_pos);
        if (!pr || pr < minPrec) break;
        char op[4];
        tokText(g_pos, op, sizeof(op));
        g_pos++;
        char rb[700];
        CT rt;
        if (!xBin(pr + 1, rb, sizeof(rb), &rt)) return false;
        char nb[700];
        CT nt;
        if (!combine(op, lb, lt, rb, rt, nb, sizeof(nb), &nt)) return false;
        snprintf(lb, sizeof(lb), "%s", nb);
        lt = nt;
    }
    if (snprintf(out, n, "%s", lb) >= (int)n) return false;
    *t = lt;
    return true;
}

static bool xE(char *out, size_t n, CT *t) {
    if (pscalStackLow()) return false;
    char c[700];
    CT ct;
    if (!xBin(1, c, sizeof(c), &ct)) return false;
    if (!eat("?")) {
        if (snprintf(out, n, "%s", c) >= (int)n) return false;
        *t = ct;
        return true;
    }
    char a[600], b[600];
    CT at2, bt;
    if (!truthy(c, sizeof(c), ct) || !xBin(1, a, sizeof(a), &at2) || !eat(":") || !xE(b, sizeof(b), &bt))
        return false;
    if (snprintf(out, n, "if %s { %s } else { %s }", c, a, b) >= (int)n) return false;
    *t = at2.k ? at2 : bt;
    return true;
}

/* a condition: Bool, or an Int that is true when not 0 */
static bool xCond(char *out, size_t n) {
    CT t;
    if (!xE(out, n, &t)) return false;
    if (t.k == TCMP) return false;
    return truthy(out, n, t);
}

/* ---- printf ---- */

/* a format and its arguments, `"%s: %d", a, n`, as Aether's `printf` and `format` take them: C's formats as they are
 * (`%-8s`, `%5.2f`, `%ld`, `%%`), only the arguments change */
static bool fmtArgs(char args[][400], CT *types, int na, CBuf *ob) {
    const char *f = args[0];
    size_t fl = strlen(f);
    if (fl < 2 || f[0] != '"' || f[fl - 1] != '"') return false;
    bput(ob, f);
    int ai = 1;
    for (const char *c = f + 1; c < f + fl - 1; c++) {
        if (*c == '\\' && c[1]) {
            c++;
            continue;
        }
        if (*c != '%') continue;
        if (c[1] == '%') {
            c++;
            continue;
        }
        const char *s = c + 1;
        while (*s && strchr("-+ #0", *s)) s++;
        while (isdigit((unsigned char)*s)) s++;
        if (*s == '.') {
            s++;
            while (isdigit((unsigned char)*s)) s++;
        }
        while (*s && strchr("lhzjtL", *s)) s++;
        char conv = *s;
        if (!conv || !strchr("diuxXocsfeEgG", conv) || ai >= na) return false;
        CT at2 = types[ai];
        char rv[420];
        snprintf(rv, sizeof(rv), "%s", args[ai]);
        if (strchr("feEgG", conv)) {
            if (at2.k == TI) toReal(args[ai], rv, sizeof(rv));
            else if (at2.k != TR && at2.k != TU) return false;
        } else if (conv == 's') {
            if (at2.k != TT && at2.k != TU) return false;
        } else if (at2.k != TI && at2.k != TU) {
            return false;
        }
        bfmt(ob, ", %s", rv);
        ai++;
        c = s;
    }
    return ai == na && ob->ok;
}

static bool xPrintf(CBuf *o, bool isPuts) {
    char args[12][400];
    CT types[12];
    int na = xArgs(args, types, 12);
    if (na < 1) return false;
    if (isPuts) {
        if (na != 1) return false;
        bfmt(o, "fx { println(%s); }", args[0]);
        return true;
    }
    char out[1400];
    CBuf ob;
    binit(&ob, out, sizeof(out));
    if (!fmtArgs(args, types, na, &ob)) return false;
    bfmt(o, "fx { printf(%s); }", out);
    return true;
}

/* ---- statements ---- */

static bool xStmt(CBuf *o, bool *open);
static bool xEnum(CBuf *o);

/* a body: `{ ... }`, an open `{` at the end, or one statement */
static bool xBody(CBuf *o, bool *open) {
    if (eat("{")) {
        if (atEnd()) {
            *open = true;
            return true;
        }
        bool first = true;
        while (!at("}")) {
            if (atEnd()) return false;
            if (!first) bput(o, " ");
            first = false;
            bool op2 = false;
            if (!xStmt(o, &op2) || op2) return false;
        }
        g_pos++;
        return true;
    }
    return xStmt(o, open);
}

/* `x++`, `x += e`, `x = e`, with `x` already read as `lv` of type `lt` */
static bool xAssign(CBuf *o, const char *lv, CT lt) {
    if (eat("++") || eat("--")) {
        bool inc = tIs(g_pos - 1, "++");
        if (lt.k != TI && lt.k != TU && lt.k != TR) return false;
        bfmt(o, "%s = %s %s 1;", lv, lv, inc ? "+" : "-");
        return eat(";");
    }
    const char *ops[] = {"+=", "-=", "*=", "/=", "%=", "=", NULL};
    for (int i = 0; ops[i]; i++) {
        if (!eat(ops[i])) continue;
        char v[700];
        CT vt;
        if (!xE(v, sizeof(v), &vt) || !eat(";")) return false;
        if (vt.k == TCMP) return false;
        char vr[720];
        snprintf(vr, sizeof(vr), "%s", v);
        if (lt.k == TR && vt.k == TI) toReal(v, vr, sizeof(vr));
        if (lt.k == TI && vt.k == TR) return false;
        if (lt.k == TREC && lt.arr[0] && !strcmp(ops[i], "=")) {
            /* `best = st;` and `best = NULL;`: the record and its Bool */
            if (vt.k == TNULL) bfmt(o, "%s = false;", lt.arr);
            else if (vt.k == TREC && vt.rec == lt.rec) bfmt(o, "%s = %s; %s = true;", lv, vr, lt.arr);
            else return false;
            return true;
        }
        if (vt.k == TNULL) return false;
        if (!strcmp(ops[i], "=")) {
            bfmt(o, "%s = %s;", lv, vr);
        } else {
            char opc = ops[i][0];
            bool idiv = opc == '/' && lt.k == TI && vt.k == TI;
            if (strchr(vr, ' ') && opc != '+')
                bfmt(o, "%s = %s %s (%s);", lv, lv, idiv ? "div" : (char[]){opc, 0}, vr);
            else
                bfmt(o, "%s = %s %s %s;", lv, lv, idiv ? "div" : (char[]){opc, 0}, vr);
        }
        return true;
    }
    return false;
}

/* `struct Total *t = find(totals, &ntotals, r);` with `find` a find-or-add
 * helper: the index, and the append when it is missing */
static bool xFindDecl(CBuf *o, const char *name, CFn *f) {
    char arr[64], cnt[64], key[400];
    if (f->kind != FN_FIND || !eat("(")) return false;
    int np = 0;
    char args[4][400];
    CT types[4];
    bool cntSeen = false;
    for (;;) {
        if (np == 4) return false;
        if (at("&") && g_tk[g_pos + 1].k == C_K_ID) {
            tokText(g_pos + 1, args[np], sizeof(args[np]));
            g_pos += 2;
            types[np] = mk(TI);
            if (np == f->cntP) cntSeen = true;
        } else if (!xE(args[np], sizeof(args[np]), &types[np])) {
            return false;
        }
        np++;
        if (eat(")")) break;
        if (!eat(",")) return false;
    }
    if (!eat(";")) return false;
    if (f->isC) {
        if (np != 3 || !cntSeen || f->arrP < 0 || f->keyP < 0) return false;
        snprintf(arr, sizeof(arr), "%s", args[f->arrP]);
        snprintf(cnt, sizeof(cnt), "%s", args[f->cntP]);
        snprintf(key, sizeof(key), "%s", args[f->keyP]);
    } else {
        /* the Aether helper `find(a, name)` and the C call's `&count` */
        if (np != 3) return false;
        int ki = -1, ci = -1, ai = -1;
        for (int i = 0; i < 3; i++) {
            if (tIs(-1, "")) break;
        }
        /* the array is the first, the count the one written with `&` */
        ai = 0;
        for (int i = 1; i < 3; i++) {
            CT vt = varGet(args[i], (int)strlen(args[i]));
            if (ci < 0 && vt.k == TI && strchr(args[i], ' ') == NULL && strchr(args[i], '"') == NULL) ci = i;
            else ki = i;
        }
        if (ci < 0 || ki < 0) return false;
        snprintf(arr, sizeof(arr), "%s", args[ai]);
        snprintf(cnt, sizeof(cnt), "%s", args[ci]);
        snprintf(key, sizeof(key), "%s", args[ki]);
    }
    int rec = f->rec;
    if (rec < 0 || rec >= g_nst) return false;
    CSt *st = &g_st[rec];
    bfmt(o, "let %s: Int = %s(%s, %s); if %s < 0 { %s = %s + [new %s { ", name, f->name, arr, key, name, arr, arr,
         st->name);
    for (int i = 0; i < st->nf; i++) {
        const char *z = !strcmp(st->f[i], f->keyField) ? key : zeroOf(st->ft[i]);
        if (!z) return false;
        bfmt(o, "%s%s: %s", i ? ", " : "", st->f[i], z);
    }
    bfmt(o, " }]; %s = %s + 1; %s = %s - 1; }", cnt, cnt, name, cnt);
    CT it = mk(TIDX);
    it.rec = rec;
    snprintf(it.arr, sizeof(it.arr), "%s", arr);
    varSet(name, (int)strlen(name), it);
    return true;
}

/* whether the program indexes `name` (`name[i]`) or grows it with
 * `realloc`: a record pointer that is an array */
static bool srcIndexed(const char *name) {
    size_t nl = strlen(name);
    for (const char *c = g_src; nl && (c = strstr(c, name)); c += nl) {
        if ((c > g_src && wordCh(c[-1])) || wordCh(c[nl])) continue;
        const char *d = c + nl;
        while (*d == ' ') d++;
        if (*d == '[') return true;
        if (*d == '=' && d[1] != '=') {
            d++;
            while (*d == ' ') d++;
            if (!strncmp(d, "realloc(", 8) || !strncmp(d, "realloc (", 9)) return true;
        }
    }
    return false;
}

static bool xDecl(CBuf *o) {
    CT base;
    int save = g_pos;
    if (!cBase(&base)) return false;
    bool first = true;
    for (;;) {
        int ptr = 0;
        while (eat("*")) ptr++;
        while (eat("const")) {}
        if (!atK(C_K_ID)) {
            g_pos = save;
            return false;
        }
        char name[40];
        tokText(g_pos, name, sizeof(name));
        g_pos++;
        bool arr = false;
        char dim[64] = "";
        if (eat("[")) {
            arr = true;
            if (!at("]")) {
                CT dt;
                if (!xE(dim, sizeof(dim), &dt)) return false;
            }
            if (!eat("]")) return false;
        }
        if (at("(")) {
            g_pos = save;
            return false;
        }
        if (!first) bput(o, " ");
        first = false;
        /* `char last[NLEVELS][6];`: a list of texts (a model tester's C series, walked ahead of round 1452) */
        if (arr && base.k == TT && ptr == 0 && dim[0] && at("[")) {
            int d2 = 0;
            for (; !atEnd(); g_pos++) {
                if (at("[")) d2++;
                else if (at("]") && --d2 == 0) break;
            }
            if (!eat("]") || !(at(";") || at(","))) return false;
            CT at2 = mk(TARR);
            at2.ek = TT;
            bfmt(o, "let %s: Text[] = [\"\"; %s];", name, dim);
            varSet(name, (int)strlen(name), at2);
            if (eat(";")) return true;
            if (!eat(",")) return false;
            continue;
        }
        /* `static Item *items = NULL;` that the program indexes and grows: an
         * Aether array, which grows as it is added to (round 1404) */
        if (base.k == TREC && ptr == 1 && !arr && srcIndexed(name) &&
            (at(";") || at(",") ||
             (tIs(g_pos, "=") && (tIs(g_pos + 1, "NULL") || tIs(g_pos + 1, "nullptr") || tIs(g_pos + 1, "0"))))) {
            if (eat("=")) g_pos++;
            CT at2 = mk(TARR);
            at2.ek = TREC;
            at2.rec = base.rec;
            bfmt(o, "let %s: %s[] = [];", name, g_st[base.rec].name);
            varSet(name, (int)strlen(name), at2);
            if (eat(";")) return true;
            if (!eat(",")) return false;
            continue;
        }
        /* `struct Total *t = find(...)` */
        if (base.k == TREC && ptr == 1 && !arr && eat("=")) {
            CSt *rs = &g_st[base.rec];
            CT rt = mk(TREC);
            rt.rec = base.rec;
            if (atK(C_K_ID) && tIs(g_pos + 1, "(")) {
                CFn *f = fnFind(g_tk[g_pos].s, g_tk[g_pos].n);
                if (f && f->kind == FN_FIND) {
                    g_pos++;
                    return xFindDecl(o, name, f);
                }
            }
            if (tIs(g_pos, "NULL") || tIs(g_pos, "nullptr")) {
                /* `struct T *best = NULL;`: Aether has no null, so a record and
                 * a Bool that says it was set */
                g_pos++;
                char flag[48], fb[44];
                snprintf(fb, sizeof(fb), "has%c%s", toupper((unsigned char)name[0]), name + 1);
                if (!freshName(fb, flag, sizeof(flag))) return false;
                bfmt(o, "let %s: %s = new %s { }; let %s: Bool = false;", name, rs->name, rs->name, flag);
                snprintf(rt.arr, sizeof(rt.arr), "%s", flag);
                varSet(flag, (int)strlen(flag), mk(TB));
            } else if (tIs(g_pos, "&") && g_tk[g_pos + 1].k == C_K_ID && tIs(g_pos + 2, "[") &&
                       g_tk[g_pos + 3].k == C_K_ID && tIs(g_pos + 4, "++") && tIs(g_pos + 5, "]")) {
                /* `&stations[n++]`: a new record, appended */
                char an[40], cn[40];
                tokText(g_pos + 1, an, sizeof(an));
                tokText(g_pos + 3, cn, sizeof(cn));
                CT at2 = varGet(an, (int)strlen(an));
                if (at2.k != TARR || at2.ek != TREC || at2.rec != base.rec || varGet(cn, (int)strlen(cn)).k != TI)
                    return false;
                g_pos += 6;
                bfmt(o, "let %s: %s = new %s { }; %s = %s + [%s]; %s = %s + 1;", name, rs->name, rs->name, an, an,
                     name, cn, cn);
            } else {
                char v[700];
                CT vt;
                if (!xE(v, sizeof(v), &vt) || vt.k != TREC || vt.rec != base.rec) return false;
                bfmt(o, "let %s: %s = %s;", name, rs->name, v);
            }
            varSet(name, (int)strlen(name), rt);
            if (eat(";")) return true;
            if (!eat(",")) return false;
            continue;
        }
        /* `char *colon = strchr(buf, ':');`: a place in a text, `index_of`, which is `-1` for `NULL` (a model
         * tester's C series, walked ahead of round 1450) */
        if (base.k == TT && ptr == 1 && !arr && tIs(g_pos, "=") && tIs(g_pos + 1, "strchr") && tIs(g_pos + 2, "(") &&
            g_tk[g_pos + 3].k == C_K_ID && tIs(g_pos + 4, ",") && g_tk[g_pos + 5].k == C_K_CHR &&
            g_tk[g_pos + 5].n == 3 && g_tk[g_pos + 5].s[1] != '\\' && g_tk[g_pos + 5].s[1] != '"' &&
            tIs(g_pos + 6, ")") && varGet(g_tk[g_pos + 3].s, g_tk[g_pos + 3].n).k == TT) {
            CT pt = mk(TPOS);
            tokText(g_pos + 3, pt.arr, sizeof(pt.arr));
            bfmt(o, "let %s: Int = index_of(%s, \"%c\");", name, pt.arr, g_tk[g_pos + 5].s[1]);
            g_pos += 7;
            varSet(name, (int)strlen(name), pt);
            if (eat(";")) return true;
            if (!eat(",")) return false;
            continue;
        }
        CT t;
        if (!declType(base, ptr, arr, &t)) return false;
        char tb[64];
        const char *tn = typeName(t, tb, sizeof(tb));
        if (!tn) return false;
        if (eat("=")) {
            if (at("{")) {
                g_pos++;
                bput(o, "");
                char items[2400];
                CBuf ib;
                binit(&ib, items, sizeof(items));
                int k = 0;
                while (!at("}")) {
                    char v[400];
                    CT vt;
                    if (!xE(v, sizeof(v), &vt)) return false;
                    char vr[420];
                    snprintf(vr, sizeof(vr), "%s", v);
                    if (t.k == TARR && t.ek == TR && vt.k == TI) toReal(v, vr, sizeof(vr));
                    bfmt(&ib, "%s%s", k++ ? ", " : "", vr);
                    if (!eat(",")) break;
                }
                if (!eat("}") || !ib.ok || t.k != TARR) return false;
                /* `int count[NLEVELS] = {0};` is every one 0: `[0; NLEVELS]`, not a list of one (a model tester's C
                 * series, walked ahead of round 1452) */
                bool zero = k == 1 && (!strcmp(items, "0") || !strcmp(items, "0.0") || !strcmp(items, "\"\"") ||
                                       !strcmp(items, "false"));
                if (zero && dim[0] && strcmp(dim, "1")) bfmt(o, "let %s: %s = [%s; %s];", name, tn, items, dim);
                else if (k == 1 && dim[0] && strcmp(dim, "1")) return false;
                else if (dim[0] && isdigit((unsigned char)dim[0]) && atoi(dim) != k) return false; /* the rest 0 */
                else bfmt(o, "let %s: %s = [%s];", name, tn, items);
            } else if (atK(C_K_ID) && (tIs(g_pos, "strtol") || tIs(g_pos, "strtoll") || tIs(g_pos, "strtod") ||
                                     tIs(g_pos, "strtof"))) {
                bool real = tIs(g_pos, "strtod") || tIs(g_pos, "strtof");
                g_pos++;
                if (!eat("(")) return false;
                char s[400];
                CT st;
                if (!xE(s, sizeof(s), &st) || !eat(",") || !eat("&") || !atK(C_K_ID)) return false;
                tokText(g_pos, g_endName, sizeof(g_endName));
                g_pos++;
                if (!real) {
                    if (!eat(",") || !atK(C_K_NUM) || !tIs(g_pos, "10")) return false;
                    g_pos++;
                }
                if (!eat(")")) return false;
                if ((real && t.k != TR) || (!real && t.k != TI)) return false;
                char ok[48], okb[44];
                snprintf(okb, sizeof(okb), "%sOk", name);
                if (!freshName(okb, ok, sizeof(ok))) return false;
                bfmt(o, "let (%s, %s) = %s(%s);", name, ok, real ? "try_parse_real" : "try_parse_int", s);
                varSet(ok, (int)strlen(ok), mk(TB));
            } else {
                char v[700];
                CT vt;
                if (!xE(v, sizeof(v), &vt) || vt.k == TCMP) return false;
                char vr[720];
                snprintf(vr, sizeof(vr), "%s", v);
                if (t.k == TR && vt.k == TI) toReal(v, vr, sizeof(vr));
                if (t.k == TI && vt.k == TR) return false;
                /* `const int limit = 5;`: a literal keeps its `const` */
                bool lit = vr[0] == '"' || isdigit((unsigned char)vr[0]) ||
                           (vr[0] == '-' && isdigit((unsigned char)vr[1]));
                for (const char *c = vr; lit && *c && vr[0] != '"'; c++)
                    if (!isdigit((unsigned char)*c) && *c != '.' && *c != '-' && *c != 'e') lit = false;
                bool keepConst = tIs(save, "const") && ptr == 0 && !arr && lit;
                bfmt(o, "%s %s: %s = %s;", keepConst ? "const" : "let", name, tn, vr);
            }
        } else if (t.k == TARR) {
            if (t.ek == TREC || !dim[0]) bfmt(o, "let %s: %s = [];", name, tn);
            else {
                CT e = mk(t.ek);
                bfmt(o, "let %s: %s = [%s; %s];", name, tn, zeroOf(e), dim);
            }
        } else if (t.k == TT && arr && at(";") && tIs(g_pos + 1, "strcpy") && tIs(g_pos + 2, "(") &&
                   g_tk[g_pos + 3].k == C_K_ID && (int)strlen(name) == g_tk[g_pos + 3].n &&
                   !strncmp(name, g_tk[g_pos + 3].s, strlen(name)) && tIs(g_pos + 4, ",")) {
            /* `char buf[64]; strcpy(buf, s);` */
            g_pos += 5;
            char v[600];
            CT vt;
            if (!xE(v, sizeof(v), &vt) || !eat(")") || vt.k != TT) return false;
            bfmt(o, "let %s: Text = %s;", name, v);
        } else if (t.k == TT && ptr == 1 && !arr && (at(";") || at(",")) &&
                   hasText(g_src, g_src + strlen(g_src), "strto")) {
            /* `char *end;` for strtol: nothing in Aether; `char *comma;`, a
             * Text (round 1404) */
            char amp[48];
            snprintf(amp, sizeof(amp), "&%s", name);
            if (!hasText(g_src, g_src + strlen(g_src), amp)) bfmt(o, "let %s: Text = \"\";", name);
        } else if (t.k == TREC && ptr == 0 && !arr && (at(";") || at(","))) {
            /* `Runner r;`: a new record (a model tester's C series, walked ahead of round 1450) */
            bfmt(o, "let %s: %s = new %s { };", name, tn, tn);
        } else {
            const char *z = zeroOf(t);
            if (!z) return false;
            bfmt(o, "let %s: %s = %s;", name, tn, z);
        }
        varSet(name, (int)strlen(name), t);
        if (eat(";")) return true;
        if (!eat(",")) return false;
    }
}

/* the `if` that checks a strtol: `if (*end != '\0' || end == qs) { ... }` */
static bool endCheck(const char *ok, CBuf *o) {
    int p = g_pos;
    if (!tIs(p, "if") || !tIs(p + 1, "(")) return false;
    int depth = 0, q = p + 1;
    bool mentionsEnd = false;
    for (; q < g_ntk; q++) {
        if (tIs(q, "(")) depth++;
        else if (tIs(q, ")") && --depth == 0) break;
        else if (tIs(q, "'\\0'") || tIs(q, "end") || tIs(q, "endp") || tIs(q, "ep")) mentionsEnd = true;
    }
    if (!mentionsEnd || q >= g_ntk) return false;
    /* the terms of its `||`: those about the end are `!ok`, the others read
     * as they are (`*name == '\0' || *end != '\0'`, a model tester's C
     * series, round 1402) */
    char cond[900];
    CBuf cb;
    binit(&cb, cond, sizeof(cond));
    bool endDone = false;
    int ts = p + 2, d = 0, saveN = g_ntk;
    for (int k = p + 2; k <= q; k++) {
        if (k < q) {
            if (tIs(k, "(")) d++;
            else if (tIs(k, ")")) d--;
            if (d != 0 || !tIs(k, "||")) continue;
        }
        bool aboutEnd = false;
        for (int m = ts; m < k; m++)
            if (tIs(m, "end") || tIs(m, "endp") || tIs(m, "ep") || (g_endName[0] && tIs(m, g_endName)))
                aboutEnd = true;
        if (aboutEnd) {
            if (!endDone) bfmt(&cb, "%s!%s", cb.u ? " || " : "", ok);
            endDone = true;
        } else {
            char tt[700];
            g_ntk = k;
            g_pos = ts;
            bool tOk = ts < k && xCond(tt, sizeof(tt)) && g_pos == k;
            g_ntk = saveN;
            if (!tOk) {
                g_pos = p;
                return false;
            }
            bfmt(&cb, "%s%s", cb.u ? " || " : "", tt);
        }
        ts = k + 1;
    }
    if (!endDone || !cb.ok) {
        g_pos = p;
        return false;
    }
    g_pos = q + 1;
    bfmt(o, " if %s { ", cond);
    bool open = false;
    if (!xBody(o, &open) || open) return false;
    bput(o, " }");
    return true;
}

static bool sameTok(int i, int j) {
    return i < g_ntk && j < g_ntk && g_tk[i].n == g_tk[j].n && !strncmp(g_tk[i].s, g_tk[j].s, (size_t)g_tk[i].n);
}

/* `for (char *p = s; *p; p++) *p = tolower((unsigned char)*p);`, after the
 * `(`: the text in lower case */
static bool xCaseLoop(CBuf *o) {
    int p = g_pos;
    if (!(tIs(p, "char") && tIs(p + 1, "*") && g_tk[p + 2].k == C_K_ID && tIs(p + 3, "=") && g_tk[p + 4].k == C_K_ID &&
          tIs(p + 5, ";") && tIs(p + 6, "*") && sameTok(p + 7, p + 2) && tIs(p + 8, ";") && sameTok(p + 9, p + 2) &&
          tIs(p + 10, "++") && tIs(p + 11, ")")))
        return false;
    int q = p + 12;
    bool brace = tIs(q, "{");
    if (brace) q++;
    if (!(tIs(q, "*") && sameTok(q + 1, p + 2) && tIs(q + 2, "=") && (tIs(q + 3, "tolower") || tIs(q + 3, "toupper")) &&
          tIs(q + 4, "(")))
        return false;
    bool up = tIs(q + 3, "toupper");
    q += 5;
    if (tIs(q, "(") && tIs(q + 1, "unsigned") && tIs(q + 2, "char") && tIs(q + 3, ")")) q += 4;
    if (!(tIs(q, "*") && sameTok(q + 1, p + 2) && tIs(q + 2, ")") && tIs(q + 3, ";"))) return false;
    q += 4;
    if (brace) {
        if (!tIs(q, "}")) return false;
        q++;
    }
    char s[40];
    tokText(p + 4, s, sizeof(s));
    if (varGet(s, (int)strlen(s)).k != TT) return false;
    g_pos = q;
    bfmt(o, "%s = %s(%s);", s, up ? "upper" : "lower", s);
    return true;
}

/* a condition's opposite: a single comparison turned round, or `!(...)` */
static void negCond(const char *c, char *out, size_t n) {
    static const char *const ops[][2] = {{" < ", " >= "}, {" <= ", " > "}, {" > ", " <= "},
                                   {" >= ", " < "}, {" == ", " != "}, {" != ", " == "}};
    int hits = 0, which = -1;
    const char *where = NULL;
    for (int i = 0; i < 6; i++)
        for (const char *h = strstr(c, ops[i][0]); h; h = strstr(h + 1, ops[i][0])) {
            hits++;
            which = i;
            where = h;
        }
    if (hits == 1 && !strstr(c, "&&") && !strstr(c, "||") && !strchr(c, '"') && !strchr(c, '('))
        snprintf(out, n, "%.*s%s%s", (int)(where - c), c, ops[which][1], where + strlen(ops[which][0]));
    else
        snprintf(out, n, "!(%s)", c);
}

/* `for (char *tok = strtok(buf, ";"); tok && nf < 3; tok = strtok(NULL, ";"))`,
 * after the `(`: a loop over `split`, past the empty pieces strtok skips */
static bool xStrtokFor(CBuf *o, bool *open) {
    int p = g_pos;
    if (!(tIs(p, "char") && tIs(p + 1, "*") && g_tk[p + 2].k == C_K_ID && tIs(p + 3, "=") && tIs(p + 4, "strtok") &&
          tIs(p + 5, "(")))
        return false;
    char tok[40];
    tokText(p + 2, tok, sizeof(tok));
    g_pos = p + 6;
    char src[400], sep[12], cond[700] = "";
    CT st;
    if (!xE(src, sizeof(src), &st) || st.k != TT || !eat(",") || !atK(C_K_STR) || g_tk[g_pos].n != 3) goto no;
    tokText(g_pos, sep, sizeof(sep));
    g_pos++;
    if (!eat(")") || !eat(";") || !sameTok(g_pos, p + 2)) goto no;
    g_pos++;
    if (tIs(g_pos, "!=") && tIs(g_pos + 1, "NULL")) g_pos += 2;
    if (eat("&&") && !xCond(cond, sizeof(cond))) goto no;
    if (!eat(";")) goto no;
    if (!(sameTok(g_pos, p + 2) && tIs(g_pos + 1, "=") && tIs(g_pos + 2, "strtok") && tIs(g_pos + 3, "(") &&
          tIs(g_pos + 4, "NULL") && tIs(g_pos + 5, ",") && g_tk[g_pos + 6].k == C_K_STR && tIs(g_pos + 7, ")") &&
          tIs(g_pos + 8, ")")))
        goto no;
    g_pos += 9;
    varSet(tok, (int)strlen(tok), mk(TT));
    bfmt(o, "loop %s in split(%s, %s) { if %s == \"\" { continue; }", tok, src, sep, tok);
    if (cond[0]) {
        char nc[720];
        negCond(cond, nc, sizeof(nc));
        bfmt(o, " if %s { break; }", nc);
    }
    {
        CBuf body;
        char bb[3000];
        binit(&body, bb, sizeof(bb));
        if (!xBody(&body, open) || !body.ok) goto no;
        if (!*open) bfmt(o, " %s }", bb);
    }
    return true;
no:
    g_pos = p;
    return false;
}

/* `sscanf(log[i], "%d:%d %15s", &h, &m, lv)` at `at`: the words of the text, each piece parsed in turn, and the count
 * of those read, as statements before the `if` that tests it. A format is words apart by spaces, and a word one
 * conversion or several joined by one character: `%d:%d`. */
static bool scanPrelude(int at, CBuf *pre) {
    int sp = g_pos;
    char src[400], fmt[120], an[8][40];
    CT st, ak[8];
    int na = 0;
    g_pos = at + 2;
    if (!xE(src, sizeof(src), &st) || st.k != TT || !eat(",") || !atK(C_K_STR)) goto no;
    tokText(g_pos, fmt, sizeof(fmt));
    g_pos++;
    while (eat(",")) {
        bool amp = eat("&");
        if (na == 8 || !atK(C_K_ID)) goto no;
        tokText(g_pos, an[na], sizeof(an[na]));
        ak[na] = varGet(g_tk[g_pos].s, g_tk[g_pos].n);
        if (amp ? !(ak[na].k == TI || ak[na].k == TR) : ak[na].k != TT) goto no;
        g_pos++;
        na++;
    }
    if (!eat(")")) goto no;
    g_scanEnd = g_pos - 1;
    {
        char conv[8], sep[8] = {0};
        int word[8], pos[8], per[8] = {0}, nc = 0, w = 0;
        size_t fl = strlen(fmt);
        if (fl < 2 || fmt[0] != '"' || fmt[fl - 1] != '"') goto no;
        for (const char *c = fmt + 1, *fe = fmt + fl - 1; c < fe;) {
            if (*c == ' ') {
                while (c < fe && *c == ' ') c++;
                if (per[w]) {
                    if (++w == 8) goto no;
                }
                continue;
            }
            if (*c != '%') {
                /* a separator: after a conversion, before another, one kind in a word */
                if (!per[w] || (sep[w] && sep[w] != *c) || *c == '\\' || c + 1 >= fe || c[1] != '%') goto no;
                sep[w] = *c++;
                continue;
            }
            c++;
            while (c < fe && isdigit((unsigned char)*c)) c++;
            bool l = c < fe && *c == 'l';
            if (l) c++;
            if (c >= fe || !strchr("difges", *c) || nc == 8) goto no;
            conv[nc] = *c++;
            word[nc] = w;
            pos[nc] = per[w]++;
            nc++;
            if (c < fe && *c == '%') goto no;
        }
        if (nc != na) goto no;
        for (int i = 0; i < nc; i++) {
            bool real = strchr("fge", conv[i]) != NULL;
            if (conv[i] == 's' ? (ak[i].k != TT || per[word[i]] != 1) : real ? ak[i].k != TR : ak[i].k != TI) goto no;
        }
        char ws[48], wv[48], cn[48];
        if (!freshName("scanWords", ws, sizeof(ws)) || !freshName("scanWord", wv, sizeof(wv)) ||
            !freshName("scanned", cn, sizeof(cn)))
            goto no;
        bfmt(pre, "let %s: Text[] = []; loop %s in split(trim(%s), \" \") { if %s != \"\" { %s = %s + [%s]; } } let %s: Int = 0;",
             ws, wv, src, wv, ws, ws, wv, cn);
        int depth = 0;
        char pv[48] = "";
        for (int i = 0; i < nc; i++) {
            char piece[120];
            if (pos[i] == 0) {
                bfmt(pre, " if length(%s) > %d {", ws, word[i]);
                depth++;
                if (per[word[i]] > 1) {
                    char pb[48];
                    snprintf(pb, sizeof(pb), "scanPart%d", word[i] + 1);
                    if (!freshName(pb, pv, sizeof(pv))) goto no;
                    bfmt(pre, " let %s: Text[] = split(%s[%d], \"%c\");", pv, ws, word[i], sep[word[i]]);
                }
            } else {
                bfmt(pre, " if length(%s) > %d {", pv, pos[i]);
                depth++;
            }
            if (per[word[i]] > 1) snprintf(piece, sizeof(piece), "%s[%d]", pv, pos[i]);
            else snprintf(piece, sizeof(piece), "%s[%d]", ws, word[i]);
            if (conv[i] == 's') {
                bfmt(pre, " %s = %s; %s = %d;", an[i], piece, cn, i + 1);
                continue;
            }
            char rb[48], rn[48], ob[48], on[48];
            snprintf(rb, sizeof(rb), "%sRead", an[i]);
            snprintf(ob, sizeof(ob), "%sOk", an[i]);
            if (!freshName(rb, rn, sizeof(rn)) || !freshName(ob, on, sizeof(on))) goto no;
            bfmt(pre, " let (%s, %s) = %s(%s); if %s { %s = %s; %s = %d;", rn, on,
                 strchr("fge", conv[i]) ? "try_parse_real" : "try_parse_int", piece, on, an[i], rn, cn, i + 1);
            depth++;
        }
        while (depth--) bput(pre, " }");
        snprintf(g_scanN, sizeof(g_scanN), "%s", cn);
    }
    g_scanAt = at;
    g_pos = sp;
    return pre->ok;
no:
    g_scanAt = g_scanEnd = -1;
    g_pos = sp;
    return false;
}

static bool xStmt(CBuf *o, bool *open) {
    *open = false;
    if (pscalStackLow()) return false;
    if (atEnd()) return false;
    if (eat(";")) return true;
    if (at("{")) return false;
    /* `*colon = '\0';` cuts the text at a place in it: the text after it kept, the text before it the text (a model
     * tester's C series, walked ahead of round 1450) */
    if (at("*") && g_tk[g_pos + 1].k == C_K_ID && tIs(g_pos + 2, "=") && tIs(g_pos + 3, "'\\0'") && tIs(g_pos + 4, ";")) {
        CT pt = varGet(g_tk[g_pos + 1].s, g_tk[g_pos + 1].n);
        if (pt.k == TPOS && !pt.rest[0]) {
            char nm[40], rb[44], rn[48];
            tokText(g_pos + 1, nm, sizeof(nm));
            snprintf(rb, sizeof(rb), "%sRest", nm);
            if (!freshName(rb, rn, sizeof(rn))) return false;
            bfmt(o, "let %s: Text = %s[%s + 1..]; %s = %s[0..%s];", rn, pt.arr, nm, pt.arr, pt.arr, nm);
            snprintf(pt.rest, sizeof(pt.rest), "%s", rn);
            varSet(nm, (int)strlen(nm), pt);
            varSet(rn, (int)strlen(rn), mk(TT));
            g_pos += 5;
            return true;
        }
    }
    /* a line that starts with `else`, or `} else if`: the `if` before it was
     * told on its own line, and Aether takes the `else` on the next (round
     * 1404) */
    if (at("}") && tIs(g_pos + 1, "else") && tIs(g_pos + 2, "if")) {
        g_pos++;
        bput(o, "} ");
    }
    if (eat("else")) {
        if (at("if")) {
            bput(o, "else ");
            return xStmt(o, open);
        }
        CBuf body;
        char bb[3000];
        binit(&body, bb, sizeof(bb));
        if (!xBody(&body, open) || !body.ok) return false;
        if (*open) {
            bput(o, "else {");
            return true;
        }
        bfmt(o, "else { %s }", bb);
        return true;
    }
    if (eat("if")) {
        char c[700], pb[2400];
        CBuf pre;
        binit(&pre, pb, sizeof(pb));
        if (at("(")) {
            /* `if (sscanf(...) != 3 || ...)`: the scan first */
            for (int q = g_pos + 1, d = 0; q < g_ntk && d >= 0; q++) {
                if (tIs(q, "(")) d++;
                else if (tIs(q, ")")) d--;
                else if (tIs(q, "sscanf") && tIs(q + 1, "(")) {
                    if (!scanPrelude(q, &pre)) return false;
                    break;
                }
            }
        }
        bool ok = eat("(") && xCond(c, sizeof(c)) && eat(")");
        g_scanAt = g_scanEnd = -1;
        if (!ok) return false;
        if (pre.u) bfmt(o, "%s ", pb);
        bfmt(o, "if %s {", c);
        CBuf body;
        char bb[3000];
        binit(&body, bb, sizeof(bb));
        if (!xBody(&body, open) || !body.ok) return false;
        if (*open) return true;
        bfmt(o, " %s }", bb);
        if (eat("else")) {
            if (at("if")) {
                bput(o, " else ");
                return xStmt(o, open);
            }
            binit(&body, bb, sizeof(bb));
            if (!xBody(&body, open) || !body.ok) return false;
            if (*open) {
                bput(o, " else {");
                return true;
            }
            bfmt(o, " else { %s }", bb);
        }
        return true;
    }
    if (eat("for")) {
        if (!eat("(")) return false;
        if (xCaseLoop(o) || xStrtokFor(o, open)) return true;
        bool decl = false;
        while (intWord(g_pos)) {
            g_pos++;
            decl = true;
        }
        if (!atK(C_K_ID)) return false;
        char v[40];
        tokText(g_pos, v, sizeof(v));
        g_pos++;
        if (!decl && varGet(v, (int)strlen(v)).k != TU) return false;
        char a[300], b[300];
        CT at2, bt;
        if (!eat("=") || !xE(a, sizeof(a), &at2) || !eat(";")) return false;
        if (!tIs(g_pos, v) && !(g_tk[g_pos].n == (int)strlen(v) && !strncmp(g_tk[g_pos].s, v, strlen(v))))
            return false;
        g_pos++;
        bool le = at("<=");
        if (!eat("<") && !eat("<=") && !eat("!=")) return false;
        if (!xE(b, sizeof(b), &bt) || !eat(";")) return false;
        bool step = false;
        if (g_tk[g_pos].n == (int)strlen(v) && !strncmp(g_tk[g_pos].s, v, strlen(v))) {
            g_pos++;
            if (eat("++")) step = true;
            else if (eat("+=") && eat("1")) step = true;
        } else if (eat("++") && g_tk[g_pos].n == (int)strlen(v) && !strncmp(g_tk[g_pos].s, v, strlen(v))) {
            g_pos++;
            step = true;
        }
        if (!step || !eat(")")) return false;
        varSet(v, (int)strlen(v), mk(TI));
        bfmt(o, "loop %s in %s..%s%s {", v, a, b, le ? " + 1" : "");
        CBuf body;
        char bb[3000];
        binit(&body, bb, sizeof(bb));
        if (!xBody(&body, open) || !body.ok) return false;
        if (!*open) bfmt(o, " %s }", bb);
        return true;
    }
    if (eat("while")) {
        char c[700];
        if (!eat("(") || !xCond(c, sizeof(c)) || !eat(")")) return false;
        bfmt(o, "loop %s {", c);
        CBuf body;
        char bb[3000];
        binit(&body, bb, sizeof(bb));
        if (!xBody(&body, open) || !body.ok) return false;
        if (!*open) bfmt(o, " %s }", bb);
        return true;
    }
    if (eat("return")) {
        if (eat(";")) {
            bput(o, "ret;");
            return true;
        }
        char v[700];
        CT vt;
        if (!xE(v, sizeof(v), &vt) || vt.k == TCMP || !eat(";")) return false;
        bfmt(o, "ret %s;", v);
        return true;
    }
    if (eat("continue") || eat("break")) {
        bfmt(o, "%s;", tIs(g_pos - 1, "continue") ? "continue" : "break");
        return eat(";");
    }
    if (at("else") || at("do") || at("switch") || at("goto")) return false;
    {
        int save = g_pos;
        CT base;
        if (cBase(&base)) {
            g_pos = save;
            return xDecl(o);
        }
        g_pos = save;
    }
    if (eat("++") || eat("--")) {
        bool inc = tIs(g_pos - 1, "++");
        char lv[700];
        CT lt;
        if (!xPostfix(lv, sizeof(lv), &lt) || !eat(";")) return false;
        bfmt(o, "%s = %s %s 1;", lv, lv, inc ? "+" : "-");
        return true;
    }
    if (atK(C_K_ID) && tIs(g_pos + 1, "(")) {
        char fname[40];
        tokText(g_pos, fname, sizeof(fname));
        if (!strcmp(fname, "printf") || !strcmp(fname, "puts")) {
            g_pos++;
            return xPrintf(o, fname[0] == 'p' && fname[1] == 'u') && eat(";");
        }
        if (!strcmp(fname, "snprintf") || !strcmp(fname, "sprintf")) {
            /* `snprintf(last[k], sizeof(last[k]), "%02d:%02d", h, m);` is `last[k] = format("%02d:%02d", h, m);` (a
             * model tester's C series, walked ahead of round 1452) */
            g_pos += 2;
            char d[400];
            CT dt;
            if (!xE(d, sizeof(d), &dt) || dt.k != TT || !eat(",")) return false;
            if (fname[0] == 's' && fname[1] == 'n') {
                /* its size: Aether's texts have none */
                int dd = 0;
                for (; !atEnd() && !(dd == 0 && at(",")); g_pos++) {
                    if (at("(")) dd++;
                    else if (at(")") && dd-- == 0) return false;
                }
                if (!eat(",")) return false;
            }
            char args[12][400];
            CT types[12];
            int na = 0;
            for (;;) {
                if (na == 12 || !xE(args[na], sizeof(args[na]), &types[na])) return false;
                na++;
                if (eat(")")) break;
                if (!eat(",")) return false;
            }
            if (na == 2 && !strcmp(args[0], "\"%s\"") && types[1].k == TT) {
                /* `snprintf(it->sku, sizeof(it->sku), "%s", sku);`: the text itself */
                if (!eat(";")) return false;
                bfmt(o, "%s = %s;", d, args[1]);
                return true;
            }
            char out[1400];
            CBuf ob;
            binit(&ob, out, sizeof(out));
            if (!fmtArgs(args, types, na, &ob) || !eat(";")) return false;
            bfmt(o, "%s = format(%s);", d, out);
            return true;
        }
        if (!strcmp(fname, "free")) {
            int d = 0;
            for (g_pos++; !atEnd(); g_pos++) {
                if (at("(")) d++;
                else if (at(")") && --d == 0) break;
            }
            g_pos++;
            return eat(";");
        }
        /* `snprintf(it->sku, sizeof(it->sku), "%s", sku);`, `sprintf(d, "%s", s)`,
         * `strncpy(d, s, n)`: a copy (round 1404) */
        if (!strcmp(fname, "snprintf") || !strcmp(fname, "sprintf") || !strcmp(fname, "strncpy")) {
            bool sn = fname[1] == 'n', nc = fname[3] == 'n';
            g_pos += 2;
            char d[400], s[400];
            CT dt, st;
            if (!xE(d, sizeof(d), &dt) || dt.k != TT || !eat(",")) return false;
            if (sn) {
                /* the size, to the next `,` */
                int dd = 0;
                for (; !atEnd(); g_pos++) {
                    if (at("(")) dd++;
                    else if (at(")")) dd--;
                    else if (dd == 0 && at(",")) break;
                }
                if (!eat(",")) return false;
            }
            if (!nc) {
                if (!tIs(g_pos, "\"%s\"")) return false;
                g_pos++;
                if (!eat(",")) return false;
            }
            if (!xE(s, sizeof(s), &st) || st.k != TT) return false;
            if (nc) {
                if (!eat(",")) return false;
                int dd = 0;
                for (; !atEnd(); g_pos++) {
                    if (at("(")) dd++;
                    else if (at(")")) {
                        if (dd == 0) break;
                        dd--;
                    }
                }
            }
            if (!eat(")") || !eat(";")) return false;
            bfmt(o, "%s = %s;", d, s);
            return true;
        }
        if (!strcmp(fname, "strcpy") || !strcmp(fname, "strcat")) {
            g_pos += 2;
            char d[400], s[400];
            CT dt, st;
            if (!xE(d, sizeof(d), &dt) || !eat(",") || !xE(s, sizeof(s), &st) || !eat(")") || !eat(";"))
                return false;
            if (fname[3] == 'c' && fname[4] == 'a') bfmt(o, "%s = %s + %s;", d, d, s);
            else bfmt(o, "%s = %s;", d, s);
            return true;
        }
        if (!strcmp(fname, "qsort")) {
            g_pos += 2;
            if (!atK(C_K_ID)) return false;
            char arr[40];
            tokText(g_pos, arr, sizeof(arr));
            g_pos++;
            /* the count and the size: skipped to the comparator */
            int d = 0;
            int lastId = -1;
            for (; !atEnd(); g_pos++) {
                if (at("(")) d++;
                else if (at(")")) {
                    if (d == 0) break;
                    d--;
                } else if (d == 0 && atK(C_K_ID)) lastId = g_pos;
            }
            if (!eat(")") || !eat(";") || lastId < 0) return false;
            CFn *f = fnFind(g_tk[lastId].s, g_tk[lastId].n);
            if (!f || f->kind != FN_CMP || f->nkey < 1) return false;
            bool comp = false;
            for (int k = 0; k < f->nkey; k++) comp |= f->comp[k];
            if (comp) {
                /* a key it works out: the records with their keys, sorted, then the records in that order:
                 * `type RunnerKey { average: Real; name: Text; runner: Runner; } ...` (a model tester's C series,
                 * walked ahead of round 1450) */
                if (f->rec < 0 || f->rec >= g_nst || !f->side[0]) return false;
                const char *rn = g_st[f->rec].name;
                char kty[48], ks[48], kv[48], low[32], tb[48], e[700];
                snprintf(kty, sizeof(kty), "%sKey", rn);
                snprintf(ks, sizeof(ks), "%sKeys", arr);
                snprintf(kv, sizeof(kv), "%sKey", arr);
                snprintf(low, sizeof(low), "%c%s", tolower((unsigned char)rn[0]), rn + 1);
                bfmt(o, "type %s {", kty);
                for (int k = 0; k < f->nkey; k++) {
                    CT kt = f->cT[k];
                    if (!f->comp[k]) {
                        int j = 0;
                        while (j < g_st[f->rec].nf && strcmp(g_st[f->rec].f[j], f->key[k])) j++;
                        if (j == g_st[f->rec].nf) return false;
                        kt = g_st[f->rec].ft[j];
                    }
                    const char *tn = typeName(kt, tb, sizeof(tb));
                    if (!tn || !strcmp(f->key[k], low)) return false;
                    bfmt(o, " %s: %s;", f->key[k], tn);
                }
                bfmt(o, " %s: %s; } let %s: %s[] = []; loop %s in %s { %s = %s + [new %s {", low, rn, ks, kty, f->side, arr,
                     ks, ks, kty);
                for (int k = 0; k < f->nkey; k++) {
                    if (f->comp[k]) bfmt(o, "%s %s: %s", k ? "," : "", f->key[k], f->cExpr[k]);
                    else bfmt(o, "%s %s: %s.%s", k ? "," : "", f->key[k], f->side, f->key[k]);
                }
                snprintf(e, sizeof(e), "%s", ks);
                for (int k = f->nkey - 1; k >= 0; k--) {
                    char ne[740];
                    snprintf(ne, sizeof(ne), "%s(%s, \"%s\")", f->desc[k] ? "sorted_by_desc" : "sorted_by", e, f->key[k]);
                    snprintf(e, sizeof(e), "%s", ne);
                }
                bfmt(o, ", %s: %s }]; } %s = []; loop %s in %s { %s = %s + [%s.%s]; }", low, f->side, arr, kv, e, arr, arr, kv,
                     low);
                return true;
            }
            char e[400];
            snprintf(e, sizeof(e), "%s", arr);
            for (int k = f->nkey - 1; k >= 0; k--) {
                char ne[440];
                snprintf(ne, sizeof(ne), "%s(%s, \"%s\")", f->desc[k] ? "sorted_by_desc" : "sorted_by", e,
                         f->key[k]);
                snprintf(e, sizeof(e), "%s", ne);
            }
            bfmt(o, "%s = %s;", arr, e);
            return true;
        }
        CFn *f = fnFind(g_tk[g_pos].s, g_tk[g_pos].n);
        if (f && f->kind == FN_TRIM && f->inPlace && g_tk[g_pos + 2].k == C_K_ID && tIs(g_pos + 3, ")") &&
            tIs(g_pos + 4, ";")) {
            /* `trim(buf);` */
            bfmt(o, "%.*s = trim(%.*s);", g_tk[g_pos + 2].n, g_tk[g_pos + 2].s, g_tk[g_pos + 2].n, g_tk[g_pos + 2].s);
            g_pos += 5;
            return true;
        }
        if (f && f->kind == FN_PLAIN) {
            char v[700];
            CT vt;
            if (!xE(v, sizeof(v), &vt) || !eat(";")) return false;
            bfmt(o, "%s;", v);
            return true;
        }
        return false;
    }
    /* `fields[nf++] = tok;` */
    if (atK(C_K_ID) && tIs(g_pos + 1, "[") && g_tk[g_pos + 2].k == C_K_ID && tIs(g_pos + 3, "++") && tIs(g_pos + 4, "]") &&
        tIs(g_pos + 5, "=")) {
        char an[40], in[40];
        tokText(g_pos, an, sizeof(an));
        tokText(g_pos + 2, in, sizeof(in));
        CT at2 = varGet(an, (int)strlen(an));
        if (at2.k != TARR || varGet(in, (int)strlen(in)).k != TI) return false;
        g_pos += 6;
        char v[700];
        CT vt;
        if (!xE(v, sizeof(v), &vt) || !eat(";") || vt.k == TCMP || vt.k == TNULL) return false;
        if (at2.ek == TREC) bfmt(o, "%s = %s + [%s]; %s = %s + 1;", an, an, v, in, in);
        else bfmt(o, "%s[%s] = %s; %s = %s + 1;", an, in, v, in, in);
        return true;
    }
    char lv[700];
    CT lt;
    g_stmtLv = true; /* `x++;`: the `++` is the statement's, not the operand's */
    bool lvOk = xPostfix(lv, sizeof(lv), &lt);
    g_stmtLv = false;
    if (!lvOk) return false;
    return xAssign(o, lv, lt);
}

/* ---- the program's records, functions and names ---- */

/* `struct T { char name[16]; double sum; };` or `typedef struct { ... } T;`
 * at g_pos */
static bool cStruct(CSt *st, bool learnOnly) {
    (void)learnOnly;
    bool td = eat("typedef");
    if (!eat("struct")) return false;
    char name[32] = "";
    if (atK(C_K_ID)) {
        tokText(g_pos, name, sizeof(name));
        g_pos++;
    }
    if (!eat("{")) return false;
    memset(st, 0, sizeof(*st));
    while (!at("}")) {
        if (atEnd() || st->nf == 12) return false;
        CT base;
        if (!cBase(&base)) return false;
        for (;;) {
            int ptr = 0;
            while (eat("*")) ptr++;
            if (!atK(C_K_ID) || st->nf == 12) return false;
            tokText(g_pos, st->f[st->nf], sizeof(st->f[st->nf]));
            g_pos++;
            bool arr = false;
            if (eat("[")) {
                arr = true;
                while (!at("]") && !atEnd()) g_pos++;
                if (!eat("]")) return false;
            }
            CT t;
            if (!declType(base, ptr, arr, &t)) return false;
            st->ft[st->nf++] = t;
            if (eat(";")) break;
            if (!eat(",")) return false;
        }
    }
    g_pos++;
    if (td) {
        if (!atK(C_K_ID)) return false;
        tokText(g_pos, name, sizeof(name));
        g_pos++;
    }
    if (!eat(";") || !name[0]) return false;
    snprintf(st->name, sizeof(st->name), "%s", name);
    return st->nf > 0;
}

/* an Aether `type T { a: Int; b: Text; }` line */
static void learnAetherType(const char *a, const char *b) {
    if (!startsWord(a, b, "type") || g_nst == 16) return;
    const char *n0 = a + 4;
    while (n0 < b && *n0 == ' ') n0++;
    const char *n1 = n0;
    while (n1 < b && wordCh(*n1)) n1++;
    const char *c = n1;
    while (c < b && *c == ' ') c++;
    if (n1 == n0 || c >= b || *c != '{' || stFind(n0, (int)(n1 - n0)) >= 0) return;
    CSt *st = &g_st[g_nst];
    memset(st, 0, sizeof(*st));
    snprintf(st->name, sizeof(st->name), "%.*s", (int)(n1 - n0), n0);
    c++;
    while (c < b && st->nf < 12) {
        while (c < b && (*c == ' ' || *c == ';')) c++;
        if (c >= b || *c == '}') break;
        const char *f0 = c;
        while (c < b && wordCh(*c)) c++;
        const char *f1 = c;
        while (c < b && *c == ' ') c++;
        if (f1 == f0 || c >= b || *c != ':') return;
        c++;
        const char *t0 = c;
        while (c < b && *c != ';' && *c != '=' && *c != '}') c++;
        snprintf(st->f[st->nf], sizeof(st->f[st->nf]), "%.*s", (int)(f1 - f0), f0);
        st->ft[st->nf++] = aetherType(t0, c);
        while (c < b && *c != ';' && *c != '}') c++;
    }
    if (st->nf) g_nst++;
}

/* Aether `let` names in a line: `let n: Int = ...;`, `let (q, qOk) =
 * try_parse_int(s);`, `let t: Int = find(totals, r);`, and `loop i in` */
static void learnAetherNames(const char *a, const char *b) {
    for (const char *c = a; c + 4 < b; c++) {
        if ((c != a && wordCh(c[-1])) || !(startsWord(c, b, "let") || startsWord(c, b, "loop"))) continue;
        bool isLoop = c[1] == 'o';
        const char *n0 = c + (isLoop ? 4 : 3);
        while (n0 < b && *n0 == ' ') n0++;
        if (!isLoop && n0 < b && *n0 == '(') {
            const char *x = n0 + 1, *y = x;
            while (y < b && wordCh(*y)) y++;
            const char *z = y;
            while (z < b && (*z == ',' || *z == ' ')) z++;
            const char *w = z;
            while (w < b && wordCh(*w)) w++;
            const char *e = w;
            while (e < b && (*e == ')' || *e == ' ' || *e == '=')) e++;
            bool real = startsWith(e, b, "try_parse_real");
            if (startsWith(e, b, "try_parse_int") || real) {
                varSet(x, (int)(y - x), mk(real ? TR : TI));
                varSet(z, (int)(w - z), mk(TB));
            }
            continue;
        }
        const char *n1 = n0;
        while (n1 < b && wordCh(*n1)) n1++;
        if (n1 == n0) continue;
        if (isLoop) {
            const char *i = n1;
            while (i < b && *i == ' ') i++;
            if (startsWord(i, b, "in")) varSet(n0, (int)(n1 - n0), mk(TI));
            continue;
        }
        const char *t0 = n1;
        while (t0 < b && *t0 == ' ') t0++;
        if (t0 >= b || *t0 != ':') continue;
        t0++;
        const char *t1 = t0;
        while (t1 < b && *t1 != '=' && *t1 != ';') t1++;
        CT t = aetherType(t0, t1);
        /* `let t: Int = find(totals, r);`: an index into `totals` */
        if (t.k == TI && t1 < b && *t1 == '=') {
            const char *f0 = t1 + 1;
            while (f0 < b && *f0 == ' ') f0++;
            const char *f1 = f0;
            while (f1 < b && wordCh(*f1)) f1++;
            CFn *f = fnFind(f0, (int)(f1 - f0));
            if (f && f->kind == FN_FIND && f1 < b && *f1 == '(') {
                const char *a0 = f1 + 1, *a1 = a0;
                while (a1 < b && wordCh(*a1)) a1++;
                CT it = mk(TIDX);
                it.rec = f->rec;
                snprintf(it.arr, sizeof(it.arr), "%.*s", (int)(a1 - a0), a0);
                t = it;
            }
        }
        varSet(n0, (int)(n1 - n0), t);
    }
}

/* an Aether `fn name(a: T[], k: Text) -> Int {` and, for a find helper, its
 * body's `a[i].field == k` and `ret -1;` */
static void learnAetherFn(int s, const char *a, const char *b) {
    if (!startsWord(a, b, "fn") || g_nfn == 32) return;
    const char *n0 = a + 2;
    while (n0 < b && *n0 == ' ') n0++;
    const char *n1 = n0;
    while (n1 < b && wordCh(*n1)) n1++;
    if (n1 == n0 || n1 >= b || *n1 != '(' || fnFind(n0, (int)(n1 - n0))) return;
    CFn *f = &g_fns[g_nfn];
    memset(f, 0, sizeof(*f));
    snprintf(f->name, sizeof(f->name), "%.*s", (int)(n1 - n0), n0);
    f->rec = -1;
    const char *p = n1 + 1, *pe = p;
    while (pe < b && *pe != ')') pe++;
    /* the parameters: names and types */
    int np = 0;
    CT pt[6];
    char pn[6][32];
    for (const char *c = p; c < pe && np < 6;) {
        while (c < pe && (*c == ' ' || *c == ',')) c++;
        const char *x = c;
        while (c < pe && wordCh(*c)) c++;
        const char *y = c;
        while (c < pe && (*c == ' ' || *c == ':')) c++;
        const char *t0 = c;
        while (c < pe && *c != ',') c++;
        if (y == x) break;
        snprintf(pn[np], sizeof(pn[np]), "%.*s", (int)(y - x), x);
        pt[np] = aetherType(t0, c);
        varSet(x, (int)(y - x), pt[np]);
        np++;
    }
    const char *r = pe;
    while (r < b && *r != '>') r++;
    const char *r1 = r < b ? r + 1 : b;
    while (r1 < b && *r1 != '{') r1++;
    f->ret = r < b ? aetherType(r + 1, r1) : mk(TU);
    f->kind = FN_PLAIN;
    f->from = s;
    f->to = g_close[s] ? g_close[s] : g_ue[s];
    /* a find helper: `(a: T[], k: Text) -> Int` that returns -1 */
    if (np == 2 && pt[0].k == TARR && pt[0].ek == TREC && pt[1].k == TT && f->ret.k == TI) {
        bool minus = false;
        char want[48];
        snprintf(want, sizeof(want), "%s[i].", pn[0]);
        for (int l = s; l <= f->to; l++) {
            const char *x, *y;
            lineCode(l, &x, &y);
            if (hasText(x, y, "ret -1")) minus = true;
            for (const char *c = x; c < y; c++) {
                const char *dot = NULL;
                if (*c == '[' && c > x) {
                    const char *q = c;
                    while (q < y && *q != ']') q++;
                    if (q + 1 < y && q[1] == '.') dot = q + 2;
                }
                if (!dot) continue;
                const char *e = dot;
                while (e < y && wordCh(*e)) e++;
                const char *z = e;
                while (z < y && *z == ' ') z++;
                if (startsWith(z, y, "==") && !f->keyField[0])
                    snprintf(f->keyField, sizeof(f->keyField), "%.*s", (int)(e - dot), dot);
            }
        }
        if (minus && f->keyField[0]) {
            f->kind = FN_FIND;
            f->rec = pt[0].rec;
        }
    }
    g_nfn++;
}

/* a C function's header at g_pos: `int cmp(const void *x, const void *y) {`;
 * the parameters' names in pn, their types in pt */
static bool cHeader(CT *ret, int *retPtr, char *name, size_t nn, char pn[][32], CT *pt, int *pp, int *np) {
    CT base;
    bool isVoid = false;
    int save = g_pos;
    while (eat("static") || eat("inline")) {}
    if (eat("void")) {
        isVoid = true;
        base = mk(TU);
    } else if (!cBase(&base)) {
        g_pos = save;
        return false;
    }
    int ptr = 0;
    while (eat("*")) ptr++;
    if (!atK(C_K_ID) || !tIs(g_pos + 1, "(")) {
        g_pos = save;
        return false;
    }
    tokText(g_pos, name, nn);
    g_pos += 2;
    *np = 0;
    if (eat("void") && at(")")) {}
    while (!at(")")) {
        if (atEnd() || *np == 6) return false;
        CT pb;
        bool pv = false;
        while (eat("const")) {}
        if (eat("void")) {
            pv = true;
            pb = mk(TU);
        } else if (!cBase(&pb)) {
            return false;
        }
        int pptr = 0;
        while (eat("*")) pptr++;
        while (eat("const")) {}
        if (!atK(C_K_ID)) return false;
        tokText(g_pos, pn[*np], 32);
        g_pos++;
        bool parr = false;
        if (eat("[")) {
            parr = true;
            if (!eat("]")) return false;
        }
        pp[*np] = pptr + (parr ? 1 : 0);
        if (pv) pt[*np] = mk(TU);
        else if (pb.k == TREC && pp[*np] == 1) {
            pt[*np] = mk(TARR);
            pt[*np].ek = TREC;
            pt[*np].rec = pb.rec;
        } else if (!declType(pb, pptr, parr, &pt[*np])) {
            pt[*np] = mk(TU);
        }
        (*np)++;
        if (!eat(",")) break;
    }
    if (!eat(")") || !eat("{")) return false;
    *ret = isVoid ? mk(TU) : base;
    *retPtr = isVoid ? -1 : ptr;
    return true;
}

/* a C function: its kind (a find-or-add helper, a qsort comparator) */
static void learnCFn(int s) {
    if (g_nfn == 32 || !g_close[s]) return;
    int to = g_close[s];
    if (!lexLines(s, to)) return;
    CT ret;
    int retPtr;
    char name[40], pn[6][32];
    CT pt[6];
    int pp[6], np;
    if (!cHeader(&ret, &retPtr, name, sizeof(name), pn, pt, pp, &np)) return;
    if (fnFind(name, (int)strlen(name))) return;
    CFn *f = &g_fns[g_nfn];
    memset(f, 0, sizeof(*f));
    snprintf(f->name, sizeof(f->name), "%s", name);
    f->isC = true;
    f->from = s;
    f->to = to;
    f->rec = -1;
    f->arrP = f->cntP = f->keyP = -1;
    /* a record pointer reads as the record: a record in a list is shared */
    f->ret = retPtr == 0 || (retPtr == 1 && ret.k == TREC) ? ret : mk(TU);
    f->kind = FN_PLAIN;
    int body = g_pos;
    /* find-or-add: `struct T *f(struct T *a, int *n, const char *k)` that
     * returns `&a[(*n)++]` */
    if (retPtr == 1 && ret.k == TREC && np == 3) {
        for (int i = 0; i < np; i++) {
            if (pt[i].k == TARR && pt[i].ek == TREC) f->arrP = i;
            else if (pp[i] == 1 && pt[i].k == TU) f->cntP = i;
            else if (pt[i].k == TT) f->keyP = i;
        }
        /* `int *n` reads as no type above: an int pointer */
        f->cntP = -1;
        for (int i = 0; i < np; i++)
            if (i != f->arrP && i != f->keyP) f->cntP = i;
        bool appends = false;
        for (int i = body; i + 8 < g_ntk; i++) {
            if (tIs(i, "return") && tIs(i + 1, "&") && tIs(i + 3, "[") && tIs(i + 4, "(") && tIs(i + 5, "*") &&
                tIs(i + 7, ")") && tIs(i + 8, "++"))
                appends = true;
            if (tIs(i, "strcmp") && tIs(i + 1, "(") && tIs(i + 3, "[") && tIs(i + 5, "]") && tIs(i + 6, ".") &&
                g_tk[i + 7].k == C_K_ID && !f->keyField[0])
                tokText(i + 7, f->keyField, sizeof(f->keyField));
        }
        if (appends && f->arrP >= 0 && f->keyP >= 0 && f->cntP >= 0 && f->keyField[0]) {
            f->kind = FN_FIND;
            f->rec = ret.rec;
        }
    }
    /* a comparator: `int cmp(const void *x, const void *y)` */
    if (np == 2 && pt[0].k == TU && pt[1].k == TU && pp[0] == 1 && pp[1] == 1 && retPtr == 0 && ret.k == TI) {
        int nk = 0, used = 0, nret = 0;
        bool bad = false;
        for (int i = body; i < g_ntk; i++) nret += tIs(i, "return");
        /* its sides, `const Runner *x = (const Runner *)a;`, and the values it works out from them, `double ax =
         * x->total / x->laps, ay = y->total / y->laps;` (a model tester's C series, walked ahead of round 1450) */
        char sd[2][32] = {"", ""};
        struct {
            char nm[32], ex[200];
            int side;
            CT t;
        } lv[6];
        int nlv = 0;
        for (int i = body; i + 9 < g_ntk; i++) {
            int p = tIs(i, "const") ? i + 1 : i;
            if (!(i == body || tIs(i - 1, ";") || tIs(i - 1, "{"))) continue;
            if (g_tk[p].k == C_K_ID && stFind(g_tk[p].s, g_tk[p].n) >= 0 && tIs(p + 1, "*") &&
                g_tk[p + 2].k == C_K_ID && tIs(p + 3, "=") && tIs(p + 4, "(")) {
                int q = tIs(p + 5, "const") ? p + 6 : p + 5;
                if (sameTok(q, p) && tIs(q + 1, "*") && tIs(q + 2, ")") && tIs(q + 4, ";"))
                    for (int x = 0; x < 2; x++)
                        if (tIs(q + 3, pn[x])) {
                            tokText(p + 2, sd[x], sizeof(sd[x]));
                            f->rec = stFind(g_tk[p].s, g_tk[p].n);
                        }
                continue;
            }
            if (!sd[0][0] || !sd[1][0] || !(intWord(p) || realWord(p))) continue;
            int sp = g_pos;
            g_pos = i;
            CT bt;
            bool okb = cBase(&bt);
            int q = g_pos;
            g_pos = sp;
            while (okb && nlv < 6 && g_tk[q].k == C_K_ID && tIs(q + 1, "=")) {
                int e = q + 2, d = 0;
                for (; e < g_ntk; e++) {
                    if (tIs(e, "(")) d++;
                    else if (tIs(e, ")")) d--;
                    else if (d == 0 && (tIs(e, ",") || tIs(e, ";"))) break;
                }
                int side = -1;
                for (int z = q + 2; z < e && side < 0; z++)
                    for (int x = 0; x < 2; x++)
                        if (tIs(z, sd[x]) && tIs(z + 1, "->")) side = x;
                tokText(q, lv[nlv].nm, sizeof(lv[nlv].nm));
                lv[nlv].side = side;
                lv[nlv].t = bt;
                lv[nlv].ex[0] = '\0';
                if (side == 0 && f->rec >= 0) {
                    /* in Aether's words: the side reads as the record */
                    CT rt = mk(TREC), et;
                    rt.rec = f->rec;
                    varSet(sd[0], (int)strlen(sd[0]), rt);
                    sp = g_pos;
                    g_pos = q + 2;
                    if (!xE(lv[nlv].ex, sizeof(lv[nlv].ex), &et) || g_pos != e) lv[nlv].ex[0] = '\0';
                    g_pos = sp;
                }
                nlv++;
                if (!tIs(e, ",")) break;
                q = e + 1;
            }
        }
        for (int i = body; i < g_ntk && nk < 3; i++) {
            /* `if (ax < ay) return -1;` and `if (ax > ay) return 1;` of two values it works out */
            if (tIs(i, "if") && tIs(i + 1, "(") && g_tk[i + 2].k == C_K_ID && (tIs(i + 3, "<") || tIs(i + 3, ">")) &&
                g_tk[i + 4].k == C_K_ID && tIs(i + 5, ")") && tIs(i + 6, "return")) {
                bool minus = tIs(i + 7, "-") && tIs(i + 8, "1");
                int semi = minus ? i + 9 : i + 8;
                int L = -1, R = -1;
                for (int v = 0; v < nlv; v++) {
                    if (tIs(i + 2, lv[v].nm)) L = v;
                    if (tIs(i + 4, lv[v].nm)) R = v;
                }
                if ((minus || tIs(i + 7, "1")) && tIs(semi, ";") && L >= 0 && R >= 0 && lv[L].side >= 0 &&
                    lv[R].side == 1 - lv[L].side) {
                    bool asc = (tIs(i + 3, "<") == minus) == (lv[L].side == 0);
                    int z = lv[L].side == 0 ? L : R;
                    int have = -1;
                    for (int k = 0; k < nk; k++)
                        if (f->comp[k] && !strcmp(f->cExpr[k], lv[z].ex)) have = k;
                    if (!lv[z].ex[0]) bad = true;
                    else if (have >= 0 && f->desc[have] == asc) bad = true;
                    else if (have < 0) {
                        /* named for the comparator, `byAverage` an `average`, or else for its value */
                        if (!strncmp(name, "by", 2) && isupper((unsigned char)name[2]))
                            snprintf(f->key[nk], sizeof(f->key[nk]), "%c%s", tolower((unsigned char)name[2]), name + 3);
                        else
                            snprintf(f->key[nk], sizeof(f->key[nk]), "%s", lv[z].nm);
                        snprintf(f->cExpr[nk], sizeof(f->cExpr[nk]), "%s", lv[z].ex);
                        f->cT[nk] = lv[z].t;
                        f->comp[nk] = true;
                        f->desc[nk] = !asc;
                        snprintf(f->side, sizeof(f->side), "%s", sd[0]);
                        nk++;
                    }
                    used++;
                    i = semi;
                    continue;
                }
            }
            /* `if (a->F != b->F) return a->F > b->F ? -1 : 1;` */
            if (tIs(i, "if") && tIs(i + 1, "(") && tIs(i + 3, "->") && tIs(i + 5, "!=") && tIs(i + 7, "->") &&
                tIs(i + 9, ")") && tIs(i + 10, "return") && tIs(i + 12, "->") && tIs(i + 16, "->") &&
                tIs(i + 18, "?")) {
                bool gt = tIs(i + 14, ">");
                bool lt = tIs(i + 14, "<");
                bool minusFirst = tIs(i + 19, "-") && tIs(i + 20, "1");
                if (!gt && !lt) continue;
                tokText(i + 4, f->key[nk], sizeof(f->key[nk]));
                f->desc[nk] = gt == minusFirst;
                nk++;
                used++;
                i += 18;
                continue;
            }
            /* `if (x->laps < y->laps) return -1;` of its two sides */
            if (sd[0][0] && sd[1][0] && tIs(i, "if") && tIs(i + 1, "(") && tIs(i + 3, "->") &&
                (tIs(i + 5, "<") || tIs(i + 5, ">")) && tIs(i + 7, "->") && tIs(i + 9, ")") && tIs(i + 10, "return") &&
                sameTok(i + 4, i + 8) && g_tk[i + 4].k == C_K_ID) {
                bool minus = tIs(i + 11, "-") && tIs(i + 12, "1");
                int semi = minus ? i + 13 : i + 12;
                int ls = tIs(i + 2, sd[0]) ? 0 : tIs(i + 2, sd[1]) ? 1 : -1;
                int rs = tIs(i + 6, sd[0]) ? 0 : tIs(i + 6, sd[1]) ? 1 : -1;
                if ((minus || tIs(i + 11, "1")) && tIs(semi, ";") && ls >= 0 && rs == 1 - ls) {
                    bool asc = (tIs(i + 5, "<") == minus) == (ls == 0);
                    char fk[32];
                    tokText(i + 4, fk, sizeof(fk));
                    int have = -1;
                    for (int k = 0; k < nk; k++)
                        if (!f->comp[k] && !strcmp(f->key[k], fk)) have = k;
                    if (have >= 0 && f->desc[have] == asc) bad = true;
                    else if (have < 0) {
                        snprintf(f->key[nk], sizeof(f->key[nk]), "%s", fk);
                        f->desc[nk] = !asc;
                        nk++;
                    }
                    used++;
                    i = semi;
                    continue;
                }
            }
            /* `return strcmp(((const struct T *)a)->G, ((const struct T *)b)->G);`:
             * each argument's side is the name before its `->`, past a cast's `)` */
            if (tIs(i, "return") && tIs(i + 1, "strcmp") && tIs(i + 2, "(") && tIs(i + 3, "(")) {
                char side[2][32] = {"", ""}, fld[2][32] = {"", ""};
                int k = i + 3, d = 0, arg = 0;
                for (; k < g_ntk && arg < 2; k++) {
                    if (tIs(k, "(")) d++;
                    else if (tIs(k, ")")) {
                        if (d == 0) break;
                        d--;
                    } else if (d == 0 && tIs(k, ",")) arg++;
                    else if (tIs(k, "->") && g_tk[k + 1].k == C_K_ID) {
                        int sn = tIs(k - 1, ")") ? k - 2 : k - 1;
                        if (g_tk[sn].k == C_K_ID) tokText(sn, side[arg], sizeof(side[arg]));
                        tokText(k + 1, fld[arg], sizeof(fld[arg]));
                    }
                }
                if (arg == 1 && tIs(k, ")") && side[0][0] && side[1][0] && fld[0][0] && !strcmp(fld[0], fld[1]) &&
                    strcmp(side[0], side[1])) {
                    snprintf(f->key[nk], sizeof(f->key[nk]), "%s", fld[0]);
                    f->desc[nk] = strcmp(side[0], side[1]) > 0;
                    nk++;
                    used++;
                    break;
                }
            }
            /* `return strcmp(a->G, b->G);` */
            if (tIs(i, "return") && tIs(i + 1, "strcmp") && tIs(i + 2, "(") && tIs(i + 4, "->") &&
                tIs(i + 6, ",") && tIs(i + 8, "->") && tIs(i + 10, ")")) {
                tokText(i + 5, f->key[nk], sizeof(f->key[nk]));
                char a0[32], b0[32];
                tokText(i + 3, a0, sizeof(a0));
                tokText(i + 7, b0, sizeof(b0));
                /* by its sides when it names them, `strcmp(x->name, y->name)` */
                if (sd[0][0] && sd[1][0] && (!strcmp(a0, sd[0]) || !strcmp(a0, sd[1])))
                    f->desc[nk] = !strcmp(a0, sd[1]);
                else
                    f->desc[nk] = strcmp(a0, b0) > 0;
                nk++;
                used++;
                break;
            }
            /* `return a->G - b->G;` */
            if (tIs(i, "return") && tIs(i + 2, "->") && tIs(i + 4, "-") && tIs(i + 6, "->") && tIs(i + 8, ";")) {
                tokText(i + 3, f->key[nk], sizeof(f->key[nk]));
                char a0[32], b0[32];
                tokText(i + 1, a0, sizeof(a0));
                tokText(i + 5, b0, sizeof(b0));
                f->desc[nk] = strcmp(a0, b0) > 0;
                nk++;
                used++;
                break;
            }
        }
        /* each of its `return`s read: one left over orders by something these keys do not tell */
        if (nk && !bad && used == nret) {
            f->kind = FN_CMP;
            f->nkey = nk;
        }
    }
    /* a trim helper: `char *trim(char *s)` or `void trim(char *s)` that steps
     * past `isspace` (a model tester's C series, round 1402) */
    if (f->kind == FN_PLAIN && np == 1 && pt[0].k == TT && pp[0] == 1 &&
        ((retPtr == 1 && ret.k == TT) || retPtr == -1)) {
        int sp = 0;
        for (int i = body; i < g_ntk; i++)
            if (tIs(i, "isspace")) sp++;
        if (sp >= 2 || (sp == 1 && retPtr == -1)) {
            f->kind = FN_TRIM;
            f->inPlace = retPtr == -1;
            f->ret = mk(TT);
        }
    }
    g_nfn++;
}

/* whether unit s is a function's header: at depth 0, it opens a block, and
 * its first `(` follows a name that is not a statement word */
static bool fnHeaderUnit(int s) {
    if (g_dep[s] != 0 || !g_close[s]) return false;
    const char *a, *b;
    lineCode(g_ue[s], &a, &b);
    if (b <= a || b[-1] != '{') return false;
    lineCode(s, &a, &b);
    if (startsWord(a, b, "if") || startsWord(a, b, "for") || startsWord(a, b, "while") ||
        (startsWord(a, b, "struct") && !hasText(a, b, "(")) || startsWord(a, b, "type") || startsWord(a, b, "fn") ||
        startsWord(a, b, "loop") || startsWord(a, b, "else") || startsWord(a, b, "}"))
        return false;
    return hasText(a, b, "(");
}

static void learnProgram(int upTo) {
    g_nst = 0;
    g_nvar = 0;
    g_nfn = 0;
    /* records first, C and Aether */
    for (int s = 1; s <= g_nl; s++) {
        if (g_us[s] != s) continue;
        const char *a, *b;
        lineCode(s, &a, &b);
        if ((startsWord(a, b, "struct") || startsWord(a, b, "typedef")) && !hasText(a, b, "(") && g_nst < 16) {
            if (lexLines(s, g_ue[s]) && cStruct(&g_st[g_nst], true) && stFind(g_st[g_nst].name,
                                                                              (int)strlen(g_st[g_nst].name)) < 0)
                g_nst++;
        } else if (startsWord(a, b, "type")) {
            learnAetherType(a, b);
        }
    }
    /* then functions */
    for (int s = 1; s <= g_nl; s++) {
        if (g_us[s] != s) continue;
        const char *a, *b;
        lineCode(s, &a, &b);
        if (startsWord(a, b, "fn")) learnAetherFn(s, a, b);
        else if (fnHeaderUnit(s)) learnCFn(s);
    }
    /* then the names above the line, in order */
    for (int s = 1; s < upTo; s++) {
        if (g_us[s] != s) continue;
        const char *a, *b;
        lineCode(s, &a, &b);
        if (a >= b || *a == '#') continue;
        if (hasWord(a, b, "let") || hasWord(a, b, "loop")) {
            for (int l = s; l <= g_ue[s]; l++) {
                lineCode(l, &a, &b);
                learnAetherNames(a, b);
            }
            continue;
        }
        if ((startsWord(a, b, "enum") || (startsWord(a, b, "typedef") && hasWord(a, b, "enum"))) &&
            hasText(a, b, "{")) {
            char eb[1200];
            CBuf ebuf;
            binit(&ebuf, eb, sizeof(eb));
            if (lexLines(s, g_ue[s])) xEnum(&ebuf);
            continue;
        }
        if (startsWord(a, b, "fn") || startsWord(a, b, "type") ||
            ((startsWord(a, b, "struct") || startsWord(a, b, "typedef")) && hasText(a, b, "{") &&
             !hasText(a, b, "(")))
            continue;
        if (!lexLines(s, g_ue[s])) continue;
        if (fnHeaderUnit(s)) {
            CT ret;
            int rp, pp[6], np;
            char name[40], pn[6][32];
            CT pt[6];
            if (cHeader(&ret, &rp, name, sizeof(name), pn, pt, pp, &np))
                for (int i = 0; i < np; i++) varSet(pn[i], (int)strlen(pn[i]), pt[i]);
            continue;
        }
        /* each statement, for the names it declares */
        char scratch[6000];
        CBuf sb;
        binit(&sb, scratch, sizeof(scratch));
        while (!atEnd()) {
            int before = g_pos;
            bool open = false;
            if (at("}") || at("else")) {
                g_pos++;
                continue;
            }
            if (!xStmt(&sb, &open) || open || g_pos == before) break;
        }
    }
}

/* ---- is it C ---- */

static bool looksLikeC(const char *src) {
    int marks = 0;
    bool strong = false;
    const char *end = src + strlen(src);
    if (hasText(src, end, "std::") || hasText(src, end, "cout") || hasText(src, end, "<iostream>") ||
        hasWord(src, end, "class") || hasWord(src, end, "namespace") || hasWord(src, end, "template"))
        return false;
    for (const char *ls = src; ls && *ls;) {
        const char *le = lineEndOf(ls), *a = ls, *b = codeEnd(ls, le);
        trim(&a, &b);
        if (startsWith(a, b, "#include <") && hasText(a, b, ".h>")) {
            marks++;
            strong = true;
        }
        if (startsWith(a, b, "int main(")) {
            marks++;
            strong = true;
        }
        static const char *const w[] = {"printf(", "strcmp(", "strtok(", "strtol(", "strtod(", "strcpy(", "sizeof(",
                                  "malloc(", "qsort(", "const char *", "char *", "for (int ", "->", "(int)", "(double)",
                                  "(long)", "(float)", NULL};
        /* Aether's own `fx { printf(...); }` is not a C mark, nor the `->`
         * of an Aether `fn` header */
        bool fxLine = hasText(a, b, "fx {");
        bool fnLine = startsWord(a, b, "fn") || startsWord(a, b, "export") || startsWord(a, b, "@pure");
        for (int i = 0; w[i]; i++)
            if (hasText(a, b, w[i]) && !(fxLine && i == 0) && !(fnLine && !strcmp(w[i], "->"))) marks++;
        if (startsWord(a, b, "struct") && hasText(a, b, "{") && !hasText(a, b, "(")) marks++;
        ls = *le ? le + 1 : NULL;
    }
    return strong ? marks >= 2 : marks >= 4;
}

/* ---- the hint ---- */

static const char *told(int from, int to, const char *out) {
    g_tKind = 1;
    g_tFrom = from;
    g_tTo = to;
    snprintf(g_tOut, sizeof(g_tOut), "%s", out);
    if (to > from) snprintf(g_hint, sizeof(g_hint), "this is C: in Aether lines %d to %d are `%s`.", from, to, out);
    else snprintf(g_hint, sizeof(g_hint), "this is C: in Aether the line is `%s`.", out);
    return g_hint;
}

static const char *leaveOut(int from, int to, const char *why, const char *after) {
    g_tKind = 2;
    g_tFrom = from;
    g_tTo = to;
    snprintf(g_tWhy, sizeof(g_tWhy), "%s", why);
    if (to > from)
        snprintf(g_hint, sizeof(g_hint), "this is C: %s, so leave out lines %d to %d%s.", why, from, to, after);
    else
        snprintf(g_hint, sizeof(g_hint), "this is C: %s, so leave out line %d%s.", why, from, after);
    return g_hint;
}

/* whether the program has names declared at the top level, outside any
 * function: then `main`'s lines run from the top */
static bool topLevelNames(void) {
    for (int s = 1; s <= g_nl; s++) {
        if (g_us[s] != s || g_dep[s] != 0) continue;
        const char *a, *b;
        lineCode(s, &a, &b);
        if (a >= b || *a == '#' || fnHeaderUnit(s) || startsWord(a, b, "typedef") || startsWord(a, b, "type") ||
            startsWord(a, b, "fn") || startsWord(a, b, "}"))
            continue;
        if (startsWord(a, b, "struct") && hasText(a, b, "{")) continue;
        if (startsWord(a, b, "let") || startsWord(a, b, "const")) return true;
        if (!lexLines(s, g_ue[s])) continue;
        CT base;
        if (cBase(&base)) return true;
    }
    return false;
}

/* the statements of units s.. from g_pos: as many units as a group takes */
static bool unitStmts(int s, CBuf *o, int *lastLine) {
    int e = g_ue[s];
    if (!lexLines(s, e)) return false;
    /* `char *r = strtok(buf, ","); ...`: the run and its check, over the
     * units that hold them */
    bool strtokRun = false, strtolRun = false;
    /* `char *end;` alone joins the `strtol` that follows it */
    bool endDecl = g_ntk == 4 && tIs(0, "char") && tIs(1, "*") && g_tk[2].k == C_K_ID && tIs(3, ";");
    if (endDecl) {
        int nu = nextUnit(s);
        if (!nu || g_dep[nu] != g_dep[s] || !lexLines(s, g_ue[nu])) return false;
    }
    {
        int p = endDecl ? 4 : 0;
        while (tIs(p, "const")) p++;
        if (tIs(p, "char") && tIs(p + 1, "*") && g_tk[p + 2].k == C_K_ID && tIs(p + 3, "=") &&
            tIs(p + 4, "strtok") && !tIs(p + 6, "NULL"))
            strtokRun = true;
        if ((intWord(p) || realWord(p))) {
            int q = p;
            while (intWord(q) || realWord(q)) q++;
            if (g_tk[q].k == C_K_ID && tIs(q + 1, "=") &&
                (tIs(q + 2, "strtol") || tIs(q + 2, "strtoll") || tIs(q + 2, "strtod") || tIs(q + 2, "strtof")))
                strtolRun = true;
        }
    }
    if (strtokRun || strtolRun) {
        int to = e;
        for (int k = 0, u = s; k < 4; k++) {
            int nu = nextUnit(u);
            if (!nu || g_dep[nu] != g_dep[s]) break;
            to = g_ue[nu];
            u = nu;
        }
        if (!lexLines(s, to)) return false;
    }
    if (strtokRun) {
        char src[400], sep[40], names[8][32];
        int nn = 0;
        CT st;
        int p = 0;
        while (eat("const")) {}
        g_pos = p;
        while (eat("const")) {}
        if (!eat("char") || !eat("*")) return false;
        tokText(g_pos, names[nn++], 32);
        g_pos += 3; /* name = strtok */
        if (!eat("(") || !xE(src, sizeof(src), &st) || st.k != TT || !eat(",") || !atK(C_K_STR)) return false;
        tokText(g_pos, sep, sizeof(sep));
        g_pos++;
        if (!eat(")") || !eat(";")) return false;
        for (;;) {
            int q = g_pos;
            while (tIs(q, "const")) q++;
            if (!(tIs(q, "char") && tIs(q + 1, "*") && g_tk[q + 2].k == C_K_ID && tIs(q + 3, "=") &&
                  tIs(q + 4, "strtok") && tIs(q + 5, "(") && tIs(q + 6, "NULL") && tIs(q + 7, ",") &&
                  g_tk[q + 8].k == C_K_STR && tIs(q + 9, ")") && tIs(q + 10, ";")))
                break;
            if (nn == 8) return false;
            tokText(q + 2, names[nn++], 32);
            g_pos = q + 11;
        }
        char parts[40];
        if (!freshName("parts", parts, sizeof(parts))) return false;
        bfmt(o, "let %s: Text[] = split(%s, %s);", parts, src, sep);
        /* the check: `if (!r || !p || strtok(NULL, ",")) { ... }` */
        if (at("if") && tIs(g_pos + 1, "(")) {
            int q = g_pos + 2;
            bool exact = false, ok = true;
            for (;;) {
                if (tIs(q, "!") && g_tk[q + 1].k == C_K_ID) {
                    q += 2;
                } else if (tIs(q, "strtok") && tIs(q + 1, "(") && tIs(q + 2, "NULL") && tIs(q + 3, ",") &&
                           tIs(q + 5, ")")) {
                    exact = true;
                    q += 6;
                } else {
                    ok = false;
                    break;
                }
                if (tIs(q, "||")) {
                    q++;
                    continue;
                }
                break;
            }
            if (ok && tIs(q, ")")) {
                g_pos = q + 1;
                bfmt(o, " if length(%s) %s %d { ", parts, exact ? "!=" : "<", nn);
                bool open = false;
                if (!xBody(o, &open) || open) return false;
                bput(o, " }");
            }
        }
        for (int i = 0; i < nn; i++) {
            bfmt(o, " let %s: Text = %s[%d];", names[i], parts, i);
            varSet(names[i], (int)strlen(names[i]), mk(TT));
        }
    } else if (strtolRun) {
        int save = g_pos;
        if (endDecl) g_pos += 4;
        if (!xDecl(o)) return false;
        (void)save;
        /* the name just declared, and its ok name */
        char ok[48] = "";
        const char *lp = strstr(o->s, "let (");
        if (lp) {
            const char *c = strchr(lp, ',');
            if (c) {
                c++;
                while (*c == ' ') c++;
                const char *d = c;
                while (wordCh(*d)) d++;
                snprintf(ok, sizeof(ok), "%.*s", (int)(d - c), c);
            }
        }
        if (ok[0]) endCheck(ok, o);
    }
    /* the rest of the unit the group ends in, statement by statement */
    int stopLine = e;
    if ((strtokRun || strtolRun) && g_pos > 0) stopLine = g_ue[g_us[g_tk[g_pos - 1].line]];
    while (!atEnd() && g_tk[g_pos].line <= stopLine) {
        int ln = g_tk[g_pos].line;
        if (o->u && o->s[o->u - 1] != ' ') bput(o, " ");
        bool open = false;
        if (!xStmt(o, &open) || !o->ok) return false;
        if (open && !atEnd() && g_tk[g_pos].line <= stopLine) return false;
        if (open) break;
        (void)ln;
    }
    /* the line the last token read is on ends a unit */
    int ll = g_tk[g_pos ? g_pos - 1 : 0].line;
    if (g_ue[g_us[ll]] != ll) return false;
    /* when a group ran past the unit, stop where its tokens did */
    *lastLine = ll;
    /* trailing space */
    while (o->u && o->s[o->u - 1] == ' ') o->s[--o->u] = '\0';
    return o->ok && o->u > 0;
}

/* `enum { OP_IN, OP_OUT };`, `typedef enum { A, B = 4 } Op;`: a const per
 * name (a model tester's C series, round 1404) */
static bool xEnum(CBuf *o) {
    eat("typedef");
    if (!eat("enum")) return false;
    if (atK(C_K_ID)) g_pos++;
    if (!eat("{")) return false;
    long v = 0;
    int k = 0;
    while (!at("}")) {
        if (!atK(C_K_ID)) return false;
        char nm[40];
        tokText(g_pos, nm, sizeof(nm));
        g_pos++;
        if (eat("=")) {
            bool neg = eat("-");
            if (!atK(C_K_NUM)) return false;
            char nb[24];
            tokText(g_pos, nb, sizeof(nb));
            if (!isIntLit(nb)) return false;
            v = strtol(nb, NULL, 10) * (neg ? -1 : 1);
            g_pos++;
        }
        bfmt(o, "%sconst %s: Int = %ld;", k++ ? " " : "", nm, v);
        varSet(nm, (int)strlen(nm), mk(TI));
        v = hintPlus(v, 1);
        if (!eat(",")) break;
    }
    if (!eat("}")) return false;
    if (atK(C_K_ID)) g_pos++;
    return eat(";") && atEnd() && k > 0;
}

/* a loop that cuts a text at each `|` with `strchr`, `parts[np++] = p;` in
 * it or right after it: `parts = split(p, "|"); np = length(parts);` (round
 * 1404). *to is the last line it covers. */
static bool xSplitLoop(int s, CBuf *o, int *to) {
    int close = g_close[s];
    if (!close) return false;
    int last = close, nu = 0;
    for (int l = close + 1; l <= g_nl; l++)
        if (g_us[l] == l) {
            nu = l;
            break;
        }
    if (!lexLines(s, close)) return false;
    if (!tIs(0, "while") && !tIs(0, "for")) return false;
    int sc = -1, put = -1;
    for (int i = 0; i + 5 < g_ntk; i++) {
        if (tIs(i, "strchr") && tIs(i + 1, "(") && g_tk[i + 2].k == C_K_ID && tIs(i + 3, ",") &&
            g_tk[i + 4].k == C_K_CHR && tIs(i + 5, ")")) {
            if (sc >= 0) return false;
            sc = i;
        }
        if (i + 7 < g_ntk && g_tk[i].k == C_K_ID && tIs(i + 1, "[") && g_tk[i + 2].k == C_K_ID && tIs(i + 3, "++") &&
            tIs(i + 4, "]") && tIs(i + 5, "=") && g_tk[i + 6].k == C_K_ID && tIs(i + 7, ";")) {
            if (put >= 0) return false;
            put = i;
        }
    }
    if (sc < 0) return false;
    char an[40], cn[40], pn[40], sep[16];
    tokText(sc + 2, pn, sizeof(pn));
    {
        /* the char, as a text */
        char ch[16];
        tokText(sc + 4, ch, sizeof(ch));
        size_t cl = strlen(ch);
        if (cl < 3 || ch[0] != '\'' || ch[cl - 1] != '\'') return false;
        ch[cl - 1] = '\0';
        const char *in = ch + 1;
        if (!strcmp(in, "\"")) in = "\\\"";
        else if (!strcmp(in, "\\'")) in = "'";
        snprintf(sep, sizeof(sep), "\"%s\"", in);
    }
    char pv[40];
    if (put >= 0) {
        tokText(put, an, sizeof(an));
        tokText(put + 2, cn, sizeof(cn));
        tokText(put + 6, pv, sizeof(pv));
    }
    /* `parts[np++] = p;` after the loop, for the last piece: split has it */
    if (nu && g_ue[nu] == nu && lexLines(nu, nu) && g_ntk == 8 && g_tk[0].k == C_K_ID && tIs(1, "[") &&
        g_tk[2].k == C_K_ID && tIs(3, "++") && tIs(4, "]") && tIs(5, "=") && g_tk[6].k == C_K_ID && tIs(7, ";")) {
        char a2[40], c2[40], p2[40];
        tokText(0, a2, sizeof(a2));
        tokText(2, c2, sizeof(c2));
        tokText(6, p2, sizeof(p2));
        if (put < 0) {
            snprintf(an, sizeof(an), "%s", a2);
            snprintf(cn, sizeof(cn), "%s", c2);
            snprintf(pv, sizeof(pv), "%s", p2);
            put = 0;
        }
        if (!strcmp(a2, an) && !strcmp(c2, cn) && !strcmp(p2, pv)) last = nu;
    }
    if (put < 0 || strcmp(pv, pn) != 0) return false;
    CT at2 = varGet(an, (int)strlen(an)), ct = varGet(cn, (int)strlen(cn)), pt = varGet(pn, (int)strlen(pn));
    if (at2.k != TARR || at2.ek != TT || ct.k != TI || pt.k != TT) return false;
    bfmt(o, "%s = split(%s, %s); %s = length(%s);", an, pn, sep, cn, an);
    *to = last;
    return o->ok;
}

/* `switch (op) { case OP_IN: ...; break; case OP_OUT: ...; break; }`: an if
 * chain (round 1404) */
static bool xSwitch(int s, CBuf *o) {
    int close = g_close[s];
    if (!close || !lexLines(s, close)) return false;
    if (!eat("switch") || !eat("(")) return false;
    char subj[400];
    CT st;
    if (!xE(subj, sizeof(subj), &st) || (st.k != TI && st.k != TU) || !eat(")") || !eat("{")) return false;
    int nc = 0;
    bool sawDefault = false;
    while (!at("}")) {
        if (atEnd() || sawDefault) return false;
        char cond[800];
        CBuf cb;
        binit(&cb, cond, sizeof(cond));
        int nlab = 0;
        bool isDefault = false;
        while (at("case") || at("default")) {
            if (eat("default")) {
                isDefault = true;
                if (!eat(":")) return false;
                continue;
            }
            g_pos++;
            char v[200];
            CT vt;
            if (!xE(v, sizeof(v), &vt) || (vt.k != TI && vt.k != TU) || !eat(":")) return false;
            bfmt(&cb, "%s%s == %s", nlab++ ? " || " : "", subj, v);
        }
        if ((!nlab && !isDefault) || (nlab && isDefault) || !cb.ok) return false;
        char body[2400];
        CBuf bb;
        binit(&bb, body, sizeof(body));
        bool ended = false;
        while (!at("case") && !at("default") && !at("}")) {
            if (atEnd()) return false;
            if (at("break") && tIs(g_pos + 1, ";")) {
                g_pos += 2;
                ended = true;
                break;
            }
            ended = at("return") || at("continue");
            if (bb.u) bput(&bb, " ");
            bool op2 = false;
            int before = g_pos;
            if (!xStmt(&bb, &op2) || op2 || g_pos == before) return false;
        }
        if (!bb.ok || strstr(body, "break;")) return false;
        /* a case with lines that runs on into the next */
        if (!ended && bb.u && !at("}")) return false;
        if (!ended && !bb.u && nlab) return false;
        if (isDefault) {
            if (!nc) return false;
            sawDefault = true;
            bfmt(o, body[0] ? " else { %s }" : " else { }", body);
        } else {
            bfmt(o, body[0] ? "%sif %s { %s }" : "%sif %s { }", nc ? " else " : "", cond, body);
        }
        nc++;
    }
    if (!eat("}") || !atEnd() || !nc) return false;
    return o->ok;
}

static const char *cHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line <= 0 || !looksLikeC(src)) return NULL;
    g_src = src;
    if (!buildUnits() || line > g_nl) return NULL;
    int s = g_us[line];
    if (!s) return NULL;
    int e = g_ue[s];
    const char *a, *b;
    lineCode(s, &a, &b);
    if (*a == '#') {
        /* `#define N 16` */
        if (startsWith(a, b, "#define ")) {
            const char *n0 = a + 8;
            while (n0 < b && *n0 == ' ') n0++;
            const char *n1 = n0;
            while (n1 < b && wordCh(*n1)) n1++;
            const char *v = n1;
            while (v < b && *v == ' ') v++;
            if (n1 > n0 && v < b) {
                char vb[80];
                snprintf(vb, sizeof(vb), "%.*s", (int)(b - v), v);
                const char *t = isIntLit(vb) ? "Int" : (vb[0] == '"' ? "Text" : NULL);
                if (!t && strspn(vb, "0123456789.") == strlen(vb) && strchr(vb, '.')) t = "Real";
                if (t) {
                    char out[200];
                    snprintf(out, sizeof(out), "const %.*s: %s = %s;", (int)(n1 - n0), n0, t, vb);
                    return told(s, s, out);
                }
            }
        }
        return NULL;
    }
    learnProgram(s);
    char out[2400];
    CBuf o;
    binit(&o, out, sizeof(out));
    /* an enum */
    if ((startsWord(a, b, "enum") || (startsWord(a, b, "typedef") && hasWord(a, b, "enum"))) && hasText(a, b, "{")) {
        if (!lexLines(s, e) || !xEnum(&o) || !o.ok) return NULL;
        return told(s, e, out);
    }
    /* a struct */
    if ((startsWord(a, b, "struct") || startsWord(a, b, "typedef")) && !hasText(a, b, "(") && hasText(a, b, "{")) {
        CSt st;
        if (!lexLines(s, e) || !cStruct(&st, false)) return NULL;
        bfmt(&o, "type %s { ", st.name);
        for (int i = 0; i < st.nf; i++) {
            char tb[64];
            const char *tn = typeName(st.ft[i], tb, sizeof(tb));
            if (!tn) return NULL;
            bfmt(&o, "%s: %s; ", st.f[i], tn);
        }
        bput(&o, "}");
        return o.ok ? told(s, e, out) : NULL;
    }
    /* a function */
    if (fnHeaderUnit(s)) {
        if (!lexLines(s, e)) return NULL;
        CT ret;
        int rp, pp[6], np;
        char name[40], pn[6][32];
        CT pt[6];
        if (!cHeader(&ret, &rp, name, sizeof(name), pn, pt, pp, &np)) return NULL;
        int close = g_close[s];
        if (!strcmp(name, "main")) {
            int retLine = 0;
            for (int l = s + 1; l < close; l++) {
                if (g_us[l] != l || g_dep[l] != 1) continue;
                const char *x, *y;
                lineCode(l, &x, &y);
                if (startsWith(x, y, "return 0;") || startsWith(x, y, "return EXIT_SUCCESS;")) retLine = l;
            }
            if (topLevelNames()) {
                char after[200];
                if (retLine)
                    snprintf(after, sizeof(after), ", with its `return 0;` on line %d and its `}` on line %d", retLine,
                             close);
                else
                    snprintf(after, sizeof(after), ", with its `}` on line %d", close);
                const char *h = leaveOut(s, s, "Aether runs a program's lines from the top", after);
                g_tAlso = close;
                return h;
            }
            return told(s, e, "fn main() -> Void {");
        }
        CFn *f = fnFind(name, (int)strlen(name));
        if (f && f->kind == FN_FIND && f->isC) {
            CSt *st = &g_st[f->rec];
            (void)st;
            bfmt(&o, "fn %s(%s: %s[], %s: Text) -> Int { loop i in 0..length(%s) { if %s[i].%s == %s { ret i; } } "
                     "ret -1; }",
                 name, pn[f->arrP], g_st[f->rec].name, pn[f->keyP], pn[f->arrP], pn[f->arrP], f->keyField,
                 pn[f->keyP]);
            if (!o.ok) return NULL;
            char why[200];
            (void)why;
            snprintf(g_hint, sizeof(g_hint),
                     "this is C: Aether has no pointers, so the helper hands back the index, -1 when the name is "
                     "missing, and the caller appends: in Aether lines %d to %d are `%s`.",
                     s, close, out);
            g_tKind = 1;
            g_tFrom = s;
            g_tTo = close;
            snprintf(g_tOut, sizeof(g_tOut), "%s", out);
            return g_hint;
        }
        if (f && f->kind == FN_TRIM) {
            char why[200];
            if (!strcmp(name, "trim"))
                snprintf(why, sizeof(why), "Aether has `trim(s)`, which takes the spaces off both ends of a text");
            else
                snprintf(why, sizeof(why),
                         "Aether's `trim(s)` takes the spaces off both ends of a text, so `%s(x)` is `%s`", name,
                         f->inPlace ? "x = trim(x);" : "trim(x)");
            return leaveOut(s, close, why, "");
        }
        if (f && f->kind == FN_CMP) {
            /* the lines that call qsort with it */
            char after[1200];
            CBuf ab;
            binit(&ab, after, sizeof(after));
            for (int l = 1; l <= g_nl; l++) {
                if (g_us[l] != l) continue;
                const char *x, *y;
                lineCode(l, &x, &y);
                if (!hasWord(x, y, "qsort") || !hasWord(x, y, name)) continue;
                const char *q = x;
                while (q < y && !startsWord(q, y, "qsort")) q++;
                const char *q0 = q + 5;
                while (q0 < y && (*q0 == ' ' || *q0 == '(')) q0++;
                const char *q1 = q0;
                while (q1 < y && wordCh(*q1)) q1++;
                char e2[400];
                snprintf(e2, sizeof(e2), "%.*s", (int)(q1 - q0), q0);
                char arr[64];
                snprintf(arr, sizeof(arr), "%s", e2);
                for (int k = f->nkey - 1; k >= 0; k--) {
                    char ne[440];
                    snprintf(ne, sizeof(ne), "%s(%s, \"%s\")", f->desc[k] ? "sorted_by_desc" : "sorted_by", e2,
                             f->key[k]);
                    snprintf(e2, sizeof(e2), "%s", ne);
                }
                bfmt(&ab, ", line %d's `qsort` is `%s = %s;`", l, arr, e2);
            }
            if (!ab.ok) return NULL;
            return leaveOut(s, close,
                            "Aether sorts an array of records by a field, `sorted_by(xs, \"name\")`, or the "
                            "largest first, `sorted_by_desc(xs, \"sum\")`",
                            after);
        }
        /* a plain function's header */
        bfmt(&o, "fn %s(", name);
        for (int i = 0; i < np; i++) {
            char tb[64];
            const char *tn = typeName(pt[i], tb, sizeof(tb));
            if (!tn) return NULL;
            bfmt(&o, "%s%s: %s", i ? ", " : "", pn[i], tn);
        }
        char rb[64];
        const char *rn = rp < 0 ? "Void" : (rp == 0 || (rp == 1 && ret.k == TREC) ? typeName(ret, rb, sizeof(rb)) : NULL);
        if (!rn) return NULL;
        bfmt(&o, ") -> %s {", rn);
        return o.ok ? told(s, e, out) : NULL;
    }
    /* `return 0;` in main, or once main's lines run from the top */
    {
        int outer = g_outer[s];
        bool inMain = false;
        if (outer) {
            const char *x, *y;
            lineCode(outer, &x, &y);
            inMain = startsWith(x, y, "int main(") || startsWith(x, y, "int main (");
        }
        if ((inMain && g_dep[s] == 1) || g_dep[s] == 0) {
            if (startsWith(a, b, "return 0;") || startsWith(a, b, "return EXIT_SUCCESS;"))
                return leaveOut(s, s, "Aether's program ends with its last line, with no status to return", "");
        }
        g_curFn = outer;
    }
    /* `free(items);` */
    if (lexLines(s, e) && g_ntk >= 5 && tIs(0, "free") && tIs(1, "(") && tIs(g_ntk - 2, ")") && tIs(g_ntk - 1, ";"))
        return leaveOut(s, e, "Aether frees what a program no longer uses", "");
    /* `items = realloc(items, cap * sizeof(Item));`, alone or in the `if`
     * that grows the array (round 1404) */
    if (lexLines(s, e) && g_ntk > 3 && g_tk[0].k == C_K_ID && tIs(1, "=") &&
        (tIs(2, "realloc") || tIs(2, "malloc") || tIs(2, "calloc"))) {
        char an[40];
        tokText(0, an, sizeof(an));
        if (srcIndexed(an)) return leaveOut(s, e, "an Aether array grows as you add to it", "");
    }
    if (startsWord(a, b, "if") && g_close[s] > s) {
        bool re = false;
        const char *x, *y;
        for (int l = s; l <= g_close[s]; l++) {
            lineCode(l, &x, &y);
            if (hasText(x, y, "realloc(") || hasText(x, y, "realloc (")) re = true;
        }
        lineCode(g_close[s], &x, &y);
        if (re && y - x == 1 && *x == '}') return leaveOut(s, g_close[s], "an Aether array grows as you add to it", "");
    }
    if ((startsWord(a, b, "while") || startsWord(a, b, "for")) && g_close[s] > s) {
        int to = 0;
        if (xSplitLoop(s, &o, &to)) return told(s, to, out);
        binit(&o, out, sizeof(out));
    }
    if (startsWord(a, b, "switch")) return xSwitch(s, &o) ? told(s, g_close[s], out) : NULL;
    int last = e;
    if (!unitStmts(s, &o, &last)) return NULL;
    return told(s, last, out);
}

/* ---- the whole program ---- */

/* A whole C program pasted in: its first error is an `#include`, and a hint
 * that tells one line a round takes a round per line (a model tester's C
 * series, round 1402). Each unit is told as cHint tells it, and the hint
 * gives them all: the lines left out, grouped by why, and the lines that are
 * still C. */
typedef struct {
    int from, to;
    bool del;
    int txt; /* into the pool */
} CItem;

static void putRange(CBuf *h, int from, int to) {
    if (to > from) bfmt(h, "%d to %d", from, to);
    else bfmt(h, "%d", from);
}

static const char *cWhole(int line) {
    const char *src = g_src;
    if (!buildUnits() || g_nl > 400 || line > g_nl || g_us[line] != line) return NULL;
    {
        /* the line is an `#include`, or the program's first */
        const char *a, *b;
        lineCode(line, &a, &b);
        bool first = true;
        for (int l = 1; l < line; l++)
            if (g_us[l]) first = false;
        if (!startsWith(a, b, "#include") && !first) return NULL;
    }
    static PSCAL_THREAD_LOCAL char pool[16000];
    static PSCAL_THREAD_LOCAL CItem it[200];
    static PSCAL_THREAD_LOCAL bool cov[402];
    size_t pu = 0;
    int ni = 0, nf = 0, fails[64], nl = g_nl;
    memset(cov, 0, sizeof(cov));
    static const char *const incWhy = "Aether's builtins need no import";
    for (int l = 1; l <= nl; l++) {
        g_src = src;
        if (!buildUnits() || g_us[l] != l || cov[l]) continue;
        int e = g_ue[l];
        const char *a, *b;
        lineCode(l, &a, &b);
        int from = 0, to = 0;
        bool del = false;
        const char *txt = NULL;
        g_tKind = 0;
        g_tAlso = 0;
        if (startsWith(a, b, "#include")) {
            /* the run of them, blank lines between */
            to = l;
            for (int m = l + 1; m <= nl; m++) {
                if (!g_us[m]) continue;
                const char *x, *y;
                lineCode(m, &x, &y);
                if (!startsWith(x, y, "#include")) break;
                to = m;
            }
            from = l;
            del = true;
            txt = incWhy;
        } else {
            const char *h = cHint(l);
            g_src = src;
            if (h && g_tKind) {
                from = g_tFrom;
                to = g_tTo;
                del = g_tKind == 2;
                txt = del ? g_tWhy : g_tOut;
            } else if ((b - a == 1 && *a == '}') || (startsWith(a, b, "} else {") && b - a == 8)) {
                continue; /* Aether's too */
            } else {
                if (nf < 64) fails[nf++] = l;
                for (int m = l; m <= e && m <= nl; m++) cov[m] = true;
                continue;
            }
        }
        int also = g_tKind == 2 ? g_tAlso : 0;
        for (int pass = 0; pass < (also ? 2 : 1); pass++) {
            if (ni == 200) return NULL;
            size_t tl = strlen(txt);
            if (pu + tl + 1 > sizeof(pool)) return NULL;
            CItem *c = &it[ni++];
            c->from = pass ? also : from;
            c->to = pass ? also : to;
            c->del = del;
            c->txt = (int)pu;
            memcpy(pool + pu, txt, tl + 1);
            pu += tl + 1;
            for (int m = c->from; m <= c->to && m <= nl; m++) cov[m] = true;
        }
    }
    int nt = 0;
    for (int i = 0; i < ni; i++)
        if (!it[i].del) nt++;
    if (nt < 3 || nf > (nt + 3) / 4) return NULL;
    /* in line order */
    for (int i = 1; i < ni; i++)
        for (int k = i; k > 0 && it[k].from < it[k - 1].from; k--) {
            CItem t = it[k];
            it[k] = it[k - 1];
            it[k - 1] = t;
        }
    int lead = -1;
    for (int i = 0; i < ni; i++)
        if (it[i].from <= line && line <= it[i].to) lead = i;
    CBuf h;
    binit(&h, g_whole, sizeof(g_whole));
    bool done[200] = { false };
    if (lead >= 0 && it[lead].del) {
        /* the lead's why, and the other lines left out for it */
        const char *why = pool + it[lead].txt;
        int grp[200], ng = 0;
        for (int i = 0; i < ni; i++)
            if (it[i].del && !strcmp(pool + it[i].txt, why)) grp[ng++] = i;
        bput(&h, ng > 1 || it[lead].to > it[lead].from ? "this is C: delete lines " : "this is C: delete line ");
        for (int k = 0; k < ng; k++) {
            bput(&h, k == 0 ? "" : k == ng - 1 ? " and " : ", ");
            putRange(&h, it[grp[k]].from, it[grp[k]].to);
            done[grp[k]] = true;
        }
        bfmt(&h, ": %s.", why);
    } else if (lead >= 0) {
        CItem *c = &it[lead];
        if (c->from == line && c->to == line) bfmt(&h, "this is C: in Aether the line is `%s`.", pool + c->txt);
        else {
            bput(&h, c->to > c->from ? "this is C: in Aether lines " : "this is C: in Aether line ");
            putRange(&h, c->from, c->to);
            bfmt(&h, " %s `%s`.", c->to > c->from ? "are" : "is", pool + c->txt);
        }
        done[lead] = true;
    } else {
        bput(&h, "this is C:");
    }
    bool delLead = lead >= 0 && it[lead].del;
    int rest[200], nr = 0;
    for (int i = 0; i < ni; i++)
        if (!it[i].del && !done[i]) rest[nr++] = i;
    if (nr == 1) {
        CItem *c = &it[rest[0]];
        bput(&h, c->to > c->from ? " Lines " : " Line ");
        putRange(&h, c->from, c->to);
        bfmt(&h, " %s C %s: in Aether %s `%s`.", c->to > c->from ? "are" : "is", delLead ? "as well" : "too",
             c->to > c->from ? "they are" : "it is", pool + c->txt);
    } else if (nr > 1) {
        bput(&h, " Lines ");
        for (int i = 0; i < nr; i++) {
            bput(&h, i == 0 ? "" : i == nr - 1 ? " and " : ", ");
            putRange(&h, it[rest[i]].from, it[rest[i]].to);
        }
        bfmt(&h, " are C %s: in Aether they are ", delLead ? "as well" : "too");
        for (int i = 0; i < nr; i++)
            bfmt(&h, "%s`%s`", i == 0 ? "" : i == nr - 1 ? " and " : ", ", pool + it[rest[i]].txt);
        bput(&h, ".");
    }
    for (int i = 0; i < ni; i++) {
        if (!it[i].del || done[i]) continue;
        const char *why = pool + it[i].txt;
        int grp[200], ng = 0;
        for (int k = i; k < ni; k++)
            if (it[k].del && !done[k] && !strcmp(pool + it[k].txt, why)) {
                grp[ng++] = k;
                done[k] = true;
            }
        bput(&h, ng > 1 || it[grp[0]].to > it[grp[0]].from ? " Delete lines " : " Delete line ");
        for (int k = 0; k < ng; k++) {
            bput(&h, k == 0 ? "" : k == ng - 1 ? " and " : ", ");
            putRange(&h, it[grp[k]].from, it[grp[k]].to);
        }
        bfmt(&h, ": %s.", why);
    }
    if (nf == 1) bfmt(&h, " Line %d is still C.", fails[0]);
    else if (nf > 1) {
        bput(&h, " Lines ");
        for (int i = 0; i < nf; i++) bfmt(&h, "%s%d", i == 0 ? "" : i == nf - 1 ? " and " : ", ", fails[i]);
        bput(&h, " are still C.");
    }
    return h.ok ? g_whole : NULL;
}

const char *aetherCLineHint(int line) {
    hintLinesReset();
    const char *src = aetherGetLastSource();
    if (src && getenv("AETHER_C_DEBUG") && looksLikeC(src)) {
        /* what each unit is told, one at a time (a development aid) */
        g_src = src;
        if (buildUnits()) {
            int nl = g_nl;
            for (int l = 1; l <= nl; l++) {
                g_src = src;
                if (!buildUnits() || g_us[l] != l) continue;
                const char *h = cHint(l);
                fprintf(stderr, "c %3d %s\n", l, h ? h : "-");
            }
        }
        g_src = NULL;
    }
    unsigned long sum = src ? srcSum(src) : 0;
    /* a second error on the line: its own hint, not the same words again */
    if (sum && sum == g_lastSum && line == g_lastLine) return NULL;
    const char *h = NULL;
    if (src && line > 0 && looksLikeC(src)) {
        g_src = src;
        h = cWhole(line);
    }
    if (!h) h = cHint(line);
    g_src = NULL;
    if (h && !aetherStderrMuted()) {
        g_lastSum = sum;
        g_lastLine = line;
    }
    return h;
}
