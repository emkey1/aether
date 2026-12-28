/* PowerShell lines in Aether's words.
 *
 * A hurried model with PowerShell habits writes a script: `#` comments,
 * `function Get-Kb([int]$bytes) { return [math]::Round($bytes / 1024, 2) }`,
 * `$data = @("docs/a.txt,1200", ...)`, `$counts = @{}`, `foreach ($line in
 * $data) {`, `$parts = $line -split ","`, `if ($parts.Count -ne 2) {
 * $skipped++; continue }`, `[int]$size = 0` with `[int]::TryParse($parts[1],
 * [ref]$size)`, `$path.Split("/")[-1]`, `$counts[$top]++`, `foreach ($k in
 * ($counts.Keys | Sort-Object))` and `Write-Output "$($k): ..."` (a model
 * tester's PowerShell series, round 1301, 2026-12-09). The build told line
 * 1's `#`, then line 2's `function` with the general `fn` form, then
 * `Get-Kb`'s hyphen with no hint at all, one per answer, and the lines after
 * them only as "unexpected token '$'" with the general hint: rounds 1302 to
 * 1308 mended one line each. When the program is plainly
 * PowerShell, an error on one of its lines is told that line in Aether, and
 * up to seven more that are still PowerShell with it, then the Aether form
 * of each PowerShell form the rest use.
 *
 * Aether runs statements at the top level, so a script stays a script: each
 * line is told as one line. A name's first assignment is its `let`, typed
 * from what the program puts in it (a hashtable's values from its `$m[k] =`
 * lines); one first set inside a branch is declared before the line's `if`. */

#include "aether/ps_hints.h"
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
#include <strings.h>

/* ---- text helpers ---- */

typedef struct {
    char *s;
    size_t n, u;
    bool ok;
} PBuf;

#define EB 1200

static void pinit(PBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = n > 0;
    if (n) s[0] = '\0';
}

static void pputn(PBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void pput(PBuf *b, const char *s) { pputn(b, s, strlen(s)); }

static void pputf(PBuf *b, const char *fmt, ...) {
    char tmp[2400];
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= sizeof(tmp)) {
        b->ok = false;
        return;
    }
    pput(b, tmp);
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

static const char *lineAt(const char *src, int line) { return hintLineAt(src, line); }

static const char *lineEnd(const char *ls) {
    while (*ls && *ls != '\n') ls++;
    return ls;
}

static bool spanIs(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return (size_t)(b - a) == n && strncmp(a, w, n) == 0;
}

static bool spanIsCI(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return (size_t)(b - a) == n && strncasecmp(a, w, n) == 0;
}

/* [a, b) starts with the word w, any case, and neither a word character nor
 * a `-` follows it */
static bool kwCI(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    if ((size_t)(b - a) < n || strncasecmp(a, w, n) != 0) return false;
    return a + n == b || !(wordCh(a[n]) || a[n] == '-');
}

static const char *codeClose(const char *open, const char *b);

/* the closing quote of the string at q, or NULL: `'...'` with `''`, and
 * `"..."` with a backtick's escape, `""` and `$(...)` inside */
static const char *strEnd(const char *q, const char *b) {
    if (pscalStackLow()) return NULL;
    char Q = *q;
    for (const char *c = q + 1; c < b; c++) {
        if (Q == '\'') {
            if (*c != '\'') continue;
            if (c + 1 < b && c[1] == '\'') {
                c++;
                continue;
            }
            return c;
        }
        if (*c == '`') {
            c++;
            continue;
        }
        if (*c == '\\' && c + 1 < b && c[1] == '"') {
            c++;
            continue;
        }
        if (*c == '"') {
            if (c + 1 < b && c[1] == '"' && c + 2 < b && c[2] != ')' && c[2] != ' ' && c[2] != ',') {
                c++;
                continue;
            }
            return c;
        }
        if (*c == '$' && c + 1 < b && c[1] == '(') {
            const char *e = codeClose(c + 1, b);
            if (!e) return NULL;
            c = e;
        }
    }
    return NULL;
}

/* the bracket that closes the one at open, past strings, or NULL */
static const char *codeClose(const char *open, const char *b) {
    int d = 0;
    for (const char *c = open; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            const char *e = strEnd(c, b);
            if (!e) return NULL;
            c = e;
            continue;
        }
        if (*c == '(' || *c == '[' || *c == '{') d++;
        else if (*c == ')' || *c == ']' || *c == '}') {
            if (--d == 0) return c;
            if (d < 0) return NULL;
        }
    }
    return NULL;
}

/* the first `{` at the top level of [a, b), or NULL */
static const char *topBrace(const char *a, const char *b) {
    int d = 0;
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            const char *e = strEnd(c, b);
            if (!e) return NULL;
            c = e;
            continue;
        }
        if (*c == '{' && d == 0) return c;
        if (*c == '(' || *c == '[' || *c == '{') d++;
        else if (*c == ')' || *c == ']' || *c == '}') d--;
    }
    return NULL;
}

/* where the line's comment starts: a `#` at a word's start, or `//` */
static const char *commentAt(const char *a, const char *b) {
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            const char *e = strEnd(c, b);
            if (!e) return NULL;
            c = e;
            continue;
        }
        if (*c == '#' && (c == a || c[-1] == ' ' || c[-1] == '\t' || c[-1] == ';' || c[-1] == '{' || c[-1] == '}'))
            return c;
        if (*c == '/' && c + 1 < b && c[1] == '/') return c;
    }
    return NULL;
}

/* the pieces of [a, b) between top-level commas, trimmed; -1 if more than max */
static int splitArgs(const char *a, const char *b, const char **pa, const char **pb, int max) {
    trimSp(&a, &b);
    if (a == b) return 0;
    int n = 0, d = 0;
    const char *st = a;
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            const char *e = strEnd(c, b);
            if (!e) return -1;
            c = e;
            continue;
        }
        if (*c == '(' || *c == '[' || *c == '{') d++;
        else if (*c == ')' || *c == ']' || *c == '}') d--;
        else if (*c == ',' && d == 0) {
            if (n >= max) return -1;
            pa[n] = st;
            pb[n] = c;
            trimSp(&pa[n], &pb[n]);
            n++;
            st = c + 1;
        }
    }
    if (n >= max) return -1;
    pa[n] = st;
    pb[n] = b;
    trimSp(&pa[n], &pb[n]);
    return n + 1;
}

/* ---- types, names and the plan ---- */

enum { PS_K_NONE, PS_K_INT, PS_K_REAL, PS_K_TEXT, PS_K_BOOL };
enum { PS_S_SCALAR, PS_S_LIST, PS_S_MAP, PS_S_NULL, PS_S_MEASURE };

typedef struct {
    int k, shape;
} PT;

static const char *kName(int k) {
    switch (k) {
    case PS_K_INT: return "Int";
    case PS_K_REAL: return "Real";
    case PS_K_TEXT: return "Text";
    case PS_K_BOOL: return "Bool";
    }
    return NULL;
}

static bool typeText(PT t, char *out, size_t n) {
    const char *k = kName(t.k);
    if (!k) return false;
    if (t.shape == PS_S_LIST) snprintf(out, n, "%s[]", k);
    else if (t.shape == PS_S_MAP) snprintf(out, n, "Map[Text, %s]", k);
    else if (t.shape == PS_S_SCALAR) snprintf(out, n, "%s", k);
    else return false;
    return true;
}

static const char *defaultOf(PT t) {
    if (t.shape == PS_S_LIST) return "[]";
    if (t.shape == PS_S_MAP) return "{}";
    switch (t.k) {
    case PS_K_INT: return "0";
    case PS_K_REAL: return "0.0";
    case PS_K_TEXT: return "\"\"";
    case PS_K_BOOL: return "false";
    }
    return NULL;
}

/* Aether's `Int`, `Text[]`, `Map[Text, Int]` */
static bool aethType(const char *a, const char *b, PT *t) {
    trimSp(&a, &b);
    t->shape = PS_S_SCALAR;
    if (b - a > 5 && !strncmp(a, "Map[", 4) && b[-1] == ']') {
        const char *c = memchr(a, ',', (size_t)(b - a));
        if (!c) return false;
        t->shape = PS_S_MAP;
        a = c + 1;
        b--;
        trimSp(&a, &b);
    } else if (b - a > 2 && b[-2] == '[' && b[-1] == ']') {
        t->shape = PS_S_LIST;
        b -= 2;
    }
    if (spanIs(a, b, "Int")) t->k = PS_K_INT;
    else if (spanIs(a, b, "Real")) t->k = PS_K_REAL;
    else if (spanIs(a, b, "Text")) t->k = PS_K_TEXT;
    else if (spanIs(a, b, "Bool")) t->k = PS_K_BOOL;
    else return false;
    return true;
}

/* PowerShell's `int`, `string[]`, `double` (inside the brackets) */
static bool psType(const char *a, const char *b, PT *t) {
    trimSp(&a, &b);
    t->shape = PS_S_SCALAR;
    if (b - a > 2 && b[-2] == '[' && b[-1] == ']') {
        t->shape = PS_S_LIST;
        b -= 2;
    }
    if (b - a > 7 && !strncasecmp(a, "System.", 7)) a += 7;
    if (spanIsCI(a, b, "int") || spanIsCI(a, b, "int32") || spanIsCI(a, b, "int64") || spanIsCI(a, b, "long"))
        t->k = PS_K_INT;
    else if (spanIsCI(a, b, "double") || spanIsCI(a, b, "float") || spanIsCI(a, b, "decimal") ||
             spanIsCI(a, b, "single"))
        t->k = PS_K_REAL;
    else if (spanIsCI(a, b, "string")) t->k = PS_K_TEXT;
    else if (spanIsCI(a, b, "bool") || spanIsCI(a, b, "boolean")) t->k = PS_K_BOOL;
    else if (spanIsCI(a, b, "hashtable") && t->shape == PS_S_SCALAR) {
        t->shape = PS_S_MAP;
        t->k = PS_K_NONE;
    } else return false;
    return true;
}

typedef struct {
    char name[48];
    PT t;
    int declDepth; /* the depth of its `let` in the line pass, or -1 */
    int firstLine, dimLine, tryLine;
    bool tryDel, tryReal;
} PVar;

typedef struct {
    char ps[64], ae[64];
    PT ret;
    bool retSet;
} PFn;

enum { PS_L_BLANK, PS_L_COMMENT, PS_L_CODE };
enum { PS_X_SAME, PS_X_OK, PS_X_DEL, PS_X_FAIL };

enum {
    PS_F_SIGIL = 1u << 0, PS_F_OPS = 1u << 1, PS_F_FOREACH = 1u << 2, PS_F_IF = 1u << 3, PS_F_INC = 1u << 4,
    PS_F_WRITE = 1u << 5, PS_F_COUNT = 1u << 6, PS_F_HAS = 1u << 7, PS_F_METHOD = 1u << 8, PS_F_SPLITOP = 1u << 9,
    PS_F_SORT = 1u << 10, PS_F_PIPE = 1u << 11, PS_F_LAST = 1u << 12, PS_F_FMT = 1u << 13, PS_F_TRY = 1u << 14,
    PS_F_FN = 1u << 15, PS_F_HASH = 1u << 16, PS_F_ARR = 1u << 17, PS_F_CMT = 1u << 18, PS_F_MATH = 1u << 19,
    PS_F_SEMI = 1u << 20
};

typedef struct {
    const char *ls, *le; /* the line */
    const char *a, *b;   /* its code, without its comment */
    const char *cm;      /* its comment (`#` or `//`), or NULL */
    int kind, depth, res;
    char *xl;
    unsigned forms;
    char mapNote[96];
    char tryV[48], tryFn[20];
} PLine;

#define PS_MAXV 240
#define PS_MAXF 24
#define PS_MAXT 64

typedef struct {
    const char *src;
    int n;
    PLine *L;
    PVar v[PS_MAXV];
    int nv;
    PFn f[PS_MAXF];
    int nf;
    char tmp[PS_MAXT][48];
    int ntmp;
    bool typesOnly, stmtAlone;
    PBuf *pre, *hoist;
    int nest, depth, line, fnCur;
    const char *under;
    PT underT;
    unsigned forms;
    char mapNote[96], tryV[48], tryFn[20];
} PCtx;

static PSCAL_THREAD_LOCAL PCtx g_pcx;
static PSCAL_THREAD_LOCAL char g_psHint[2800];

static PVar *findV(PCtx *cx, const char *a, const char *b) {
    size_t n = (size_t)(b - a);
    if (n == 0 || n >= 48) return NULL;
    for (int i = 0; i < cx->nv; i++)
        if (strlen(cx->v[i].name) == n && !strncasecmp(cx->v[i].name, a, n)) return &cx->v[i];
    return NULL;
}

static PVar *addV(PCtx *cx, const char *a, const char *b) {
    PVar *v = findV(cx, a, b);
    if (v) return v;
    if (cx->nv >= PS_MAXV || b <= a || b - a >= 48) return NULL;
    v = &cx->v[cx->nv++];
    memset(v, 0, sizeof(*v));
    memcpy(v->name, a, (size_t)(b - a));
    v->declDepth = -1;
    return v;
}

static void declare(PCtx *cx, PVar *v, int depth) {
    (void)cx;
    if (v && (v->declDepth < 0 || v->declDepth > depth)) v->declDepth = depth;
}

/* `Get-Kb` as Aether names it: `Get_Kb` */
static void fnAe(const char *a, const char *b, char *out, size_t n) {
    size_t k = 0;
    for (const char *c = a; c < b && k + 1 < n; c++) out[k++] = *c == '-' ? '_' : *c;
    out[k] = '\0';
}

/* `Get-Kb` and `Get_Kb` name one function */
static bool fnNameEq(const char *s, const char *a, size_t n) {
    if (strlen(s) != n) return false;
    for (size_t i = 0; i < n; i++) {
        char x = s[i] == '-' ? '_' : s[i], y = a[i] == '-' ? '_' : a[i];
        if (tolower((unsigned char)x) != tolower((unsigned char)y)) return false;
    }
    return true;
}

static PFn *findF(PCtx *cx, const char *a, const char *b) {
    size_t n = (size_t)(b - a);
    if (n == 0 || n >= 64) return NULL;
    for (int i = 0; i < cx->nf; i++)
        if (fnNameEq(cx->f[i].ps, a, n) || fnNameEq(cx->f[i].ae, a, n)) return &cx->f[i];
    return NULL;
}

static PFn *addF(PCtx *cx, const char *a, const char *b) {
    PFn *f = findF(cx, a, b);
    if (f) return f;
    if (cx->nf >= PS_MAXF || b <= a || b - a >= 64) return NULL;
    f = &cx->f[cx->nf++];
    memset(f, 0, sizeof(*f));
    memcpy(f->ps, a, (size_t)(b - a));
    fnAe(a, b, f->ae, sizeof(f->ae));
    return f;
}

static bool nameUsed(PCtx *cx, const char *s) {
    if (findV(cx, s, s + strlen(s))) return true;
    for (int i = 0; i < cx->ntmp; i++)
        if (!strcmp(cx->tmp[i], s)) return true;
    return false;
}

/* a new name for a helper the line needs: `pathParts`, `extsItems` */
static bool newTmp(PCtx *cx, const char *base, const char *suffix, char *out, size_t n) {
    for (int k = 1; k < 20; k++) {
        if (k == 1) snprintf(out, n, "%s%s", base, suffix);
        else snprintf(out, n, "%s%s%d", base, suffix, k);
        if (!nameUsed(cx, out)) {
            if (cx->ntmp < PS_MAXT) snprintf(cx->tmp[cx->ntmp++], sizeof(cx->tmp[0]), "%s", out);
            return true;
        }
    }
    return false;
}

/* the first name of the program's in an expression's text, for a helper's name */
static void baseName(PCtx *cx, const char *txt, char *out, size_t n) {
    for (const char *c = txt; *c;) {
        if (*c == '"') {
            c++;
            while (*c && *c != '"') {
                if (*c == '\\' && c[1]) c++;
                c++;
            }
            if (*c) c++;
            continue;
        }
        if (identStart(*c)) {
            const char *e = c;
            while (wordCh(*e)) e++;
            if (*e != '(' && findV(cx, c, e)) {
                snprintf(out, n, "%.*s", (int)(e - c), c);
                return;
            }
            c = e;
            continue;
        }
        c++;
    }
    snprintf(out, n, "list");
}

/* ---- expressions ---- */

enum { PS_P_OR = 1, PS_P_AND = 2, PS_P_NOT = 3, PS_P_CMP = 4, PS_P_ADD = 5, PS_P_MUL = 6, PS_P_UN = 7, PS_P_PRIM = 8 };

typedef struct {
    const char *c, *b;
} Sc;

static void ws(Sc *s) { s->c = skipSp(s->c, s->b); }

static bool at(Sc *s, const char *w) {
    size_t n = strlen(w);
    return (size_t)(s->b - s->c) >= n && !strncmp(s->c, w, n);
}

/* an operator such as `-eq` at s, any case, with no word character after it */
static bool atOp(Sc *s, const char *op) {
    size_t n = strlen(op);
    if ((size_t)(s->b - s->c) < n || strncasecmp(s->c, op, n) != 0) return false;
    return s->c + n == s->b || !wordCh(s->c[n]);
}

static void emitWrap(PBuf *o, const char *s, int pr, int need) {
    if (pr < need) pputf(o, "(%s)", s);
    else pput(o, s);
}

static bool toText(PBuf *o, const char *s, PT t) {
    if (t.shape != PS_S_SCALAR) return false;
    if (t.k == PS_K_TEXT) pput(o, s);
    else if (t.k == PS_K_INT) pputf(o, "int_to_text(%s)", s);
    else if (t.k == PS_K_REAL) pputf(o, "real_to_text(%s)", s);
    else return false;
    return true;
}

static bool ePipe(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr);
static bool eUn(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr);
static bool ePost(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr);

static bool exprSpan(PCtx *cx, const char *a, const char *b, PBuf *o, PT *t, int *pr) {
    if (pscalStackLow()) return false;
    trimSp(&a, &b);
    if (a >= b) return false;
    Sc s = { a, b };
    if (!ePipe(cx, &s, o, t, pr)) return false;
    ws(&s);
    return s.c == s.b && o->ok;
}

/* PowerShell's text in [a, b) as an Aether string */
static void litOut(PBuf *o, const char *a, const char *b, bool dq) {
    pput(o, "\"");
    for (const char *c = a; c < b; c++) {
        if (dq && *c == '`' && c + 1 < b) {
            c++;
            if (*c == 'n') pput(o, "\\n");
            else if (*c == 't') pput(o, "\\t");
            else if (*c == '"') pput(o, "\\\"");
            else pputn(o, c, 1);
            continue;
        }
        if (dq && *c == '\\' && c + 1 < b && (c[1] == '"' || c[1] == '\\' || c[1] == 'n' || c[1] == 't')) {
            pputn(o, c, 2);
            c++;
            continue;
        }
        if (*c == '"') {
            if (dq && c + 1 < b && c[1] == '"') c++;
            pput(o, "\\\"");
            continue;
        }
        if (!dq && *c == '\'' && c + 1 < b && c[1] == '\'') {
            c++;
            pput(o, "'");
            continue;
        }
        if (*c == '\\') {
            pput(o, "\\\\");
            continue;
        }
        pputn(o, c, 1);
    }
    pput(o, "\"");
}

typedef struct {
    char s[600];
    PT t;
    int pr;
    bool lit;
} Piece;

/* the pieces of the string at q (its closing quote at e): texts and `$x`,
 * `$(...)` holes; -1 when one cannot be told */
static int strPieces(PCtx *cx, const char *q, const char *e, Piece *ps, int max) {
    int n = 0;
    if (*q == '\'') {
        if (e > q + 1) {
            PBuf o;
            pinit(&o, ps[0].s, sizeof(ps[0].s));
            litOut(&o, q + 1, e, false);
            ps[0].lit = true;
            ps[0].t = (PT){ PS_K_TEXT, PS_S_SCALAR };
            ps[0].pr = PS_P_PRIM;
            return o.ok ? 1 : -1;
        }
        return 0;
    }
    const char *lit = q + 1;
    const char *c = q + 1;
    while (c <= e) {
        bool hole = c < e && *c == '$' && c + 1 < e && (identStart(c[1]) || c[1] == '(' || c[1] == '{');
        if (c < e && !hole) {
            if (*c == '`' || (*c == '\\' && c + 1 < e && c[1] == '"')) c++;
            c++;
            continue;
        }
        if (c > lit) {
            if (n >= max) return -1;
            PBuf o;
            pinit(&o, ps[n].s, sizeof(ps[n].s));
            litOut(&o, lit, c, true);
            if (!o.ok) return -1;
            ps[n].lit = true;
            ps[n].t = (PT){ PS_K_TEXT, PS_S_SCALAR };
            ps[n].pr = PS_P_PRIM;
            n++;
        }
        if (c >= e) break;
        if (n >= max) return -1;
        PBuf o;
        pinit(&o, ps[n].s, sizeof(ps[n].s));
        ps[n].lit = false;
        const char *nx;
        if (c[1] == '(') {
            const char *cl = codeClose(c + 1, e);
            if (!cl) return -1;
            if (!exprSpan(cx, c + 2, cl, &o, &ps[n].t, &ps[n].pr)) return -1;
            nx = cl + 1;
        } else {
            const char *na = c + 1, *ne;
            if (*na == '{') {
                na++;
                ne = memchr(na, '}', (size_t)(e - na));
                if (!ne) return -1;
                nx = ne + 1;
            } else {
                ne = na;
                while (ne < e && wordCh(*ne)) ne++;
                nx = ne;
            }
            Sc s2 = { c, nx };
            if (*(c + 1) == '{') {
                /* `${name}`: as `$name` */
                PVar *v = findV(cx, na, ne);
                if (!v) return -1;
                pput(&o, v->name);
                ps[n].t = v->t;
                ps[n].pr = PS_P_PRIM;
            } else if (!ePost(cx, &s2, &o, &ps[n].t, &ps[n].pr) || s2.c != nx) return -1;
        }
        if (!o.ok) return -1;
        n++;
        c = lit = nx;
    }
    return n;
}

/* the string's value: its texts joined with `+` */
static bool piecesValue(Piece *ps, int n, PBuf *o, PT *t, int *pr) {
    *t = (PT){ PS_K_TEXT, PS_S_SCALAR };
    *pr = PS_P_PRIM;
    if (n == 0) {
        pput(o, "\"\"");
        return o->ok;
    }
    if (n == 1) {
        if (ps[0].lit) pput(o, ps[0].s);
        else if (!toText(o, ps[0].s, ps[0].t)) return false;
        return o->ok;
    }
    for (int i = 0; i < n; i++) {
        if (i) pput(o, " + ");
        if (ps[i].lit) pput(o, ps[i].s);
        else if (ps[i].t.shape == PS_S_SCALAR && ps[i].t.k == PS_K_TEXT) emitWrap(o, ps[i].s, ps[i].pr, PS_P_MUL);
        else if (!toText(o, ps[i].s, ps[i].t)) return false;
    }
    *pr = PS_P_ADD;
    return o->ok;
}

/* the string's pieces as `println`'s arguments */
static bool piecesArgs(Piece *ps, int n, PBuf *o) {
    if (n == 0) {
        pput(o, "\"\"");
        return o->ok;
    }
    for (int i = 0; i < n; i++) {
        if (i) pput(o, ", ");
        if (!ps[i].lit && ps[i].t.shape != PS_S_SCALAR) return false;
        pput(o, ps[i].s);
    }
    return o->ok;
}

/* `"{0}: {1:F2}" -f $a, $b`: the format's pieces joined; NULL args' texts are
 * Aether's already */
static bool fmtString(const char *q, const char *e, char args[][EB], PT *at_, int na, PBuf *o, PT *t, int *pr) {
    if (*q == '"' && memchr(q, '$', (size_t)(e - q))) return false;
    char pb[8][EB];
    bool plit[8];
    int np = 0;
    const char *lit = q + 1;
    for (const char *c = q + 1; c <= e; c++) {
        if (c < e && *c != '{' && *c != '}') continue;
        if (c < e && c + 1 < e && c[1] == *c) return false; /* `{{` */
        if (c < e && *c == '}') return false;
        if (c > lit) {
            if (np >= 8) return false;
            PBuf lo;
            pinit(&lo, pb[np], EB);
            litOut(&lo, lit, c, *q == '"');
            plit[np++] = true;
        }
        if (c >= e) break;
        const char *cl = memchr(c, '}', (size_t)(e - c));
        if (!cl) return false;
        const char *ia = c + 1, *ie = ia;
        while (ie < cl && isdigit((unsigned char)*ie)) ie++;
        if (ie == ia) return false;
        int i = atoi(ia);
        if (i < 0 || i >= na || np >= 8) return false;
        PBuf po;
        pinit(&po, pb[np], EB);
        if (ie == cl) {
            if (!toText(&po, args[i], at_[i])) return false;
        } else if (*ie == ':' && cl - ie == 3 && strchr("FfNn", ie[1]) && isdigit((unsigned char)ie[2])) {
            if (at_[i].shape != PS_S_SCALAR || (at_[i].k != PS_K_INT && at_[i].k != PS_K_REAL && at_[i].k != PS_K_NONE))
                return false;
            pputf(&po, "format_float(%s, %c)", args[i], ie[2]);
        } else if (*ie == ':' && cl - ie >= 3 && ie[1] == '0' && ie[2] == '.') {
            int d = 0;
            for (const char *z = ie + 3; z < cl && *z == '0'; z++) d++;
            pputf(&po, "format_float(%s, %d)", args[i], d);
        } else return false;
        plit[np++] = false;
        c = cl;
        lit = cl + 1;
    }
    *t = (PT){ PS_K_TEXT, PS_S_SCALAR };
    *pr = np > 1 ? PS_P_ADD : PS_P_PRIM;
    if (np == 0) pput(o, "\"\"");
    for (int i = 0; i < np; i++) {
        if (i) pput(o, " + ");
        pput(o, pb[i]);
    }
    (void)plit;
    return o->ok;
}

/* the kind a call of Aether's gives */
static PT callKind(PCtx *cx, const char *na, const char *ne, const PT *at_, int n) {
    PT t = { PS_K_NONE, PS_S_SCALAR };
    if (spanIs(na, ne, "split")) t = (PT){ PS_K_TEXT, PS_S_LIST };
    else if (spanIs(na, ne, "join") || spanIs(na, ne, "trim") || spanIs(na, ne, "upper") ||
             spanIs(na, ne, "lower") || spanIs(na, ne, "replace") || spanIs(na, ne, "int_to_text") ||
             spanIs(na, ne, "real_to_text") || spanIs(na, ne, "format_float"))
        t.k = PS_K_TEXT;
    else if (spanIs(na, ne, "length") || spanIs(na, ne, "index_of")) t.k = PS_K_INT;
    else if (spanIs(na, ne, "contains") || spanIs(na, ne, "has") || spanIs(na, ne, "starts_with") ||
             spanIs(na, ne, "ends_with"))
        t.k = PS_K_BOOL;
    else if (spanIs(na, ne, "keys")) t = (PT){ PS_K_TEXT, PS_S_LIST };
    else if (spanIs(na, ne, "values") && n > 0) t = (PT){ at_[0].k, PS_S_LIST };
    else if ((spanIs(na, ne, "sorted") || spanIs(na, ne, "reversed")) && n > 0) t = at_[0];
    else if (spanIs(na, ne, "round") || spanIs(na, ne, "floor") || spanIs(na, ne, "sqrt") || spanIs(na, ne, "pow"))
        t.k = PS_K_REAL;
    else if ((spanIs(na, ne, "abs") || spanIs(na, ne, "max") || spanIs(na, ne, "min")) && n > 0) {
        t.k = at_[0].k;
        for (int i = 1; i < n; i++)
            if (at_[i].k == PS_K_REAL) t.k = PS_K_REAL;
    } else {
        PFn *f = findF(cx, na, ne);
        if (f && f->retSet) t = f->ret;
    }
    return t;
}

/* `[math]::Round(x, 2)` and its kin (and `Round(...)` left by a model) */
static bool mathCall(const char *na, const char *ne, char args[][EB], PT *at_, int *ap, int n, PBuf *o, PT *t,
                     int *pr) {
    *pr = PS_P_PRIM;
    *t = (PT){ PS_K_REAL, PS_S_SCALAR };
    (void)ap;
    if (spanIsCI(na, ne, "Round")) {
        if (n == 1) pputf(o, "round(%s)", args[0]);
        else if (n == 2) pputf(o, "round_to(%s, %s)", args[0], args[1]);
        else return false;
    } else if ((spanIsCI(na, ne, "Max") || spanIsCI(na, ne, "Min")) && n == 2) {
        pputf(o, "%s(%s, %s)", spanIsCI(na, ne, "Max") ? "max" : "min", args[0], args[1]);
        t->k = at_[0].k == PS_K_REAL || at_[1].k == PS_K_REAL ? PS_K_REAL : at_[0].k;
    } else if (spanIsCI(na, ne, "Abs") && n == 1) {
        pputf(o, "abs(%s)", args[0]);
        t->k = at_[0].k;
    } else if (spanIsCI(na, ne, "Sqrt") && n == 1) pputf(o, "sqrt(%s)", args[0]);
    else if (spanIsCI(na, ne, "Floor") && n == 1) pputf(o, "floor(%s)", args[0]);
    else if (spanIsCI(na, ne, "Pow") && n == 2) pputf(o, "pow(%s, %s)", args[0], args[1]);
    else return false;
    return o->ok;
}

static bool isMathName(const char *a, const char *b) {
    return spanIsCI(a, b, "Round") || spanIsCI(a, b, "Max") || spanIsCI(a, b, "Min") || spanIsCI(a, b, "Abs") ||
           spanIsCI(a, b, "Sqrt") || spanIsCI(a, b, "Floor") || spanIsCI(a, b, "Pow");
}

/* the arguments in [a, b), each told; their count, or -1 */
static int argsOf(PCtx *cx, const char *a, const char *b, char out[][EB], PT *at_, int *ap, int max) {
    const char *pa[8], *pb[8];
    int n = splitArgs(a, b, pa, pb, max < 8 ? max : 8);
    for (int i = 0; i < n; i++) {
        PBuf o;
        pinit(&o, out[i], EB);
        if (!exprSpan(cx, pa[i], pb[i], &o, &at_[i], &ap[i])) return -1;
    }
    return n;
}

static bool isIdentText(const char *s) {
    if (!identStart(*s)) return false;
    for (const char *c = s; *c; c++)
        if (!wordCh(*c)) return false;
    return true;
}

/* `X.Name` without `(`: `.Count`, `.Length`, `.Keys`, `.Values` */
static bool xlProp(PCtx *cx, const char *obj, PT ot, const char *ma, const char *me, PBuf *o, PT *t) {
    if (ot.shape == PS_S_MEASURE) {
        PT et = { ot.k == PS_K_NONE ? PS_K_INT : ot.k, PS_S_SCALAR };
        if (spanIsCI(ma, me, "Average")) {
            pputf(o, "sum(%s) / length(%s)", obj, obj);
            *t = (PT){ PS_K_REAL, PS_S_SCALAR };
        } else if (spanIsCI(ma, me, "Sum")) {
            pputf(o, "sum(%s)", obj);
            *t = et;
        } else if (spanIsCI(ma, me, "Maximum") || spanIsCI(ma, me, "Minimum")) {
            pputf(o, "%s(%s)", (ma[1] == 'a' || ma[1] == 'A') ? "max_of" : "min_of", obj);
            *t = et;
        } else if (spanIsCI(ma, me, "Count")) {
            pputf(o, "length(%s)", obj);
            *t = (PT){ PS_K_INT, PS_S_SCALAR };
        } else return false;
        cx->forms |= PS_F_PIPE;
        return o->ok;
    }
    if (spanIsCI(ma, me, "Count") || spanIsCI(ma, me, "Length")) {
        pputf(o, "length(%s)", obj);
        *t = (PT){ PS_K_INT, PS_S_SCALAR };
    } else if (spanIsCI(ma, me, "Keys") && (ot.shape == PS_S_MAP || cx->typesOnly)) {
        pputf(o, "keys(%s)", obj);
        *t = (PT){ PS_K_TEXT, PS_S_LIST };
    } else if (spanIsCI(ma, me, "Values") && (ot.shape == PS_S_MAP || cx->typesOnly)) {
        pputf(o, "values(%s)", obj);
        *t = (PT){ ot.k, PS_S_LIST };
    } else return false;
    cx->forms |= PS_F_COUNT;
    return o->ok;
}

/* `X.Name(args)` */
static bool xlMethod(PCtx *cx, const char *obj, PT ot, const char *ma, const char *me, char args[][EB], PT *at_,
                     int n, PBuf *o, PT *t) {
    *t = (PT){ PS_K_NONE, PS_S_SCALAR };
    if (spanIsCI(ma, me, "ContainsKey") && n == 1) {
        pputf(o, "has(%s, %s)", obj, args[0]);
        t->k = PS_K_BOOL;
        cx->forms |= PS_F_HAS;
        return o->ok;
    }
    cx->forms |= PS_F_METHOD;
    if (spanIsCI(ma, me, "Contains") && n == 1) {
        pputf(o, "contains(%s, %s)", obj, args[0]);
        t->k = PS_K_BOOL;
    } else if (spanIsCI(ma, me, "Split") && n == 1) {
        pputf(o, "split(%s, %s)", obj, args[0]);
        *t = (PT){ PS_K_TEXT, PS_S_LIST };
    } else if ((spanIsCI(ma, me, "Trim") || spanIsCI(ma, me, "ToUpper") || spanIsCI(ma, me, "ToLower") ||
                spanIsCI(ma, me, "ToUpperInvariant") || spanIsCI(ma, me, "ToLowerInvariant")) &&
               n == 0) {
        const char *f = spanIsCI(ma, me, "Trim") ? "trim" : (ma[2] == 'U' || ma[2] == 'u') ? "upper" : "lower";
        pputf(o, "%s(%s)", f, obj);
        t->k = PS_K_TEXT;
    } else if ((spanIsCI(ma, me, "StartsWith") || spanIsCI(ma, me, "EndsWith")) && n == 1) {
        pputf(o, "%s(%s, %s)", (*ma == 'S' || *ma == 's') ? "starts_with" : "ends_with", obj, args[0]);
        t->k = PS_K_BOOL;
    } else if (spanIsCI(ma, me, "IndexOf") && n == 1) {
        pputf(o, "index_of(%s, %s)", obj, args[0]);
        t->k = PS_K_INT;
    } else if (spanIsCI(ma, me, "Replace") && n == 2) {
        pputf(o, "replace(%s, %s, %s)", obj, args[0], args[1]);
        t->k = PS_K_TEXT;
    } else if (spanIsCI(ma, me, "Substring") && n == 1 && isIdentText(obj)) {
        pputf(o, "%s[%s..length(%s)]", obj, args[0], obj);
        t->k = PS_K_TEXT;
    } else if (spanIsCI(ma, me, "ToString") && n == 0) {
        if (!toText(o, obj, ot)) return false;
        t->k = PS_K_TEXT;
    } else if (spanIsCI(ma, me, "ToString") && n == 1 && strlen(args[0]) == 4 && args[0][0] == '"' &&
               strchr("FfNn", args[0][1]) && isdigit((unsigned char)args[0][2])) {
        pputf(o, "format_float(%s, %c)", obj, args[0][2]);
        t->k = PS_K_TEXT;
    } else return false;
    return o->ok;
}

/* `[T]::Member(...)` with s just past the `::` */
static bool xlStatic(PCtx *cx, Sc *s, const char *ta, const char *tb, PBuf *o, PT *t, int *pr) {
    trimSp(&ta, &tb);
    if (tb - ta > 7 && !strncasecmp(ta, "System.", 7)) ta += 7;
    const char *ma = s->c, *me = ma;
    while (me < s->b && wordCh(*me)) me++;
    if (me == ma) return false;
    char args[6][EB];
    PT at_[6];
    int ap[6], n = -1;
    const char *after = me;
    if (me < s->b && *me == '(') {
        const char *cl = codeClose(me, s->b);
        if (!cl) return false;
        after = cl + 1;
        if (spanIsCI(ma, me, "TryParse")) {
            /* `[int]::TryParse($t, [ref]$n)` */
            const char *pa[3], *pb[3];
            if (splitArgs(me + 1, cl, pa, pb, 3) != 2) return false;
            const char *r = pb[0] > pa[0] ? pa[1] : NULL;
            if (!r || pb[1] - r < 7 || strncasecmp(r, "[ref]", 5)) return false;
            r = skipSp(r + 5, pb[1]);
            if (*r == '$') r++;
            if (r >= pb[1] || !identStart(*r)) return false;
            const char *re = r;
            while (re < pb[1] && wordCh(*re)) re++;
            if (re != pb[1]) return false;
            PT tt;
            if (!psType(ta, tb, &tt) || tt.shape != PS_S_SCALAR || (tt.k != PS_K_INT && tt.k != PS_K_REAL)) return false;
            char tx[EB];
            PBuf to;
            pinit(&to, tx, sizeof(tx));
            PT xt;
            int xp;
            if (!exprSpan(cx, pa[0], pb[0], &to, &xt, &xp)) return false;
            PVar *v = addV(cx, r, re);
            if (!v) return false;
            const char *fn = tt.k == PS_K_INT ? "try_parse_int" : "try_parse_real";
            if (cx->typesOnly) {
                v->t = tt;
                v->tryLine = cx->line;
                v->tryReal = tt.k == PS_K_REAL;
            } else if (v->tryDel || v->declDepth < 0) {
                pputf(cx->pre, "let (%s, %sOk) = %s(%s); ", v->name, v->name, fn, tx);
                declare(cx, v, cx->depth + cx->nest);
            } else {
                pputf(cx->pre, "let (%sRead, %sOk) = %s(%s); %s = %sRead; ", v->name, v->name, fn, tx, v->name,
                      v->name);
            }
            pputf(o, "%sOk", v->name);
            snprintf(cx->tryV, sizeof(cx->tryV), "%s", v->name);
            snprintf(cx->tryFn, sizeof(cx->tryFn), "%s", fn);
            *t = (PT){ PS_K_BOOL, PS_S_SCALAR };
            *pr = PS_P_PRIM;
            cx->forms |= PS_F_TRY;
            s->c = after;
            return o->ok;
        }
        n = argsOf(cx, me + 1, cl, args, at_, ap, 6);
        if (n < 0) return false;
    }
    s->c = after;
    *pr = PS_P_PRIM;
    if (spanIsCI(ta, tb, "math")) {
        if (n < 0 || !mathCall(ma, me, args, at_, ap, n, o, t, pr)) return false;
        cx->forms |= PS_F_MATH;
        return true;
    }
    if (spanIsCI(ta, tb, "string")) {
        if (spanIsCI(ma, me, "Join") && n == 2) {
            pputf(o, "join(%s, %s)", args[1], args[0]);
            *t = (PT){ PS_K_TEXT, PS_S_SCALAR };
        } else if (spanIsCI(ma, me, "IsNullOrEmpty") && n == 1) {
            pputf(o, "%s == \"\"", args[0]);
            *t = (PT){ PS_K_BOOL, PS_S_SCALAR };
            *pr = PS_P_CMP;
        } else if (spanIsCI(ma, me, "IsNullOrWhiteSpace") && n == 1) {
            pputf(o, "trim(%s) == \"\"", args[0]);
            *t = (PT){ PS_K_BOOL, PS_S_SCALAR };
            *pr = PS_P_CMP;
        } else if (spanIsCI(ma, me, "Empty") && n < 0) {
            pput(o, "\"\"");
            *t = (PT){ PS_K_TEXT, PS_S_SCALAR };
        } else return false;
        return o->ok;
    }
    if (spanIsCI(ta, tb, "IO.Path") && n == 1 && at_[0].shape == PS_S_SCALAR) {
        bool ext = spanIsCI(ma, me, "GetExtension");
        if (!ext && !spanIsCI(ma, me, "GetFileName")) return false;
        if (ext) {
            /* `.TrimStart(".")` after it: the text after the last `.` */
            Sc s2 = *s;
            if (!at(&s2, ".TrimStart(\".\")") && !at(&s2, ".TrimStart('.')") && !at(&s2, ".Substring(1)"))
                return false;
            s->c += at(&s2, ".Substring(1)") ? 13 : 15;
        }
        char base[48], tn[64];
        baseName(cx, args[0], base, sizeof(base));
        if (!newTmp(cx, base, ext ? "DotParts" : "Parts", tn, sizeof(tn))) return false;
        pputf(cx->pre, "let %s: Text[] = split(%s, \"%s\"); ", tn, args[0], ext ? "." : "/");
        pputf(o, "%s[length(%s) - 1]", tn, tn);
        *t = (PT){ PS_K_TEXT, PS_S_SCALAR };
        cx->forms |= PS_F_LAST;
        return o->ok;
    }
    return false;
}

static bool ePrim(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr) {
    ws(s);
    *pr = PS_P_PRIM;
    *t = (PT){ PS_K_NONE, PS_S_SCALAR };
    if (s->c >= s->b) return false;
    const char *c = s->c;
    char ch = *c;
    if (ch == '$') {
        if (c + 1 < s->b && c[1] == '(') {
            const char *cl = codeClose(c + 1, s->b);
            if (!cl) return false;
            char ib[EB];
            PBuf in;
            pinit(&in, ib, sizeof(ib));
            if (!exprSpan(cx, c + 2, cl, &in, t, pr)) return false;
            if (*pr < PS_P_PRIM) {
                pputf(o, "(%s)", ib);
                *pr = PS_P_PRIM;
            } else pput(o, ib);
            s->c = cl + 1;
            return o->ok;
        }
        const char *na = c + 1, *ne = na;
        if (na < s->b && *na == '{') {
            na++;
            ne = memchr(na, '}', (size_t)(s->b - na));
            if (!ne) return false;
            s->c = ne + 1;
        } else {
            while (ne < s->b && wordCh(*ne)) ne++;
            s->c = ne;
        }
        if (ne == na) return false;
        cx->forms |= PS_F_SIGIL;
        if (spanIs(na, ne, "_")) {
            if (!cx->under) return false;
            pput(o, cx->under);
            *t = cx->underT;
            return o->ok;
        }
        if (spanIsCI(na, ne, "true") || spanIsCI(na, ne, "false")) {
            pput(o, (*na == 't' || *na == 'T') ? "true" : "false");
            t->k = PS_K_BOOL;
            return o->ok;
        }
        if (spanIsCI(na, ne, "null")) {
            pput(o, "null");
            t->shape = PS_S_NULL;
            return o->ok;
        }
        if (spanIsCI(na, ne, "args") || spanIsCI(na, ne, "input") || spanIsCI(na, ne, "env")) return false;
        PVar *v = addV(cx, na, ne);
        if (!v) return false;
        pput(o, v->name);
        *t = v->t;
        return o->ok;
    }
    if (ch == '@' && c + 1 < s->b && (c[1] == '(' || c[1] == '{')) {
        const char *cl = codeClose(c + 1, s->b);
        if (!cl) return false;
        s->c = cl + 1;
        if (c[1] == '{') {
            *t = (PT){ PS_K_NONE, PS_S_MAP };
            cx->forms |= PS_F_HASH;
            if (skipSp(c + 2, cl) == cl) {
                pput(o, "{}");
                return o->ok;
            }
            /* `@{ A = 0; B = 0 }`: its entries, `{"A": 0, "B": 0}` */
            pput(o, "{");
            int ne_ = 0, d = 0;
            const char *st = c + 2;
            for (const char *z = c + 2; z <= cl; z++) {
                if (z < cl && (*z == '"' || *z == '\'')) {
                    const char *e = strEnd(z, cl);
                    if (!e) return false;
                    z = e;
                    continue;
                }
                if (z < cl && (*z == '(' || *z == '[' || *z == '{')) d++;
                else if (z < cl && (*z == ')' || *z == ']' || *z == '}')) d--;
                if (z < cl && !((*z == ';' || *z == '\n') && d == 0)) continue;
                const char *ea = st, *eb = z;
                st = z + 1;
                trimSp(&ea, &eb);
                if (ea == eb) continue;
                const char *eq = memchr(ea, '=', (size_t)(eb - ea));
                if (!eq) return false;
                const char *ka = ea, *kb = eq;
                trimSp(&ka, &kb);
                if (kb > ka && (*ka == '"' || *ka == '\'') && kb[-1] == *ka) {
                    ka++;
                    kb--;
                }
                for (const char *k = ka; k < kb; k++)
                    if (!wordCh(*k)) return false;
                if (ka == kb) return false;
                char vb[EB];
                PBuf vo;
                pinit(&vo, vb, sizeof(vb));
                PT vt;
                int vp;
                if (!exprSpan(cx, eq + 1, eb, &vo, &vt, &vp) || vt.shape != PS_S_SCALAR) return false;
                if (t->k == PS_K_NONE || (t->k == PS_K_INT && vt.k == PS_K_REAL)) t->k = vt.k;
                pputf(o, "%s\"%.*s\": %s", ne_++ ? ", " : "", (int)(kb - ka), ka, vb);
            }
            pput(o, "}");
            return o->ok;
        }
        c++;
        goto list;
    }
    if (ch == '{') {
        /* Aether's empty map, `{}` */
        const char *cl = codeClose(c, s->b);
        if (!cl || skipSp(c + 1, cl) != cl) return false;
        s->c = cl + 1;
        pput(o, "{}");
        *t = (PT){ PS_K_NONE, PS_S_MAP };
        return o->ok;
    }
    if (ch == '[') {
        const char *cl = codeClose(c, s->b);
        if (!cl) return false;
        if (spanIsCI(c + 1, cl, "ordered") && skipSp(cl + 1, s->b) < s->b && *skipSp(cl + 1, s->b) == '@') {
            /* `[ordered]@{ A = 0 }`: Aether's map keeps its keys in the order they came */
            s->c = skipSp(cl + 1, s->b);
            return ePrim(cx, s, o, t, pr);
        }
        if (cl + 2 < s->b && cl[1] == ':' && cl[2] == ':') {
            s->c = cl + 3;
            return xlStatic(cx, s, c + 1, cl, o, t, pr);
        }
        goto list;
    }
    if (ch == '(') {
        const char *cl = codeClose(c, s->b);
        if (!cl) return false;
        char ib[EB];
        PBuf in;
        pinit(&in, ib, sizeof(ib));
        int ip;
        if (!exprSpan(cx, c + 1, cl, &in, t, &ip)) return false;
        if (ip < PS_P_PRIM) pputf(o, "(%s)", ib);
        else pput(o, ib);
        s->c = cl + 1;
        return o->ok;
    }
    if (isdigit((unsigned char)ch)) {
        const char *e = c;
        bool real = false;
        while (e < s->b && (isdigit((unsigned char)*e) || (*e == '.' && e + 1 < s->b && isdigit((unsigned char)e[1]))))
            real |= *e++ == '.';
        if (e < s->b && (isalpha((unsigned char)*e) || *e == '_')) return false;
        pputn(o, c, (size_t)(e - c));
        t->k = real ? PS_K_REAL : PS_K_INT;
        s->c = e;
        return o->ok;
    }
    if (ch == '"' || ch == '\'') {
        const char *e = strEnd(c, s->b);
        if (!e) return false;
        Piece ps[12];
        int n = strPieces(cx, c, e, ps, 12);
        if (n < 0 || !piecesValue(ps, n, o, t, pr)) return false;
        s->c = e + 1;
        return o->ok;
    }
    if (identStart(ch)) {
        const char *ne = c;
        while (ne < s->b && wordCh(*ne)) ne++;
        /* `Get-Kb`: a hyphened name, the program's function's */
        const char *he = ne;
        while (he < s->b && *he == '-' && he + 1 < s->b && isalpha((unsigned char)he[1])) {
            he++;
            while (he < s->b && wordCh(*he)) he++;
        }
        PFn *f = he > ne ? findF(cx, c, he) : NULL;
        if (f) ne = he;
        else f = findF(cx, c, ne);
        const char *after = ne;
        if (f && (after >= s->b || *after != '(')) {
            /* `Get-Kb $sizes[$k]`: a command's arguments */
            char args[6][EB];
            int na = 0;
            Sc s2 = { after, s->b };
            for (;;) {
                ws(&s2);
                if (s2.c >= s2.b || strchr(")|;},", *s2.c)) break;
                if (*s2.c == '-' && s2.c + 1 < s2.b && isalpha((unsigned char)s2.c[1])) {
                    s2.c++;
                    while (s2.c < s2.b && wordCh(*s2.c)) s2.c++;
                    continue;
                }
                if (na >= 6) return false;
                PBuf ao;
                pinit(&ao, args[na], EB);
                PT at_;
                int ap;
                if (!ePost(cx, &s2, &ao, &at_, &ap)) return false;
                na++;
            }
            pputf(o, "%s(", f->ae);
            for (int i = 0; i < na; i++) pputf(o, "%s%s", i ? ", " : "", args[i]);
            pput(o, ")");
            if (f->retSet) *t = f->ret;
            s->c = s2.c;
            return o->ok;
        }
        if (after < s->b && *after == '(') {
            const char *cl = codeClose(after, s->b);
            if (!cl) return false;
            char args[6][EB];
            PT at_[6];
            int ap[6];
            int n = argsOf(cx, after + 1, cl, args, at_, ap, 6);
            if (n < 0) return false;
            s->c = cl + 1;
            /* `Round(x, 2)`: PowerShell's math with Aether's look */
            if (isMathName(c, ne) && (isupper((unsigned char)*c) || (spanIs(c, ne, "round") && n == 2))) {
                cx->forms |= PS_F_MATH;
                return mathCall(c, ne, args, at_, ap, n, o, t, pr);
            }
            if (f) pputf(o, "%s(", f->ae);
            else {
                pputn(o, c, (size_t)(ne - c));
                pput(o, "(");
            }
            for (int i = 0; i < n; i++) pputf(o, "%s%s", i ? ", " : "", args[i]);
            pput(o, ")");
            *t = callKind(cx, c, ne, at_, n);
            return o->ok;
        }
        if (spanIs(c, ne, "true") || spanIs(c, ne, "false")) {
            pputn(o, c, (size_t)(ne - c));
            t->k = PS_K_BOOL;
            s->c = ne;
            return o->ok;
        }
        PVar *v = findV(cx, c, ne);
        if (!v) return false;
        pput(o, v->name);
        *t = v->t;
        s->c = ne;
        return o->ok;
    }
    return false;
list : {
    /* `@(a, b)` or Aether's `[a, b]`; c at the bracket */
    const char *cl = codeClose(c, s->b);
    if (!cl) return false;
    const char *pa[64], *pb[64];
    int n = splitArgs(c + 1, cl, pa, pb, 64);
    if (n < 0) return false;
    pput(o, "[");
    PT et = { PS_K_NONE, PS_S_SCALAR };
    for (int i = 0; i < n; i++) {
        char ib[EB];
        PBuf in;
        pinit(&in, ib, sizeof(ib));
        PT it;
        int ip;
        if (!exprSpan(cx, pa[i], pb[i], &in, &it, &ip) || it.shape != PS_S_SCALAR) return false;
        if (et.k == PS_K_NONE || (et.k == PS_K_INT && it.k == PS_K_REAL)) et.k = it.k;
        pputf(o, "%s%s", i ? ", " : "", ib);
    }
    pput(o, "]");
    *t = (PT){ et.k, PS_S_LIST };
    if (*s->c == '@') cx->forms |= PS_F_ARR;
    s->c = cl + 1;
    return o->ok;
}
}

static bool ePost(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr) {
    if (pscalStackLow()) return false;
    char cb[EB];
    PBuf cur;
    pinit(&cur, cb, sizeof(cb));
    if (!ePrim(cx, s, &cur, t, pr)) return false;
    for (;;) {
        if (s->c >= s->b) break;
        char nb[EB];
        PBuf nx;
        pinit(&nx, nb, sizeof(nb));
        if (*s->c == '.' && s->c + 1 < s->b && identStart(s->c[1])) {
            const char *ma = s->c + 1, *me = ma;
            while (me < s->b && wordCh(*me)) me++;
            const char *obj = cb;
            char wb[EB];
            if (*pr < PS_P_PRIM) {
                snprintf(wb, sizeof(wb), "(%s)", cb);
                obj = wb;
            }
            if (me < s->b && *me == '(') {
                const char *cl = codeClose(me, s->b);
                if (!cl) return false;
                char args[4][EB];
                PT at_[4];
                int ap[4];
                int n = argsOf(cx, me + 1, cl, args, at_, ap, 4);
                if (n < 0 || !xlMethod(cx, obj, *t, ma, me, args, at_, n, &nx, t)) return false;
                s->c = cl + 1;
            } else {
                if (!xlProp(cx, obj, *t, ma, me, &nx, t)) return false;
                s->c = me;
            }
            *pr = PS_P_PRIM;
        } else if (*s->c == '[') {
            const char *cl = codeClose(s->c, s->b);
            if (!cl) return false;
            const char *ia = s->c + 1, *ie = cl;
            trimSp(&ia, &ie);
            const char *d = ia + 1;
            while (d < ie && isdigit((unsigned char)*d)) d++;
            if (ie - ia >= 2 && *ia == '-' && d == ie) {
                /* `[-1]`: from the end */
                if (t->shape != PS_S_LIST && !cx->typesOnly) return false;
                char tn[64];
                if (isIdentText(cb)) snprintf(tn, sizeof(tn), "%s", cb);
                else {
                    char base[48], tt[48];
                    baseName(cx, cb, base, sizeof(base));
                    if (!newTmp(cx, base, "Parts", tn, sizeof(tn))) return false;
                    PT lt = *t;
                    if (lt.shape != PS_S_LIST) lt = (PT){ PS_K_TEXT, PS_S_LIST };
                    if (!typeText(lt, tt, sizeof(tt))) return false;
                    pputf(cx->pre, "let %s: %s = %s; ", tn, tt, cb);
                }
                pputf(&nx, "%s[length(%s) - %.*s]", tn, tn, (int)(ie - ia - 1), ia + 1);
                cx->forms |= PS_F_LAST;
            } else {
                /* an index into a value whose type the plan does not know,
                 * `$e[1]` of a pair (a model tester's round 1317), is not told */
                if (!cx->typesOnly && t->shape == PS_S_SCALAR && t->k != PS_K_TEXT) return false;
                char xb[EB];
                PBuf xo;
                pinit(&xo, xb, sizeof(xb));
                PT xt;
                int xp;
                if (!exprSpan(cx, ia, ie, &xo, &xt, &xp)) return false;
                emitWrap(&nx, cb, *pr, PS_P_PRIM);
                pputf(&nx, "[%s]", xb);
            }
            if (t->shape == PS_S_LIST || t->shape == PS_S_MAP) t->shape = PS_S_SCALAR;
            *pr = PS_P_PRIM;
            s->c = cl + 1;
        } else break;
        pinit(&cur, cb, sizeof(cb));
        pput(&cur, nb);
    }
    pput(o, cb);
    return cur.ok && o->ok;
}

static bool eUn(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr) {
    if (pscalStackLow()) return false;
    ws(s);
    if (s->c >= s->b) return false;
    char ib[EB];
    PBuf in;
    pinit(&in, ib, sizeof(ib));
    int ip;
    if (atOp(s, "-not") || (*s->c == '!' && !(s->c + 1 < s->b && s->c[1] == '='))) {
        if (*s->c == '-') {
            s->c += 4;
            cx->forms |= PS_F_OPS;
        } else s->c++;
        if (!eUn(cx, s, &in, t, &ip)) return false;
        pput(o, "!");
        emitWrap(o, ib, ip, PS_P_UN);
        *t = (PT){ PS_K_BOOL, PS_S_SCALAR };
        *pr = PS_P_NOT;
        return o->ok;
    }
    if (*s->c == '-' && s->c + 1 < s->b && (isdigit((unsigned char)s->c[1]) || s->c[1] == '$' || s->c[1] == '(')) {
        s->c++;
        if (!eUn(cx, s, &in, t, &ip)) return false;
        pput(o, "-");
        emitWrap(o, ib, ip, PS_P_UN);
        *pr = PS_P_UN;
        return o->ok;
    }
    if (*s->c == '[') {
        /* a cast, `[int]$x`: not `[math]::` and not a list */
        const char *cl = codeClose(s->c, s->b);
        PT ct;
        if (cl && psType(s->c + 1, cl, &ct)) {
            const char *after = cl + 1;
            if (!(after + 1 < s->b && after[0] == ':' && after[1] == ':')) {
                s->c = after;
                PT it;
                if (!eUn(cx, s, &in, &it, &ip)) return false;
                *pr = ip;
                if (it.k == PS_K_NONE || (ct.k == it.k && ct.shape == it.shape)) {
                    pput(o, ib);
                    *t = it.k == PS_K_NONE ? ct : it;
                } else if (ct.shape == PS_S_SCALAR && it.shape == PS_S_SCALAR && ct.k == PS_K_REAL && it.k == PS_K_INT) {
                    emitWrap(o, ib, ip, PS_P_MUL);
                    pput(o, " * 1.0");
                    *t = ct;
                    *pr = PS_P_MUL;
                } else if (ct.shape == PS_S_SCALAR && ct.k == PS_K_TEXT) {
                    if (!toText(o, ib, it)) return false;
                    *t = ct;
                    *pr = PS_P_PRIM;
                } else if (ct.shape == PS_S_SCALAR && it.shape == PS_S_SCALAR && it.k == PS_K_TEXT &&
                           (ct.k == PS_K_INT || ct.k == PS_K_REAL)) {
                    /* `[int]$fields[2]`, a Text read as a number */
                    pputf(o, "%s(%s)", ct.k == PS_K_INT ? "parse_int" : "parse_float", ib);
                    *t = ct;
                    *pr = PS_P_PRIM;
                } else return false;
                return o->ok;
            }
        }
    }
    return ePost(cx, s, o, t, pr);
}

/* `"{0:F2}" -f $x`, or a unary expression */
static bool eFmt(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr) {
    ws(s);
    if (s->c < s->b && (*s->c == '"' || *s->c == '\'')) {
        const char *q = s->c, *e = strEnd(q, s->b);
        if (e) {
            Sc s2 = { e + 1, s->b };
            ws(&s2);
            if (atOp(&s2, "-f")) {
                s2.c += 2;
                char args[6][EB];
                PT at_[6];
                int ap[6], na = 0;
                for (;;) {
                    if (na >= 6) return false;
                    PBuf ao;
                    pinit(&ao, args[na], EB);
                    if (!eUn(cx, &s2, &ao, &at_[na], &ap[na])) return false;
                    na++;
                    ws(&s2);
                    if (s2.c < s2.b && *s2.c == ',') {
                        s2.c++;
                        continue;
                    }
                    break;
                }
                s->c = s2.c;
                cx->forms |= PS_F_FMT;
                return fmtString(q, e, args, at_, na, o, t, pr);
            }
        }
    }
    return eUn(cx, s, o, t, pr);
}

static bool eMul(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr) {
    char lb[EB];
    PBuf l;
    pinit(&l, lb, sizeof(lb));
    PT lt;
    int lp;
    if (!eFmt(cx, s, &l, &lt, &lp)) return false;
    for (;;) {
        ws(s);
        if (s->c >= s->b) break;
        char op = *s->c;
        if (op != '*' && op != '/' && op != '%') break;
        if (s->c + 1 < s->b && s->c[1] == '=') break;
        s->c++;
        char rb[EB];
        PBuf r;
        pinit(&r, rb, sizeof(rb));
        PT rt;
        int rp;
        if (!eFmt(cx, s, &r, &rt, &rp)) return false;
        if (lt.shape != PS_S_SCALAR || rt.shape != PS_S_SCALAR || lt.k == PS_K_TEXT || rt.k == PS_K_TEXT || lt.k == PS_K_BOOL ||
            rt.k == PS_K_BOOL)
            return false;
        char nb[EB];
        PBuf nx;
        pinit(&nx, nb, sizeof(nb));
        emitWrap(&nx, lb, lp, PS_P_MUL);
        pputf(&nx, " %c ", op);
        emitWrap(&nx, rb, rp, PS_P_UN);
        lt.k = op == '/' ? PS_K_REAL : op == '%' ? PS_K_INT : (lt.k == PS_K_REAL || rt.k == PS_K_REAL) ? PS_K_REAL : lt.k;
        lp = PS_P_MUL;
        pinit(&l, lb, sizeof(lb));
        pput(&l, nb);
    }
    pput(o, lb);
    *t = lt;
    *pr = lp;
    return l.ok && o->ok;
}

static bool eAdd(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr) {
    char lb[EB];
    PBuf l;
    pinit(&l, lb, sizeof(lb));
    PT lt;
    int lp;
    if (!eMul(cx, s, &l, &lt, &lp)) return false;
    for (;;) {
        ws(s);
        if (s->c >= s->b) break;
        char op = *s->c;
        if (op != '+' && op != '-') break;
        if (s->c + 1 < s->b && (s->c[1] == '=' || s->c[1] == op)) break;
        if (op == '-' && s->c + 1 < s->b && isalpha((unsigned char)s->c[1])) break;
        s->c++;
        char rb[EB];
        PBuf r;
        pinit(&r, rb, sizeof(rb));
        PT rt;
        int rp;
        if (!eMul(cx, s, &r, &rt, &rp)) return false;
        char nb[EB];
        PBuf nx;
        pinit(&nx, nb, sizeof(nb));
        if (op == '+' && lt.shape == PS_S_LIST) {
            if (rt.shape == PS_S_LIST) pputf(&nx, "%s + %s", lb, rb);
            else if (rt.shape == PS_S_SCALAR) pputf(&nx, "%s + [%s]", lb, rb);
            else return false;
        } else if (op == '+' && lt.shape == PS_S_SCALAR && lt.k == PS_K_TEXT) {
            emitWrap(&nx, lb, lp, PS_P_ADD);
            pput(&nx, " + ");
            if (rt.shape != PS_S_SCALAR) return false;
            if (rt.k == PS_K_TEXT) emitWrap(&nx, rb, rp, PS_P_MUL);
            else if (!toText(&nx, rb, rt)) return false;
        } else {
            if (lt.shape != PS_S_SCALAR || rt.shape != PS_S_SCALAR) return false;
            if (lt.k == PS_K_TEXT || rt.k == PS_K_TEXT || lt.k == PS_K_BOOL || rt.k == PS_K_BOOL) return false;
            emitWrap(&nx, lb, lp, PS_P_ADD);
            pputf(&nx, " %c ", op);
            emitWrap(&nx, rb, rp, PS_P_MUL);
            lt.k = (lt.k == PS_K_REAL || rt.k == PS_K_REAL) ? PS_K_REAL : lt.k == PS_K_NONE ? rt.k : lt.k;
        }
        lp = PS_P_ADD;
        pinit(&l, lb, sizeof(lb));
        pput(&l, nb);
    }
    pput(o, lb);
    *t = lt;
    *pr = lp;
    return l.ok && o->ok;
}

static bool eCmp(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr) {
    static const struct {
        const char *ps, *ae;
    } kCmp[] = { { "-eq", "==" }, { "-ne", "!=" }, { "-lt", "<" }, { "-le", "<=" }, { "-gt", ">" },
                 { "-ge", ">=" }, { "==", "==" }, { "!=", "!=" }, { "<=", "<=" }, { ">=", ">=" },
                 { "<", "<" },    { ">", ">" } };
    char lb[EB];
    PBuf l;
    pinit(&l, lb, sizeof(lb));
    PT lt;
    int lp;
    if (!eAdd(cx, s, &l, &lt, &lp)) return false;
    for (;;) {
        ws(s);
        if (s->c >= s->b) break;
        const char *ae = NULL;
        int which = 0;
        size_t n = 0;
        for (size_t i = 0; i < sizeof(kCmp) / sizeof(kCmp[0]) && !which; i++) {
            bool hit = kCmp[i].ps[0] == '-' ? atOp(s, kCmp[i].ps) : at(s, kCmp[i].ps);
            if (hit) {
                ae = kCmp[i].ae;
                n = strlen(kCmp[i].ps);
                which = 1;
            }
        }
        if (!which) {
            if (atOp(s, "-split")) which = 2, n = 6;
            else if (atOp(s, "-join")) which = 3, n = 5;
            else if (atOp(s, "-contains")) which = 4, n = 9;
            else if (atOp(s, "-notcontains")) which = 5, n = 12;
            else if (atOp(s, "-in")) which = 6, n = 3;
            else if (atOp(s, "-notin")) which = 7, n = 6;
            else if (atOp(s, "-match")) which = 8, n = 6;
            else if (atOp(s, "-notmatch")) which = 9, n = 9;
        }
        if (!which) break;
        if (*s->c == '-') cx->forms |= which == 1 || which >= 8 ? PS_F_OPS : PS_F_SPLITOP;
        s->c += n;
        if (which >= 8) {
            /* `$t -notmatch '^\d+$'`, a whole number's digits: `is_digit(t)`
             * (a model tester's round 1317); another pattern has no form */
            ws(s);
            static const char *const kDigits[] = { "'^\\d+$'", "\"^\\d+$\"", "'^[0-9]+$'", "\"^[0-9]+$\"" };
            size_t k = 0, kn = 0;
            for (; k < sizeof(kDigits) / sizeof(kDigits[0]); k++) {
                kn = strlen(kDigits[k]);
                if ((size_t)(s->b - s->c) >= kn && strncmp(s->c, kDigits[k], kn) == 0) break;
            }
            if (k == sizeof(kDigits) / sizeof(kDigits[0]) || lt.shape != PS_S_SCALAR || lt.k != PS_K_TEXT) return false;
            s->c += kn;
            char nb2[EB];
            PBuf nx2;
            pinit(&nx2, nb2, sizeof(nb2));
            pputf(&nx2, "%sis_digit(%s)", which == 9 ? "!" : "", lb);
            pinit(&l, lb, sizeof(lb));
            pput(&l, nb2);
            lt = (PT){ PS_K_BOOL, PS_S_SCALAR };
            lp = which == 9 ? PS_P_NOT : PS_P_PRIM;
            continue;
        }
        char rb[EB];
        PBuf r;
        pinit(&r, rb, sizeof(rb));
        PT rt;
        int rp;
        if (!eAdd(cx, s, &r, &rt, &rp)) return false;
        char nb[EB];
        PBuf nx;
        pinit(&nx, nb, sizeof(nb));
        if (which == 1) {
            if (rt.shape == PS_S_NULL || lt.shape == PS_S_NULL) {
                /* `$x -eq $null`: a Text's empty value */
                PT ot = rt.shape == PS_S_NULL ? lt : rt;
                if (ot.shape != PS_S_SCALAR || ot.k != PS_K_TEXT) return false;
                if (rt.shape == PS_S_NULL) snprintf(rb, sizeof(rb), "\"\"");
                else snprintf(lb, sizeof(lb), "\"\"");
            }
            emitWrap(&nx, lb, lp, PS_P_ADD);
            pputf(&nx, " %s ", ae);
            emitWrap(&nx, rb, rp, PS_P_ADD);
            lt = (PT){ PS_K_BOOL, PS_S_SCALAR };
            lp = PS_P_CMP;
        } else if (which == 2) {
            pputf(&nx, "split(%s, %s)", lb, rb);
            lt = (PT){ PS_K_TEXT, PS_S_LIST };
            lp = PS_P_PRIM;
        } else if (which == 3) {
            pputf(&nx, "join(%s, %s)", lb, rb);
            lt = (PT){ PS_K_TEXT, PS_S_SCALAR };
            lp = PS_P_PRIM;
        } else {
            bool neg = which == 5 || which == 7;
            bool swap = which >= 6;
            pputf(&nx, "%scontains(%s, %s)", neg ? "!" : "", swap ? rb : lb, swap ? lb : rb);
            lt = (PT){ PS_K_BOOL, PS_S_SCALAR };
            lp = neg ? PS_P_NOT : PS_P_PRIM;
        }
        pinit(&l, lb, sizeof(lb));
        pput(&l, nb);
    }
    pput(o, lb);
    *t = lt;
    *pr = lp;
    return l.ok && o->ok;
}

static bool eAnd(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr) {
    if (!eCmp(cx, s, o, t, pr)) return false;
    for (;;) {
        ws(s);
        int n = atOp(s, "-and") ? 4 : at(s, "&&") ? 2 : 0;
        if (!n) return o->ok;
        if (n == 4) cx->forms |= PS_F_OPS;
        s->c += n;
        char rb[EB];
        PBuf r;
        pinit(&r, rb, sizeof(rb));
        PT rt;
        int rp;
        if (!eCmp(cx, s, &r, &rt, &rp)) return false;
        if (*pr < PS_P_AND) {
            /* `a || b && c` cannot come from the left: the caller's parse */
            return false;
        }
        pput(o, " && ");
        emitWrap(o, rb, rp, PS_P_NOT);
        *t = (PT){ PS_K_BOOL, PS_S_SCALAR };
        *pr = PS_P_AND;
    }
}

static bool eOr(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr) {
    if (!eAnd(cx, s, o, t, pr)) return false;
    for (;;) {
        ws(s);
        int n = atOp(s, "-or") ? 3 : at(s, "||") ? 2 : 0;
        if (!n) return o->ok;
        if (n == 3) cx->forms |= PS_F_OPS;
        s->c += n;
        char rb[EB];
        PBuf r;
        pinit(&r, rb, sizeof(rb));
        PT rt;
        int rp;
        if (!eAnd(cx, s, &r, &rt, &rp)) return false;
        pput(o, " || ");
        emitWrap(o, rb, rp, PS_P_AND);
        *t = (PT){ PS_K_BOOL, PS_S_SCALAR };
        *pr = PS_P_OR;
    }
}

/* an expression and its pipeline: `$m.Keys | Sort-Object | ForEach-Object { ... }` */
static bool ePipe(PCtx *cx, Sc *s, PBuf *o, PT *t, int *pr) {
    char cb[EB];
    PBuf cur;
    pinit(&cur, cb, sizeof(cb));
    if (!eOr(cx, s, &cur, t, pr)) return false;
    for (;;) {
        ws(s);
        if (s->c >= s->b || *s->c != '|' || (s->c + 1 < s->b && s->c[1] == '|')) break;
        s->c++;
        ws(s);
        const char *na = s->c;
        while (s->c < s->b && (wordCh(*s->c) || *s->c == '-' || *s->c == '%' || *s->c == '?')) s->c++;
        const char *ne = s->c;
        ws(s);
        char nb[EB];
        PBuf nx;
        pinit(&nx, nb, sizeof(nb));
        if (spanIsCI(na, ne, "Measure-Object") || spanIsCI(na, ne, "measure")) {
            /* `($xs | Measure-Object -Average).Average`: the property picks the builtin */
            while (s->c < s->b && *s->c == '-') {
                if (atOp(s, "-Average") || atOp(s, "-Sum") || atOp(s, "-Maximum") || atOp(s, "-Minimum")) {
                    while (s->c < s->b && (wordCh(*s->c) || *s->c == '-')) s->c++;
                    ws(s);
                } else return false;
            }
            if (t->shape != PS_S_LIST && !cx->typesOnly) return false;
            pput(&nx, cb);
            *t = (PT){ t->k, PS_S_MEASURE };
            cx->forms |= PS_F_PIPE;
            pinit(&cur, cb, sizeof(cb));
            pput(&cur, nb);
            continue;
        }
        if (spanIsCI(na, ne, "Sort-Object") || spanIsCI(na, ne, "sort")) {
            bool desc = false;
            if (atOp(s, "-Descending")) {
                desc = true;
                s->c += 11;
            }
            if (t->shape != PS_S_LIST && !cx->typesOnly) return false;
            pputf(&nx, desc ? "reversed(sorted(%s))" : "sorted(%s)", cb);
            cx->forms |= PS_F_SORT;
        } else if (spanIsCI(na, ne, "ForEach-Object") || spanIsCI(na, ne, "foreach") || spanIs(na, ne, "%") ||
                   spanIsCI(na, ne, "Where-Object") || spanIsCI(na, ne, "where") || spanIs(na, ne, "?")) {
            bool where = spanIsCI(na, ne, "Where-Object") || spanIsCI(na, ne, "where") || spanIs(na, ne, "?");
            if (s->c >= s->b || *s->c != '{' || (t->shape != PS_S_LIST && !cx->typesOnly)) return false;
            const char *cl = codeClose(s->c, s->b);
            if (!cl) return false;
            char base[48], item[64], tn[64], eb[EB], tt[48];
            baseName(cx, cb, base, sizeof(base));
            if (!newTmp(cx, "item", "", item, sizeof(item)) || !newTmp(cx, base, "Items", tn, sizeof(tn)))
                return false;
            const char *su = cx->under;
            PT sut = cx->underT;
            cx->under = item;
            cx->underT = (PT){ t->k, PS_S_SCALAR };
            PBuf ex;
            pinit(&ex, eb, sizeof(eb));
            PT et;
            int ep;
            bool ok = exprSpan(cx, s->c + 1, cl, &ex, &et, &ep);
            cx->under = su;
            cx->underT = sut;
            if (!ok) return false;
            PT lt = where ? (PT){ t->k, PS_S_LIST } : (PT){ et.k, PS_S_LIST };
            if ((!where && et.shape != PS_S_SCALAR) || !typeText(lt, tt, sizeof(tt))) return false;
            if (where)
                pputf(cx->pre, "let %s: %s = []; loop %s in %s { if %s { %s = %s + [%s]; } } ", tn, tt, item, cb, eb,
                      tn, tn, item);
            else pputf(cx->pre, "let %s: %s = []; loop %s in %s { %s = %s + [%s]; } ", tn, tt, item, cb, tn, tn, eb);
            pput(&nx, tn);
            *t = lt;
            s->c = cl + 1;
            cx->forms |= PS_F_PIPE;
        } else return false;
        *pr = PS_P_PRIM;
        pinit(&cur, cb, sizeof(cb));
        pput(&cur, nb);
    }
    pput(o, cb);
    return cur.ok && o->ok;
}

/* ---- statements ---- */

static bool xlStmts(PCtx *cx, const char *a, const char *b, PBuf *o);

/* a block's `{` at bo: its statements and `}` when they are on the line, and
 * the `else` after it */
static bool xlBlockRest(PCtx *cx, const char *bo, const char *b, PBuf *o);

static bool elseRest(PCtx *cx, const char *r, const char *b, PBuf *o);

static bool xlIf(PCtx *cx, const char *a, const char *b, PBuf *o, bool elseIf) {
    const char *c = skipSp(a, b), *ca, *ce, *bo;
    if (c < b && *c == '(') {
        const char *cl = codeClose(c, b);
        if (!cl) return false;
        const char *nx = skipSp(cl + 1, b);
        if (nx < b && *nx == '{') {
            ca = c + 1;
            ce = cl;
            bo = nx;
            cx->forms |= PS_F_IF;
        } else {
            bo = topBrace(c, b);
            if (!bo) return false;
            ca = c;
            ce = bo;
        }
    } else {
        bo = topBrace(c, b);
        if (!bo) return false;
        ca = c;
        ce = bo;
    }
    char cb[EB];
    PBuf co;
    pinit(&co, cb, sizeof(cb));
    PT ct;
    int cp;
    if (!exprSpan(cx, ca, ce, &co, &ct, &cp)) return false;
    pputf(o, "%s %s {", elseIf ? "else if" : "if", cb);
    return xlBlockRest(cx, bo, b, o);
}

static bool elseRest(PCtx *cx, const char *r, const char *b, PBuf *o) {
    if (pscalStackLow()) return false;
    r = skipSp(r, b);
    if (r == b) return true;
    if (kwCI(r, b, "elseif")) {
        pput(o, " ");
        return xlIf(cx, r + 6, b, o, true);
    }
    if (kwCI(r, b, "else")) {
        const char *r2 = skipSp(r + 4, b);
        if (kwCI(r2, b, "if")) {
            pput(o, " ");
            return xlIf(cx, r2 + 2, b, o, true);
        }
        if (r2 >= b || *r2 != '{') return false;
        pput(o, " else {");
        return xlBlockRest(cx, r2, b, o);
    }
    /* a statement after the block's `}`: Aether's `loop x in xs { ... } fx { ... }` */
    pput(o, " ");
    return xlStmts(cx, r, b, o);
}

static bool xlBlockRest(PCtx *cx, const char *bo, const char *b, PBuf *o) {
    const char *cl = codeClose(bo, b);
    if (!cl) return skipSp(bo + 1, b) == b;
    char ib[2400];
    PBuf in;
    pinit(&in, ib, sizeof(ib));
    cx->nest++;
    bool ok = xlStmts(cx, bo + 1, cl, &in);
    cx->nest--;
    if (!ok) return false;
    if (in.u) pputf(o, " %s }", ib);
    else pput(o, " }");
    return elseRest(cx, cl + 1, b, o);
}

/* `$x` or `x` at a, with an index `[k]` or none: the name's end and the index's span */
static bool lhsOf(const char *a, const char *b, const char **na, const char **ne, const char **ia, const char **ie) {
    trimSp(&a, &b);
    if (a < b && *a == '$') a++;
    if (a >= b || !identStart(*a)) return false;
    const char *e = a;
    while (e < b && wordCh(*e)) e++;
    *na = a;
    *ne = e;
    *ia = *ie = NULL;
    if (e == b) return true;
    if (*e != '[') return false;
    const char *cl = codeClose(e, b);
    if (!cl || skipSp(cl + 1, b) != b) return false;
    *ia = e + 1;
    *ie = cl;
    return true;
}

static bool trivialDefault(const char *a, const char *b) {
    trimSp(&a, &b);
    return spanIs(a, b, "0") || spanIs(a, b, "0.0") || spanIs(a, b, "\"\"") || spanIs(a, b, "''") ||
           spanIsCI(a, b, "$null") || spanIsCI(a, b, "$false") || spanIs(a, b, "false");
}

/* `$x = v`, `[int]$x = 0`, `$m[$k] += v` */
static bool xlAssign(PCtx *cx, const char *a, const char *eq, char op, const char *b, PBuf *o) {
    const char *la = a, *le = eq;
    trimSp(&la, &le);
    PT ct;
    bool cast = false;
    if (la < le && *la == '[') {
        const char *cl = codeClose(la, le);
        if (!cl || !psType(la + 1, cl, &ct)) return false;
        cast = true;
        la = cl + 1;
    }
    const char *na, *ne, *ia, *ie;
    if (!lhsOf(la, le, &na, &ne, &ia, &ie)) return false;
    PVar *v = addV(cx, na, ne);
    if (!v) return false;
    if (*na != *(la + (*skipSp(la, le) == '$' ? 1 : 0)) && *skipSp(la, le) == '$') return false;
    if (*skipSp(la, le) == '$') cx->forms |= PS_F_SIGIL;
    const char *ra = eq + (op == '=' ? 1 : 2), *rb = b;
    char eb[EB];
    PBuf e;
    pinit(&e, eb, sizeof(eb));
    PT et;
    int ep;
    if (!exprSpan(cx, ra, rb, &e, &et, &ep)) return false;
    if (cx->typesOnly) {
        if (cast) v->t = ct;
        if (ia) {
            if (v->t.shape == PS_S_MAP && v->t.k == PS_K_NONE && et.shape == PS_S_SCALAR) v->t.k = et.k;
        } else if (op == '=') {
            if (!cast && et.shape != PS_S_NULL) {
                if (v->t.shape == PS_S_SCALAR && v->t.k == PS_K_NONE) v->t = et;
                else if (v->t.shape == et.shape && v->t.k == PS_K_NONE) v->t.k = et.k;
            }
            if (!v->firstLine) {
                v->firstLine = cx->line;
                if (cx->stmtAlone && cx->nest == 0 && trivialDefault(ra, rb)) v->dimLine = cx->line;
            }
        } else if (v->t.shape == PS_S_LIST && v->t.k == PS_K_NONE && et.shape == PS_S_SCALAR) v->t.k = et.k;
        return true;
    }
    const char *val = eb;
    if (et.shape == PS_S_NULL) {
        val = defaultOf(v->t);
        if (!val || !kName(v->t.k)) return false;
    }
    if (ia) {
        char kb[EB];
        PBuf k;
        pinit(&k, kb, sizeof(kb));
        PT kt;
        int kp;
        if (!exprSpan(cx, ia, ie, &k, &kt, &kp)) return false;
        if (v->declDepth < 0) return false;
        if (op == '=') pputf(o, "%s[%s] = %s;", v->name, kb, val);
        else pputf(o, "%s[%s] %c= %s;", v->name, kb, op, val);
        return o->ok;
    }
    if (op == '=') {
        if (v->declDepth < 0) {
            char tt[48];
            if (!typeText(v->t, tt, sizeof(tt))) return false;
            if (cx->nest > 0) {
                pputf(cx->hoist, "let %s: %s = %s; ", v->name, tt, defaultOf(v->t));
                declare(cx, v, cx->depth);
                pputf(o, "%s = %s;", v->name, val);
            } else {
                pputf(o, "let %s: %s = %s;", v->name, tt, val);
                declare(cx, v, cx->depth);
            }
            if (v->t.shape == PS_S_MAP && !cx->mapNote[0])
                snprintf(cx->mapNote, sizeof(cx->mapNote), "%s|%s", v->name, tt);
        } else pputf(o, "%s = %s;", v->name, val);
        return o->ok;
    }
    if (v->declDepth < 0) return false;
    if (v->t.shape == PS_S_LIST && op == '+') {
        if (et.shape == PS_S_LIST) pputf(o, "%s = %s + %s;", v->name, v->name, val);
        else pputf(o, "%s = %s + [%s];", v->name, v->name, val);
    } else if (v->t.shape == PS_S_SCALAR && v->t.k == PS_K_TEXT && op == '+' && et.k != PS_K_TEXT) {
        pputf(o, "%s += ", v->name);
        if (!toText(o, val, et)) return false;
        pput(o, ";");
    } else pputf(o, "%s %c= %s;", v->name, op, val);
    return o->ok;
}

/* the assignment operator at the top level of [a, b) */
static const char *assignAt(const char *a, const char *b, char *op) {
    int d = 0;
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            const char *e = strEnd(c, b);
            if (!e) return NULL;
            c = e;
            continue;
        }
        if (*c == '(' || *c == '[' || *c == '{') d++;
        else if (*c == ')' || *c == ']' || *c == '}') d--;
        else if (*c == '=' && d == 0) {
            if (c + 1 < b && c[1] == '=') return NULL;
            char p = c > a ? c[-1] : 0;
            if (p == '=' || p == '!' || p == '<' || p == '>') return NULL;
            if (p == '+' || p == '-' || p == '*' || p == '/' || p == '%') {
                *op = p;
                return c - 1;
            }
            *op = '=';
            return c;
        }
    }
    return NULL;
}

/* `Write-Output "..."`, `Write-Host`, a lone string */
static bool xlWrite(PCtx *cx, const char *a, const char *b, PBuf *o) {
    trimSp(&a, &b);
    bool nl = true;
    const char *nn = NULL;
    for (const char *c = a; c + 10 <= b; c++)
        if (!strncasecmp(c, "-NoNewline", 10) && (c == a || c[-1] == ' ')) nn = c;
    if (nn) {
        nl = false;
        if (nn == a) a = skipSp(a + 10, b);
        else {
            b = nn;
            trimSp(&a, &b);
        }
    }
    cx->forms |= PS_F_WRITE;
    const char *fn = nl ? "println" : "print";
    if (a == b) {
        pputf(o, "fx { %s(\"\"); }", fn);
        return o->ok;
    }
    if ((*a == '"' || *a == '\'') && strEnd(a, b) == b - 1) {
        Piece ps[12];
        int n = strPieces(cx, a, b - 1, ps, 12);
        char ab[EB];
        PBuf ao;
        pinit(&ao, ab, sizeof(ab));
        if (n < 0 || !piecesArgs(ps, n, &ao)) return false;
        pputf(o, "fx { %s(%s); }", fn, ab);
        return o->ok;
    }
    char eb[EB];
    PBuf e;
    pinit(&e, eb, sizeof(eb));
    PT et;
    int ep;
    if (!exprSpan(cx, a, b, &e, &et, &ep) || et.shape != PS_S_SCALAR) return false;
    pputf(o, "fx { %s(%s); }", fn, eb);
    return o->ok;
}

/* `function Get-Kb([int]$bytes) {` and Aether's `fn Get-Kb(bytes: Int) -> Real {` */
static bool xlFunction(PCtx *cx, const char *a, const char *b, PBuf *o, bool aeth) {
    const char *na = skipSp(a, b), *ne = na;
    while (ne < b && (wordCh(*ne) || (*ne == '-' && ne + 1 < b && isalpha((unsigned char)ne[1])))) ne++;
    if (ne == na) return false;
    PFn *f = addF(cx, na, ne);
    if (!f) return false;
    const char *c = skipSp(ne, b);
    char pbuf[EB];
    PBuf po;
    pinit(&po, pbuf, sizeof(pbuf));
    int fdepth = cx->depth + cx->nest + 1;
    if (c < b && *c == '(') {
        const char *cl = codeClose(c, b);
        if (!cl) return false;
        const char *pa[8], *pb[8];
        int n = splitArgs(c + 1, cl, pa, pb, 8);
        if (n < 0) return false;
        for (int i = 0; i < n; i++) {
            const char *x = pa[i], *xe = pb[i];
            PT pt_;
            const char *pn, *pe;
            if (*x == '[') {
                const char *tc = codeClose(x, xe);
                if (!tc || !psType(x + 1, tc, &pt_)) return false;
                pn = skipSp(tc + 1, xe);
                if (pn < xe && *pn == '$') pn++;
                pe = pn;
                while (pe < xe && wordCh(*pe)) pe++;
                if (pe != xe) return false;
            } else {
                pn = x;
                if (*pn == '$') return false;
                pe = pn;
                while (pe < xe && wordCh(*pe)) pe++;
                const char *colon = skipSp(pe, xe);
                if (colon >= xe || *colon != ':' || !aethType(colon + 1, xe, &pt_)) return false;
            }
            if (pe == pn) return false;
            PVar *v = addV(cx, pn, pe);
            if (!v) return false;
            v->t = pt_;
            if (!cx->typesOnly) declare(cx, v, fdepth);
            char tt[48];
            if (!typeText(pt_, tt, sizeof(tt))) return false;
            pputf(&po, "%s%s: %s", i ? ", " : "", v->name, tt);
        }
        c = skipSp(cl + 1, b);
    }
    PT rt = f->ret;
    bool rset = f->retSet;
    if (aeth && c + 1 < b && c[0] == '-' && c[1] == '>') {
        const char *ta = skipSp(c + 2, b), *te = topBrace(ta, b);
        if (!te) return false;
        const char *tb = te;
        trimSp(&ta, &tb);
        PT at_;
        if (spanIs(ta, tb, "Void")) rset = false;
        else if (aethType(ta, tb, &at_)) {
            rt = at_;
            rset = true;
            if (cx->typesOnly) {
                f->ret = at_;
                f->retSet = true;
            }
        } else return false;
        c = te;
    }
    if (c >= b || *c != '{') return false;
    char rtt[48] = "Void";
    if (rset && !typeText(rt, rtt, sizeof(rtt))) return false;
    pputf(o, "fn %s(%s) -> %s {", f->ae, pbuf, rtt);
    int saved = cx->fnCur;
    cx->fnCur = (int)(f - cx->f);
    bool ok = xlBlockRest(cx, c, b, o);
    if (codeClose(c, b)) cx->fnCur = saved;
    cx->forms |= aeth ? 0 : PS_F_FN;
    return ok;
}

/* `foreach ($x in $xs) {` and Aether's `loop x in xs {` */
static bool xlForeach(PCtx *cx, const char *a, const char *b, PBuf *o, bool aeth) {
    const char *c = skipSp(a, b), *ha, *he, *bo;
    if (!aeth) {
        if (c >= b || *c != '(') return false;
        const char *cl = codeClose(c, b);
        if (!cl) return false;
        ha = c + 1;
        he = cl;
        bo = skipSp(cl + 1, b);
        if (bo >= b || *bo != '{') return false;
    } else {
        bo = topBrace(c, b);
        if (!bo) return false;
        ha = c;
        he = bo;
    }
    trimSp(&ha, &he);
    const char *va = ha;
    if (va < he && *va == '$') va++;
    const char *ve = va;
    while (ve < he && wordCh(*ve)) ve++;
    const char *in = skipSp(ve, he);
    if (ve == va || !kwCI(in, he, "in")) {
        if (!aeth) return false;
        /* Aether's `loop c {` */
        char cb[EB];
        PBuf co;
        pinit(&co, cb, sizeof(cb));
        PT ct;
        int cp;
        if (!exprSpan(cx, ha, he, &co, &ct, &cp)) return false;
        pputf(o, "loop %s {", cb);
        return xlBlockRest(cx, bo, b, o);
    }
    char eb[EB];
    PBuf e;
    pinit(&e, eb, sizeof(eb));
    PT et;
    int ep;
    const char *ea = skipSp(in + 2, he);
    const char *dots = NULL;
    for (const char *z = ea; z + 1 < he; z++)
        if (z[0] == '.' && z[1] == '.') dots = z;
    if (dots && aeth) {
        /* `loop i in 0..n {` */
        char lo[EB], hi[EB];
        PBuf lb_, hb_;
        pinit(&lb_, lo, sizeof(lo));
        pinit(&hb_, hi, sizeof(hi));
        PT xt;
        int xp;
        if (!exprSpan(cx, ea, dots, &lb_, &xt, &xp) || !exprSpan(cx, dots + 2, he, &hb_, &xt, &xp)) return false;
        pputf(&e, "%s..%s", lo, hi);
        et = (PT){ PS_K_INT, PS_S_LIST };
    } else if (!exprSpan(cx, ea, he, &e, &et, &ep)) return false;
    if (et.shape == PS_S_MAP) return false;
    PVar *v = addV(cx, va, ve);
    if (!v) return false;
    if (cx->typesOnly) v->t = (PT){ et.k, PS_S_SCALAR };
    else declare(cx, v, cx->depth + cx->nest + 1);
    pputf(o, "loop %s in %s {", v->name, eb);
    if (!aeth) cx->forms |= PS_F_FOREACH;
    return xlBlockRest(cx, bo, b, o);
}

/* `for ($i = 0; $i -lt $n; $i++) {` */
static bool xlFor(PCtx *cx, const char *a, const char *b, PBuf *o) {
    const char *c = skipSp(a, b);
    if (c >= b || *c != '(') return false;
    const char *cl = codeClose(c, b);
    if (!cl) return false;
    const char *bo = skipSp(cl + 1, b);
    if (bo >= b || *bo != '{') return false;
    const char *p[3], *q[3];
    int n = 0;
    const char *st = c + 1;
    for (const char *z = c + 1; z <= cl && n < 3; z++)
        if (z == cl || *z == ';') {
            p[n] = st;
            q[n] = z;
            trimSp(&p[n], &q[n]);
            n++;
            st = z + 1;
        }
    if (n != 3) return false;
    char op;
    const char *eq = assignAt(p[0], q[0], &op);
    const char *na, *ne, *ia, *ie;
    if (!eq || op != '=' || !lhsOf(p[0], eq, &na, &ne, &ia, &ie) || ia) return false;
    char lo[EB], hi[EB];
    PBuf lb_, hb_;
    pinit(&lb_, lo, sizeof(lo));
    pinit(&hb_, hi, sizeof(hi));
    PT xt;
    int xp;
    if (!exprSpan(cx, eq + 1, q[0], &lb_, &xt, &xp)) return false;
    /* the test: `$i -lt n` or `$i -le n` */
    const char *ta = p[1];
    if (*ta == '$') ta++;
    if ((size_t)(q[1] - ta) <= (size_t)(ne - na) || strncasecmp(ta, na, (size_t)(ne - na))) return false;
    Sc s = { ta + (ne - na), q[1] };
    ws(&s);
    bool le = atOp(&s, "-le") || at(&s, "<=");
    if (!le && !atOp(&s, "-lt") && !(at(&s, "<") && !at(&s, "<="))) return false;
    s.c += (*s.c == '-') ? 3 : le ? 2 : 1;
    if (!exprSpan(cx, s.c, q[1], &hb_, &xt, &xp)) return false;
    /* the step: `$i++` or `$i += 1` */
    const char *sa = q[2] - 2;
    if (!(q[2] - p[2] >= 3 && sa[0] == '+' && sa[1] == '+') && !strstr(p[2], "+= 1")) return false;
    PVar *v = addV(cx, na, ne);
    if (!v) return false;
    if (cx->typesOnly) v->t = (PT){ PS_K_INT, PS_S_SCALAR };
    else declare(cx, v, cx->depth + cx->nest + 1);
    pputf(o, "loop %s in %s..%s%s {", v->name, lo, hi, le ? " + 1" : "");
    cx->forms |= PS_F_FOREACH;
    return xlBlockRest(cx, bo, b, o);
}

static bool xlStmtInner(PCtx *cx, const char *a, const char *b, PBuf *o) {
    trimSp(&a, &b);
    if (a == b) return true;
    if (*a == '[' && codeClose(a, b) == b - 1) {
        /* a bare `[int]`, left by `[int]; $n = 0` */
        PT bt;
        if (psType(a + 1, b - 1, &bt)) return true;
    }
    if (kwCI(a, b, "if")) return xlIf(cx, a + 2, b, o, false);
    if (kwCI(a, b, "foreach")) return xlForeach(cx, a + 7, b, o, false);
    if (kwCI(a, b, "for")) return xlFor(cx, a + 3, b, o);
    if (kwCI(a, b, "while")) {
        const char *c = skipSp(a + 5, b);
        if (c >= b || *c != '(') return false;
        const char *cl = codeClose(c, b);
        const char *bo = cl ? skipSp(cl + 1, b) : NULL;
        if (!bo || bo >= b || *bo != '{') return false;
        char cb[EB];
        PBuf co;
        pinit(&co, cb, sizeof(cb));
        PT ct;
        int cp;
        if (!exprSpan(cx, c + 1, cl, &co, &ct, &cp)) return false;
        pputf(o, "loop %s {", cb);
        cx->forms |= PS_F_FOREACH;
        return xlBlockRest(cx, bo, b, o);
    }
    if (spanIs(a, a + 4 <= b ? a + 4 : b, "loop") && (a + 4 == b || a[4] == ' '))
        return xlForeach(cx, a + 4, b, o, true);
    if (kwCI(a, b, "function")) return xlFunction(cx, a + 8, b, o, false);
    if (!strncmp(a, "fn ", 3)) return xlFunction(cx, a + 3, b, o, true);
    if (kwCI(a, b, "return") || (!strncmp(a, "ret", 3) && (a + 3 == b || a[3] == ' '))) {
        const char *e = skipSp(a + ((*a == 'r' && a[3] != 'u') ? 3 : 6), b);
        if (*a == 'r' && !strncmp(a, "return", 6)) e = skipSp(a + 6, b);
        else if (!strncasecmp(a, "return", 6)) e = skipSp(a + 6, b);
        if (e == b) {
            pput(o, "ret;");
            return o->ok;
        }
        char eb[EB];
        PBuf eo;
        pinit(&eo, eb, sizeof(eb));
        PT et;
        int ep;
        if (!exprSpan(cx, e, b, &eo, &et, &ep)) return false;
        if (cx->typesOnly && cx->fnCur >= 0 && et.shape != PS_S_NULL && et.k != PS_K_NONE) {
            PFn *f = &cx->f[cx->fnCur];
            if (!f->retSet) {
                f->ret = et;
                f->retSet = true;
            }
        }
        pputf(o, "ret %s;", eb);
        return o->ok;
    }
    if (kwCI(a, b, "continue") || kwCI(a, b, "break")) {
        if (skipSp(a + (tolower((unsigned char)*a) == 'c' ? 8 : 5), b) != b) return false;
        pput(o, tolower((unsigned char)*a) == 'c' ? "continue;" : "break;");
        return o->ok;
    }
    if (kwCI(a, b, "Write-Output") || kwCI(a, b, "Write-Host")) return xlWrite(cx, a + (a[6] == 'O' || a[6] == 'o' ? 12 : 10), b, o);
    if (kwCI(a, b, "echo")) return xlWrite(cx, a + 4, b, o);
    if (*a == '"' && strEnd(a, b) == b - 1) return xlWrite(cx, a, b, o);
    if (!strncmp(a, "fx", 2) && skipSp(a + 2, b) < b && *skipSp(a + 2, b) == '{') {
        const char *bo = skipSp(a + 2, b), *cl = codeClose(bo, b);
        if (!cl || skipSp(cl + 1, b) != b) return false;
        char ib[2400];
        PBuf in;
        pinit(&in, ib, sizeof(ib));
        cx->nest++;
        bool ok = xlStmts(cx, bo + 1, cl, &in);
        cx->nest--;
        if (!ok) return false;
        pputf(o, "fx { %s }", ib);
        return o->ok;
    }
    if (!strncmp(a, "let ", 4)) {
        /* Aether's `let x: T = v` and `let (v, ok) = try_parse_int(t)` */
        const char *c = skipSp(a + 4, b);
        char op;
        const char *eq = assignAt(c, b, &op);
        if (!eq || op != '=') return false;
        char eb[EB];
        PBuf eo;
        pinit(&eo, eb, sizeof(eb));
        PT et;
        int ep;
        if (*c == '(') {
            const char *cl = codeClose(c, eq);
            const char *pa[3], *pb[3];
            if (!cl || splitArgs(c + 1, cl, pa, pb, 3) != 2) return false;
            if (!exprSpan(cx, eq + 1, b, &eo, &et, &ep)) return false;
            PVar *v1 = addV(cx, pa[0], pb[0]), *v2 = addV(cx, pa[1], pb[1]);
            if (!v1 || !v2) return false;
            if (cx->typesOnly) {
                v1->t = (PT){ strstr(eb, "try_parse_real") ? PS_K_REAL : PS_K_INT, PS_S_SCALAR };
                v2->t = (PT){ PS_K_BOOL, PS_S_SCALAR };
                /* mended already: a PowerShell `[int]$n = 0` above it is still deleted */
                if (!v1->tryLine && (strstr(eb, "try_parse_int(") == eb || strstr(eb, "try_parse_real(") == eb))
                    v1->tryLine = cx->line;
            } else {
                declare(cx, v1, cx->depth + cx->nest);
                declare(cx, v2, cx->depth + cx->nest);
            }
            pputf(o, "let (%s, %s) = %s;", v1->name, v2->name, eb);
            return o->ok;
        }
        const char *colon = memchr(c, ':', (size_t)(eq - c));
        const char *ne = colon ? colon : eq;
        const char *na = c;
        trimSp(&na, &ne);
        PT dt = { PS_K_NONE, PS_S_SCALAR };
        char tt[64] = "";
        if (colon) {
            const char *ta = colon + 1, *te = eq;
            trimSp(&ta, &te);
            if (!aethType(ta, te, &dt)) return false;
            snprintf(tt, sizeof(tt), "%.*s", (int)(te - ta), ta);
        }
        if (!exprSpan(cx, eq + 1, b, &eo, &et, &ep)) return false;
        PVar *v = addV(cx, na, ne);
        if (!v) return false;
        if (cx->typesOnly) {
            v->t = colon ? dt : et;
            if (!v->firstLine) {
                v->firstLine = cx->line;
                if (cx->stmtAlone && cx->nest == 0 && trivialDefault(eq + 1, b)) v->dimLine = cx->line;
            }
        } else declare(cx, v, cx->depth + cx->nest);
        if (colon) pputf(o, "let %s: %s = %s;", v->name, tt, eb);
        else pputf(o, "let %s = %s;", v->name, eb);
        return o->ok;
    }
    /* `$x++`, `$m[$k]--` */
    if (b - a > 2 && (b[-1] == '+' || b[-1] == '-') && b[-2] == b[-1]) {
        const char *na, *ne, *ia, *ie;
        if (!lhsOf(a, b - 2, &na, &ne, &ia, &ie)) return false;
        PVar *v = addV(cx, na, ne);
        if (!v) return false;
        if (*a == '$') cx->forms |= PS_F_SIGIL;
        cx->forms |= PS_F_INC;
        char kb[EB] = "";
        if (ia) {
            PBuf k;
            pinit(&k, kb, sizeof(kb));
            PT kt;
            int kp;
            if (!exprSpan(cx, ia, ie, &k, &kt, &kp)) return false;
            if (cx->typesOnly && v->t.shape == PS_S_MAP && v->t.k == PS_K_NONE) v->t.k = PS_K_INT;
        } else if (cx->typesOnly && v->t.k == PS_K_NONE) v->t = (PT){ PS_K_INT, PS_S_SCALAR };
        if (!cx->typesOnly && v->declDepth < 0) return false;
        if (ia) pputf(o, "%s[%s] %c= 1;", v->name, kb, b[-1]);
        else pputf(o, "%s %c= 1;", v->name, b[-1]);
        return o->ok;
    }
    /* `$list.Add($x)` and `[void]$list.Add($x)` */
    {
        const char *c = a;
        if (!strncasecmp(c, "[void]", 6)) c = skipSp(c + 6, b);
        const char *na = c;
        if (*na == '$') na++;
        const char *ne = na;
        while (ne < b && wordCh(*ne)) ne++;
        if (ne > na && ne + 5 < b && !strncasecmp(ne, ".Add(", 5) && b[-1] == ')' && codeClose(ne + 4, b) == b - 1) {
            PVar *v = findV(cx, na, ne);
            if (!v) return false;
            char args[3][EB];
            PT at_[3];
            int ap[3];
            int n = argsOf(cx, ne + 5, b - 1, args, at_, ap, 3);
            if (cx->typesOnly) {
                if (n == 1 && v->t.shape == PS_S_LIST && v->t.k == PS_K_NONE) v->t.k = at_[0].k;
                if (n == 2 && v->t.shape == PS_S_MAP && v->t.k == PS_K_NONE) v->t.k = at_[1].k;
            }
            if (n == 1 && v->t.shape == PS_S_LIST) pputf(o, "%s = %s + [%s];", v->name, v->name, args[0]);
            else if (n == 2 && v->t.shape == PS_S_MAP) pputf(o, "%s[%s] = %s;", v->name, args[0], args[1]);
            else return false;
            cx->forms |= PS_F_METHOD;
            return o->ok;
        }
    }
    char op;
    const char *eq = assignAt(a, b, &op);
    if (eq) return xlAssign(cx, a, eq, op, b, o);
    /* a call: Aether's `println(...)`, or the program's function */
    {
        char eb[EB];
        PBuf eo;
        pinit(&eo, eb, sizeof(eb));
        PT et;
        int ep;
        if (!identStart(*a) || !exprSpan(cx, a, b, &eo, &et, &ep)) return false;
        size_t n = strlen(eb);
        if (n == 0 || eb[n - 1] != ')') return false;
        pputf(o, "%s;", eb);
        return o->ok;
    }
}

static bool xlStmt(PCtx *cx, const char *a, const char *b, PBuf *o) {
    char preb[1600];
    PBuf pre;
    pinit(&pre, preb, sizeof(preb));
    PBuf *saved = cx->pre;
    cx->pre = &pre;
    char sb[2400];
    PBuf so;
    pinit(&so, sb, sizeof(sb));
    bool ok = xlStmtInner(cx, a, b, &so);
    cx->pre = saved;
    if (!ok || !pre.ok || !so.ok) return false;
    pput(o, preb);
    pput(o, sb);
    return o->ok;
}

static bool xlStmts(PCtx *cx, const char *a, const char *b, PBuf *o) {
    if (pscalStackLow()) return false;
    int d = 0;
    const char *st = a;
    bool first = true;
    for (const char *c = a;; c++) {
        if (c < b) {
            if (*c == '"' || *c == '\'') {
                const char *e = strEnd(c, b);
                if (!e) return false;
                c = e;
                continue;
            }
            if (*c == '(' || *c == '[' || *c == '{') {
                d++;
                continue;
            }
            if (*c == ')' || *c == ']' || *c == '}') {
                d--;
                continue;
            }
            if (*c != ';' || d != 0) continue;
        }
        const char *sa = st, *sb = c < b ? c : b;
        trimSp(&sa, &sb);
        if (sa < sb) {
            char tb[2400];
            PBuf to;
            pinit(&to, tb, sizeof(tb));
            if (!xlStmt(cx, sa, sb, &to)) return false;
            if (to.u) {
                if (!first) pput(o, " ");
                pput(o, tb);
                first = false;
            }
        }
        if (c >= b) break;
        st = c + 1;
    }
    return o->ok;
}

/* the line in Aether; PS_X_SAME when it is Aether's already */
static int xlLine(PCtx *cx, int l, PBuf *o) {
    PLine *L = &cx->L[l];
    cx->line = l;
    cx->forms = 0;
    cx->nest = 0;
    cx->mapNote[0] = cx->tryV[0] = cx->tryFn[0] = '\0';
    if (L->kind == PS_L_BLANK) return PS_X_SAME;
    /* names whose blocks have closed */
    for (int i = 0; i < cx->nv; i++)
        if (cx->v[i].declDepth > L->depth) cx->v[i].declDepth = -1;
    cx->depth = L->depth;
    if (L->kind == PS_L_COMMENT) {
        if (*L->cm != '#') return PS_X_SAME;
        const char *t = skipSp(L->cm + 1, L->le), *te = L->le;
        trimSp(&t, &te);
        pputf(o, "// %.*s", (int)(te - t), t);
        L->forms = PS_F_CMT;
        return o->ok ? PS_X_OK : PS_X_FAIL;
    }
    if (!cx->typesOnly)
        for (int i = 0; i < cx->nv; i++)
            if (cx->v[i].tryDel && cx->v[i].dimLine == l) return PS_X_DEL;
    char hb[800];
    PBuf hoist;
    pinit(&hoist, hb, sizeof(hb));
    cx->hoist = &hoist;
    char bb[3000];
    PBuf body;
    pinit(&body, bb, sizeof(bb));
    const char *c = L->a;
    bool closes = false;
    char preb[600];
    PBuf pre;
    pinit(&pre, preb, sizeof(preb));
    cx->pre = &pre;
    while ((c = skipSp(c, L->b)) < L->b && *c == '}') {
        pput(&body, body.u ? " }" : "}");
        c++;
        closes = true;
        cx->depth--;
        for (int i = 0; i < cx->nv; i++)
            if (cx->v[i].declDepth > cx->depth) cx->v[i].declDepth = -1;
        if (cx->fnCur >= 0 && cx->depth <= 0) cx->fnCur = -1;
        const char *r = skipSp(c, L->b);
        if (kwCI(r, L->b, "else") || kwCI(r, L->b, "elseif")) {
            if (!elseRest(cx, r, L->b, &body)) return PS_X_FAIL;
            c = L->b;
            break;
        }
    }
    if (c < L->b) {
        /* one statement alone on its line can be a `let` a parse replaces */
        int d = 0, semis = 0;
        /* `[int]; $size = 0`, the juxtaposition hint's `;` taken (a model
         * tester's round 1313): the bare type says nothing */
        const char *cc = c;
        if (*cc == '[') {
            const char *tc = codeClose(cc, L->b);
            PT bt;
            const char *sc = tc ? skipSp(tc + 1, L->b) : NULL;
            if (sc && sc < L->b && *sc == ';' && psType(cc + 1, tc, &bt)) cc = sc + 1;
        }
        for (const char *z = cc; z < L->b; z++) {
            if (*z == '"' || *z == '\'') {
                const char *e = strEnd(z, L->b);
                if (!e) break;
                z = e;
                continue;
            }
            if (*z == '(' || *z == '[' || *z == '{') d++;
            else if (*z == ')' || *z == ']' || *z == '}') d--;
            else if (*z == ';' && d == 0 && skipSp(z + 1, L->b) < L->b) semis++;
        }
        cx->stmtAlone = semis == 0 && !closes;
        char sb[3000];
        PBuf so;
        pinit(&so, sb, sizeof(sb));
        if (!xlStmts(cx, c, L->b, &so)) return PS_X_FAIL;
        if (so.u) {
            if (body.u) pput(&body, " ");
            pput(&body, sb);
        }
    }
    if (hoist.u) {
        if (closes) return PS_X_FAIL;
        pput(o, hb);
    }
    pput(o, bb);
    while (o->u && o->s[o->u - 1] == ' ') o->s[--o->u] = '\0';
    if (L->cm) {
        if (*L->cm == '#') {
            const char *t = skipSp(L->cm + 1, L->le), *te = L->le;
            trimSp(&t, &te);
            pputf(o, " // %.*s", (int)(te - t), t);
            cx->forms |= PS_F_CMT;
        } else {
            const char *te = L->le;
            const char *t = L->cm;
            trimSp(&t, &te);
            pputf(o, " %.*s", (int)(te - t), t);
        }
    }
    if (!o->ok || !body.ok || !hoist.ok) return PS_X_FAIL;
    L->forms = cx->forms;
    snprintf(L->mapNote, sizeof(L->mapNote), "%s", cx->mapNote);
    snprintf(L->tryV, sizeof(L->tryV), "%s", cx->tryV);
    snprintf(L->tryFn, sizeof(L->tryFn), "%s", cx->tryFn);
    /* the same as the line, but for spaces and a `;` before a `}` */
    char x1[3000], x2[3000];
    size_t k1 = 0, k2 = 0;
    for (const char *z = L->a; z < (L->cm ? L->le : L->b) && k1 + 1 < sizeof(x1); z++)
        if (*z != ' ' && *z != '\t' && *z != '\r') x1[k1++] = *z;
    for (const char *z = o->s; *z && k2 + 1 < sizeof(x2); z++)
        if (*z != ' ' && *z != '\t') x2[k2++] = *z;
    x1[k1] = x2[k2] = '\0';
    for (char *x = x1; *x; x++)
        if (*x == ';' && x[1] == '}') memmove(x, x + 1, strlen(x));
    for (char *x = x2; *x; x++)
        if (*x == ';' && x[1] == '}') memmove(x, x + 1, strlen(x));
    if (!strcmp(x1, x2)) return PS_X_SAME;
    if (strchr(x1, ';') == NULL) {
        size_t n2 = strlen(x2);
        if (n2 && x2[n2 - 1] == ';' && n2 - 1 == strlen(x1) && !strncmp(x1, x2, n2 - 1)) cx->forms |= PS_F_SEMI;
    }
    L->forms = cx->forms;
    return PS_X_OK;
}

/* ---- the program ---- */

bool aetherLooksLikePs(const char *src) {
    if (!src || aetherLooksLikeSh(src)) return false;
    if (strstr(src, "my $") || strstr(src, "my @") || strstr(src, "my %") || strstr(src, "use strict") ||
        strstr(src, "<?php") || strstr(src, "Dim "))
        return false;
    static const char *const ops[] = { "eq", "ne", "lt", "le", "gt", "ge", "and", "or", "not", "split", "join",
                                       "contains", "notcontains", "match", "like", "replace", "f", NULL };
    static const char *const cmdlets[] = { "Write-Output", "Write-Host", "Sort-Object", "ForEach-Object",
                                           "Where-Object", "Measure-Object", "Select-Object", "Get-Content",
                                           "New-Object", NULL };
    int sig = 0;
    unsigned marks = 0;
    bool cmdletStmt = false;
    for (const char *c = src; *c; c++) {
        if (*c == '$' && (identStart(c[1]) || c[1] == '(' || c[1] == '{')) sig++;
        if (*c == '-' && c > src && (c[-1] == ' ' || c[-1] == '(')) {
            for (int i = 0; ops[i]; i++) {
                size_t n = strlen(ops[i]);
                if (!strncasecmp(c + 1, ops[i], n) && !wordCh(c[1 + n]) && c[1 + n] != '-' &&
                    (c[1 + n] == ' ' || c[1 + n] == '$' || c[1 + n] == '(' || c[1 + n] == '"'))
                    marks |= 1u;
            }
        }
        if (*c == '@' && (c[1] == '(' || c[1] == '{')) marks |= 2u;
        if (c == src || !wordCh(c[-1])) {
            for (int i = 0; cmdlets[i]; i++)
                if (!strncasecmp(c, cmdlets[i], strlen(cmdlets[i])) && !wordCh(c[strlen(cmdlets[i])])) {
                    marks |= 4u;
                    /* one that starts a statement, or a pipeline's stage, is PowerShell's alone: the
                     * last line left, `Write-Output "skipped: $skipped"` (a walk of round 1312) */
                    const char *w = c;
                    while (w > src && (w[-1] == ' ' || w[-1] == '\t')) w--;
                    if (w == src || w[-1] == '\n' || w[-1] == '|' || w[-1] == ';' || w[-1] == '{') cmdletStmt = true;
                }
            if (!strncasecmp(c, "function ", 9)) {
                const char *n = c + 9;
                while (wordCh(*n)) n++;
                if (*n == '-' && isalpha((unsigned char)n[1])) marks |= 8u;
            }
            if (!strncasecmp(c, "foreach ($", 10)) marks |= 32u;
            if (!strncasecmp(c, "param(", 6)) marks |= 64u;
        }
        if (*c == '[' && (!strncasecmp(c, "[int]::", 7) || !strncasecmp(c, "[math]::", 8) ||
                          !strncasecmp(c, "[string]::", 10) || !strncasecmp(c, "[double]::", 10) ||
                          !strncasecmp(c, "[System.", 8) || !strncasecmp(c, "[ref]$", 6) ||
                          !strncasecmp(c, "[int]$", 6) || !strncasecmp(c, "[string]$", 9)))
            marks |= 16u;
    }
    int nm = 0;
    for (unsigned m = marks; m; m >>= 1) nm += (int)(m & 1u);
    return (sig >= 2 && nm >= 2) || nm >= 3 || cmdletStmt;
}

static void freePlan(PCtx *cx) {
    if (cx->L) {
        for (int l = 1; l <= cx->n; l++) free(cx->L[l].xl);
        free(cx->L);
    }
    cx->L = NULL;
}

static PCtx *planFor(const char *src) {
    PCtx *cx = &g_pcx;
    freePlan(cx);
    memset(cx, 0, sizeof(*cx));
    cx->src = src;
    cx->fnCur = -1;
    hintLinesReset();
    int n = 0;
    while (lineAt(src, n + 1)) n++;
    if (n == 0 || n > 20000) return NULL;
    cx->n = n;
    cx->L = (PLine *)calloc((size_t)n + 2, sizeof(PLine));
    if (!cx->L) return NULL;
    int depth = 0;
    for (int l = 1; l <= n; l++) {
        PLine *L = &cx->L[l];
        L->ls = lineAt(src, l);
        L->le = lineEnd(L->ls);
        const char *a = L->ls, *b = L->le;
        trimSp(&a, &b);
        L->depth = depth < 0 ? 0 : depth;
        if (a == b) {
            L->kind = PS_L_BLANK;
            continue;
        }
        L->cm = commentAt(a, b);
        const char *cb = L->cm ? L->cm : b;
        trimSp(&a, &cb);
        L->a = a;
        L->b = cb;
        L->kind = a == cb ? PS_L_COMMENT : PS_L_CODE;
        for (const char *c = a; c < cb; c++) {
            if (*c == '"' || *c == '\'') {
                const char *e = strEnd(c, cb);
                if (!e) break;
                c = e;
                continue;
            }
            if (*c == '{') depth++;
            else if (*c == '}') depth--;
        }
    }
    /* the types: twice, so a name typed late is known early */
    char tb[4000];
    for (int pass = 0; pass < 2; pass++) {
        cx->typesOnly = true;
        cx->ntmp = 0;
        cx->fnCur = -1;
        for (int l = 1; l <= n; l++) {
            PBuf o;
            pinit(&o, tb, sizeof(tb));
            (void)xlLine(cx, l, &o);
            /* a function's body: its `return`s give its type */
            const char *a = cx->L[l].a;
            if (cx->L[l].kind == PS_L_CODE && (kwCI(a, cx->L[l].b, "function") || !strncmp(a, "fn ", 3))) {
                const char *na = skipSp(a + (*a == 'f' && a[1] == 'n' && a[2] == ' ' ? 3 : 8), cx->L[l].b), *ne = na;
                while (ne < cx->L[l].b && (wordCh(*ne) || *ne == '-')) ne++;
                PFn *f = findF(cx, na, ne);
                if (f && !codeClose(topBrace(na, cx->L[l].b) ? topBrace(na, cx->L[l].b) : cx->L[l].b, cx->L[l].b))
                    cx->fnCur = (int)(f - cx->f);
            }
        }
    }
    for (int i = 0; i < cx->nv; i++) {
        PVar *v = &cx->v[i];
        v->tryDel = v->tryLine && v->dimLine && v->dimLine < v->tryLine;
    }
    /* the lines */
    cx->typesOnly = false;
    cx->ntmp = 0;
    cx->fnCur = -1;
    for (int i = 0; i < cx->nv; i++) cx->v[i].declDepth = -1;
    for (int l = 1; l <= n; l++) {
        PBuf o;
        pinit(&o, tb, sizeof(tb));
        PLine *L = &cx->L[l];
        L->res = xlLine(cx, l, &o);
        if (L->res == PS_X_OK) L->xl = strdup(tb);
        if (L->res == PS_X_OK && !L->xl) L->res = PS_X_FAIL;
        if (L->res == PS_X_FAIL) {
            /* a line this file cannot tell: its names are declared as the
             * program would have them, so the lines after it still can be */
            for (int i = 0; i < cx->nv; i++)
                if (cx->v[i].firstLine == l && cx->v[i].declDepth < 0) cx->v[i].declDepth = L->depth;
        }
    }
    return cx;
}

/* ---- the hint ---- */

/* the rest's forms, the rarer first: a model mended a pipeline line of
 * its own and dropped its counts when the five named were the commonest
 * (a model tester's round 1314) */
static const struct {
    unsigned bit;
    const char *text;
} kForms[] = {
    { PS_F_SIGIL, "a name has no `$`, and `$x = v` is `let x: T = v;` the first time and `x = v;` after" },
    { PS_F_PIPE, "`$xs | ForEach-Object { E }` is `loop item in xs { list = list + [E]; }`, `$_` being `item`" },
    { PS_F_TRY, "`[int]::TryParse($t, [ref]$n)` is `let (n, nOk) = try_parse_int(t);`" },
    { PS_F_FMT, "`\"{0:F2}\" -f $x` is `format_float(x, 2)`" },
    { PS_F_LAST, "`$xs[-1]` is `xs[length(xs) - 1]`" },
    { PS_F_FN, "`function F([int]$b) {` is `fn F(b: Int) -> Real {` and `return` is `ret`" },
    { PS_F_SORT, "`$xs | Sort-Object` is `sorted(xs)`" },
    { PS_F_SPLITOP, "`$t -split \",\"` is `split(t, \",\")` and `$xs -join \", \"` is `join(xs, \", \")`" },
    { PS_F_METHOD, "`$t.Split(\"/\")` is `split(t, \"/\")` and `$t.Contains(\"/\")` is `contains(t, \"/\")`" },
    { PS_F_HAS, "`$m.ContainsKey($k)` is `has(m, k)`" },
    { PS_F_COUNT, "`$xs.Count` is `length(xs)` and `$m.Keys` is `keys(m)`" },
    { PS_F_WRITE, "`Write-Output \"$($k): $n\"` is `fx { println(k, \": \", n); }`" },
    { PS_F_OPS, "`-eq`, `-ne`, `-lt`, `-gt`, `-and`, `-or` and `-not` are `==`, `!=`, `<`, `>`, `&&`, `||` and `!`" },
    { PS_F_FOREACH, "`foreach ($x in $xs) {` is `loop x in xs {`" },
    { PS_F_IF, "`if ($c) {` is `if c {`" },
    { PS_F_INC, "`$n++` is `n += 1;`" },
};

typedef struct {
    int line;
    bool del;
} PTold;

/* a line the build cannot tell, `$scores = @{}` whose values are pairs: an
 * Aether map's values have one type, so a pair is a record (a model
 * tester's round 1317, `$scores[$name] += ,@($subj, $score)`). Its lead,
 * and the pair's line in *pairLine. */
static bool failLead(PCtx *cx, int line, PBuf *h, int *pairLine) {
    PLine *L = &cx->L[line];
    const char *c = skipSp(L->a, L->b);
    *pairLine = 0;
    if (c >= L->b || *c != '$') return false;
    const char *na = ++c;
    while (c < L->b && wordCh(*c)) c++;
    const char *ne = c;
    c = skipSp(c, L->b);
    PVar *m = ne > na ? findV(cx, na, ne) : NULL;
    if (!m || c >= L->b || *c != '=' || m->t.shape != PS_S_MAP || m->t.k != PS_K_NONE) return false;
    for (int l = 1; l <= cx->n; l++) {
        PLine *P = &cx->L[l];
        for (const char *q = P->a; q + (ne - na) + 2 < P->b; q++) {
            if (*q != '$' || strncasecmp(q + 1, na, (size_t)(ne - na)) != 0 || q[1 + (ne - na)] != '[') continue;
            const char *cl = codeClose(q + 1 + (ne - na), P->b);
            if (!cl) break;
            const char *r = skipSp(cl + 1, P->b);
            if (r + 1 >= P->b || r[0] != '+' || r[1] != '=') continue;
            r = skipSp(r + 2, P->b);
            if (r < P->b && *r == ',') r = skipSp(r + 1, P->b);
            if (r + 1 >= P->b || r[0] != '@' || r[1] != '(') continue;
            const char *pc = codeClose(r + 1, P->b);
            if (!pc) continue;
            const char *pa[4], *pb[4];
            int np = splitArgs(r + 2, pc, pa, pb, 4);
            if (np < 2) continue;
            char fields[200], news[300];
            PBuf fo, wo;
            pinit(&fo, fields, sizeof(fields));
            pinit(&wo, news, sizeof(news));
            bool ok = true;
            for (int i = 0; i < np && ok; i++) {
                const char *va = pa[i], *vb = pb[i];
                if (va >= vb || *va != '$') {
                    ok = false;
                    break;
                }
                PVar *v = findV(cx, va + 1, vb);
                const char *k = v && v->t.shape == PS_S_SCALAR ? kName(v->t.k) : NULL;
                if (!k) {
                    ok = false;
                    break;
                }
                pputf(&fo, "%s: %s; ", v->name, k);
                pputf(&wo, "%s%s: %s", i ? ", " : "", v->name, v->name);
            }
            if (!ok || !fo.ok || !wo.ok) continue;
            char kb[EB];
            PBuf ko;
            pinit(&ko, kb, sizeof(kb));
            PT kt;
            int kp;
            const char *ka = q + 2 + (ne - na);
            if (!exprSpan(cx, ka, cl, &ko, &kt, &kp)) continue;
            const char *f0 = pa[0] + 1, *f1 = pa[1] + 1;
            pputf(h,
                  "this is PowerShell, and an Aether map's values all have one type: the `@(%.*s)` pairs line %d "
                  "adds to `$%s` are records, `type Entry { %s}` before the code, so this line is `let %s: "
                  "Map[Text, Entry[]] = {};`, line %d is `%s[%s] = %s[%s] + [new Entry { %s }];`, and a pair's "
                  "`$e[0]` and `$e[1]` are `e.%.*s` and `e.%.*s`.",
                  (int)(pc - r - 2), r + 2, l, m->name, fields, m->name, l, m->name, kb, m->name, kb, news,
                  (int)(pb[0] - f0), f0, (int)(pb[1] - f1), f1);
            *pairLine = l;
            return h->ok;
        }
    }
    pputf(h, "this is PowerShell: `$%s = @{}` is `let %s: Map[Text, V] = {};` in Aether, V being the one type all "
             "its values have.",
          m->name, m->name);
    return h->ok;
}

static const char *psHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line < 1 || !aetherLooksLikePs(src)) return NULL;
    PCtx *cx = planFor(src);
    if (!cx || line > cx->n) return NULL;
    int target = line, pairLine = 0;
    PVar *errDel = NULL;
    char lead[1200];
    PBuf lo;
    pinit(&lo, lead, sizeof(lead));
    bool fail = false;
    if (cx->L[line].res == PS_X_DEL) {
        /* `[int]$size = 0`, the line the hint deletes: the line that declares
         * `size` in its place is told (a model tester's round 1312) */
        for (int i = 0; i < cx->nv && !errDel; i++)
            if (cx->v[i].tryDel && cx->v[i].dimLine == line) errDel = &cx->v[i];
        if (!errDel) return NULL;
        target = cx->L[errDel->tryLine].res == PS_X_OK ? errDel->tryLine : line + 1;
    } else if (cx->L[line].res != PS_X_OK) {
        /* the parser can stop a line late: the code line before it */
        target = 0;
        for (int l = line - 1; l >= 1 && l >= line - 2; l--) {
            if (cx->L[l].kind == PS_L_BLANK) continue;
            if (cx->L[l].res == PS_X_OK) target = l;
            break;
        }
        if (!target) {
            /* a line with no form: its lead, and the lines after it */
            if (cx->L[line].res != PS_X_FAIL || !failLead(cx, line, &lo, &pairLine)) return NULL;
            fail = true;
            target = line + 1;
        }
    }
    /* the lines just above that are still PowerShell: told first */
    for (int back = 0; back < 3 && !errDel && !fail; back++) {
        int l = target - 1;
        while (l >= 1 && cx->L[l].kind == PS_L_BLANK) l--;
        if (l < 1 || cx->L[l].res != PS_X_OK) break;
        target = l;
    }
    bool *told = (bool *)calloc((size_t)cx->n + 2, sizeof(bool));
    if (!told) return NULL;
    if (fail) {
        told[line] = true;
        if (pairLine) told[pairLine] = true;
    }
    PTold items[16];
    int ni = 0, nk = 0;
    size_t total = 0;
    /* two lines above it that are still PowerShell, `round(x, 2)` mended by half */
    for (int l = 1; l < target && nk < 2; l++) {
        PLine *L = &cx->L[l];
        if (L->res != PS_X_OK || total + strlen(L->xl) > 600) continue;
        items[ni].line = l;
        items[ni].del = false;
        ni++;
        nk++;
        total += strlen(L->xl);
        told[l] = true;
    }
    int above = nk;
    for (int l = target; l <= cx->n && ni < 14; l++) {
        PLine *L = &cx->L[l];
        if (told[l] || L->res == PS_X_SAME || L->res == PS_X_FAIL) continue;
        if (L->res == PS_X_DEL) continue; /* told with its parse's line */
        if (nk >= 8 || (nk > 0 && total + strlen(L->xl) > 1500)) break;
        items[ni].line = l;
        items[ni].del = false;
        ni++;
        nk++;
        total += strlen(L->xl);
        told[l] = true;
        for (int i = 0; i < cx->nv && ni < 16; i++) {
            PVar *v = &cx->v[i];
            if (!v->tryDel || v->tryLine != l || told[v->dimLine]) continue;
            items[ni].line = v->dimLine;
            items[ni].del = true;
            ni++;
            told[v->dimLine] = true;
        }
    }
    /* a pipeline's line is told past the cap: mended by hand, the round 1314
     * model's `ForEach-Object { "$_ $($m[$_])" }` lost its counts */
    for (int l = target, extra = 0; l <= cx->n && extra < 2 && ni < 16; l++) {
        PLine *L = &cx->L[l];
        if (told[l] || L->res != PS_X_OK || !(L->forms & PS_F_PIPE) || total + strlen(L->xl) > 2000) continue;
        items[ni].line = l;
        items[ni].del = false;
        ni++;
        nk++;
        extra++;
        total += strlen(L->xl);
        told[l] = true;
    }
    if (nk == above && !errDel && !fail) {
        free(told);
        return NULL;
    }
    for (int i = 1; i < ni; i++)
        for (int j = i; j > 0 && items[j].line < items[j - 1].line; j--) {
            PTold t = items[j];
            items[j] = items[j - 1];
            items[j - 1] = t;
        }
    PBuf h;
    pinit(&h, g_psHint, sizeof(g_psHint));
    int fi = 0;
    while (fi < ni && (items[fi].del || items[fi].line < target)) fi++;
    if (fi >= ni && !errDel && !fail) {
        free(told);
        return NULL;
    }
    if (fail) {
        pput(&h, lead);
        fi = -1;
    } else if (errDel) {
        pputf(&h, "this is PowerShell: delete this line, since `let (%s, %sOk)` on line %d declares `%s` in its place.",
              errDel->name, errDel->name, errDel->tryLine, errDel->name);
        if (fi < ni) pputf(&h, " In Aether line %d is `%s`.", items[fi].line, cx->L[items[fi].line].xl);
    } else if (items[fi].line == line) pputf(&h, "this is PowerShell: in Aether the line is `%s`.", cx->L[items[fi].line].xl);
    else pputf(&h, "this is PowerShell: in Aether line %d is `%s`.", items[fi].line, cx->L[items[fi].line].xl);
    int rest[16], nr = 0;
    for (int i = 0; i < ni; i++)
        if (i != fi && !items[i].del) rest[nr++] = i;
    if (nr == 1) {
        pputf(&h, " Line %d is PowerShell too: in Aether it is `%s`.", items[rest[0]].line,
              cx->L[items[rest[0]].line].xl);
    } else if (nr > 1) {
        pput(&h, " Lines ");
        for (int i = 0; i < nr; i++) pputf(&h, "%s%d", i == 0 ? "" : i == nr - 1 ? " and " : ", ", items[rest[i]].line);
        pput(&h, " are PowerShell too: in Aether they are ");
        for (int i = 0; i < nr; i++)
            pputf(&h, "%s`%s`", i == 0 ? "" : i == nr - 1 ? " and " : ", ", cx->L[items[rest[i]].line].xl);
        pput(&h, ".");
    }
    for (int i = 0; i < ni; i++) {
        if (!items[i].del) continue;
        for (int k = 0; k < cx->nv; k++) {
            PVar *v = &cx->v[k];
            if (v->tryDel && v->dimLine == items[i].line && v != errDel)
                pputf(&h, " Delete line %d: `let (%s, %sOk)` on line %d declares `%s`.", v->dimLine, v->name, v->name,
                      v->tryLine, v->name);
        }
    }
    /* notes */
    bool mapDone = false, tryDone = false;
    for (int i = 0; i < ni; i++) {
        PLine *L = &cx->L[items[i].line];
        if (items[i].del) continue;
        char *bar = strchr(L->mapNote, '|');
        if (bar && !mapDone) {
            *bar = '\0';
            pputf(&h, " `%s` is a `%s`: `%s[k]` reads and sets it, and `has(%s, k)` is `ContainsKey`.", L->mapNote,
                  bar + 1, L->mapNote, L->mapNote);
            *bar = '|';
            mapDone = true;
        }
        if (L->tryV[0] && !tryDone) {
            pputf(&h, " `%s(t)` gives the number and whether `t` was one: `%sOk` is what `TryParse` returned.",
                  L->tryFn, L->tryV);
            tryDone = true;
        }
    }
    /* the rest */
    int more = 0, firstMore = 0, lastMore = 0;
    unsigned forms = 0;
    for (int l = 1; l <= cx->n; l++) {
        PLine *L = &cx->L[l];
        if (told[l] || L->kind == PS_L_BLANK || (L->res != PS_X_OK && L->res != PS_X_FAIL)) continue;
        if (L->res == PS_X_FAIL && L->kind != PS_L_CODE) continue;
        if (L->res == PS_X_FAIL && !memchr(L->a, '$', (size_t)(L->b - L->a))) continue;
        more++;
        if (!firstMore) firstMore = l;
        lastMore = l;
        forms |= L->forms;
    }
    if (more) {
        if (more == 1) pputf(&h, " Line %d is PowerShell as well", firstMore);
        else pputf(&h, " %d more lines, %d to %d, are still PowerShell", more, firstMore, lastMore);
        int nf = 0;
        for (size_t i = 0; i < sizeof(kForms) / sizeof(kForms[0]) && nf < 5; i++) {
            if (!(forms & kForms[i].bit)) continue;
            pputf(&h, "%s%s", nf == 0 ? ": in Aether, " : "; ", kForms[i].text);
            nf++;
        }
        pput(&h, nf ? "; and each statement ends with `;`." : ".");
    }
    free(told);
    return h.ok ? g_psHint : NULL;
}

const char *aetherPsLineHint(int line) { return psHint(line); }
