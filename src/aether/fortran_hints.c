/* Fortran lines in Aether's words.
 *
 * A hurried model with Fortran habits writes `program orders` with
 * `implicit none`, `!` comments, its declarations first
 * (`integer :: i, j, nc`, `character(len=20) :: names(50)`), texts set one
 * by one as `lines(1) = "ana,3,2.50"`, parallel arrays searched by a
 * `do j = 1, nc` loop that `exit`s, `index` and substrings to take a line
 * apart, `read(field, *, iostat=ios) qty`, `.or.` and `/=`, `cycle`, and
 * `write(*, '(A, ": ", I0, F0.2)')`, and counts from 1 (a model tester's
 * Fortran series, round 1276, 2026-12-09). The build said only that two
 * expressions on one line need an operator between them.
 *
 * aetherFortranLineHint(line) tells a parse error's line as Aether writes
 * it, then the next few lines that are still Fortran, and closes with the
 * count, range and forms of the rest. The whole program is planned at once:
 * a declaration keeps the names that need a declaration at the top, a `do`
 * variable that indexes an array counts from 0 (and a comparison with it
 * after a search loop is moved by one), an element set right after its
 * count grows is an append, the `index` positions and substrings of one
 * line are a `split`, and a `read` with `iostat` is a `try_parse_*` whose
 * `Ok` stands for the status. NULL when the program is not plainly Fortran,
 * or when no line near the error is one this file can write. */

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
#include <strings.h>

/* ---- text helpers ---- */

typedef struct {
    char *s;
    size_t n, u;
    bool ok;
} FBuf;

static void fputn(FBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) { b->ok = false; return; }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void fput(FBuf *b, const char *s) { fputn(b, s, strlen(s)); }

static void fputf(FBuf *b, const char *fmt, ...) {
    char tmp[1600];
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= sizeof(tmp)) { b->ok = false; return; }
    fput(b, tmp);
}

static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }

static void trimSp(const char **a, const char **b) {
    while (*a < *b && (**a == ' ' || **a == '\t')) (*a)++;
    while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t' || (*b)[-1] == '\r')) (*b)--;
}

static const char *lineEnd(const char *ls) {
    const char *e = strchr(ls, '\n');
    return e ? e : ls + strlen(ls);
}

static const char *lineAt(const char *src, int line) { return hintLineAt(src, line); }

/* [a, b) begins with the word w (lower case), in any case */
static bool kw(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    if ((size_t)(b - a) < wl || strncasecmp(a, w, wl) != 0) return false;
    return a + wl == b || !wordCh(a[wl]);
}

static bool spanIsCI(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) == wl && strncasecmp(a, w, wl) == 0;
}

static const char *skipSp(const char *a, const char *b) {
    while (a < b && (*a == ' ' || *a == '\t')) a++;
    return a;
}

static bool isIdent(const char *a, const char *b) {
    if (a >= b || isdigit((unsigned char)*a)) return false;
    for (const char *c = a; c < b; c++)
        if (!wordCh(*c)) return false;
    return true;
}

static bool isIntLit(const char *a, const char *b, long *v) {
    const char *c = a;
    bool neg = false;
    if (c < b && *c == '-') { neg = true; c++; }
    if (c >= b) return false;
    long n = 0;
    for (; c < b; c++) {
        if (!isdigit((unsigned char)*c)) return false;
        n = n * 10 + (*c - '0');
        if (n > 100000000) return false;
    }
    if (v) *v = neg ? -n : n;
    return true;
}

/* the end of a Fortran text that opens at c: `''` is a quote inside `'...'` */
static const char *qEnd(const char *c, const char *b) {
    char q = *c;
    for (const char *p = c + 1; p < b; p++)
        if (*p == q) {
            if (p + 1 < b && p[1] == q) { p++; continue; }
            return p;
        }
    return NULL;
}

/* the `)` that closes the `(` at open, or NULL */
static const char *closeParen(const char *open, const char *b) {
    int d = 0;
    for (const char *q = open; q < b; q++) {
        if (*q == '\'' || *q == '"') {
            const char *e = qEnd(q, b);
            if (!e) return NULL;
            q = e;
            continue;
        }
        if (*q == '(') d++;
        else if (*q == ')' && --d == 0) return q;
    }
    return NULL;
}

/* the top-level pieces of [a, b) between commas */
static int splitArgs(const char *a, const char *b, const char **pa, const char **pb, int max) {
    int n = 0, d = 0;
    const char *s = a;
    for (const char *q = a; q <= b; q++) {
        if (q < b && (*q == '\'' || *q == '"')) {
            const char *e = qEnd(q, b);
            if (!e) return -1;
            q = e;
            continue;
        }
        if (q < b && (*q == '(' || *q == '[')) d++;
        else if (q < b && (*q == ')' || *q == ']')) d--;
        else if (q == b || (*q == ',' && d == 0)) {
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

/* a top-level `=` that assigns (not `==`, `/=`, `<=`, `>=`, `=>`) */
static const char *assignEq(const char *a, const char *b) {
    int d = 0;
    for (const char *q = a; q < b; q++) {
        if (*q == '\'' || *q == '"') {
            const char *e = qEnd(q, b);
            if (!e) return NULL;
            q = e;
            continue;
        }
        if (*q == '(' || *q == '[') d++;
        else if (*q == ')' || *q == ']') d--;
        else if (*q == '=' && d == 0) {
            char p = q > a ? q[-1] : ' ', n = q + 1 < b ? q[1] : ' ';
            if (p == '=' || p == '/' || p == '<' || p == '>' || p == '!' || n == '=' || n == '>') continue;
            return q;
        }
    }
    return NULL;
}

/* ---- the program's lines ---- */

enum {
    FL_BLANK, FL_COMMENT, FL_AETH, FL_PROGRAM, FL_IMPLICIT, FL_DECL, FL_DO, FL_DOWHILE, FL_ENDDO,
    FL_IFTHEN, FL_ELSEIF, FL_ELSE, FL_ENDIF, FL_IFONE, FL_CYCLE, FL_EXIT, FL_STOP, FL_ASSIGN,
    FL_READ, FL_WRITE, FL_ENDPROG, FL_OTHER
};

enum { ID_NONE, ID_SEARCH_DO, ID_SEARCH_IF, ID_SEARCH_END, ID_POS, ID_FIELD };

typedef struct {
    int kind;
    const char *a, *b;   /* the code, trimmed, its comment cut off */
    const char *ca, *cb; /* a `!` comment's text, or ca NULL */
    int opener, closer;  /* block links */
    int parent;          /* the block opener around the line, 0 at the top */
    const char *va, *vb, *fa, *fb, *ta, *tb; /* DO: v = from, to */
    bool step;
    const char *xa, *xb; /* IF, ELSEIF, DO WHILE: the condition */
    const char *sa, *sb; /* IF: the statement after the condition */
    const char *la, *lb, *ra, *rb; /* ASSIGN: left and right */
    int idiom;
    int posOrd;          /* ID_POS: the comma it finds, 1 for the first */
    int posLast;         /* ID_POS: the last of its split */
    int field;           /* ID_FIELD: the field it takes, from 0 */
    int splitHead;       /* ID_POS, ID_FIELD: the split's first line */
    int searchDo;        /* ID_SEARCH_*: the `do` line */
} FLine;

enum { FK_NONE, FK_INT, FK_REAL, FK_BOOL, FK_TEXT };

typedef struct {
    char name[40];
    int k;
    bool arr;
    long size;
    int declLine;
    bool aeth;      /* declared by an Aether `let` already */
    bool loopVar;
    bool idxUse, otherUse;
    bool readT, pos, iostat, search;
    int firstSet;   /* the first plain assignment */
    bool needTop;   /* not declared, and set in one block, used outside it */
    bool keep;      /* its declaration stays, as a `let` */
    bool shifted;   /* a `do` variable counted from 0 */
    bool allAppend; /* every element set is an append */
    int appends;
} FVar;

#define FMAXV 160

typedef struct {
    const char *src;
    int n;
    FLine *L;
    FVar v[FMAXV];
    int nv;
    bool header;    /* a `program` line or an Aether `fn` */
    int mainLine;   /* the line that opens `fn main()` when there is no header */
    int endProg;
    int lastDecl;
    char parts[16];
    char skipVar[40];
    unsigned forms;
    /* notes, said once */
    bool nLoop, nSplit, nRead, nApp, nSearch, nCmp, nFmt, nDecl, nTrim;
    char loopV[40], loopA[48], splitS[96], readV[40], appA[40], searchV[40], cmpTxt[120], declTxt[200];
} FCtx;

static FVar *findV(FCtx *cx, const char *a, const char *b) {
    size_t n = (size_t)(b - a);
    for (int i = 0; i < cx->nv; i++)
        if (strlen(cx->v[i].name) == n && strncasecmp(cx->v[i].name, a, n) == 0) return &cx->v[i];
    return NULL;
}

static FVar *addV(FCtx *cx, const char *a, const char *b) {
    FVar *v = findV(cx, a, b);
    if (v) return v;
    if (cx->nv >= FMAXV || b - a >= 40 || !isIdent(a, b)) return NULL;
    v = &cx->v[cx->nv++];
    memset(v, 0, sizeof(*v));
    snprintf(v->name, sizeof(v->name), "%.*s", (int)(b - a), a);
    v->allAppend = true;
    return v;
}

static const char *const kTypes[] = { "integer", "real", "double precision", "logical", "character", "complex" };

static int typeKind(const char *a, const char *b, const char **after) {
    for (size_t i = 0; i < sizeof(kTypes) / sizeof(kTypes[0]); i++) {
        if (!kw(a, b, kTypes[i])) continue;
        const char *c = a + strlen(kTypes[i]);
        *after = c;
        switch (i) {
        case 0: return FK_INT;
        case 1: case 2: return FK_REAL;
        case 3: return FK_BOOL;
        case 4: return FK_TEXT;
        default: return FK_NONE;
        }
    }
    return -1;
}

/* An Aether line: its comment, or code that ends as Aether's does. */
static bool aetherCode(const char *a, const char *b) {
    if (a >= b) return false;
    /* a Fortran `!` comment, a `;` at its end or not (a model tester's round
     * 1279 gave one a `;`) */
    if (*a == '!' && !(a + 1 < b && a[1] == '=')) return false;
    char last = b[-1];
    if (last == ';' || last == '{' || last == '}' || *a == '}') return true;
    if (kw(a, b, "let") || kw(a, b, "fn") || kw(a, b, "fx") || kw(a, b, "loop")) return true;
    return false;
}

static void classify(FCtx *cx, int l) {
    FLine *L = &cx->L[l];
    memset(L, 0, sizeof(*L));
    const char *ls = lineAt(cx->src, l);
    if (!ls) { L->kind = FL_BLANK; return; }
    const char *a = ls, *b = lineEnd(ls);
    trimSp(&a, &b);
    if (a >= b) { L->kind = FL_BLANK; return; }
    /* an Aether `//` comment, or Aether code before one */
    for (const char *c = a; c + 1 < b; c++) {
        if (*c == '\'' || *c == '"') {
            const char *e = qEnd(c, b);
            if (!e) break;
            c = e;
            continue;
        }
        if (c[0] == '/' && c[1] == '/') {
            const char *x = a, *y = c;
            trimSp(&x, &y);
            if (x >= y || aetherCode(x, y)) {
                L->kind = FL_AETH;
                L->a = x;
                L->b = y;
                return;
            }
            break;
        }
    }
    if (aetherCode(a, b)) {
        L->kind = FL_AETH;
        L->a = a;
        L->b = b;
        return;
    }
    /* a Fortran `!` comment */
    const char *cut = b;
    for (const char *c = a; c < b; c++) {
        if (*c == '\'' || *c == '"') {
            const char *e = qEnd(c, b);
            if (!e) break;
            c = e;
            continue;
        }
        if (*c == '!') { cut = c; break; }
    }
    if (cut < b) {
        const char *t = cut + 1;
        while (t < b && *t == '!') t++;
        t = skipSp(t, b);
        L->ca = t;
        L->cb = b;
    }
    trimSp(&a, &cut);
    L->a = a;
    L->b = cut;
    b = cut;
    if (a >= b) { L->kind = L->ca ? FL_COMMENT : FL_BLANK; return; }
    const char *after;
    if (kw(a, b, "program")) { L->kind = FL_PROGRAM; return; }
    if (kw(a, b, "implicit")) { L->kind = FL_IMPLICIT; return; }
    if (kw(a, b, "end")) {
        const char *r = skipSp(a + 3, b);
        if (r >= b || kw(r, b, "program")) L->kind = FL_ENDPROG;
        else if (kw(r, b, "do")) L->kind = FL_ENDDO;
        else if (kw(r, b, "if")) L->kind = FL_ENDIF;
        else L->kind = FL_OTHER;
        return;
    }
    if (kw(a, b, "enddo")) { L->kind = FL_ENDDO; return; }
    if (kw(a, b, "endif")) { L->kind = FL_ENDIF; return; }
    if (kw(a, b, "cycle") && skipSp(a + 5, b) == b) { L->kind = FL_CYCLE; return; }
    if (kw(a, b, "exit") && skipSp(a + 4, b) == b) { L->kind = FL_EXIT; return; }
    if (kw(a, b, "stop")) { L->kind = FL_STOP; return; }
    if (kw(a, b, "do")) {
        const char *r = skipSp(a + 2, b);
        if (r >= b) { L->kind = FL_DOWHILE; return; }
        if (kw(r, b, "while")) {
            const char *p = skipSp(r + 5, b);
            const char *q = p < b && *p == '(' ? closeParen(p, b) : NULL;
            if (!q) { L->kind = FL_OTHER; return; }
            L->kind = FL_DOWHILE;
            L->xa = p + 1;
            L->xb = q;
            return;
        }
        const char *eq = assignEq(r, b);
        if (!eq) { L->kind = FL_OTHER; return; }
        const char *va = r, *vb = eq;
        trimSp(&va, &vb);
        const char *pa[4], *pb[4];
        int n = splitArgs(eq + 1, b, pa, pb, 4);
        if (!isIdent(va, vb) || n < 2 || n > 3) { L->kind = FL_OTHER; return; }
        L->kind = FL_DO;
        L->va = va; L->vb = vb;
        L->fa = pa[0]; L->fb = pb[0];
        L->ta = pa[1]; L->tb = pb[1];
        if (n == 3) {
            long s;
            L->step = !(isIntLit(pa[2], pb[2], &s) && s == 1);
        }
        return;
    }
    if (kw(a, b, "else")) {
        const char *r = skipSp(a + 4, b);
        if (r >= b) { L->kind = FL_ELSE; return; }
        if (kw(r, b, "if")) a = r;
        else { L->kind = FL_OTHER; return; }
        const char *p = skipSp(a + 2, b);
        const char *q = p < b && *p == '(' ? closeParen(p, b) : NULL;
        if (!q || !kw(skipSp(q + 1, b), b, "then")) { L->kind = FL_OTHER; return; }
        L->kind = FL_ELSEIF;
        L->xa = p + 1;
        L->xb = q;
        return;
    }
    if (kw(a, b, "elseif")) {
        const char *p = skipSp(a + 6, b);
        const char *q = p < b && *p == '(' ? closeParen(p, b) : NULL;
        if (!q) { L->kind = FL_OTHER; return; }
        L->kind = FL_ELSEIF;
        L->xa = p + 1;
        L->xb = q;
        return;
    }
    if (kw(a, b, "if")) {
        const char *p = skipSp(a + 2, b);
        const char *q = p < b && *p == '(' ? closeParen(p, b) : NULL;
        if (!q) { L->kind = FL_OTHER; return; }
        L->xa = p + 1;
        L->xb = q;
        const char *r = skipSp(q + 1, b);
        if (kw(r, b, "then") && skipSp(r + 4, b) == b) { L->kind = FL_IFTHEN; return; }
        if (r >= b) { L->kind = FL_OTHER; return; }
        L->kind = FL_IFONE;
        L->sa = r;
        L->sb = b;
        return;
    }
    if (typeKind(a, b, &after) >= 0) {
        L->kind = FL_DECL;
        return;
    }
    if (kw(a, b, "read")) { L->kind = FL_READ; return; }
    if (kw(a, b, "write") || kw(a, b, "print")) { L->kind = FL_WRITE; return; }
    const char *eq = assignEq(a, b);
    if (eq) {
        L->kind = FL_ASSIGN;
        L->la = a; L->lb = eq;
        L->ra = eq + 1; L->rb = b;
        trimSp(&L->la, &L->lb);
        trimSp(&L->ra, &L->rb);
        return;
    }
    L->kind = FL_OTHER;
}

/* ---- telling Fortran from the rest ---- */

static bool lineHas(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    for (const char *c = a; c + wl <= b; c++)
        if (strncasecmp(c, w, wl) == 0) return true;
    return false;
}

bool aetherLooksLikeFortran(const char *src) {
    if (!src) return false;
    int marks = 0, strong = 0;
    for (const char *ls = src; ls && *ls;) {
        const char *le = lineEnd(ls), *a = ls, *b = le;
        trimSp(&a, &b);
        if (a < b) {
            const char *after;
            if (kw(a, b, "implicit") && lineHas(a, b, "none")) strong++;
            else if (kw(a, b, "end") && (lineHas(a, b, "end do") || lineHas(a, b, "end if") ||
                                         lineHas(a, b, "end program") || lineHas(a, b, "end subroutine")))
                strong++;
            else if (kw(a, b, "enddo")) strong++;
            else if (kw(a, b, "print") && lineHas(a, b, "*,")) strong++;
            else if (kw(a, b, "write") && (lineHas(a, b, "(*,") || lineHas(a, b, "( *,"))) strong++;
            else if (typeKind(a, b, &after) >= 0 && lineHas(a, b, "::")) strong++;
            else if (lineHas(a, b, "iostat=") || lineHas(a, b, "iostat =")) strong++;
            else if (kw(a, b, "do") && assignEq(a, b) && lineHas(a, b, ",")) marks++;
            else if (lineHas(a, b, ".or.") || lineHas(a, b, ".and.") || lineHas(a, b, ".not.")) marks++;
            else if ((kw(a, b, "cycle") && skipSp(a + 5, b) == b)) marks++;
            else if (kw(a, b, "program")) marks++;
            else if (*a == '!' && !(a + 1 < b && a[1] == '=')) marks++;
        }
        ls = *le ? le + 1 : NULL;
        /* each strong mark is Fortran's alone */
        (void)marks;
        if (strong >= 1) return true;
    }
    return false;
}

/* ---- the plan ---- */

static void blocks(FCtx *cx) {
    int stack[256], sp = 0;
    for (int l = 1; l <= cx->n; l++) {
        FLine *L = &cx->L[l];
        L->parent = sp ? stack[sp - 1] : 0;
        switch (L->kind) {
        case FL_PROGRAM: case FL_DO: case FL_DOWHILE: case FL_IFTHEN:
            if (sp < 256) stack[sp++] = l;
            break;
        case FL_ELSEIF: case FL_ELSE:
            if (sp) L->opener = stack[sp - 1];
            break;
        case FL_ENDDO: case FL_ENDIF: case FL_ENDPROG:
            if (sp) {
                int op = stack[--sp];
                L->opener = op;
                cx->L[op].closer = l;
                L->parent = sp ? stack[sp - 1] : 0;
            }
            if (L->kind == FL_ENDPROG) cx->endProg = l;
            break;
        case FL_AETH: {
            int o = 0, c = 0;
            for (const char *q = L->a; q < L->b; q++) {
                if (*q == '"') {
                    q++;
                    while (q < L->b && *q != '"') q += (*q == '\\') ? 2 : 1;
                    continue;
                }
                if (*q == '{') o++;
                else if (*q == '}') c++;
            }
            if (L->a < L->b && *L->a == '}' && L->b[-1] == '{') {
                if (sp) L->opener = stack[sp - 1];
            } else if (o > c) {
                if (sp < 256) stack[sp++] = l;
            } else if (c > o && sp) {
                int op = stack[--sp];
                L->opener = op;
                cx->L[op].closer = l;
                L->parent = sp ? stack[sp - 1] : 0;
            }
            if (kw(L->a, L->b, "fn")) cx->header = true;
            break;
        }
        default:
            break;
        }
        if (L->kind == FL_PROGRAM) cx->header = true;
    }
}

/* l is inside the block that opens on line p (0: the program) */
static bool inside(FCtx *cx, int l, int p) {
    if (p == 0) return true;
    int c = cx->L[p].closer;
    return l > p && (c == 0 || l < c);
}

static int kindOfType(const char *a, const char *b, bool *arr) {
    *arr = false;
    const char *x = a, *y = b;
    trimSp(&x, &y);
    if (y - x >= 2 && y[-1] == ']' && y[-2] == '[') { *arr = true; y -= 2; }
    if (spanIsCI(x, y, "Int")) return FK_INT;
    if (spanIsCI(x, y, "Real")) return FK_REAL;
    if (spanIsCI(x, y, "Bool")) return FK_BOOL;
    if (spanIsCI(x, y, "Text")) return FK_TEXT;
    return FK_NONE;
}

static int exprKind(FCtx *cx, const char *a, const char *b);

static void noteDecls(FCtx *cx, int l) {
    FLine *L = &cx->L[l];
    const char *a = L->a, *b = L->b, *after;
    int k = typeKind(a, b, &after);
    if (k < 0) return;
    const char *dc = NULL;
    for (const char *c = after; c + 1 < b; c++)
        if (c[0] == ':' && c[1] == ':') { dc = c; break; }
    long dimAttr = 0;
    bool arrAttr = false;
    const char *items = dc ? dc + 2 : after;
    if (dc) {
        /* `real, dimension(10) :: xs` */
        for (const char *c = after; c < dc; c++)
            if (kw(c, dc, "dimension") && (c == after || !wordCh(c[-1]))) {
                const char *p = skipSp(c + 9, dc);
                const char *q = p < dc && *p == '(' ? closeParen(p, dc) : NULL;
                if (q) {
                    arrAttr = true;
                    const char *x = p + 1, *y = q;
                    trimSp(&x, &y);
                    isIntLit(x, y, &dimAttr);
                }
            }
    } else {
        /* `character(len=20) name`, `integer i, j`: skip a kind */
        const char *p = skipSp(after, b);
        if (p < b && *p == '(') {
            const char *q = closeParen(p, b);
            if (q) items = q + 1;
        } else if (p < b && *p == '*') {
            p++;
            while (p < b && isdigit((unsigned char)*p)) p++;
            items = p;
        }
    }
    const char *pa[40], *pb[40];
    int n = splitArgs(items, b, pa, pb, 40);
    for (int i = 0; i < n; i++) {
        const char *x = pa[i], *y = pb[i];
        const char *e = x;
        while (e < y && wordCh(*e)) e++;
        FVar *v = addV(cx, x, e);
        if (!v) continue;
        v->k = k;
        v->declLine = l;
        v->arr = arrAttr;
        v->size = dimAttr;
        const char *r = skipSp(e, y);
        if (r < y && *r == '(') {
            const char *q = closeParen(r, y);
            if (q) {
                v->arr = true;
                const char *s0 = r + 1, *s1 = q;
                trimSp(&s0, &s1);
                isIntLit(s0, s1, &v->size);
            }
        }
    }
}

static void noteAethLets(FCtx *cx, int l) {
    FLine *L = &cx->L[l];
    for (const char *c = L->a; c + 4 < L->b; c++) {
        if (!(kw(c, L->b, "let") && (c == L->a || !wordCh(c[-1])))) {
            if (kw(c, L->b, "loop") && (c == L->a || !wordCh(c[-1]))) {
                const char *x = skipSp(c + 4, L->b), *e = x;
                while (e < L->b && wordCh(*e)) e++;
                if (kw(skipSp(e, L->b), L->b, "in")) {
                    FVar *v = addV(cx, x, e);
                    if (v) { v->loopVar = true; v->aeth = true; v->k = FK_INT; }
                }
            }
            continue;
        }
        const char *x = skipSp(c + 3, L->b);
        if (x < L->b && *x == '(') {
            /* let (qty, qtyOk) = try_parse_int(...) */
            const char *e = x + 1;
            e = skipSp(e, L->b);
            const char *n0 = e;
            while (e < L->b && wordCh(*e)) e++;
            FVar *v = addV(cx, n0, e);
            if (v) {
                v->aeth = true;
                v->readT = true;
                v->k = lineHas(e, L->b, "try_parse_int") ? FK_INT : FK_REAL;
            }
            continue;
        }
        const char *e = x;
        while (e < L->b && wordCh(*e)) e++;
        const char *t = skipSp(e, L->b);
        if (t >= L->b || *t != ':') continue;
        const char *te = t + 1;
        while (te < L->b && *te != '=' && *te != ';') te++;
        FVar *v = addV(cx, x, e);
        if (!v) continue;
        bool arr;
        int k = kindOfType(t + 1, te, &arr);
        v->aeth = true;
        if (k != FK_NONE) { v->k = k; v->arr = arr; }
    }
}

/* the loop variable's uses in [a, b): as a whole index, `xs(j)` or
 * `xs(j+1)`, or otherwise */
static void loopUses(FCtx *cx, FVar *v, const char *a, const char *b) {
    size_t nl = strlen(v->name);
    for (const char *c = a; c + nl <= b; c++) {
        if (*c == '\'' || *c == '"') {
            const char *e = qEnd(c, b);
            if (!e) return;
            c = e;
            continue;
        }
        if (strncasecmp(c, v->name, nl) != 0) continue;
        if ((c > a && (wordCh(c[-1]) || c[-1] == '.')) || (c + nl < b && wordCh(c[nl]))) continue;
        /* the index of an array: `name(` before it, `)` or `+`/`-` const after */
        const char *p = c;
        while (p > a && (p[-1] == ' ')) p--;
        bool idx = false;
        if (p > a && p[-1] == '(') {
            const char *q = p - 1;
            const char *n1 = q;
            while (n1 > a && n1[-1] == ' ') n1--;
            const char *n0 = n1;
            while (n0 > a && wordCh(n0[-1])) n0--;
            FVar *arr = n0 < n1 ? findV(cx, n0, n1) : NULL;
            if (arr && arr->arr) idx = true;
            if (arr && !arr->arr && arr->k == FK_TEXT) idx = true; /* a substring bound */
        }
        if (idx) v->idxUse = true;
        else v->otherUse = true;
    }
}

static bool isIncrement(const char *a, const char *b, const char **na, const char **nb) {
    /* `k = k + 1` (with or without `;`) */
    const char *eq = assignEq(a, b);
    if (!eq) return false;
    const char *x = a, *y = eq;
    trimSp(&x, &y);
    if (!isIdent(x, y)) return false;
    const char *r = skipSp(eq + 1, b), *re = b;
    while (re > r && (re[-1] == ';' || re[-1] == ' ')) re--;
    size_t n = (size_t)(y - x);
    if ((size_t)(re - r) < n || strncasecmp(r, x, n) != 0) return false;
    const char *p = skipSp(r + n, re);
    if (p >= re || *p != '+') return false;
    p = skipSp(p + 1, re);
    if (!(re - p == 1 && *p == '1')) return false;
    *na = x;
    *nb = y;
    return true;
}

/* `A(k) = v` on line l is an append: k is a literal next in line, or a count
 * that grew just before in the same block */
static bool appendAt(FCtx *cx, int l, FVar *arr, const char *ia, const char *ib, long *litSeen) {
    long k;
    if (isIntLit(ia, ib, &k)) return k == *litSeen + 1;
    if (!isIdent(ia, ib)) return false;
    int p = cx->L[l].parent;
    for (int m = l - 1; m >= 1 && m > p; m--) {
        FLine *M = &cx->L[m];
        if (M->parent != p) continue;
        const char *na, *nb;
        if ((M->kind == FL_ASSIGN || M->kind == FL_AETH) && isIncrement(M->a, M->b, &na, &nb) &&
            (size_t)(nb - na) == (size_t)(ib - ia) && strncasecmp(na, ia, (size_t)(ib - ia)) == 0)
            return true;
        /* another set of the same element first */
        if (M->kind == FL_ASSIGN) {
            const char *x = M->la, *y = M->lb;
            size_t an = strlen(arr->name);
            if ((size_t)(y - x) > an && strncasecmp(x, arr->name, an) == 0 && x[an] == '(') return false;
        }
    }
    return false;
}

/* the element sets of `v` on lines 1 to upto, in order, Aether's
 * `v = v + [x];` among them: *at says whether line upto's is an append, and
 * the result is how many items a run of literal appends has given */
static long appendSeq(FCtx *cx, FVar *v, int upto, bool *at, bool *all) {
    long lit = 0;
    size_t an = strlen(v->name);
    char pat[96];
    snprintf(pat, sizeof(pat), "%s = %s + [", v->name, v->name);
    if (at) *at = false;
    if (all) *all = true;
    for (int m = 1; m <= upto && m <= cx->n; m++) {
        FLine *M = &cx->L[m];
        if (M->kind == FL_AETH) {
            if (lineHas(M->a, M->b, pat)) lit++;
            continue;
        }
        if (M->kind != FL_ASSIGN) continue;
        if ((size_t)(M->lb - M->la) <= an || strncasecmp(M->la, v->name, an) != 0) continue;
        const char *o = skipSp(M->la + an, M->lb);
        if (o >= M->lb || *o != '(') continue;
        const char *q = closeParen(o, M->lb);
        if (!q) { if (all) *all = false; continue; }
        const char *x = o + 1, *y = q;
        trimSp(&x, &y);
        long k;
        bool ap = appendAt(cx, m, v, x, y, &lit);
        if (ap && isIntLit(x, y, &k)) lit = k;
        if (!ap && all) *all = false;
        if (m == upto && at) *at = ap;
    }
    return lit;
}

/* the start of the substring a line takes of a text's item, `s(i)(a:b)`:
 * [*sa, *sb) is `a` */
static bool substringStart(FLine *M, const char **sa, const char **sb) {
    const char *s = M->kind == FL_ASSIGN ? M->ra : M->a;
    const char *e = M->kind == FL_ASSIGN ? M->rb : M->b;
    for (const char *c = s; c + 1 < e; c++) {
        if (*c == '\'' || *c == '"') {
            const char *qe = qEnd(c, e);
            if (!qe) return false;
            c = qe;
            continue;
        }
        if (c[0] != ')') continue;
        const char *o = skipSp(c + 1, e);
        if (o >= e || *o != '(') continue;
        const char *q = closeParen(o, e);
        const char *colon = NULL;
        for (const char *d = o; q && d < q; d++)
            if (*d == ':') { colon = d; break; }
        if (!colon) return false;
        *sa = o + 1;
        *sb = colon;
        trimSp(sa, sb);
        return true;
    }
    return false;
}

/* the field each substring after a split's head takes: from `1`, the first;
 * from a position, the one after the comma it found (names[i] found comma
 * i + 1). head < 0: an Aether split on line -head */
static void fieldsOf(FCtx *cx, int head, int parent, char names[][40], int nn) {
    int from = head < 0 ? -head + 1 : head;
    for (int m = from; m <= cx->n && inside(cx, m, parent); m++) {
        FLine *M = &cx->L[m];
        if (M->idiom) continue;
        if (M->kind != FL_ASSIGN && M->kind != FL_READ) continue;
        const char *x, *y;
        if (!substringStart(M, &x, &y)) continue;
        int best = 0;
        if (!(y - x == 1 && *x == '1')) {
            for (int i = 0; i < nn; i++) {
                size_t pn = strlen(names[i]);
                for (const char *t = x; t + pn <= y; t++)
                    if (strncasecmp(t, names[i], pn) == 0 && (t == x || !wordCh(t[-1])) &&
                        (t + pn == y || !wordCh(t[pn])) && i + 1 > best)
                        best = i + 1;
            }
            if (best == 0) continue;
        }
        M->idiom = ID_FIELD;
        M->field = best;
        M->splitHead = head < 0 ? -head : head;
    }
}

static int exprKindAt(FCtx *cx, const char *a, const char *b);

static void plan(FCtx *cx) {
    /* declarations, Aether's `let`s, `do` variables */
    for (int l = 1; l <= cx->n; l++) {
        FLine *L = &cx->L[l];
        if (L->kind == FL_DECL) {
            noteDecls(cx, l);
            cx->lastDecl = l;
        } else if (L->kind == FL_AETH) {
            noteAethLets(cx, l);
        } else if (L->kind == FL_DO) {
            FVar *v = addV(cx, L->va, L->vb);
            if (v) { v->loopVar = true; if (!v->k) v->k = FK_INT; }
        }
    }
    /* sets, reads, positions */
    for (int l = 1; l <= cx->n; l++) {
        FLine *L = &cx->L[l];
        if (L->kind == FL_READ) {
            const char *p = skipSp(L->a + 4, L->b);
            const char *q = p < L->b && *p == '(' ? closeParen(p, L->b) : NULL;
            if (!q) continue;
            const char *pa[6], *pb[6];
            int n = splitArgs(p + 1, q, pa, pb, 6);
            for (int i = 1; i < n; i++)
                if (kw(pa[i], pb[i], "iostat")) {
                    const char *e = pa[i];
                    while (e < pb[i] && *e != '=') e++;
                    if (e < pb[i]) {
                        const char *x = skipSp(e + 1, pb[i]);
                        FVar *v = addV(cx, x, pb[i]);
                        if (v) { v->iostat = true; v->k = FK_INT; }
                    }
                }
            const char *x = skipSp(q + 1, L->b), *y = L->b;
            trimSp(&x, &y);
            FVar *t = isIdent(x, y) ? addV(cx, x, y) : NULL;
            if (t) t->readT = true;
        } else if (L->kind == FL_ASSIGN) {
            const char *x = L->la, *y = L->lb;
            const char *e = x;
            while (e < y && wordCh(*e)) e++;
            if (e == y) {
                FVar *v = addV(cx, x, y);
                if (!v) continue;
                if (!v->firstSet) v->firstSet = l;
                if (!v->k) v->k = exprKindAt(cx, L->ra, L->rb);
                /* `p = index(s, ',')`, `p2 = p1 + index(s(p1+1:), ',')` */
                if (lineHas(L->ra, L->rb, "index(") || lineHas(L->ra, L->rb, "index (")) v->pos = true;
            } else if (*skipSp(e, y) == '(') {
                FVar *v = addV(cx, x, e);
                if (!v) continue;
                if (!v->declLine && !v->aeth) v->arr = true;
                if (!v->k) v->k = exprKindAt(cx, L->ra, L->rb);
            }
        }
    }
    /* uses of the `do` variables */
    for (int i = 0; i < cx->nv; i++) {
        FVar *v = &cx->v[i];
        if (!v->loopVar) continue;
        for (int l = 1; l <= cx->n; l++) {
            FLine *L = &cx->L[l];
            if (L->kind == FL_AETH || L->kind == FL_COMMENT || L->kind == FL_BLANK || L->kind == FL_DECL) continue;
            if (L->kind == FL_DO) {
                loopUses(cx, v, L->fa, L->fb);
                loopUses(cx, v, L->ta, L->tb);
                continue;
            }
            loopUses(cx, v, L->a, L->b);
        }
        v->shifted = v->idxUse || !v->otherUse;
    }
    /* the search loops: `do j = 1, n`, `if (...) exit`, `end do`, with `j`
     * used after them */
    for (int l = 1; l <= cx->n; l++) {
        FLine *L = &cx->L[l];
        if (L->kind != FL_DO || L->step || L->closer != l + 2) continue;
        FLine *I = &cx->L[l + 1];
        if (I->kind != FL_IFONE || !spanIsCI(I->sa, I->sb, "exit")) continue;
        FVar *v = findV(cx, L->va, L->vb);
        if (!v) continue;
        bool after = false;
        size_t nl = strlen(v->name);
        for (int m = l + 3; m <= cx->n && !after; m++) {
            FLine *M = &cx->L[m];
            if (M->kind == FL_DO && (size_t)(M->vb - M->va) == nl && strncasecmp(M->va, v->name, nl) == 0) break;
            if (!inside(cx, m, L->parent)) break;
            for (const char *c = M->a; c && c + nl <= M->b; c++)
                if (strncasecmp(c, v->name, nl) == 0 && (c == M->a || !wordCh(c[-1])) &&
                    (c + nl == M->b || !wordCh(c[nl]))) { after = true; break; }
        }
        if (!after) continue;
        v->search = true;
        v->shifted = true;
        L->idiom = ID_SEARCH_DO;
        I->idiom = ID_SEARCH_IF;
        cx->L[l + 2].idiom = ID_SEARCH_END;
        L->searchDo = I->searchDo = cx->L[l + 2].searchDo = l;
    }
    /* a search whose head is Aether's already: `let j: Int = 0;`,
     * `loop j < nc && ... {`, and its `end do` still Fortran's */
    for (int l = 1; l <= cx->n; l++) {
        FLine *L = &cx->L[l];
        if (L->kind != FL_ENDDO || L->idiom || L->opener < 2) continue;
        FLine *O = &cx->L[L->opener], *P = &cx->L[L->opener - 1];
        if (O->kind != FL_AETH || P->kind != FL_AETH || !kw(O->a, O->b, "loop") || !kw(P->a, P->b, "let")) continue;
        const char *v0 = skipSp(O->a + 4, O->b), *v1 = v0;
        while (v1 < O->b && wordCh(*v1)) v1++;
        if (v1 == v0 || *skipSp(v1, O->b) != '<') continue;
        const char *w0 = skipSp(P->a + 3, P->b), *w1 = w0;
        while (w1 < P->b && wordCh(*w1)) w1++;
        if (w1 - w0 != v1 - v0 || strncmp(w0, v0, (size_t)(v1 - v0)) != 0) continue;
        L->idiom = ID_SEARCH_END;
        L->searchDo = -L->opener;
    }
    /* the splits: `p1 = index(s, ',')` and the lines after it in its block */
    for (int l = 1; l <= cx->n; l++) {
        FLine *L = &cx->L[l];
        if (L->kind != FL_ASSIGN || L->idiom) continue;
        FVar *v = findV(cx, L->la, L->lb);
        if (!v || !v->pos) continue;
        int ord = 0, last = l;
        char names[8][40];
        int nn = 0;
        for (int m = l; m <= cx->n && inside(cx, m, L->parent); m++) {
            FLine *M = &cx->L[m];
            if (M->parent != L->parent) continue;
            if (M->kind == FL_ASSIGN) {
                FVar *w = findV(cx, M->la, M->lb);
                if (w && w->pos) {
                    M->idiom = ID_POS;
                    M->posOrd = ++ord;
                    M->splitHead = l;
                    last = m;
                    if (nn < 8) snprintf(names[nn++], 40, "%.*s", (int)(M->lb - M->la), M->la);
                }
            }
        }
        for (int m = l; m <= last; m++)
            if (cx->L[m].idiom == ID_POS) cx->L[m].posLast = last;
        fieldsOf(cx, l, L->parent, names, nn);
        if (!cx->parts[0]) {
            static const char kParts[] = "parts";
            snprintf(cx->parts, sizeof(cx->parts), "%s", findV(cx, kParts, kParts + 5) ? "fields" : "parts");
        }
    }
    /* a split that is Aether's already, `let parts: Text[] = split(...)`,
     * with substrings still Fortran's after it: their positions in the order
     * they first appear */
    for (int l = 1; l <= cx->n; l++) {
        FLine *L = &cx->L[l];
        if (L->kind != FL_AETH || !kw(L->a, L->b, "let") || !lineHas(L->a, L->b, "= split(")) continue;
        const char *x = skipSp(L->a + 3, L->b), *e = x;
        while (e < L->b && wordCh(*e)) e++;
        if (e == x || e - x >= 16) continue;
        char names[8][40];
        int nn = 0;
        for (int m = l + 1; m <= cx->n && inside(cx, m, L->parent); m++) {
            FLine *M = &cx->L[m];
            if (M->kind != FL_ASSIGN && M->kind != FL_READ) continue;
            const char *sa, *sb;
            if (!substringStart(M, &sa, &sb)) continue;
            for (const char *c = sa; c < sb; c++) {
                if (!isalpha((unsigned char)*c) || (c > sa && wordCh(c[-1]))) continue;
                const char *ce = c;
                while (ce < sb && wordCh(*ce)) ce++;
                bool seen = false;
                for (int i = 0; i < nn; i++)
                    if ((size_t)(ce - c) == strlen(names[i]) && strncasecmp(names[i], c, (size_t)(ce - c)) == 0) seen = true;
                if (!seen && nn < 8) snprintf(names[nn++], 40, "%.*s", (int)(ce - c), c);
                c = ce - 1;
            }
        }
        if (nn == 0) continue;
        if (!cx->parts[0]) snprintf(cx->parts, sizeof(cx->parts), "%.*s", (int)(e - x), x);
        fieldsOf(cx, -l, L->parent, names, nn);
    }
    /* the count of skipped lines: `x = x + 1` with `cycle` after it */
    for (int l = 1; l < cx->n && !cx->skipVar[0]; l++) {
        FLine *L = &cx->L[l];
        const char *na, *nb;
        if ((L->kind == FL_ASSIGN || L->kind == FL_AETH) && isIncrement(L->a, L->b, &na, &nb) &&
            (cx->L[l + 1].kind == FL_CYCLE ||
             (cx->L[l + 1].kind == FL_AETH && kw(cx->L[l + 1].a, cx->L[l + 1].b, "continue"))))
            snprintf(cx->skipVar, sizeof(cx->skipVar), "%.*s", (int)(nb - na), na);
    }
    /* appends; a list's size, when its declaration has gone, is what its
     * literal appends give it */
    for (int i = 0; i < cx->nv; i++) {
        FVar *v = &cx->v[i];
        if (!v->arr) continue;
        bool all = true;
        long lit = appendSeq(cx, v, cx->n, NULL, &all);
        v->allAppend = all;
        if (v->size == 0 && lit > 0) v->size = lit;
    }
    /* which names keep a declaration, and which need one */
    for (int i = 0; i < cx->nv; i++) {
        FVar *v = &cx->v[i];
        if (v->declLine) {
            v->keep = !v->loopVar && !v->readT && !v->pos && !v->iostat;
            if (v->keep) {
                /* used somewhere but its declaration */
                bool used = false;
                size_t nl = strlen(v->name);
                for (int l = 1; l <= cx->n && !used; l++) {
                    if (l == v->declLine) continue;
                    FLine *L = &cx->L[l];
                    for (const char *c = L->a; c && c + nl <= L->b; c++)
                        if (strncasecmp(c, v->name, nl) == 0 && (c == L->a || !wordCh(c[-1])) &&
                            (c + nl == L->b || !wordCh(c[nl]))) { used = true; break; }
                }
                v->keep = used;
            }
            continue;
        }
        if (v->aeth || v->loopVar || v->readT || v->pos || v->iostat) continue;
        if (v->arr) { v->needTop = true; continue; }
        /* a name set first in one block and used outside it */
        int f = v->firstSet;
        if (!f) continue;
        int p = cx->L[f].parent;
        size_t nl = strlen(v->name);
        for (int l = 1; l <= cx->n && !v->needTop; l++) {
            if (l == f) continue;
            FLine *L = &cx->L[l];
            for (const char *c = L->a; c && c + nl <= L->b; c++)
                if (strncasecmp(c, v->name, nl) == 0 && (c == L->a || !wordCh(c[-1])) &&
                    (c + nl == L->b || !wordCh(c[nl]))) {
                    if (l < f || !inside(cx, l, p)) v->needTop = true;
                    break;
                }
        }
        /* `x = x + 1` first: it needs its value before */
        const char *na, *nb;
        if (isIncrement(cx->L[f].a, cx->L[f].b, &na, &nb)) v->needTop = true;
    }
    /* the program's own `fn main()`: its first line, when it has no header */
    if (!cx->header) {
        for (int l = 1; l <= cx->n; l++) {
            int k = cx->L[l].kind;
            if (k == FL_BLANK) continue;
            if (k == FL_IMPLICIT) { cx->mainLine = l; break; }
            cx->mainLine = l;
            break;
        }
    }
}

/* ---- expressions ---- */

static int exprKindAt(FCtx *cx, const char *a, const char *b) { return exprKind(cx, a, b); }

static int exprKind(FCtx *cx, const char *a, const char *b) {
    trimSp(&a, &b);
    if (a >= b) return FK_NONE;
    if (*a == '\'' || *a == '"') return FK_TEXT;
    if (kw(a, b, ".true.") || lineHas(a, b, ".true.") || lineHas(a, b, ".false.")) return FK_BOOL;
    bool real = false, any = false;
    for (const char *c = a; c < b; c++) {
        if (*c == '\'' || *c == '"') return FK_TEXT;
        if (isdigit((unsigned char)*c) && (c == a || !wordCh(c[-1]))) {
            const char *e = c;
            while (e < b && (isdigit((unsigned char)*e) || *e == '.' || *e == 'd' || *e == 'e')) e++;
            for (const char *d = c; d < e; d++)
                if (*d == '.') real = true;
            any = true;
            c = e - 1;
            continue;
        }
        if (isalpha((unsigned char)*c) && (c == a || !(wordCh(c[-1]) || c[-1] == '.'))) {
            const char *e = c;
            while (e < b && wordCh(*e)) e++;
            if (spanIsCI(c, e, "len_trim") || spanIsCI(c, e, "len") || spanIsCI(c, e, "size") ||
                spanIsCI(c, e, "index") || spanIsCI(c, e, "int") || spanIsCI(c, e, "nint")) {
                any = true;
            } else if (spanIsCI(c, e, "trim") || spanIsCI(c, e, "adjustl")) {
                return FK_TEXT;
            } else if (spanIsCI(c, e, "real") || spanIsCI(c, e, "dble") || spanIsCI(c, e, "sqrt")) {
                real = true;
                any = true;
            } else {
                FVar *v = findV(cx, c, e);
                if (v && v->k == FK_TEXT) return FK_TEXT;
                if (v && v->k == FK_REAL) real = true;
                if (v && v->k == FK_BOOL) return FK_BOOL;
                if (v && v->k) any = true;
            }
            /* skip the call's or index's parentheses */
            const char *p = skipSp(e, b);
            if (p < b && *p == '(') {
                const char *q = closeParen(p, b);
                if (q) { c = q; continue; }
            }
            c = e - 1;
        }
    }
    if (real) return FK_REAL;
    return any ? FK_INT : FK_NONE;
}

static bool xlExpr(FCtx *cx, int l, FBuf *o, const char *a, const char *b, bool inIndex);

/* "e - 1" or the literal less one */
static void minusOne(FBuf *o, const char *t) {
    long v;
    size_t n = strlen(t);
    if (isIntLit(t, t + n, &v)) { fputf(o, "%ld", v - 1); return; }
    if (n > 4 && strcmp(t + n - 4, " + 1") == 0) { fputn(o, t, n - 4); return; }
    fputf(o, "%s - 1", t);
}

static void plusOne(FBuf *o, const char *t) {
    long v;
    size_t n = strlen(t);
    if (isIntLit(t, t + n, &v)) { fputf(o, "%ld", v + 1); return; }
    if (n > 4 && strcmp(t + n - 4, " - 1") == 0) { fputn(o, t, n - 4); return; }
    fputf(o, "%s + 1", t);
}

/* an array index, from 0: `xs(j)` with `j` from 0 is `xs[j]`, `xs(nc)` is
 * `xs[nc - 1]`, `xs(1)` is `xs[0]` */
static bool xlIndex(FCtx *cx, int l, FBuf *o, const char *a, const char *b) {
    trimSp(&a, &b);
    const char *ta[16], *tb[16];
    int sg[16], nt = 0, d = 0;
    const char *s = a;
    int sign = 1;
    if (s < b && *s == '-') { sign = -1; s++; }
    for (const char *q = s; q <= b; q++) {
        if (q < b && (*q == '(' || *q == '[')) { d++; continue; }
        if (q < b && (*q == ')' || *q == ']')) { d--; continue; }
        if (q == b || (d == 0 && (*q == '+' || *q == '-') && q > s)) {
            if (nt >= 16) return false;
            const char *x = s, *y = q;
            trimSp(&x, &y);
            if (x >= y) return false;
            ta[nt] = x;
            tb[nt] = y;
            sg[nt++] = sign;
            if (q < b) { sign = *q == '+' ? 1 : -1; s = q + 1; }
        }
    }
    long c = 0;
    FVar *sv = NULL;
    char others[400];
    FBuf ob = { others, sizeof(others), 0, true };
    others[0] = '\0';
    for (int i = 0; i < nt; i++) {
        long v;
        if (isIntLit(ta[i], tb[i], &v)) { c += sg[i] * v; continue; }
        FVar *w = isIdent(ta[i], tb[i]) ? findV(cx, ta[i], tb[i]) : NULL;
        if (w && w->shifted && sg[i] > 0 && !sv) { sv = w; continue; }
        char t[300];
        FBuf tbf = { t, sizeof(t), 0, true };
        t[0] = '\0';
        if (!xlExpr(cx, l, &tbf, ta[i], tb[i], true) || !tbf.ok) return false;
        if (ob.u == 0) fputf(&ob, "%s%s", sg[i] < 0 ? "-" : "", t);
        else fputf(&ob, " %c %s", sg[i] < 0 ? '-' : '+', t);
    }
    if (!ob.ok) return false;
    if (sv) {
        fput(o, sv->name);
        if (ob.u) fputf(o, " + %s", others);
    } else {
        c -= 1;
        if (!ob.u) { fputf(o, "%ld", c); return o->ok; }
        fput(o, others);
    }
    if (c > 0) fputf(o, " + %ld", c);
    else if (c < 0) fputf(o, " - %ld", -c);
    return o->ok;
}

static const struct { const char *f, *a; } kDotOps[] = {
    { ".and.", "&&" }, { ".or.", "||" }, { ".not.", "!" }, { ".eq.", "==" }, { ".ne.", "!=" },
    { ".lt.", "<" },   { ".le.", "<=" }, { ".gt.", ">" },  { ".ge.", ">=" }, { ".true.", "true" },
    { ".false.", "false" }, { ".eqv.", "==" }, { ".neqv.", "!=" },
};

static bool xlText(FBuf *o, const char *c, const char *e) {
    char q = *c;
    fput(o, "\"");
    for (const char *p = c + 1; p < e; p++) {
        if (*p == q && p + 1 < e && p[1] == q) { p++; }
        if (*p == '"' || *p == '\\') fput(o, "\\");
        fputn(o, p, 1);
    }
    fput(o, "\"");
    return o->ok;
}

static bool xlExpr(FCtx *cx, int l, FBuf *o, const char *a, const char *b, bool inIndex) {
    trimSp(&a, &b);
    for (const char *c = a; c < b;) {
        if (*c == '\'' || *c == '"') {
            const char *e = qEnd(c, b);
            if (!e) return false;
            xlText(o, c, e);
            c = e + 1;
            continue;
        }
        if (*c == '.' && c + 1 < b && isalpha((unsigned char)c[1])) {
            bool hit = false;
            for (size_t i = 0; i < sizeof(kDotOps) / sizeof(kDotOps[0]); i++) {
                size_t n = strlen(kDotOps[i].f);
                if ((size_t)(b - c) >= n && strncasecmp(c, kDotOps[i].f, n) == 0) {
                    fput(o, kDotOps[i].a);
                    c += n;
                    if (kDotOps[i].a[0] == '!' && !kDotOps[i].a[1]) c = skipSp(c, b);
                    hit = true;
                    break;
                }
            }
            if (hit) continue;
        }
        if (c + 1 < b && c[0] == '/' && c[1] == '=') { fput(o, "!="); c += 2; continue; }
        if (c + 1 < b && c[0] == '/' && c[1] == '/') { fput(o, "+"); c += 2; continue; }
        if (c + 1 < b && c[0] == '*' && c[1] == '*') return false;
        if (isdigit((unsigned char)*c) || (*c == '.' && c + 1 < b && isdigit((unsigned char)c[1]))) {
            const char *e = c;
            bool dot = false;
            if (*c == '.') fput(o, "0");
            while (e < b && (isdigit((unsigned char)*e) || *e == '.')) {
                if (*e == '.') {
                    /* `1.eq.x` */
                    if (e + 1 < b && isalpha((unsigned char)e[1]) && tolower((unsigned char)e[1]) != 'd' &&
                        tolower((unsigned char)e[1]) != 'e')
                        break;
                    dot = true;
                }
                e++;
            }
            fputn(o, c, (size_t)(e - c));
            if (dot && e[-1] == '.') fput(o, "0");
            if (e < b && (*e == 'd' || *e == 'D' || *e == 'e' || *e == 'E') && e + 1 < b &&
                (isdigit((unsigned char)e[1]) || e[1] == '-' || e[1] == '+')) {
                if (!dot) fput(o, ".0");
                fput(o, "e");
                e++;
                const char *f = e;
                if (f < b && (*f == '-' || *f == '+')) f++;
                while (f < b && isdigit((unsigned char)*f)) f++;
                fputn(o, e, (size_t)(f - e));
                e = f;
            }
            if (e < b && *e == '_') {
                e++;
                while (e < b && wordCh(*e)) e++;
            }
            c = e;
            continue;
        }
        if (isalpha((unsigned char)*c)) {
            const char *e = c;
            while (e < b && wordCh(*e)) e++;
            const char *p = skipSp(e, b);
            FVar *v = findV(cx, c, e);
            if (p < b && *p == '(') {
                const char *q = closeParen(p, b);
                if (!q) return false;
                const char *pa[8], *pb[8];
                int n = splitArgs(p + 1, q, pa, pb, 8);
                if (n < 0) return false;
                const char *next = q + 1;
                if (v && v->arr && !(n == 1 && lineHas(pa[0], pb[0], ":"))) {
                    if (n != 1) return false;
                    fputf(o, "%s[", v->name);
                    if (!xlIndex(cx, l, o, pa[0], pb[0])) return false;
                    fput(o, "]");
                } else if (v && v->k == FK_TEXT && !v->arr && n == 1 && lineHas(pa[0], pb[0], ":")) {
                    next = p;
                    fput(o, v->name);
                } else if (spanIsCI(c, e, "trim") || spanIsCI(c, e, "adjustl") || spanIsCI(c, e, "adjustr")) {
                    if (n != 1 || !xlExpr(cx, l, o, pa[0], pb[0], false)) return false;
                    cx->nTrim = true;
                } else if (spanIsCI(c, e, "len_trim") || spanIsCI(c, e, "len") || spanIsCI(c, e, "size")) {
                    if (n != 1) return false;
                    fput(o, "length(");
                    if (!xlExpr(cx, l, o, pa[0], pb[0], false)) return false;
                    fput(o, ")");
                } else if (spanIsCI(c, e, "mod")) {
                    if (n != 2) return false;
                    fput(o, "(");
                    if (!xlExpr(cx, l, o, pa[0], pb[0], false)) return false;
                    fput(o, " % ");
                    if (!xlExpr(cx, l, o, pa[1], pb[1], false)) return false;
                    fput(o, ")");
                } else if (spanIsCI(c, e, "index")) {
                    if (n != 2) return false;
                    fput(o, "(index_of(");
                    if (!xlExpr(cx, l, o, pa[0], pb[0], false)) return false;
                    fput(o, ", ");
                    if (!xlExpr(cx, l, o, pa[1], pb[1], false)) return false;
                    fput(o, ") + 1)");
                } else if (spanIsCI(c, e, "nint")) {
                    if (n != 1) return false;
                    fput(o, "round(");
                    if (!xlExpr(cx, l, o, pa[0], pb[0], false)) return false;
                    fput(o, ")");
                } else if (spanIsCI(c, e, "dble") || spanIsCI(c, e, "float")) {
                    if (n != 1) return false;
                    fput(o, "real(");
                    if (!xlExpr(cx, l, o, pa[0], pb[0], false)) return false;
                    fput(o, ")");
                } else {
                    for (const char *t = c; t < e; t++) {
                        char ch = (char)tolower((unsigned char)*t);
                        fputn(o, &ch, 1);
                    }
                    fput(o, "(");
                    for (int i = 0; i < n; i++) {
                        if (i) fput(o, ", ");
                        if (!xlExpr(cx, l, o, pa[i], pb[i], false)) return false;
                    }
                    fput(o, ")");
                }
                /* a substring: `name(i)(a:b)` or `s(a:b)` */
                const char *r = skipSp(next, b);
                if (r < b && *r == '(') {
                    const char *rq = closeParen(r, b);
                    if (!rq) return false;
                    const char *colon = NULL;
                    for (const char *d = r + 1; d < rq; d++)
                        if (*d == ':') { colon = d; break; }
                    if (!colon) return false;
                    const char *x0 = r + 1, *x1 = colon, *y0 = colon + 1, *y1 = rq;
                    trimSp(&x0, &x1);
                    trimSp(&y0, &y1);
                    fput(o, "[");
                    if (x0 < x1) {
                        if (!xlIndex(cx, l, o, x0, x1)) return false;
                    }
                    fput(o, "..");
                    if (y0 < y1 && !xlExpr(cx, l, o, y0, y1, true)) return false;
                    fput(o, "]");
                    q = rq;
                }
                c = (r < b && *r == '(') ? q + 1 : (next == p ? q + 1 : q + 1);
                continue;
            }
            if (v && v->shifted && !inIndex) {
                fputf(o, "(%s + 1)", v->name);
            } else if (v) {
                fput(o, v->name);
            } else {
                fputn(o, c, (size_t)(e - c));
            }
            c = e;
            continue;
        }
        fputn(o, c, 1);
        c++;
    }
    return o->ok;
}

/* the read the status on line l stands for: its target's `Ok` */
static bool statusOf(FCtx *cx, int l, const char *sa, const char *sb, char *ok, size_t n) {
    for (int m = l - 1; m >= 1; m--) {
        FLine *M = &cx->L[m];
        if (M->kind == FL_READ && lineHas(M->a, M->b, "iostat")) {
            const char *p = skipSp(M->a + 4, M->b);
            const char *q = p < M->b && *p == '(' ? closeParen(p, M->b) : NULL;
            if (!q) continue;
            /* this read sets the status named here */
            const char *pa[6], *pb[6];
            int na = splitArgs(p + 1, q, pa, pb, 6);
            bool mine = false;
            for (int i = 1; i < na; i++)
                if (kw(pa[i], pb[i], "iostat")) {
                    const char *e = pa[i];
                    while (e < pb[i] && *e != '=') e++;
                    const char *x = skipSp(e + 1, pb[i]);
                    mine = (size_t)(pb[i] - x) == (size_t)(sb - sa) && strncasecmp(x, sa, (size_t)(sb - sa)) == 0;
                }
            if (!mine) continue;
            const char *x = skipSp(q + 1, M->b), *y = M->b;
            trimSp(&x, &y);
            snprintf(ok, n, "%.*sOk", (int)(y - x), x);
            return true;
        }
        if (M->kind == FL_AETH && kw(M->a, M->b, "let")) {
            const char *x = skipSp(M->a + 3, M->b);
            if (x < M->b && *x == '(' && lineHas(x, M->b, "try_parse_")) {
                const char *c1 = x + 1;
                while (c1 < M->b && *c1 != ',') c1++;
                const char *y0 = skipSp(c1 + 1, M->b), *y1 = y0;
                while (y1 < M->b && wordCh(*y1)) y1++;
                snprintf(ok, n, "%.*s", (int)(y1 - y0), y0);
                return true;
            }
        }
    }
    return false;
}

/* one comparison or term of a condition */
static bool xlAtom(FCtx *cx, int l, FBuf *o, const char *a, const char *b) {
    trimSp(&a, &b);
    /* `ios /= 0`, `ios == 0`, `ios .ne. 0` */
    static const char *const kOps[] = { "/=", ".ne.", "==", ".eq.", ">=", "<=", ">", "<", ".gt.", ".ge.", ".lt.", ".le." };
    static const char *const kAeth[] = { "!=", "!=", "==", "==", ">=", "<=", ">", "<", ">", ">=", "<", "<=" };
    int d = 0;
    for (const char *c = a; c < b; c++) {
        if (*c == '\'' || *c == '"') {
            const char *e = qEnd(c, b);
            if (!e) break;
            c = e;
            continue;
        }
        if (*c == '(') { d++; continue; }
        if (*c == ')') { d--; continue; }
        if (d) continue;
        for (size_t i = 0; i < sizeof(kOps) / sizeof(kOps[0]); i++) {
            size_t n = strlen(kOps[i]);
            if ((size_t)(b - c) < n || strncasecmp(c, kOps[i], n) != 0) continue;
            if (n == 1 && c + 1 < b && c[1] == '=') continue;
            const char *x0 = a, *x1 = c, *y0 = c + n, *y1 = b;
            trimSp(&x0, &x1);
            trimSp(&y0, &y1);
            FVar *lv = isIdent(x0, x1) ? findV(cx, x0, x1) : NULL;
            FVar *rv = isIdent(y0, y1) ? findV(cx, y0, y1) : NULL;
            long z;
            const char *op = kAeth[i];
            /* a status no line sets any more: its read is an Aether
             * `try_parse_*` above */
            bool status = lv && lv->iostat;
            if (!status && isIdent(x0, x1) && isIntLit(y0, y1, &z) && z == 0 &&
                (!lv || (!lv->declLine && !lv->aeth && !lv->firstSet && !lv->loopVar))) {
                char ok[64];
                status = statusOf(cx, l, x0, x1, ok, sizeof(ok)) && strlen(ok) > 2;
            }
            if (status && isIntLit(y0, y1, &z) && z == 0) {
                char ok[64];
                if (!statusOf(cx, l, x0, x1, ok, sizeof(ok))) return false;
                bool bad = !strcmp(op, "!=") || !strcmp(op, ">");
                fputf(o, "%s%s", bad ? "!" : "", ok);
                cx->nRead = true;
                size_t okn = strlen(ok);
                if (!cx->readV[0] && okn > 2 && okn - 2 < sizeof(cx->readV))
                    snprintf(cx->readV, sizeof(cx->readV), "%.*s", (int)(okn - 2), ok);
                return o->ok;
            }
            /* a search's `j` after its loop: `j > nc` is `j >= nc` */
            if ((lv && lv->shifted && !(rv && rv->shifted)) || (rv && rv->shifted && !(lv && lv->shifted))) {
                bool left = lv && lv->shifted;
                FVar *sv = left ? lv : rv;
                const char *e0 = left ? y0 : x0, *e1 = left ? y1 : x1;
                char et[300];
                FBuf eb = { et, sizeof(et), 0, true };
                et[0] = '\0';
                if (!xlExpr(cx, l, &eb, e0, e1, false) || !eb.ok) return false;
                /* sv + 1 OP e, with e on the right */
                const char *rop = op;
                if (!left) {
                    if (!strcmp(op, ">")) rop = "<";
                    else if (!strcmp(op, "<")) rop = ">";
                    else if (!strcmp(op, ">=")) rop = "<=";
                    else if (!strcmp(op, "<=")) rop = ">=";
                }
                char before[64];
                snprintf(before, sizeof(before), "%.*s %s %.*s", (int)(x1 - x0), x0, kOps[i],
                         (int)(y1 - y0), y0);
                size_t at = o->u;
                if (!strcmp(rop, ">")) fputf(o, "%s >= %s", sv->name, et);
                else if (!strcmp(rop, "<=")) fputf(o, "%s < %s", sv->name, et);
                else {
                    fputf(o, "%s %s ", sv->name, rop);
                    minusOne(o, et);
                }
                if (!cx->nCmp && o->ok) {
                    cx->nCmp = true;
                    snprintf(cx->cmpTxt, sizeof(cx->cmpTxt), "%s|%s|%s", sv->name, before, o->s + at);
                }
                return o->ok;
            }
            break;
        }
    }
    return xlExpr(cx, l, o, a, b, false);
}

/* a condition, `.and.` and `.or.` between its parts */
static bool xlCond(FCtx *cx, int l, FBuf *o, const char *a, const char *b) {
    trimSp(&a, &b);
    int d = 0;
    const char *s = a;
    for (const char *c = a; c <= b; c++) {
        if (c < b && (*c == '\'' || *c == '"')) {
            const char *e = qEnd(c, b);
            if (!e) return false;
            c = e;
            continue;
        }
        if (c < b && *c == '(') { d++; continue; }
        if (c < b && *c == ')') { d--; continue; }
        const char *op = NULL;
        size_t n = 0;
        if (c == b) op = "";
        else if (d == 0 && (size_t)(b - c) >= 5 && strncasecmp(c, ".and.", 5) == 0) { op = " && "; n = 5; }
        else if (d == 0 && (size_t)(b - c) >= 4 && strncasecmp(c, ".or.", 4) == 0) { op = " || "; n = 4; }
        if (!op) continue;
        const char *x = s, *y = c;
        trimSp(&x, &y);
        bool neg = false;
        if ((size_t)(y - x) >= 5 && strncasecmp(x, ".not.", 5) == 0) { neg = true; x = skipSp(x + 5, y); }
        if (neg) fput(o, "!");
        if (neg && !(x < y && *x == '(')) {
            fput(o, "(");
            if (!xlAtom(cx, l, o, x, y)) return false;
            fput(o, ")");
        } else if (!xlAtom(cx, l, o, x, y)) {
            return false;
        }
        fput(o, op);
        if (c == b) break;
        c += n - 1;
        s = c + 1;
    }
    return o->ok;
}

/* ---- statements ---- */

static const char *typeName(int k) {
    switch (k) {
    case FK_INT: return "Int";
    case FK_REAL: return "Real";
    case FK_BOOL: return "Bool";
    case FK_TEXT: return "Text";
    default: return NULL;
    }
}

static const char *defaultOf(int k) {
    switch (k) {
    case FK_INT: return "0";
    case FK_REAL: return "0.0";
    case FK_BOOL: return "false";
    default: return "\"\"";
    }
}

/* a read target's type, when its declaration has gone: compared with a
 * whole number only, Int; Real otherwise */
static int readKind(FCtx *cx, FVar *v) {
    if (v->k) return v->k;
    size_t nl = strlen(v->name);
    int k = FK_REAL;
    for (int l = 1; l <= cx->n; l++) {
        FLine *L = &cx->L[l];
        for (const char *c = L->a; c && c + nl <= L->b; c++) {
            if (strncasecmp(c, v->name, nl) != 0 || (c > L->a && wordCh(c[-1])) || (c + nl < L->b && wordCh(c[nl])))
                continue;
            const char *r = skipSp(c + nl, L->b);
            if (r < L->b && (*r == '<' || *r == '>' || *r == '=' || *r == '/')) {
                r++;
                if (r < L->b && *r == '=') r++;
                r = skipSp(r, L->b);
                const char *e = r;
                if (e < L->b && *e == '-') e++;
                while (e < L->b && isdigit((unsigned char)*e)) e++;
                if (e > r && (e == L->b || !(*e == '.' || wordCh(*e)))) k = FK_INT;
                if (e > r && e < L->b && *e == '.') return FK_REAL;
            }
        }
    }
    return k;
}

typedef enum { XL_FAIL, XL_OK, XL_DELETE } XlRes;

static XlRes xlLine(FCtx *cx, int l, char *out, size_t n);

/* a statement after a one-line `if` */
static bool xlSimple(FCtx *cx, int l, FBuf *o, const char *a, const char *b) {
    trimSp(&a, &b);
    if (spanIsCI(a, b, "cycle")) { fput(o, "continue;"); return o->ok; }
    if (spanIsCI(a, b, "exit")) { fput(o, "break;"); return o->ok; }
    const char *eq = assignEq(a, b);
    if (!eq) return false;
    const char *x = a, *y = eq;
    trimSp(&x, &y);
    if (!xlExpr(cx, l, o, x, y, false)) return false;
    fput(o, " = ");
    if (!xlExpr(cx, l, o, eq + 1, b, false)) return false;
    fput(o, ";");
    return o->ok;
}

/* `write(*, '(A, ": ", I0, F0.2)') a, b, c` and `print *, a, b` */
static bool xlWrite(FCtx *cx, int l, FBuf *o) {
    FLine *L = &cx->L[l];
    const char *a = L->a, *b = L->b;
    const char *fa = NULL, *fb = NULL, *args;
    bool noAdvance = false;
    if (kw(a, b, "print")) {
        const char *p = skipSp(a + 5, b);
        const char *pa[2], *pb[2];
        /* the format, then the items */
        const char *c = p;
        if (c < b && (*c == '\'' || *c == '"')) {
            const char *e = qEnd(c, b);
            if (!e) return false;
            fa = c;
            fb = e + 1;
            c = e + 1;
        } else if (c < b && *c == '*') {
            c++;
        } else {
            return false;
        }
        c = skipSp(c, b);
        if (c < b && *c != ',') return false;
        args = c < b ? c + 1 : b;
        (void)pa;
        (void)pb;
    } else {
        const char *p = skipSp(a + 5, b);
        const char *q = p < b && *p == '(' ? closeParen(p, b) : NULL;
        if (!q) return false;
        const char *pa[6], *pb[6];
        int n = splitArgs(p + 1, q, pa, pb, 6);
        if (n < 2) return false;
        if (!(spanIsCI(pa[0], pb[0], "*") || spanIsCI(pa[0], pb[0], "6") || spanIsCI(pa[0], pb[0], "unit=*") ||
              spanIsCI(pa[0], pb[0], "unit=6")))
            return false;
        const char *f0 = pa[1], *f1 = pb[1];
        if (kw(f0, f1, "fmt")) {
            while (f0 < f1 && *f0 != '=') f0++;
            f0 = skipSp(f0 + 1, f1);
        }
        if (f0 < f1 && (*f0 == '\'' || *f0 == '"')) { fa = f0; fb = f1; }
        else if (!spanIsCI(f0, f1, "*")) return false;
        for (int i = 2; i < n; i++) {
            if (kw(pa[i], pb[i], "advance") && lineHas(pa[i], pb[i], "no")) noAdvance = true;
            else return false;
        }
        args = q + 1;
    }
    const char *ia[24], *ib[24];
    int na = 0;
    {
        const char *x = args, *y = b;
        trimSp(&x, &y);
        if (x < y) {
            na = splitArgs(x, y, ia, ib, 24);
            if (na < 0) return false;
        }
    }
    char pieces[1400];
    FBuf pc = { pieces, sizeof(pieces), 0, true };
    pieces[0] = '\0';
    int np = 0, ai = 0;
    if (fa) {
        /* the format's items, in its parentheses */
        const char *x = fa + 1, *y = fb - 1;
        trimSp(&x, &y);
        if (x < y && *x == '(' && y[-1] == ')') { x++; y--; }
        const char *fi[32], *fj[32];
        int nf = 0;
        /* split at commas outside the inner texts (quoted with the other quote) */
        {
            char oq = *fa == '\'' ? '"' : '\'';
            const char *s = x;
            for (const char *c = x; c <= y; c++) {
                if (c < y && (*c == oq || *c == *fa)) {
                    char qq = *c;
                    const char *e = c + 1;
                    while (e < y && *e != qq) e++;
                    if (e >= y) return false;
                    c = e;
                    continue;
                }
                if (c == y || *c == ',') {
                    if (nf >= 32) return false;
                    const char *p = s, *qd = c;
                    trimSp(&p, &qd);
                    if (p < qd) { fi[nf] = p; fj[nf] = qd; nf++; }
                    s = c + 1;
                }
            }
        }
        for (int i = 0; i < nf; i++) {
            const char *p = fi[i], *q = fj[i];
            if (*p == '"' || *p == '\'') {
                if (np++) fput(&pc, ", ");
                fput(&pc, "\"");
                for (const char *t = p + 1; t < q - 1; t++) {
                    if (*t == '"' || *t == '\\') fput(&pc, "\\");
                    fputn(&pc, t, 1);
                }
                fput(&pc, "\"");
                continue;
            }
            char d0 = (char)toupper((unsigned char)*p);
            long w = 0;
            if (isdigit((unsigned char)*p)) {
                const char *t = p;
                while (t < q && isdigit((unsigned char)*t)) t++;
                if (t < q && toupper((unsigned char)*t) == 'X' && t + 1 == q) {
                    isIntLit(p, t, &w);
                    if (np++) fput(&pc, ", ");
                    fput(&pc, "\"");
                    for (long s = 0; s < w && s < 40; s++) fput(&pc, " ");
                    fput(&pc, "\"");
                    continue;
                }
                return false;
            }
            if (d0 == 'X' && q == p + 1) {
                if (np++) fput(&pc, ", ");
                fput(&pc, "\" \"");
                continue;
            }
            if (ai >= na) return false;
            if (np++) fput(&pc, ", ");
            if (d0 == 'A' || d0 == 'I' || d0 == 'L' || d0 == 'G') {
                if (!xlExpr(cx, l, &pc, ia[ai], ib[ai], false)) return false;
            } else if (d0 == 'F' || d0 == 'E' || d0 == 'D') {
                const char *dot = p;
                while (dot < q && *dot != '.') dot++;
                long dd = 2;
                if (dot < q) isIntLit(dot + 1, q, &dd);
                fput(&pc, "format_float(");
                if (!xlExpr(cx, l, &pc, ia[ai], ib[ai], false)) return false;
                fputf(&pc, ", %ld)", dd);
                cx->nFmt = true;
            } else {
                return false;
            }
            ai++;
        }
        if (ai < na) return false;
    } else {
        for (int i = 0; i < na; i++) {
            if (np++) fput(&pc, ", ");
            if (!xlExpr(cx, l, &pc, ia[i], ib[i], false)) return false;
        }
    }
    if (!pc.ok) return false;
    fputf(o, "fx { %s(%s); }", noAdvance ? "print" : "println", np ? pieces : "\"\"");
    return o->ok;
}

static bool xlDecl(FCtx *cx, int l, FBuf *o) {
    int k = 0;
    for (int i = 0; i < cx->nv; i++) {
        FVar *v = &cx->v[i];
        if (v->declLine != l || !v->keep) continue;
        const char *t = typeName(v->k);
        if (!t) return false;
        if (k++) fput(o, " ");
        if (v->arr) fputf(o, "let %s: %s[] = [];", v->name, t);
        else fputf(o, "let %s: %s = %s;", v->name, t, defaultOf(v->k));
    }
    /* the names the program sets but never declares: with the last
     * declaration */
    if (l == cx->lastDecl) {
        char und[200];
        FBuf ub = { und, sizeof(und), 0, true };
        und[0] = '\0';
        int nu = 0;
        for (int i = 0; i < cx->nv; i++) {
            FVar *v = &cx->v[i];
            if (!v->needTop) continue;
            const char *t = typeName(v->k);
            if (!t) return false;
            if (k++) fput(o, " ");
            if (v->arr) fputf(o, "let %s: %s[] = [];", v->name, t);
            else fputf(o, "let %s: %s = %s;", v->name, t, defaultOf(v->k));
            fputf(&ub, "%s`%s`", nu ? ", " : "", v->name);
            nu++;
        }
        if (nu && !cx->nDecl) {
            cx->nDecl = true;
            snprintf(cx->declTxt, sizeof(cx->declTxt), "%s|%d", und, nu);
        }
    }
    return k > 0 && o->ok;
}

static bool xlAssign(FCtx *cx, int l, FBuf *o) {
    FLine *L = &cx->L[l];
    const char *x = L->la, *y = L->lb;
    const char *e = x;
    while (e < y && wordCh(*e)) e++;
    if (L->idiom == ID_POS) {
        FLine *H = &cx->L[L->splitHead];
        if (l == L->splitHead) {
            /* `p1 = index(lines(i), ',')`: the split */
            const char *p = L->ra;
            while (p < L->rb && !(kw(p, L->rb, "index") && (p == L->ra || !wordCh(p[-1])))) p++;
            const char *op = skipSp(p + 5, L->rb);
            const char *q = op < L->rb && *op == '(' ? closeParen(op, L->rb) : NULL;
            if (!q) return false;
            const char *pa[3], *pb[3];
            if (splitArgs(op + 1, q, pa, pb, 3) != 2) return false;
            fputf(o, "let %s: Text[] = split(", cx->parts);
            size_t before = o->u;
            if (!xlExpr(cx, l, o, pa[0], pb[0], false)) return false;
            snprintf(cx->splitS, sizeof(cx->splitS), "%.*s", (int)(o->u - before), o->s + before);
            fput(o, ", ");
            if (!xlExpr(cx, l, o, pa[1], pb[1], false)) return false;
            fput(o, ");");
            cx->nSplit = true;
            if (L->posLast != l) return o->ok;
        } else if (l != L->posLast) {
            return false; /* deleted by the caller */
        }
        int fields = 1;
        for (int m = L->splitHead; m <= L->posLast; m++)
            if (cx->L[m].idiom == ID_POS) fields++;
        if (l != L->splitHead) (void)H;
        else fput(o, " ");
        fputf(o, "if length(%s) != %d { ", cx->parts, fields);
        if (cx->skipVar[0]) fputf(o, "%s = %s + 1; ", cx->skipVar, cx->skipVar);
        fput(o, "continue; }");
        return o->ok;
    }
    if (L->idiom == ID_FIELD) {
        FVar *v = e == y ? findV(cx, x, y) : NULL;
        if (!v) return false;
        if (!v->keep && !v->needTop && v->firstSet == l && !v->aeth)
            fputf(o, "let %s: %s = %s[%d];", v->name, typeName(v->k ? v->k : FK_TEXT), cx->parts, L->field);
        else fputf(o, "%s = %s[%d];", v->name, cx->parts, L->field);
        return o->ok;
    }
    if (e == y) {
        FVar *v = findV(cx, x, y);
        if (!v) return false;
        bool let = !v->keep && !v->needTop && !v->declLine && !v->aeth && v->firstSet == l;
        if (let) {
            int k = v->k ? v->k : exprKind(cx, L->ra, L->rb);
            const char *t = typeName(k);
            if (!t) return false;
            fputf(o, "let %s: %s = ", v->name, t);
        } else {
            fputf(o, "%s = ", v->name);
        }
        if (!xlExpr(cx, l, o, L->ra, L->rb, false)) return false;
        fput(o, ";");
        return o->ok;
    }
    /* `A(i) = v` */
    const char *p = skipSp(e, y);
    if (p >= y || *p != '(') return false;
    const char *q = closeParen(p, y);
    if (!q || skipSp(q + 1, y) != y) return false;
    FVar *v = findV(cx, x, e);
    if (!v || !v->arr) return false;
    const char *ia = p + 1, *ib = q;
    trimSp(&ia, &ib);
    /* an append: the same test the plan made */
    bool ap = false;
    appendSeq(cx, v, l, &ap, NULL);
    if (ap) {
        fputf(o, "%s = %s + [", v->name, v->name);
        if (!xlExpr(cx, l, o, L->ra, L->rb, false)) return false;
        fput(o, "];");
        if (!cx->nApp) {
            cx->nApp = true;
            snprintf(cx->appA, sizeof(cx->appA), "%s", v->name);
        }
        return o->ok;
    }
    fputf(o, "%s[", v->name);
    if (!xlIndex(cx, l, o, ia, ib)) return false;
    fput(o, "] = ");
    if (!xlExpr(cx, l, o, L->ra, L->rb, false)) return false;
    fput(o, ";");
    return o->ok;
}

static bool xlRead(FCtx *cx, int l, FBuf *o) {
    FLine *L = &cx->L[l];
    const char *p = skipSp(L->a + 4, L->b);
    const char *q = p < L->b && *p == '(' ? closeParen(p, L->b) : NULL;
    if (!q) return false;
    const char *pa[6], *pb[6];
    int n = splitArgs(p + 1, q, pa, pb, 6);
    if (n < 2 || spanIsCI(pa[0], pb[0], "*") || spanIsCI(pa[0], pb[0], "5")) return false;
    const char *x = skipSp(q + 1, L->b), *y = L->b;
    trimSp(&x, &y);
    FVar *v = isIdent(x, y) ? findV(cx, x, y) : NULL;
    if (!v) return false;
    int k = readKind(cx, v);
    char src[300];
    FBuf sb = { src, sizeof(src), 0, true };
    src[0] = '\0';
    if (L->idiom == ID_FIELD) fputf(&sb, "%s[%d]", cx->parts, L->field);
    else if (!xlExpr(cx, l, &sb, pa[0], pb[0], false)) return false;
    if (!sb.ok) return false;
    if (k == FK_TEXT) fputf(o, "let %s: Text = %s;", v->name, src);
    else fputf(o, "let (%s, %sOk) = try_parse_%s(%s);", v->name, v->name, k == FK_INT ? "int" : "real", src);
    if (!cx->nRead) {
        cx->nRead = true;
        snprintf(cx->readV, sizeof(cx->readV), "%s", v->name);
    } else if (!cx->readV[0]) {
        snprintf(cx->readV, sizeof(cx->readV), "%s", v->name);
    }
    return o->ok;
}

/* the upper bound of a `do` over an array's items: `length(xs)` */
static bool boundIsLength(FCtx *cx, int l, char *out, size_t n) {
    FLine *L = &cx->L[l];
    long t;
    if (!isIntLit(L->ta, L->tb, &t) || t <= 0) return false;
    size_t vn = (size_t)(L->vb - L->va);
    int end = L->closer ? L->closer : cx->n;
    for (int i = 0; i < cx->nv; i++) {
        FVar *v = &cx->v[i];
        if (!v->arr || v->size != t) continue;
        size_t an = strlen(v->name);
        for (int m = l + 1; m < end; m++) {
            FLine *M = &cx->L[m];
            for (const char *c = M->a; c && c + an + vn + 2 <= M->b; c++)
                if (strncasecmp(c, v->name, an) == 0 && (c == M->a || !wordCh(c[-1])) && c[an] == '(' &&
                    strncasecmp(c + an + 1, L->va, vn) == 0 && c[an + 1 + vn] == ')') {
                    snprintf(out, n, "length(%s)", v->name);
                    return true;
                }
        }
    }
    return false;
}

static XlRes xlLineInner(FCtx *cx, int l, FBuf *o) {
    FLine *L = &cx->L[l];
    switch (L->kind) {
    case FL_COMMENT:
        fputf(o, "// %.*s", (int)(L->cb - L->ca), L->ca);
        return o->ok ? XL_OK : XL_FAIL;
    case FL_PROGRAM:
        fput(o, "fn main() -> Void {");
        return XL_OK;
    case FL_IMPLICIT:
        if (cx->mainLine == l) { fput(o, "fn main() -> Void {"); return XL_OK; }
        return XL_DELETE;
    case FL_DECL:
        return xlDecl(cx, l, o) ? XL_OK : (o->ok && o->u == 0 ? XL_DELETE : XL_FAIL);
    case FL_DO: {
        if (L->step) return XL_FAIL;
        FVar *v = findV(cx, L->va, L->vb);
        if (!v) return XL_FAIL;
        char from[200], to[200];
        FBuf fb = { from, sizeof(from), 0, true }, tb = { to, sizeof(to), 0, true };
        from[0] = to[0] = '\0';
        if (!xlExpr(cx, l, &fb, L->fa, L->fb, true) || !fb.ok) return XL_FAIL;
        if (!boundIsLength(cx, l, to, sizeof(to)))
            if (!xlExpr(cx, l, &tb, L->ta, L->tb, true) || !tb.ok) return XL_FAIL;
        if (L->idiom == ID_SEARCH_DO) {
            fputf(o, "let %s: Int = ", v->name);
            if (v->shifted) minusOne(o, from);
            else fput(o, from);
            fput(o, ";");
            return o->ok ? XL_OK : XL_FAIL;
        }
        fputf(o, "loop %s in ", v->name);
        if (v->shifted) {
            minusOne(o, from);
            fputf(o, "..%s {", to);
        } else {
            fputf(o, "%s..", from);
            plusOne(o, to);
            fput(o, " {");
        }
        if (v->shifted && v->idxUse && !cx->nLoop) {
            /* an array the loop indexes with it */
            size_t vn = strlen(v->name);
            int end = L->closer ? L->closer : cx->n;
            for (int m = l + 1; m < end && !cx->loopA[0]; m++) {
                FLine *M = &cx->L[m];
                for (const char *c = M->a; c && c + vn + 3 <= M->b; c++) {
                    if (*c != '(' || strncasecmp(c + 1, v->name, vn) != 0 || c[1 + vn] != ')') continue;
                    const char *n1 = c, *n0 = c;
                    while (n0 > M->a && wordCh(n0[-1])) n0--;
                    FVar *arr = n0 < n1 ? findV(cx, n0, n1) : NULL;
                    if (arr && arr->arr) { snprintf(cx->loopA, sizeof(cx->loopA), "%s", arr->name); break; }
                }
            }
            if (cx->loopA[0]) {
                cx->nLoop = true;
                snprintf(cx->loopV, sizeof(cx->loopV), "%s", v->name);
            }
        }
        return o->ok ? XL_OK : XL_FAIL;
    }
    case FL_DOWHILE:
        if (!L->xa) { fput(o, "loop {"); return XL_OK; }
        fput(o, "loop ");
        if (!xlCond(cx, l, o, L->xa, L->xb)) return XL_FAIL;
        fput(o, " {");
        return o->ok ? XL_OK : XL_FAIL;
    case FL_ENDDO:
        if (L->idiom == ID_SEARCH_END && L->searchDo < 0) {
            /* the head is Aether's: `loop j < ...` */
            FLine *O = &cx->L[-L->searchDo];
            const char *v0 = skipSp(O->a + 4, O->b), *v1 = v0;
            while (v1 < O->b && wordCh(*v1)) v1++;
            fputf(o, "%.*s = %.*s + 1; }", (int)(v1 - v0), v0, (int)(v1 - v0), v0);
            return o->ok ? XL_OK : XL_FAIL;
        }
        if (L->idiom == ID_SEARCH_END) {
            FLine *D = &cx->L[L->searchDo];
            fputf(o, "%.*s = %.*s + 1; }", (int)(D->vb - D->va), D->va, (int)(D->vb - D->va), D->va);
            return o->ok ? XL_OK : XL_FAIL;
        }
        fput(o, "}");
        return XL_OK;
    case FL_ENDIF:
    case FL_ENDPROG:
        fput(o, "}");
        return XL_OK;
    case FL_IFTHEN:
        fput(o, "if ");
        if (!xlCond(cx, l, o, L->xa, L->xb)) return XL_FAIL;
        fput(o, " {");
        return o->ok ? XL_OK : XL_FAIL;
    case FL_ELSEIF:
        fput(o, "} else if ");
        if (!xlCond(cx, l, o, L->xa, L->xb)) return XL_FAIL;
        fput(o, " {");
        return o->ok ? XL_OK : XL_FAIL;
    case FL_ELSE:
        fput(o, "} else {");
        return XL_OK;
    case FL_IFONE:
        if (L->idiom == ID_SEARCH_IF) {
            FLine *D = &cx->L[L->searchDo];
            FVar *v = findV(cx, D->va, D->vb);
            char to[200];
            FBuf tb = { to, sizeof(to), 0, true };
            to[0] = '\0';
            if (!v || !xlExpr(cx, l, &tb, D->ta, D->tb, true) || !tb.ok) return XL_FAIL;
            fputf(o, "loop %s < %s && ", v->name, to);
            /* the condition, turned: `a == b` is `a != b` */
            char cond[400];
            FBuf cb = { cond, sizeof(cond), 0, true };
            cond[0] = '\0';
            if (!xlCond(cx, l, &cb, L->xa, L->xb) || !cb.ok) return XL_FAIL;
            char *eq = strstr(cond, " == ");
            if (eq && !strstr(cond, "&&") && !strstr(cond, "||") && !strstr(eq + 4, " == ")) {
                eq[1] = '!';
                fput(o, cond);
            } else {
                fputf(o, "!(%s)", cond);
            }
            fput(o, " {");
            if (!cx->nSearch) {
                cx->nSearch = true;
                snprintf(cx->searchV, sizeof(cx->searchV), "%s", v->name);
            }
            return o->ok ? XL_OK : XL_FAIL;
        }
        fput(o, "if ");
        if (!xlCond(cx, l, o, L->xa, L->xb)) return XL_FAIL;
        fput(o, " { ");
        if (!xlSimple(cx, l, o, L->sa, L->sb)) return XL_FAIL;
        fput(o, " }");
        return o->ok ? XL_OK : XL_FAIL;
    case FL_CYCLE:
        fput(o, "continue;");
        return XL_OK;
    case FL_EXIT:
        fput(o, "break;");
        return XL_OK;
    case FL_STOP:
        fput(o, "return;");
        return XL_OK;
    case FL_ASSIGN:
        if (L->idiom == ID_POS && l != L->splitHead && l != L->posLast) return XL_DELETE;
        return xlAssign(cx, l, o) ? XL_OK : XL_FAIL;
    case FL_READ:
        return xlRead(cx, l, o) ? XL_OK : XL_FAIL;
    case FL_WRITE:
        return xlWrite(cx, l, o) ? XL_OK : XL_FAIL;
    default:
        return XL_FAIL;
    }
}

/* line l in Aether's words; *changed false when it is Aether's already */
static XlRes xlLine(FCtx *cx, int l, char *out, size_t n) {
    FLine *L = &cx->L[l];
    out[0] = '\0';
    if (L->kind == FL_AETH || L->kind == FL_BLANK) return XL_FAIL;
    FBuf o = { out, n, 0, true };
    XlRes r = xlLineInner(cx, l, &o);
    if (r == XL_FAIL || !o.ok) return XL_FAIL;
    /* a trailing `!` comment stays, as `//` */
    if (r == XL_OK && L->kind != FL_COMMENT && L->ca && L->ca < L->cb)
        fputf(&o, " // %.*s", (int)(L->cb - L->ca), L->ca);
    if (l == cx->mainLine && L->kind != FL_IMPLICIT) {
        /* no `program` line and no `fn main()`: this line opens it */
        char tmp[1400];
        snprintf(tmp, sizeof(tmp), "fn main() -> Void {%s%s", r == XL_DELETE ? "" : " ", r == XL_DELETE ? "" : out);
        snprintf(out, n, "%s", tmp);
        r = XL_OK;
    }
    return o.ok ? r : XL_FAIL;
}

static bool sameCode(const char *a, const char *b, const char *t) {
    /* Fortran's `nc = 0` is Aether's `nc = 0;` */
    while (b > a && (b[-1] == ';' || b[-1] == ' ')) b--;
    size_t tn = strlen(t);
    while (tn > 0 && (t[tn - 1] == ';' || t[tn - 1] == ' ')) tn--;
    return (size_t)(b - a) == tn && strncmp(a, t, tn) == 0;
}

/* line l is Fortran this file can write, and not Aether's already */
static XlRes xlChanged(FCtx *cx, int l, char *out, size_t n) {
    XlRes r = xlLine(cx, l, out, n);
    if (r == XL_OK && sameCode(cx->L[l].a, cx->L[l].b, out) && !cx->L[l].ca) return XL_FAIL;
    return r;
}

/* ---- the hint ---- */

enum {
    FF_COMMENT = 1, FF_DECL = 2, FF_DO = 4, FF_IF = 8, FF_END = 16, FF_INDEX = 32, FF_APPEND = 64,
    FF_READ = 128, FF_WRITE = 256, FF_OPS = 512, FF_CYCLE = 1024, FF_SPLIT = 2048
};

static unsigned formsOf(FCtx *cx, int l) {
    FLine *L = &cx->L[l];
    unsigned f = 0;
    switch (L->kind) {
    case FL_COMMENT: f |= FF_COMMENT; break;
    case FL_DECL: f |= FF_DECL; break;
    case FL_DO: case FL_DOWHILE: f |= FF_DO; break;
    case FL_IFTHEN: case FL_ELSEIF: case FL_ELSE: case FL_IFONE: f |= FF_IF; break;
    case FL_ENDDO: case FL_ENDIF: case FL_ENDPROG: f |= FF_END; break;
    case FL_READ: f |= FF_READ; break;
    case FL_WRITE: f |= FF_WRITE; break;
    case FL_CYCLE: case FL_EXIT: f |= FF_CYCLE; break;
    default: break;
    }
    if (L->idiom == ID_POS || L->idiom == ID_FIELD) f |= FF_SPLIT;
    if (L->a && (lineHas(L->a, L->b, ".or.") || lineHas(L->a, L->b, ".and.") || lineHas(L->a, L->b, "/=")))
        f |= FF_OPS;
    if (L->kind == FL_ASSIGN && L->la < L->lb && L->lb[-1] == ')') f |= FF_INDEX;
    return f;
}

static void restNote(FCtx *cx, const bool *told, char *note, size_t n) {
    unsigned forms = 0;
    int count = 0, first = 0, last = 0;
    char xl[1400];
    for (int l = 1; l <= cx->n; l++) {
        if (told[l]) continue;
        FLine *L = &cx->L[l];
        if (L->kind == FL_AETH || L->kind == FL_BLANK) continue;
        XlRes r = xlChanged(cx, l, xl, sizeof(xl));
        unsigned f = formsOf(cx, l);
        if (r == XL_FAIL && !f) continue;
        if (r == XL_FAIL && L->kind == FL_ASSIGN && !(f & FF_INDEX)) continue;
        forms |= f;
        count++;
        if (!first) first = l;
        last = l;
    }
    if (count < 2) return;
    const char *items[14];
    int ni = 0;
    if (forms & FF_COMMENT) items[ni++] = "a comment begins with `//`";
    if (forms & FF_DECL) items[ni++] = "a name is declared with `let` and its type and a first value, `let nc: Int = 0;`";
    if (forms & FF_DO) items[ni++] = "`do i = 1, n` over a list is `loop i in 0..n {`, and `do while (c)` is `loop c {`";
    if (forms & FF_IF) items[ni++] = "`if (c) then` is `if c {`, and `else` is `} else {`";
    if (forms & FF_END) items[ni++] = "each `end do` and `end if` is `}`";
    if (forms & FF_OPS) items[ni++] = "`/=` is `!=`, `.and.` is `&&`, `.or.` is `||` and `.not.` is `!`";
    if (forms & FF_CYCLE) items[ni++] = "`cycle` is `continue;` and `exit` is `break;`";
    if (forms & FF_INDEX) items[ni++] = "an index counts from 0 in `[ ]`: `xs(1)` is `xs[0]`";
    if (forms & FF_SPLIT) items[ni++] = "`split(s, \",\")` gives a line's fields";
    if (forms & FF_READ) items[ni++] = "`read(t, *, iostat=ios) x` is `let (x, xOk) = try_parse_int(t);`, and `ios /= 0` is `!xOk`";
    if (forms & FF_WRITE) items[ni++] = "`write(*, '(A, F0.2)') s, x` is `fx { println(s, format_float(x, 2)); }`";
    char body[1000];
    size_t bu = (size_t)snprintf(body, sizeof(body), " %d more lines, %d to %d, are still Fortran, and the build tells "
                                 "them a few at a time: in Aether, ", count, first, last);
    int shown = 0;
    for (int i = 0; i < ni; i++) {
        size_t il = strlen(items[i]);
        if (bu + 2 + il + 24 > 800 && shown > 0) break;
        bu += (size_t)snprintf(body + bu, sizeof(body) - bu, "%s%s", shown == 0 ? "" : "; ", items[i]);
        shown++;
    }
    if (shown < ni) snprintf(body + bu, sizeof(body) - bu, "; the rest line by line.");
    else snprintf(body + bu, sizeof(body) - bu, ".");
    size_t nl = strlen(note);
    if (nl < n) snprintf(note + nl, n - nl, "%s", body);
}

/* `end do`, `end if`, `end program`: as the program writes it */
static void closerWord(FCtx *cx, int e, char *w, size_t n) {
    FLine *E = &cx->L[e];
    snprintf(w, n, "%.*s", (int)(E->b - E->a), E->a);
}

static bool isOpener(int k) { return k == FL_DO || k == FL_DOWHILE || k == FL_IFTHEN || k == FL_PROGRAM; }

static PSCAL_THREAD_LOCAL char g_fortranHint[4000];
static PSCAL_THREAD_LOCAL FCtx g_fcx;

static FCtx *planFor(const char *src) {
    FCtx *cx = &g_fcx;
    if (cx->L) free(cx->L);
    memset(cx, 0, sizeof(*cx));
    cx->src = src;
    hintLinesReset();
    int n = 0;
    while (lineAt(src, n + 1)) n++;
    if (n == 0 || n > 20000) return NULL;
    cx->n = n;
    cx->L = (FLine *)calloc((size_t)n + 2, sizeof(FLine));
    if (!cx->L) return NULL;
    for (int l = 1; l <= n; l++) classify(cx, l);
    blocks(cx);
    plan(cx);
    return cx;
}

/* the told lines, as the hint gives them */
typedef struct {
    int line;
    char text[700];
    bool del;
    int closer;
} Told;

static const char *fortranHint(int line, const char *lead) {
    const char *src = aetherGetLastSource();
    if (!src || line < 1) return NULL;
    if (!aetherLooksLikeFortran(src)) return NULL;
    FCtx *cx = planFor(src);
    if (!cx || line > cx->n) return NULL;
    char xl[1400];
    int target = line;
    XlRes r = xlChanged(cx, line, xl, sizeof(xl));
    if (r == XL_FAIL) {
        /* the parser can stop a line late: the code line before it */
        target = 0;
        for (int l = line - 1; l >= 1 && l >= line - 2; l--) {
            if (cx->L[l].kind == FL_BLANK) continue;
            if (xlChanged(cx, l, xl, sizeof(xl)) != XL_FAIL) target = l;
            break;
        }
        if (!target) return NULL;
    }
    /* a block's end: its opener, when that is still Fortran */
    {
        int k = cx->L[target].kind;
        if ((k == FL_ENDDO || k == FL_ENDIF || k == FL_ELSE || k == FL_ELSEIF) && cx->L[target].opener) {
            int op = cx->L[target].opener;
            if (xlChanged(cx, op, xl, sizeof(xl)) != XL_FAIL) target = op;
        }
    }
    /* the lines just above that are still Fortran: told first */
    for (int back = 0; back < 3; back++) {
        int l = target - 1;
        while (l >= 1 && cx->L[l].kind == FL_BLANK) l--;
        if (l < 1) break;
        int k = cx->L[l].kind;
        if (k == FL_ENDDO || k == FL_ENDIF || k == FL_ENDPROG || k == FL_ELSE || k == FL_ELSEIF) break;
        if (xlChanged(cx, l, xl, sizeof(xl)) == XL_FAIL) break;
        target = l;
    }
    bool *told = (bool *)calloc((size_t)cx->n + 2, sizeof(bool));
    if (!told) return NULL;
    static PSCAL_THREAD_LOCAL Told items[12];
    int ni = 0;
    size_t total = 0;
    for (int l = target; l <= cx->n && ni < 12; l++) {
        if (told[l]) continue;
        FLine *L = &cx->L[l];
        if (L->kind == FL_BLANK || L->kind == FL_AETH) continue;
        if (l > target && (L->kind == FL_ENDDO || L->kind == FL_ENDIF || L->kind == FL_ENDPROG ||
                           L->kind == FL_ELSE || L->kind == FL_ELSEIF)) {
            /* a block's end that is not told with its opener: stop */
            if (!told[L->opener]) break;
        }
        int nTold = 0;
        for (int i = 0; i < ni; i++)
            if (!items[i].del) nTold++;
        if (l > target && nTold >= 4 && l > line) break;
        if (l > target && nTold >= 7) break;
        XlRes lr = xlChanged(cx, l, xl, sizeof(xl));
        if (lr == XL_FAIL) {
            if (l == target) break;
            continue;
        }
        Told *t = &items[ni];
        memset(t, 0, sizeof(*t));
        t->line = l;
        t->del = lr == XL_DELETE;
        snprintf(t->text, sizeof(t->text), "%s", xl);
        if (total + strlen(xl) > 1500 && ni > 0) break;
        total += strlen(xl);
        told[l] = true;
        ni++;
        /* its end, `}`, told with it */
        if (isOpener(L->kind) && L->idiom != ID_SEARCH_DO && L->closer && cx->L[L->closer].kind != FL_AETH) {
            t->closer = L->closer;
            told[L->closer] = true;
        }
        if (l == cx->mainLine && !isOpener(L->kind) && cx->endProg && cx->L[cx->endProg].kind == FL_ENDPROG) {
            t->closer = cx->endProg;
            told[cx->endProg] = true;
        }
        /* a search's three lines, together */
        if (L->idiom == ID_SEARCH_DO || L->idiom == ID_SEARCH_IF) {
            int d = L->searchDo;
            for (int m = d; m <= d + 2 && ni < 12; m++) {
                if (told[m]) continue;
                XlRes mr = xlChanged(cx, m, xl, sizeof(xl));
                if (mr == XL_FAIL) continue;
                Told *u = &items[ni++];
                memset(u, 0, sizeof(*u));
                u->line = m;
                snprintf(u->text, sizeof(u->text), "%s", xl);
                total += strlen(xl);
                told[m] = true;
            }
        }
        /* a split's lines, together */
        if ((L->idiom == ID_POS || L->idiom == ID_FIELD) && ni < 12) {
            for (int m = L->splitHead; m <= cx->n && ni < 12; m++) {
                FLine *M = &cx->L[m];
                if (told[m] || M->splitHead != L->splitHead || (M->idiom != ID_POS && M->idiom != ID_FIELD)) continue;
                XlRes mr = xlChanged(cx, m, xl, sizeof(xl));
                if (mr == XL_FAIL) continue;
                Told *u = &items[ni++];
                memset(u, 0, sizeof(*u));
                u->line = m;
                u->del = mr == XL_DELETE;
                snprintf(u->text, sizeof(u->text), "%s", xl);
                total += strlen(xl);
                told[m] = true;
            }
        }
    }
    /* in line order, the first told line first */
    for (int i = 1; i < ni; i++)
        for (int j = i; j > 1 && items[j].line < items[j - 1].line; j--) {
            Told t = items[j];
            items[j] = items[j - 1];
            items[j - 1] = t;
        }
    if (ni == 0) { free(told); return NULL; }
    FBuf h = { g_fortranHint, sizeof(g_fortranHint), 0, true };
    g_fortranHint[0] = '\0';
    if (lead) fput(&h, lead);
    /* the first told line */
    int fi = 0;
    while (fi < ni && items[fi].del) fi++;
    if (fi < ni) {
        Told *t = &items[fi];
        if (t->line == line && !lead) fputf(&h, "this is Fortran: in Aether the line is `%s`.", t->text);
        else fputf(&h, "this is Fortran: in Aether line %d is `%s`.", t->line, t->text);
        if (t->closer) {
            char w[80];
            closerWord(cx, t->closer, w, sizeof(w));
            fputf(&h, " Its `%s`, line %d, becomes `}`.", w, t->closer);
        }
    } else {
        fput(&h, "this is Fortran:");
    }
    int rest[12], nr = 0;
    for (int i = 0; i < ni; i++)
        if (i != fi && !items[i].del) rest[nr++] = i;
    if (nr == 1) {
        Told *t = &items[rest[0]];
        fputf(&h, " Line %d is Fortran too: in Aether it is `%s`", t->line, t->text);
        if (t->closer) {
            char w[80];
            closerWord(cx, t->closer, w, sizeof(w));
            fputf(&h, " (its `%s`, line %d, `}`)", w, t->closer);
        }
        fput(&h, ".");
    } else if (nr > 1) {
        fput(&h, " Lines ");
        for (int i = 0; i < nr; i++) fputf(&h, "%s%d", i == 0 ? "" : i == nr - 1 ? " and " : ", ", items[rest[i]].line);
        fput(&h, " are Fortran too: in Aether they are ");
        for (int i = 0; i < nr; i++) {
            Told *t = &items[rest[i]];
            fputf(&h, "%s`%s`", i == 0 ? "" : i == nr - 1 ? " and " : ", ", t->text);
            if (t->closer) {
                char w[80];
                closerWord(cx, t->closer, w, sizeof(w));
                fputf(&h, " (its `%s`, line %d, `}`)", w, t->closer);
            }
        }
        fput(&h, ".");
    }
    int dels[12], nd = 0;
    for (int i = 0; i < ni; i++)
        if (items[i].del) dels[nd++] = items[i].line;
    if (nd) {
        fput(&h, nd == 1 ? " Delete line " : " Delete lines ");
        for (int i = 0; i < nd; i++) fputf(&h, "%s%d", i == 0 ? "" : i == nd - 1 ? " and " : ", ", dels[i]);
        bool decl = false, impl = false, pos = false;
        for (int i = 0; i < nd; i++) {
            int k = cx->L[dels[i]].kind;
            decl |= k == FL_DECL;
            impl |= k == FL_IMPLICIT;
            pos |= cx->L[dels[i]].idiom == ID_POS;
        }
        fputf(&h, ":%s%s%s", impl ? " Aether declares every name, so it has no `implicit none`;" : "",
              decl ? " a name that needs no declaration at the top is declared where it is first set;" : "",
              pos ? " `split` finds every comma at once;" : "");
        if (h.ok && h.u && h.s[h.u - 1] == ';') { h.s[h.u - 1] = '.'; }
    }
    /* notes */
    if (cx->nDecl) {
        char und[200];
        int nu = 0;
        sscanf(strchr(cx->declTxt, '|') ? strchr(cx->declTxt, '|') + 1 : "0", "%d", &nu);
        snprintf(und, sizeof(und), "%.*s", (int)(strchr(cx->declTxt, '|') - cx->declTxt), cx->declTxt);
        fputf(&h, " %s %s never declared, in Fortran either: in Aether %s declared with the others.", und,
              nu > 1 ? "are" : "is", nu > 1 ? "they are" : "it is");
    }
    if (cx->nLoop) {
        fputf(&h, " Aether counts from 0, and `loop %s in a..b` stops before `b`: `%s[%s]` is the item Fortran's `%s(%s)` was.",
              cx->loopV, cx->loopA, cx->loopV, cx->loopA, cx->loopV);
    }
    if (cx->nApp) {
        fputf(&h, " An Aether list grows as it is given items: `%s(n) = v` on the next free place is `%s = %s + [v];`.",
              cx->appA, cx->appA, cx->appA);
    }
    if (cx->nSplit) {
        fputf(&h, " `split(%s, \",\")` gives the line's fields, from `%s[0]`: Fortran's `index` and substrings find "
                  "them one by one.", cx->splitS, cx->parts);
    }
    if (cx->nRead && cx->readV[0]) {
        fputf(&h, " `try_parse_int` and `try_parse_real` say whether the text was a number: `%sOk` is what `iostat` "
                  "said, so `ios /= 0` is `!%sOk`.", cx->readV, cx->readV);
    }
    if (cx->nSearch) {
        fputf(&h, " Aether's loop variable lives only in its loop, so a search that needs `%s` after it keeps its own "
                  "`%s`, counted from 0: not found, it ends past the last item.", cx->searchV, cx->searchV);
    }
    if (cx->nCmp) {
        char *bar = strchr(cx->cmpTxt, '|');
        char *bar2 = bar ? strchr(bar + 1, '|') : NULL;
        if (bar2) {
            *bar = *bar2 = '\0';
            fputf(&h, " `%s` counts from 0 here, one less than Fortran's, so `%s` is `%s`.", cx->cmpTxt, bar + 1, bar2 + 1);
        }
    }
    if (cx->nTrim) fput(&h, " An Aether `Text` has no fixed length, so it needs no `trim`.");
    char note[1100] = "";
    restNote(cx, told, note, sizeof(note));
    fput(&h, note);
    free(told);
    return h.ok ? g_fortranHint : NULL;
}

const char *aetherFortranLineHint(int line) { return fortranHint(line, NULL); }

/* SCOPE-001 on a name the program uses on a line that is still Fortran */
const char *aetherFortranNameHint(const char *ident) {
    const char *src = aetherGetLastSource();
    size_t L = ident ? strlen(ident) : 0;
    if (!src || L == 0 || L > 40 || !aetherLooksLikeFortran(src)) return NULL;
    FCtx *cx = planFor(src);
    if (!cx) return NULL;
    char xl[1400];
    for (int l = 1; l <= cx->n; l++) {
        FLine *F = &cx->L[l];
        if (F->kind == FL_AETH || F->kind == FL_BLANK || F->kind == FL_COMMENT) continue;
        bool hit = false;
        for (const char *c = F->a; c + L <= F->b && !hit; c++)
            hit = strncasecmp(c, ident, L) == 0 && (c == F->a || !wordCh(c[-1])) && (c + L == F->b || !wordCh(c[L]));
        if (!hit) continue;
        if (xlChanged(cx, l, xl, sizeof(xl)) == XL_FAIL) continue;
        char lead[120];
        snprintf(lead, sizeof(lead), "`%s` is on line %d, which is still Fortran: ", ident, l);
        return fortranHint(l, lead);
    }
    return NULL;
}
