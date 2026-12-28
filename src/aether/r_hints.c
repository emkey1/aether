/* R lines in Aether's words.
 *
 * A hurried model with R habits writes `lines <- c("north,apple,3,1.25",
 * ...)` over several lines, `totals <- list()`, `skipped <- 0`, `for (line
 * in lines) {`, `parts <- strsplit(line, ",")[[1]]`, `next`, `qty <-
 * suppressWarnings(as.integer(trimws(parts[3])))` tested with `is.na(qty)`,
 * `if (is.null(totals[[region]])) totals[[region]] <- 0`,
 * `cat(sprintf("%s: %.2f\n", r, totals[[r]]))`, `best <-
 * names(which.max(unlist(totals)))` and `cat("skipped", skipped, "\n")`
 * (a walk-ahead of a model tester's R series, 2026-12-07). Each was told
 * "this expression has no effect", or that a loop header has no
 * parentheses, one line at a time and in no R word. When the program is
 * plainly R, an error on an R line is told the line as Aether writes it (a
 * statement over several lines whole, and a short block with its header),
 * and, as for Perl and Dart, the first hint ends with the count of the
 * other R lines and the Aether form of each R form they use.
 *
 * aetherRLineHint(line) gives that hint, or NULL when the program is not R
 * or the line is not one this file knows. */

#include "aether/r_hints.h"
#include "aether/hint_lines.h"
#include "aether/parser.h"
#include "aether/semantic.h"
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
} RBuf;

static void bputn(RBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(RBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bfmt(RBuf *b, const char *fmt, ...) {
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

static void binit(RBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = true;
    s[0] = '\0';
}

static void binsert(RBuf *b, size_t at, const char *s) {
    size_t l = strlen(s);
    if (!b->ok || at > b->u) return;
    if (b->u + l + 1 > b->n) {
        b->ok = false;
        return;
    }
    memmove(b->s + at + l, b->s + at, b->u - at + 1);
    memcpy(b->s + at, s, l);
    b->u += l;
}

static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }
static bool identStart(char c) { return isalpha((unsigned char)c) || c == '_'; }
/* an R name: letters, digits, `_` and `.` */
static bool rNameCh(char c) { return wordCh(c) || c == '.'; }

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
    return startsWith(a, b, w) && (a + wl == b || !rNameCh(a[wl]));
}

static const char *skipSp(const char *c, const char *b) {
    while (c < b && (*c == ' ' || *c == '\t')) c++;
    return c;
}

static const char *rNameEnd(const char *c, const char *b) {
    if (c >= b || !(identStart(*c) || (*c == '.' && c + 1 < b && !isdigit((unsigned char)c[1])))) return c;
    while (c < b && rNameCh(*c)) c++;
    return c;
}

static const char *lineAt(const char *src, int line) { return hintLineAt(src, line); }

static const char *lineEnd(const char *ls) {
    const char *e = strchr(ls, '\n');
    return e ? e : ls + strlen(ls);
}

/* ---- literals: '...' and "..." ---- */

static const char *skipQuote(const char *q, const char *b) {
    char qc = *q;
    for (q++; q < b && *q != qc; q++)
        if (*q == '\\' && q + 1 < b) q++;
    return q < b ? q : b;
}

/* The closing quote of the literal that opens at q, or NULL when none does. */
static const char *litEnd(const char *q, const char *b) {
    if (*q == '"' || *q == '\'') return skipQuote(q, b);
    return NULL;
}

static const char *matchClose(const char *open, const char *b) {
    char o = *open, c = o == '(' ? ')' : o == '[' ? ']' : '}';
    int d = 0;
    for (const char *q = open; q < b; q++) {
        const char *le = litEnd(q, b);
        if (le) {
            if (le >= b) return NULL;
            q = le;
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
    for (const char *q = a; q <= b; q++) {
        if (q < b) {
            const char *le = litEnd(q, b);
            if (le) {
                q = le;
                continue;
            }
            if (*q == '(' || *q == '[' || *q == '{') d++;
            else if (*q == ')' || *q == ']' || *q == '}') d--;
        }
        if (q == b || (*q == sep && d == 0)) {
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

/* The code of [a, b) before a `#` comment. */
static const char *codeEnd(const char *a, const char *b) {
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(q, b);
        if (le) {
            q = le;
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
/* the program the note on the other lines was given for, the last line
 * hinted, and the program the names were read from */
static PSCAL_THREAD_LOCAL unsigned long g_noteSum, g_lastSum, g_namesSum;
static PSCAL_THREAD_LOCAL int g_lastLine;
/* the line being told: a name first assigned there is declared there */
static PSCAL_THREAD_LOCAL int g_line;
static PSCAL_THREAD_LOCAL char g_rHint[3600];
static PSCAL_THREAD_LOCAL char g_join[4000];
/* how deep the translation of a line has gone */
static PSCAL_THREAD_LOCAL int g_depth;

/* ---- R's own forms ---- */

/* `name(` at q, outside a longer name */
static bool callAt(const char *a, const char *q, const char *b, const char *name) {
    size_t l = strlen(name);
    return (q == a || !rNameCh(q[-1])) && (size_t)(b - q) > l && !strncmp(q, name, l) && q[l] == '(';
}

static bool hasCall(const char *a, const char *b, const char *name) {
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(q, b);
        if (le) {
            q = le;
            continue;
        }
        if (callAt(a, q, b, name)) return true;
    }
    return false;
}

static bool hasWord(const char *a, const char *b, const char *w) {
    size_t l = strlen(w);
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(q, b);
        if (le) {
            q = le;
            continue;
        }
        if ((q == a || !rNameCh(q[-1])) && (size_t)(b - q) >= l && !strncmp(q, w, l) &&
            (q + l == b || !rNameCh(q[l])))
            return true;
    }
    return false;
}

/* `[[` after a name, `)` or `]`: an R index, not a nested list's `[` */
static bool hasDoubleIndex(const char *a, const char *b) {
    for (const char *q = a; q + 1 < b; q++) {
        const char *le = litEnd(q, b);
        if (le) {
            q = le;
            continue;
        }
        if (q[0] == '[' && q[1] == '[' && q > a && (rNameCh(q[-1]) || q[-1] == ')' || q[-1] == ']')) return true;
    }
    return false;
}

/* The top-level `<-`, `<<-` or lone `=` of [a, b); its length in *len. */
static const char *topAssign(const char *a, const char *b, int *len) {
    int d = 0;
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(q, b);
        if (le) {
            q = le;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
        else if (d == 0 && q[0] == '<' && q + 2 < b && q[1] == '<' && q[2] == '-') {
            *len = 3;
            return q;
        } else if (d == 0 && q[0] == '<' && q + 1 < b && q[1] == '-') {
            *len = 2;
            return q;
        } else if (d == 0 && q[0] == '=' && (q + 1 >= b || q[1] != '=') &&
                   (q == a || !strchr("=!<>", q[-1]))) {
            *len = 1;
            return q;
        }
    }
    return NULL;
}

/* [a, b) is `name`, `name[[...]]` or `name[...]` */
static bool lvalue(const char *a, const char *b) {
    const char *e = rNameEnd(a, b);
    if (e == a) return false;
    if (e == b) return true;
    if (*e != '[') return false;
    const char *cl = matchClose(e, b);
    return cl && cl == b - 1;
}

enum {
    RF_ASSIGN = 1u << 0,  /* `x <- e` */
    RF_EQ = 1u << 1,      /* `x = e` with no `;` */
    RF_C = 1u << 2,       /* `c(a, b)` */
    RF_LIST = 1u << 3,    /* `list()` */
    RF_DBL = 1u << 4,     /* `m[[k]]`, `is.null(m[[k]])` */
    RF_FOR = 1u << 5,     /* `for (x in xs)` */
    RF_NEXT = 1u << 6,    /* `next` */
    RF_IF1 = 1u << 7,     /* `if (c) s` */
    RF_SPLIT = 1u << 8,   /* `strsplit(s, ",")[[1]]` */
    RF_TRIM = 1u << 9,    /* `trimws(s)` */
    RF_PARSE = 1u << 10,  /* `as.integer(s)`, `is.na(x)` */
    RF_NAMES = 1u << 11,  /* `names(m)`, `unlist(m)`, `sort(xs)` */
    RF_WHICH = 1u << 12,  /* `names(which.max(unlist(m)))` */
    RF_CAT = 1u << 13,    /* `cat(...)`, `print(...)` */
    RF_FMT = 1u << 14,    /* `sprintf`, `paste0`, `paste` */
    RF_BOOL = 1u << 15,   /* `TRUE` */
    RF_LEN = 1u << 16,    /* `nchar(s)` */
    RF_COMMENT = 1u << 17, /* `# ...` */
    RF_LIB = 1u << 18,    /* `library(...)` */
    RF_INDEX = 1u << 19,  /* `xs[i]`, counted from 1 */
    RF_PRINT = 1u << 20,  /* `print(x)` outside `fx`: Aether's own slip too */
};

/* the forms that mark a program as R's: no other language here has them */
#define RF_STRONG (RF_ASSIGN | RF_C | RF_DBL | RF_SPLIT | RF_TRIM | RF_PARSE | RF_WHICH | RF_CAT | RF_BOOL | RF_LIB)

static unsigned rFormsOfRaw(const char *ls, const char *a, const char *b) {
    unsigned f = 0;
    const char *x = ls, *y = lineEnd(ls);
    trim(&x, &y);
    if (x < y && *x == '#') return RF_COMMENT;
    if (a >= b) return 0;
    if (hasCall(a, b, "library") || hasCall(a, b, "require")) f |= RF_LIB;
    /* an Aether line: none of R's forms but its words */
    bool semi = b[-1] == ';';
    int al;
    const char *as = topAssign(a, b, &al);
    if (as && !startsWord(a, b, "let")) {
        const char *la = a, *lb = as;
        trim(&la, &lb);
        if (lvalue(la, lb)) {
            if (al >= 2) f |= RF_ASSIGN;
            else if (!semi) f |= RF_EQ;
        }
    }
    if (hasCall(a, b, "c")) f |= RF_C;
    if (hasCall(a, b, "list")) f |= RF_LIST;
    if (hasDoubleIndex(a, b) || hasCall(a, b, "is.null")) f |= RF_DBL;
    if (startsWord(a, b, "for") && skipSp(a + 3, b) < b && *skipSp(a + 3, b) == '(') f |= RF_FOR;
    if (hasWord(a, b, "next") && !semi) f |= RF_NEXT;
    if (startsWord(a, b, "if") || startsWord(a, b, "while")) {
        const char *c = skipSp(a + (*a == 'i' ? 2 : 5), b);
        if (c < b && *c == '(') {
            const char *cl = matchClose(c, b);
            if (cl) {
                const char *r = skipSp(cl + 1, b);
                if (r < b && *r != '{') f |= RF_IF1;
            }
        }
    }
    if (hasCall(a, b, "strsplit")) f |= RF_SPLIT;
    if (hasCall(a, b, "trimws")) f |= RF_TRIM;
    if (hasCall(a, b, "as.integer") || hasCall(a, b, "as.numeric") || hasCall(a, b, "as.double") ||
        hasCall(a, b, "is.na") || hasCall(a, b, "suppressWarnings"))
        f |= RF_PARSE;
    if (hasCall(a, b, "names") || hasCall(a, b, "unlist") || hasCall(a, b, "sort")) f |= RF_NAMES;
    if (hasCall(a, b, "which.max") || hasCall(a, b, "which.min")) f |= RF_WHICH;
    if (hasCall(a, b, "cat")) f |= RF_CAT;
    if (hasCall(a, b, "print") && !hasWord(a, b, "fx")) f |= RF_PRINT;
    if (hasCall(a, b, "sprintf") || hasCall(a, b, "paste0") || hasCall(a, b, "paste")) f |= RF_FMT;
    if (hasWord(a, b, "TRUE") || hasWord(a, b, "FALSE")) f |= RF_BOOL;
    if (hasCall(a, b, "nchar")) f |= RF_LEN;
    return f;
}

static unsigned rFormsOf(int line) {
    const char *ls = lineAt(g_src, line), *a, *b;
    if (!ls || !lineCode(g_src, line, &a, &b)) return 0;
    return rFormsOfRaw(ls, a, b);
}

static bool looksLikeR(const char *src) {
    const char *save = g_src;
    g_src = src;
    int n = lineCount(src);
    bool strong = false;
    for (int l = 1; l <= n && !strong; l++) {
        const char *a, *b;
        if (!lineCode(src, l, &a, &b)) continue;
        /* Haskell's `x <- getLine` sits under a `name :: Type` or a `do` */
        if (a < b && (b - a >= 3 && !strncmp(b - 3, " do", 3))) {
            g_src = save;
            return false;
        }
        const char *e = rNameEnd(a, b), *c = skipSp(e, b);
        if (e > a && c + 2 < b && c[0] == ':' && c[1] == ':' && c[2] == ' ') {
            g_src = save;
            return false;
        }
        if (rFormsOf(l) & RF_STRONG) strong = true;
    }
    g_src = save;
    return strong;
}

/* ---- names and their types ---- */

typedef struct {
    char name[48];
    char type[80];
    char vtype[64]; /* a map's value type */
    int line;       /* first assigned */
    bool parsed;    /* `x <- as.integer(s)`: tested with `is.na(x)` */
    bool isMap;
} RName;

#define R_MAX_NAMES 200
static PSCAL_THREAD_LOCAL RName g_rn[R_MAX_NAMES];
static PSCAL_THREAD_LOCAL int g_nrn;

static RName *findName(const char *w, size_t wl) {
    for (int i = 0; i < g_nrn; i++)
        if (strlen(g_rn[i].name) == wl && !strncmp(g_rn[i].name, w, wl)) return &g_rn[i];
    return NULL;
}

static RName *addName(const char *w, size_t wl, int line) {
    RName *n = findName(w, wl);
    if (n) return n;
    if (g_nrn >= R_MAX_NAMES || wl >= sizeof(n->name)) return NULL;
    n = &g_rn[g_nrn++];
    memset(n, 0, sizeof(*n));
    memcpy(n->name, w, wl);
    n->line = line;
    return n;
}

static bool isListTy(const char *t) {
    size_t l = strlen(t);
    return l >= 2 && !strcmp(t + l - 2, "[]");
}

static bool isMapTy(const char *t) { return !strncmp(t, "Map", 3); }

static void elemOf(const char *t, char *out, size_t n) {
    if (isListTy(t)) snprintf(out, n, "%.*s", (int)(strlen(t) - 2), t);
    else if (n) out[0] = '\0';
}

static void mapValOf(const char *t, char *out, size_t n) {
    size_t l = strlen(t);
    if (!strncmp(t, "Map[Text, ", 10) && l > 11 && t[l - 1] == ']') snprintf(out, n, "%.*s", (int)(l - 11), t + 10);
    else if (n) out[0] = '\0';
}

static void nameTy(const RName *nm, char *out, size_t on) {
    if (nm->isMap) {
        if (nm->vtype[0]) snprintf(out, on, "Map[Text, %s]", nm->vtype);
        else snprintf(out, on, "Map");
    } else
        snprintf(out, on, "%s", nm->type);
}

static void setTy(char *ty, size_t tn, const char *t) {
    if (ty && tn) snprintf(ty, tn, "%s", t ? t : "");
}

/* dst widened by t: Int by Real is Real, an unknown list by a known one */
static void widen(char *dst, size_t n, const char *t) {
    if (!t || !t[0]) return;
    if (!dst[0] || (!strcmp(dst, "[]") && isListTy(t))) {
        snprintf(dst, n, "%s", t);
        return;
    }
    if (!strcmp(dst, "Int") && !strcmp(t, "Real")) snprintf(dst, n, "Real");
    else if (!strcmp(dst, "Int[]") && !strcmp(t, "Real[]")) snprintf(dst, n, "Real[]");
}

static bool intLit(const char *s) {
    if (*s == '-') s++;
    if (!isdigit((unsigned char)*s)) return false;
    while (isdigit((unsigned char)*s)) s++;
    return *s == '\0';
}

/* an Int literal where a Real goes: `0` is `0.0` */
static void realLit(char *s, size_t n) {
    if (intLit(s) && strlen(s) + 3 < n) strcat(s, ".0");
}

/* the name as Aether spells it: `max.total` is `max_total` */
static void aeName(const char *a, const char *b, char *out, size_t n) {
    size_t l = (size_t)(b - a) < n - 1 ? (size_t)(b - a) : n - 1;
    for (size_t i = 0; i < l; i++) out[i] = a[i] == '.' ? '_' : a[i];
    out[l] = '\0';
}

/* ---- expressions ---- */

static bool xlExpr(RBuf *o, const char *a, const char *b, char *ty, size_t tn);

static bool xlArg(const char *a, const char *b, char *out, size_t n, char *ty, size_t tn) {
    RBuf o;
    binit(&o, out, n);
    trim(&a, &b);
    if (a >= b) return false;
    return xlExpr(&o, a, b, ty, tn) && o.ok;
}

static int callArgs(const char *open, const char *b, const char **pa, const char **pb, int max,
                    const char **after) {
    const char *cl = matchClose(open, b);
    if (!cl) return -1;
    *after = cl + 1;
    const char *x = open + 1, *y = cl;
    trim(&x, &y);
    if (x >= y) return 0;
    return splitAt(open + 1, cl, ',', pa, pb, max);
}

/* `name = value` */
static bool namedArg(const char *a, const char *b, const char **na, const char **ne, const char **va) {
    const char *e = rNameEnd(a, b);
    if (e == a) return false;
    const char *c = skipSp(e, b);
    if (c >= b || *c != '=' || (c + 1 < b && c[1] == '=')) return false;
    *na = a;
    *ne = e;
    *va = skipSp(c + 1, b);
    return true;
}

/* top-level ` op ` in an Aether expression's text: it wants parentheses
 * inside another */
static bool binaryText(const char *s) {
    int d = 0;
    const char *e = s + strlen(s);
    for (const char *c = s; *c; c++) {
        if (*c == '"') {
            c = skipQuote(c, e);
            if (c >= e) break;
            continue;
        }
        if (*c == '(' || *c == '[' || *c == '{') d++;
        else if (*c == ')' || *c == ']' || *c == '}') d--;
        else if (d == 0 && *c == ' ' && c[1] && strchr("+-*/%<>=!&|.", c[1])) return true;
    }
    return false;
}

/* `i` counted from 1 as Aether counts from 0 */
static void minusOne(RBuf *o, const char *in) {
    if (intLit(in)) {
        bfmt(o, "%ld", hintMinus(strtol(in, NULL, 10), 1));
        return;
    }
    size_t l = strlen(in);
    if (l > 4 && !strcmp(in + l - 4, " + 1")) {
        bputn(o, in, l - 4);
        return;
    }
    bfmt(o, "%s - 1", in);
}

/* text pieces: `sprintf`, `paste0`, `paste` and `cat` */
typedef struct {
    char t[600];
    char ty[40];
    bool lit; /* the inside of a "..." literal */
} RPiece;

#define R_MAXP 24
typedef struct {
    RPiece p[R_MAXP];
    int n;
    bool ok;
} RPieces;

static void pLit(RPieces *ps, const char *s, size_t l) {
    if (!l || !ps->ok) return;
    if (ps->n && ps->p[ps->n - 1].lit) {
        RPiece *p = &ps->p[ps->n - 1];
        size_t u = strlen(p->t);
        if (u + l + 1 > sizeof(p->t)) {
            ps->ok = false;
            return;
        }
        memcpy(p->t + u, s, l);
        p->t[u + l] = '\0';
        return;
    }
    if (ps->n >= R_MAXP || l + 1 > sizeof(ps->p[0].t)) {
        ps->ok = false;
        return;
    }
    RPiece *p = &ps->p[ps->n++];
    memcpy(p->t, s, l);
    p->t[l] = '\0';
    p->ty[0] = '\0';
    p->lit = true;
}

static void pExpr(RPieces *ps, const char *s, const char *ty) {
    if (!ps->ok) return;
    if (ps->n >= R_MAXP || strlen(s) + 1 > sizeof(ps->p[0].t)) {
        ps->ok = false;
        return;
    }
    RPiece *p = &ps->p[ps->n++];
    snprintf(p->t, sizeof(p->t), "%s", s);
    snprintf(p->ty, sizeof(p->ty), "%s", ty ? ty : "");
    p->lit = false;
}

/* a literal's inside as Aether's "..." holds it */
static void litInside(RPieces *ps, const char *q, const char *e) {
    char buf[600];
    size_t u = 0;
    bool single = *q == '\'';
    for (const char *c = q + 1; c < e && u + 3 < sizeof(buf); c++) {
        if (*c == '\\' && c + 1 < e) {
            if (single && c[1] == '\'') buf[u++] = '\'';
            else {
                buf[u++] = c[0];
                buf[u++] = c[1];
            }
            c++;
            continue;
        }
        if (single && *c == '"') {
            buf[u++] = '\\';
            buf[u++] = '"';
            continue;
        }
        buf[u++] = *c;
    }
    pLit(ps, buf, u);
}

static bool strLit(const char *a, const char *b) {
    const char *le = litEnd(a, b);
    return le && le == b - 1;
}

/* `sprintf(fmt, args)` as pieces */
static bool fmtPieces(RPieces *ps, const char *fa, const char *fb, const char **pa, const char **pb, int na) {
    if (!strLit(fa, fb)) return false;
    bool single = *fa == '\'';
    int ai = 0;
    const char *e = fb - 1;
    char run[600];
    size_t ru = 0;
    for (const char *c = fa + 1; c < e; c++) {
        if (ru + 4 >= sizeof(run)) return false;
        if (*c == '\\' && c + 1 < e) {
            if (single && c[1] == '\'') run[ru++] = '\'';
            else {
                run[ru++] = c[0];
                run[ru++] = c[1];
            }
            c++;
            continue;
        }
        if (single && *c == '"') {
            run[ru++] = '\\';
            run[ru++] = '"';
            continue;
        }
        if (*c != '%') {
            run[ru++] = *c;
            continue;
        }
        if (c + 1 < e && c[1] == '%') {
            run[ru++] = '%';
            c++;
            continue;
        }
        const char *s = c + 1;
        int prec = -1;
        if (s < e && *s == '.') {
            s++;
            if (s >= e || !isdigit((unsigned char)*s)) return false;
            prec = hintNumber(&s, e);
        }
        if (s >= e || !strchr("sdif", *s) || ai >= na) return false;
        pLit(ps, run, ru);
        ru = 0;
        char x[600], xt[80] = "";
        if (!xlArg(pa[ai], pb[ai], x, sizeof(x), xt, sizeof(xt))) return false;
        ai++;
        char piece[700];
        if (*s == 'f') {
            if (!strcmp(xt, "Int")) snprintf(piece, sizeof(piece), "format_float(real(%s), %d)", x, prec < 0 ? 6 : prec);
            else snprintf(piece, sizeof(piece), "format_float(%s, %d)", x, prec < 0 ? 6 : prec);
            pExpr(ps, piece, "Text");
        } else {
            if ((*s == 'd' || *s == 'i') && strcmp(xt, "Int") != 0 && xt[0]) return false;
            pExpr(ps, x, xt);
        }
        c = s;
    }
    pLit(ps, run, ru);
    return ai == na && ps->ok;
}

static bool argPieces(RPieces *ps, const char *a, const char *b);

/* `paste0(...)` and `paste(..., sep = " ")` as pieces */
static bool pastePieces(RPieces *ps, const char *open, const char *b, bool zero, const char **after) {
    if (pscalStackLow()) return false;
    const char *pa[24], *pb[24];
    int n = callArgs(open, b, pa, pb, 24, after);
    if (n < 0) return false;
    const char *sepA = zero ? "\"\"" : "\" \"", *sepB = sepA + strlen(sepA);
    int pos = 0;
    for (int i = 0; i < n; i++) {
        const char *na, *ne, *va;
        if (namedArg(pa[i], pb[i], &na, &ne, &va)) {
            if (spanIs(na, ne, "sep") && strLit(va, pb[i])) {
                sepA = va;
                sepB = pb[i];
            } else
                return false; /* collapse = ... is join(), not pieces */
        }
    }
    for (int i = 0; i < n; i++) {
        const char *na, *ne, *va;
        if (namedArg(pa[i], pb[i], &na, &ne, &va)) continue;
        if (pos++) litInside(ps, sepA, sepB - 1);
        if (!argPieces(ps, pa[i], pb[i])) return false;
    }
    return ps->ok;
}

/* one argument of `cat` or `paste` as pieces */
static bool argPieces(RPieces *ps, const char *a, const char *b) {
    trim(&a, &b);
    if (a >= b) return false;
    if (strLit(a, b)) {
        litInside(ps, a, b - 1);
        return ps->ok;
    }
    const char *after;
    if (callAt(a, a, b, "sprintf")) {
        const char *open = a + 7, *pa[24], *pb[24];
        int n = callArgs(open, b, pa, pb, 24, &after);
        if (n < 1 || skipSp(after, b) != b) return false;
        return fmtPieces(ps, pa[0], pb[0], pa + 1, pb + 1, n - 1);
    }
    if (callAt(a, a, b, "paste0") || callAt(a, a, b, "paste")) {
        bool zero = a[5] == '0';
        RPieces sub = {.n = 0, .ok = true};
        if (pastePieces(&sub, a + (zero ? 6 : 5), b, zero, &after) && skipSp(after, b) == b) {
            for (int i = 0; i < sub.n; i++) {
                if (sub.p[i].lit) pLit(ps, sub.p[i].t, strlen(sub.p[i].t));
                else pExpr(ps, sub.p[i].t, sub.p[i].ty);
            }
            return ps->ok;
        }
    }
    char x[700], xt[80] = "";
    if (!xlArg(a, b, x, sizeof(x), xt, sizeof(xt))) return false;
    if (isListTy(xt) || isMapTy(xt) || strchr(xt, '?') || strchr(xt, '*')) return false;
    pExpr(ps, x, xt);
    return ps->ok;
}

/* pieces as one Text: `a + ": " + b` */
static void piecesExpr(RBuf *o, const RPieces *ps) {
    if (!ps->n) {
        bput(o, "\"\"");
        return;
    }
    if (!ps->p[0].lit && strcmp(ps->p[0].ty, "Text") != 0) bput(o, "\"\" + ");
    for (int i = 0; i < ps->n; i++) {
        if (i) bput(o, " + ");
        if (ps->p[i].lit) bfmt(o, "\"%s\"", ps->p[i].t);
        else bfmt(o, binaryText(ps->p[i].t) ? "(%s)" : "%s", ps->p[i].t);
    }
}

static bool xlOperand(RBuf *o, const char *c, const char *b, const char **end, char *ty, size_t tn);

/* `M[[K]]` naming a map: M and K's spans */
static bool mapIndex(const char *a, const char *b, const char **ma, const char **me, const char **ka,
                     const char **kb) {
    trim(&a, &b);
    const char *e = rNameEnd(a, b);
    if (e == a || e + 1 >= b || e[0] != '[' || e[1] != '[') return false;
    const char *cl = matchClose(e, b);
    if (!cl || cl != b - 1 || cl[-1] != ']') return false;
    RName *nm = findName(a, (size_t)(e - a));
    if (!nm || !nm->isMap) return false;
    *ma = a;
    *me = e;
    *ka = e + 2;
    *kb = cl - 1;
    return true;
}

static bool xlCall(RBuf *o, const char *na, const char *ne, const char *open, const char *b, const char **end,
                   char *ty, size_t tn) {
    const char *pa[24], *pb[24], *after;
    int n = callArgs(open, b, pa, pb, 24, &after);
    if (n < 0) return false;
    *end = after;
    char x[1400], xt[80] = "", y[700], yt[80] = "";
#define NAME(w) spanIs(na, ne, w)
#define ARG(i) xlArg(pa[i], pb[i], x, sizeof(x), xt, sizeof(xt))
    if (NAME("c")) {
        if (n == 0) {
            bput(o, "[]");
            setTy(ty, tn, "[]");
            return o->ok;
        }
        char parts[24][700], pts[24][80], lt[80] = "", et[80] = "";
        bool anyList = false;
        for (int i = 0; i < n; i++) {
            const char *ma, *me, *ka, *kb;
            pts[i][0] = '\0';
            if (mapIndex(pa[i], pb[i], &ma, &me, &ka, &kb)) {
                RName *nm = findName(ma, (size_t)(me - ma));
                char kx[400], kt[80] = "", mn[48];
                /* `c(m[[k]], x)` grows a list held by key: its type may
                 * come from x alone */
                if (!nm || (nm->vtype[0] && !isListTy(nm->vtype)) || !xlArg(ka, kb, kx, sizeof(kx), kt, sizeof(kt)))
                    return false;
                aeName(ma, me, mn, sizeof(mn));
                snprintf(parts[i], sizeof(parts[i]), "get(%s, %s, [])", mn, kx);
                snprintf(pts[i], sizeof(pts[i]), "%s", nm->vtype[0] ? nm->vtype : "[]");
            } else if (!xlArg(pa[i], pb[i], parts[i], sizeof(parts[i]), pts[i], sizeof(pts[i])))
                return false;
            if (isListTy(pts[i])) {
                anyList = true;
                widen(lt, sizeof(lt), pts[i]);
            } else
                widen(et, sizeof(et), pts[i]);
        }
        if (anyList) {
            if (et[0]) {
                char want[80];
                snprintf(want, sizeof(want), "%s[]", et);
                widen(lt, sizeof(lt), want);
            }
            for (int i = 0; i < n; i++) {
                if (i) bput(o, " + ");
                bfmt(o, isListTy(pts[i]) ? "%s" : "[%s]", parts[i]);
            }
            setTy(ty, tn, lt);
            return o->ok;
        }
        bput(o, "[");
        for (int i = 0; i < n; i++) {
            if (!strcmp(et, "Real")) realLit(parts[i], sizeof(parts[i]));
            bfmt(o, "%s%s", i ? ", " : "", parts[i]);
        }
        bput(o, "]");
        if (et[0]) {
            char lt2[80];
            snprintf(lt2, sizeof(lt2), "%s[]", et);
            setTy(ty, tn, lt2);
        } else
            setTy(ty, tn, "[]");
        return o->ok;
    }
    if (NAME("list")) {
        if (n) return false;
        bput(o, "{}");
        setTy(ty, tn, "Map");
        return o->ok;
    }
    if ((NAME("length") || NAME("nchar")) && n == 1) {
        if (!ARG(0)) return false;
        bfmt(o, "length(%s)", x);
        setTy(ty, tn, "Int");
        return o->ok;
    }
    if (NAME("strsplit") && n >= 2) {
        if (!ARG(0) || !xlArg(pa[1], pb[1], y, sizeof(y), yt, sizeof(yt))) return false;
        bfmt(o, "split(%s, %s)", x, y);
        setTy(ty, tn, "Text[]*");
        return o->ok;
    }
    if (NAME("unlist") && n == 1) {
        if (!ARG(0)) return false;
        if (!strcmp(xt, "Text[]*")) {
            bput(o, x);
            setTy(ty, tn, "Text[]");
        } else if (isMapTy(xt)) {
            char vt[64], lt2[80];
            mapValOf(xt, vt, sizeof(vt));
            if (!vt[0]) return false;
            bfmt(o, "values(%s)", x);
            snprintf(lt2, sizeof(lt2), "%s[]", vt);
            setTy(ty, tn, lt2);
        } else if (isListTy(xt)) {
            bput(o, x);
            setTy(ty, tn, xt);
        } else
            return false;
        return o->ok;
    }
    if ((NAME("trimws") || NAME("toupper") || NAME("tolower") || NAME("trim") || NAME("upper") ||
         NAME("lower")) &&
        n == 1) {
        if (!ARG(0)) return false;
        const char *f = NAME("trimws") || NAME("trim") ? "trim" : NAME("toupper") || NAME("upper") ? "upper" : "lower";
        bfmt(o, "%s(%s)", f, x);
        setTy(ty, tn, "Text");
        return o->ok;
    }
    if (NAME("suppressWarnings") && n == 1) {
        if (!ARG(0)) return false;
        bput(o, x);
        setTy(ty, tn, xt);
        return o->ok;
    }
    if ((NAME("as.integer") || NAME("as.numeric") || NAME("as.double")) && n == 1) {
        if (!ARG(0)) return false;
        bool toInt = NAME("as.integer");
        if (!strcmp(xt, "Text")) {
            bfmt(o, toInt ? "try_parse_int(%s)" : "try_parse_real(%s)", x);
            setTy(ty, tn, toInt ? "Int?" : "Real?");
        } else if (!strcmp(xt, toInt ? "Int" : "Real")) {
            bput(o, x);
            setTy(ty, tn, xt);
        } else if (!toInt && !strcmp(xt, "Int")) {
            bfmt(o, "real(%s)", x);
            setTy(ty, tn, "Real");
        } else
            return false;
        return o->ok;
    }
    if (NAME("as.character") && n == 1) {
        if (!ARG(0)) return false;
        if (!strcmp(xt, "Text")) bput(o, x);
        else bfmt(o, "\"\" + %s", x);
        setTy(ty, tn, "Text");
        return o->ok;
    }
    if (NAME("is.na") && n == 1) {
        const char *a = pa[0], *e = pb[0];
        const char *we = rNameEnd(a, e);
        RName *nm = we == e ? findName(a, (size_t)(e - a)) : NULL;
        if (!nm || !nm->parsed) return false;
        char an[48];
        aeName(a, e, an, sizeof(an));
        bfmt(o, "!%sOk", an);
        setTy(ty, tn, "Bool");
        return o->ok;
    }
    if (NAME("is.null") && n == 1) {
        const char *ma, *me, *ka, *kb;
        if (!mapIndex(pa[0], pb[0], &ma, &me, &ka, &kb)) return false;
        char mn[48];
        aeName(ma, me, mn, sizeof(mn));
        if (!xlArg(ka, kb, y, sizeof(y), yt, sizeof(yt))) return false;
        bfmt(o, "!has(%s, %s)", mn, y);
        setTy(ty, tn, "Bool");
        return o->ok;
    }
    if ((NAME("names") || NAME("keys")) && n == 1) {
        if (!ARG(0) || !isMapTy(xt)) return false;
        bfmt(o, "keys(%s)", x);
        setTy(ty, tn, "Text[]");
        return o->ok;
    }
    if (NAME("values") && n == 1) {
        if (!ARG(0) || !isMapTy(xt)) return false;
        char vt[64], lt2[80];
        mapValOf(xt, vt, sizeof(vt));
        bfmt(o, "values(%s)", x);
        snprintf(lt2, sizeof(lt2), "%s[]", vt);
        setTy(ty, tn, vt[0] ? lt2 : "[]");
        return o->ok;
    }
    if (NAME("sort") && n >= 1) {
        bool desc = false;
        for (int i = 1; i < n; i++) {
            const char *an, *ae, *va;
            if (!namedArg(pa[i], pb[i], &an, &ae, &va) || !spanIs(an, ae, "decreasing")) return false;
            if (spanIs(va, pb[i], "TRUE") || spanIs(va, pb[i], "T")) desc = true;
            else if (!spanIs(va, pb[i], "FALSE") && !spanIs(va, pb[i], "F")) return false;
        }
        if (!ARG(0) || !isListTy(xt)) return false;
        bfmt(o, desc ? "sorted_desc(%s)" : "sorted(%s)", x);
        setTy(ty, tn, xt);
        return o->ok;
    }
    if ((NAME("sorted") || NAME("sorted_desc") || NAME("rev") || NAME("reversed")) && n == 1) {
        if (!ARG(0)) return false;
        bfmt(o, "%s(%s)", NAME("rev") ? "reversed" : NAME("sorted") ? "sorted" : NAME("reversed") ? "reversed" : "sorted_desc", x);
        setTy(ty, tn, xt);
        return o->ok;
    }
    if (NAME("sum") && n == 1) {
        if (!ARG(0) || !isListTy(xt)) return false;
        char et[80];
        elemOf(xt, et, sizeof(et));
        bfmt(o, "sum(%s)", x);
        setTy(ty, tn, et);
        return o->ok;
    }
    if (NAME("mean") && n == 1) {
        if (!ARG(0) || !isListTy(xt)) return false;
        bfmt(o, !strcmp(xt, "Int[]") ? "real(sum(%s)) / length(%s)" : "sum(%s) / length(%s)", x, x);
        setTy(ty, tn, "Real");
        return o->ok;
    }
    if ((NAME("max") || NAME("min") || NAME("max_of") || NAME("min_of")) && n >= 1) {
        bool isMax = na[1] == 'a';
        if (n == 1) {
            if (!ARG(0) || !isListTy(xt)) return false;
            char et[80];
            elemOf(xt, et, sizeof(et));
            bfmt(o, "%s(%s)", isMax ? "max_of" : "min_of", x);
            setTy(ty, tn, et);
            return o->ok;
        }
        if (n != 2 || !ARG(0) || !xlArg(pa[1], pb[1], y, sizeof(y), yt, sizeof(yt))) return false;
        widen(xt, sizeof(xt), yt);
        bfmt(o, "%s(%s, %s)", isMax ? "max" : "min", x, y);
        setTy(ty, tn, xt);
        return o->ok;
    }
    if (NAME("round") && (n == 1 || n == 2)) {
        if (!ARG(0)) return false;
        if (n == 1) {
            bfmt(o, "round(%s)", x);
            setTy(ty, tn, "Int");
            return o->ok;
        }
        const char *a1 = pa[1], *an, *ae, *va;
        if (namedArg(pa[1], pb[1], &an, &ae, &va)) a1 = va;
        if (!xlArg(a1, pb[1], y, sizeof(y), yt, sizeof(yt))) return false;
        bfmt(o, !strcmp(xt, "Int") ? "round_to(real(%s), %s)" : "round_to(%s, %s)", x, y);
        setTy(ty, tn, "Real");
        return o->ok;
    }
    if (NAME("abs") && n == 1) {
        if (!ARG(0)) return false;
        bfmt(o, "abs(%s)", x);
        setTy(ty, tn, xt);
        return o->ok;
    }
    if (NAME("paste0") || NAME("paste")) {
        bool zero = NAME("paste0");
        /* paste(xs, collapse = ", ") */
        if (n == 2) {
            const char *an, *ae, *va;
            if (namedArg(pa[1], pb[1], &an, &ae, &va) && spanIs(an, ae, "collapse")) {
                if (!ARG(0) || strcmp(xt, "Text[]") != 0 || !xlArg(va, pb[1], y, sizeof(y), yt, sizeof(yt)))
                    return false;
                bfmt(o, "join(%s, %s)", x, y);
                setTy(ty, tn, "Text");
                return o->ok;
            }
        }
        RPieces ps = {.n = 0, .ok = true};
        const char *aft;
        if (!pastePieces(&ps, open, b, zero, &aft)) return false;
        piecesExpr(o, &ps);
        setTy(ty, tn, "Text");
        return o->ok;
    }
    if (NAME("sprintf") && n >= 1) {
        RPieces ps = {.n = 0, .ok = true};
        if (!fmtPieces(&ps, pa[0], pb[0], pa + 1, pb + 1, n - 1)) return false;
        piecesExpr(o, &ps);
        setTy(ty, tn, "Text");
        return o->ok;
    }
    if ((NAME("format") || NAME("formatC")) && n >= 2) {
        int digits = -1;
        for (int i = 1; i < n; i++) {
            const char *an, *ae, *va;
            if (!namedArg(pa[i], pb[i], &an, &ae, &va)) return false;
            if (spanIs(an, ae, "nsmall") || spanIs(an, ae, "digits")) digits = atoi(va);
            else if (spanIs(an, ae, "format") && spanIs(va, pb[i], "\"f\"")) continue;
            else return false;
        }
        if (digits < 0 || !ARG(0)) return false;
        bfmt(o, !strcmp(xt, "Int") ? "format_float(real(%s), %d)" : "format_float(%s, %d)", x, digits);
        setTy(ty, tn, "Text");
        return o->ok;
    }
    if ((NAME("is.element") || NAME("contains")) && n == 2) {
        if (!ARG(0) || !xlArg(pa[1], pb[1], y, sizeof(y), yt, sizeof(yt))) return false;
        if (NAME("is.element")) bfmt(o, "contains(%s, %s)", y, x);
        else bfmt(o, "contains(%s, %s)", x, y);
        setTy(ty, tn, "Bool");
        return o->ok;
    }
    /* Aether's own, on a line mended part way */
    if ((NAME("split") && n == 2) || (NAME("join") && n == 2) || (NAME("format_float") && n == 2) ||
        (NAME("has") && n == 2) || (NAME("get") && n == 3) || (NAME("try_parse_int") && n == 1) ||
        (NAME("try_parse_real") && n == 1) || (NAME("real") && n == 1) || (NAME("int") && n == 1) ||
        (NAME("round_to") && n == 2)) {
        char args[1400];
        RBuf ab;
        binit(&ab, args, sizeof(args));
        char t0[80] = "", t2[80] = "";
        for (int i = 0; i < n; i++) {
            if (!xlArg(pa[i], pb[i], y, sizeof(y), yt, sizeof(yt))) return false;
            if (i == 0) snprintf(t0, sizeof(t0), "%s", yt);
            if (i == 2) snprintf(t2, sizeof(t2), "%s", yt);
            bfmt(&ab, "%s%s", i ? ", " : "", y);
        }
        if (!ab.ok) return false;
        bputn(o, na, (size_t)(ne - na));
        bfmt(o, "(%s)", args);
        const char *rt = NAME("split") ? "Text[]" : NAME("join") || NAME("format_float") ? "Text"
                         : NAME("has") ? "Bool" : NAME("try_parse_int") ? "Int?" : NAME("try_parse_real") ? "Real?"
                         : NAME("real") || NAME("round_to") ? "Real" : NAME("int") ? "Int" : "";
        if (NAME("get")) {
            char vt[64];
            mapValOf(t0, vt, sizeof(vt));
            rt = vt[0] ? vt : t2;
            setTy(ty, tn, rt);
        } else
            setTy(ty, tn, rt);
        return o->ok;
    }
#undef NAME
#undef ARG
    return false;
}

/* `[[k]]` or `[i]` after the operand in o, of type ty */
static bool xlIndex(RBuf *o, const char *c, const char *b, const char **end, char *ty, size_t tn) {
    bool dbl = c + 1 < b && c[1] == '[';
    const char *cl = matchClose(c, b);
    if (!cl) return false;
    const char *ia = c + (dbl ? 2 : 1), *ib = cl - (dbl ? 1 : 0);
    if (dbl && cl[-1] != ']') return false;
    *end = cl + 1;
    char bt[80];
    snprintf(bt, sizeof(bt), "%s", ty ? ty : "");
    if (!strcmp(bt, "Text[]*")) {
        if (!dbl || !spanIs(ia, ib, "1")) return false;
        setTy(ty, tn, "Text[]");
        return true;
    }
    char ix[700], it[80] = "";
    if (!xlArg(ia, ib, ix, sizeof(ix), it, sizeof(it))) return false;
    /* `xs[xs > 0]` picks by a test: no index (bestOf's neighbour,
     * filterOf, tells the one form a model writes) */
    if (!strcmp(it, "Bool") || isListTy(it)) return false;
    if (isMapTy(bt) || (!bt[0] && !strcmp(it, "Text"))) {
        char vt[64];
        mapValOf(bt, vt, sizeof(vt));
        bfmt(o, "[%s]", ix);
        setTy(ty, tn, vt);
        return o->ok;
    }
    if (isListTy(bt) || (!bt[0] && (!strcmp(it, "Int") || !it[0]))) {
        char et[80];
        elemOf(bt, et, sizeof(et));
        bput(o, "[");
        minusOne(o, ix);
        bput(o, "]");
        setTy(ty, tn, et);
        return o->ok;
    }
    return false;
}

static bool xlOperandIn(RBuf *o, const char *c, const char *b, const char **end, char *ty, size_t tn);

static bool xlOperand(RBuf *o, const char *c, const char *b, const char **end, char *ty, size_t tn) {
    if (g_depth >= 40) return false;
    g_depth++;
    bool ok = xlOperandIn(o, c, b, end, ty, tn);
    g_depth--;
    return ok;
}

static bool xlOperandIn(RBuf *o, const char *c, const char *b, const char **end, char *ty, size_t tn) {
    if (pscalStackLow()) return false;
    c = skipSp(c, b);
    if (c >= b) return false;
    char t[80] = "";
    size_t start = o->u;
    if (*c == '!') {
        char in[1400];
        RBuf ib;
        binit(&ib, in, sizeof(in));
        if (!xlOperand(&ib, c + 1, b, end, t, sizeof(t)) || !ib.ok) return false;
        /* `!is.na(x)` is `xOk`, `!is.null(m[[k]])` is `has(m, k)` */
        if (in[0] == '!' && !binaryText(in)) bput(o, in + 1);
        else bfmt(o, binaryText(in) ? "!(%s)" : "!%s", in);
        setTy(ty, tn, "Bool");
        return o->ok;
    }
    if (*c == '-') {
        bput(o, "-");
        if (!xlOperand(o, c + 1, b, end, ty, tn)) return false;
        return o->ok;
    }
    if (*c == '(') {
        const char *cl = matchClose(c, b);
        if (!cl) return false;
        char in[1400];
        if (!xlArg(c + 1, cl, in, sizeof(in), t, sizeof(t))) return false;
        /* `!(x %in% xs)`: parentheses round a call are R's, not Aether's */
        bfmt(o, binaryText(in) ? "(%s)" : "%s", in);
        c = cl + 1;
    } else if (*c == '[') {
        /* Aether's list literal, on a line mended part way */
        const char *cl = matchClose(c, b), *pa[24], *pb[24];
        if (!cl) return false;
        int n = splitAt(c + 1, cl, ',', pa, pb, 24);
        const char *x = c + 1, *y = cl;
        trim(&x, &y);
        if (x >= y) n = 0;
        if (n < 0) return false;
        char et[80] = "";
        bput(o, "[");
        for (int i = 0; i < n; i++) {
            char in[700], it[80] = "";
            if (!xlArg(pa[i], pb[i], in, sizeof(in), it, sizeof(it))) return false;
            widen(et, sizeof(et), it);
            bfmt(o, "%s%s", i ? ", " : "", in);
        }
        bput(o, "]");
        if (et[0]) snprintf(t, sizeof(t), "%s[]", et);
        else snprintf(t, sizeof(t), "[]");
        c = cl + 1;
    } else if (*c == '{') {
        const char *x = skipSp(c + 1, b);
        if (x >= b || *x != '}') return false;
        bput(o, "{}");
        snprintf(t, sizeof(t), "Map");
        c = x + 1;
    } else if (*c == '"' || *c == '\'') {
        const char *q = litEnd(c, b);
        if (!q || q >= b) return false;
        RPieces ps = {.n = 0, .ok = true};
        litInside(&ps, c, q);
        if (!ps.ok) return false;
        bfmt(o, "\"%s\"", ps.n ? ps.p[0].t : "");
        snprintf(t, sizeof(t), "Text");
        c = q + 1;
    } else if (isdigit((unsigned char)*c) || (*c == '.' && c + 1 < b && isdigit((unsigned char)c[1]))) {
        const char *s = c;
        bool real = false;
        while (c < b && isdigit((unsigned char)*c)) c++;
        if (c < b && *c == '.' && !(c + 1 < b && c[1] == '.')) {
            real = true;
            c++;
            while (c < b && isdigit((unsigned char)*c)) c++;
        }
        if (c < b && (*c == 'e' || *c == 'E')) {
            real = true;
            c++;
            if (c < b && (*c == '-' || *c == '+')) c++;
            while (c < b && isdigit((unsigned char)*c)) c++;
        }
        if (*s == '.') bput(o, "0");
        bputn(o, s, (size_t)(c - s));
        if (c < b && *c == 'L') c++;
        snprintf(t, sizeof(t), real ? "Real" : "Int");
    } else {
        const char *ne = rNameEnd(c, b);
        if (ne == c) return false;
        if (spanIs(c, ne, "TRUE") || spanIs(c, ne, "true")) {
            bput(o, "true");
            snprintf(t, sizeof(t), "Bool");
        } else if (spanIs(c, ne, "FALSE") || spanIs(c, ne, "false")) {
            bput(o, "false");
            snprintf(t, sizeof(t), "Bool");
        } else if (spanIs(c, ne, "NULL") || spanIs(c, ne, "NA") || spanIs(c, ne, "function")) {
            return false;
        } else if (ne < b && *ne == '(') {
            if (!xlCall(o, c, ne, ne, b, &ne, t, sizeof(t))) return false;
        } else {
            char an[48];
            aeName(c, ne, an, sizeof(an));
            bput(o, an);
            RName *nm = findName(c, (size_t)(ne - c));
            if (nm) nameTy(nm, t, sizeof(t));
        }
        c = ne;
    }
    /* postfix: `[[k]]`, `[i]` */
    for (;;) {
        if (c < b && *c == '[') {
            const char *e;
            if (!xlIndex(o, c, b, &e, t, sizeof(t))) return false;
            c = e;
            continue;
        }
        if (c < b && (*c == '$' || *c == '(' || *c == '@')) return false;
        break;
    }
    /* `x %in% xs` */
    const char *s = skipSp(c, b);
    if (startsWith(s, b, "%in%")) {
        char lhs[1400], rhs[1400], rt[80] = "";
        snprintf(lhs, sizeof(lhs), "%s", o->s + start);
        RBuf rb;
        binit(&rb, rhs, sizeof(rhs));
        if (!xlOperand(&rb, s + 4, b, &c, rt, sizeof(rt)) || !rb.ok) return false;
        o->u = start;
        o->s[start] = '\0';
        size_t rl = strlen(rhs);
        if (!strncmp(rhs, "keys(", 5) && rhs[rl - 1] == ')') bfmt(o, "has(%.*s, %s)", (int)(rl - 6), rhs + 5, lhs);
        else if (isMapTy(rt)) bfmt(o, "has(%s, %s)", rhs, lhs);
        else bfmt(o, "contains(%s, %s)", rhs, lhs);
        snprintf(t, sizeof(t), "Bool");
    }
    *end = c;
    setTy(ty, tn, t);
    return o->ok;
}

static const char *const kOps[] = {"%/%", "%%", "..", "<=", ">=", "==", "!=", "&&", "||", "<", ">",
                                   "+",   "-",  "*",  "/",  "&",  "|",  "^",  NULL};

static bool xlExprIn(RBuf *o, const char *a, const char *b, char *ty, size_t tn);

/* Nested deeper than a hurried model writes: no hint, and no deep stack. */
static bool xlExpr(RBuf *o, const char *a, const char *b, char *ty, size_t tn) {
    if (g_depth >= 24) return false;
    g_depth++;
    bool ok = xlExprIn(o, a, b, ty, tn);
    g_depth--;
    return ok;
}

static bool xlExprIn(RBuf *o, const char *a, const char *b, char *ty, size_t tn) {
    trim(&a, &b);
    if (a >= b) return false;
    char t[80] = "", lt[80] = "", first[80] = "";
    bool cmp = false, real = false, allInt = true, range = false, known = false, odd = false;
    const char *c = a;
    size_t prevStart = o->u;
    char prevTy[80] = "";
    size_t fixAt = 0, fixEnd = 0;
    bool fix = false;
    int k = 0;
    for (;;) {
        prevStart = o->u;
        if (!xlOperand(o, c, b, &c, t, sizeof(t))) return false;
        if (fix) {
            if (!strcmp(t, "Int")) {
                binsert(o, fixEnd, ")");
                binsert(o, fixAt, "real(");
            }
            fix = false;
        }
        /* `n + as.integer(s)`: a parse in the middle of a sum is no Aether */
        if (strchr(t, '?') || strchr(t, '*')) odd = true;
        if (!k++) snprintf(first, sizeof(first), "%s", t);
        if (!strcmp(t, "Real")) real = true;
        /* an operand of no known type leaves the others' say */
        if (t[0]) known = true;
        if (t[0] && strcmp(t, "Int") != 0) allInt = false;
        if (isListTy(t)) widen(lt, sizeof(lt), t);
        snprintf(prevTy, sizeof(prevTy), "%s", t);
        c = skipSp(c, b);
        if (c >= b) break;
        const char *op = NULL;
        for (int i = 0; kOps[i]; i++)
            if (startsWith(c, b, kOps[i])) {
                op = kOps[i];
                break;
            }
        if (!op || !strcmp(op, "^")) return false;
        const char *ae = !strcmp(op, "%/%") ? "/" : !strcmp(op, "%%") ? "%" : !strcmp(op, "&") ? "&&"
                       : !strcmp(op, "|") ? "||" : op;
        if (strchr("<>=!&|", ae[0]) && strcmp(ae, "..") != 0) cmp = true;
        if (!strcmp(ae, "..")) range = true;
        if (!strcmp(op, "/")) {
            real = true;
            if (!strcmp(prevTy, "Int")) {
                fix = true;
                fixAt = prevStart;
                fixEnd = o->u;
            }
        }
        bfmt(o, " %s ", ae);
        c += strlen(op);
    }
    if (odd && k > 1) return false;
    if (cmp) setTy(ty, tn, "Bool");
    else if (range) setTy(ty, tn, "Int[]");
    else if (lt[0]) setTy(ty, tn, lt);
    else if (k == 1) setTy(ty, tn, first);
    else if (!strcmp(first, "Text")) setTy(ty, tn, "Text");
    else if (real) setTy(ty, tn, "Real");
    else if (allInt && known) setTy(ty, tn, "Int");
    else setTy(ty, tn, first);
    return o->ok;
}

/* ---- statements ---- */

/* `names(which.max(unlist(M)))` or `names(M)[which.max(unlist(M))]`: M */
static bool bestOf(const char *a, const char *b, const char **ma, const char **me, bool *isMin) {
    trim(&a, &b);
    const char *c = a, *after;
    const char *pa[4], *pb[4];
    if (callAt(a, c, b, "names")) {
        int n = callArgs(c + 5, b, pa, pb, 4, &after);
        if (n != 1) return false;
        const char *x = pa[0], *y = pb[0];
        if (skipSp(after, b) == b) {
            /* names(which.max(...)) */
            bool mx = callAt(x, x, y, "which.max"), mn = callAt(x, x, y, "which.min");
            if (!mx && !mn) return false;
            *isMin = mn;
            const char *qa[4], *qb[4], *af2;
            if (callArgs(x + 9, y, qa, qb, 4, &af2) != 1 || skipSp(af2, y) != y) return false;
            x = qa[0];
            y = qb[0];
        } else {
            /* names(M)[which.max(unlist(M))] */
            const char *s = skipSp(after, b);
            if (*s != '[' || matchClose(s, b) != b - 1) return false;
            const char *ia = s + 1, *ib = b - 1;
            trim(&ia, &ib);
            bool mx = callAt(ia, ia, ib, "which.max"), mn = callAt(ia, ia, ib, "which.min");
            if (!mx && !mn) return false;
            *isMin = mn;
            const char *qa[4], *qb[4], *af2;
            if (callArgs(ia + 9, ib, qa, qb, 4, &af2) != 1) return false;
            x = qa[0];
            y = qb[0];
        }
        if (callAt(x, x, y, "unlist")) {
            const char *qa[4], *qb[4], *af2;
            if (callArgs(x + 6, y, qa, qb, 4, &af2) != 1 || skipSp(af2, y) != y) return false;
            x = qa[0];
            y = qb[0];
        }
        if (rNameEnd(x, y) != y) return false;
        RName *nm = findName(x, (size_t)(y - x));
        if (!nm || !nm->isMap) return false;
        *ma = x;
        *me = y;
        return true;
    }
    return false;
}

/* `names(M)[unlist(M) == v]`, the keys whose value passes a test: M, the
 * test's operator and its right side (a model tester's round 906, ties
 * broken by name: `ties <- names(totals)[unlist(totals) == best_total]`). */
static bool filterOf(const char *a, const char *b, const char **ma, const char **me, char *op, size_t on,
                     const char **ea, const char **eb) {
    trim(&a, &b);
    const char *pa[4], *pb[4], *after;
    if (!callAt(a, a, b, "names") || callArgs(a + 5, b, pa, pb, 4, &after) != 1) return false;
    const char *m0 = pa[0], *m1 = pb[0];
    if (rNameEnd(m0, m1) != m1) return false;
    RName *nm = findName(m0, (size_t)(m1 - m0));
    if (!nm || !nm->isMap) return false;
    const char *s = skipSp(after, b);
    if (s >= b || *s != '[' || matchClose(s, b) != b - 1) return false;
    const char *ia = s + 1, *ib = b - 1;
    trim(&ia, &ib);
    static const char *const cmps[] = {"==", "!=", ">=", "<=", ">", "<", NULL};
    int d = 0;
    for (const char *q = ia; q < ib; q++) {
        const char *le = litEnd(q, ib);
        if (le) {
            q = le;
            continue;
        }
        if (*q == '(' || *q == '[') d++;
        else if (*q == ')' || *q == ']') d--;
        if (d) continue;
        for (int i = 0; cmps[i]; i++) {
            size_t l = strlen(cmps[i]);
            if ((size_t)(ib - q) <= l || strncmp(q, cmps[i], l)) continue;
            const char *la = ia, *lb = q;
            trim(&la, &lb);
            /* the left side is M's values: `unlist(M)` or `M` */
            if (callAt(la, la, lb, "unlist")) {
                const char *qa[2], *qb[2], *af;
                if (callArgs(la + 6, lb, qa, qb, 2, &af) != 1 || skipSp(af, lb) != lb) return false;
                la = qa[0];
                lb = qb[0];
            }
            if ((size_t)(lb - la) != (size_t)(m1 - m0) || strncmp(la, m0, (size_t)(m1 - m0))) return false;
            *ma = m0;
            *me = m1;
            snprintf(op, on, "%s", cmps[i]);
            *ea = skipSp(q + l, ib);
            *eb = ib;
            return *ea < *eb;
        }
    }
    return false;
}

static bool xlStmts(RBuf *o, const char *a, const char *b);
static bool xlHead(RBuf *o, const char *a, const char *b, const char **rest);

static bool xlAssign(RBuf *o, const char *a, const char *op, int opLen, const char *b) {
    const char *la = a, *lb = op, *ra = op + opLen, *rb = b;
    trim(&la, &lb);
    trim(&ra, &rb);
    if (la >= lb || ra >= rb || !lvalue(la, lb)) return false;
    const char *ne = rNameEnd(la, lb);
    char an[48];
    aeName(la, ne, an, sizeof(an));
    RName *nm = findName(la, (size_t)(ne - la));
    if (startsWord(ra, rb, "function")) return false;
    char rx[2000], rt[80] = "";
    if (ne == lb) {
        bool decl = !nm || nm->line == g_line;
        const char *ma, *me;
        bool isMin = false;
        if (bestOf(ra, rb, &ma, &me, &isMin)) {
            char mn[48];
            aeName(ma, me, mn, sizeof(mn));
            const char *k = findName("k", 1) ? (findName("key", 3) ? "name_" : "key") : "k";
            if (decl) bfmt(o, "let %s: Text = \"\"; ", an);
            else bfmt(o, "%s = \"\"; ", an);
            bfmt(o, "loop %s in keys(%s) { if %s == \"\" || %s[%s] %s %s[%s] { %s = %s; } }", k, mn, an, mn, k,
                 isMin ? "<" : ">", mn, an, an, k);
            return o->ok;
        }
        char fop[4];
        const char *fa, *fb;
        if (filterOf(ra, rb, &ma, &me, fop, sizeof(fop), &fa, &fb)) {
            char mn[48], ex[700], et[80] = "";
            aeName(ma, me, mn, sizeof(mn));
            if (!xlArg(fa, fb, ex, sizeof(ex), et, sizeof(et))) return false;
            const char *k = findName("k", 1) ? (findName("key", 3) ? "name_" : "key") : "k";
            if (decl) bfmt(o, "let %s: Text[] = []; ", an);
            else bfmt(o, "%s = []; ", an);
            bfmt(o, "loop %s in keys(%s) { if %s[%s] %s %s { %s = %s + [%s]; } }", k, mn, mn, k, fop, ex, an, an, k);
            return o->ok;
        }
        if (!xlArg(ra, rb, rx, sizeof(rx), rt, sizeof(rt))) return false;
        if (!strcmp(rt, "Int?") || !strcmp(rt, "Real?")) {
            if (!decl) return false;
            bfmt(o, "let (%s, %sOk) = %s;", an, an, rx);
            return o->ok;
        }
        if (strchr(rt, '*') || strchr(rt, '?')) return false;
        char t[80] = "";
        if (nm) nameTy(nm, t, sizeof(t));
        if (!t[0] || !strcmp(t, "[]") || !strcmp(t, "Map")) snprintf(t, sizeof(t), "%s", rt);
        if (!strcmp(t, "Real")) realLit(rx, sizeof(rx));
        if (decl) {
            if (!t[0] || !strcmp(t, "[]") || !strcmp(t, "Map")) return false;
            bfmt(o, "let %s: %s = %s;", an, t, rx);
            return o->ok;
        }
        size_t nl = strlen(an);
        if (!strncmp(rx, an, nl) && !strncmp(rx + nl, " + ", 3)) bfmt(o, "%s += %s;", an, rx + nl + 3);
        else if (!strncmp(rx, an, nl) && !strncmp(rx + nl, " - ", 3) && !strstr(rx + nl + 3, " + ") &&
                 !strstr(rx + nl + 3, " - "))
            bfmt(o, "%s -= %s;", an, rx + nl + 3);
        else
            bfmt(o, "%s = %s;", an, rx);
        return o->ok;
    }
    /* m[[k]] <- e, xs[i] <- e */
    if (!nm) return false;
    bool dbl = ne + 1 < lb && ne[1] == '[';
    const char *cl = matchClose(ne, lb);
    if (!cl) return false;
    const char *ia = ne + (dbl ? 2 : 1), *ib = cl - (dbl ? 1 : 0);
    char kx[700], kt[80] = "";
    if (!xlArg(ia, ib, kx, sizeof(kx), kt, sizeof(kt))) return false;
    if (!xlArg(ra, rb, rx, sizeof(rx), rt, sizeof(rt)) || strchr(rt, '?') || strchr(rt, '*')) return false;
    if (nm->isMap) {
        if (!strcmp(nm->vtype, "Real")) realLit(rx, sizeof(rx));
        bfmt(o, "%s[%s] = %s;", an, kx, rx);
        return o->ok;
    }
    if (isListTy(nm->type)) {
        if (!strcmp(nm->type, "Real[]")) realLit(rx, sizeof(rx));
        bfmt(o, "%s[", an);
        minusOne(o, kx);
        bfmt(o, "] = %s;", rx);
        return o->ok;
    }
    return false;
}

/* `cat(a, b, "\n")` */
static bool xlCat(RBuf *o, const char *a, const char *b) {
    const char *pa[24], *pb[24], *after;
    int n = callArgs(a + 3, b, pa, pb, 24, &after);
    if (n < 0 || skipSp(after, b) != b) return false;
    const char *sepA = "\" \"", *sepB = sepA + 3;
    int last = -1;
    for (int i = 0; i < n; i++) {
        const char *na, *ne, *va;
        if (namedArg(pa[i], pb[i], &na, &ne, &va)) {
            if (!spanIs(na, ne, "sep") || !strLit(va, pb[i])) return false;
            sepA = va;
            sepB = pb[i];
        } else
            last = i;
    }
    RPieces ps = {.n = 0, .ok = true};
    int pos = 0;
    for (int i = 0; i < n; i++) {
        const char *na, *ne, *va;
        if (namedArg(pa[i], pb[i], &na, &ne, &va)) continue;
        /* the space before a closing "\n" is cat's, not the line's */
        bool nl = i == last && spanIs(pa[i], pb[i], "\"\\n\"");
        if (pos++ && !nl) litInside(&ps, sepA, sepB - 1);
        if (!argPieces(&ps, pa[i], pb[i])) return false;
    }
    if (!ps.ok) return false;
    bool line = false;
    if (ps.n && ps.p[ps.n - 1].lit) {
        RPiece *p = &ps.p[ps.n - 1];
        size_t l = strlen(p->t);
        if (l >= 2 && p->t[l - 2] == '\\' && p->t[l - 1] == 'n' && (l < 3 || p->t[l - 3] != '\\')) {
            p->t[l - 2] = '\0';
            line = true;
            if (!p->t[0]) ps.n--;
        }
    }
    bfmt(o, "fx { %s(", line ? "println" : "print");
    if (!ps.n) bput(o, "\"\"");
    for (int i = 0; i < ps.n; i++) {
        if (i) bput(o, ", ");
        if (ps.p[i].lit) bfmt(o, "\"%s\"", ps.p[i].t);
        else bput(o, ps.p[i].t);
    }
    bput(o, "); }");
    return o->ok;
}

static bool wholeCall(const char *a, const char *b, const char *name) {
    size_t l = strlen(name);
    if (!callAt(a, a, b, name)) return false;
    const char *cl = matchClose(a + l, b);
    return cl && cl == b - 1;
}

static bool xlStmt(RBuf *o, const char *a, const char *b) {
    trim(&a, &b);
    while (b > a && b[-1] == ';') {
        b--;
        trim(&a, &b);
    }
    if (a >= b) return true;
    if (spanIs(a, b, "next")) {
        bput(o, "continue;");
        return o->ok;
    }
    if (spanIs(a, b, "break")) {
        bput(o, "break;");
        return o->ok;
    }
    if (startsWord(a, b, "return")) {
        const char *c = skipSp(a + 6, b);
        if (c >= b || *c != '(' || matchClose(c, b) != b - 1) return false;
        char x[1400], xt[80] = "";
        if (!xlArg(c + 1, b - 1, x, sizeof(x), xt, sizeof(xt))) return false;
        bfmt(o, "ret %s;", x);
        return o->ok;
    }
    if (startsWord(a, b, "if") || startsWord(a, b, "for") || startsWord(a, b, "while")) {
        const char *rest;
        if (!xlHead(o, a, b, &rest)) return false;
        rest = skipSp(rest, b);
        if (rest >= b) return false;
        const char *ba = rest, *bb = b;
        if (*rest == '{') {
            if (matchClose(rest, b) != b - 1) return false;
            ba = rest + 1;
            bb = b - 1;
        }
        if (hasWord(ba, bb, "else")) return false;
        bput(o, " { ");
        if (!xlStmts(o, ba, bb)) return false;
        bput(o, " }");
        return o->ok;
    }
    if (wholeCall(a, b, "cat")) return xlCat(o, a, b);
    if (wholeCall(a, b, "print")) {
        char x[1400], xt[80] = "";
        if (!xlArg(a + 6, b - 1, x, sizeof(x), xt, sizeof(xt))) return false;
        bfmt(o, "fx { println(%s); }", x);
        return o->ok;
    }
    int al;
    const char *as = topAssign(a, b, &al);
    if (as) return xlAssign(o, a, as, al, b);
    return false;
}

static bool xlStmts(RBuf *o, const char *a, const char *b) {
    if (pscalStackLow()) return false;
    const char *pa[16], *pb[16];
    int n = splitAt(a, b, ';', pa, pb, 16);
    if (n < 1) return false;
    size_t start = o->u;
    for (int i = 0; i < n; i++) {
        if (pa[i] >= pb[i]) continue;
        if (o->u > start) bput(o, " ");
        if (!xlStmt(o, pa[i], pb[i])) return false;
    }
    return o->ok && o->u > start;
}

/* `for (x in xs)`'s range: `1:n` is `1..n + 1` */
static bool xlRange(RBuf *o, const char *a, const char *b, char *et, size_t en) {
    trim(&a, &b);
    char x[700], xt[80] = "", y[700], yt[80] = "";
    const char *pa[4], *pb[4], *after;
    if (callAt(a, a, b, "seq_along")) {
        if (callArgs(a + 9, b, pa, pb, 4, &after) != 1 || after != b) return false;
        if (!xlArg(pa[0], pb[0], x, sizeof(x), xt, sizeof(xt))) return false;
        bfmt(o, "1..length(%s) + 1", x);
        setTy(et, en, "Int");
        return o->ok;
    }
    if (callAt(a, a, b, "seq_len")) {
        if (callArgs(a + 7, b, pa, pb, 4, &after) != 1 || after != b) return false;
        if (!xlArg(pa[0], pb[0], x, sizeof(x), xt, sizeof(xt))) return false;
        bfmt(o, "1..%s + 1", x);
        setTy(et, en, "Int");
        return o->ok;
    }
    int n = splitAt(a, b, ':', pa, pb, 4);
    if (n == 2) {
        if (!xlArg(pa[0], pb[0], x, sizeof(x), xt, sizeof(xt)) || !xlArg(pa[1], pb[1], y, sizeof(y), yt, sizeof(yt)))
            return false;
        if (intLit(y)) bfmt(o, "%s..%ld", x, hintPlus(strtol(y, NULL, 10), 1));
        else bfmt(o, "%s..%s + 1", x, y);
        setTy(et, en, "Int");
        return o->ok;
    }
    if (n != 1 || !xlArg(a, b, x, sizeof(x), xt, sizeof(xt))) return false;
    if (strchr(xt, '*') || strchr(xt, '?')) return false;
    bput(o, x);
    if (isMapTy(xt)) return false;
    elemOf(xt, et, en);
    return o->ok;
}

/* `if (c)`, `while (c)`, `for (x in xs)`; *rest past the `)` */
static bool xlHead(RBuf *o, const char *a, const char *b, const char **rest) {
    const char *c = a;
    int kind;
    if (startsWord(c, b, "if")) {
        kind = 0;
        c += 2;
    } else if (startsWord(c, b, "while")) {
        kind = 1;
        c += 5;
    } else if (startsWord(c, b, "for")) {
        kind = 2;
        c += 3;
    } else
        return false;
    c = skipSp(c, b);
    if (c >= b || *c != '(') return false;
    const char *cl = matchClose(c, b);
    if (!cl) return false;
    *rest = cl + 1;
    if (kind == 2) {
        const char *na = skipSp(c + 1, cl), *ne = rNameEnd(na, cl);
        if (ne == na) return false;
        const char *in = skipSp(ne, cl);
        if (!startsWord(in, cl, "in")) return false;
        char an[48], et[80] = "";
        aeName(na, ne, an, sizeof(an));
        bfmt(o, "loop %s in ", an);
        return xlRange(o, in + 2, cl, et, sizeof(et));
    }
    char x[1400], xt[80] = "";
    if (!xlArg(c + 1, cl, x, sizeof(x), xt, sizeof(xt))) return false;
    if (xt[0] && strcmp(xt, "Bool") != 0) return false;
    bfmt(o, "%s %s", kind ? "while" : "if", x);
    return o->ok;
}

/* ---- the names of the program ---- */

static void noteType(RName *nm, const char *t) {
    if (!nm || !t || !t[0]) return;
    if (!strncmp(t, "Map", 3)) {
        nm->isMap = true;
        char vt[64];
        mapValOf(t, vt, sizeof(vt));
        widen(nm->vtype, sizeof(nm->vtype), vt);
        return;
    }
    widen(nm->type, sizeof(nm->type), t);
}

static void noteDecls(int line, const char *a, const char *b) {
    if (pscalStackLow()) return;
    if (a >= b) return;
    g_line = line;
    char x[2000], xt[80];
    /* Aether's `let`, on a line mended */
    if (startsWord(a, b, "let")) {
        const char *c = skipSp(a + 3, b);
        if (c < b && *c == '(') {
            const char *na = skipSp(c + 1, b), *ne = rNameEnd(na, b);
            if (ne == na) return;
            const char *eq = strchr(ne, '=');
            if (!eq || eq >= b) return;
            const char *r = skipSp(eq + 1, b);
            RName *nm = addName(na, (size_t)(ne - na), line);
            if (!nm) return;
            if (startsWith(r, b, "try_parse_int(")) noteType(nm, "Int");
            else if (startsWith(r, b, "try_parse_real(")) noteType(nm, "Real");
            else return;
            nm->parsed = true;
            return;
        }
        const char *na = c, *ne = rNameEnd(na, b);
        if (ne == na) return;
        RName *nm = addName(na, (size_t)(ne - na), line);
        const char *s = skipSp(ne, b);
        if (s < b && *s == ':') {
            int al;
            const char *eq = topAssign(s + 1, b, &al);
            if (!eq) return;
            const char *ta = s + 1, *te = eq;
            trim(&ta, &te);
            char t[80];
            snprintf(t, sizeof(t), "%.*s", (int)(te - ta), ta);
            noteType(nm, t);
            return;
        }
        if (s < b && *s == '=') {
            const char *r = s + 1, *e = b;
            if (e > r && e[-1] == ';') e--;
            xt[0] = '\0';
            if (xlArg(r, e, x, sizeof(x), xt, sizeof(xt))) noteType(nm, xt);
        }
        return;
    }
    /* `loop x in xs {` and `for (x in xs) {` */
    bool isLoop = startsWord(a, b, "loop"), isFor = startsWord(a, b, "for");
    if (isLoop || isFor) {
        const char *c = skipSp(a + (isLoop ? 4 : 3), b), *e = b;
        if (isFor) {
            if (c >= b || *c != '(') return;
            e = matchClose(c, b);
            if (!e) return;
            c = skipSp(c + 1, e);
        } else {
            if (e > c && e[-1] == '{') e--;
        }
        const char *ne = rNameEnd(c, e);
        if (ne == c) return;
        const char *in = skipSp(ne, e);
        if (!startsWord(in, e, "in")) return;
        RName *nm = addName(c, (size_t)(ne - c), line);
        char et[80] = "", rx[1400];
        RBuf rb;
        binit(&rb, rx, sizeof(rx));
        const char *ra = in + 2, *rb2 = e;
        trim(&ra, &rb2);
        if (isLoop) {
            const char *dots = NULL;
            int d = 0;
            for (const char *q = ra; q + 1 < rb2; q++) {
                if (*q == '(' || *q == '[') d++;
                else if (*q == ')' || *q == ']') d--;
                else if (!d && q[0] == '.' && q[1] == '.') {
                    dots = q;
                    break;
                }
            }
            if (dots) snprintf(et, sizeof(et), "Int");
            else {
                xt[0] = '\0';
                if (xlArg(ra, rb2, x, sizeof(x), xt, sizeof(xt))) elemOf(xt, et, sizeof(et));
                if (!strcmp(xt, "Map")) et[0] = '\0';
            }
        } else
            xlRange(&rb, ra, rb2, et, sizeof(et));
        noteType(nm, et);
        return;
    }
    /* `if (c) m[[k]] <- 0`: the statement after the head */
    if (startsWord(a, b, "if") || startsWord(a, b, "while")) {
        const char *c = skipSp(a + (*a == 'i' ? 2 : 5), b);
        const char *cl = c < b && *c == '(' ? matchClose(c, b) : NULL;
        if (!cl) return;
        const char *r = skipSp(cl + 1, b), *e = b;
        if (r < e && *r == '{') {
            if (matchClose(r, e) != e - 1) return;
            r++;
            e--;
        }
        const char *pa[8], *pb[8];
        int n = splitAt(r, e, ';', pa, pb, 8);
        for (int i = 0; i < n; i++)
            if (pa[i] < pb[i]) noteDecls(line, pa[i], pb[i]);
        return;
    }
    /* `x <- e`, `m[[k]] <- e`, Aether's `m[k] = e;` */
    int al;
    const char *as = topAssign(a, b, &al);
    if (!as) return;
    const char *la = a, *lb = as;
    trim(&la, &lb);
    if (!lvalue(la, lb)) return;
    const char *ne = rNameEnd(la, lb);
    const char *ra = as + al, *rb = b;
    trim(&ra, &rb);
    while (rb > ra && rb[-1] == ';') rb--;
    if (startsWord(ra, rb, "function")) return;
    if (ne == lb) {
        RName *nm = addName(la, (size_t)(ne - la), line);
        if (!nm) return;
        const char *ma, *me;
        bool isMin;
        if (bestOf(ra, rb, &ma, &me, &isMin)) {
            noteType(nm, "Text");
            return;
        }
        char fop[4];
        const char *fa, *fb;
        if (filterOf(ra, rb, &ma, &me, fop, sizeof(fop), &fa, &fb)) {
            noteType(nm, "Text[]");
            return;
        }
        xt[0] = '\0';
        if (!xlArg(ra, rb, x, sizeof(x), xt, sizeof(xt))) return;
        if (!strcmp(xt, "Int?") || !strcmp(xt, "Real?")) {
            xt[strlen(xt) - 1] = '\0';
            nm->parsed = true;
        }
        if (strchr(xt, '*')) return;
        noteType(nm, xt);
        return;
    }
    /* an index: a map's when the name is one, or the key is Text */
    RName *nm = findName(la, (size_t)(ne - la));
    if (!nm) return;
    bool dbl = ne + 1 < lb && ne[1] == '[';
    const char *cl = matchClose(ne, lb);
    if (!cl) return;
    char kx[700], kt[80] = "";
    if (!xlArg(ne + (dbl ? 2 : 1), cl - (dbl ? 1 : 0), kx, sizeof(kx), kt, sizeof(kt))) kt[0] = '\0';
    if (nm->isMap || !strcmp(kt, "Text") || (dbl && !isListTy(nm->type))) {
        nm->isMap = true;
        xt[0] = '\0';
        if (xlArg(ra, rb, x, sizeof(x), xt, sizeof(xt)) && !strchr(xt, '*') && !strchr(xt, '?'))
            widen(nm->vtype, sizeof(nm->vtype), xt);
    }
}

static void buildNames(void) {
    unsigned long sum = srcSum(g_src);
    if (sum == g_namesSum) return;
    g_nrn = 0;
    int n = lineCount(g_src);
    /* twice: a map's value type comes from lines below its `list()` */
    for (int pass = 0; pass < 2; pass++)
        for (int l = 1; l <= n; l++) {
            const char *a, *b;
            if (lineCode(g_src, l, &a, &b)) noteDecls(l, a, b);
        }
    g_namesSum = sum;
}

/* ---- the other R lines ---- */

static int formItems(unsigned forms, const char **items) {
    int n = 0;
    if (forms & (RF_ASSIGN | RF_EQ))
        items[n++] = "`x <- e` is `let x: T = e;` the first time, with its type, and `x = e;` after "
                     "(`x += 1;` for `x <- x + 1`)";
    if (forms & RF_C) items[n++] = "`c(a, b)` is `[a, b]`, and `c(xs, x)` is `xs + [x]`";
    if (forms & RF_LIST) items[n++] = "`list()` is `{}` with a `Map[Text, T]` type";
    if (forms & RF_DBL) items[n++] = "`m[[k]]` is `m[k]`, and `is.null(m[[k]])` is `!has(m, k)`";
    if (forms & RF_FOR) items[n++] = "`for (x in xs) {` is `loop x in xs {`, and `1:n` is `1..n + 1`";
    if (forms & RF_NEXT) items[n++] = "`next` is `continue;`";
    if (forms & RF_IF1) items[n++] = "`if (c) s` is `if c { s; }`";
    if (forms & RF_SPLIT) items[n++] = "`strsplit(s, \",\")[[1]]` is `split(s, \",\")`";
    if (forms & RF_TRIM) items[n++] = "`trimws(s)` is `trim(s)`";
    if (forms & RF_PARSE)
        items[n++] = "`n <- as.integer(s)` tested with `is.na(n)` is `let (n, nOk) = try_parse_int(s);` tested "
                     "with `!nOk` (`as.numeric`: `try_parse_real`)";
    if (forms & RF_NAMES)
        items[n++] = "`names(m)` is `keys(m)`, `unlist(m)` is `values(m)`, and `sort(xs)` is `sorted(xs)`";
    if (forms & RF_WHICH)
        items[n++] = "`names(which.max(unlist(m)))` is a loop over `keys(m)` that keeps the key of the largest value";
    if (forms & (RF_CAT | RF_PRINT)) items[n++] = "`cat(a, b, \"\\n\")` is `fx { println(a, \" \", b); }`";
    if (forms & RF_FMT)
        items[n++] = "`sprintf(\"%s: %.2f\", a, x)` is `a + \": \" + format_float(x, 2)`, and `paste0(a, b)` is "
                     "`a + b`";
    if (forms & RF_BOOL) items[n++] = "`TRUE` is `true`";
    if (forms & RF_LEN) items[n++] = "`nchar(s)` is `length(s)`";
    if (forms & RF_COMMENT) items[n++] = "a comment starts with `//`";
    if (forms & RF_LIB) items[n++] = "`library(...)` is left out";
    return n;
}

static void restNote(int skipFrom, int skipTo, char *note, size_t n) {
    unsigned forms = 0;
    int count = 0, first = 0, last = 0;
    int nl = lineCount(g_src);
    note[0] = '\0';
    for (int l = 1; l <= nl; l++) {
        if (l >= skipFrom && l <= skipTo) continue;
        unsigned f = rFormsOf(l);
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
    RBuf nb;
    binit(&nb, note, n);
    bfmt(&nb, " %d more lines, %d to %d, are still R, and the build tells them one at a time: in Aether, ", count,
         first, last);
    for (int i = 0; i < ni; i++) {
        size_t before = nb.u;
        bfmt(&nb, "%s%s", i ? "; " : "", items[i]);
        if (!nb.ok || nb.u > 1500) {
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

static const char *withRest(char *hint, size_t hn, int skipFrom, int skipTo) {
    char note[1700];
    unsigned long sum = srcSum(g_src);
    note[0] = '\0';
    if (g_noteSum != sum) restNote(skipFrom, skipTo, note, sizeof(note));
    if (note[0]) g_noteSum = sum;
    size_t l = strlen(hint);
    if (note[0] && l + strlen(note) + 1 < hn) snprintf(hint + l, hn - l, "%s", note);
    return hint;
}

/* ---- blocks and statements over lines ---- */

static int braceEnd(int line) {
    int n = lineCount(g_src), d = 0;
    for (int l = line; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b)) continue;
        for (const char *c = a; c < b; c++) {
            const char *le = litEnd(c, b);
            if (le) {
                c = le;
                continue;
            }
            if (*c == '{') d++;
            else if (*c == '}' && --d == 0 && l > line) return l;
        }
    }
    return 0;
}

/* the open `(` and `[` of [a, b) */
static int openDepth(const char *a, const char *b) {
    int d = 0;
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(q, b);
        if (le) {
            q = le;
            continue;
        }
        if (*q == '(' || *q == '[') d++;
        else if (*q == ')' || *q == ']') d--;
    }
    return d;
}

/* a line that ends on an operator or a comma goes on */
static bool goesOn(const char *a, const char *b) {
    if (a >= b) return false;
    char c = b[-1];
    return c == ',' || c == '+' || c == '*' || c == '/' || c == '&' || c == '|' ||
           (b - a >= 2 && b[-2] == '<' && b[-1] == '-');
}

/* A statement from `line` over the lines its brackets hold open, joined. */
static bool joinStmt(int line, char *buf, size_t n, const char **a, const char **b, int *last) {
    const char *x, *y;
    if (!lineCode(g_src, line, &x, &y)) return false;
    int d = openDepth(x, y);
    bool on = goesOn(x, y);
    *last = line;
    if (d <= 0 && !on) {
        *a = x;
        *b = y;
        return d == 0;
    }
    RBuf jb;
    binit(&jb, buf, n);
    bputn(&jb, x, (size_t)(y - x));
    int nl = lineCount(g_src), l = line;
    while ((d > 0 || on) && l < nl && l - line < 12) {
        l++;
        if (!lineCode(g_src, l, &x, &y) || x >= y) continue;
        if (!(jb.u && (buf[jb.u - 1] == '(' || buf[jb.u - 1] == '['))) bput(&jb, " ");
        bputn(&jb, x, (size_t)(y - x));
        d += openDepth(x, y);
        on = goesOn(x, y);
    }
    if (d != 0 || on || !jb.ok) return false;
    *a = buf;
    *b = buf + jb.u;
    *last = l;
    return true;
}

/* An Aether line, mended: none of R's forms and Aether's end. */
static bool aetherLine(int l, const char *a, const char *b) { return !rFormsOf(l) && a < b && b[-1] == ';'; }

/* A block from `h` (a header) to its `}` alone, at most four lines inside,
 * in Aether's words: appends it to o and returns the `}`'s line, or 0. */
static int joinBlock(RBuf *o, int h) {
    int e = braceEnd(h);
    const char *ea, *eb, *ha, *hb;
    if (e <= h + 1 || e > h + 5 || !lineCode(g_src, e, &ea, &eb) || !spanIs(ea, eb, "}")) return 0;
    if (!lineCode(g_src, h, &ha, &hb) || hb <= ha || hb[-1] != '{') return 0;
    char hs[1400];
    RBuf hbuf;
    binit(&hbuf, hs, sizeof(hs));
    const char *rest;
    int saved = g_line;
    g_line = h;
    if (startsWord(ha, hb, "if") || startsWord(ha, hb, "for") || startsWord(ha, hb, "while")) {
        if (!xlHead(&hbuf, ha, hb, &rest) || skipSp(rest, hb) != hb - 1) {
            g_line = saved;
            return 0;
        }
    } else if (startsWord(ha, hb, "loop") && !rFormsOf(h)) {
        const char *x = ha, *y = hb - 1;
        trim(&x, &y);
        bputn(&hbuf, x, (size_t)(y - x));
    } else {
        g_line = saved;
        return 0;
    }
    char bs[1800];
    RBuf bb;
    binit(&bb, bs, sizeof(bs));
    for (int l = h + 1; l < e; l++) {
        const char *x, *y;
        if (!lineCode(g_src, l, &x, &y)) break;
        if (x >= y) continue;
        if (bb.u) bput(&bb, " ");
        if (aetherLine(l, x, y)) {
            bputn(&bb, x, (size_t)(y - x));
            continue;
        }
        if (y[-1] == '{' || *x == '}' || openDepth(x, y) != 0) {
            g_line = saved;
            return 0;
        }
        g_line = l;
        if (!xlStmts(&bb, x, y)) {
            g_line = saved;
            return 0;
        }
    }
    g_line = saved;
    if (!hbuf.ok || !bb.ok || !bb.u) return 0;
    bfmt(o, "%s { %s }", hs, bs);
    return o->ok ? e : 0;
}

/* the header of the short block that holds `line`, or 0 */
static int blockOf(int line) {
    for (int h = line - 1; h >= 1 && h >= line - 4; h--) {
        const char *x, *y;
        if (!lineCode(g_src, h, &x, &y) || x >= y) continue;
        if (y[-1] == '{') return braceEnd(h) > line ? h : 0;
        if (*x == '}') return 0;
    }
    return 0;
}

/* ---- a line ---- */

static const char *told(char *hint, size_t hn, int from, int to, const char *out) {
    if (to > from) snprintf(hint, hn, "this is R: in Aether lines %d to %d are `%s`.", from, to, out);
    else snprintf(hint, hn, "this is R: in Aether the line is `%s`.", out);
    return withRest(hint, hn, from, to);
}

static const char *rHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line <= 0 || !looksLikeR(src)) return NULL;
    g_src = src;
    buildNames();
    g_line = line;
    const char *ls = lineAt(src, line), *a, *b;
    if (!ls || !lineCode(src, line, &a, &b)) return NULL;
    char *hint = g_rHint;
    size_t hn = sizeof(g_rHint);
    const char *x = ls, *y = lineEnd(ls);
    trim(&x, &y);
    if (x < y && *x == '#') {
        const char *t = x;
        while (t < y && *t == '#') t++;
        t = skipSp(t, y);
        char out[700];
        snprintf(out, sizeof(out), "// %.*s", (int)(y - t), t);
        return told(hint, hn, line, line, out);
    }
    if (a >= b) return NULL;
    if (wholeCall(a, b, "library") || wholeCall(a, b, "require")) {
        snprintf(hint, hn, "this is R: Aether's builtins need no library, so leave out the line.");
        return withRest(hint, hn, line, line);
    }
    char out[2600];
    RBuf o;
    binit(&o, out, sizeof(out));
    unsigned forms = rFormsOf(line);
    /* a header: `for (x in xs) {`, `if (c) {`, `} else if (c) {` */
    if (b[-1] == '{') {
        const char *c = a;
        bool closeFirst = false;
        if (*c == '}') {
            closeFirst = true;
            c = skipSp(c + 1, b);
            if (!startsWord(c, b, "else")) return NULL;
            c = skipSp(c + 4, b);
            if (!startsWord(c, b, "if")) return NULL;
            bput(&o, "} else ");
        }
        const char *rest;
        if (!startsWord(c, b, "if") && !startsWord(c, b, "for") && !startsWord(c, b, "while")) return NULL;
        size_t hs = o.u;
        if (!closeFirst) {
            int span = joinBlock(&o, line);
            if (span) return told(hint, hn, line, span, out);
            o.u = hs;
            out[hs] = '\0';
            o.ok = true;
        }
        if (!xlHead(&o, c, b, &rest) || skipSp(rest, b) != b - 1) return NULL;
        bput(&o, " {");
        if (!o.ok || spanIs(a, b, out)) return NULL;
        return told(hint, hn, line, line, out);
    }
    if (!forms) return NULL;
    /* a line in a short block: the block whole */
    int h = blockOf(line);
    if (h) {
        int span = joinBlock(&o, h);
        if (span) return told(hint, hn, h, span, out);
        binit(&o, out, sizeof(out));
    }
    /* a statement, over several lines whole */
    int last = line;
    if (!joinStmt(line, g_join, sizeof(g_join), &a, &b, &last)) return NULL;
    if (!xlStmts(&o, a, b) || !o.ok || !out[0] || spanIs(a, b, out)) return NULL;
    return told(hint, hn, line, last, out);
}

const char *aetherRLineHint(int line) {
    hintLinesReset();
    const char *src = aetherGetLastSource();
    unsigned long sum = src ? srcSum(src) : 0;
    /* a second error on the line: its own hint, not the same words again */
    if (sum && sum == g_lastSum && line == g_lastLine) return NULL;
    const char *h = rHint(line);
    g_src = NULL;
    if (h && !aetherStderrMuted()) {
        g_lastSum = sum;
        g_lastLine = line;
    }
    return h;
}

/* The engine's "identifier 'x' not in scope." on an R program, `cat` or
 * `paste0` at the end of a walk (a walk-ahead of a model tester's R series,
 * 2026-12-07: `cat("best:", best, "\n")` was told nothing): the next line that
 * names x, told whole and reported here, or nothing more when that line was
 * told already; false leaves it to the engine. The engine asks once per name
 * and line, in the program's order. */
bool aetherRNotInScope(const char *ident) {
    static PSCAL_THREAD_LOCAL unsigned long sum0;
    static PSCAL_THREAD_LOCAL char seen[16][64];
    static PSCAL_THREAD_LOCAL int seenLine[16];
    static PSCAL_THREAD_LOCAL int nSeen;
    const char *src = aetherGetLastSource();
    if (!ident || !*ident || !src) return false;
    unsigned long sum = srcSum(src);
    if (sum != sum0) {
        sum0 = sum;
        nSeen = 0;
    }
    if (!looksLikeR(src)) return false;
    int after = 0, slot = -1;
    for (int i = 0; i < nSeen; i++)
        if (!strcmp(seen[i], ident)) {
            after = seenLine[i];
            slot = i;
        }
    size_t il = strlen(ident);
    int n = lineCount(src), found = 0;
    for (int l = after + 1; l <= n && !found; l++) {
        const char *a, *b;
        if (!lineCode(src, l, &a, &b)) continue;
        for (const char *q = a; q < b; q++) {
            const char *le = litEnd(q, b);
            if (le) {
                q = le;
                continue;
            }
            if ((q == a || !wordCh(q[-1])) && (size_t)(b - q) >= il && !strncmp(q, ident, il) &&
                (q + il == b || !wordCh(q[il]))) {
                found = l;
                break;
            }
        }
    }
    if (!found) return false;
    if (slot < 0 && nSeen < 16 && il < sizeof(seen[0])) {
        slot = nSeen++;
        snprintf(seen[slot], sizeof(seen[slot]), "%s", ident);
    }
    if (slot >= 0) seenLine[slot] = found;
    /* a second name on a line already told whole: nothing more to say */
    if (found == g_lastLine && sum == g_lastSum) return true;
    const char *h = aetherRLineHint(found);
    if (!h) return false;
    char detail[4000];
    snprintf(detail, sizeof(detail), "identifier '%.60s' not in scope.\nhint: %s", ident, h);
    aetherSemanticReportCoded("SCOPE-001", "scope", found, detail, 1);
    return true;
}
