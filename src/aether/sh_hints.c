/* Bash lines in Aether's words.
 *
 * A hurried model with Bash habits writes a script: `#!/usr/bin/env bash`,
 * `lines=("warn,api,120" ...)`, `declare -A count sum max`, `for line in
 * "${lines[@]}"; do`, `IFS=',' read -ra parts <<< "$line"`, `if [
 * ${#parts[@]} -ne 3 ]; then ((skipped++)); continue; fi`, a `case` on a
 * field, `[[ "$ms" =~ ^[0-9]+$ ]]`, `(( count[$service]++ ))`,
 * `${sum[$service]:-0}`, a function that `echo`es its value for `$(f)`,
 * `$(awk "BEGIN { printf \"%.1f\", ... }")` for a mean, and `echo` and
 * `printf` for the output (a model tester's Bash series, round 1321,
 * 2026-12-09). The build told line 2's `#` with "write `// ...`", then
 * `declare -A count sum max` with the general juxtaposition hint twice, and
 * `count=()` with no hint at all: a round a line. When the program is
 * plainly Bash, an error on one of its lines is told that line in Aether,
 * and up to seven more that are still Bash with it, then the Aether form of
 * each Bash form the rest use.
 *
 * Bash's values are text: a name is typed from what the program puts in it
 * and how it uses it. A field from `read` stays `Text` and is read with
 * `parse_int` in arithmetic; a map counted with `++` holds `Int`s, read
 * with `get(m, k, 0)` where Bash's unset entry is 0; a mean from `awk`'s
 * `printf "%.1f"` is a `Real` printed with `format_float(x, 1)`. A name
 * first set inside a block and kept past it, or counted up from nothing, is
 * declared on the line that opens the outermost block. */

#include "aether/sh_hints.h"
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
} SBuf;

#define EB 1200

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
static bool identStart(char c) { return isalpha((unsigned char)c) || c == '_'; }

static const char *skipSp(const char *a, const char *b) {
    while (a < b && (*a == ' ' || *a == '\t' || *a == '\r')) a++;
    return a;
}

static void trimSp(const char **a, const char **b) {
    while (*a < *b && (**a == ' ' || **a == '\t' || **a == '\r')) (*a)++;
    while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t' || (*b)[-1] == '\r')) (*b)--;
}

static const char *lineEnd(const char *ls) {
    while (*ls && *ls != '\n') ls++;
    return ls;
}

static bool spanIs(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return (size_t)(b - a) == n && strncmp(a, w, n) == 0;
}

static bool isIdentSpan(const char *a, const char *b) {
    if (a >= b || !identStart(*a)) return false;
    for (const char *c = a; c < b; c++)
        if (!wordCh(*c)) return false;
    return true;
}

/* a text as an Aether string literal */
static void putStr(SBuf *o, const char *a, const char *b) {
    bput(o, "\"");
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\\') bputn(o, "\\", 1);
        if (*c == '\n') bput(o, "\\n");
        else if (*c == '\t') bput(o, "\\t");
        else bputn(o, c, 1);
    }
    bput(o, "\"");
}

/* ---- quotes and expansions ---- */

static const char *dollarEnd(const char *c, const char *b);

static const char *sqEnd(const char *q, const char *b) {
    for (const char *c = q + 1; c < b; c++)
        if (*c == '\'') return c;
    return NULL;
}

/* the closing `"` of the string at q: a `"` inside `$(...)` does not close it */
static const char *dqEnd(const char *q, const char *b) {
    for (const char *c = q + 1; c < b; c++) {
        if (*c == '\\') {
            c++;
            continue;
        }
        if (*c == '"') return c;
        if (*c == '$' && c + 1 < b && (c[1] == '(' || c[1] == '{')) {
            const char *e = dollarEnd(c, b);
            if (!e) return NULL;
            c = e - 1;
        }
    }
    return NULL;
}

/* one past the `$(...)`, `$((...))` or `${...}` at c */
static const char *dollarEnd(const char *c, const char *b) {
    if (pscalStackLow()) return NULL;
    char open = c[1], close = open == '(' ? ')' : '}';
    int d = 0;
    for (const char *z = c + 1; z < b; z++) {
        if (*z == '\\') {
            z++;
            continue;
        }
        if (*z == '\'' && open == '(') {
            const char *e = sqEnd(z, b);
            if (!e) return NULL;
            z = e;
            continue;
        }
        if (*z == '"') {
            const char *e = dqEnd(z, b);
            if (!e) return NULL;
            z = e;
            continue;
        }
        if (*z == '$' && z + 1 < b && (z[1] == '(' || z[1] == '{') && z > c + 1) {
            const char *e = dollarEnd(z, b);
            if (!e) return NULL;
            z = e - 1;
            continue;
        }
        if (*z == open) d++;
        else if (*z == close && --d == 0) return z + 1;
    }
    return NULL;
}

/* the end of the shell word at c */
static const char *wordEnd(const char *c, const char *b) {
    const char *st = c;
    while (c < b) {
        char ch = *c;
        if (ch == ' ' || ch == '\t' || ch == ';' || ch == '|' || ch == '&' || ch == '<' || ch == '>' || ch == ')')
            break;
        if (ch == '(') {
            if (c > st && c[-1] == '=') {
                /* `xs=(a b c)` */
                int d = 1;
                const char *z = c + 1;
                for (; z < b && d; z++) {
                    if (*z == '\'') {
                        z = sqEnd(z, b);
                        if (!z) return NULL;
                    } else if (*z == '"') {
                        z = dqEnd(z, b);
                        if (!z) return NULL;
                    } else if (*z == '(') d++;
                    else if (*z == ')') d--;
                }
                if (d) return NULL;
                c = z;
                continue;
            }
            break;
        }
        if (ch == '\\') {
            c += 2;
            continue;
        }
        if (ch == '\'') {
            const char *e = sqEnd(c, b);
            if (!e) return NULL;
            c = e + 1;
            continue;
        }
        if (ch == '"') {
            const char *e = dqEnd(c, b);
            if (!e) return NULL;
            c = e + 1;
            continue;
        }
        if (ch == '$' && c + 1 < b && (c[1] == '(' || c[1] == '{')) {
            const char *e = dollarEnd(c, b);
            if (!e) return NULL;
            c = e;
            continue;
        }
        c++;
    }
    return c > b ? b : c;
}

/* ---- tokens ---- */

enum { SH_T_WORD, SH_T_SEMI, SH_T_AND, SH_T_OR, SH_T_PIPE, SH_T_HERE, SH_T_REDIR, SH_T_ARITH, SH_T_DBRACK, SH_T_DSEMI, SH_T_AMP, SH_T_LP, SH_T_RP };

typedef struct {
    int k;
    const char *a, *b;
} Tok;

#define MAXTOK 200

static bool tokIs(const Tok *t, const char *w) { return t->k == SH_T_WORD && spanIs(t->a, t->b, w); }

static int tokenize(const char *a, const char *b, Tok *t, int max) {
    int n = 0;
    bool cmd = true;
    const char *c = a;
    for (;;) {
        c = skipSp(c, b);
        if (c >= b) break;
        if (n >= max) return -1;
        Tok *k = &t[n];
        k->a = c;
        if (*c == ';') {
            k->k = c + 1 < b && c[1] == ';' ? SH_T_DSEMI : SH_T_SEMI;
            c += k->k == SH_T_DSEMI ? 2 : 1;
            cmd = true;
        } else if (*c == '&' && c + 1 < b && c[1] == '&') {
            k->k = SH_T_AND;
            c += 2;
            cmd = true;
        } else if (*c == '|' && c + 1 < b && c[1] == '|') {
            k->k = SH_T_OR;
            c += 2;
            cmd = true;
        } else if (*c == '|') {
            k->k = SH_T_PIPE;
            c++;
            cmd = true;
        } else if (*c == '&') {
            k->k = SH_T_AMP;
            c++;
        } else if (*c == '<' && c + 2 < b && c[1] == '<' && c[2] == '<') {
            k->k = SH_T_HERE;
            c += 3;
        } else if (*c == '<' || *c == '>' || (isdigit((unsigned char)*c) && c + 1 < b && c[1] == '>')) {
            k->k = SH_T_REDIR;
            while (c < b && (isdigit((unsigned char)*c) || *c == '<' || *c == '>' || *c == '&')) c++;
        } else if (cmd && *c == '(' && c + 1 < b && c[1] == '(') {
            int d = 0;
            const char *z = c + 2, *e = NULL;
            for (; z + 1 < b && !e; z++) {
                if (*z == '(') d++;
                else if (*z == ')') {
                    if (d == 0 && z[1] == ')') e = z;
                    else d--;
                }
            }
            if (!e) return -1;
            k->k = SH_T_ARITH;
            k->a = c + 2;
            k->b = e;
            c = e + 2;
            n++;
            cmd = false;
            continue;
        } else if (cmd && *c == '[' && c + 1 < b && c[1] == '[' && (c + 2 >= b || c[2] == ' ')) {
            const char *e = NULL;
            for (const char *z = c + 2; z + 1 < b && !e; z++) {
                if (*z == '"') {
                    z = dqEnd(z, b);
                    if (!z) return -1;
                    continue;
                }
                if (*z == '\'') {
                    z = sqEnd(z, b);
                    if (!z) return -1;
                    continue;
                }
                if (*z == ']' && z[1] == ']' && (z[-1] == ' ' || z[-1] == '\t')) e = z;
            }
            if (!e) return -1;
            k->k = SH_T_DBRACK;
            k->a = c + 2;
            k->b = e;
            c = e + 2;
            n++;
            cmd = false;
            continue;
        } else if (*c == '(') {
            k->k = SH_T_LP;
            c++;
        } else if (*c == ')') {
            k->k = SH_T_RP;
            c++;
        } else {
            const char *e = wordEnd(c, b);
            if (!e || e == c) return -1;
            k->k = SH_T_WORD;
            c = e;
            k->b = c;
            n++;
            static const char *const kOpen[] = { "then", "do", "else", "if", "elif", "while", "until", "{", "!",
                                                 "for", NULL };
            cmd = false;
            for (int i = 0; kOpen[i]; i++)
                if (spanIs(k->a, k->b, kOpen[i])) cmd = true;
            continue;
        }
        k->b = c;
        n++;
    }
    return n;
}

/* ---- types ---- */

enum { SH_K_NONE, SH_K_INT, SH_K_REAL, SH_K_TEXT, SH_K_BOOL };
enum { SH_S_SCALAR, SH_S_LIST, SH_S_MAP };
enum { SH_A_INT = 1, SH_A_REAL = 2, SH_A_TEXT = 4, SH_A_BOOL = 8 };

typedef struct {
    int k, shape;
} ST;

static const char *kName(int k) {
    switch (k) {
    case SH_K_INT: return "Int";
    case SH_K_REAL: return "Real";
    case SH_K_TEXT: return "Text";
    case SH_K_BOOL: return "Bool";
    }
    return NULL;
}

static bool typeText(ST t, char *out, size_t n) {
    const char *k = kName(t.k);
    if (!k) return false;
    if (t.shape == SH_S_LIST) snprintf(out, n, "%s[]", k);
    else if (t.shape == SH_S_MAP) snprintf(out, n, "Map[Text, %s]", k);
    else snprintf(out, n, "%s", k);
    return true;
}

static const char *defaultOf(ST t) {
    if (t.shape == SH_S_LIST) return "[]";
    if (t.shape == SH_S_MAP) return "{}";
    switch (t.k) {
    case SH_K_INT: return "0";
    case SH_K_REAL: return "0.0";
    case SH_K_TEXT: return "\"\"";
    case SH_K_BOOL: return "false";
    }
    return NULL;
}

static unsigned kBit(int k) {
    return k == SH_K_INT ? SH_A_INT : k == SH_K_REAL ? SH_A_REAL : k == SH_K_TEXT ? SH_A_TEXT : k == SH_K_BOOL ? SH_A_BOOL : 0;
}

/* a value's text: its type, the places a `Real` is shown with (-1: none),
 * and its precedence */
typedef struct {
    ST t;
    int places, pr;
} EV;

enum { SH_P_OR = 1, SH_P_AND, SH_P_CMP, SH_P_ADD, SH_P_MUL, SH_P_UN, SH_P_PRIM };

/* ---- the program's names, functions and lines ---- */

typedef struct {
    char name[48];
    int shape; /* -1 until known */
    unsigned as;
    bool arith, textKey;
    int places;
    ST t;
    int fn; /* the function a `local` belongs to, -1 */
    int firstLine, firstDepth, homeDepth, minUse, maxUse;
    bool rmwFirst, loopVar, declared, seen, fixed; /* fixed: its `let` is already in Aether */
    int hoistLine;
    int paramOf, paramN; /* `local x=$1` */
    char pairMap[48];    /* `top=$(... | sort -k2,2nr | head -n1)`: the map whose key it holds */
} SVar;

typedef struct {
    char name[48];
    int line, endLine, depth, nparams;
    int pvar[9];
    bool value, retSet, aeth, pred; /* pred: `f() { [[ ... ]]; }`, a test */
    ST ret;
    int retPlaces;
} SFn;

enum { SH_L_BLANK, SH_L_COMMENT, SH_L_CODE };
enum { SH_X_SAME, SH_X_OK, SH_X_DEL, SH_X_FAIL };

enum {
    SH_F_ASSIGN = 1u << 0, SH_F_DECL = 1u << 1, SH_F_FOR = 1u << 2, SH_F_IF = 1u << 3, SH_F_CLOSE = 1u << 4, SH_F_ARITH = 1u << 5,
    SH_F_TEST = 1u << 6, SH_F_ECHO = 1u << 7, SH_F_PRINTF = 1u << 8, SH_F_READ = 1u << 9, SH_F_LEN = 1u << 10, SH_F_DEFAULT = 1u << 11,
    SH_F_CASE = 1u << 12, SH_F_FN = 1u << 13, SH_F_AWK = 1u << 14, SH_F_SORT = 1u << 15, SH_F_REGEX = 1u << 16, SH_F_COND = 1u << 17,
    SH_F_CMT = 1u << 18, SH_F_HERE = 1u << 19, SH_F_BC = 1u << 20, SH_F_PAIRS = 1u << 21, SH_F_PATTERN = 1u << 22,
    SH_F_PRED = 1u << 23, SH_F_DECIMAL = 1u << 24
};

typedef struct {
    const char *ls, *le, *a, *b, *cm;
    int kind, depth, inDepth, res, spanEnd;
    bool aeth; /* in Aether already */
    char *xl;
    unsigned forms;
    char why[200];
    int hereEnd, hereDelim; /* a here-document's opener: its last line, and its delimiter's */
    bool hereBody;          /* a here-document's line, or the `)` after it */
    bool hereQuoted, hereDash;
    const char *hsA, *hsB; /* a `while read` opener: the word its `done <<<` reads */
    bool doneHere;          /* `done <<< "$data"` */
} SLine;

#define SH_MAXV 200
#define SH_MAXF 16

typedef struct {
    const char *src;
    int n;
    SLine *L;
    SVar v[SH_MAXV];
    int nv;
    SFn f[SH_MAXF];
    int nf;
    bool typesOnly;
    int line, fnCur;
    unsigned forms;
    char tmp[16][48];
    int ntmp;
    int num; /* inside arithmetic or a numeric test: a map read here holds numbers */
    char ifs[8]; /* `IFS=','` set alone: the separator `read` splits on */
    int deep;    /* nesting of the recursive readers: a hint gives up past 24 */
    bool ifsLine;
} SCx;

static PSCAL_THREAD_LOCAL SCx g_scx;
static PSCAL_THREAD_LOCAL char g_shHint[2800];

static SVar *findV(SCx *cx, const char *a, const char *b) {
    size_t n = (size_t)(b - a);
    if (n == 0 || n >= sizeof(cx->v[0].name)) return NULL;
    SVar *g = NULL;
    for (int i = 0; i < cx->nv; i++) {
        SVar *v = &cx->v[i];
        if (strlen(v->name) != n || strncmp(v->name, a, n) != 0) continue;
        if (v->fn >= 0 && v->fn == cx->fnCur) return v;
        if (v->fn < 0) g = v;
    }
    return g;
}

static SVar *addV(SCx *cx, const char *a, const char *b, bool local) {
    SVar *v = local ? NULL : findV(cx, a, b);
    if (local) {
        v = findV(cx, a, b);
        if (v && v->fn != cx->fnCur) v = NULL;
    }
    if (v) return v;
    if (cx->nv >= SH_MAXV || (size_t)(b - a) >= sizeof(cx->v[0].name)) return NULL;
    v = &cx->v[cx->nv++];
    memset(v, 0, sizeof(*v));
    memcpy(v->name, a, (size_t)(b - a));
    v->name[b - a] = '\0';
    v->shape = -1;
    v->places = -1;
    v->fn = local ? cx->fnCur : -1;
    v->paramOf = -1;
    v->homeDepth = local ? cx->L[cx->line].inDepth : 0;
    return v;
}

static SVar *findVs(SCx *cx, const char *s) {
    return findV(cx, s, s + strlen(s));
}

static void noteUse(SCx *cx, SVar *v) {
    if (!cx->typesOnly || !v) return;
    if (!v->minUse || cx->line < v->minUse) v->minUse = cx->line;
    if (cx->line > v->maxUse) v->maxUse = cx->line;
}

static SFn *findF(SCx *cx, const char *a, const char *b) {
    for (int i = 0; i < cx->nf; i++)
        if (spanIs(a, b, cx->f[i].name)) return &cx->f[i];
    return NULL;
}

/* a value as text, `Int` or a number for a `Real` */
static bool asType(SBuf *o, const char *s, EV ev, int k, int places) {
    if (ev.t.shape != SH_S_SCALAR) return false;
    if (ev.t.k == k || (k == SH_K_REAL && ev.t.k == SH_K_INT && strchr(s, '.') == NULL && s[0] != '\0' &&
                        strspn(s + (s[0] == '-'), "0123456789") == strlen(s + (s[0] == '-')))) {
        bput(o, s);
        if (ev.t.k != k) bput(o, ".0");
        return o->ok;
    }
    if (ev.t.k == SH_K_NONE) {
        bput(o, s);
        return o->ok;
    }
    if (k == SH_K_TEXT) {
        if (ev.t.k == SH_K_INT) bputf(o, "int_to_text(%s)", s);
        else if (ev.t.k == SH_K_REAL) {
            int p = places >= 0 ? places : ev.places;
            if (p >= 0) bputf(o, "format_float(%s, %d)", s, p);
            else bputf(o, "real_to_text(%s)", s);
        } else return false;
    } else if (k == SH_K_INT) {
        if (ev.t.k == SH_K_TEXT) bputf(o, "parse_int(%s)", s);
        else if (ev.t.k == SH_K_REAL) bputf(o, "int(%s)", s);
        else return false;
    } else if (k == SH_K_REAL) {
        if (ev.t.k == SH_K_TEXT) bputf(o, "parse_float(%s)", s);
        else if (ev.t.k == SH_K_INT) bputf(o, "real(%s)", s);
        else return false;
    } else return false;
    return o->ok;
}

/* ---- words ---- */

#define MAXP 12

typedef struct {
    int n;
    bool lit[MAXP], spread[MAXP];
    char s[MAXP][600];
    EV ev[MAXP];
    bool quoted;
} Parts;

static bool addLit(Parts *P, const char *a, const char *b) {
    if (P->n > 0 && P->lit[P->n - 1]) {
        size_t u = strlen(P->s[P->n - 1]);
        if (u + (size_t)(b - a) + 1 > sizeof(P->s[0])) return false;
        memcpy(P->s[P->n - 1] + u, a, (size_t)(b - a));
        P->s[P->n - 1][u + (size_t)(b - a)] = '\0';
        return true;
    }
    if (P->n >= MAXP || (size_t)(b - a) + 1 > sizeof(P->s[0])) return false;
    P->lit[P->n] = true;
    P->spread[P->n] = false;
    memcpy(P->s[P->n], a, (size_t)(b - a));
    P->s[P->n][b - a] = '\0';
    P->n++;
    return true;
}

static bool addExpr(Parts *P, const char *s, EV ev, bool spread) {
    if (P->n >= MAXP || strlen(s) + 1 > sizeof(P->s[0])) return false;
    P->lit[P->n] = false;
    P->spread[P->n] = spread;
    snprintf(P->s[P->n], sizeof(P->s[0]), "%s", s);
    P->ev[P->n] = ev;
    P->n++;
    return true;
}

static bool arith(SCx *cx, const char *a, const char *b, SBuf *o, EV *ev, bool awk);
static bool cmdSub(SCx *cx, const char *a, const char *b, SBuf *o, EV *ev);
static bool wordVal(SCx *cx, const char *a, const char *b, SBuf *o, EV *ev);

static bool varRef(SCx *cx, const char *a, const char *b, SBuf *o, EV *ev) {
    SVar *v = findV(cx, a, b);
    if (!v) {
        if (!cx->typesOnly) return false;
        bputn(o, a, (size_t)(b - a));
        *ev = (EV){ { SH_K_NONE, SH_S_SCALAR }, -1, SH_P_PRIM };
        return o->ok;
    }
    noteUse(cx, v);
    if (cx->typesOnly && cx->num) v->arith = true;
    bput(o, v->name);
    *ev = (EV){ v->t, v->t.k == SH_K_REAL ? v->places : -1, SH_P_PRIM };
    if (v->shape >= 0) ev->t.shape = v->shape;
    if (!cx->typesOnly && v->t.k == SH_K_NONE) return false;
    return o->ok;
}

/* `$1` in a function: its parameter */
static bool paramRef(SCx *cx, int n, SBuf *o, EV *ev) {
    if (cx->fnCur < 0 || n < 1 || n > 9) return false;
    SFn *f = &cx->f[cx->fnCur];
    if (f->pvar[n - 1] >= 0) {
        SVar *v = &cx->v[f->pvar[n - 1]];
        bput(o, v->name);
        *ev = (EV){ v->t, v->places, SH_P_PRIM };
        return o->ok && (cx->typesOnly || v->t.k != SH_K_NONE);
    }
    return false;
}

/* `${s,,}`, `${s%%|*}`, `${s#*|}`, `${s##*|}`, and `${top% *}` / `${top#* }` of a
 * `top` that holds `key value` (a model tester's round 1339) */
static bool patternExp(SCx *cx, const char *na, const char *ne, bool indexed, const char *base, const char *r,
                       const char *b, SBuf *o, EV *ev) {
    SVar *v = indexed ? NULL : findV(cx, na, ne);
    if (v && v->pairMap[0] && (spanIs(r, b, "% *") || spanIs(r, b, "%% *"))) {
        bput(o, base);
        *ev = (EV){ { SH_K_TEXT, SH_S_SCALAR }, -1, SH_P_PRIM };
        cx->forms |= SH_F_PAIRS;
        return o->ok;
    }
    if (v && v->pairMap[0] && (spanIs(r, b, "#* ") || spanIs(r, b, "##* "))) {
        SVar *m = findV(cx, v->pairMap, v->pairMap + strlen(v->pairMap));
        if (!m || (!cx->typesOnly && m->t.k == SH_K_NONE)) return false;
        noteUse(cx, m);
        bputf(o, "%s[%s]", m->name, base);
        *ev = (EV){ { m->t.k, SH_S_SCALAR }, -1, SH_P_PRIM };
        cx->forms |= SH_F_PAIRS;
        return o->ok;
    }
    if (ev->t.k != SH_K_TEXT && !(cx->typesOnly && ev->t.k == SH_K_NONE)) return false;
    if (spanIs(r, b, ",,") || spanIs(r, b, "^^")) bputf(o, "%s(%s)", r[0] == ',' ? "lower" : "upper", base);
    else {
        int kind = 0;
        const char *pa = NULL, *pb = NULL;
        if (b - r >= 4 && r[0] == '%' && r[1] == '%' && b[-1] == '*') {
            kind = 1;
            pa = r + 2;
            pb = b - 1;
        } else if (b - r >= 4 && r[0] == '#' && r[1] == '#' && r[2] == '*') {
            kind = 3;
            pa = r + 3;
            pb = b;
        } else if (b - r == 3 && r[0] == '#' && r[1] == '*') {
            kind = 2;
            pa = r + 2;
            pb = b;
        } else return false;
        if (pa >= pb || pb - pa > 16) return false;
        for (const char *z = pa; z < pb; z++)
            if (strchr("*?[]$\"'\\{}", *z)) return false;
        char pat[64];
        SBuf po;
        binit(&po, pat, sizeof(pat));
        putStr(&po, pa, pb);
        if (!po.ok) return false;
        if (kind == 1) bputf(o, "split(%s, %s)[0]", base, pat);
        else if (kind == 2) bputf(o, "%s[index_of(%s, %s) + 1..]", base, base, pat);
        else bputf(o, "split(%s, %s)[length(split(%s, %s)) - 1]", base, pat, base, pat);
    }
    *ev = (EV){ { SH_K_TEXT, SH_S_SCALAR }, -1, SH_P_PRIM };
    cx->forms |= SH_F_PATTERN;
    return o->ok;
}

/* `${...}`'s inside */
static bool braceExp(SCx *cx, const char *a, const char *b, Parts *P) {
    char ob[EB];
    SBuf o;
    binit(&o, ob, sizeof(ob));
    EV ev = { { SH_K_NONE, SH_S_SCALAR }, -1, SH_P_PRIM };
    bool spread = false;
    if (*a == '#' || *a == '!') {
        bool len = *a == '#';
        const char *na = a + 1, *ne = na;
        while (ne < b && wordCh(*ne)) ne++;
        bool all = ne + 3 == b && ne[0] == '[' && (ne[1] == '@' || ne[1] == '*') && ne[2] == ']';
        if (!isIdentSpan(na, ne) || !(all || (len && ne == b))) return false;
        SVar *v = findV(cx, na, ne);
        if (!v && !cx->typesOnly) return false;
        if (v) noteUse(cx, v);
        if (v && len && all && cx->typesOnly && v->shape < 0) v->shape = SH_S_LIST;
        if (len) {
            bputf(&o, "length(%.*s)", (int)(ne - na), na);
            ev.t = (ST){ SH_K_INT, SH_S_SCALAR };
            cx->forms |= SH_F_LEN;
        } else {
            if (v && v->shape != SH_S_MAP && !cx->typesOnly) return false;
            if (v && cx->typesOnly && v->shape < 0) v->shape = SH_S_MAP;
            bputf(&o, "keys(%.*s)", (int)(ne - na), na);
            ev.t = (ST){ SH_K_TEXT, SH_S_LIST };
            cx->forms |= SH_F_LEN;
        }
        return addExpr(P, ob, ev, false) && o.ok;
    }
    const char *na = a, *ne = a;
    while (ne < b && wordCh(*ne)) ne++;
    if (!isIdentSpan(na, ne)) return false;
    const char *r = ne;
    char ib[EB];
    SBuf io;
    binit(&io, ib, sizeof(ib));
    bool indexed = false;
    if (r < b && *r == '[') {
        int d = 0;
        const char *cl = NULL;
        for (const char *z = r; z < b && !cl; z++) {
            if (*z == '[') d++;
            else if (*z == ']' && --d == 0) cl = z;
        }
        if (!cl) return false;
        SVar *v = findV(cx, na, ne);
        if (!v && !cx->typesOnly) return false;
        if (cl == r + 2 && (r[1] == '@' || r[1] == '*')) {
            if (v && cx->typesOnly && v->shape < 0) v->shape = SH_S_LIST;
            if (!varRef(cx, na, ne, &o, &ev)) return false;
            spread = true;
        } else {
            EV kv;
            bool map = v && (v->shape == SH_S_MAP || (v->shape < 0 && cx->typesOnly));
            if (map) {
                if (!wordVal(cx, r + 1, cl, &io, &kv)) return false;
                if (cx->typesOnly && v && v->shape < 0 && kv.t.k == SH_K_TEXT) v->shape = SH_S_MAP;
                if (kv.t.k == SH_K_INT && !cx->typesOnly) {
                    char kb[EB];
                    SBuf ko;
                    binit(&ko, kb, sizeof(kb));
                    if (!asType(&ko, ib, kv, SH_K_TEXT, -1)) return false;
                    binit(&io, ib, sizeof(ib));
                    bput(&io, kb);
                }
            } else if (!arith(cx, r + 1, cl, &io, &kv, false)) return false;
            if (v) noteUse(cx, v);
            if (v && cx->typesOnly && cx->num) v->arith = true;
            /* `${parts[0]}`: a number for its index, a list */
            if (v && cx->typesOnly && v->shape < 0 && kv.t.k == SH_K_INT && io.u && isdigit((unsigned char)ib[0]))
                v->shape = SH_S_LIST;
            indexed = true;
            ev.t = v ? v->t : (ST){ SH_K_NONE, SH_S_SCALAR };
            ev.t.shape = SH_S_SCALAR;
            ev.places = v && v->t.k == SH_K_REAL ? v->places : -1;
            if (!cx->typesOnly && ev.t.k == SH_K_NONE) return false;
        }
        r = cl + 1;
    } else if (!varRef(cx, na, ne, &o, &ev)) return false;
    if (r < b) {
        if (r + 1 < b && r[0] == ':' && r[1] == '-') {
            char db[EB];
            SBuf dob;
            binit(&dob, db, sizeof(db));
            EV dv;
            if (!wordVal(cx, r + 2, b, &dob, &dv)) return false;
            if (indexed) {
                char cb[EB];
                SBuf co;
                binit(&co, cb, sizeof(cb));
                if (!asType(&co, db, dv, ev.t.k == SH_K_NONE ? dv.t.k : ev.t.k, -1)) return false;
                bputf(&o, "get(%.*s, %s, %s)", (int)(ne - na), na, ib, cb);
                cx->forms |= SH_F_DEFAULT;
            }
            /* a plain name with a default: Aether's names always have a value */
        } else {
            char base[EB];
            if (indexed) snprintf(base, sizeof(base), "%.*s[%s]", (int)(ne - na), na, ib);
            else snprintf(base, sizeof(base), "%s", ob);
            binit(&o, ob, sizeof(ob));
            if (!patternExp(cx, na, ne, indexed, base, r, b, &o, &ev)) return false;
        }
    } else if (indexed) {
        bputf(&o, "%.*s[%s]", (int)(ne - na), na, ib);
    }
    return o.ok && addExpr(P, ob, ev, spread);
}

static bool expandIn(SCx *cx, const char *c, const char *b, Parts *P, const char **end);

/* `$(...)` inside `$(...)`: no deeper than the guard */
static bool expand(SCx *cx, const char *c, const char *b, Parts *P, const char **end) {
    if (cx->deep > 24) return false;
    cx->deep++;
    bool ok = expandIn(cx, c, b, P, end);
    cx->deep--;
    return ok;
}

static bool expandIn(SCx *cx, const char *c, const char *b, Parts *P, const char **end) {
    char ob[EB];
    SBuf o;
    binit(&o, ob, sizeof(ob));
    EV ev;
    if (c + 2 < b && c[1] == '(' && c[2] == '(') {
        const char *e = dollarEnd(c, b);
        if (!e || e - c < 5 || e[-2] != ')') return false;
        if (!arith(cx, c + 3, e - 2, &o, &ev, false)) return false;
        cx->forms |= SH_F_ARITH;
        *end = e;
        return addExpr(P, ob, ev, false);
    }
    if (c + 1 < b && c[1] == '(') {
        const char *e = dollarEnd(c, b);
        if (!e || !cmdSub(cx, c + 2, e - 1, &o, &ev)) return false;
        *end = e;
        return addExpr(P, ob, ev, ev.t.shape == SH_S_LIST);
    }
    if (c + 1 < b && c[1] == '{') {
        const char *e = dollarEnd(c, b);
        if (!e || !braceExp(cx, c + 2, e - 1, P)) return false;
        *end = e;
        return true;
    }
    if (c + 1 < b && identStart(c[1])) {
        const char *e = c + 1;
        while (e < b && wordCh(*e)) e++;
        if (!varRef(cx, c + 1, e, &o, &ev)) return false;
        *end = e;
        return addExpr(P, ob, ev, false);
    }
    if (c + 1 < b && isdigit((unsigned char)c[1])) {
        if (!paramRef(cx, c[1] - '0', &o, &ev)) return false;
        *end = c + 2;
        return addExpr(P, ob, ev, false);
    }
    if (c + 1 < b && strchr("?#@*$!", c[1])) return false;
    *end = c + 1;
    return addLit(P, c, c + 1);
}

static bool wordParts(SCx *cx, const char *a, const char *b, Parts *P) {
    P->n = 0;
    P->quoted = false;
    if (pscalStackLow()) return false;
    const char *c = a;
    while (c < b) {
        if (*c == '\'') {
            const char *e = sqEnd(c, b);
            if (!e || !addLit(P, c + 1, e)) return false;
            if (e == c + 1 && !addLit(P, c, c)) return false;
            c = e + 1;
            P->quoted = true;
        } else if (*c == '"') {
            const char *e = dqEnd(c, b);
            if (!e) return false;
            P->quoted = true;
            if (e == c + 1 && !addLit(P, c, c)) return false;
            for (const char *z = c + 1; z < e;) {
                if (*z == '\\' && z + 1 < e && strchr("\"\\$`", z[1])) {
                    if (!addLit(P, z + 1, z + 2)) return false;
                    z += 2;
                } else if (*z == '$') {
                    const char *ee;
                    if (!expand(cx, z, e, P, &ee)) return false;
                    z = ee;
                } else {
                    if (!addLit(P, z, z + 1)) return false;
                    z++;
                }
            }
            c = e + 1;
        } else if (*c == '\\' && c + 1 < b) {
            if (!addLit(P, c + 1, c + 2)) return false;
            c += 2;
        } else if (*c == '$') {
            const char *e;
            if (!expand(cx, c, b, P, &e)) return false;
            c = e;
        } else if (*c == '*' || *c == '?' || *c == '`') {
            return false;
        } else {
            if (!addLit(P, c, c + 1)) return false;
            c++;
        }
    }
    return true;
}

static bool numLit(const char *s, bool *real) {
    const char *c = s + (*s == '-');
    if (!isdigit((unsigned char)*c)) return false;
    while (isdigit((unsigned char)*c)) c++;
    *real = false;
    if (*c == '.' && isdigit((unsigned char)c[1])) {
        *real = true;
        c++;
        while (isdigit((unsigned char)*c)) c++;
    }
    return *c == '\0';
}

/* a word as one value: a number, a text, a name's value or a text built
 * of its parts */
static bool wordVal(SCx *cx, const char *a, const char *b, SBuf *o, EV *ev) {
    Parts *P = (Parts *)malloc(sizeof(Parts));
    if (!P) return false;
    bool ok = wordParts(cx, a, b, P);
    if (ok) {
        bool real;
        if (P->n == 0) {
            bput(o, "\"\"");
            *ev = (EV){ { SH_K_TEXT, SH_S_SCALAR }, -1, SH_P_PRIM };
        } else if (P->n == 1 && P->lit[0]) {
            if (!P->quoted && numLit(P->s[0], &real)) {
                bput(o, P->s[0]);
                *ev = (EV){ { real ? SH_K_REAL : SH_K_INT, SH_S_SCALAR }, -1, P->s[0][0] == '-' ? SH_P_UN : SH_P_PRIM };
            } else {
                putStr(o, P->s[0], P->s[0] + strlen(P->s[0]));
                *ev = (EV){ { SH_K_TEXT, SH_S_SCALAR }, -1, SH_P_PRIM };
            }
        } else if (P->n == 1) {
            bput(o, P->s[0]);
            *ev = P->ev[0];
        } else {
            for (int i = 0; i < P->n && ok; i++) {
                if (i) bput(o, " + ");
                if (P->lit[i]) putStr(o, P->s[i], P->s[i] + strlen(P->s[i]));
                else if (P->spread[i] || P->ev[i].t.shape == SH_S_LIST) bputf(o, "join(%s, \" \")", P->s[i]);
                else if (P->ev[i].t.k == SH_K_TEXT || P->ev[i].t.k == SH_K_NONE) {
                    if (P->ev[i].pr < SH_P_ADD) bputf(o, "(%s)", P->s[i]);
                    else bput(o, P->s[i]);
                } else ok = asType(o, P->s[i], P->ev[i], SH_K_TEXT, -1);
            }
            *ev = (EV){ { SH_K_TEXT, SH_S_SCALAR }, -1, SH_P_ADD };
        }
    }
    free(P);
    return ok && o->ok;
}

/* a word as `println`'s arguments, after `*na` others */
static bool wordPrint(SCx *cx, const char *a, const char *b, SBuf *o, int *na, bool space) {
    Parts *P = (Parts *)malloc(sizeof(Parts));
    if (!P) return false;
    bool ok = wordParts(cx, a, b, P);
    if (ok && space) {
        /* echo's words, a space between */
        if (P->n > 0 && P->lit[0] && *na > 0 && o->u > 0 && o->s[o->u - 1] == '"') {
            o->u--;
            o->s[o->u] = '\0';
            bput(o, " ");
            for (const char *z = P->s[0]; *z; z++) {
                if (*z == '"' || *z == '\\') bput(o, "\\");
                bputn(o, z, 1);
            }
            bput(o, "\"");
            memmove(&P->lit[0], &P->lit[1], sizeof(P->lit[0]) * (size_t)(P->n - 1));
            memmove(&P->spread[0], &P->spread[1], sizeof(P->spread[0]) * (size_t)(P->n - 1));
            memmove(P->s[0], P->s[1], sizeof(P->s[0]) * (size_t)(P->n - 1));
            memmove(&P->ev[0], &P->ev[1], sizeof(P->ev[0]) * (size_t)(P->n - 1));
            P->n--;
        } else if (*na > 0) {
            bput(o, ", \" \"");
            (*na)++;
        }
    }
    for (int i = 0; i < P->n && ok; i++) {
        if (*na) bput(o, ", ");
        (*na)++;
        if (P->lit[i]) putStr(o, P->s[i], P->s[i] + strlen(P->s[i]));
        else if (P->spread[i] || P->ev[i].t.shape == SH_S_LIST) bputf(o, "join(%s, \" \")", P->s[i]);
        else if (P->ev[i].t.k == SH_K_REAL && P->ev[i].places >= 0) bputf(o, "format_float(%s, %d)", P->s[i], P->ev[i].places);
        else if (P->ev[i].t.k == SH_K_BOOL) ok = false;
        else bput(o, P->s[i]);
    }
    free(P);
    return ok && o->ok;
}

/* ---- arithmetic: Bash's `(( ))` and `$(( ))`, and awk's numbers ---- */

typedef struct {
    const char *c, *b;
} Sc;

static void ws(Sc *s) { s->c = skipSp(s->c, s->b); }

static bool aOr(SCx *cx, Sc *s, SBuf *o, EV *ev, bool awk);

static void wrap(SBuf *o, const char *s, int pr, int need) {
    if (pr < need) bputf(o, "(%s)", s);
    else bput(o, s);
}

/* a value in arithmetic: a number, so a text is read as one */
static bool numOf(SBuf *o, const char *s, EV ev, bool awk) {
    if (ev.t.shape != SH_S_SCALAR) return false;
    if (ev.t.k == SH_K_TEXT) {
        bputf(o, awk ? "parse_float(%s)" : "parse_int(%s)", s);
        return o->ok;
    }
    bput(o, s);
    return o->ok;
}

static bool aPrim(SCx *cx, Sc *s, SBuf *o, EV *ev, bool awk) {
    ws(s);
    if (s->c >= s->b) return false;
    char c = *s->c;
    if (c == '(') {
        s->c++;
        char ib[EB];
        SBuf io;
        binit(&io, ib, sizeof(ib));
        if (cx->deep > 24) return false;
        cx->deep++;
        bool ok = aOr(cx, s, &io, ev, awk);
        cx->deep--;
        if (!ok) return false;
        ws(s);
        if (s->c >= s->b || *s->c != ')') return false;
        s->c++;
        bputf(o, "(%s)", ib);
        ev->pr = SH_P_PRIM;
        return o->ok;
    }
    if (isdigit((unsigned char)c) || (c == '.' && s->c + 1 < s->b && isdigit((unsigned char)s->c[1]))) {
        const char *e = s->c;
        bool real = false;
        while (e < s->b && (isdigit((unsigned char)*e) || *e == '.')) {
            if (*e == '.') real = true;
            e++;
        }
        bputn(o, s->c, (size_t)(e - s->c));
        *ev = (EV){ { real ? SH_K_REAL : SH_K_INT, SH_S_SCALAR }, -1, SH_P_PRIM };
        s->c = e;
        return o->ok;
    }
    if (c == '$') {
        const char *e = NULL;
        if (s->c + 1 < s->b && (s->c[1] == '(' || s->c[1] == '{')) e = dollarEnd(s->c, s->b);
        else if (s->c + 1 < s->b && (identStart(s->c[1]) || isdigit((unsigned char)s->c[1]))) {
            e = s->c + 2;
            if (identStart(s->c[1]))
                while (e < s->b && wordCh(*e)) e++;
        }
        if (!e) return false;
        Parts *P = (Parts *)malloc(sizeof(Parts));
        if (!P) return false;
        P->n = 0;
        P->quoted = false;
        const char *ee;
        bool ok = expand(cx, s->c, e, P, &ee) && P->n == 1 && !P->lit[0];
        if (ok) {
            EV pv = P->ev[0];
            if (pv.t.k == SH_K_BOOL) {
                bput(o, P->s[0]);
                *ev = pv;
            } else {
                ok = numOf(o, P->s[0], pv, awk);
                *ev = pv;
                if (pv.t.k == SH_K_TEXT) ev->t.k = awk ? SH_K_REAL : SH_K_INT;
                ev->pr = pv.t.k == SH_K_TEXT ? SH_P_PRIM : pv.pr;
            }
            if (pv.t.k == SH_K_NONE && cx->typesOnly) ev->t.k = SH_K_INT;
        }
        free(P);
        s->c = e;
        return ok && o->ok;
    }
    if (identStart(c) && !awk) {
        const char *na = s->c, *ne = na;
        while (ne < s->b && wordCh(*ne)) ne++;
        SVar *v = findV(cx, na, ne);
        s->c = ne;
        if (!v && !cx->typesOnly) return false;
        if (v) {
            noteUse(cx, v);
            if (cx->typesOnly) v->arith = true;
        }
        if (s->c < s->b && *s->c == '[') {
            int d = 0;
            const char *cl = NULL;
            for (const char *z = s->c; z < s->b && !cl; z++) {
                if (*z == '[') d++;
                else if (*z == ']' && --d == 0) cl = z;
            }
            if (!cl) return false;
            char ib[EB];
            SBuf io;
            binit(&io, ib, sizeof(ib));
            EV kv;
            bool map = v && (v->shape == SH_S_MAP || (v->shape < 0 && cx->typesOnly));
            if (map) {
                if (!wordVal(cx, s->c + 1, cl, &io, &kv)) return false;
                if (cx->typesOnly && v->shape < 0 && kv.t.k == SH_K_TEXT) v->shape = SH_S_MAP;
                bputf(o, "get(%.*s, %s, 0)", (int)(ne - na), na, ib);
                cx->forms |= SH_F_DEFAULT;
            } else {
                if (!arith(cx, s->c + 1, cl, &io, &kv, false)) return false;
                bputf(o, "%.*s[%s]", (int)(ne - na), na, ib);
            }
            s->c = cl + 1;
            ST et = v ? v->t : (ST){ SH_K_INT, SH_S_SCALAR };
            *ev = (EV){ { et.k == SH_K_NONE ? SH_K_INT : et.k, SH_S_SCALAR }, -1, SH_P_PRIM };
            if (!cx->typesOnly && et.k != SH_K_INT && et.k != SH_K_REAL) return false;
            return o->ok;
        }
        EV vv = { v ? v->t : (ST){ SH_K_NONE, SH_S_SCALAR }, v ? v->places : -1, SH_P_PRIM };
        char nb[64];
        snprintf(nb, sizeof(nb), "%.*s", (int)(ne - na), na);
        if (vv.t.k == SH_K_BOOL) return false;
        if (!numOf(o, nb, vv, false)) return false;
        *ev = vv;
        if (vv.t.k == SH_K_TEXT || vv.t.k == SH_K_NONE) ev->t.k = SH_K_INT;
        return o->ok;
    }
    return false;
}

static bool aUn(SCx *cx, Sc *s, SBuf *o, EV *ev, bool awk) {
    if (pscalStackLow()) return false;
    ws(s);
    if (s->c < s->b && (*s->c == '!' || *s->c == '-') && !(s->c + 1 < s->b && (s->c[1] == '=' || s->c[1] == '-'))) {
        char op = *s->c++;
        char ib[EB];
        SBuf io;
        binit(&io, ib, sizeof(ib));
        if (cx->deep > 24) return false;
        cx->deep++;
        bool ok = aUn(cx, s, &io, ev, awk);
        cx->deep--;
        if (!ok) return false;
        bputn(o, &op, 1);
        wrap(o, ib, ev->pr, SH_P_UN);
        if (op == '!') ev->t = (ST){ SH_K_BOOL, SH_S_SCALAR };
        ev->pr = SH_P_UN;
        return o->ok;
    }
    return aPrim(cx, s, o, ev, awk);
}

static bool atOp(Sc *s, const char *op) {
    size_t n = strlen(op);
    if ((size_t)(s->b - s->c) < n || strncmp(s->c, op, n) != 0) return false;
    if (s->c + n < s->b && strchr("=&|", s->c[n]) && !(op[0] == '=' || op[0] == '!' || op[0] == '<' || op[0] == '>'))
        return false;
    if (n == 1 && (op[0] == '<' || op[0] == '>' || op[0] == '!') && s->c + 1 < s->b && s->c[1] == '=') return false;
    if (n == 1 && (op[0] == '+' || op[0] == '-') && s->c + 1 < s->b && (s->c[1] == op[0] || s->c[1] == '='))
        return false;
    if (n == 1 && (op[0] == '*' || op[0] == '/' || op[0] == '%') && s->c + 1 < s->b && s->c[1] == '=') return false;
    return true;
}

static bool aBin(SCx *cx, Sc *s, SBuf *o, EV *ev, bool awk, int level) {
    if (pscalStackLow()) return false;
    static const char *const kOps[][7] = {
        { "||", NULL }, { "&&", NULL }, { "==", "!=", "<=", ">=", "<", ">", NULL }, { "+", "-", NULL },
        { "*", "/", "%", NULL },
    };
    if (level > 4) return aUn(cx, s, o, ev, awk);
    char lb[EB];
    SBuf l;
    binit(&l, lb, sizeof(lb));
    if (!aBin(cx, s, &l, ev, awk, level + 1)) return false;
    for (;;) {
        ws(s);
        const char *op = NULL;
        for (int i = 0; kOps[level][i]; i++)
            if (atOp(s, kOps[level][i])) {
                op = kOps[level][i];
                break;
            }
        if (!op) break;
        s->c += strlen(op);
        char rb[EB];
        SBuf r;
        binit(&r, rb, sizeof(rb));
        EV rv;
        if (!aBin(cx, s, &r, &rv, awk, level + 1)) return false;
        int pr = level + 1;
        char nb[EB * 2 + 32];
        SBuf nx;
        binit(&nx, nb, sizeof(nb));
        wrap(&nx, lb, ev->pr, pr);
        const char *aop = op;
        if (!awk && op[0] == '/' && ev->t.k == SH_K_INT && rv.t.k == SH_K_INT) aop = "div";
        bputf(&nx, " %s ", aop);
        wrap(&nx, rb, rv.pr, pr + 1);
        if (level <= 2) ev->t = (ST){ SH_K_BOOL, SH_S_SCALAR };
        else if (ev->t.k == SH_K_REAL || rv.t.k == SH_K_REAL || (awk && op[0] == '/')) ev->t = (ST){ SH_K_REAL, SH_S_SCALAR };
        else ev->t = (ST){ SH_K_INT, SH_S_SCALAR };
        ev->pr = pr;
        ev->places = -1;
        binit(&l, lb, sizeof(lb));
        bput(&l, nb);
        if (!nx.ok) return false;
    }
    bput(o, lb);
    return l.ok && o->ok;
}

static bool aOr(SCx *cx, Sc *s, SBuf *o, EV *ev, bool awk) { return aBin(cx, s, o, ev, awk, 0); }

static bool arith(SCx *cx, const char *a, const char *b, SBuf *o, EV *ev, bool awk) {
    Sc s = { a, b };
    cx->num++;
    bool ok = aOr(cx, &s, o, ev, awk);
    cx->num--;
    if (!ok) return false;
    ws(&s);
    return s.c == s.b;
}

/* ---- command substitutions ---- */

/* `awk "BEGIN { printf \"%.1f\", E }"` and `awk "BEGIN { print E }"` */
static bool awkSub(SCx *cx, const char *a, const char *b, SBuf *o, EV *ev) {
    a = skipSp(a, b);
    char pb[EB];
    size_t pn = 0;
    if (a < b && *a == '"') {
        const char *e = dqEnd(a, b);
        if (!e || skipSp(e + 1, b) != b) return false;
        for (const char *z = a + 1; z < e && pn + 1 < sizeof(pb); z++) {
            if (*z == '\\' && z + 1 < e && strchr("\"\\`", z[1])) z++;
            pb[pn++] = *z;
        }
    } else if (a < b && *a == '\'') {
        const char *e = sqEnd(a, b);
        if (!e || skipSp(e + 1, b) != b) return false;
        for (const char *z = a + 1; z < e && pn + 1 < sizeof(pb); z++) pb[pn++] = *z;
    } else return false;
    pb[pn] = '\0';
    const char *c = skipSp(pb, pb + pn), *pe = pb + pn;
    if (strncmp(c, "BEGIN", 5) != 0) return false;
    c = skipSp(c + 5, pe);
    if (c >= pe || *c != '{') return false;
    const char *close = pe;
    while (close > c && (close[-1] == ' ' || close[-1] == '\t' || close[-1] == ';')) close--;
    if (close <= c || close[-1] != '}') return false;
    close--;
    while (close > c && (close[-1] == ' ' || close[-1] == ';')) close--;
    c = skipSp(c + 1, close);
    int places = -1;
    if (strncmp(c, "printf", 6) == 0) {
        c = skipSp(c + 6, close);
        if (c >= close || *c != '"') return false;
        const char *fe = memchr(c + 1, '"', (size_t)(close - c - 1));
        if (!fe) return false;
        int p = -1, w = 0;
        char tail[8] = "";
        if (sscanf(c + 1, "%%.%df%n", &p, &w) != 1 || p < 0 || p > 9) return false;
        snprintf(tail, sizeof(tail), "%.*s", (int)(fe - (c + 1 + w)), c + 1 + w);
        if (tail[0] && strcmp(tail, "\\n") != 0) return false;
        places = p;
        c = skipSp(fe + 1, close);
        if (c >= close || *c != ',') return false;
        c++;
    } else if (strncmp(c, "print", 5) == 0) {
        c += 5;
    } else return false;
    char eb[EB];
    SBuf eo;
    binit(&eo, eb, sizeof(eb));
    if (!arith(cx, c, close, &eo, ev, true)) return false;
    /* `print ($m > $best)`: the test without its parentheses */
    if (eo.u > 2 && eb[0] == '(' && eb[eo.u - 1] == ')') {
        int d = 0;
        size_t q = 0;
        for (; q < eo.u; q++) {
            if (eb[q] == '(') d++;
            else if (eb[q] == ')' && --d == 0) break;
        }
        if (q == eo.u - 1) {
            memmove(eb, eb + 1, eo.u - 2);
            eb[eo.u - 2] = '\0';
            eo.u -= 2;
            ev->pr = ev->t.k == SH_K_BOOL ? SH_P_CMP : SH_P_ADD;
        }
    }
    if (ev->t.k == SH_K_INT) ev->t.k = SH_K_REAL;
    if (places >= 0 && ev->t.k != SH_K_REAL) return false;
    ev->places = places;
    bput(o, eb);
    cx->forms |= SH_F_AWK;
    return o->ok;
}

/* `echo "${t[$c]:-0} + $q * $p" | bc`: the sum on `Real`s (a model tester's round 1339) */
static bool bcSub(SCx *cx, const Tok *w, bool lib, SBuf *o, EV *ev) {
    const char *a = w->a, *b = w->b;
    if (b - a < 3 || (*a != '"' && *a != '\'') || b[-1] != *a) return false;
    a++;
    b--;
    for (const char *z = a; z < b; z++)
        if (*z == '"' || *z == '\'' || *z == '\\' || *z == ';' || *z == '^' || *z == '=' ||
            /* without `-l`, `bc` divides to whole numbers: `7 / 2` is 3 */
            (!lib && (*z == '/' || *z == '%')))
            return false;
    if (!arith(cx, a, b, o, ev, true)) return false;
    cx->forms |= SH_F_BC;
    return o->ok;
}

/* `$(printf '%.2f' "$x")`: the text it prints */
static bool printfSub(SCx *cx, Tok *t, int n, SBuf *o, EV *ev) {
    if (n != 3 || t[1].k != SH_T_WORD || t[2].k != SH_T_WORD) return false;
    const char *fa = t[1].a, *fb = t[1].b;
    if (fb - fa < 4 || (*fa != '\'' && *fa != '"') || fb[-1] != *fa) return false;
    fa++;
    fb--;
    char vb[EB];
    SBuf vo;
    binit(&vo, vb, sizeof(vb));
    EV v;
    if (!wordVal(cx, t[2].a, t[2].b, &vo, &v)) return false;
    int places = -1;
    if (fb - fa == 4 && fa[0] == '%' && fa[1] == '.' && isdigit((unsigned char)fa[2]) && fa[3] == 'f') places = fa[2] - '0';
    else if (!(fb - fa == 2 && fa[0] == '%' && (fa[1] == 'd' || fa[1] == 's'))) return false;
    if (places >= 0) {
        if (v.t.k == SH_K_TEXT) bputf(o, "format_float(parse_float(%s), %d)", vb, places);
        else if (v.t.k == SH_K_INT) bputf(o, "format_float(real(%s), %d)", vb, places);
        else if (v.t.k == SH_K_REAL || (cx->typesOnly && v.t.k == SH_K_NONE)) bputf(o, "format_float(%s, %d)", vb, places);
        else return false;
    } else if (!asType(o, vb, v, SH_K_TEXT, -1)) return false;
    *ev = (EV){ { SH_K_TEXT, SH_S_SCALAR }, -1, SH_P_PRIM };
    cx->forms |= SH_F_PRINTF;
    return o->ok;
}

/* the value a `$(...)` gives */
static bool cmdSub(SCx *cx, const char *a, const char *b, SBuf *o, EV *ev) {
    trimSp(&a, &b);
    if (b - a > 4 && strncmp(a, "awk ", 4) == 0) return awkSub(cx, a + 4, b, o, ev);
    Tok t[MAXTOK];
    int n = tokenize(a, b, t, MAXTOK);
    if (n <= 0) return false;
    /* `printf '%s\n' "${!m[@]}" | sort`, `echo "${xs[@]}" | tr ' ' '\n' | sort` */
    int pipe = -1;
    for (int i = 0; i < n; i++)
        if (t[i].k == SH_T_PIPE) {
            pipe = i;
            break;
        }
    if (pipe == 2 && tokIs(&t[0], "echo") && tokIs(&t[3], "bc") && (n == 4 || (n == 5 && tokIs(&t[4], "-l"))))
        return bcSub(cx, &t[1], n == 5, o, ev);
    if (pipe < 0 && tokIs(&t[0], "printf")) return printfSub(cx, t, n, o, ev);
    if (pipe > 0) {
        int last = n;
        for (int i = n - 1; i > pipe; i--)
            if (t[i].k == SH_T_PIPE) {
                last = i;
                break;
            }
        int sa = last == n ? pipe + 1 : last + 1;
        if (!tokIs(&t[sa], "sort")) return false;
        bool desc = false;
        for (int i = sa + 1; i < n; i++) {
            if (tokIs(&t[i], "-r") || tokIs(&t[i], "-rn") || tokIs(&t[i], "-nr")) desc = true;
            else if (!tokIs(&t[i], "-n")) return false;
        }
        if (last != n) {
            /* `| tr ' ' '\n'` between */
            if (!(last - pipe == 4 && tokIs(&t[pipe + 1], "tr"))) return false;
        }
        int w = -1;
        if (tokIs(&t[0], "printf") && pipe == 3) w = 2;
        else if (tokIs(&t[0], "echo") && pipe == 2) w = 1;
        if (w < 0 || t[w].k != SH_T_WORD) return false;
        char lb[EB];
        SBuf lo;
        binit(&lo, lb, sizeof(lb));
        EV lv;
        Parts *P = (Parts *)malloc(sizeof(Parts));
        if (!P) return false;
        bool ok = wordParts(cx, t[w].a, t[w].b, P) && P->n == 1 && !P->lit[0] && P->ev[0].t.shape == SH_S_LIST;
        if (ok) {
            bput(&lo, P->s[0]);
            lv = P->ev[0];
        }
        free(P);
        if (!ok) return false;
        bputf(o, "%s(%s)", desc ? "sorted_desc" : "sorted", lb);
        *ev = lv;
        ev->pr = SH_P_PRIM;
        cx->forms |= SH_F_SORT;
        return o->ok;
    }
    if (t[0].k != SH_T_WORD) return false;
    SFn *f = findF(cx, t[0].a, t[0].b);
    if (f) {
        bputf(o, "%s(", f->name);
        for (int i = 1; i < n; i++) {
            if (t[i].k != SH_T_WORD) return false;
            char ab[EB];
            SBuf ao;
            binit(&ao, ab, sizeof(ab));
            EV av;
            if (!wordVal(cx, t[i].a, t[i].b, &ao, &av)) return false;
            if (i > 1) bput(o, ", ");
            int pi = f->pvar[i - 1];
            if (pi >= 0 && cx->typesOnly) cx->v[pi].as |= kBit(av.t.k);
            if (pi >= 0 && !cx->typesOnly) {
                if (!asType(o, ab, av, cx->v[pi].t.k, -1)) return false;
            } else bput(o, ab);
        }
        bput(o, ")");
        *ev = (EV){ f->ret, f->retPlaces, SH_P_PRIM };
        if (!cx->typesOnly && f->ret.k == SH_K_NONE) return false;
        return o->ok;
    }
    return false;
}

/* ---- tests: `[ ... ]` and `[[ ... ]]` ---- */

typedef struct {
    Tok *t;
    int i, n;
    bool dbl;
} Ts;

static bool tOr(SCx *cx, Ts *s, SBuf *o, int *pr);

static bool isNumWord(SCx *cx, const Tok *w, SBuf *o, EV *ev) { return wordVal(cx, w->a, w->b, o, ev); }

static bool tPrim(SCx *cx, Ts *s, SBuf *o, int *pr) {
    if (pscalStackLow()) return false;
    if (s->i >= s->n) return false;
    Tok *t = s->t;
    if (tokIs(&t[s->i], "!")) {
        s->i++;
        char ib[EB];
        SBuf io;
        binit(&io, ib, sizeof(ib));
        int ip;
        if (!tPrim(cx, s, &io, &ip)) return false;
        bput(o, "!");
        wrap(o, ib, ip, SH_P_UN);
        *pr = SH_P_UN;
        return o->ok;
    }
    if (t[s->i].k == SH_T_LP || tokIs(&t[s->i], "(")) {
        s->i++;
        char ib[EB];
        SBuf io;
        binit(&io, ib, sizeof(ib));
        int ip;
        if (cx->deep > 24) return false;
        cx->deep++;
        bool ok = tOr(cx, s, &io, &ip);
        cx->deep--;
        if (!ok) return false;
        if (s->i >= s->n || t[s->i].k != SH_T_RP) return false;
        s->i++;
        bputf(o, "(%s)", ib);
        *pr = SH_P_PRIM;
        return o->ok;
    }
    if (t[s->i].k != SH_T_WORD) return false;
    char ab[EB], bb[EB];
    SBuf ao, bo;
    binit(&ao, ab, sizeof(ab));
    binit(&bo, bb, sizeof(bb));
    EV av, bv;
    const Tok *w = &t[s->i];
    if ((spanIs(w->a, w->b, "-z") || spanIs(w->a, w->b, "-n") || spanIs(w->a, w->b, "-f") ||
         spanIs(w->a, w->b, "-e")) &&
        s->i + 1 < s->n && t[s->i + 1].k == SH_T_WORD) {
        char op = w->a[1];
        s->i++;
        if (!isNumWord(cx, &t[s->i++], &ao, &av)) return false;
        cx->forms |= SH_F_TEST;
        if (op == 'z' || op == 'n') {
            if (av.t.k != SH_K_TEXT && !(cx->typesOnly && av.t.k == SH_K_NONE)) return false;
            wrap(o, ab, av.pr, SH_P_CMP + 1);
            bput(o, op == 'z' ? " == \"\"" : " != \"\"");
            *pr = SH_P_CMP;
        } else {
            bputf(o, "file_exists(%s)", ab);
            *pr = SH_P_PRIM;
        }
        return o->ok;
    }
    s->i++;
    bool numOp = false;
    if (s->i < s->n && t[s->i].k == SH_T_WORD)
        for (const char *const *q = (const char *const[]){ "-eq", "-ne", "-lt", "-le", "-gt", "-ge", NULL }; *q; q++)
            if (spanIs(t[s->i].a, t[s->i].b, *q)) numOp = true;
    cx->num += numOp;
    bool okw = isNumWord(cx, w, &ao, &av);
    cx->num -= numOp;
    if (!okw) return false;
    if (s->i >= s->n || t[s->i].k != SH_T_WORD) {
        /* `[ "$s" ]`: not empty */
        if (av.t.k != SH_K_TEXT) return false;
        wrap(o, ab, av.pr, SH_P_CMP + 1);
        bput(o, " != \"\"");
        *pr = SH_P_CMP;
        return o->ok;
    }
    const Tok *op = &t[s->i];
    static const char *const kNum[][2] = { { "-eq", "==" }, { "-ne", "!=" }, { "-lt", "<" },
                                           { "-le", "<=" }, { "-gt", ">" },  { "-ge", ">=" } };
    for (size_t k = 0; k < sizeof(kNum) / sizeof(kNum[0]); k++)
        if (spanIs(op->a, op->b, kNum[k][0])) {
            s->i++;
            cx->num++;
            bool okb = s->i < s->n && t[s->i].k == SH_T_WORD && isNumWord(cx, &t[s->i++], &bo, &bv);
            cx->num--;
            if (!okb) return false;
            char na[EB], nb2[EB];
            SBuf nao, nbo;
            binit(&nao, na, sizeof(na));
            binit(&nbo, nb2, sizeof(nb2));
            if (!numOf(&nao, ab, av, false) || !numOf(&nbo, bb, bv, false)) return false;
            wrap(o, na, av.t.k == SH_K_TEXT ? SH_P_PRIM : av.pr, SH_P_CMP + 1);
            bputf(o, " %s ", kNum[k][1]);
            wrap(o, nb2, bv.t.k == SH_K_TEXT ? SH_P_PRIM : bv.pr, SH_P_CMP + 1);
            *pr = SH_P_CMP;
            cx->forms |= SH_F_TEST;
            return o->ok;
        }
    if (spanIs(op->a, op->b, "=~") && s->dbl) {
        s->i++;
        if (s->i >= s->n || t[s->i].k != SH_T_WORD) return false;
        const char *ra = t[s->i].a, *rb;
        if (*ra == '\'' || *ra == '"') {
            rb = t[s->i++].b;
            if (rb - ra < 2 || rb[-1] != *ra) return false;
            ra++;
            rb--;
        } else {
            /* `^[0-9]+(\.[0-9]+)?$`: its `(` split it into tokens; it ends at a space */
            const char *lim = t[s->n - 1].b;
            rb = ra;
            while (rb < lim && *rb != ' ' && *rb != '\t') rb++;
            while (s->i < s->n && t[s->i].a < rb) s->i++;
        }
        if (av.t.k != SH_K_TEXT && !(cx->typesOnly && av.t.k == SH_K_NONE)) return false;
        if (spanIs(ra, rb, "^[0-9]+$") || spanIs(ra, rb, "^[[:digit:]]+$")) {
            bputf(o, "is_digit(%s)", ab);
            *pr = SH_P_PRIM;
        } else if (spanIs(ra, rb, "^[0-9]+(\\.[0-9]+)?$") || spanIs(ra, rb, "^[0-9]+([.][0-9]+)?$")) {
            bputf(o, "is_digit(%s) || (length(split(%s, \".\")) == 2 && is_digit(split(%s, \".\")[0]) && "
                     "is_digit(split(%s, \".\")[1]))", ab, ab, ab, ab);
            *pr = SH_P_OR;
            cx->forms |= SH_F_DECIMAL;
            return o->ok;
        } else if (spanIs(ra, rb, "^-?[0-9]+$")) {
            bputf(o, "is_digit(%s) || (starts_with(%s, \"-\") && is_digit(%s[1..]))", ab, ab, ab);
            *pr = SH_P_OR;
        } else return false;
        cx->forms |= SH_F_REGEX;
        return o->ok;
    }
    bool eq = spanIs(op->a, op->b, "=") || spanIs(op->a, op->b, "=="), ne = spanIs(op->a, op->b, "!=");
    bool lt = s->dbl && (spanIs(op->a, op->b, "<") || spanIs(op->a, op->b, ">"));
    if (!(eq || ne || lt)) return false;
    s->i++;
    if (s->i >= s->n || t[s->i].k != SH_T_WORD || !isNumWord(cx, &t[s->i++], &bo, &bv)) return false;
    /* a number against a number: a text of digits beside an `Int` */
    if (av.t.k == SH_K_INT && bv.t.k == SH_K_TEXT && bb[0] == '"') {
        bool real;
        char raw[64];
        snprintf(raw, sizeof(raw), "%.*s", (int)strlen(bb) - 2, bb + 1);
        if (!numLit(raw, &real)) return false;
        binit(&bo, bb, sizeof(bb));
        bput(&bo, raw);
        bv.t.k = SH_K_INT;
    }
    if (!cx->typesOnly && av.t.k != bv.t.k) return false;
    wrap(o, ab, av.pr, SH_P_CMP + 1);
    bputf(o, " %s ", eq ? "==" : ne ? "!=" : (op->a[0] == '<' ? "<" : ">"));
    wrap(o, bb, bv.pr, SH_P_CMP + 1);
    *pr = SH_P_CMP;
    cx->forms |= SH_F_TEST;
    return o->ok;
}

static bool tAnd(SCx *cx, Ts *s, SBuf *o, int *pr) {
    char lb[EB];
    SBuf l;
    binit(&l, lb, sizeof(lb));
    if (!tPrim(cx, s, &l, pr)) return false;
    while (s->i < s->n && (s->t[s->i].k == SH_T_AND || tokIs(&s->t[s->i], "-a"))) {
        s->i++;
        char rb[EB];
        SBuf r;
        binit(&r, rb, sizeof(rb));
        int rp;
        if (!tPrim(cx, s, &r, &rp)) return false;
        char nb[EB * 2];
        SBuf nx;
        binit(&nx, nb, sizeof(nb));
        wrap(&nx, lb, *pr, SH_P_AND);
        bput(&nx, " && ");
        wrap(&nx, rb, rp, SH_P_AND + 1);
        binit(&l, lb, sizeof(lb));
        bput(&l, nb);
        *pr = SH_P_AND;
    }
    bput(o, lb);
    return l.ok && o->ok;
}

static bool tOr(SCx *cx, Ts *s, SBuf *o, int *pr) {
    char lb[EB];
    SBuf l;
    binit(&l, lb, sizeof(lb));
    if (!tAnd(cx, s, &l, pr)) return false;
    while (s->i < s->n && (s->t[s->i].k == SH_T_OR || tokIs(&s->t[s->i], "-o"))) {
        s->i++;
        char rb[EB];
        SBuf r;
        binit(&r, rb, sizeof(rb));
        int rp;
        if (!tAnd(cx, s, &r, &rp)) return false;
        char nb[EB * 2];
        SBuf nx;
        binit(&nx, nb, sizeof(nb));
        wrap(&nx, lb, *pr, SH_P_OR);
        bput(&nx, " || ");
        wrap(&nx, rb, rp, SH_P_OR + 1);
        binit(&l, lb, sizeof(lb));
        bput(&l, nb);
        *pr = SH_P_OR;
    }
    bput(o, lb);
    return l.ok && o->ok;
}

static bool testSpan(SCx *cx, const char *a, const char *b, bool dbl, SBuf *o, int *pr) {
    Tok t[MAXTOK];
    int n = tokenize(a, b, t, MAXTOK);
    if (n <= 0) return false;
    /* `[[ ... ]]`'s `(`: a group */
    Ts s = { t, 0, n, dbl };
    if (!tOr(cx, &s, o, pr)) return false;
    return s.i == n;
}

/* ---- commands ---- */

static bool xlList(SCx *cx, Tok *t, int i, int j, SBuf *o, int *opens);

static int compoundEnd(Tok *t, int i, int j);

/* `is_whole "$qty"`: a call of the program's test function */
static bool predCall(SCx *cx, SFn *f, Tok *t, int i, int j, SBuf *o, int *pr) {
    bputf(o, "%s(", f->name);
    for (int k = i; k < j; k++) {
        if (t[k].k != SH_T_WORD || k - i >= 9) return false;
        char ab[EB];
        SBuf ao;
        binit(&ao, ab, sizeof(ab));
        EV av;
        if (!wordVal(cx, t[k].a, t[k].b, &ao, &av)) return false;
        if (k > i) bput(o, ", ");
        int pi = f->pvar[k - i];
        if (pi >= 0 && cx->typesOnly) cx->v[pi].as |= kBit(av.t.k);
        if (pi >= 0 && !cx->typesOnly) {
            if (!asType(o, ab, av, cx->v[pi].t.k, -1)) return false;
        } else bput(o, ab);
    }
    bput(o, ")");
    *pr = SH_P_PRIM;
    cx->forms |= SH_F_PRED;
    return o->ok;
}

/* a command as a condition: a test, `(( ))`, `! cmd`, `true` */
static bool condOf(SCx *cx, Tok *t, int i, int j, SBuf *o, int *pr) {
    if (pscalStackLow()) return false;
    if (j - i == 1 && t[i].k == SH_T_ARITH) {
        EV ev;
        char ab[EB];
        SBuf ao;
        binit(&ao, ab, sizeof(ab));
        if (!arith(cx, t[i].a, t[i].b, &ao, &ev, false)) return false;
        cx->forms |= SH_F_ARITH;
        if (ev.t.k == SH_K_BOOL || (cx->typesOnly && ev.t.k == SH_K_NONE)) {
            bput(o, ab);
            *pr = ev.pr;
        } else {
            wrap(o, ab, ev.pr, SH_P_CMP + 1);
            bput(o, " != 0");
            *pr = SH_P_CMP;
        }
        return o->ok;
    }
    if (j - i == 1 && t[i].k == SH_T_DBRACK) return testSpan(cx, t[i].a, t[i].b, true, o, pr);
    /* `! a || b` is `(! a) || b`, and `a || b && c` is `(a || b) && c`: Bash's
     * `&&` and `||` bind alike, from the left (a model tester's round 1339) */
    {
        int last = -1;
        for (int k = i; k < j; k++) {
            if (tokIs(&t[k], "{")) {
                int e = compoundEnd(t, k, j);
                if (e < 0) return false;
                k = e - 1;
                continue;
            }
            if (t[k].k == SH_T_AND || t[k].k == SH_T_OR) last = k;
        }
        if (last > i) {
            char lb[EB], rb[EB];
            SBuf lo, ro;
            binit(&lo, lb, sizeof(lb));
            binit(&ro, rb, sizeof(rb));
            int lp, rp;
            if (!condOf(cx, t, i, last, &lo, &lp) || !condOf(cx, t, last + 1, j, &ro, &rp)) return false;
            int need = t[last].k == SH_T_AND ? SH_P_AND : SH_P_OR;
            wrap(o, lb, lp, need);
            bput(o, t[last].k == SH_T_AND ? " && " : " || ");
            wrap(o, rb, rp, need + 1);
            *pr = need;
            return o->ok;
        }
    }
    if (j - i >= 2 && tokIs(&t[i], "[") && tokIs(&t[j - 1], "]")) {
        if (!testSpan(cx, t[i + 1].a, t[j - 2].b, false, o, pr)) return false;
        return true;
    }
    if (j - i >= 2 && tokIs(&t[i], "!")) {
        char ib[EB];
        SBuf io;
        binit(&io, ib, sizeof(ib));
        int ip;
        if (!condOf(cx, t, i + 1, j, &io, &ip)) return false;
        bput(o, "!");
        wrap(o, ib, ip, SH_P_UN);
        *pr = SH_P_UN;
        return o->ok;
    }
    if (j - i == 1 && (tokIs(&t[i], "true") || tokIs(&t[i], "false"))) {
        bputn(o, t[i].a, (size_t)(t[i].b - t[i].a));
        *pr = SH_P_PRIM;
        return o->ok;
    }
    if (t[i].k == SH_T_WORD) {
        SFn *f = findF(cx, t[i].a, t[i].b);
        if (f && f->pred) return predCall(cx, f, t, i + 1, j, o, pr);
    }
    return false;
}

/* `x=v`: its `let` the first time, `x = v;` after */
static bool assignTo(SCx *cx, SVar *v, const char *val, EV ev, SBuf *o, bool local) {
    if (cx->typesOnly) {
        if (!v->seen) {
            v->seen = true;
            v->firstLine = cx->line;
            v->firstDepth = cx->L[cx->line].inDepth;
        }
        v->as |= kBit(ev.t.k);
        if (ev.t.shape != SH_S_SCALAR) v->shape = ev.t.shape;
        else if (v->shape < 0) v->shape = SH_S_SCALAR;
        if (ev.t.k == SH_K_REAL && ev.places >= 0) v->places = ev.places;
        (void)local;
    }
    char vb[EB];
    SBuf vo;
    binit(&vo, vb, sizeof(vb));
    if (v->t.shape == SH_S_SCALAR && ev.t.shape == SH_S_SCALAR) {
        if (!asType(&vo, val, ev, v->t.k, v->places)) return false;
    } else bput(&vo, val);
    bool let = !cx->typesOnly && !v->declared && (!v->loopVar || v->firstLine == cx->line);
    if (let) {
        char tt[48];
        if (!typeText(v->t, tt, sizeof(tt))) return false;
        bputf(o, "let %s: %s = %s;", v->name, tt, vb);
        v->declared = true;
    } else bputf(o, "%s = %s;", v->name, vb);
    noteUse(cx, v);
    cx->forms |= SH_F_ASSIGN;
    return o->ok;
}

/* `sort`'s options for `key value` lines: the value's field numeric, in
 * order or reversed, ties by the key; -1 when they say anything else */
static int sortPairs(Tok *t, int i, int j, bool *rev) {
    bool num = false, key2 = false;
    *rev = false;
    for (int k = i; k < j; k++) {
        if (t[k].k != SH_T_WORD || t[k].a[0] != '-') return -1;
        const char *z = t[k].a + 1, *e = t[k].b;
        if (z < e && *z == 'k') {
            z++;
            if (z == e && k + 1 < j) {
                k++;
                z = t[k].a;
                e = t[k].b;
            }
            int f = hintNumber(&z, e);
            if (z < e && *z == ',') {
                z++;
                if (hintNumber(&z, e) != f) return -1;
            }
            bool kn = false, kr = false;
            for (; z < e; z++) {
                if (*z == 'n' || *z == 'g') kn = true;
                else if (*z == 'r') kr = true;
                else return -1;
            }
            if (f == 2) {
                key2 = true;
                num |= kn;
                *rev |= kr;
            } else if (f != 1 || kr || kn) return -1;
            continue;
        }
        for (; z < e; z++) {
            if (*z == 'n' || *z == 'g') num = true;
            else if (*z == 'r') *rev = true;
            else return -1;
        }
    }
    return key2 && num ? 1 : -1;
}

/* `top=$(for c in "${!m[@]}"; do echo "$c ${m[$c]}"; done | sort -k2,2nr -k1,1 | head -n1)`
 * and `... | paste -sd, - | sed 's/,/, /g'`: the key with the largest value, and
 * all of them in order (a model tester's round 1339); -1 when it is not that */
static int pairsAssign(SCx *cx, SVar *v, const char *a, const char *b, SBuf *o) {
    Tok t[MAXTOK];
    int n = tokenize(a, b, t, MAXTOK);
    if (n < 15 || !tokIs(&t[0], "for") || t[1].k != SH_T_WORD || !isIdentSpan(t[1].a, t[1].b) || !tokIs(&t[2], "in") ||
        t[3].k != SH_T_WORD || t[4].k != SH_T_SEMI || !tokIs(&t[5], "do") || !tokIs(&t[6], "echo") || t[7].k != SH_T_WORD ||
        t[8].k != SH_T_SEMI || !tokIs(&t[9], "done") || t[10].k != SH_T_PIPE || !tokIs(&t[11], "sort"))
        return -1;
    char K[48];
    if (t[1].b - t[1].a >= 40) return -1;
    snprintf(K, sizeof(K), "%.*s", (int)(t[1].b - t[1].a), t[1].a);
    const char *wa = t[3].a, *wb = t[3].b;
    if (wb - wa > 2 && *wa == '"' && wb[-1] == '"') {
        wa++;
        wb--;
    }
    if (wb - wa < 8 || strncmp(wa, "${!", 3) != 0 || strncmp(wb - 4, "[@]}", 4) != 0) return -1;
    const char *ma = wa + 3, *mb = wb - 4;
    if (!isIdentSpan(ma, mb) || mb - ma >= 40) return -1;
    char want[160], want2[160];
    snprintf(want, sizeof(want), "\"$%s ${%.*s[$%s]}\"", K, (int)(mb - ma), ma, K);
    snprintf(want2, sizeof(want2), "\"${%s} ${%.*s[$%s]}\"", K, (int)(mb - ma), ma, K);
    if (!spanIs(t[7].a, t[7].b, want) && !spanIs(t[7].a, t[7].b, want2)) return -1;
    int k = 12;
    while (k < n && t[k].k != SH_T_PIPE) k++;
    bool rev;
    if (sortPairs(t, 12, k, &rev) < 0 || k >= n) return -1;
    SVar *m = findV(cx, ma, mb);
    if (!m) return cx->typesOnly ? -1 : 0;
    noteUse(cx, m);
    if (!cx->typesOnly && (m->shape != SH_S_MAP || (m->t.k != SH_K_INT && m->t.k != SH_K_REAL && m->t.k != SH_K_TEXT))) return 0;
    k++;
    const char *cmp = rev ? ">" : "<";
    if (tokIs(&t[k], "head") &&
        ((k + 2 == n && (tokIs(&t[k + 1], "-n1") || tokIs(&t[k + 1], "-1"))) ||
         (k + 3 == n && tokIs(&t[k + 1], "-n") && tokIs(&t[k + 2], "1")))) {
        if (cx->typesOnly) snprintf(v->pairMap, sizeof(v->pairMap), "%s", m->name);
        if (!assignTo(cx, v, "\"\"", (EV){ { SH_K_TEXT, SH_S_SCALAR }, -1, SH_P_PRIM }, o, false) && !cx->typesOnly) return 0;
        bputf(o, " loop %s in sorted(keys(%s)) { if %s == \"\" || %s[%s] %s %s[%s] { %s = %s; } }", K, m->name, v->name,
              m->name, K, cmp, m->name, v->name, v->name, K);
        cx->forms |= SH_F_PAIRS;
        return o->ok ? 1 : 0;
    }
    if (!tokIs(&t[k], "paste")) return -1;
    char args[64] = "";
    size_t al = 0;
    int q = k + 1;
    for (; q < n && t[q].k == SH_T_WORD; q++)
        for (const char *z = t[q].a; z < t[q].b && al + 2 < sizeof(args); z++)
            if (*z != '\'' && *z != '"') args[al++] = *z;
    args[al] = '\0';
    char sep[16];
    if (al >= 4 && !strncmp(args, "-sd", 3) && (al == 4 || (al == 5 && args[4] == '-'))) snprintf(sep, sizeof(sep), "%c", args[3]);
    else if (al >= 5 && !strncmp(args, "-s-d", 4) && (al == 5 || (al == 6 && args[5] == '-'))) snprintf(sep, sizeof(sep), "%c", args[4]);
    else return -1;
    if (q < n) {
        /* `| sed 's/,/, /g'` */
        if (t[q].k != SH_T_PIPE || q + 3 != n || !tokIs(&t[q + 1], "sed") || t[q + 2].k != SH_T_WORD) return -1;
        const char *sa = t[q + 2].a, *sb = t[q + 2].b;
        if (sb - sa < 8 || *sa != '\'' || sb[-1] != '\'') return -1;
        sa++;
        sb--;
        char want3[8];
        snprintf(want3, sizeof(want3), "s/%s/", sep);
        if (strncmp(sa, want3, strlen(want3)) != 0 || sb - sa < 5 || strncmp(sb - 2, "/g", 2) != 0) return -1;
        const char *ra = sa + strlen(want3), *rb = sb - 2;
        if (rb - ra < 1 || rb - ra > 8) return -1;
        for (const char *z = ra; z < rb; z++)
            if (strchr("/\\&\"", *z)) return -1;
        snprintf(sep, sizeof(sep), "%.*s", (int)(rb - ra), ra);
    }
    /* records, sorted by the key and then by the value */
    if (cx->L[cx->line].inDepth != 0 || cx->fnCur >= 0) return 0;
    if (findVs(cx, "rows") || findVs(cx, "row")) return 0;
    const char *vt = cx->typesOnly ? "T" : kName(m->t.k);
    if (!vt || (!cx->typesOnly && m->t.k == SH_K_REAL)) return 0;
    if (!assignTo(cx, v, "\"\"", (EV){ { SH_K_TEXT, SH_S_SCALAR }, -1, SH_P_PRIM }, o, false) && !cx->typesOnly) return 0;
    char sb2[40];
    SBuf so;
    binit(&so, sb2, sizeof(sb2));
    putStr(&so, sep, sep + strlen(sep));
    bputf(o, " type Row { key: Text; value: %s; } let rows: Row[] = []; loop %s in keys(%s) { rows = rows + [new Row "
             "{ key: %s, value: %s[%s] }]; } loop row in %s(sorted_by(rows, \"key\"), \"value\") { if %s != \"\" { %s = "
             "%s + %s; } %s = %s + row.key + \" \" + %s; }",
          vt, K, m->name, K, m->name, K, rev ? "sorted_by_desc" : "sorted_by", v->name, v->name, v->name, sb2, v->name,
          v->name, m->t.k == SH_K_TEXT ? "row.value" : "int_to_text(row.value)");
    cx->forms |= SH_F_PAIRS;
    return o->ok ? 1 : 0;
}

/* `NAME=W`, `NAME+=W`, `NAME=(W ...)`, `NAME+=(W)`, `NAME[K]=W` */
static bool xlAssign(SCx *cx, const Tok *w, SBuf *o, bool local) {
    const char *na = w->a, *ne = na;
    while (ne < w->b && wordCh(*ne)) ne++;
    if (!isIdentSpan(na, ne)) return false;
    const char *r = ne, *ka = NULL, *kb = NULL;
    if (r < w->b && *r == '[') {
        int d = 0;
        const char *cl = NULL;
        for (const char *z = r; z < w->b && !cl; z++) {
            if (*z == '[') d++;
            else if (*z == ']' && --d == 0) cl = z;
        }
        if (!cl) return false;
        ka = r + 1;
        kb = cl;
        r = cl + 1;
    }
    bool plus = r < w->b && *r == '+';
    if (plus) r++;
    if (r >= w->b || *r != '=') return false;
    r++;
    SVar *v = addV(cx, na, ne, ka ? false : local);
    if (!v) return false;
    if (local && cx->typesOnly) v->homeDepth = cx->L[cx->line].inDepth;
    char vb[EB];
    SBuf vo;
    binit(&vo, vb, sizeof(vb));
    EV ev;
    if (r < w->b && *r == '(') {
        /* a list */
        if (ka || w->b[-1] != ')') return false;
        Tok t[MAXTOK];
        int n = tokenize(r + 1, w->b - 1, t, MAXTOK);
        if (n < 0) return false;
        ST et = { v->t.k, SH_S_SCALAR };
        bput(&vo, "[");
        for (int i = 0; i < n; i++) {
            if (t[i].k != SH_T_WORD) return false;
            char eb[EB];
            SBuf eo;
            binit(&eo, eb, sizeof(eb));
            EV e1;
            if (!wordVal(cx, t[i].a, t[i].b, &eo, &e1)) return false;
            if (cx->typesOnly) v->as |= kBit(e1.t.k);
            if (i) bput(&vo, ", ");
            if (!cx->typesOnly) {
                if (!asType(&vo, eb, e1, et.k, -1)) return false;
            } else bput(&vo, eb);
        }
        bput(&vo, "]");
        if (cx->typesOnly && v->shape < 0 && n == 0) {
            /* `count=()`: its shape comes from its use */
        } else if (cx->typesOnly && v->shape != SH_S_MAP) v->shape = SH_S_LIST;
        if (plus) {
            if (cx->typesOnly) noteUse(cx, v);
            bputf(o, "%s = %s + %s;", v->name, v->name, vb);
            cx->forms |= SH_F_ASSIGN;
            return o->ok;
        }
        if (n == 0 && (v->shape == SH_S_MAP || (cx->typesOnly && v->shape < 0))) {
            binit(&vo, vb, sizeof(vb));
            bput(&vo, "{}");
        }
        ev = (EV){ { v->t.k, v->shape < 0 ? SH_S_LIST : v->shape }, -1, SH_P_PRIM };
        if (cx->typesOnly) {
            if (!v->seen) {
                v->seen = true;
                v->firstLine = cx->line;
                v->firstDepth = cx->L[cx->line].inDepth;
            }
            noteUse(cx, v);
            return true;
        }
        if (v->declared) {
            bputf(o, "%s = %s;", v->name, vb);
            return o->ok;
        }
        char tt[48];
        if (!typeText(v->t, tt, sizeof(tt))) return false;
        bputf(o, "let %s: %s = %s;", v->name, tt, vb);
        v->declared = true;
        cx->forms |= SH_F_ASSIGN;
        return o->ok;
    }
    if (!ka && !plus && w->b - r > 3 && r[0] == '$' && r[1] == '(' && r[2] != '(' && dollarEnd(r, w->b) == w->b) {
        int pr2 = pairsAssign(cx, v, r + 2, w->b - 1, o);
        if (pr2 >= 0) return pr2 == 1;
    }
    if (!wordVal(cx, r, w->b, &vo, &ev)) return false;
    if (ka) {
        /* an element */
        char ib[EB];
        SBuf io;
        binit(&io, ib, sizeof(ib));
        EV kv;
        bool map = v->shape == SH_S_MAP || (cx->typesOnly && v->shape < 0);
        if (map) {
            if (!wordVal(cx, ka, kb, &io, &kv)) return false;
            if (cx->typesOnly && v->shape < 0 && kv.t.k == SH_K_TEXT) v->shape = SH_S_MAP;
        } else if (!arith(cx, ka, kb, &io, &kv, false)) return false;
        if (cx->typesOnly) {
            v->as |= kBit(ev.t.k);
            if (ev.t.k == SH_K_REAL && ev.places >= 0) v->places = ev.places;
            noteUse(cx, v);
            if (!v->seen) {
                /* `m[$k]=v` with no `declare -A m`: its `let` comes before */
                v->seen = true;
                v->firstLine = cx->line;
                v->firstDepth = cx->L[cx->line].inDepth;
                v->rmwFirst = true;
            }
        }
        char eb[EB];
        SBuf eo;
        binit(&eo, eb, sizeof(eb));
        if (!cx->typesOnly) {
            if (!asType(&eo, vb, ev, v->t.k, -1)) return false;
        } else bput(&eo, vb);
        if (plus) bputf(o, "%s[%s] = %s[%s] + %s;", v->name, ib, v->name, ib, eb);
        else bputf(o, "%s[%s] = %s;", v->name, ib, eb);
        cx->forms |= SH_F_ASSIGN;
        return o->ok;
    }
    if (plus) {
        if (cx->typesOnly) {
            v->as |= kBit(ev.t.k) | SH_A_TEXT;
            noteUse(cx, v);
            if (!v->seen) {
                v->seen = true;
                v->firstLine = cx->line;
                v->firstDepth = cx->L[cx->line].inDepth;
                v->rmwFirst = true;
            }
        }
        char eb[EB];
        SBuf eo;
        binit(&eo, eb, sizeof(eb));
        if (!cx->typesOnly && !asType(&eo, vb, ev, SH_K_TEXT, -1)) return false;
        bputf(o, "%s = %s + %s;", v->name, v->name, eb);
        cx->forms |= SH_F_ASSIGN;
        return o->ok;
    }
    /* `local x=$1`: the function's parameter */
    if (local && r + 2 == w->b && r[0] == '$' && isdigit((unsigned char)r[1]) && cx->fnCur >= 0) {
        SFn *f = &cx->f[cx->fnCur];
        int pn = r[1] - '0';
        if (cx->typesOnly && pn >= 1 && pn <= 9) {
            f->pvar[pn - 1] = (int)(v - cx->v);
            if (pn > f->nparams) f->nparams = pn;
            v->paramOf = cx->fnCur;
            v->paramN = pn;
            v->seen = true;
            v->firstLine = cx->line;
        }
        return true;
    }
    return assignTo(cx, v, vb, ev, o, local);
}

/* `(( x++ ))`, `(( m[$k] += 2 ))`, `(( x = y * 2 ))` */
static bool arithStmt(SCx *cx, const char *a, const char *b, SBuf *o) {
    trimSp(&a, &b);
    const char *na = a, *ne = a;
    bool pre = false;
    if (b - a > 2 && (strncmp(a, "++", 2) == 0 || strncmp(a, "--", 2) == 0)) {
        pre = true;
        na = ne = skipSp(a + 2, b);
    }
    while (ne < b && wordCh(*ne)) ne++;
    if (!isIdentSpan(na, ne)) return false;
    const char *r = ne, *ka = NULL, *kb = NULL;
    if (r < b && *r == '[') {
        int d = 0;
        const char *cl = NULL;
        for (const char *z = r; z < b && !cl; z++) {
            if (*z == '[') d++;
            else if (*z == ']' && --d == 0) cl = z;
        }
        if (!cl) return false;
        ka = r + 1;
        kb = cl;
        r = cl + 1;
    }
    r = skipSp(r, b);
    char op[4] = "";
    const char *rhs = NULL;
    if (pre) {
        snprintf(op, sizeof(op), "%c=", a[0]);
        if (r != b) return false;
    } else if (b - r == 2 && (strncmp(r, "++", 2) == 0 || strncmp(r, "--", 2) == 0)) {
        snprintf(op, sizeof(op), "%c=", r[0]);
    } else if (b - r >= 2 && strchr("+-*/%", r[0]) && r[1] == '=') {
        snprintf(op, sizeof(op), "%c=", r[0]);
        rhs = r + 2;
    } else if (b - r >= 1 && r[0] == '=' && !(r + 1 < b && r[1] == '=')) {
        snprintf(op, sizeof(op), "=");
        rhs = r + 1;
    } else return false;
    SVar *v = addV(cx, na, ne, false);
    if (!v) return false;
    char rb[EB];
    SBuf ro;
    binit(&ro, rb, sizeof(rb));
    EV rv = { { SH_K_INT, SH_S_SCALAR }, -1, SH_P_PRIM };
    if (rhs) {
        if (!arith(cx, rhs, b, &ro, &rv, false)) return false;
    } else bput(&ro, "1");
    if (cx->typesOnly) {
        v->arith = true;
        if (!ka) v->as |= kBit(rv.t.k == SH_K_BOOL ? SH_K_INT : rv.t.k);
        else v->as |= SH_A_INT;
        if (!v->seen) {
            v->seen = true;
            v->firstLine = cx->line;
            v->firstDepth = cx->L[cx->line].inDepth;
            if (op[0] != '=') v->rmwFirst = true;
            if (!ka && v->shape < 0) v->shape = SH_S_SCALAR;
        }
        noteUse(cx, v);
    }
    cx->forms |= SH_F_ARITH;
    if (ka) {
        char ib[EB];
        SBuf io;
        binit(&io, ib, sizeof(ib));
        EV kv;
        bool map = v->shape == SH_S_MAP || (cx->typesOnly && v->shape < 0);
        if (map) {
            if (!wordVal(cx, ka, kb, &io, &kv)) return false;
            if (cx->typesOnly && v->shape < 0 && kv.t.k == SH_K_TEXT) v->shape = SH_S_MAP;
            if (op[0] == '=') bputf(o, "%s[%s] = %s;", v->name, ib, rb);
            else {
                bputf(o, "%s[%s] = get(%s, %s, 0) %c ", v->name, ib, v->name, ib, op[0]);
                wrap(o, rb, rv.pr, SH_P_MUL + (op[0] == '-' || op[0] == '/'));
                bput(o, ";");
                cx->forms |= SH_F_DEFAULT;
            }
            return o->ok;
        }
        if (!arith(cx, ka, kb, &io, &kv, false)) return false;
        bputf(o, "%s[%s] %s %s;", v->name, ib, op, rb);
        return o->ok;
    }
    if (op[0] == '=' && !op[1]) return assignTo(cx, v, rb, rv, o, false);
    if (!cx->typesOnly && v->t.k != SH_K_INT && v->t.k != SH_K_REAL) return false;
    bputf(o, "%s %s %s;", v->name, op, rb);
    return o->ok;
}

/* `IFS=',' read -ra parts <<< "$line"`, `IFS=, read -r a b c <<< "$line"` */
static bool xlRead(SCx *cx, Tok *t, int i, int j, const char *sep, SBuf *o) {
    const char *arr = NULL, *arrE = NULL;
    const char *names[9], *namesE[9];
    int nn = 0;
    int k = i + 1;
    for (; k < j && t[k].k == SH_T_WORD; k++) {
        const Tok *w = &t[k];
        if (w->a[0] == '-') {
            bool takesArr = memchr(w->a, 'a', (size_t)(w->b - w->a)) != NULL;
            for (const char *z = w->a + 1; z < w->b; z++)
                if (!strchr("ra", *z)) return false;
            if (takesArr && w->b[-1] == 'a') {
                if (k + 1 >= j || t[k + 1].k != SH_T_WORD) return false;
                k++;
                arr = t[k].a;
                arrE = t[k].b;
            }
            continue;
        }
        if (!isIdentSpan(w->a, w->b) || nn >= 9) return false;
        names[nn] = w->a;
        namesE[nn] = w->b;
        nn++;
    }
    if (k + 1 >= j || t[k].k != SH_T_HERE || t[k + 1].k != SH_T_WORD || k + 2 != j) return false;
    if ((arr && nn) || (!arr && !nn)) return false;
    char sb[EB];
    SBuf so;
    binit(&so, sb, sizeof(sb));
    EV sv;
    if (!wordVal(cx, t[k + 1].a, t[k + 1].b, &so, &sv)) return false;
    if (!cx->typesOnly && sv.t.k != SH_K_TEXT) return false;
    char call[EB + 64];
    snprintf(call, sizeof(call), "split(%s, %s)", sb, sep);
    cx->forms |= SH_F_READ;
    if (arr) {
        SVar *v = addV(cx, arr, arrE, false);
        if (!v) return false;
        if (cx->typesOnly) v->shape = SH_S_LIST;
        return assignTo(cx, v, call, (EV){ { SH_K_TEXT, SH_S_LIST }, -1, SH_P_PRIM }, o, false);
    }
    char tmp[48];
    snprintf(tmp, sizeof(tmp), "fields");
    if (findV(cx, tmp, tmp + strlen(tmp))) snprintf(tmp, sizeof(tmp), "readFields");
    bputf(o, "let %s: Text[] = %s;", tmp, call);
    for (int q = 0; q < nn; q++) {
        SVar *v = addV(cx, names[q], namesE[q], false);
        if (!v) return false;
        char el[80];
        snprintf(el, sizeof(el), "%s[%d]", tmp, q);
        bput(o, " ");
        /* while the types are found, every name gets its `Text`: a pass that
         * stopped at the first untyped one typed only three of them */
        if (!assignTo(cx, v, el, (EV){ { SH_K_TEXT, SH_S_SCALAR }, -1, SH_P_PRIM }, o, false) && !cx->typesOnly) return false;
    }
    return o->ok;
}

/* `printf 'fmt' args` */
static bool xlPrintf(SCx *cx, Tok *t, int i, int j, SBuf *o) {
    if (i + 1 >= j || t[i + 1].k != SH_T_WORD) return false;
    const Tok *fw = &t[i + 1];
    const char *fa = fw->a, *fb = fw->b;
    if (fb - fa < 2 || (*fa != '\'' && *fa != '"') || fb[-1] != *fa) return false;
    if (*fa == '"' && memchr(fa, '$', (size_t)(fb - fa))) return false;
    fa++;
    fb--;
    char args[EB * 2];
    SBuf ao;
    binit(&ao, args, sizeof(args));
    int na = 0, ai = i + 2;
    bool nl = false;
    const char *lit = fa;
    char lb[EB];
    SBuf lo;
    binit(&lo, lb, sizeof(lb));
    for (const char *c = fa; c <= fb; c++) {
        bool end = c == fb;
        if (!end && *c == '\\' && c + 1 < fb) {
            if (c[1] == 'n' && c + 2 == fb) {
                nl = true;
                c++;
                continue;
            }
            if (c[1] == 't') {
                bput(&lo, "\t");
                c++;
                continue;
            }
            return false;
        }
        if (!end && *c != '%') {
            bputn(&lo, c, 1);
            continue;
        }
        if (!end && c[1] == '%') {
            bput(&lo, "%");
            c++;
            continue;
        }
        if (lo.u) {
            if (na++) bput(&ao, ", ");
            putStr(&ao, lb, lb + lo.u);
            binit(&lo, lb, sizeof(lb));
        }
        if (end) break;
        int places = -1;
        const char *z = c + 1;
        if (*z == '.') {
            z++;
            if (!isdigit((unsigned char)*z)) return false;
            places = *z - '0';
            z++;
            if (*z != 'f') return false;
        } else if (*z == 'f') places = 6;
        else if (*z != 'd' && *z != 's' && *z != 'i') return false;
        if (ai >= j || t[ai].k != SH_T_WORD) return false;
        char vb[EB];
        SBuf vo;
        binit(&vo, vb, sizeof(vb));
        EV ev;
        if (!wordVal(cx, t[ai].a, t[ai].b, &vo, &ev)) return false;
        ai++;
        if (na++) bput(&ao, ", ");
        if (places >= 0) {
            char nb[EB];
            SBuf no;
            binit(&no, nb, sizeof(nb));
            if (ev.t.k == SH_K_TEXT) bputf(&no, "parse_float(%s)", vb);
            else bput(&no, vb);
            bputf(&ao, "format_float(%s, %d)", nb, places);
            cx->forms |= SH_F_PRINTF;
        } else if (ev.t.k == SH_K_REAL && ev.places >= 0) bputf(&ao, "format_float(%s, %d)", vb, ev.places);
        else bput(&ao, vb);
        c = z;
        lit = c + 1;
    }
    (void)lit;
    if (ai != j) return false;
    bputf(o, "fx { %s(%s); }", nl ? "println" : "print", args);
    cx->forms |= SH_F_ECHO;
    return ao.ok && lo.ok && o->ok;
}

static bool valueFnEcho(SCx *cx) {
    return cx->fnCur >= 0 && cx->f[cx->fnCur].value;
}

/* a simple command, `name=v`, a builtin or a function's call */
static bool xlSimple(SCx *cx, Tok *t, int i, int j, SBuf *o) {
    if (i >= j) return false;
    if (t[i].k == SH_T_ARITH && j - i == 1) return arithStmt(cx, t[i].a, t[i].b, o);
    if (t[i].k != SH_T_WORD) return false;
    const Tok *w = &t[i];
    /* `IFS=',' read ...` */
    if (w->b - w->a > 4 && strncmp(w->a, "IFS=", 4) == 0 && i + 1 < j && tokIs(&t[i + 1], "read")) {
        char sep[32];
        const char *sa = w->a + 4, *sb = w->b;
        if (sb - sa >= 2 && (*sa == '\'' || *sa == '"') && sb[-1] == *sa) {
            sa++;
            sb--;
        }
        if (sb - sa != 1) return false;
        snprintf(sep, sizeof(sep), "\"%c\"", *sa);
        return xlRead(cx, t, i + 1, j, sep, o);
    }
    /* `IFS=','; read -ra parts <<< "$line"` (a model tester's round 1328) */
    if (w->b - w->a > 4 && strncmp(w->a, "IFS=", 4) == 0 && j - i == 1) {
        const char *sa = w->a + 4, *sb = w->b;
        if (sb - sa >= 2 && (*sa == '\'' || *sa == '"') && sb[-1] == *sa) {
            sa++;
            sb--;
        }
        if (sb - sa != 1 || *sa == '"' || *sa == '\\') return false;
        snprintf(cx->ifs, sizeof(cx->ifs), "\"%c\"", *sa);
        cx->ifsLine = true;
        return true;
    }
    if (tokIs(w, "read")) return xlRead(cx, t, i, j, cx->ifs[0] ? cx->ifs : "\" \"", o);
    if (tokIs(w, "echo")) {
        int k = i + 1;
        bool nl = true;
        while (k < j && t[k].k == SH_T_WORD && (tokIs(&t[k], "-n") || tokIs(&t[k], "-e"))) {
            if (tokIs(&t[k], "-n")) nl = false;
            k++;
        }
        if (valueFnEcho(cx)) {
            /* a function's value, for `$(f)` */
            if (j - k != 1 || t[k].k != SH_T_WORD) return false;
            char vb[EB];
            SBuf vo;
            binit(&vo, vb, sizeof(vb));
            EV ev;
            if (!wordVal(cx, t[k].a, t[k].b, &vo, &ev)) return false;
            SFn *f = &cx->f[cx->fnCur];
            if (cx->typesOnly && ev.t.k != SH_K_NONE) {
                f->ret = ev.t;
                f->retPlaces = ev.places;
                f->retSet = true;
            }
            bputf(o, "ret %s;", vb);
            cx->forms |= SH_F_FN;
            return o->ok;
        }
        char ab[EB * 2];
        SBuf ao;
        binit(&ao, ab, sizeof(ab));
        int na = 0;
        for (; k < j; k++) {
            if (t[k].k != SH_T_WORD) return false;
            if (!wordPrint(cx, t[k].a, t[k].b, &ao, &na, true)) return false;
        }
        if (!na) bput(&ao, "\"\"");
        bputf(o, "fx { %s(%s); }", nl ? "println" : "print", ab);
        cx->forms |= SH_F_ECHO;
        return ao.ok && o->ok;
    }
    if (tokIs(w, "printf")) return xlPrintf(cx, t, i, j, o);
    if (tokIs(w, "continue") || tokIs(w, "break")) {
        if (j - i == 2 && !tokIs(&t[i + 1], "1")) return false;
        if (j - i > 2) return false;
        bputf(o, "%.*s;", (int)(w->b - w->a), w->a);
        return o->ok;
    }
    if (tokIs(w, "return")) {
        if (cx->fnCur < 0 || cx->f[cx->fnCur].value || j - i > 2) return false;
        if (j - i == 2 && !tokIs(&t[i + 1], "0")) return false;
        bput(o, "ret;");
        return o->ok;
    }
    if (tokIs(w, "local") || tokIs(w, "declare") || tokIs(w, "typeset") || tokIs(w, "readonly")) {
        bool local = tokIs(w, "local") || cx->fnCur >= 0;
        int shape = -1, kind = SH_K_NONE;
        int k = i + 1;
        for (; k < j && t[k].k == SH_T_WORD && t[k].a[0] == '-'; k++) {
            for (const char *z = t[k].a + 1; z < t[k].b; z++) {
                if (*z == 'A') shape = SH_S_MAP;
                else if (*z == 'a') shape = SH_S_LIST;
                else if (*z == 'i') kind = SH_K_INT;
                else if (*z != 'r' && *z != 'g') return false;
            }
        }
        if (k >= j) return false;
        /* `local x=v` is told with the function's own form */
        if (!tokIs(w, "local")) cx->forms |= SH_F_DECL;
        int nout = 0;
        for (; k < j; k++) {
            if (t[k].k != SH_T_WORD) return false;
            const Tok *x = &t[k];
            const char *eq = memchr(x->a, '=', (size_t)(x->b - x->a));
            if (nout++) bput(o, " ");
            if (eq) {
                if (!xlAssign(cx, x, o, local)) return false;
                SVar *v = findV(cx, x->a, eq[-1] == '+' ? eq - 1 : eq);
                if (v && cx->typesOnly) {
                    if (shape >= 0) v->shape = shape;
                    if (kind != SH_K_NONE) v->as |= kBit(kind);
                }
                if (o->u && o->s[o->u - 1] == ' ') o->s[--o->u] = '\0';
                continue;
            }
            if (!isIdentSpan(x->a, x->b)) return false;
            SVar *v = addV(cx, x->a, x->b, local);
            if (!v) return false;
            if (cx->typesOnly) {
                if (shape >= 0) v->shape = shape;
                if (kind != SH_K_NONE) v->as |= kBit(kind);
                v->homeDepth = cx->L[cx->line].inDepth;
                if (shape >= 0 && !v->seen) {
                    v->seen = true;
                    v->firstLine = cx->line;
                    v->firstDepth = cx->L[cx->line].inDepth;
                }
                continue;
            }
            if (shape < 0 && v->firstLine != cx->line) {
                /* `local s`: its `let` comes where it is first set */
                nout--;
                continue;
            }
            char tt[48];
            const char *dv = defaultOf(v->t);
            if (!typeText(v->t, tt, sizeof(tt)) || !dv) return false;
            bputf(o, "let %s: %s = %s;", v->name, tt, dv);
            v->declared = true;
        }
        while (o->u && o->s[o->u - 1] == ' ') o->s[--o->u] = '\0';
        return o->ok;
    }
    /* `IFS=','; parts = line` (a model tester's round 1331): the split the `IFS` was for */
    if (cx->ifs[0] && j - i == 3 && tokIs(&t[i + 1], "=") && isIdentSpan(w->a, w->b) && t[i + 2].k == SH_T_WORD) {
        SVar *v = addV(cx, w->a, w->b, cx->fnCur >= 0);
        if (v && cx->typesOnly && v->shape < 0) v->shape = SH_S_LIST;
        if (!v || v->shape != SH_S_LIST) return false;
        char sb[EB];
        SBuf so;
        binit(&so, sb, sizeof(sb));
        EV sv;
        SVar *src = isIdentSpan(t[i + 2].a, t[i + 2].b) ? findV(cx, t[i + 2].a, t[i + 2].b) : NULL;
        if (src) {
            noteUse(cx, src);
            bput(&so, src->name);
            sv = (EV){ src->t, -1, SH_P_PRIM };
        } else if (!wordVal(cx, t[i + 2].a, t[i + 2].b, &so, &sv)) return false;
        if (!cx->typesOnly && sv.t.k != SH_K_TEXT) return false;
        char call[EB + 64];
        snprintf(call, sizeof(call), "split(%s, %s)", sb, cx->ifs);
        cx->forms |= SH_F_READ;
        return assignTo(cx, v, call, (EV){ { SH_K_TEXT, SH_S_LIST }, -1, SH_P_PRIM }, o, false);
    }
    /* assignments */
    if (wordCh(w->a[0]) && j - i == 1) {
        const char *z = w->a;
        while (z < w->b && wordCh(*z)) z++;
        if (z < w->b && (*z == '=' || *z == '[' || (*z == '+' && z + 1 < w->b && z[1] == '=')))
            return xlAssign(cx, w, o, false);
    }
    /* a function of the program's */
    SFn *f = findF(cx, w->a, w->b);
    if (f) {
        bputf(o, "%s(", f->name);
        for (int k = i + 1; k < j; k++) {
            if (t[k].k != SH_T_WORD) return false;
            char ab[EB];
            SBuf ao;
            binit(&ao, ab, sizeof(ab));
            EV av;
            if (!wordVal(cx, t[k].a, t[k].b, &ao, &av)) return false;
            if (k > i + 1) bput(o, ", ");
            int pi = f->pvar[k - i - 1];
            if (pi >= 0 && cx->typesOnly) cx->v[pi].as |= kBit(av.t.k);
            if (pi >= 0 && !cx->typesOnly) {
                if (!asType(o, ab, av, cx->v[pi].t.k, -1)) return false;
            } else bput(o, ab);
        }
        bput(o, ");");
        return o->ok;
    }
    return false;
}

/* the end of the compound command at t[i] (`if`, `for`, `while`, `{`):
 * the index after its `fi`, `done` or `}`, or -1 when the line ends first */
static int compoundEnd(Tok *t, int i, int j) {
    int d = 0;
    bool cmd = true;
    for (int k = i; k < j; k++) {
        if (t[k].k != SH_T_WORD) {
            cmd = t[k].k == SH_T_SEMI || t[k].k == SH_T_AND || t[k].k == SH_T_OR || t[k].k == SH_T_PIPE;
            continue;
        }
        if (cmd && (tokIs(&t[k], "if") || tokIs(&t[k], "for") || tokIs(&t[k], "while") || tokIs(&t[k], "until") ||
                    tokIs(&t[k], "case") || tokIs(&t[k], "{")))
            d++;
        else if (cmd && (tokIs(&t[k], "fi") || tokIs(&t[k], "done") || tokIs(&t[k], "esac") || tokIs(&t[k], "}"))) {
            if (--d == 0) return k + 1;
        }
        cmd = tokIs(&t[k], "then") || tokIs(&t[k], "do") || tokIs(&t[k], "else") || tokIs(&t[k], "{") ||
              tokIs(&t[k], "!") || tokIs(&t[k], "if") || tokIs(&t[k], "elif") || tokIs(&t[k], "while");
    }
    return -1;
}

/* the index of the keyword w at this level in [i, j), or -1 */
static int kwAtLevel(Tok *t, int i, int j, const char *w) {
    int d = 0;
    bool cmd = true;
    for (int k = i; k < j; k++) {
        if (t[k].k != SH_T_WORD) {
            cmd = t[k].k == SH_T_SEMI || t[k].k == SH_T_AND || t[k].k == SH_T_OR || t[k].k == SH_T_PIPE;
            continue;
        }
        if (cmd && d == 0 && tokIs(&t[k], w)) return k;
        if (cmd && (tokIs(&t[k], "if") || tokIs(&t[k], "for") || tokIs(&t[k], "while") || tokIs(&t[k], "case") ||
                    tokIs(&t[k], "{")))
            d++;
        else if (cmd && (tokIs(&t[k], "fi") || tokIs(&t[k], "done") || tokIs(&t[k], "esac") || tokIs(&t[k], "}")))
            d--;
        cmd = tokIs(&t[k], "then") || tokIs(&t[k], "do") || tokIs(&t[k], "else") || tokIs(&t[k], "{") ||
              tokIs(&t[k], "!") || tokIs(&t[k], "if") || tokIs(&t[k], "elif") || tokIs(&t[k], "while");
    }
    return -1;
}

/* a list's statements as a block's body */
static bool body(SCx *cx, Tok *t, int i, int j, SBuf *o) {
    int opens = 0;
    if (!xlList(cx, t, i, j, o, &opens)) return false;
    return opens == 0;
}

/* `for x in WORDS` and `for ((i = a; i < b; i++))`: its `loop ... {` */
static bool forHead(SCx *cx, Tok *t, int i, int j, SBuf *o) {
    if (i + 1 < j && t[i + 1].k == SH_T_ARITH) {
        /* `for ((i = 0; i < n; i++))` */
        const char *a = t[i + 1].a, *b = t[i + 1].b;
        char nb[48];
        int lo = 0, n = 0;
        char hi[EB];
        const char *s1 = memchr(a, ';', (size_t)(b - a));
        const char *s2 = s1 ? memchr(s1 + 1, ';', (size_t)(b - s1 - 1)) : NULL;
        if (!s1 || !s2 || i + 2 != j) return false;
        const char *ia = a, *ib = s1;
        trimSp(&ia, &ib);
        if (sscanf(ia, "%47[A-Za-z0-9_] = %d%n", nb, &lo, &n) != 2 && sscanf(ia, "%47[A-Za-z0-9_]=%d%n", nb, &lo, &n) != 2)
            return false;
        if (ia + n != ib) return false;
        const char *ca = s1 + 1, *cb = s2;
        trimSp(&ca, &cb);
        size_t nl = strlen(nb);
        if ((size_t)(cb - ca) <= nl || strncmp(ca, nb, nl) != 0) return false;
        const char *op = skipSp(ca + nl, cb);
        bool le = op + 1 < cb && op[0] == '<' && op[1] == '=';
        if (!(op < cb && op[0] == '<')) return false;
        char hb[EB];
        SBuf ho;
        binit(&ho, hb, sizeof(hb));
        EV hv;
        if (!arith(cx, op + (le ? 2 : 1), cb, &ho, &hv, false)) return false;
        const char *sa = s2 + 1, *sb = b;
        trimSp(&sa, &sb);
        char step[64];
        snprintf(step, sizeof(step), "%.*s", (int)(sb - sa), sa);
        char want1[64], want2[64], want3[64];
        snprintf(want1, sizeof(want1), "%s++", nb);
        snprintf(want2, sizeof(want2), "%s+=1", nb);
        snprintf(want3, sizeof(want3), "%s += 1", nb);
        if (strcmp(step, want1) && strcmp(step, want2) && strcmp(step, want3)) return false;
        if (le) snprintf(hi, sizeof(hi), "%s + 1", hb);
        else snprintf(hi, sizeof(hi), "%s", hb);
        SVar *v = addV(cx, nb, nb + strlen(nb), false);
        if (!v) return false;
        if (cx->typesOnly) {
            v->as |= SH_A_INT;
            v->shape = SH_S_SCALAR;
            v->loopVar = true;
        }
        bputf(o, "loop %s in %d..%s {", nb, lo, hi);
        cx->forms |= SH_F_FOR;
        return o->ok;
    }
    if (i + 3 > j || t[i + 1].k != SH_T_WORD || !isIdentSpan(t[i + 1].a, t[i + 1].b) || !tokIs(&t[i + 2], "in"))
        return false;
    SVar *v = addV(cx, t[i + 1].a, t[i + 1].b, false);
    if (!v) return false;
    char lb[EB];
    SBuf lo;
    binit(&lo, lb, sizeof(lb));
    ST et = { SH_K_NONE, SH_S_SCALAR };
    int nw = j - (i + 3);
    if (nw == 1) {
        const Tok *w = &t[i + 3];
        /* `{1..5}` */
        int a1, b1, n1 = 0;
        char tail;
        if (sscanf(w->a, "{%d..%d}%n", &a1, &b1, &n1) == 2 && w->a + n1 == w->b) {
            bputf(&lo, "%d..%ld", a1, hintPlus(b1, 1));
            et.k = SH_K_INT;
            (void)tail;
        } else {
            Parts *P = (Parts *)malloc(sizeof(Parts));
            if (!P) return false;
            bool ok = wordParts(cx, w->a, w->b, P) && P->n == 1 && !P->lit[0];
            if (ok) {
                EV ev = P->ev[0];
                if (ev.t.shape == SH_S_LIST || (cx->typesOnly && ev.t.k == SH_K_NONE)) {
                    bput(&lo, P->s[0]);
                    et.k = ev.t.k;
                } else if (ev.t.k == SH_K_TEXT && !P->quoted) {
                    /* `for w in $text`: its words */
                    bputf(&lo, "split(%s, \" \")", P->s[0]);
                    et.k = SH_K_TEXT;
                } else ok = false;
            }
            free(P);
            if (!ok) return false;
        }
    } else {
        bput(&lo, "[");
        for (int k = i + 3; k < j; k++) {
            if (t[k].k != SH_T_WORD) return false;
            char eb[EB];
            SBuf eo;
            binit(&eo, eb, sizeof(eb));
            EV ev;
            if (!wordVal(cx, t[k].a, t[k].b, &eo, &ev)) return false;
            if (k > i + 3) bput(&lo, ", ");
            bput(&lo, eb);
            if (et.k == SH_K_NONE) et.k = ev.t.k;
            else if (et.k != ev.t.k) return false;
        }
        bput(&lo, "]");
    }
    if (cx->typesOnly) {
        v->as |= kBit(et.k);
        v->shape = SH_S_SCALAR;
        v->loopVar = true;
        if (!v->seen) {
            v->seen = true;
            v->firstLine = cx->line;
            v->firstDepth = cx->L[cx->line].inDepth;
        }
    }
    bputf(o, "loop %s in %s {", v->name, lb);
    cx->forms |= SH_F_FOR;
    return o->ok;
}

/* `while IFS=, read -r a b c; do` whose `done <<< "$data"` gives the lines:
 * a loop over them, each split into its fields (a model tester's round 1339) */
static bool whileRead(SCx *cx, Tok *t, int i, int j, SBuf *o) {
    SLine *L = &cx->L[cx->line];
    char sep[32] = "\" \"";
    if (i < j && t[i].k == SH_T_WORD && t[i].b - t[i].a > 4 && strncmp(t[i].a, "IFS=", 4) == 0) {
        const char *sa = t[i].a + 4, *sb = t[i].b;
        if (sb - sa >= 2 && (*sa == '\'' || *sa == '"') && sb[-1] == *sa) {
            sa++;
            sb--;
        }
        if (sb - sa != 1 || *sa == '"' || *sa == '\\') return false;
        snprintf(sep, sizeof(sep), "\"%c\"", *sa);
        i++;
    }
    if (i >= j || !tokIs(&t[i], "read")) return false;
    const char *names[9], *namesE[9], *arr = NULL, *arrE = NULL;
    int nn = 0;
    for (int k = i + 1; k < j; k++) {
        if (t[k].k != SH_T_WORD) return false;
        const Tok *w = &t[k];
        if (w->a[0] == '-') {
            for (const char *z = w->a + 1; z < w->b; z++)
                if (!strchr("ra", *z)) return false;
            if (w->b[-1] == 'a') {
                if (k + 1 >= j || t[k + 1].k != SH_T_WORD) return false;
                k++;
                arr = t[k].a;
                arrE = t[k].b;
            }
            continue;
        }
        if (!isIdentSpan(w->a, w->b) || nn >= 9) return false;
        names[nn] = w->a;
        namesE[nn] = w->b;
        nn++;
    }
    if ((arr && nn) || (!arr && !nn)) return false;
    char sb[EB];
    SBuf so;
    binit(&so, sb, sizeof(sb));
    EV sv;
    if (!wordVal(cx, L->hsA, L->hsB, &so, &sv)) return false;
    static const char *const kLine[] = { "line", "row", "entry" };
    const char *lv = NULL;
    for (int q = 0; q < 3 && !lv; q++)
        if (!findV(cx, kLine[q], kLine[q] + strlen(kLine[q]))) lv = kLine[q];
    if (!lv) return false;
    if (sv.t.shape == SH_S_LIST) bputf(o, "loop %s in %s {", lv, sb);
    else if (sv.t.k == SH_K_TEXT || (cx->typesOnly && sv.t.k == SH_K_NONE)) bputf(o, "loop %s in split(%s, \"\\n\") {", lv, sb);
    else return false;
    cx->forms |= SH_F_HERE | SH_F_READ;
    if (arr) {
        SVar *v = addV(cx, arr, arrE, false);
        if (!v) return false;
        if (cx->typesOnly) v->shape = SH_S_LIST;
        char call[96];
        snprintf(call, sizeof(call), "split(%s, %s)", lv, sep);
        bput(o, " ");
        return assignTo(cx, v, call, (EV){ { SH_K_TEXT, SH_S_LIST }, -1, SH_P_PRIM }, o, false);
    }
    if (nn == 1) {
        SVar *v = addV(cx, names[0], namesE[0], false);
        if (!v) return false;
        bput(o, " ");
        return assignTo(cx, v, lv, (EV){ { SH_K_TEXT, SH_S_SCALAR }, -1, SH_P_PRIM }, o, false);
    }
    const char *fl = findVs(cx, "fields") ? "readFields" : "fields";
    bputf(o, " let %s: Text[] = split(%s, %s); loop length(%s) < %d { %s = %s + [\"\"]; }", fl, lv, sep, fl, nn, fl, fl);
    for (int q = 0; q < nn; q++) {
        SVar *v = addV(cx, names[q], namesE[q], false);
        if (!v) return false;
        char el[96];
        if (q < nn - 1) snprintf(el, sizeof(el), "%s[%d]", fl, q);
        else snprintf(el, sizeof(el), "join(%s[%d..], %s)", fl, q, sep);
        bput(o, " ");
        /* while the types are found, every name gets its `Text`: a pass that
         * stopped at the first untyped one typed only three of them */
        if (!assignTo(cx, v, el, (EV){ { SH_K_TEXT, SH_S_SCALAR }, -1, SH_P_PRIM }, o, false) && !cx->typesOnly) return false;
    }
    return o->ok;
}

/* one command of a list: a compound one opens (`*opens`) when its end is on a later line */
static bool xlCommandIn(SCx *cx, Tok *t, int i, int j, SBuf *o, int *opens);

static bool xlCommand(SCx *cx, Tok *t, int i, int j, SBuf *o, int *opens) {
    if (cx->deep > 24) return false;
    cx->deep++;
    bool ok = xlCommandIn(cx, t, i, j, o, opens);
    cx->deep--;
    return ok;
}

static bool xlCommandIn(SCx *cx, Tok *t, int i, int j, SBuf *o, int *opens) {
    if (pscalStackLow()) return false;
    if (i >= j) return true;
    if (tokIs(&t[i], "if")) {
        int then = kwAtLevel(t, i + 1, j, "then");
        if (then < 0) return false;
        int ce = then;
        if (ce > i + 1 && t[ce - 1].k == SH_T_SEMI) ce--;
        char cb[EB];
        SBuf co;
        binit(&co, cb, sizeof(cb));
        int cp;
        if (!condOf(cx, t, i + 1, ce, &co, &cp)) return false;
        bputf(o, "if %s {", cb);
        cx->forms |= SH_F_IF;
        int end = compoundEnd(t, i, j);
        int stop = end < 0 ? j : end - 1;
        int k = then + 1;
        for (;;) {
            int el = kwAtLevel(t, k, stop, "elif"), es = kwAtLevel(t, k, stop, "else");
            int nx = el >= 0 && (es < 0 || el < es) ? el : es;
            int segEnd = nx >= 0 ? nx : stop;
            char bb[EB * 2];
            SBuf bo;
            binit(&bo, bb, sizeof(bb));
            if (!body(cx, t, k, segEnd, &bo)) return false;
            if (bo.u) bputf(o, " %s", bb);
            if (nx < 0) break;
            if (nx == el) {
                int th = kwAtLevel(t, el + 1, stop, "then");
                if (th < 0) return false;
                int ce2 = th;
                if (t[ce2 - 1].k == SH_T_SEMI) ce2--;
                char c2[EB];
                SBuf c2o;
                binit(&c2o, c2, sizeof(c2));
                int cp2;
                if (!condOf(cx, t, el + 1, ce2, &c2o, &cp2)) return false;
                bputf(o, " } else if %s {", c2);
                k = th + 1;
            } else {
                bput(o, " } else {");
                k = es + 1;
            }
        }
        if (end < 0) (*opens)++;
        else bput(o, " }");
        return o->ok;
    }
    if (tokIs(&t[i], "for") || tokIs(&t[i], "while") || tokIs(&t[i], "until")) {
        int doK = kwAtLevel(t, i + 1, j, "do");
        if (doK < 0) return false;
        int he = doK;
        if (he > i + 1 && t[he - 1].k == SH_T_SEMI) he--;
        if (tokIs(&t[i], "for")) {
            if (!forHead(cx, t, i, he, o)) return false;
        } else if (tokIs(&t[i], "while") && cx->L[cx->line].hsA) {
            if (!whileRead(cx, t, i + 1, he, o)) return false;
            cx->forms |= SH_F_FOR;
        } else {
            char cb[EB];
            SBuf co;
            binit(&co, cb, sizeof(cb));
            int cp;
            if (!condOf(cx, t, i + 1, he, &co, &cp)) return false;
            if (tokIs(&t[i], "until")) bputf(o, "loop !(%s) {", cb);
            else bputf(o, "loop %s {", cb);
            cx->forms |= SH_F_FOR;
        }
        int end = compoundEnd(t, i, j);
        int stop = end < 0 ? j : end - 1;
        char bb[EB * 2];
        SBuf bo;
        binit(&bo, bb, sizeof(bb));
        if (!body(cx, t, doK + 1, stop, &bo)) return false;
        if (bo.u) bputf(o, " %s", bb);
        if (end < 0) (*opens)++;
        else bput(o, " }");
        return o->ok;
    }
    if (tokIs(&t[i], "{")) {
        int end = compoundEnd(t, i, j);
        if (end < 0 || end != j) return false;
        return body(cx, t, i + 1, end - 1, o);
    }
    /* `c && cmd`, `c || cmd`, `c || { a; b; }` */
    for (int k = i; k < j; k++) {
        if (t[k].k == SH_T_WORD && tokIs(&t[k], "{")) {
            int e = compoundEnd(t, k, j);
            if (e < 0) return false;
            k = e - 1;
            continue;
        }
        if (t[k].k != SH_T_AND && t[k].k != SH_T_OR) continue;
        for (int q = k + 1; q < j; q++)
            if (t[q].k == SH_T_AND || t[q].k == SH_T_OR) {
                if (tokIs(&t[k + 1], "{")) break;
                return false;
            }
        char cb[EB];
        SBuf co;
        binit(&co, cb, sizeof(cb));
        int cp;
        if (!condOf(cx, t, i, k, &co, &cp)) return false;
        char bb[EB * 2];
        SBuf bo;
        binit(&bo, bb, sizeof(bb));
        int op2 = 0;
        if (!xlCommand(cx, t, k + 1, j, &bo, &op2) || op2) return false;
        if (t[k].k == SH_T_AND) bputf(o, "if %s { %s }", cb, bb);
        else {
            bput(o, "if !");
            wrap(o, cb, cp, SH_P_UN);
            bputf(o, " { %s }", bb);
        }
        cx->forms |= SH_F_COND;
        return o->ok;
    }
    return xlSimple(cx, t, i, j, o);
}

/* the commands of t[i, j) */
static bool xlList(SCx *cx, Tok *t, int i, int j, SBuf *o, int *opens) {
    int k = i;
    while (k < j) {
        if (t[k].k == SH_T_SEMI) {
            k++;
            continue;
        }
        int e;
        if (tokIs(&t[k], "if") || tokIs(&t[k], "for") || tokIs(&t[k], "while") || tokIs(&t[k], "until")) {
            e = compoundEnd(t, k, j);
            if (e < 0) e = j;
        } else {
            e = k;
            while (e < j && t[e].k != SH_T_SEMI) {
                if (tokIs(&t[e], "{")) {
                    int ce = compoundEnd(t, e, j);
                    if (ce < 0) return false;
                    e = ce;
                    continue;
                }
                e++;
            }
        }
        char sb[EB * 2];
        SBuf so;
        binit(&so, sb, sizeof(sb));
        /* `read -ra; parts <<< "$line"`: a `;` put inside the command, and
         * `read -ra; parts = "$line"` after it (a model tester's rounds 1329 and 1330) */
        if (tokIs(&t[k], "read") && e - k >= 2 && e < j && t[e - 1].a[0] == '-' && t[e - 1].b[-1] == 'a' &&
            e + 4 <= j && t[e + 1].k == SH_T_WORD && (t[e + 2].k == SH_T_HERE || tokIs(&t[e + 2], "=")) &&
            t[e + 3].k == SH_T_WORD && (e + 4 == j || t[e + 4].k == SH_T_SEMI)) {
            Tok jt[MAXTOK];
            int n = 0;
            for (int q = k; q < e + 4; q++)
                if (q != e) jt[n++] = t[q];
            jt[n - 2].k = SH_T_HERE;
            if (!xlCommand(cx, jt, 0, n, &so, opens)) return false;
            e += 4;
        } else if (!xlCommand(cx, t, k, e, &so, opens)) return false;
        if (so.u) {
            if (o->u) bput(o, " ");
            bput(o, sb);
        }
        if (*opens && e < j) return false;
        k = e;
    }
    return o->ok;
}

/* ---- lines ---- */

static const char *lineAt(const char *src, int line) { return hintLineAt(src, line); }

/* a `#` comment's start: not in a string, not `$#` or `${#` */
static const char *commentAt(const char *a, const char *b) {
    for (const char *c = a; c < b; c++) {
        if (*c == '\\') {
            c++;
            continue;
        }
        if (*c == '\'') {
            const char *e = sqEnd(c, b);
            if (!e) return NULL;
            c = e;
            continue;
        }
        if (*c == '"') {
            const char *e = dqEnd(c, b);
            if (!e) return NULL;
            c = e;
            continue;
        }
        if (*c == '$' && c + 1 < b && (c[1] == '(' || c[1] == '{')) {
            const char *e = dollarEnd(c, b);
            if (!e) return NULL;
            c = e - 1;
            continue;
        }
        if (*c == '#' && (c == a || c[-1] == ' ' || c[-1] == '\t' || c[-1] == ';')) return c;
        if (*c == '/' && c + 1 < b && c[1] == '/' && (c == a || c[-1] == ' ')) return c;
    }
    return NULL;
}

/* a function's head, `name() {` or `function name {`: its name */
static bool fnHead(const char *a, const char *b, const char **na, const char **ne, const char **rest) {
    const char *c = a;
    if (b - c > 9 && strncmp(c, "function ", 9) == 0) c = skipSp(c + 9, b);
    const char *s = c;
    while (c < b && (wordCh(*c) || *c == '-')) c++;
    if (c == s || !identStart(*s)) return false;
    const char *e = c;
    c = skipSp(c, b);
    if (c + 1 < b && c[0] == '(' && c[1] == ')') c = skipSp(c + 2, b);
    else if (s == a) return false;
    if (c >= b || *c != '{') return false;
    *na = s;
    *ne = e;
    *rest = c + 1;
    return true;
}

/* ---- lines the tester has put in Aether already ---- */

/* `Int`, `Text[]`, `Map[Text, Int]` */
static bool aethType(const char *a, const char *b, ST *t) {
    trimSp(&a, &b);
    t->shape = SH_S_SCALAR;
    if (b - a > 2 && b[-1] == ']' && b[-2] == '[') {
        t->shape = SH_S_LIST;
        b -= 2;
    } else if (b - a > 5 && !strncmp(a, "Map[", 4) && b[-1] == ']') {
        const char *c = memchr(a, ',', (size_t)(b - a));
        if (!c) return false;
        t->shape = SH_S_MAP;
        a = c + 1;
        b--;
        trimSp(&a, &b);
    }
    if (spanIs(a, b, "Int")) t->k = SH_K_INT;
    else if (spanIs(a, b, "Real")) t->k = SH_K_REAL;
    else if (spanIs(a, b, "Text")) t->k = SH_K_TEXT;
    else if (spanIs(a, b, "Bool")) t->k = SH_K_BOOL;
    else return false;
    return true;
}

static bool aethLine(const char *a, const char *b) {
    if (b - a > 4 && !strncmp(a, "let ", 4)) {
        /* Aether's `let x: T = v` or `let x = v`, not Bash's `let x=v` */
        const char *c = skipSp(a + 4, b), *ne = c;
        if (c < b && *c == '(') return true;
        while (ne < b && wordCh(*ne)) ne++;
        const char *d = skipSp(ne, b);
        return ne > c && d < b && (*d == ':' || (*d == '=' && d > ne && d + 1 < b && d[1] != '='));
    }
    static const char *const kStart[] = { "loop ", "fn ", "fx {", "fx{", "ret ", "ret;", "} else", NULL };
    for (int i = 0; kStart[i]; i++)
        if ((size_t)(b - a) >= strlen(kStart[i]) && !strncmp(a, kStart[i], strlen(kStart[i]))) return true;
    if (b - a > 4 && !strncmp(a, "if ", 3) && memchr(a, '{', (size_t)(b - a)) && (b[-1] == '{' || b[-1] == '}')) {
        /* Bash's `if` has its `then` */
        for (const char *c = a; c + 2 <= b; c++)
            if ((c + 4 <= b && !strncmp(c, "then", 4) && (c + 4 == b || !wordCh(c[4])) && !wordCh(c[-1])) ||
                !strncmp(c, "[[", 2) || !strncmp(c, "((", 2) || !strncmp(c, "[ ", 2))
                return false;
        return true;
    }
    /* `x = v;`, `n += 1;`, `m[k] = v;` */
    if (b - a > 4 && b[-1] == ';' && identStart(*a)) {
        const char *c = a;
        while (c < b && wordCh(*c)) c++;
        if (c < b && *c == '[') {
            int d = 0;
            for (; c < b; c++) {
                if (*c == '[') d++;
                else if (*c == ']' && --d == 0) {
                    c++;
                    break;
                }
            }
        }
        if (c >= b || *c != ' ') return false;
        c = skipSp(c, b);
        if (c < b && strchr("+-*/", *c) && c + 1 < b && c[1] == '=') c++;
        return c + 1 < b && *c == '=' && c[1] == ' ';
    }
    return false;
}

/* the end of an Aether expression: the `;`, `,`, `)`, `]` or ` {` that ends it at its level */
static const char *aethExprEnd(const char *a, const char *b, bool brace) {
    int d = 0;
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            const char *e = dqEnd(c, b);
            if (!e) return b;
            c = e;
            continue;
        }
        if (*c == '(' || *c == '[') d++;
        else if (*c == ')' || *c == ']') {
            if (d-- == 0) return c;
        } else if (d == 0 && (*c == ';' || *c == ',')) return c;
        else if (d == 0 && brace && *c == '{' && c > a && c[-1] == ' ') return c - 1;
    }
    return b;
}

/* an Aether expression's type, as far as its first operand tells it */
static bool aethExprType(SCx *cx, const char *a, const char *b, ST *t, int *places) {
    trimSp(&a, &b);
    *places = -1;
    *t = (ST){ SH_K_NONE, SH_S_SCALAR };
    if (pscalStackLow()) return false;
    if (a >= b) return false;
    static const struct {
        const char *call;
        int k, shape;
    } kCalls[] = {
        { "split(", SH_K_TEXT, SH_S_LIST },        { "keys(", SH_K_TEXT, SH_S_LIST },      { "sorted(keys(", SH_K_TEXT, SH_S_LIST },
        { "length(", SH_K_INT, SH_S_SCALAR },      { "parse_int(", SH_K_INT, SH_S_SCALAR }, { "int(", SH_K_INT, SH_S_SCALAR },
        { "parse_float(", SH_K_REAL, SH_S_SCALAR }, { "real(", SH_K_REAL, SH_S_SCALAR },   { "format_float(", SH_K_TEXT, SH_S_SCALAR },
        { "int_to_text(", SH_K_TEXT, SH_S_SCALAR }, { "join(", SH_K_TEXT, SH_S_SCALAR },   { "trim(", SH_K_TEXT, SH_S_SCALAR },
        { "is_digit(", SH_K_BOOL, SH_S_SCALAR },   { "has(", SH_K_BOOL, SH_S_SCALAR },
    };
    for (size_t i = 0; i < sizeof(kCalls) / sizeof(kCalls[0]); i++)
        if ((size_t)(b - a) > strlen(kCalls[i].call) && !strncmp(a, kCalls[i].call, strlen(kCalls[i].call))) {
            *t = (ST){ kCalls[i].k, kCalls[i].shape };
            return true;
        }
    if (*a == '"') {
        *t = (ST){ SH_K_TEXT, SH_S_SCALAR };
        return true;
    }
    if (isdigit((unsigned char)*a) || (*a == '-' && a + 1 < b && isdigit((unsigned char)a[1]))) {
        const char *c = a + 1;
        while (c < b && (isdigit((unsigned char)*c) || *c == '.')) c++;
        *t = (ST){ memchr(a, '.', (size_t)(c - a)) ? SH_K_REAL : SH_K_INT, SH_S_SCALAR };
        return true;
    }
    if (spanIs(a, b, "true") || spanIs(a, b, "false")) {
        *t = (ST){ SH_K_BOOL, SH_S_SCALAR };
        return true;
    }
    if (*a == '{') {
        *t = (ST){ SH_K_NONE, SH_S_MAP };
        return true;
    }
    if (*a == '[') {
        const char *e = aethExprEnd(a + 1, b, false);
        ST et;
        int ep;
        if (e > a + 1) aethExprType(cx, a + 1, e, &et, &ep);
        else et.k = SH_K_NONE;
        *t = (ST){ et.k, SH_S_LIST };
        return true;
    }
    if (!strncmp(a, "get(", 4)) {
        const char *ne = a + 4;
        while (ne < b && wordCh(*ne)) ne++;
        SVar *v = findV(cx, a + 4, ne);
        if (!v) return false;
        *t = (ST){ v->t.k, SH_S_SCALAR };
        return true;
    }
    if (identStart(*a)) {
        const char *ne = a;
        while (ne < b && wordCh(*ne)) ne++;
        SVar *v = findV(cx, a, ne);
        SFn *f = v ? NULL : findF(cx, a, ne);
        if (f && ne < b && *ne == '(') {
            *t = f->ret;
            *places = f->retPlaces;
            return f->retSet;
        }
        if (!v) return false;
        noteUse(cx, v);
        *t = v->t;
        *places = v->places;
        if (ne < b && *ne == '[') t->shape = SH_S_SCALAR;
        /* `a / b` of `Int`s is a `Real` */
        for (const char *c = ne; c + 2 < b; c++)
            if (c[0] == ' ' && c[1] == '/' && c[2] == ' ' && t->k == SH_K_INT) t->k = SH_K_REAL;
        return t->k != SH_K_NONE;
    }
    return false;
}

/* a name an Aether line declares */
static void aethDeclare(SCx *cx, const char *na, const char *ne, ST t, int places, bool loopVar) {
    SVar *v = addV(cx, na, ne, cx->fnCur >= 0);
    if (!v) return;
    if (cx->typesOnly) {
        v->fixed = true;
        if (t.k != SH_K_NONE || v->t.k == SH_K_NONE) v->t = t;
        v->shape = t.shape;
        if (places >= 0) v->places = places;
        if (loopVar) v->loopVar = true;
        if (!v->seen) {
            v->seen = true;
            v->firstLine = cx->line;
            v->firstDepth = cx->L[cx->line].inDepth;
        }
        noteUse(cx, v);
    } else v->declared = true;
}

/* the names an Aether line declares, and the `ret` of a Bash function written in Aether */
static void aethScan(SCx *cx, int l) {
    SLine *L = &cx->L[l];
    const char *a = L->a, *b = L->b;
    char prev = '{';
    for (const char *c = a; c < b; c++) {
        if (*c == ' ' || *c == '\t') continue;
        if (*c == '"') {
            const char *e = dqEnd(c, b);
            if (!e) return;
            c = e;
            prev = '"';
            continue;
        }
        bool start = prev == '{' || prev == ';' || prev == '}';
        prev = *c;
        if (!start) continue;
        if (b - c > 4 && !strncmp(c, "let ", 4)) {
            const char *na = skipSp(c + 4, b), *ne = na;
            while (ne < b && wordCh(*ne)) ne++;
            const char *d = skipSp(ne, b), *eq = memchr(d, '=', (size_t)(b - d));
            if (!eq || ne == na) continue;
            const char *ve = aethExprEnd(eq + 1, b, false);
            ST t = { SH_K_NONE, SH_S_SCALAR };
            int places = -1;
            ST et;
            int ep;
            bool known = aethExprType(cx, eq + 1, ve, &et, &ep);
            if (*d == ':') {
                if (!aethType(d + 1, eq, &t)) continue;
                if (known && t.k == SH_K_REAL) places = ep;
            } else if (known) {
                t = et;
                places = ep;
            }
            if (t.shape == SH_S_SCALAR && t.k == SH_K_REAL && places < 0 && known && et.k == SH_K_REAL) places = ep;
            aethDeclare(cx, na, ne, t, places, false);
            c = ve - 1;
            prev = ' ';
        } else if (b - c > 5 && !strncmp(c, "loop ", 5)) {
            const char *na = skipSp(c + 5, b), *ne = na;
            while (ne < b && wordCh(*ne)) ne++;
            const char *in = skipSp(ne, b);
            if (ne == na || b - in < 3 || strncmp(in, "in ", 3)) continue;
            const char *ea = in + 3, *ee = aethExprEnd(ea, b, true);
            ST t = { SH_K_NONE, SH_S_SCALAR }, et;
            int ep;
            bool range = false;
            for (const char *z = ea; z + 1 < ee; z++)
                if (z[0] == '.' && z[1] == '.') range = true;
            if (range) t.k = SH_K_INT;
            else if (aethExprType(cx, ea, ee, &et, &ep) && et.shape == SH_S_LIST) t.k = et.k;
            aethDeclare(cx, na, ne, t, -1, true);
        } else if (b - c > 3 && !strncmp(c, "fn ", 3) && cx->fnCur >= 0) {
            SFn *f = &cx->f[cx->fnCur];
            const char *pa = memchr(c, '(', (size_t)(b - c));
            if (!pa) continue;
            const char *pe = aethExprEnd(pa + 1, b, false);
            int np = 0;
            for (const char *z = pa + 1; z < pe && np < 9;) {
                const char *ce = z;
                int d = 0;
                while (ce < pe && !(d == 0 && *ce == ',')) {
                    if (*ce == '[') d++;
                    else if (*ce == ']') d--;
                    ce++;
                }
                const char *na = skipSp(z, ce), *ne = na;
                while (ne < ce && wordCh(*ne)) ne++;
                const char *colon = skipSp(ne, ce);
                ST t;
                if (ne > na && colon < ce && *colon == ':' && aethType(colon + 1, ce, &t)) {
                    aethDeclare(cx, na, ne, t, -1, false);
                    SVar *v = findV(cx, na, ne);
                    if (v) {
                        f->pvar[np] = (int)(v - cx->v);
                        v->paramOf = cx->fnCur;
                        v->paramN = np + 1;
                    }
                    np++;
                }
                z = ce + 1;
            }
            f->nparams = np;
            c = pe;
        } else if (b - c > 4 && !strncmp(c, "ret ", 4) && cx->fnCur >= 0 && cx->typesOnly) {
            SFn *f = &cx->f[cx->fnCur];
            const char *ve = aethExprEnd(c + 4, b, false);
            ST et;
            int ep;
            if (!f->retSet && aethExprType(cx, c + 4, ve, &et, &ep)) {
                f->ret = et;
                f->retPlaces = ep;
                f->retSet = true;
            }
        }
    }
}

/* `let skipped: Int = 0` with no `;`, `let level: Type = ${parts[0]}` and
 * `let lines = ("a" "b")`: a Bash line given a `let`, its value still Bash's
 * (a model tester's round 1327) */
static bool halfLet(const char *a, const char *b) {
    if (b - a < 6 || strncmp(a, "let ", 4) || b[-1] == '{') return false;
    /* `... { a; }`, not `${parts[0]}` */
    if (b[-1] == '}' && (b[-2] == ' ' || b[-2] == ';')) return false;
    /* one statement: no `;` before its end */
    for (const char *z = a; z + 1 < b; z++) {
        if (*z == '"') {
            const char *e = dqEnd(z, b);
            if (!e) break;
            z = e;
            continue;
        }
        if (*z == ';') return false;
    }
    const char *na = skipSp(a + 4, b), *ne = na;
    while (ne < b && wordCh(*ne)) ne++;
    if (ne == na) return false;
    const char *c = skipSp(ne, b), *ta = NULL, *te = NULL;
    if (c < b && *c == ':') {
        ta = c + 1;
        while (c < b && *c != '=') c++;
        te = c;
    }
    if (c >= b || *c != '=' || (c + 1 < b && c[1] == '=')) return false;
    const char *v = skipSp(c + 1, b);
    ST t;
    if (b[-1] != ';' || (ta && !aethType(ta, te, &t))) return true;
    /* `("a" "b")`: Bash's list, its strings side by side */
    if (v + 1 < b && v[0] == '(' && v[1] == '"')
        for (const char *z = v; z + 2 < b; z++)
            if (z[0] == '"' && z[1] == ' ' && z[2] == '"') return true;
    for (const char *z = v; z < b; z++) {
        if (*z == '"') {
            const char *e = dqEnd(z, b);
            if (!e) return true;
            for (const char *q = z; q < e; q++)
                if (*q == '$' && q + 1 < e && (identStart(q[1]) || q[1] == '{' || q[1] == '(')) return true;
            z = e;
            continue;
        }
        if (*z == '$') return true;
    }
    return false;
}

static int xlLine(SCx *cx, int l, SBuf *o);

/* a `case W in` line whose arms are each `pats) cmds ;;` on a line, to its
 * `esac`: told as one `if`, its other lines going with it */
static int xlCase(SCx *cx, int l, SBuf *o) {
    SLine *L = &cx->L[l];
    const char *c = skipSp(L->a, L->b);
    if (!(L->b - c > 5 && strncmp(c, "case ", 5) == 0)) return -1;
    const char *wa = skipSp(c + 5, L->b), *we = wordEnd(wa, L->b);
    if (!we) return SH_X_FAIL;
    const char *in = skipSp(we, L->b);
    if (!(L->b - in == 2 && strncmp(in, "in", 2) == 0)) return SH_X_FAIL;
    char sb[EB];
    SBuf so;
    binit(&so, sb, sizeof(sb));
    EV sv;
    if (!wordVal(cx, wa, we, &so, &sv)) return SH_X_FAIL;
    char chain[EB * 2];
    SBuf co;
    binit(&co, chain, sizeof(chain));
    int narms = 0;
    bool firstEmpty = false;
    char firstConds[EB];
    SBuf fc;
    binit(&fc, firstConds, sizeof(firstConds));
    int end = 0;
    bool dflt = false;
    char dbody[EB];
    SBuf dbo;
    binit(&dbo, dbody, sizeof(dbody));
    for (int k = l + 1; k <= cx->n; k++) {
        SLine *A = &cx->L[k];
        if (A->kind == SH_L_BLANK || A->kind == SH_L_COMMENT) continue;
        const char *p = A->a;
        if (A->b - p == 4 && strncmp(p, "esac", 4) == 0) {
            end = k;
            break;
        }
        const char *rp = NULL;
        for (const char *z = p; z < A->b; z++)
            if (*z == ')') {
                rp = z;
                break;
            }
        if (!rp || A->b - p < 3 || strncmp(A->b - 2, ";;", 2) != 0) return SH_X_FAIL;
        cx->line = k;
        const char *ba = rp + 1, *bb2 = A->b - 2;
        Tok t[MAXTOK];
        int n = tokenize(ba, bb2, t, MAXTOK);
        if (n < 0) return SH_X_FAIL;
        char bodyB[EB];
        SBuf bo;
        binit(&bo, bodyB, sizeof(bodyB));
        int opens = 0;
        if (!xlList(cx, t, 0, n, &bo, &opens) || opens) return SH_X_FAIL;
        cx->line = l;
        if (rp - p == 1 && *p == '*') {
            dflt = true;
            bput(&dbo, bodyB);
            continue;
        }
        if (dflt) return SH_X_FAIL;
        char cond[EB];
        SBuf cdo;
        binit(&cdo, cond, sizeof(cond));
        int np = 0;
        for (const char *z = p; z < rp;) {
            const char *pe = z;
            while (pe < rp && *pe != '|') pe++;
            const char *pa = z, *pb = pe;
            trimSp(&pa, &pb);
            if (pb - pa >= 2 && (*pa == '"' || *pa == '\'') && pb[-1] == *pa) {
                pa++;
                pb--;
            }
            for (const char *q = pa; q < pb; q++)
                if (*q == '*' || *q == '?' || *q == '[' || *q == '$') return SH_X_FAIL;
            if (np++) bput(&cdo, " || ");
            bput(&cdo, sb);
            bput(&cdo, " == ");
            putStr(&cdo, pa, pb);
            z = pe + 1;
        }
        if (narms == 0) {
            firstEmpty = bo.u == 0;
            bput(&fc, cond);
        }
        bputf(&co, "%s%s %s { %s%s}", narms ? " else if" : "if", "", cond, bodyB, bo.u ? " " : "");
        narms++;
    }
    if (!end || narms == 0) return SH_X_FAIL;
    if (narms == 1 && firstEmpty && dflt) {
        /* `a|b) ;; *) skip ;;`: the other values do the default */
        char neg[EB];
        SBuf no;
        binit(&no, neg, sizeof(neg));
        for (char *z = firstConds; *z;) {
            char *bar = strstr(z, " || ");
            if (bar) *bar = '\0';
            char *eq = strstr(z, " == ");
            if (!eq) return SH_X_FAIL;
            if (no.u) bput(&no, " && ");
            bputf(&no, "%.*s != %s", (int)(eq - z), z, eq + 4);
            if (!bar) break;
            z = bar + 4;
        }
        bputf(o, "if %s { %s }", neg, dbody);
    } else {
        bput(o, chain);
        if (dflt) bputf(o, " else { %s }", dbody);
    }
    L->spanEnd = end;
    for (int k = l + 1; k <= end; k++)
        if (cx->L[k].kind == SH_L_CODE) {
            cx->L[k].res = SH_X_DEL;
            snprintf(cx->L[k].why, sizeof(cx->L[k].why), "line %d holds the whole `case`", l);
        }
    cx->forms |= SH_F_CASE | SH_F_IF;
    return o->ok ? SH_X_OK : SH_X_FAIL;
}

/* `<<'EOF'`, `<<EOF`, `<<-EOF` in a line: its delimiter */
static bool hereOpen(const char *a, const char *b, char *dl, size_t dn, bool *q, bool *dash) {
    for (const char *c = a; c + 1 < b; c++) {
        if (*c == '\'') {
            const char *e = sqEnd(c, b);
            if (!e) return false;
            c = e;
            continue;
        }
        if (*c == '"') {
            const char *e = dqEnd(c, b);
            if (!e) return false;
            c = e;
            continue;
        }
        if (c[0] != '<' || c[1] != '<' || (c + 2 < b && c[2] == '<') || (c > a && c[-1] == '<')) continue;
        const char *z = c + 2;
        *dash = z < b && *z == '-';
        if (*dash) z++;
        z = skipSp(z, b);
        *q = false;
        const char *da = z, *de;
        if (z < b && (*z == '\'' || *z == '"')) {
            *q = true;
            da = z + 1;
            de = memchr(da, *z, (size_t)(b - da));
            if (!de) return false;
        } else {
            de = da;
            while (de < b && wordCh(*de)) de++;
        }
        if (de == da || (size_t)(de - da) >= dn) return false;
        memcpy(dl, da, (size_t)(de - da));
        dl[de - da] = '\0';
        return true;
    }
    return false;
}

/* `data=$(cat <<'EOF'` ... `EOF` `)`, `mapfile -t data <<'EOF'`: a `Text[]` of the lines */
static bool hereLine(SCx *cx, int l, SBuf *o) {
    SLine *L = &cx->L[l];
    const char *a = L->a, *b = L->b, *na = a, *ne = a, *hp;
    while (ne < b && wordCh(*ne)) ne++;
    if (ne + 2 < b && ne[0] == '=' && ne[1] == '$' && ne[2] == '(') {
        const char *c = skipSp(ne + 3, b);
        if (b - c < 4 || strncmp(c, "cat", 3) != 0 || wordCh(c[3])) return false;
        hp = skipSp(c + 3, b);
    } else if (spanIs(na, ne, "mapfile") || spanIs(na, ne, "readarray")) {
        const char *c = skipSp(ne, b);
        if (b - c >= 2 && c[0] == '-' && c[1] == 't') c = skipSp(c + 2, b);
        na = ne = c;
        while (ne < b && wordCh(*ne)) ne++;
        hp = skipSp(ne, b);
    } else return false;
    if (!isIdentSpan(na, ne) || b - hp < 3 || hp[0] != '<' || hp[1] != '<' || hp[2] == '<') return false;
    int last = L->hereDelim - 1;
    while (last > l && skipSp(cx->L[last].ls, cx->L[last].le) == cx->L[last].le) last--;
    char lb[EB * 3];
    SBuf lo;
    binit(&lo, lb, sizeof(lb));
    bput(&lo, "[");
    for (int k = l + 1; k <= last; k++) {
        const char *ka = cx->L[k].ls, *kb = cx->L[k].le;
        if (L->hereDash)
            while (ka < kb && *ka == '\t') ka++;
        while (kb > ka && kb[-1] == '\r') kb--;
        if (!L->hereQuoted && (memchr(ka, '$', (size_t)(kb - ka)) || memchr(ka, '`', (size_t)(kb - ka)) ||
                               memchr(ka, '\\', (size_t)(kb - ka))))
            return false;
        if (k > l + 1) bput(&lo, ", ");
        putStr(&lo, ka, kb);
    }
    bput(&lo, "]");
    if (!lo.ok) return false;
    SVar *v = addV(cx, na, ne, cx->fnCur >= 0);
    if (!v || !assignTo(cx, v, lb, (EV){ { SH_K_TEXT, SH_S_LIST }, -1, SH_P_PRIM }, o, false)) return false;
    L->spanEnd = L->hereEnd;
    cx->forms |= SH_F_HERE;
    return o->ok;
}

/* `is_whole() { [[ "$1" =~ ^[0-9]+$ ]]; }`: a test, so `-> Bool`, its `$1` a parameter `s` */
static bool predFn(SCx *cx, SFn *f, const char *a, const char *b, SBuf *o) {
    trimSp(&a, &b);
    if (b <= a || b[-1] != '}') return false;
    b--;
    trimSp(&a, &b);
    while (b > a && (b[-1] == ';' || b[-1] == ' ')) b--;
    if (b <= a) return false;
    int maxN = 0;
    for (const char *z = a; z + 1 < b; z++)
        if (*z == '$' && z[1] >= '1' && z[1] <= '9' && z[1] - '0' > maxN) maxN = z[1] - '0';
    for (int p = 1; p <= maxN; p++) {
        if (f->pvar[p - 1] >= 0) continue;
        if (!cx->typesOnly) return false;
        char nm[8];
        snprintf(nm, sizeof(nm), p == 1 ? "s" : "s%d", p);
        SVar *v = addV(cx, nm, nm + strlen(nm), true);
        if (!v) return false;
        f->pvar[p - 1] = (int)(v - cx->v);
        v->paramOf = (int)(f - cx->f);
        v->paramN = p;
        v->seen = true;
        v->firstLine = cx->line;
        if (p > f->nparams) f->nparams = p;
    }
    Tok t[MAXTOK];
    int n = tokenize(a, b, t, MAXTOK);
    if (n <= 0) return false;
    f->pred = true;
    f->ret = (ST){ SH_K_BOOL, SH_S_SCALAR };
    f->retSet = true;
    char cb[EB];
    SBuf co;
    binit(&co, cb, sizeof(cb));
    int cp;
    if (!condOf(cx, t, 0, n, &co, &cp)) return false;
    bputf(o, "ret %s;", cb);
    cx->forms |= SH_F_PRED;
    return o->ok;
}

static int xlLine(SCx *cx, int l, SBuf *o) {
    SLine *L = &cx->L[l];
    cx->line = l;
    cx->forms = 0;
    cx->ntmp = 0;
    cx->ifsLine = false;
    if (L->kind == SH_L_BLANK) return SH_X_SAME;
    if (L->kind == SH_L_COMMENT) {
        if (L->cm[0] != '#') return SH_X_SAME;
        if (l == 1 && L->cm[1] == '!') return SH_X_SAME;
        const char *t = skipSp(L->cm + 1, L->le), *te = L->le;
        trimSp(&t, &te);
        bputf(o, "// %.*s", (int)(te - t), t);
        L->forms = SH_F_CMT;
        return o->ok ? SH_X_OK : SH_X_FAIL;
    }
    if (L->res == SH_X_DEL && L->spanEnd < 0) return SH_X_DEL;
    /* the function this line is in */
    cx->fnCur = -1;
    for (int i = 0; i < cx->nf; i++)
        if (l >= cx->f[i].line && l <= cx->f[i].endLine) cx->fnCur = i;
    char bb[EB * 3];
    SBuf body2;
    binit(&body2, bb, sizeof(bb));
    const char *c = L->a;
    /* `set -euo pipefail`, `exit 0`: Aether stops at an error and ends at its last line */
    if ((L->b - c >= 4 && strncmp(c, "set ", 4) == 0) || spanIs(c, L->b, "exit 0") || spanIs(c, L->b, "exit")) {
        snprintf(L->why, sizeof(L->why), "%s", c[0] == 's' ? "an Aether program stops at its first error"
                                                           : "an Aether program ends after its last line");
        return SH_X_DEL;
    }
    /* the hoisted names' `let`s */
    char hb[EB];
    SBuf ho;
    binit(&ho, hb, sizeof(hb));
    if (!cx->typesOnly)
        for (int i = 0; i < cx->nv; i++) {
            SVar *v = &cx->v[i];
            if (v->hoistLine != l || v->declared) continue;
            char tt[48];
            const char *dv = defaultOf(v->t);
            if (!typeText(v->t, tt, sizeof(tt)) || !dv) return SH_X_FAIL;
            bputf(&ho, "%slet %s: %s = %s;", ho.u ? " " : "", v->name, tt, dv);
            v->declared = true;
        }
    if (L->aeth) {
        /* in Aether already: what it declares, and the `let`s it must carry */
        aethScan(cx, l);
        if (!ho.u) return SH_X_SAME;
        bputf(o, "%s %.*s", hb, (int)(L->b - L->a), L->a);
        L->forms = SH_F_DECL;
        return o->ok ? SH_X_OK : SH_X_FAIL;
    }
    /* a function's head */
    const char *na, *ne, *rest;
    if (L->hereEnd > l) {
        if (!hereLine(cx, l, &body2)) return SH_X_FAIL;
    } else if (fnHead(c, L->b, &na, &ne, &rest)) {
        SFn *f = findF(cx, na, ne);
        if (!f) return SH_X_FAIL;
        cx->fnCur = (int)(f - cx->f);
        const char *r1 = skipSp(rest, L->b);
        char pb[EB];
        SBuf po;
        binit(&po, pb, sizeof(pb));
        if (r1 < L->b && !predFn(cx, f, r1, L->b, &po)) return SH_X_FAIL;
        bputf(&body2, "fn %s(", f->name);
        for (int p = 0; p < f->nparams; p++) {
            if (f->pvar[p] < 0) return SH_X_FAIL;
            SVar *v = &cx->v[f->pvar[p]];
            char tt[48];
            if (!typeText(v->t, tt, sizeof(tt)) && !cx->typesOnly) return SH_X_FAIL;
            bputf(&body2, "%s%s: %s", p ? ", " : "", v->name, cx->typesOnly ? "T" : tt);
            v->declared = true;
        }
        char rt[48] = "Void";
        if (f->pred) snprintf(rt, sizeof(rt), "Bool");
        else if (f->value && !typeText(f->ret, rt, sizeof(rt)) && !cx->typesOnly) return SH_X_FAIL;
        bputf(&body2, ") -> %s {", rt);
        if (po.u) bputf(&body2, " %s }", pb);
        else cx->forms |= SH_F_FN;
    } else if (halfLet(c, L->b)) {
        /* `let level: Type = ${parts[0]}`: the Bash `level=${parts[0]}` it stands for */
        const char *na = skipSp(c + 4, L->b), *ne = na;
        while (ne < L->b && wordCh(*ne)) ne++;
        const char *q = skipSp(ne, L->b), *ta = NULL, *te = NULL;
        if (*q == ':') {
            ta = q + 1;
            while (q < L->b && *q != '=') q++;
            te = q;
        }
        const char *va = skipSp(q + 1, L->b), *vb = L->b;
        while (vb > va && (vb[-1] == ';' || vb[-1] == ' ')) vb--;
        char wb[EB * 2];
        int wn = snprintf(wb, sizeof(wb), "%.*s=%.*s", (int)(ne - na), na, (int)(vb - va), va);
        if (wn <= 0 || (size_t)wn >= sizeof(wb)) return SH_X_FAIL;
        /* `("a" "b")` with a space after `=`'s `(` and none in its strings */
        Tok w = { SH_T_WORD, wb, wb + wn };
        ST dt;
        SVar *v = addV(cx, na, ne, cx->fnCur >= 0);
        if (v && cx->typesOnly && ta && aethType(ta, te, &dt)) {
            v->as |= kBit(dt.k);
            if (dt.shape != SH_S_SCALAR) v->shape = dt.shape;
        }
        if (!xlAssign(cx, &w, &body2, cx->fnCur >= 0)) return SH_X_FAIL;
    } else {
        int cr = xlCase(cx, l, &body2);
        if (cr == SH_X_FAIL) return SH_X_FAIL;
        if (cr < 0) {
            Tok t[MAXTOK];
            int n = tokenize(c, L->b, t, MAXTOK);
            if (n < 0) return SH_X_FAIL;
            int k = 0;
            /* the closers in front */
            while (k < n) {
                if (tokIs(&t[k], "fi") || tokIs(&t[k], "done") || tokIs(&t[k], "esac") || tokIs(&t[k], "}")) {
                    bput(&body2, body2.u ? " }" : "}");
                    cx->forms |= SH_F_CLOSE;
                    k++;
                    /* `done <<< "$data"`: its loop's head reads the lines */
                    if (k + 1 < n && t[k].k == SH_T_HERE && t[k + 1].k == SH_T_WORD && L->doneHere) k += 2;
                    if (k < n && t[k].k == SH_T_REDIR) return SH_X_FAIL;
                    if (k < n && t[k].k == SH_T_SEMI) k++;
                    continue;
                }
                if (tokIs(&t[k], "else")) {
                    bput(&body2, body2.u ? " } else {" : "} else {");
                    cx->forms |= SH_F_IF;
                    k++;
                    continue;
                }
                if (tokIs(&t[k], "elif")) {
                    int th = kwAtLevel(t, k + 1, n, "then");
                    if (th < 0) return SH_X_FAIL;
                    int ce = th;
                    if (t[ce - 1].k == SH_T_SEMI) ce--;
                    char cb[EB];
                    SBuf co;
                    binit(&co, cb, sizeof(cb));
                    int cp;
                    if (!condOf(cx, t, k + 1, ce, &co, &cp)) return SH_X_FAIL;
                    bputf(&body2, "%s} else if %s {", body2.u ? " " : "", cb);
                    cx->forms |= SH_F_IF;
                    k = th + 1;
                    continue;
                }
                break;
            }
            if (k < n) {
                char sb[EB * 2];
                SBuf so;
                binit(&so, sb, sizeof(sb));
                int opens = 0;
                if (!xlList(cx, t, k, n, &so, &opens)) return SH_X_FAIL;
                if (so.u) {
                    if (body2.u) bput(&body2, " ");
                    bput(&body2, sb);
                }
            }
        }
    }
    if (ho.u) {
        bput(o, hb);
        if (body2.u) bput(o, " ");
    }
    bput(o, bb);
    if (L->cm && L->cm[0] == '#') {
        const char *t = skipSp(L->cm + 1, L->le), *te = L->le;
        trimSp(&t, &te);
        bputf(o, " // %.*s", (int)(te - t), t);
        cx->forms |= SH_F_CMT;
    }
    if (!o->ok || !body2.ok || !ho.ok) return SH_X_FAIL;
    L->forms = cx->forms;
    if (o->u == 0) {
        if (cx->ifsLine) snprintf(L->why, sizeof(L->why), "`split(text, \",\")` takes its separator itself");
        else snprintf(L->why, sizeof(L->why), "Aether declares a name where it is first set");
        return SH_X_DEL;
    }
    /* the same as the line, but for spaces */
    char x1[3000], x2[3000];
    size_t k1 = 0, k2 = 0;
    for (const char *z = L->a; z < (L->cm ? L->le : L->b) && k1 + 1 < sizeof(x1); z++)
        if (*z != ' ' && *z != '\t' && *z != '\r') x1[k1++] = *z;
    for (const char *z = o->s; *z && k2 + 1 < sizeof(x2); z++)
        if (*z != ' ' && *z != '\t') x2[k2++] = *z;
    x1[k1] = x2[k2] = '\0';
    if (!strcmp(x1, x2)) return SH_X_SAME;
    return SH_X_OK;
}

/* ---- the program ---- */

bool aetherLooksLikeSh(const char *src) {
    if (!src) return false;
    if (strstr(src, "my $") || strstr(src, "<?php") || strstr(src, "Dim ") || strstr(src, "foreach (") ||
        strstr(src, "Write-Output") || strstr(src, "Write-Host") || strstr(src, "@(") || strstr(src, "@{"))
        return false;
    unsigned marks = 0;
    bool echoStmt = false, dollarName = false;
    if (!strncmp(src, "#!/bin/bash", 11) || !strncmp(src, "#!/usr/bin/env bash", 19) || !strncmp(src, "#!/bin/sh", 9))
        marks |= 1u;
    for (const char *ls = src; *ls;) {
        const char *le = lineEnd(ls), *a = ls, *b = le;
        trimSp(&a, &b);
        if (spanIs(a, b, "fi") || spanIs(a, b, "done") || spanIs(a, b, "esac") || spanIs(a, b, "then") ||
            spanIs(a, b, "do") || (b - a > 4 && !strncmp(a, "done", 4) && (a[4] == ' ' || a[4] == ';')) ||
            (b - a > 2 && !strncmp(a, "fi", 2) && (a[2] == ';' || a[2] == ' ')))
            marks |= 2u;
        if ((b - a >= 6 && !strncmp(b - 6, "; then", 6)) || (b - a >= 4 && !strncmp(b - 4, "; do", 4)) ||
            (b - a >= 5 && !strncmp(b - 5, ";then", 5)))
            marks |= 4u;
        if ((b - a > 9 && !strncmp(a, "declare -", 9)) || (b - a > 6 && !strncmp(a, "local ", 6)))
            marks |= 8u;
        if ((b - a > 5 && !strncmp(a, "echo ", 5)) || (b - a > 7 && !strncmp(a, "printf ", 7))) {
            marks |= 16u;
            const char *w = skipSp(a + (a[0] == 'e' ? 5 : 7), b);
            if (w < b && (*w == '"' || *w == '\'' || *w == '$')) echoStmt = true;
        }
        /* PowerShell's and PHP's `$x = 1`: a Bash name is set without its `$` */
        if (b - a > 2 && a[0] == '$' && identStart(a[1])) {
            const char *z = a + 1;
            while (z < b && wordCh(*z)) z++;
            z = skipSp(z, b);
            if (z < b && (*z == '=' || ((*z == '+' || *z == '-') && z + 1 < b && (z[1] == '=' || z[1] == *z))))
                return false;
        }
        for (const char *z = a; z + 1 < b; z++)
            if (*z == '$' && (identStart(z[1]) || z[1] == '{')) dollarName = true;
        if ((b - a > 2 && !strncmp(a, "((", 2)) || (b - a > 3 && !strncmp(a, "[[ ", 3)) ||
            (b - a > 4 && !strncmp(a, "IFS=", 4)))
            marks |= 32u;
        if (*le == '\0') break;
        ls = le + 1;
    }
    if (strstr(src, "${") || strstr(src, "$((")) marks |= 64u;
    int nm = 0;
    for (unsigned m = marks; m; m >>= 1) nm += (int)(m & 1u);
    /* a program mended part way: an `echo "..."` statement left with a `$` name is Bash's alone */
    if (echoStmt && dollarName && ((marks & 1u) || nm >= 2)) return true;
    return (marks & 6u) ? nm >= 3 : ((marks & 1u) && nm >= 3);
}

static void freePlan(SCx *cx) {
    if (cx->L) {
        for (int l = 1; l <= cx->n; l++) free(cx->L[l].xl);
        free(cx->L);
    }
    cx->L = NULL;
}

/* the line that opens the block at depth `d` around line l */
static int openerAt(SCx *cx, int l, int d) {
    for (int k = l; k >= 1; k--)
        if (cx->L[k].kind == SH_L_CODE && cx->L[k].inDepth == d && cx->L[k].depth > d - 1 && k < l) {
            /* a line at depth d that the next line is deeper than */
            int nx = k + 1;
            while (nx <= cx->n && cx->L[nx].kind != SH_L_CODE) nx++;
            if (nx <= cx->n && cx->L[nx].inDepth > d) return k;
        }
    return 0;
}

static void settle(SVar *v) {
    if (v->fixed) return;
    int k = SH_K_NONE;
    if (v->shape == SH_S_LIST || v->shape == SH_S_MAP) {
        if (v->as & SH_A_REAL) k = SH_K_REAL;
        else if (v->arith || (v->as & SH_A_INT && !(v->as & SH_A_TEXT))) k = SH_K_INT;
        else if (v->as & SH_A_TEXT) k = SH_K_TEXT;
        else if (v->as & SH_A_BOOL) k = SH_K_BOOL;
    } else {
        if (v->as & SH_A_TEXT) k = SH_K_TEXT;
        /* awk's `printf "%.1f"` only printed: Bash's text, `format_float(x, 1)` */
        else if ((v->as & SH_A_REAL) && v->places >= 0 && !v->arith && !(v->as & SH_A_INT)) k = SH_K_TEXT;
        else if (v->as & SH_A_REAL) k = SH_K_REAL;
        else if (v->as & SH_A_INT) k = SH_K_INT;
        else if (v->as & SH_A_BOOL) k = SH_K_BOOL;
    }
    v->t = (ST){ k, v->shape < 0 ? SH_S_SCALAR : v->shape };
}

static SCx *planFor(const char *src) {
    SCx *cx = &g_scx;
    freePlan(cx);
    memset(cx, 0, sizeof(*cx));
    cx->src = src;
    cx->fnCur = -1;
    hintLinesReset();
    int n = 0;
    while (lineAt(src, n + 1)) n++;
    if (n == 0 || n > 5000) return NULL;
    cx->n = n;
    cx->L = (SLine *)calloc((size_t)n + 2, sizeof(SLine));
    if (!cx->L) return NULL;
    int depth = 0, stk[64], sp = 0;
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        L->spanEnd = -1;
        L->ls = lineAt(src, l);
        L->le = lineEnd(L->ls);
        const char *a = L->ls, *b = L->le;
        trimSp(&a, &b);
        L->depth = depth;
        L->inDepth = depth;
        if (L->hereBody) {
            /* data, not commands */
            L->kind = SH_L_CODE;
            L->a = a;
            L->b = b;
            L->res = SH_X_DEL;
            continue;
        }
        if (a == b) {
            L->kind = SH_L_BLANK;
            continue;
        }
        L->cm = commentAt(a, b);
        const char *cb = L->cm ? L->cm : b;
        trimSp(&a, &cb);
        L->a = a;
        L->b = cb;
        L->kind = a == cb ? SH_L_COMMENT : SH_L_CODE;
        if (L->kind != SH_L_CODE) continue;
        if (aethLine(a, cb) && !halfLet(a, cb)) {
            /* a line the tester has put in Aether already: its braces */
            L->aeth = true;
            bool lead = true;
            for (const char *c = a; c < cb; c++) {
                if (*c == '"') {
                    const char *e = dqEnd(c, cb);
                    if (!e) break;
                    c = e;
                    lead = false;
                    continue;
                }
                if (*c == '}') {
                    depth--;
                    if (lead) L->inDepth = depth;
                } else if (*c == '{') depth++;
                if (*c != '}' && *c != ' ') lead = false;
            }
            if (depth < 0) depth = 0;
            if (cb - a > 3 && !strncmp(a, "fn ", 3) && cx->nf < SH_MAXF) {
                const char *na = skipSp(a + 3, cb), *ne = na;
                while (ne < cb && wordCh(*ne)) ne++;
                const char *ar = strstr(ne, "->");
                if (ne > na && ne - na < 48 && ar && ar < cb) {
                    SFn *f = &cx->f[cx->nf++];
                    memset(f, 0, sizeof(*f));
                    memcpy(f->name, na, (size_t)(ne - na));
                    f->line = l;
                    f->depth = L->inDepth;
                    f->endLine = n;
                    f->aeth = true;
                    for (int p = 0; p < 9; p++) f->pvar[p] = -1;
                    const char *ra = skipSp(ar + 2, cb), *re = ra;
                    while (re < cb && *re != '{') re++;
                    trimSp(&ra, &re);
                    if (!spanIs(ra, re, "Void") && aethType(ra, re, &f->ret)) {
                        f->value = true;
                        f->retSet = true;
                        f->retPlaces = -1;
                    }
                }
            }
            continue;
        }
        /* a here-document: its lines are data, through the delimiter and a `)` after it */
        {
            char dl[48];
            bool q, dash;
            if (hereOpen(a, cb, dl, sizeof(dl), &q, &dash)) {
                int m = l + 1;
                for (; m <= n; m++) {
                    const char *ma = lineAt(src, m), *mb = lineEnd(ma);
                    if (dash)
                        while (ma < mb && *ma == '\t') ma++;
                    while (mb > ma && (mb[-1] == '\r' || mb[-1] == ' ')) mb--;
                    if (spanIs(ma, mb, dl)) break;
                }
                if (m <= n) {
                    int last = m;
                    bool sub = false;
                    for (const char *z = a; z + 1 < cb; z++)
                        if (z[0] == '$' && z[1] == '(') sub = true;
                    if (sub && m + 1 <= n) {
                        const char *pa = lineAt(src, m + 1), *pe = lineEnd(pa);
                        trimSp(&pa, &pe);
                        if (spanIs(pa, pe, ")")) last = m + 1;
                    }
                    L->hereEnd = last;
                    L->hereDelim = m;
                    L->hereQuoted = q;
                    L->hereDash = dash;
                    for (int k = l + 1; k <= last; k++) {
                        cx->L[k].hereBody = true;
                        snprintf(cx->L[k].why, sizeof(cx->L[k].why), "line %d holds the whole here-document", l);
                    }
                }
            }
        }
        Tok t[MAXTOK];
        int nt = tokenize(a, cb, t, MAXTOK);
        const char *na, *ne, *rest;
        bool isFn = fnHead(a, cb, &na, &ne, &rest);
        /* `is_whole() { [[ ... ]]; }`: opened and closed on its line */
        bool oneLine = isFn && cb[-1] == '}' && skipSp(rest, cb) < cb - 1;
        if (oneLine) nt = 0;
        bool cmd = true, lead = true;
        for (int k = 0; k < nt; k++) {
            if (t[k].k != SH_T_WORD) {
                cmd = t[k].k == SH_T_SEMI || t[k].k == SH_T_AND || t[k].k == SH_T_OR || t[k].k == SH_T_PIPE;
                lead = false;
                continue;
            }
            bool closer = tokIs(&t[k], "fi") || tokIs(&t[k], "done") || tokIs(&t[k], "esac") || tokIs(&t[k], "}");
            bool mid = tokIs(&t[k], "else") || tokIs(&t[k], "elif");
            if (cmd && closer) {
                depth--;
                if (lead) L->inDepth = depth;
                int op = sp > 0 ? stk[--sp] : 0;
                /* `done <<< "$data"`: the `while read` it closes reads that */
                if (op && tokIs(&t[k], "done") && k + 2 < nt && t[k + 1].k == SH_T_HERE && t[k + 2].k == SH_T_WORD) {
                    cx->L[op].hsA = t[k + 2].a;
                    cx->L[op].hsB = t[k + 2].b;
                    L->doneHere = true;
                }
            } else if (cmd && mid && lead) L->inDepth = depth - 1;
            else if (cmd && (tokIs(&t[k], "if") || tokIs(&t[k], "for") || tokIs(&t[k], "while") ||
                             tokIs(&t[k], "until") || tokIs(&t[k], "case") || tokIs(&t[k], "{"))) {
                depth++;
                if (sp < 64) stk[sp++] = l;
            }
            if (!closer && !mid) lead = false;
            cmd = tokIs(&t[k], "then") || tokIs(&t[k], "do") || tokIs(&t[k], "else") || tokIs(&t[k], "{") ||
                  tokIs(&t[k], "!") || tokIs(&t[k], "if") || tokIs(&t[k], "elif") || tokIs(&t[k], "while");
        }
        /* a function's head: `f() {`, whose `{` the words above do not count */
        if (isFn && !oneLine) {
            depth++;
            if (sp < 64) stk[sp++] = l;
        }
        if (isFn && cx->nf < SH_MAXF && ne - na < 48) {
            SFn *f = &cx->f[cx->nf++];
            memset(f, 0, sizeof(*f));
            memcpy(f->name, na, (size_t)(ne - na));
            for (char *z = f->name; *z; z++)
                if (*z == '-') *z = '_';
            f->line = l;
            f->depth = L->inDepth;
            f->endLine = oneLine ? l : n;
            for (int p = 0; p < 9; p++) f->pvar[p] = -1;
        }
        if (depth < 0) depth = 0;
    }
    for (int i = 0; i < cx->nf; i++) {
        SFn *f = &cx->f[i];
        for (int l = f->line + 1; l <= n && f->endLine != f->line; l++)
            if (cx->L[l].kind == SH_L_CODE && cx->L[l].inDepth <= f->depth) {
                f->endLine = l;
                break;
            }
        char pat[64];
        if (f->aeth) continue;
        snprintf(pat, sizeof(pat), "$(%s", f->name);
        for (const char *z = strstr(src, pat); z; z = strstr(z + 1, pat))
            if (!wordCh(z[strlen(pat)])) f->value = true;
    }
    /* the types, from what the lines put in each name */
    char tb[EB * 4];
    for (int pass = 0; pass < 3; pass++) {
        cx->typesOnly = true;
        cx->ifs[0] = '\0';
        for (int i = 0; i < cx->nv; i++) cx->v[i].seen = false;
        for (int l = 1; l <= n; l++) {
            SBuf o;
            binit(&o, tb, sizeof(tb));
            (void)xlLine(cx, l, &o);
        }
        for (int i = 0; i < cx->nv; i++) settle(&cx->v[i]);
    }
    /* where each name's `let` goes */
    for (int i = 0; i < cx->nv; i++) {
        SVar *v = &cx->v[i];
        if (v->fixed || v->loopVar || v->paramOf >= 0 || !v->firstLine) continue;
        int home = v->homeDepth;
        if (v->firstDepth <= home) {
            /* `(( n++ ))` or `m[$k]=v` first: its `let` on the line */
            if (v->rmwFirst) v->hoistLine = v->firstLine;
            continue;
        }
        int op = openerAt(cx, v->firstLine, home);
        if (!op) continue;
        int closeL = op;
        for (int l = op + 1; l <= n; l++) {
            if (cx->L[l].kind != SH_L_CODE) continue;
            if (cx->L[l].inDepth <= home) {
                closeL = l;
                break;
            }
            closeL = l;
        }
        bool outside = (v->minUse && v->minUse < op) || v->maxUse > closeL;
        if (v->rmwFirst || outside) v->hoistLine = op;
    }
    /* the lines */
    cx->typesOnly = false;
    cx->ifs[0] = '\0';
    for (int i = 0; i < cx->nv; i++) cx->v[i].declared = false;
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        if (L->res == SH_X_DEL) continue;
        SBuf o;
        binit(&o, tb, sizeof(tb));
        L->res = xlLine(cx, l, &o);
        if (L->res == SH_X_OK) L->xl = strdup(tb);
        if (L->res == SH_X_OK && !L->xl) L->res = SH_X_FAIL;
        if (L->res == SH_X_FAIL) {
            /* the names this line would have declared */
            for (int i = 0; i < cx->nv; i++)
                if (cx->v[i].firstLine == l) cx->v[i].declared = true;
        }
    }
    return cx;
}

/* ---- the hint ---- */

static const struct {
    unsigned bit;
    const char *text;
} kForms[] = {
    { SH_F_AWK, "`$(awk \"BEGIN { printf \\\"%.1f\\\", a / b }\")` is `a / b`, printed with `format_float(x, 1)`" },
    { SH_F_CASE, "a `case` is `if` and `else if` on `==`" },
    { SH_F_HERE, "a here-document of lines, `data=$(cat <<'EOF' ... EOF)`, is a `Text[]`, and `while IFS=, read -r a b; do ... "
              "done <<< \"$data\"` is `loop line in data { ... }` with `split(line, \",\")` for the fields" },
    { SH_F_PAIRS, "`for k in \"${!m[@]}\"; do echo \"$k ${m[$k]}\"; done | sort -k2,2nr` is a loop over `keys(m)`: the largest "
               "with an `if`, all of them in order with `sorted_by` over records" },
    { SH_F_BC, "`$(echo \"$a * $b\" | bc)` is `parse_float(a) * parse_float(b)`, a `Real`" },
    { SH_F_PATTERN, "`${s,,}` is `lower(s)`, `${s%%|*}` is `split(s, \"|\")[0]` and `${s#*|}` is `s[index_of(s, \"|\") + 1..]`" },
    { SH_F_PRED, "`f() { [[ $1 ... ]]; }` is `fn f(s: Text) -> Bool { ret ...; }`, and `if ! f \"$x\"` is `if !f(x)`" },
    { SH_F_FN, "`f() {` is `fn f() -> T {`, `local x=v` is `let x: T = v;`, and what `f` `echo`es for `$(f)` is its `ret`" },
    { SH_F_READ, "`IFS=',' read -ra parts <<< \"$line\"` is `let parts: Text[] = split(line, \",\");`" },
    { SH_F_SORT, "`$(printf '%s\\n' \"${!m[@]}\" | sort)` is `sorted(keys(m))`" },
    { SH_F_DEFAULT, "`${m[$k]:-0}` is `get(m, k, 0)`" },
    { SH_F_REGEX, "`[[ $t =~ ^[0-9]+$ ]]` is `is_digit(t)`" },
    { SH_F_DECIMAL, "`[[ $p =~ ^[0-9]+(\\.[0-9]+)?$ ]]` is `is_digit(p) || (length(split(p, \".\")) == 2 && "
                 "is_digit(split(p, \".\")[0]) && is_digit(split(p, \".\")[1]))`" },
    { SH_F_DECL, "`declare -A m` is `let m: Map[Text, Int] = {};`" },
    { SH_F_ASSIGN, "a name has no `$`, and `x=v` is `let x: T = v;` the first time and `x = v;` after" },
    { SH_F_LEN, "`${#xs[@]}` is `length(xs)` and `${!m[@]}` is `keys(m)`" },
    { SH_F_FOR, "`for x in \"${xs[@]}\"; do` is `loop x in xs {`" },
    { SH_F_IF, "`if [ c ]; then` is `if c {` and `elif` is `} else if c {`" },
    { SH_F_CLOSE, "`done` and `fi` are `}`" },
    { SH_F_ARITH, "`(( n++ ))` is `n += 1;` and `$(( a + b ))` is `a + b`" },
    { SH_F_TEST, "`-eq`, `-ne`, `-lt` and `-gt` are `==`, `!=`, `<` and `>`, and `-z \"$s\"` is `s == \"\"`" },
    { SH_F_COND, "`c && cmd` is `if c { cmd; }` and `c || cmd` is `if !c { cmd; }`" },
    { SH_F_ECHO, "`echo \"$k: $n\"` is `fx { println(k, \": \", n); }`" },
    { SH_F_PRINTF, "`printf '%.1f' x` is `format_float(x, 1)`" },
};

typedef struct {
    int line;
    bool del;
} STold;

static void putLines(SBuf *h, SCx *cx, int l) {
    if (cx->L[l].spanEnd > l) bputf(h, "%d to %d", l, cx->L[l].spanEnd);
    else bputf(h, "%d", l);
}

static const char *shHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line < 1 || !aetherLooksLikeSh(src)) return NULL;
    SCx *cx = planFor(src);
    if (!cx || line > cx->n) return NULL;
    if (getenv("AETHER_SH_DEBUG"))
        for (int l = 1; l <= cx->n; l++)
            fprintf(stderr, "sh %3d %c %s\n", l, "?SODF"[cx->L[l].res >= 0 && cx->L[l].res <= 3 ? cx->L[l].res + 1 : 0],
                    cx->L[l].res == SH_X_OK ? cx->L[l].xl : cx->L[l].res == SH_X_DEL ? cx->L[l].why : "");
    int target = line;
    /* `set -euo pipefail` on the error line: deleted first, and the other lines told after it */
    int delLead = 0;
    if (cx->L[line].res == SH_X_DEL) {
        /* a line of a `case` the hint tells as one: that line */
        int l = line;
        while (l > 1 && !(cx->L[l].spanEnd >= line)) l--;
        if (cx->L[l].spanEnd >= line && cx->L[l].res == SH_X_OK) target = l;
        else if (cx->L[line].hereBody) {
            /* a here-document's line whose opener the module cannot tell: its first line it can */
            target = 0;
            for (int k = 1; k <= cx->n && !target; k++)
                if (cx->L[k].res == SH_X_OK) target = k;
            if (!target) return NULL;
        } else if (cx->L[line].why[0] && cx->L[line].spanEnd < 0) {
            delLead = line;
            target = 0;
            for (int k = 1; k <= cx->n && !target; k++)
                if (cx->L[k].res == SH_X_OK) target = k;
            if (!target) return NULL;
        } else return NULL;
    } else if (cx->L[line].res != SH_X_OK) {
        /* the parser can stop a line late: the code line before it */
        target = 0;
        for (int l = line - 1; l >= 1 && l >= line - 2; l--) {
            if (cx->L[l].kind == SH_L_BLANK) continue;
            if (cx->L[l].res == SH_X_OK) target = l;
            break;
        }
        /* a line in Aether already, failing on a name a Bash line above it
         * sets: the first of those (a model tester's round 1326) */
        if (!target && cx->L[line].aeth)
            for (int l = 1; l < line && !target; l++)
                if (cx->L[l].res == SH_X_OK) target = l;
        /* a Bash line the module cannot tell: the program's first one it can */
        if (!target && cx->L[line].kind == SH_L_CODE && cx->L[line].res == SH_X_FAIL)
            for (int l = 1; l <= cx->n && !target; l++)
                if (cx->L[l].res == SH_X_OK) target = l;
        if (!target) return NULL;
    }
    bool *told = (bool *)calloc((size_t)cx->n + 2, sizeof(bool));
    if (!told) return NULL;
    if (delLead) told[delLead] = true;
    /* the line first, then the program's other Bash lines from its top */
    STold items[16];
    items[0].line = target;
    items[0].del = false;
    int ni = 1, nk = 1;
    size_t total = strlen(cx->L[target].xl);
    told[target] = true;
    for (int k = target + 1; k <= cx->L[target].spanEnd; k++) told[k] = true;
    for (int l = 1; l <= cx->n && ni < 14; l++) {
        SLine *L = &cx->L[l];
        if (told[l] || L->res == SH_X_SAME || L->res == SH_X_FAIL) continue;
        if (L->res == SH_X_DEL) {
            if (L->why[0] && !strstr(L->why, "holds the whole")) {
                items[ni].line = l;
                items[ni].del = true;
                ni++;
                told[l] = true;
            }
            continue;
        }
        if (nk >= 8 || (nk > 0 && total + strlen(L->xl) > 1500)) break;
        items[ni].line = l;
        items[ni].del = false;
        ni++;
        nk++;
        total += strlen(L->xl);
        told[l] = true;
        for (int k = l + 1; k <= L->spanEnd; k++) told[k] = true;
    }
    if (nk == 0) {
        free(told);
        return NULL;
    }
    SBuf h;
    binit(&h, g_shHint, sizeof(g_shHint));
    int fi = 0;
    while (fi < ni && items[fi].del) fi++;
    SLine *F = &cx->L[items[fi].line];
    if (delLead) {
        bputf(&h, "this is Bash: delete line %d: %s.", delLead, cx->L[delLead].why);
        fi = -1;
    } else if (items[fi].line == line && F->spanEnd < 0) bputf(&h, "this is Bash: in Aether the line is `%s`.", F->xl);
    else {
        bput(&h, "this is Bash: in Aether line");
        if (F->spanEnd > items[fi].line) bput(&h, "s");
        bput(&h, " ");
        putLines(&h, cx, items[fi].line);
        bputf(&h, " %s `%s`.", F->spanEnd > items[fi].line ? "are" : "is", F->xl);
    }
    int rest[16], nr = 0;
    for (int i = 0; i < ni; i++)
        if (i != fi && !items[i].del) rest[nr++] = i;
    if (nr == 1) {
        int l = items[rest[0]].line;
        bput(&h, cx->L[l].spanEnd > l ? " Lines " : " Line ");
        putLines(&h, cx, l);
        bputf(&h, " %s Bash %s: in Aether %s `%s`.", cx->L[l].spanEnd > l ? "are" : "is", delLead ? "as well" : "too",
              cx->L[l].spanEnd > l ? "they are" : "it is", cx->L[l].xl);
    } else if (nr > 1) {
        bput(&h, " Lines ");
        for (int i = 0; i < nr; i++) {
            bput(&h, i == 0 ? "" : i == nr - 1 ? " and " : ", ");
            putLines(&h, cx, items[rest[i]].line);
        }
        bputf(&h, " are Bash %s: in Aether they are ", delLead ? "as well" : "too");
        for (int i = 0; i < nr; i++)
            bputf(&h, "%s`%s`", i == 0 ? "" : i == nr - 1 ? " and " : ", ", cx->L[items[rest[i]].line].xl);
        bput(&h, ".");
    }
    for (int i = 0; i < ni; i++)
        if (items[i].del) bputf(&h, " Delete line %d: %s.", items[i].line, cx->L[items[i].line].why);
    /* the rest */
    int more = 0, firstMore = 0, lastMore = 0;
    unsigned toldForms = 0;
    for (int l = 1; l <= cx->n; l++) {
        SLine *L = &cx->L[l];
        if (told[l]) {
            if (L->res == SH_X_OK) toldForms |= L->forms;
            continue;
        }
        if (L->kind != SH_L_CODE || (L->res != SH_X_OK && L->res != SH_X_FAIL)) continue;
        more++;
        if (!firstMore) firstMore = l;
        lastMore = l;
    }
    if (more) {
        if (more == 1) bputf(&h, " Line %d is Bash as well", firstMore);
        else bputf(&h, " %d more lines, %d to %d, are still Bash", more, firstMore, lastMore);
        /* five forms: first those the told lines do not show, in the order of
         * the lines they are on, the plain ones (`}`, `if`, `x = v;`) after the
         * others, then the rest (in a model tester's round 1341 the table's
         * order left out line 35's `=~`, and the tester invented `is_number`) */
        const unsigned plain = SH_F_CLOSE | SH_F_IF | SH_F_FOR | SH_F_ASSIGN | SH_F_ARITH | SH_F_TEST | SH_F_ECHO | SH_F_COND | SH_F_CMT;
        int nf = 0;
        unsigned shown = 0;
        for (int pass = 0; pass < 3 && nf < 5; pass++)
            for (int l = 1; l <= cx->n && nf < 5; l++) {
                SLine *L = &cx->L[l];
                if (told[l] || L->kind != SH_L_CODE || (L->res != SH_X_OK && L->res != SH_X_FAIL)) continue;
                for (size_t i = 0; i < sizeof(kForms) / sizeof(kForms[0]) && nf < 5; i++) {
                    unsigned bit = kForms[i].bit;
                    if (!(L->forms & bit) || (shown & bit) || (pass < 2 && (toldForms & bit)) ||
                        (pass == 0 && (plain & bit)))
                        continue;
                    bputf(&h, "%s%s", nf == 0 ? ": in Aether, " : "; ", kForms[i].text);
                    shown |= bit;
                    nf++;
                }
            }
        bput(&h, nf ? "; and each statement ends with `;`." : ".");
    }
    free(told);
    return h.ok ? g_shHint : NULL;
}

const char *aetherShLineHint(int line) { return shHint(line); }

/* ---- names a Bash habit left in a program written in Aether ---- */

/* `IFS=','; parts = split(line, ",")` and `awk("BEGIN { printf \"%.1f\", a / b }")`
 * left in a program the tester had rewritten in Aether, each told "not in
 * scope", `IFS` with "declare it first with `let`: `let IFS: Text = ...;`"
 * and `awk` with no hint (a model tester's round 1333) */
static PSCAL_THREAD_LOCAL char g_shName[700];

/* the first `awk("...")` call in the source: its value in Aether */
static bool awkCallText(const char *src, char *out, size_t n) {
    for (const char *z = strstr(src, "awk(\""); z; z = strstr(z + 1, "awk(\"")) {
        if (z > src && wordCh(z[-1])) continue;
        const char *q = z + 4, *e = dqEnd(q, q + strlen(q));
        if (!e || e[1] != ')') continue;
        char body[600];
        size_t bn = 0;
        for (const char *c = q + 1; c < e && bn + 1 < sizeof(body); c++) {
            if (*c == '\\' && c + 1 < e) c++;
            body[bn++] = *c;
        }
        body[bn] = '\0';
        const char *c = skipSp(body, body + bn), *be = body + bn;
        if (strncmp(c, "BEGIN", 5) != 0) continue;
        c = skipSp(c + 5, be);
        if (c >= be || *c != '{') continue;
        while (be > c && (be[-1] == ' ' || be[-1] == ';')) be--;
        if (be <= c || be[-1] != '}') continue;
        be--;
        while (be > c && (be[-1] == ' ' || be[-1] == ';')) be--;
        c = skipSp(c + 1, be);
        int places = -1;
        if (!strncmp(c, "printf", 6)) {
            c = skipSp(c + 6, be);
            int p = -1, w = 0;
            if (*c != '"' || sscanf(c + 1, "%%.%df%n", &p, &w) != 1 || p < 0 || p > 9) continue;
            const char *fe = memchr(c + 1, '"', (size_t)(be - c - 1));
            if (!fe) continue;
            c = skipSp(fe + 1, be);
            if (c >= be || *c != ',') continue;
            c = skipSp(c + 1, be);
            places = p;
        } else if (!strncmp(c, "print", 5)) c = skipSp(c + 5, be);
        else continue;
        const char *xa = c, *xb = be;
        trimSp(&xa, &xb);
        if (xb - xa > 2 && *xa == '(' && xb[-1] == ')') {
            xa++;
            xb--;
        }
        if (xa >= xb || memchr(xa, '$', (size_t)(xb - xa))) continue;
        char call[700];
        snprintf(call, sizeof(call), "awk(\"%.*s\")", (int)(e - q - 1), q + 1);
        int ln = 1;
        for (const char *c2 = src; c2 < z; c2++) ln += *c2 == '\n';
        if (places >= 0)
            snprintf(out, n, "`awk` is a program, not an Aether function: line %d's `%s` is `format_float(%.*s, %d)`, "
                     "the `Text` it prints, or `%.*s` for the number.", ln, call, (int)(xb - xa), xa, places,
                     (int)(xb - xa), xa);
        else
            snprintf(out, n, "`awk` is a program, not an Aether function: line %d's `%s` is `%.*s`.", ln, call,
                     (int)(xb - xa), xa);
        return true;
    }
    return false;
}

const char *aetherShNameHint(const char *ident) {
    const char *src = aetherGetLastSource();
    if (!ident || !src) return NULL;
    if (!strcmp(ident, "IFS") && strstr(src, "IFS=")) {
        snprintf(g_shName, sizeof(g_shName),
                 "`IFS` is Bash's separator for `read`, not a name: delete `IFS=...`, and split with the "
                 "separator itself, `let parts: Text[] = split(line, \",\");`.");
        return g_shName;
    }
    if (!strcmp(ident, "awk") && awkCallText(src, g_shName, sizeof(g_shName))) return g_shName;
    return NULL;
}
