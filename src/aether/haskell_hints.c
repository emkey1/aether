/* Haskell lines in Aether's words.
 *
 * A hurried model with Haskell habits writes `import qualified Data.Map as
 * Map`, a `splitOn :: Char -> String -> [String]` helper, `main :: IO ()` and
 * `main = do`, `let loans = [...]`, a list comprehension that parses with
 * `readMaybe`, `Map.fromListWith (+) [...]`, `mapM_ (\(k, v) -> printf ...)
 * (Map.toList m)`, `maximumBy (comparing snd)` and `putStrLn $ "..." ++ show
 * n` (a walk-ahead of a model tester's Haskell series, 2026-12-07). Each was
 * told one line at a time and in no Haskell word: "'import' is not Aether
 * syntax" with `use "module_name";`, then "unexpected token '--'". When the
 * program is plainly Haskell, an error on a Haskell line is told the
 * statement as Aether writes it (a comprehension, a fold or a `mapM_` as a
 * loop, a tuple as a record), and, as for Perl, Dart and R, the first hint
 * ends with the count of the other Haskell lines and the Aether form of each
 * Haskell form they use.
 *
 * aetherHaskellLineHint(line) gives that hint, or NULL when the program is
 * not Haskell or the line is not one this file knows. */

#include "aether/haskell_hints.h"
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
} HBuf;

static void bputn(HBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(HBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bfmt(HBuf *b, const char *fmt, ...) {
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

static void binit(HBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = true;
    s[0] = '\0';
}

/* a Haskell name: letters, digits, `_` and `'` */
static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_' || c == '\''; }
static bool symCh(char c) { return c && strchr("!#$%&*+./<=>?@\\^|-~:", c) != NULL; }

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
    return startsWith(a, b, w) && (a + wl == b || !wordCh(a[wl]));
}

static bool endsWord(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) >= wl && !strncmp(b - wl, w, wl) && (b - wl == a || !wordCh(b[-(long)wl - 1]));
}

static const char *skipSpH(const char *c, const char *b) {
    while (c < b && (*c == ' ' || *c == '\t')) c++;
    return c;
}

static const char *lineAt(const char *src, int line) { return hintLineAt(src, line); }

static const char *lineEnd(const char *ls) {
    const char *e = strchr(ls, '\n');
    return e ? e : ls + strlen(ls);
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

/* ---- literals and comments ---- */

/* The closing quote of the literal that opens at q (a string, or a char
 * `'c'` that does not end a name like `foldl'`), or NULL. */
static const char *litEnd(const char *q, const char *a, const char *b) {
    if (*q == '"') {
        for (q++; q < b && *q != '"'; q++)
            if (*q == '\\' && q + 1 < b) q++;
        return q < b ? q : b;
    }
    if (*q == '\'' && (q == a || !wordCh(q[-1])) && q + 2 < b) {
        if (q[1] == '\\' && q + 3 < b && q[3] == '\'') return q + 3;
        if (q[1] != '\\' && q[2] == '\'') return q + 2;
    }
    return NULL;
}

/* The code of [a, b) before a `--` comment. */
static const char *codeEnd(const char *a, const char *b) {
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(q, a, b);
        if (le) {
            q = le;
            continue;
        }
        if (q + 1 < b && q[0] == '-' && q[1] == '-' && (q == a || !symCh(q[-1]))) {
            const char *e = q;
            while (e < b && *e == '-') e++;
            if (e == b || !symCh(*e)) return q;
        }
    }
    return b;
}

static bool hasWord(const char *a, const char *b, const char *w) {
    size_t l = strlen(w);
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(q, a, b);
        if (le) {
            q = le;
            continue;
        }
        if ((q == a || !wordCh(q[-1])) && (size_t)(b - q) >= l && !strncmp(q, w, l) &&
            (q + l == b || !wordCh(q[l])))
            return true;
    }
    return false;
}

static bool hasText(const char *a, const char *b, const char *w) {
    size_t l = strlen(w);
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(q, a, b);
        if (le) {
            q = le;
            continue;
        }
        if ((size_t)(b - q) >= l && !strncmp(q, w, l)) return true;
    }
    return false;
}

/* ---- the program's lines and statements ---- */

#define HMAXLINES 700

static PSCAL_THREAD_LOCAL const char *g_src;
static PSCAL_THREAD_LOCAL unsigned long g_idxSum, g_noteSum, g_lastSum;
static PSCAL_THREAD_LOCAL int g_lastLine;
static PSCAL_THREAD_LOCAL int g_nl;
/* each line's statement (its first line), 0 for a blank or a comment; and
 * its indent */
static PSCAL_THREAD_LOCAL short g_start[HMAXLINES + 2];
static PSCAL_THREAD_LOCAL short g_ind[HMAXLINES + 2];
/* a line that starts a binding of a `let` block opened above it: its `let`
 * is implied */
static PSCAL_THREAD_LOCAL bool g_letb[HMAXLINES + 2];
static PSCAL_THREAD_LOCAL char g_hint[3600];
static PSCAL_THREAD_LOCAL char g_join[4000];
static PSCAL_THREAD_LOCAL int g_depth;

static bool lineCode(int line, const char **a, const char **b) {
    const char *ls = lineAt(g_src, line);
    if (!ls) return false;
    *a = ls;
    *b = codeEnd(ls, lineEnd(ls));
    trim(a, b);
    return true;
}

static int indentOf(const char *ls) {
    int n = 0;
    while (ls[n] == ' ' || ls[n] == '\t') n++;
    return n;
}

/* a line Aether ends: `;`, `{`, `}`, or a `//` comment */
static bool aetherEnded(int l) {
    const char *a, *b;
    if (!lineCode(l, &a, &b) || a >= b) return false;
    return b[-1] == ';' || b[-1] == '{' || b[-1] == '}' || startsWith(a, b, "//");
}

static bool importLine(const char *a, const char *b) {
    return startsWord(a, b, "import") || startsWord(a, b, "module") || startsWith(a, b, "{-#");
}

static bool buildIndex(void) {
    unsigned long sum = srcSum(g_src);
    if (sum == g_idxSum) return g_nl > 0;
    g_idxSum = sum;
    int n = lineCount(g_src);
    if (n > HMAXLINES) {
        g_nl = 0;
        return false;
    }
    g_nl = n;
    int prev = 0;
    /* a `let` block of a `do` block: `let sales = [...]` with `parsed = ...`
     * below it at the column of `sales` (round 935) */
    int letInd = -1, letCol = -1;
    for (int l = 1; l <= n; l++) {
        const char *ls = lineAt(g_src, l), *a, *b;
        g_start[l] = 0;
        g_letb[l] = false;
        g_ind[l] = (short)(ls ? indentOf(ls) : 0);
        if (!lineCode(l, &a, &b) || a >= b) continue;
        if (letCol >= 0 && g_ind[l] <= letInd) letCol = letInd = -1;
        if (letCol >= 0 && g_ind[l] == letCol && prev && !aetherEnded(prev) &&
            (islower((unsigned char)*a) || *a == '_' || *a == '(') && !startsWord(a, b, "in")) {
            g_start[l] = (short)l;
            g_letb[l] = true;
            prev = l;
            continue;
        }
        if (!prev) {
            g_start[l] = (short)l;
        } else {
            int s = g_start[prev];
            const char *pa, *pb;
            lineCode(prev, &pa, &pb);
            const char *sa, *sb;
            lineCode(s, &sa, &sb);
            /* a top-level `name = do` holds statements of its own */
            bool opens = g_ind[s] == 0 && endsWord(pa, pb, "do");
            if (g_ind[l] > g_ind[s] && !opens && !aetherEnded(prev) && !importLine(sa, sb))
                g_start[l] = (short)s;
            else
                g_start[l] = (short)l;
        }
        /* `parsed = [...]` alone in a `do` block: a binding of a `let` block
         * whose first line is Aether by now */
        if (g_start[l] == l && g_ind[l] > 0 && !aetherEnded(l) && (islower((unsigned char)*a) || *a == '_')) {
            const char *c = a;
            while (c < b && wordCh(*c)) c++;
            c = skipSpH(c, b);
            if (c + 1 < b && *c == '=' && c[1] != '=' && !startsWord(a, b, "let") && !startsWord(a, b, "where"))
                g_letb[l] = true;
        }
        if (g_start[l] == l && g_ind[l] > 0 && startsWord(a, b, "let") && !aetherEnded(l)) {
            const char *c = skipSpH(a + 3, b);
            if (c < b && (islower((unsigned char)*c) || *c == '_' || *c == '(')) {
                letInd = g_ind[l];
                letCol = g_ind[l] + (int)(c - a);
            }
        }
        prev = l;
    }
    return true;
}

static int stmtEnd(int s) {
    int e = s;
    for (int l = s + 1; l <= g_nl; l++) {
        if (g_start[l] == s) e = l;
        else if (g_start[l]) break;
    }
    return e;
}

/* The statement from line s, its lines joined; a line at the column of a
 * `do` block's first line starts a statement of that block (` ; `). */
static bool joinStmt(int s, char *buf, size_t n, int *last) {
    HBuf jb;
    binit(&jb, buf, n);
    int e = stmtEnd(s);
    int lay[8], nlay = 0;
    bool prevDo = false, first = true;
    if (g_letb[s]) bput(&jb, "let ");
    for (int l = s; l <= e; l++) {
        const char *a, *b;
        if (!lineCode(l, &a, &b) || a >= b) continue;
        int ind = g_ind[l];
        if (!first) {
            while (nlay && ind < lay[nlay - 1]) nlay--;
            if (prevDo) {
                if (nlay < 8) lay[nlay++] = ind;
                bput(&jb, " ");
            } else if (nlay && ind == lay[nlay - 1]) {
                bput(&jb, " ; ");
            } else {
                bput(&jb, " ");
            }
        }
        first = false;
        bputn(&jb, a, (size_t)(b - a));
        prevDo = endsWord(a, b, "do");
    }
    *last = e;
    return jb.ok;
}

/* ---- tokens ---- */

enum { HS_T_END, HS_T_ID, HS_T_CON, HS_T_NUM, HS_T_STR, HS_T_CHR, HS_T_OP, HS_T_BT, HS_T_LP, HS_T_RP, HS_T_LB, HS_T_RB, HS_T_COMMA, HS_T_SEMI };

typedef struct {
    unsigned char t;
    const char *a, *b;
} HTok;

#define HMAXTOK 900
static PSCAL_THREAD_LOCAL HTok g_tk[HMAXTOK];
static PSCAL_THREAD_LOCAL int g_ntk, g_pos;

static bool lex(const char *a, const char *b) {
    g_ntk = 0;
    g_pos = 0;
    const char *c = a;
    while (c < b) {
        if (isspace((unsigned char)*c)) {
            c++;
            continue;
        }
        if (g_ntk >= HMAXTOK - 1) return false;
        HTok *t = &g_tk[g_ntk];
        t->a = c;
        const char *le = litEnd(c, a, b);
        if (le) {
            if (le >= b) return false;
            t->t = *c == '"' ? HS_T_STR : HS_T_CHR;
            t->b = le + 1;
            c = le + 1;
            g_ntk++;
            continue;
        }
        if (isdigit((unsigned char)*c)) {
            while (c < b && isdigit((unsigned char)*c)) c++;
            if (c + 1 < b && *c == '.' && isdigit((unsigned char)c[1])) {
                c++;
                while (c < b && isdigit((unsigned char)*c)) c++;
            }
            if (c + 1 < b && (*c == 'e' || *c == 'E') && (isdigit((unsigned char)c[1]) || c[1] == '-')) {
                c += 2;
                while (c < b && isdigit((unsigned char)*c)) c++;
            }
            t->t = HS_T_NUM;
            t->b = c;
            g_ntk++;
            continue;
        }
        if (isupper((unsigned char)*c)) {
            const char *e = c;
            unsigned char kind = HS_T_CON;
            while (e < b && wordCh(*e)) e++;
            while (e + 1 < b && *e == '.') {
                if (isupper((unsigned char)e[1])) {
                    e++;
                    while (e < b && wordCh(*e)) e++;
                    continue;
                }
                if (islower((unsigned char)e[1]) || e[1] == '_') {
                    e++;
                    while (e < b && wordCh(*e)) e++;
                    kind = HS_T_ID;
                    break;
                }
                if (symCh(e[1]) && e[1] != '.') {
                    e++;
                    while (e < b && symCh(*e)) e++;
                    kind = HS_T_OP;
                    break;
                }
                break;
            }
            t->t = kind;
            t->b = e;
            c = e;
            g_ntk++;
            continue;
        }
        if (islower((unsigned char)*c) || *c == '_') {
            while (c < b && wordCh(*c)) c++;
            t->t = HS_T_ID;
            t->b = c;
            g_ntk++;
            continue;
        }
        if (*c == '`') {
            const char *e = c + 1;
            while (e < b && *e != '`') e++;
            if (e >= b) return false;
            t->t = HS_T_BT;
            t->a = c + 1;
            t->b = e;
            c = e + 1;
            g_ntk++;
            continue;
        }
        unsigned char pt = *c == '(' ? HS_T_LP : *c == ')' ? HS_T_RP : *c == '[' ? HS_T_LB : *c == ']' ? HS_T_RB
                         : *c == ',' ? HS_T_COMMA : *c == ';' ? HS_T_SEMI : 0;
        if (pt) {
            t->t = pt;
            t->b = c + 1;
            c++;
            g_ntk++;
            continue;
        }
        if (*c == '\\') {
            t->t = HS_T_OP;
            t->b = c + 1;
            c++;
            g_ntk++;
            continue;
        }
        if (symCh(*c)) {
            const char *e = c;
            while (e < b && symCh(*e) && *e != '\\') e++;
            t->t = HS_T_OP;
            t->b = e;
            c = e;
            g_ntk++;
            continue;
        }
        return false;
    }
    g_tk[g_ntk].t = HS_T_END;
    g_tk[g_ntk].a = g_tk[g_ntk].b = b;
    return true;
}

static bool tokIs(int i, const char *s) { return spanIs(g_tk[i].a, g_tk[i].b, s); }
static bool atOp(const char *s) { return g_tk[g_pos].t == HS_T_OP && tokIs(g_pos, s); }
static bool atId(const char *s) { return g_tk[g_pos].t == HS_T_ID && tokIs(g_pos, s); }

/* ---- an expression tree ---- */

enum {
    HS_N_NAME, HS_N_NUM, HS_N_STR, HS_N_CHR, HS_N_LIST, HS_N_TUPLE, HS_N_APP, HS_N_BIN, HS_N_NEG, HS_N_LAM, HS_N_COMP, HS_N_SECT, HS_N_ANN, HS_N_RANGE,
    HS_N_IF, HS_N_DO, HS_N_GEN, HS_N_LET, HS_N_GUARD, HS_N_UNIT
};

typedef struct {
    unsigned char k, side;
    const char *a, *b;
    int kid, next, nk;
} HNode;

#define HMAXNODE 1600
static PSCAL_THREAD_LOCAL HNode g_nd[HMAXNODE];
static PSCAL_THREAD_LOCAL int g_nnd;

static int mk(int k, const char *a, const char *b) {
    if (g_nnd >= HMAXNODE) return -1;
    HNode *n = &g_nd[g_nnd];
    n->k = (unsigned char)k;
    n->side = 0;
    n->a = a;
    n->b = b;
    n->kid = n->next = -1;
    n->nk = 0;
    return g_nnd++;
}

static void addKid(int p, int c) {
    if (p < 0 || c < 0) return;
    HNode *n = &g_nd[p];
    if (n->kid < 0) {
        n->kid = c;
    } else {
        int x = n->kid;
        while (g_nd[x].next >= 0) x = g_nd[x].next;
        g_nd[x].next = c;
    }
    n->nk++;
}

static int kid(int p, int i) {
    int x = g_nd[p].kid;
    while (x >= 0 && i-- > 0) x = g_nd[x].next;
    return x;
}

static bool nodeIs(int n, const char *s) { return n >= 0 && spanIs(g_nd[n].a, g_nd[n].b, s); }
static bool nameIs(int n, const char *s) { return n >= 0 && g_nd[n].k == HS_N_NAME && nodeIs(n, s); }

static int pExpr(int minPrec);
static int pStmt(void);

static bool keyword(int i) {
    static const char *const kw[] = {"then", "else", "of", "in", "where", "let", "if", "case", "do", NULL};
    if (g_tk[i].t != HS_T_ID) return false;
    for (int k = 0; kw[k]; k++)
        if (tokIs(i, kw[k])) return true;
    return false;
}

static bool atomStart(int i) {
    int t = g_tk[i].t;
    if (t == HS_T_ID) return !keyword(i);
    if (t == HS_T_CON || t == HS_T_NUM || t == HS_T_STR || t == HS_T_CHR || t == HS_T_LP || t == HS_T_LB) return true;
    return t == HS_T_OP && tokIs(i, "\\");
}

static int opPrec(int i, bool *right) {
    HTok *t = &g_tk[i];
    *right = false;
    if (t->t == HS_T_BT) return spanIs(t->a, t->b, "elem") || spanIs(t->a, t->b, "notElem") ? 4 : 7;
    if (t->t != HS_T_OP) return -1;
    static const struct {
        const char *op;
        int p;
        bool r;
    } ops[] = {{"$", 0, true},   {"||", 2, true},  {"&&", 3, true}, {"==", 4, false}, {"/=", 4, false},
               {"<", 4, false},  {"<=", 4, false}, {">", 4, false}, {">=", 4, false}, {"++", 5, true},
               {":", 5, true},   {"<>", 6, true},  {"+", 6, false}, {"-", 6, false},  {"*", 7, false},
               {"/", 7, false},  {"!!", 9, false}, {".", 9, true},  {"!", 9, false}};
    for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
        if (spanIs(t->a, t->b, ops[k].op)) {
            *right = ops[k].r;
            return ops[k].p;
        }
    /* `Map.!` */
    if (t->b - t->a >= 3 && t->b[-1] == '!' && t->b[-2] == '.') return 9;
    return -1;
}

static int pAtom(void);

static int pLam(void) {
    const char *a = g_tk[g_pos].a;
    g_pos++;
    int n = mk(HS_N_LAM, a, a + 1);
    while (!atOp("->")) {
        if (g_tk[g_pos].t == HS_T_END) return -1;
        int p = pAtom();
        if (p < 0) return -1;
        addKid(n, p);
    }
    g_pos++;
    int body = pExpr(0);
    if (body < 0) return -1;
    addKid(n, body);
    return n;
}

static int pParen(void) {
    const char *a = g_tk[g_pos].a;
    g_pos++;
    if (g_tk[g_pos].t == HS_T_RP) {
        g_pos++;
        return mk(HS_N_UNIT, a, a + 2);
    }
    /* `(+)`, `(== d)` */
    if ((g_tk[g_pos].t == HS_T_OP && !tokIs(g_pos, "\\") && !tokIs(g_pos, "-")) || g_tk[g_pos].t == HS_T_BT) {
        HTok *o = &g_tk[g_pos];
        g_pos++;
        int s = mk(HS_N_SECT, o->a, o->b);
        if (g_tk[g_pos].t == HS_T_RP) {
            g_pos++;
            return s;
        }
        int e = pExpr(0);
        if (e < 0 || g_tk[g_pos].t != HS_T_RP) return -1;
        g_pos++;
        g_nd[s].side = 1;
        addKid(s, e);
        return s;
    }
    int e = pExpr(0);
    if (e < 0) return -1;
    /* `(x +)` */
    if ((g_tk[g_pos].t == HS_T_OP || g_tk[g_pos].t == HS_T_BT) && g_tk[g_pos + 1].t == HS_T_RP) {
        HTok *o = &g_tk[g_pos];
        g_pos += 2;
        int s = mk(HS_N_SECT, o->a, o->b);
        g_nd[s].side = 2;
        addKid(s, e);
        return s;
    }
    if (g_tk[g_pos].t == HS_T_COMMA) {
        int tu = mk(HS_N_TUPLE, a, a + 1);
        addKid(tu, e);
        while (g_tk[g_pos].t == HS_T_COMMA) {
            g_pos++;
            int x = pExpr(0);
            if (x < 0) return -1;
            addKid(tu, x);
        }
        if (g_tk[g_pos].t != HS_T_RP) return -1;
        g_pos++;
        return tu;
    }
    if (g_tk[g_pos].t != HS_T_RP) return -1;
    g_pos++;
    return e;
}

static int pQual(void) {
    if (atId("let")) {
        g_pos++;
        int p = pExpr(0);
        if (p < 0 || !atOp("=")) return -1;
        g_pos++;
        int e = pExpr(0);
        if (e < 0) return -1;
        int q = mk(HS_N_LET, NULL, NULL);
        addKid(q, p);
        addKid(q, e);
        return q;
    }
    int p = pExpr(0);
    if (p < 0) return -1;
    if (atOp("<-")) {
        g_pos++;
        int e = pExpr(0);
        if (e < 0) return -1;
        int q = mk(HS_N_GEN, NULL, NULL);
        addKid(q, p);
        addKid(q, e);
        return q;
    }
    int q = mk(HS_N_GUARD, NULL, NULL);
    addKid(q, p);
    return q;
}

static int pBracket(void) {
    const char *a = g_tk[g_pos].a;
    g_pos++;
    if (g_tk[g_pos].t == HS_T_RB) {
        g_pos++;
        return mk(HS_N_LIST, a, a + 2);
    }
    int e = pExpr(0);
    if (e < 0) return -1;
    if (atOp("|")) {
        g_pos++;
        int c = mk(HS_N_COMP, a, a + 1);
        addKid(c, e);
        for (;;) {
            int q = pQual();
            if (q < 0) return -1;
            addKid(c, q);
            if (g_tk[g_pos].t != HS_T_COMMA) break;
            g_pos++;
        }
        if (g_tk[g_pos].t != HS_T_RB) return -1;
        g_pos++;
        return c;
    }
    if (atOp("..")) {
        g_pos++;
        int r = mk(HS_N_RANGE, a, a + 1);
        addKid(r, e);
        if (g_tk[g_pos].t != HS_T_RB) {
            int t = pExpr(0);
            if (t < 0) return -1;
            addKid(r, t);
        }
        if (g_tk[g_pos].t != HS_T_RB) return -1;
        g_pos++;
        return r;
    }
    int l = mk(HS_N_LIST, a, a + 1);
    addKid(l, e);
    while (g_tk[g_pos].t == HS_T_COMMA) {
        g_pos++;
        int x = pExpr(0);
        if (x < 0) return -1;
        addKid(l, x);
    }
    /* `[r, p, q, pr | s <- sales, ...]`: a tuple's parentheses left out of a
     * comprehension's head (the model tester's round 940, after a hint that
     * said a list is written with `[ ]`) */
    if (atOp("|") && l >= 0 && g_nd[l].nk >= 2) {
        g_pos++;
        int tu = mk(HS_N_TUPLE, a, a + 1), c = mk(HS_N_COMP, a, a + 1);
        if (tu < 0 || c < 0) return -1;
        /* the list's kids, chained already, become the tuple's */
        g_nd[tu].kid = g_nd[l].kid;
        g_nd[tu].nk = g_nd[l].nk;
        addKid(c, tu);
        for (;;) {
            int q = pQual();
            if (q < 0) return -1;
            addKid(c, q);
            if (g_tk[g_pos].t != HS_T_COMMA) break;
            g_pos++;
        }
        if (g_tk[g_pos].t != HS_T_RB) return -1;
        g_pos++;
        return c;
    }
    if (g_tk[g_pos].t != HS_T_RB) return -1;
    g_pos++;
    return l;
}

static int pDo(void) {
    const char *a = g_tk[g_pos].a;
    g_pos++;
    int d = mk(HS_N_DO, a, a + 2);
    for (;;) {
        while (g_tk[g_pos].t == HS_T_SEMI) g_pos++;
        if (g_tk[g_pos].t == HS_T_END || g_tk[g_pos].t == HS_T_RP) break;
        int s = pStmt();
        if (s < 0) return -1;
        addKid(d, s);
        if (g_tk[g_pos].t != HS_T_SEMI) break;
    }
    return g_nd[d].nk ? d : -1;
}

static int pAtom(void) {
    if (pscalStackLow()) return -1;
    HTok *t = &g_tk[g_pos];
    switch (t->t) {
    case HS_T_ID:
        if (keyword(g_pos)) return -1;
        /* fallthrough */
    case HS_T_CON:
        g_pos++;
        return mk(HS_N_NAME, t->a, t->b);
    case HS_T_NUM:
        g_pos++;
        return mk(HS_N_NUM, t->a, t->b);
    case HS_T_STR:
        g_pos++;
        return mk(HS_N_STR, t->a, t->b);
    case HS_T_CHR:
        g_pos++;
        return mk(HS_N_CHR, t->a, t->b);
    case HS_T_OP:
        return tokIs(g_pos, "\\") ? pLam() : -1;
    case HS_T_LP:
        return pParen();
    case HS_T_LB:
        return pBracket();
    default:
        return -1;
    }
}

static int pApp(void) {
    if (atId("do")) return pDo();
    if (atId("if")) {
        const char *a = g_tk[g_pos].a;
        g_pos++;
        int c = pExpr(0);
        if (c < 0 || !atId("then")) return -1;
        g_pos++;
        int t = pExpr(0);
        if (t < 0 || !atId("else")) return -1;
        g_pos++;
        int e = pExpr(0);
        if (e < 0) return -1;
        int n = mk(HS_N_IF, a, a + 2);
        addKid(n, c);
        addKid(n, t);
        addKid(n, e);
        return n;
    }
    int f = pAtom();
    if (f < 0) return -1;
    if (!atomStart(g_pos) && !atId("do")) return f;
    int n = mk(HS_N_APP, g_nd[f].a, g_nd[f].b);
    addKid(n, f);
    while (atomStart(g_pos) || atId("do")) {
        /* a bare `\x -> ...` or `do` runs to the end; `(\x -> ...)` does not */
        bool open = atId("do") || (g_tk[g_pos].t == HS_T_OP && tokIs(g_pos, "\\"));
        int x = atId("do") ? pDo() : pAtom();
        if (x < 0) return -1;
        addKid(n, x);
        if (open) break;
    }
    return n;
}

static int pExpr(int minPrec) {
    if (pscalStackLow()) return -1;
    int lhs;
    if (atOp("-")) {
        const char *a = g_tk[g_pos].a;
        g_pos++;
        int e = pExpr(7);
        if (e < 0) return -1;
        lhs = mk(HS_N_NEG, a, a + 1);
        addKid(lhs, e);
    } else {
        lhs = pApp();
    }
    if (lhs < 0) return -1;
    for (;;) {
        bool right;
        int p = opPrec(g_pos, &right);
        if (p < 0 || p < minPrec || g_tk[g_pos + 1].t == HS_T_RP) break;
        HTok *t = &g_tk[g_pos];
        g_pos++;
        int rhs = pExpr(right ? p : p + 1);
        if (rhs < 0) return -1;
        int n = mk(HS_N_BIN, t->a, t->b);
        addKid(n, lhs);
        addKid(n, rhs);
        lhs = n;
    }
    if (minPrec == 0 && atOp("::")) {
        g_pos++;
        const char *ta = g_tk[g_pos].a;
        int d = 0;
        while (g_tk[g_pos].t != HS_T_END) {
            int tt = g_tk[g_pos].t;
            if (tt == HS_T_LP || tt == HS_T_LB) {
                d++;
            } else if (tt == HS_T_RP || tt == HS_T_RB) {
                if (!d) break;
                d--;
            } else if (!d && (tt == HS_T_COMMA || tt == HS_T_SEMI ||
                              (tt == HS_T_OP && (tokIs(g_pos, "|") || tokIs(g_pos, "=") || tokIs(g_pos, "<-"))))) {
                break;
            }
            g_pos++;
        }
        const char *tb = g_tk[g_pos].a;
        while (tb > ta && isspace((unsigned char)tb[-1])) tb--;
        int n = mk(HS_N_ANN, ta, tb);
        addKid(n, lhs);
        lhs = n;
    }
    return lhs;
}

/* a do statement: `let p = e`, `p <- e`, or an action */
static int pStmt(void) {
    if (atId("let")) {
        g_pos++;
        int p = pExpr(0);
        if (p < 0 || !atOp("=")) return -1;
        g_pos++;
        int e = pExpr(0);
        if (e < 0) return -1;
        int q = mk(HS_N_LET, NULL, NULL);
        addKid(q, p);
        addKid(q, e);
        return q;
    }
    int d = 0;
    for (int i = g_pos; g_tk[i].t != HS_T_END && g_tk[i].t != HS_T_SEMI; i++) {
        int tt = g_tk[i].t;
        if (tt == HS_T_LP || tt == HS_T_LB) d++;
        else if (tt == HS_T_RP || tt == HS_T_RB) d--;
        else if (!d && tt == HS_T_OP && tokIs(i, "<-")) {
            int p = pExpr(0);
            if (p < 0 || !atOp("<-")) return -1;
            g_pos++;
            int e = pExpr(0);
            if (e < 0) return -1;
            int q = mk(HS_N_GEN, NULL, NULL);
            addKid(q, p);
            addKid(q, e);
            return q;
        }
    }
    return pExpr(0);
}

/* the head and arguments of an application, through `$` */
static int appParts(int n, int *parts, int max) {
    if (pscalStackLow()) return 0;
    if (n < 0) return 0;
    HNode *x = &g_nd[n];
    if (x->k == HS_N_BIN && nodeIs(n, "$")) {
        int k = appParts(kid(n, 0), parts, max);
        if (k <= 0 || k >= max) return 0;
        parts[k] = kid(n, 1);
        return k + 1;
    }
    if (x->k == HS_N_APP) {
        int k = appParts(kid(n, 0), parts, max);
        if (k <= 0) return 0;
        for (int i = 1; i < x->nk; i++) {
            if (k >= max) return 0;
            parts[k++] = kid(n, i);
        }
        return k;
    }
    parts[0] = n;
    return 1;
}

/* ---- names, types and records ---- */

typedef struct {
    char name[40];
    char type[64];
    char sub[120];
    int kind; /* 0 a value, 1 a function, 2 a split helper */
    bool top;
} HName;

#define HMAXNAMES 240
static PSCAL_THREAD_LOCAL HName g_nm[HMAXNAMES];
static PSCAL_THREAD_LOCAL int g_nnm;

typedef struct {
    char name[40];
    int nf;
    char f[8][32];
    char ft[8][40];
} HRec;

static PSCAL_THREAD_LOCAL HRec g_rec[8];
static PSCAL_THREAD_LOCAL int g_nrec;
/* the statement being told, for fresh names */
static PSCAL_THREAD_LOCAL const char *g_sa, *g_sb;
/* a `length ps == 3` test just made, for the `[m, t, ds] = ps` after it */
static PSCAL_THREAD_LOCAL char g_lenName[40];
static PSCAL_THREAD_LOCAL int g_lenK;

static HName *findNameN(const char *w, size_t wl) {
    for (int i = g_nnm - 1; i >= 0; i--)
        if (strlen(g_nm[i].name) == wl && !strncmp(g_nm[i].name, w, wl)) return &g_nm[i];
    return NULL;
}

static HName *findName(const char *w) { return findNameN(w, strlen(w)); }

static HName *addName(const char *w, size_t wl, const char *type, const char *sub) {
    if (g_nnm >= HMAXNAMES || wl >= sizeof(g_nm[0].name)) return NULL;
    HName *n = &g_nm[g_nnm++];
    memset(n, 0, sizeof(*n));
    memcpy(n->name, w, wl);
    snprintf(n->type, sizeof(n->type), "%s", type ? type : "");
    snprintf(n->sub, sizeof(n->sub), "%s", sub ? sub : "");
    return n;
}

static bool isListTy(const char *t) {
    size_t l = strlen(t);
    return l > 2 && !strcmp(t + l - 2, "[]");
}

static void elemOf(const char *t, char *o, size_t n) {
    size_t l = strlen(t);
    snprintf(o, n, "%.*s", (int)(l >= 2 ? l - 2 : 0), t);
}

static bool isMapTy(const char *t) { return !strncmp(t, "Map[", 4); }

static void mapValOf(const char *t, char *o, size_t n) {
    o[0] = '\0';
    const char *c = strchr(t, ',');
    if (!c) return;
    c++;
    while (*c == ' ') c++;
    size_t l = strlen(c);
    if (l) snprintf(o, n, "%.*s", (int)(l - 1), c);
}

static const char *zeroOf(const char *t) {
    if (!strcmp(t, "Int")) return "0";
    if (!strcmp(t, "Real")) return "0.0";
    if (!strcmp(t, "Text")) return "\"\"";
    if (!strcmp(t, "Bool")) return "false";
    if (isListTy(t)) return "[]";
    return NULL;
}

static HRec *findRec(const char *t) {
    for (int i = 0; i < g_nrec; i++)
        if (!strcmp(g_rec[i].name, t)) return &g_rec[i];
    return NULL;
}

/* A Haskell type in Aether's words. */
static bool hsType(const char *a, const char *b, char *out, size_t n) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    while (a < b && *a == '(' && b[-1] == ')') {
        a++;
        b--;
        trim(&a, &b);
    }
    if (a >= b) return false;
    if (spanIs(a, b, "Int") || spanIs(a, b, "Integer")) return snprintf(out, n, "Int") > 0;
    if (spanIs(a, b, "Double") || spanIs(a, b, "Float")) return snprintf(out, n, "Real") > 0;
    if (spanIs(a, b, "String") || spanIs(a, b, "Text") || spanIs(a, b, "T.Text") || spanIs(a, b, "Char") ||
        spanIs(a, b, "[Char]"))
        return snprintf(out, n, "Text") > 0;
    if (spanIs(a, b, "Bool")) return snprintf(out, n, "Bool") > 0;
    if (*a == '[' && b[-1] == ']') {
        char in[64];
        if (!hsType(a + 1, b - 1, in, sizeof(in))) return false;
        return snprintf(out, n, "%s[]", in) < (int)n;
    }
    const char *c = a;
    while (c < b && (wordCh(*c) || *c == '.')) c++;
    if (spanIs(a, c, "Map.Map") || spanIs(a, c, "M.Map") || spanIs(a, c, "Map")) {
        /* two types after it, each a word or a bracketed one */
        const char *k = c, *ke, *v, *ve;
        while (k < b && *k == ' ') k++;
        ke = k;
        if (ke < b && (*ke == '[' || *ke == '(')) {
            int d = 0;
            for (; ke < b; ke++) {
                if (*ke == '[' || *ke == '(') d++;
                else if ((*ke == ']' || *ke == ')') && --d == 0) {
                    ke++;
                    break;
                }
            }
        } else {
            while (ke < b && *ke != ' ') ke++;
        }
        v = ke;
        ve = b;
        char kt[64], vt[64];
        if (!hsType(k, ke, kt, sizeof(kt)) || !hsType(v, ve, vt, sizeof(vt)) || strcmp(kt, "Text")) return false;
        return snprintf(out, n, "Map[Text, %s]", vt) < (int)n;
    }
    return false;
}

static bool wordInStmt(const char *w) { return g_sa && hasWord(g_sa, g_sb, w); }

static void freshName(const char *prefer, char *out, size_t n) {
    const char *cands[] = {prefer, "x", "e", "it", "row", "item", "entry"};
    for (size_t i = 0; i < sizeof(cands) / sizeof(cands[0]); i++) {
        const char *c = cands[i];
        if (c && *c && !findName(c) && !wordInStmt(c)) {
            snprintf(out, n, "%s", c);
            return;
        }
    }
    for (int k = 2; k < 99; k++) {
        snprintf(out, n, "%s%d", prefer ? prefer : "x", k);
        if (!findName(out) && !wordInStmt(out)) return;
    }
}

/* ---- expressions in Aether's words ---- */

static bool emitE(int n, HBuf *o, char *ty, size_t tn, int need);

static bool isSplitName(const char *a, const char *b) {
    const char *d = a;
    for (const char *c = a; c < b; c++)
        if (*c == '.') d = c + 1;
    return (size_t)(b - d) >= 5 && !strncasecmp(d, "split", 5);
}

/* `M.toList`, `Map.toList`, `Data.Map.toList` as `Map.toList` */
static void normName(int n, char *out, size_t on) {
    const char *a = g_nd[n].a, *b = g_nd[n].b, *d = NULL;
    for (const char *c = a; c < b; c++)
        if (*c == '.' && c + 1 < b && !isupper((unsigned char)c[1])) d = c + 1;
    static const char *const mapFns[] = {"toList", "fromList", "fromListWith", "insertWith", "insert", "empty",
                                   "findWithDefault", "member", "notMember", "keys", "elems", "size",
                                   "lookup", "adjust", "assocs", "toAscList", "foldrWithKey", NULL};
    if (d) {
        for (int i = 0; mapFns[i]; i++)
            if (spanIs(d, b, mapFns[i])) {
                snprintf(out, on, "Map.%s", mapFns[i]);
                return;
            }
    }
    snprintf(out, on, "%.*s", (int)(b - a), a);
}

/* two names that are the same */
static bool sameName(int x, int y) {
    if (x < 0 || y < 0 || g_nd[x].k != HS_N_NAME || g_nd[y].k != HS_N_NAME) return false;
    size_t l = (size_t)(g_nd[x].b - g_nd[x].a);
    return l == (size_t)(g_nd[y].b - g_nd[y].a) && !strncmp(g_nd[x].a, g_nd[y].a, l);
}

static bool headIs(int n, const char *name) {
    if (n < 0 || g_nd[n].k != HS_N_NAME) return false;
    char h[64];
    normName(n, h, sizeof(h));
    return !strcmp(h, name);
}

static bool emitName(int n, HBuf *o, char *ty, size_t tn) {
    const char *a = g_nd[n].a, *b = g_nd[n].b;
    if (spanIs(a, b, "True") || spanIs(a, b, "False") || spanIs(a, b, "otherwise")) {
        bput(o, *a == 'F' ? "false" : "true");
        snprintf(ty, tn, "Bool");
        return true;
    }
    HName *nm = findNameN(a, (size_t)(b - a));
    if (!nm || nm->kind) return false;
    bput(o, nm->sub[0] ? nm->sub : nm->name);
    snprintf(ty, tn, "%s", nm->type);
    return ty[0] != '\0';
}

typedef struct {
    const char *h;
    int n;
    const char *fmt;
    const char *ty;
    int need, prec;
} HBuiltin;

static const HBuiltin g_bi[] = {
    {"length", 1, "length(%0)", "Int", 0, 7},
    {"sum", 1, "sum(%0)", "@e", 0, 7},
    {"maximum", 1, "max_of(%0)", "@e", 0, 7},
    {"minimum", 1, "min_of(%0)", "@e", 0, 7},
    {"sort", 1, "sorted(%0)", "@0", 0, 7},
    {"fromIntegral", 1, "real(%0)", "Real", 0, 7},
    {"realToFrac", 1, "%0", "Real", 7, 7},
    {"truncate", 1, "int(%0)", "Int", 0, 7},
    {"abs", 1, "abs(%0)", "@0", 0, 7},
    {"max", 2, "max(%0, %1)", "@0", 0, 7},
    {"min", 2, "min(%0, %1)", "@0", 0, 7},
    {"not", 1, "!%0", "Bool", 7, 6},
    {"null", 1, "length(%0) == 0", "Bool", 0, 3},
    {"head", 1, "%0[0]", "@e", 7, 7},
    {"elem", 2, "contains(%1, %0)", "Bool", 0, 7},
    {"notElem", 2, "!contains(%1, %0)", "Bool", 0, 6},
    {"div", 2, "%0 div %1", "Int", 6, 5},
    {"mod", 2, "%0 mod %1", "Int", 6, 5},
    {"lines", 1, "split(%0, \"\\n\")", "Text[]", 0, 7},
    {"unwords", 1, "join(%0, \" \")", "Text", 0, 7},
    {"intercalate", 2, "join(%1, %0)", "Text", 0, 7},
    {"trim", 1, "trim(%0)", "Text", 0, 7},
    {"strip", 1, "trim(%0)", "Text", 0, 7},
    {"T.strip", 1, "trim(%0)", "Text", 0, 7},
    {"Map.findWithDefault", 3, "get(%2, %1, %0)", "@v2", 0, 7},
    {"Map.member", 2, "has(%1, %0)", "Bool", 0, 7},
    {"Map.notMember", 2, "!has(%1, %0)", "Bool", 0, 6},
    {"Map.keys", 1, "sorted(keys(%0))", "Text[]", 0, 7},
    {"Map.elems", 1, "values(%0)", "@v0", 0, 7},
    {"Map.size", 1, "length(%0)", "Int", 0, 7},
};

static bool emitApp(int n, HBuf *o, char *ty, size_t tn, int *prec) {
    int parts[16];
    int np = appParts(n, parts, 16);
    if (np < 2 || g_nd[parts[0]].k != HS_N_NAME) return false;
    int h = parts[0];
    char hn[64];
    normName(h, hn, sizeof(hn));
    int na = np - 1;
    /* a split helper: `splitOn ',' l` */
    if (isSplitName(g_nd[h].a, g_nd[h].b)) {
        int sep = -1, s = -1;
        if (na == 2 && (g_nd[parts[1]].k == HS_N_CHR || g_nd[parts[1]].k == HS_N_STR)) {
            sep = parts[1];
            s = parts[2];
        } else if (na == 1 && g_nd[parts[1]].k == HS_N_TUPLE && g_nd[parts[1]].nk == 2 &&
                   (g_nd[kid(parts[1], 1)].k == HS_N_STR || g_nd[kid(parts[1], 1)].k == HS_N_CHR)) {
            /* Aether's own `split(s, ",")` in a Haskell line: the hint's words
             * taken into the comprehension (the model tester's round 939) */
            s = kid(parts[1], 0);
            sep = kid(parts[1], 1);
        } else if (na == 1) {
            s = parts[1];
        }
        if (s < 0) return false;
        char sx[600], st[64];
        HBuf sb;
        binit(&sb, sx, sizeof(sx));
        if (!emitE(s, &sb, st, sizeof(st), 0) || strcmp(st, "Text")) return false;
        if (sep >= 0) {
            const char *a = g_nd[sep].a + 1, *b = g_nd[sep].b - 1;
            if (spanIs(a, b, "\"")) bfmt(o, "split(%s, \"\\\"\")", sx);
            else bfmt(o, "split(%s, \"%.*s\")", sx, (int)(b - a), a);
        } else {
            HName *f = findNameN(g_nd[h].a, (size_t)(g_nd[h].b - g_nd[h].a));
            const char *fixed = f && f->kind == 2 && f->sub[0] ? f->sub
                               : strstr(hn, "Comma") || strstr(hn, "comma") ? "," : NULL;
            if (!fixed) return false;
            bfmt(o, "split(%s, \"%s\")", sx, fixed);
        }
        snprintf(ty, tn, "Text[]");
        return true;
    }
    /* `words (map (\c -> if c == ',' then ' ' else c) r)`: a split at ',' */
    if (!strcmp(hn, "words") && na == 1) {
        int mp[4];
        if (appParts(parts[1], mp, 4) != 3 || !nameIs(mp[0], "map") || g_nd[mp[1]].k != HS_N_LAM || g_nd[mp[1]].nk != 2)
            return false;
        int lam = mp[1], c = kid(lam, 0), body = kid(lam, 1);
        if (g_nd[c].k != HS_N_NAME || g_nd[body].k != HS_N_IF) return false;
        int test = kid(body, 0), th = kid(body, 1), el = kid(body, 2);
        if (g_nd[test].k != HS_N_BIN || !nodeIs(test, "==") || g_nd[kid(test, 1)].k != HS_N_CHR ||
            !sameName(kid(test, 0), c) || !nodeIs(th, "' '") || !sameName(el, c))
            return false;
        int ch = kid(test, 1);
        char sx[600], st[64];
        HBuf sb;
        binit(&sb, sx, sizeof(sx));
        if (!emitE(mp[2], &sb, st, sizeof(st), 0) || strcmp(st, "Text")) return false;
        bfmt(o, "split(%s, \"%.*s\")", sx, (int)(g_nd[ch].b - g_nd[ch].a - 2), g_nd[ch].a + 1);
        snprintf(ty, tn, "Text[]");
        return true;
    }
    /* `show n` */
    if (!strcmp(hn, "show") && na == 1) {
        char x[600], xt[64];
        HBuf xb;
        binit(&xb, x, sizeof(x));
        if (!emitE(parts[1], &xb, xt, sizeof(xt), 0)) return false;
        if (!strcmp(xt, "Int")) bfmt(o, "int_to_text(%s)", x);
        else if (!strcmp(xt, "Real")) bfmt(o, "real_to_text(%s)", x);
        else return false;
        snprintf(ty, tn, "Text");
        return true;
    }
    /* `showFFloat (Just 2) x ""` */
    if (!strcmp(hn, "showFFloat") && na == 3) {
        int j = parts[1];
        int jp[4];
        if (appParts(j, jp, 4) != 2 || !nameIs(jp[0], "Just") || g_nd[jp[1]].k != HS_N_NUM) return false;
        char x[600], xt[64];
        HBuf xb;
        binit(&xb, x, sizeof(x));
        if (!emitE(parts[2], &xb, xt, sizeof(xt), 0)) return false;
        bfmt(o, "format_float(%s, %.*s)", x, (int)(g_nd[jp[1]].b - g_nd[jp[1]].a), g_nd[jp[1]].a);
        snprintf(ty, tn, "Text");
        return true;
    }
    /* a function of the program's own */
    HName *f = findNameN(g_nd[h].a, (size_t)(g_nd[h].b - g_nd[h].a));
    if (f && f->kind == 1) {
        bfmt(o, "%s(", f->name);
        for (int i = 1; i < np; i++) {
            char at[64];
            if (i > 1) bput(o, ", ");
            if (!emitE(parts[i], o, at, sizeof(at), 0)) return false;
        }
        bput(o, ")");
        snprintf(ty, tn, "%s", f->type);
        return ty[0] != '\0';
    }
    for (size_t k = 0; k < sizeof(g_bi) / sizeof(g_bi[0]); k++) {
        const HBuiltin *bi = &g_bi[k];
        if (strcmp(hn, bi->h) || bi->n != na) continue;
        char ax[4][700], at[4][64];
        for (int i = 0; i < na; i++) {
            HBuf ab;
            binit(&ab, ax[i], sizeof(ax[i]));
            at[i][0] = '\0';
            if (!emitE(parts[i + 1], &ab, at[i], sizeof(at[i]), bi->need)) return false;
        }
        for (const char *c = bi->fmt; *c; c++) {
            if (*c == '%' && c[1] >= '0' && c[1] <= '3') {
                bput(o, ax[c[1] - '0']);
                c++;
            } else {
                bputn(o, c, 1);
            }
        }
        if (bi->ty[0] == '@') {
            char lc = bi->ty[strlen(bi->ty) - 1];
            int ai = isdigit((unsigned char)lc) ? lc - '0' : 0;
            if (ai >= na) return false;
            if (bi->ty[1] == 'e') {
                if (!isListTy(at[0])) return false;
                elemOf(at[0], ty, tn);
            } else if (bi->ty[1] == 'v') {
                if (!isMapTy(at[ai])) return false;
                mapValOf(at[ai], ty, tn);
            } else {
                snprintf(ty, tn, "%s", at[ai]);
            }
        } else {
            snprintf(ty, tn, "%s", bi->ty);
        }
        *prec = bi->prec;
        return ty[0] != '\0';
    }
    return false;
}

static bool emitBin(int n, HBuf *o, char *ty, size_t tn, int *prec) {
    const char *a = g_nd[n].a, *b = g_nd[n].b;
    int l = kid(n, 0), r = kid(n, 1);
    char lx[1600], rx[1600], lt[64], rt[64];
    HBuf lb, rb;
    binit(&lb, lx, sizeof(lx));
    binit(&rb, rx, sizeof(rx));
    if (spanIs(a, b, "$")) return emitApp(n, o, ty, tn, prec);
    if (spanIs(a, b, "!!") || spanIs(a, b, "!") || (b - a >= 3 && b[-1] == '!' && b[-2] == '.')) {
        if (!emitE(l, &lb, lt, sizeof(lt), 7) || !emitE(r, &rb, rt, sizeof(rt), 0)) return false;
        bfmt(o, "%s[%s]", lx, rx);
        if (isListTy(lt)) elemOf(lt, ty, tn);
        else if (isMapTy(lt)) mapValOf(lt, ty, tn);
        else return false;
        return ty[0] != '\0';
    }
    if (spanIs(a, b, "elem") || spanIs(a, b, "notElem")) {
        if (!emitE(l, &lb, lt, sizeof(lt), 0) || !emitE(r, &rb, rt, sizeof(rt), 0)) return false;
        bfmt(o, "%scontains(%s, %s)", *a == 'n' ? "!" : "", rx, lx);
        *prec = *a == 'n' ? 6 : 7;
        snprintf(ty, tn, "Bool");
        return true;
    }
    if (spanIs(a, b, ":")) {
        if (!emitE(l, &lb, lt, sizeof(lt), 0) || !emitE(r, &rb, rt, sizeof(rt), 5)) return false;
        bfmt(o, "[%s] + %s", lx, rx);
        snprintf(ty, tn, "%s", rt);
        *prec = 4;
        return true;
    }
    struct {
        const char *hs, *ae;
        int p;
    } ops[] = {{"++", "+", 4}, {"<>", "+", 4},   {"+", "+", 4},     {"-", "-", 4},   {"*", "*", 5},
               {"/", "/", 5},  {"div", "div", 5}, {"mod", "mod", 5}, {"quot", "div", 5}, {"rem", "mod", 5},
               {"==", "==", 3}, {"/=", "!=", 3},  {"<", "<", 3},     {"<=", "<=", 3}, {">", ">", 3},
               {">=", ">=", 3}, {"&&", "&&", 2},  {"||", "||", 1}};
    for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++) {
        if (!spanIs(a, b, ops[k].hs)) continue;
        int p = ops[k].p;
        bool assoc = p <= 2;
        if (!emitE(l, &lb, lt, sizeof(lt), p) || !emitE(r, &rb, rt, sizeof(rt), assoc ? p : p + 1)) return false;
        bfmt(o, "%s %s %s", lx, ops[k].ae, rx);
        *prec = p;
        if (p == 3 || p <= 2) {
            snprintf(ty, tn, "Bool");
        } else if (k < 2) {
            if (!strcmp(lt, "Text") || !strcmp(rt, "Text")) snprintf(ty, tn, "Text");
            else if (isListTy(lt)) snprintf(ty, tn, "%s", lt);
            else return false;
        } else if (!strcmp(ops[k].ae, "div") || !strcmp(ops[k].ae, "mod")) {
            snprintf(ty, tn, "Int");
        } else if (!strcmp(ops[k].hs, "/") || !strcmp(lt, "Real") || !strcmp(rt, "Real")) {
            snprintf(ty, tn, "Real");
        } else if (!strcmp(lt, "Int") && !strcmp(rt, "Int")) {
            snprintf(ty, tn, "Int");
        } else {
            return false;
        }
        return true;
    }
    return false;
}

static bool emitIn(int n, HBuf *o, char *ty, size_t tn, int *prec) {
    HNode *x = &g_nd[n];
    *prec = 7;
    switch (x->k) {
    case HS_N_NAME:
        return emitName(n, o, ty, tn);
    case HS_N_NUM:
        bputn(o, x->a, (size_t)(x->b - x->a));
        snprintf(ty, tn, "%s", memchr(x->a, '.', (size_t)(x->b - x->a)) ? "Real" : "Int");
        return true;
    case HS_N_STR:
        bputn(o, x->a, (size_t)(x->b - x->a));
        snprintf(ty, tn, "Text");
        return true;
    case HS_N_CHR:
        if (spanIs(x->a, x->b, "'\"'")) bput(o, "\"\\\"\"");
        else bfmt(o, "\"%.*s\"", (int)(x->b - x->a - 2), x->a + 1);
        snprintf(ty, tn, "Text");
        return true;
    case HS_N_LIST: {
        if (!x->nk) return false;
        char et[64] = "";
        bput(o, "[");
        for (int i = 0; i < x->nk; i++) {
            char it[64];
            if (i) bput(o, ", ");
            if (!emitE(kid(n, i), o, it, sizeof(it), 0)) return false;
            if (!i) snprintf(et, sizeof(et), "%s", it);
        }
        bput(o, "]");
        return snprintf(ty, tn, "%s[]", et) < (int)tn;
    }
    case HS_N_NEG:
        bput(o, "-");
        *prec = 6;
        return emitE(kid(n, 0), o, ty, tn, 7);
    case HS_N_ANN: {
        /* `read s :: Int` */
        int parts[4];
        int k = kid(n, 0);
        if (appParts(k, parts, 4) == 2 && nameIs(parts[0], "read")) {
            char at[64];
            if (!hsType(x->a, x->b, at, sizeof(at))) return false;
            const char *fn = !strcmp(at, "Int") ? "parse_int" : !strcmp(at, "Real") ? "parse_float" : NULL;
            if (!fn) return false;
            bfmt(o, "%s(", fn);
            char st[64];
            if (!emitE(parts[1], o, st, sizeof(st), 0)) return false;
            bput(o, ")");
            snprintf(ty, tn, "%s", at);
            return true;
        }
        return emitE(k, o, ty, tn, 7);
    }
    case HS_N_BIN:
        return emitBin(n, o, ty, tn, prec);
    case HS_N_APP:
        return emitApp(n, o, ty, tn, prec);
    default:
        return false;
    }
}

static bool emitE(int n, HBuf *o, char *ty, size_t tn, int need) {
    if (pscalStackLow()) return false;
    if (n < 0 || g_depth > 30) return false;
    g_depth++;
    char tmp[1800];
    HBuf t;
    binit(&t, tmp, sizeof(tmp));
    int p = 7;
    ty[0] = '\0';
    bool ok = emitIn(n, &t, ty, tn, &p) && t.ok;
    g_depth--;
    if (!ok) return false;
    if (p < need) bfmt(o, "(%s)", tmp);
    else bput(o, tmp);
    return o->ok;
}

/* a test's opposite, for `if ... { continue; }` */
static bool emitNot(int n, HBuf *o) {
    char ty[64];
    if (g_nd[n].k == HS_N_BIN) {
        static const char *const pairs[][2] = {{"==", "!="}, {"/=", "=="}, {"<", ">="}, {"<=", ">"}, {">", "<="}, {">=", "<"}};
        for (size_t k = 0; k < 6; k++)
            if (nodeIs(n, pairs[k][0])) {
                char lt[64], rt[64];
                if (!emitE(kid(n, 0), o, lt, sizeof(lt), 4)) return false;
                bfmt(o, " %s ", pairs[k][1]);
                return emitE(kid(n, 1), o, rt, sizeof(rt), 4);
            }
    }
    int parts[4];
    if (appParts(n, parts, 4) == 2 && nameIs(parts[0], "not")) return emitE(parts[1], o, ty, sizeof(ty), 0);
    bput(o, "!");
    return emitE(n, o, ty, sizeof(ty), 7);
}

/* ---- printing ---- */

typedef struct {
    int n;
    char p[24][500];
    bool lit[24];
} HPieces;

static void pLit(HPieces *ps, const char *s, size_t l) {
    if (!l) return;
    if (ps->n && ps->lit[ps->n - 1]) {
        size_t u = strlen(ps->p[ps->n - 1]);
        if (u + l + 1 < sizeof(ps->p[0])) {
            memcpy(ps->p[ps->n - 1] + u, s, l);
            ps->p[ps->n - 1][u + l] = '\0';
        } else {
            ps->n = 99;
        }
        return;
    }
    if (ps->n >= 24) {
        ps->n = 99;
        return;
    }
    snprintf(ps->p[ps->n], sizeof(ps->p[0]), "%.*s", (int)l, s);
    ps->lit[ps->n++] = true;
}

static bool pExprPiece(HPieces *ps, int n, char *ty, size_t tn) {
    if (ps->n >= 24) return false;
    HBuf b;
    binit(&b, ps->p[ps->n], sizeof(ps->p[0]));
    if (!emitE(n, &b, ty, tn, 0)) return false;
    ps->lit[ps->n++] = false;
    return true;
}

static bool fmtPieces(HPieces *ps, int fmt, const int *args, int na) {
    if (g_nd[fmt].k != HS_N_STR) return false;
    const char *c = g_nd[fmt].a + 1, *e = g_nd[fmt].b - 1, *run = c;
    int ai = 0;
    for (; c < e; c++) {
        if (*c == '\\' && c + 1 < e) {
            c++;
            continue;
        }
        if (*c != '%') continue;
        pLit(ps, run, (size_t)(c - run));
        c++;
        if (c >= e) return false;
        if (*c == '%') {
            pLit(ps, "%", 1);
            run = c + 1;
            continue;
        }
        int precision = -1;
        if (*c == '.') {
            c++;
            precision = hintNumber(&c, e);
        }
        if (c >= e || ai >= na) return false;
        char ty[64];
        if (*c == 's' || *c == 'd' || *c == 'i' || *c == 'v' || *c == 'c') {
            if (precision >= 0 || !pExprPiece(ps, args[ai++], ty, sizeof(ty))) return false;
        } else if (*c == 'f' || *c == 'F') {
            char x[480];
            HBuf xb;
            binit(&xb, x, sizeof(x));
            if (!emitE(args[ai++], &xb, ty, sizeof(ty), 0)) return false;
            if (ps->n >= 24) return false;
            if (!strcmp(ty, "Int")) snprintf(ps->p[ps->n], sizeof(ps->p[0]), "format_float(real(%s), %d)", x,
                                             precision < 0 ? 6 : precision);
            else snprintf(ps->p[ps->n], sizeof(ps->p[0]), "format_float(%s, %d)", x, precision < 0 ? 6 : precision);
            ps->lit[ps->n++] = false;
        } else {
            return false;
        }
        run = c + 1;
    }
    pLit(ps, run, (size_t)(e - run));
    return ai == na && ps->n <= 24;
}

static bool addPieces(HPieces *ps, int n) {
    if (pscalStackLow()) return false;
    if (n < 0 || ps->n > 24) return false;
    HNode *x = &g_nd[n];
    char ty[64];
    if (x->k == HS_N_BIN && (nodeIs(n, "++") || nodeIs(n, "<>"))) return addPieces(ps, kid(n, 0)) && addPieces(ps, kid(n, 1));
    if (x->k == HS_N_STR) {
        pLit(ps, x->a + 1, (size_t)(x->b - x->a - 2));
        return true;
    }
    if (x->k == HS_N_CHR) {
        if (spanIs(x->a, x->b, "'\"'")) pLit(ps, "\\\"", 2);
        else pLit(ps, x->a + 1, (size_t)(x->b - x->a - 2));
        return true;
    }
    int parts[16];
    int np = appParts(n, parts, 16);
    if (np == 2 && nameIs(parts[0], "show")) {
        if (!pExprPiece(ps, parts[1], ty, sizeof(ty))) return false;
        if (!strcmp(ty, "Text")) {
            /* `show s` quotes a String */
            char keep[500];
            snprintf(keep, sizeof(keep), "%s", ps->p[ps->n - 1]);
            ps->n--;
            pLit(ps, "\\\"", 2);
            if (ps->n >= 24) return false;
            snprintf(ps->p[ps->n], sizeof(ps->p[0]), "%s", keep);
            ps->lit[ps->n++] = false;
            pLit(ps, "\\\"", 2);
        }
        return ps->n <= 24;
    }
    if (np >= 2 && nameIs(parts[0], "printf")) return fmtPieces(ps, parts[1], parts + 2, np - 2);
    return pExprPiece(ps, n, ty, sizeof(ty));
}

/* `fx { println(...); }` from the pieces; a trailing `\n` is println's */
static bool emitPrint(HBuf *o, HPieces *ps, bool line) {
    if (ps->n > 24) return false;
    if (!line && ps->n && ps->lit[ps->n - 1]) {
        size_t u = strlen(ps->p[ps->n - 1]);
        if (u >= 2 && !strcmp(ps->p[ps->n - 1] + u - 2, "\\n")) {
            ps->p[ps->n - 1][u - 2] = '\0';
            line = true;
            if (!ps->p[ps->n - 1][0] && ps->n > 1) ps->n--;
        }
    }
    bput(o, line ? "fx { println(" : "fx { print(");
    for (int i = 0; i < ps->n; i++) {
        if (i) bput(o, ", ");
        if (ps->lit[i]) bfmt(o, "\"%s\"", ps->p[i]);
        else bput(o, ps->p[i]);
    }
    if (!ps->n) bput(o, "\"\"");
    bput(o, "); } ");
    return o->ok;
}

/* ---- statements ---- */

static bool emitStmt(int n, HBuf *o);
static bool emitAction(int n, HBuf *o);

/* `pat <- src` as a loop's header; names the pattern binds come into scope */
static bool emitGen(int pat, int src, HBuf *o, int *opens) {
    char st[64], sx[700];
    HBuf sb;
    binit(&sb, sx, sizeof(sx));
    /* `[k1..k2]` */
    if (g_nd[src].k == HS_N_RANGE && g_nd[pat].k == HS_N_NAME) {
        char at[64], bt[64];
        bfmt(o, "loop %.*s in ", (int)(g_nd[pat].b - g_nd[pat].a), g_nd[pat].a);
        if (g_nd[src].nk != 2 || !emitE(kid(src, 0), o, at, sizeof(at), 5)) return false;
        bput(o, "..");
        if (!emitE(kid(src, 1), o, bt, sizeof(bt), 5)) return false;
        bput(o, " + 1 { ");
        addName(g_nd[pat].a, (size_t)(g_nd[pat].b - g_nd[pat].a), "Int", NULL);
        (*opens)++;
        return true;
    }
    /* `(k, v) <- Map.toList m` */
    int parts[4];
    if (appParts(src, parts, 4) == 2 && (headIs(parts[0], "Map.toList") || headIs(parts[0], "Map.assocs") ||
                                          headIs(parts[0], "Map.toAscList"))) {
        if (!emitE(parts[1], &sb, st, sizeof(st), 7) || !isMapTy(st) || g_nd[parts[1]].k != HS_N_NAME) return false;
        char vt[64], k[40];
        mapValOf(st, vt, sizeof(vt));
        if (g_nd[pat].k != HS_N_TUPLE || g_nd[pat].nk != 2) return false;
        int pk = kid(pat, 0), pv = kid(pat, 1);
        if (g_nd[pk].k != HS_N_NAME) return false;
        if (nodeIs(pk, "_")) freshName("k", k, sizeof(k));
        else snprintf(k, sizeof(k), "%.*s", (int)(g_nd[pk].b - g_nd[pk].a), g_nd[pk].a);
        bfmt(o, "loop %s in sorted(keys(%s)) { ", k, sx);
        addName(k, strlen(k), "Text", NULL);
        if (g_nd[pv].k == HS_N_NAME && !nodeIs(pv, "_")) {
            char sub[120];
            snprintf(sub, sizeof(sub), "%s[%s]", sx, k);
            addName(g_nd[pv].a, (size_t)(g_nd[pv].b - g_nd[pv].a), vt, sub);
        }
        (*opens)++;
        return true;
    }
    if (!emitE(src, &sb, st, sizeof(st), 0) || !isListTy(st)) return false;
    char et[64];
    elemOf(st, et, sizeof(et));
    if (g_nd[pat].k == HS_N_NAME) {
        char v[40];
        if (nodeIs(pat, "_")) freshName("x", v, sizeof(v));
        else snprintf(v, sizeof(v), "%.*s", (int)(g_nd[pat].b - g_nd[pat].a), g_nd[pat].a);
        bfmt(o, "loop %s in %s { ", v, sx);
        addName(v, strlen(v), et, NULL);
        (*opens)++;
        return true;
    }
    HRec *r = findRec(et);
    if (g_nd[pat].k == HS_N_TUPLE && r && g_nd[pat].nk == r->nf) {
        char v[40];
        freshName("x", v, sizeof(v));
        bfmt(o, "loop %s in %s { ", v, sx);
        for (int i = 0; i < r->nf; i++) {
            int pi = kid(pat, i);
            if (g_nd[pi].k != HS_N_NAME) return false;
            if (nodeIs(pi, "_")) continue;
            char sub[120];
            snprintf(sub, sizeof(sub), "%s.%s", v, r->f[i]);
            addName(g_nd[pi].a, (size_t)(g_nd[pi].b - g_nd[pi].a), r->ft[i], sub);
        }
        (*opens)++;
        return true;
    }
    return false;
}

/* `let pat = e` inside a loop: a list pattern or a `Just` that fails goes on
 * to the next item */
static bool emitPatLet(int pat, int e, HBuf *o, int opens) {
    char ty[64];
    if (g_nd[pat].k == HS_N_NAME && !nodeIs(pat, "_")) {
        char x[1200];
        HBuf xb;
        binit(&xb, x, sizeof(x));
        if (!emitE(e, &xb, ty, sizeof(ty), 0)) return false;
        bfmt(o, "let %.*s: %s = %s; ", (int)(g_nd[pat].b - g_nd[pat].a), g_nd[pat].a, ty, x);
        addName(g_nd[pat].a, (size_t)(g_nd[pat].b - g_nd[pat].a), ty, NULL);
        return o->ok;
    }
    /* `[m, t, ds] = ps` */
    if (g_nd[pat].k == HS_N_LIST && g_nd[pat].nk >= 1) {
        char x[700], ln[40];
        HBuf xb;
        binit(&xb, x, sizeof(x));
        if (!opens || !emitE(e, &xb, ty, sizeof(ty), 7) || !isListTy(ty)) return false;
        if (g_nd[e].k == HS_N_NAME) {
            snprintf(ln, sizeof(ln), "%s", x);
        } else {
            freshName("parts", ln, sizeof(ln));
            bfmt(o, "let %s: %s = %s; ", ln, ty, x);
            addName(ln, strlen(ln), ty, NULL);
        }
        int k = g_nd[pat].nk;
        if (!(g_lenK == k && !strcmp(g_lenName, ln))) bfmt(o, "if length(%s) != %d { continue; } ", ln, k);
        char et[64];
        elemOf(ty, et, sizeof(et));
        for (int i = 0; i < k; i++) {
            int pi = kid(pat, i);
            if (g_nd[pi].k != HS_N_NAME) return false;
            if (nodeIs(pi, "_")) continue;
            bfmt(o, "let %.*s: %s = %s[%d]; ", (int)(g_nd[pi].b - g_nd[pi].a), g_nd[pi].a, et, ln, i);
            addName(g_nd[pi].a, (size_t)(g_nd[pi].b - g_nd[pi].a), et, NULL);
        }
        return o->ok;
    }
    /* `Just d = readMaybe ds :: Maybe Int` */
    int pp[4];
    if (appParts(pat, pp, 4) == 2 && nameIs(pp[0], "Just") && g_nd[pp[1]].k == HS_N_NAME && opens) {
        int r = e;
        const char *ta = NULL, *tb = NULL;
        if (g_nd[r].k == HS_N_ANN) {
            ta = g_nd[r].a;
            tb = g_nd[r].b;
            r = kid(r, 0);
        }
        int rp[4];
        if (appParts(r, rp, 4) != 2 || !nameIs(rp[0], "readMaybe")) return false;
        bool real = false;
        if (ta) {
            if (!startsWord(ta, tb, "Maybe")) return false;
            char at[64];
            if (!hsType(ta + 5, tb, at, sizeof(at))) return false;
            if (!strcmp(at, "Real")) real = true;
            else if (strcmp(at, "Int")) return false;
        }
        char sx[600], st[64];
        HBuf sb;
        binit(&sb, sx, sizeof(sx));
        if (!emitE(rp[1], &sb, st, sizeof(st), 0) || strcmp(st, "Text")) return false;
        const char *v = g_nd[pp[1]].a;
        int vl = (int)(g_nd[pp[1]].b - v);
        bfmt(o, "let (%.*s, %.*sOk) = %s(%s); if !%.*sOk { continue; } ", vl, v, vl, v,
             real ? "try_parse_real" : "try_parse_int", sx, vl, v);
        addName(v, (size_t)vl, real ? "Real" : "Int", NULL);
        return o->ok;
    }
    return false;
}

/* a comprehension's qualifiers, from the qualifier at index `from` */
static bool emitQuals(int comp, int from, HBuf *o, int *opens) {
    g_lenName[0] = '\0';
    g_lenK = 0;
    for (int i = from; i < g_nd[comp].nk; i++) {
        int q = kid(comp, i);
        int k = g_nd[q].k;
        if (k == HS_N_GEN) {
            int pat = kid(q, 0), src = kid(q, 1);
            if (g_nd[src].k == HS_N_LIST && g_nd[src].nk == 1) {
                if (!emitPatLet(pat, kid(src, 0), o, *opens)) return false;
            } else if (!emitGen(pat, src, o, opens)) {
                return false;
            }
        } else if (k == HS_N_LET) {
            if (!emitPatLet(kid(q, 0), kid(q, 1), o, *opens)) return false;
        } else if (k == HS_N_GUARD) {
            int c = kid(q, 0);
            if (!*opens) return false;
            bput(o, "if ");
            if (!emitNot(c, o)) return false;
            bput(o, " { continue; } ");
            /* `length ps == 3` */
            int lp[4];
            if (g_nd[c].k == HS_N_BIN && nodeIs(c, "==") && appParts(kid(c, 0), lp, 4) == 2 &&
                nameIs(lp[0], "length") && g_nd[lp[1]].k == HS_N_NAME && g_nd[kid(c, 1)].k == HS_N_NUM) {
                snprintf(g_lenName, sizeof(g_lenName), "%.*s", (int)(g_nd[lp[1]].b - g_nd[lp[1]].a), g_nd[lp[1]].a);
                g_lenK = atoi(g_nd[kid(c, 1)].a);
            }
        } else {
            return false;
        }
    }
    return o->ok;
}

static void closeLoops(HBuf *o, int opens) {
    while (opens-- > 0) bput(o, "} ");
}

/* A record for a tuple's names, `parsed` giving `Parsed`; one already made
 * with the same fields is used again. */
static HRec *recFor(const char *bind, const char f[][32], const char ft[][40], int nf, bool *isNew) {
    for (int i = 0; i < g_nrec; i++) {
        HRec *r = &g_rec[i];
        bool same = r->nf == nf;
        for (int k = 0; same && k < nf; k++) same = !strcmp(r->f[k], f[k]) && !strcmp(r->ft[k], ft[k]);
        if (same) {
            *isNew = false;
            return r;
        }
    }
    if (g_nrec >= 8 || nf > 8) return NULL;
    HRec *r = &g_rec[g_nrec];
    char nm[40];
    snprintf(nm, sizeof(nm), "%s", bind);
    size_t l = strlen(nm);
    if (l > 4 && !strcmp(nm + l - 3, "ies")) strcpy(nm + l - 3, "y");
    else if (l > 3 && nm[l - 1] == 's' && nm[l - 2] != 's') nm[l - 1] = '\0';
    nm[0] = (char)toupper((unsigned char)nm[0]);
    if (findRec(nm) || findName(nm)) strncat(nm, "Row", sizeof(nm) - strlen(nm) - 1);
    snprintf(r->name, sizeof(r->name), "%s", nm);
    r->nf = nf;
    for (int k = 0; k < nf; k++) {
        snprintf(r->f[k], sizeof(r->f[k]), "%s", f[k]);
        snprintf(r->ft[k], sizeof(r->ft[k]), "%s", ft[k]);
    }
    g_nrec++;
    *isNew = true;
    return r;
}

static bool declared(const char *w, size_t wl) {
    HName *n = findNameN(w, wl);
    return n && n->top && !n->kind;
}

static void letHead(HBuf *o, const char *name, const char *ty, bool *assign) {
    *assign = declared(name, strlen(name));
    if (*assign) bfmt(o, "%s = ", name);
    else bfmt(o, "let %s: %s = ", name, ty);
}

static void bindTop(const char *name, const char *ty) {
    HName *n = findName(name);
    if (n && n->top) return;
    n = addName(name, strlen(name), ty, NULL);
    if (n) n->top = true;
}

/* `let xs = [e | quals]` */
static bool compLet(const char *name, int comp, HBuf *o) {
    char body[2600];
    HBuf bb;
    binit(&bb, body, sizeof(body));
    int save = g_nnm, opens = 0;
    if (!emitQuals(comp, 1, &bb, &opens) || !opens) {
        g_nnm = save;
        return false;
    }
    int e = kid(comp, 0);
    char et[64], ex[1200];
    HBuf eb;
    binit(&eb, ex, sizeof(ex));
    char decl[600] = "";
    if (g_nd[e].k == HS_N_TUPLE) {
        char f[8][32], ft[8][40], fx[8][300];
        int nf = g_nd[e].nk;
        if (nf > 8) {
            g_nnm = save;
            return false;
        }
        for (int i = 0; i < nf; i++) {
            int c = kid(e, i);
            HBuf fb;
            binit(&fb, fx[i], sizeof(fx[i]));
            if (!emitE(c, &fb, ft[i], sizeof(ft[i]), 0)) {
                g_nnm = save;
                return false;
            }
            if (g_nd[c].k == HS_N_NAME) snprintf(f[i], sizeof(f[i]), "%.*s", (int)(g_nd[c].b - g_nd[c].a), g_nd[c].a);
            else snprintf(f[i], sizeof(f[i]), "f%d", i + 1);
        }
        bool isNew;
        HRec *r = recFor(name, (const char(*)[32])f, (const char(*)[40])ft, nf, &isNew);
        if (!r) {
            g_nnm = save;
            return false;
        }
        if (isNew) {
            HBuf db;
            binit(&db, decl, sizeof(decl));
            bfmt(&db, "type %s { ", r->name);
            for (int i = 0; i < nf; i++) bfmt(&db, "%s: %s; ", r->f[i], r->ft[i]);
            bput(&db, "} ");
        }
        bfmt(&eb, "new %s { ", r->name);
        for (int i = 0; i < nf; i++) bfmt(&eb, "%s%s: %s", i ? ", " : "", r->f[i], fx[i]);
        bput(&eb, " }");
        snprintf(et, sizeof(et), "%s", r->name);
    } else if (!emitE(e, &eb, et, sizeof(et), 0)) {
        g_nnm = save;
        return false;
    }
    bfmt(&bb, "%s = %s + [%s]; ", name, name, ex);
    closeLoops(&bb, opens);
    g_nnm = save;
    bool assign;
    char lt[80];
    snprintf(lt, sizeof(lt), "%s[]", et);
    bput(o, decl);
    letHead(o, name, lt, &assign);
    bfmt(o, "[]; %s", body);
    bindTop(name, lt);
    return o->ok && bb.ok;
}

/* `Map.fromListWith (+) [(k, v) | quals]`, `foldl' (\acc p -> Map.insertWith
 * (+) k v acc) Map.empty xs` */
static bool mapAccum(const char *name, int op, int comp, int from, int key, int val, HBuf *o, bool assignOnly) {
    bool add = false, cat = false;
    if (op >= 0) {
        if (g_nd[op].k != HS_N_SECT || g_nd[op].nk) return false;
        add = nodeIs(op, "+");
        cat = nodeIs(op, "++");
        if (!add && !cat) return false;
    }
    char body[2400];
    HBuf bb;
    binit(&bb, body, sizeof(body));
    int save = g_nnm, opens = 0;
    if (comp >= 0 && (!emitQuals(comp, from, &bb, &opens) || !opens)) {
        g_nnm = save;
        return false;
    }
    char kx[400], kt[64], vx[600], vt[64];
    HBuf kb, vb;
    binit(&kb, kx, sizeof(kx));
    binit(&vb, vx, sizeof(vx));
    if (!emitE(key, &kb, kt, sizeof(kt), 0) || strcmp(kt, "Text") || !emitE(val, &vb, vt, sizeof(vt), cat ? 5 : 5)) {
        g_nnm = save;
        return false;
    }
    const char *z = zeroOf(vt);
    if (assignOnly) bfmt(&bb, "%s[%s] = %s; ", name, kx, vx);
    else if (!z) {
        g_nnm = save;
        return false;
    } else bfmt(&bb, "%s[%s] = get(%s, %s, %s) + %s; ", name, kx, name, kx, z, vx);
    closeLoops(&bb, opens);
    g_nnm = save;
    char mt[96];
    snprintf(mt, sizeof(mt), "Map[Text, %s]", vt);
    bool assign;
    letHead(o, name, mt, &assign);
    bfmt(o, "{}; %s", body);
    bindTop(name, mt);
    return o->ok && bb.ok;
}

/* the key of `comparing f` for an item `item`: f's body with its names
 * as item's fields; up to 4 keys, each with its direction */
static bool keyOf(int f, const char *item, const char *rtype, char keys[4][300], bool down[4], int *nk) {
    HRec *r = findRec(rtype);
    char sub[120];
    if (g_nd[f].k == HS_N_NAME && r && r->nf == 2 && (nodeIs(f, "fst") || nodeIs(f, "snd"))) {
        snprintf(keys[0], 300, "%s.%s", item, r->f[nodeIs(f, "snd")]);
        down[0] = false;
        *nk = 1;
        return true;
    }
    if (g_nd[f].k != HS_N_LAM || g_nd[f].nk != 2) return false;
    int pat = kid(f, 0), body = kid(f, 1);
    int save = g_nnm;
    if (g_nd[pat].k == HS_N_TUPLE && r && g_nd[pat].nk == r->nf) {
        for (int i = 0; i < r->nf; i++) {
            int pi = kid(pat, i);
            if (g_nd[pi].k != HS_N_NAME) return false;
            if (nodeIs(pi, "_")) continue;
            snprintf(sub, sizeof(sub), "%s.%s", item, r->f[i]);
            addName(g_nd[pi].a, (size_t)(g_nd[pi].b - g_nd[pi].a), r->ft[i], sub);
        }
    } else if (g_nd[pat].k == HS_N_NAME) {
        addName(g_nd[pat].a, (size_t)(g_nd[pat].b - g_nd[pat].a), rtype, item);
    } else {
        return false;
    }
    int comps[4], nc = 0;
    if (g_nd[body].k == HS_N_TUPLE) {
        if (g_nd[body].nk > 4) {
            g_nnm = save;
            return false;
        }
        for (int i = 0; i < g_nd[body].nk; i++) comps[nc++] = kid(body, i);
    } else {
        comps[nc++] = body;
    }
    for (int i = 0; i < nc; i++) {
        int c = comps[i], pp[4];
        down[i] = false;
        if (appParts(c, pp, 4) == 2 && nameIs(pp[0], "Down")) {
            down[i] = true;
            c = pp[1];
        }
        char kt[64];
        HBuf kb;
        binit(&kb, keys[i], 300);
        if (!emitE(c, &kb, kt, sizeof(kt), 4)) {
            g_nnm = save;
            return false;
        }
    }
    g_nnm = save;
    *nk = nc;
    return true;
}

/* `x` before `best` by the keys: the largest, the last of equals (GHC's
 * maximumBy), or the smallest, the first of equals (minimumBy) */
static void keyTest(HBuf *o, char kx[4][300], char kb[4][300], const bool *down, int nk, bool isMax) {
    for (int i = 0; i < nk; i++) {
        bool gt = isMax != down[i];
        bool last = i == nk - 1;
        const char *op = last ? (isMax ? (gt ? ">=" : "<=") : (gt ? ">" : "<")) : (gt ? ">" : "<");
        if (!last) bfmt(o, "%s %s %s || (%s == %s && ", kx[i], op, kb[i], kx[i], kb[i]);
        else bfmt(o, "%s %s %s", kx[i], op, kb[i]);
    }
    for (int i = 0; i < nk - 1; i++) bput(o, ")");
}

/* the keys `f` gives the pair of map m's key k: `snd` m[k], `fst` k,
 * `g . snd` g(m[k]), `\(k, v) -> e` or `\(k, v) -> (e1, Down e2)` */
static bool mapKeys(int f, const char *m, const char *vt, const char *k, char keys[4][300], bool down[4], int *nk) {
    char sub[120];
    snprintf(sub, sizeof(sub), "%s[%s]", m, k);
    *nk = 1;
    down[0] = false;
    if (nameIs(f, "snd")) return snprintf(keys[0], 300, "%s", sub) < 300;
    if (nameIs(f, "fst")) return snprintf(keys[0], 300, "%s", k) < 300;
    int save = g_nnm;
    char ty[64];
    bool ok = false;
    if (g_nd[f].k == HS_N_BIN && nodeIs(f, ".") && (nameIs(kid(f, 1), "snd") || nameIs(kid(f, 1), "fst"))) {
        /* `g . snd`: g applied to a name that stands for the value */
        static const char vname[] = "_v";
        bool bySnd = nameIs(kid(f, 1), "snd");
        addName(vname, 2, bySnd ? vt : "Text", bySnd ? sub : k);
        int v = mk(HS_N_NAME, vname, vname + 2), app = mk(HS_N_APP, NULL, NULL), g = kid(f, 0);
        if (v >= 0 && app >= 0 && g_nd[g].k == HS_N_NAME) {
            int gg = mk(HS_N_NAME, g_nd[g].a, g_nd[g].b);
            addKid(app, gg);
            addKid(app, v);
            HBuf o;
            binit(&o, keys[0], 300);
            ok = gg >= 0 && emitE(app, &o, ty, sizeof(ty), 4);
        }
    } else if (g_nd[f].k == HS_N_LAM && g_nd[f].nk == 2 && g_nd[kid(f, 0)].k == HS_N_TUPLE && g_nd[kid(f, 0)].nk == 2) {
        int pk = kid(kid(f, 0), 0), pv = kid(kid(f, 0), 1), body = kid(f, 1);
        if (g_nd[pk].k == HS_N_NAME && !nodeIs(pk, "_")) addName(g_nd[pk].a, (size_t)(g_nd[pk].b - g_nd[pk].a), "Text", k);
        if (g_nd[pv].k == HS_N_NAME && !nodeIs(pv, "_")) addName(g_nd[pv].a, (size_t)(g_nd[pv].b - g_nd[pv].a), vt, sub);
        int comps[4], nc = 0;
        if (g_nd[body].k == HS_N_TUPLE && g_nd[body].nk <= 4) {
            for (int i = 0; i < g_nd[body].nk; i++) comps[nc++] = kid(body, i);
        } else {
            comps[nc++] = body;
        }
        ok = true;
        for (int i = 0; ok && i < nc; i++) {
            int c = comps[i], pp[4];
            down[i] = false;
            if (appParts(c, pp, 4) == 2 && nameIs(pp[0], "Down")) {
                down[i] = true;
                c = pp[1];
            }
            HBuf o;
            binit(&o, keys[i], 300);
            ok = emitE(c, &o, ty, sizeof(ty), 4);
        }
        *nk = nc;
    }
    g_nnm = save;
    return ok;
}

/* `let (a, b) = maximumBy (comparing f) xs` */
static bool bestLet(int pat, bool isMax, int keyf, int xs, HBuf *o) {
    int parts[4];
    /* over a map: `Map.toList m`, by `snd`, `fst`, `f . snd` or a lambda */
    if (appParts(xs, parts, 4) == 2 && headIs(parts[0], "Map.toList")) {
        char mx[200], mt[64], vt[64];
        HBuf mb;
        binit(&mb, mx, sizeof(mx));
        if (g_nd[parts[1]].k != HS_N_NAME || !emitE(parts[1], &mb, mt, sizeof(mt), 7) || !isMapTy(mt)) return false;
        mapValOf(mt, vt, sizeof(vt));
        if (g_nd[pat].k != HS_N_TUPLE || g_nd[pat].nk != 2) return false;
        int pa = kid(pat, 0), pb = kid(pat, 1);
        if (g_nd[pa].k != HS_N_NAME || g_nd[pb].k != HS_N_NAME) return false;
        char a[40], b[40], k[40];
        if (nodeIs(pa, "_")) freshName("best", a, sizeof(a));
        else snprintf(a, sizeof(a), "%.*s", (int)(g_nd[pa].b - g_nd[pa].a), g_nd[pa].a);
        bool hasB = !nodeIs(pb, "_");
        snprintf(b, sizeof(b), "%.*s", (int)(g_nd[pb].b - g_nd[pb].a), g_nd[pb].a);
        freshName("k", k, sizeof(k));
        char kk[4][300], ka[4][300];
        bool dk[4], da[4];
        int nk, na;
        if (!mapKeys(keyf, mx, vt, k, kk, dk, &nk) || !mapKeys(keyf, mx, vt, a, ka, da, &na) || nk != na) return false;
        const char *z = zeroOf(vt);
        if (hasB && !z) return false;
        bool asg;
        letHead(o, a, "Text", &asg);
        bput(o, "\"\"; ");
        if (hasB) {
            letHead(o, b, vt, &asg);
            bfmt(o, "%s; ", z);
        }
        bfmt(o, "loop %s in sorted(keys(%s)) { if %s == \"\" || ", k, mx, a);
        if (nk > 1) bput(o, "(");
        keyTest(o, kk, ka, dk, nk, isMax);
        if (nk > 1) bput(o, ")");
        bfmt(o, " { %s = %s; ", a, k);
        if (hasB) bfmt(o, "%s = %s[%s]; ", b, mx, k);
        bput(o, "} } ");
        bindTop(a, "Text");
        if (hasB) bindTop(b, vt);
        return o->ok;
    }
    /* over a list of records */
    char sx[300], st[64], rt[64];
    HBuf sb;
    binit(&sb, sx, sizeof(sx));
    if (g_nd[xs].k != HS_N_NAME || !emitE(xs, &sb, st, sizeof(st), 7) || !isListTy(st)) return false;
    elemOf(st, rt, sizeof(rt));
    HRec *r = findRec(rt);
    if (!r) return false;
    char best[40], x[40];
    if (g_nd[pat].k == HS_N_NAME) snprintf(best, sizeof(best), "%.*s", (int)(g_nd[pat].b - g_nd[pat].a), g_nd[pat].a);
    else freshName("best", best, sizeof(best));
    freshName("x", x, sizeof(x));
    if (!strcmp(x, best)) freshName("item", x, sizeof(x));
    char kx[4][300], kb[4][300];
    bool down[4], down2[4];
    int nk, nk2;
    if (!keyOf(keyf, x, rt, kx, down, &nk) || !keyOf(keyf, best, rt, kb, down2, &nk2) || nk != nk2) return false;
    bool asg;
    letHead(o, best, rt, &asg);
    bfmt(o, "%s[0]; loop %s in %s { if ", sx, x, sx);
    keyTest(o, kx, kb, down, nk, isMax);
    bfmt(o, " { %s = %s; } } ", best, x);
    bindTop(best, rt);
    if (g_nd[pat].k == HS_N_TUPLE) {
        if (g_nd[pat].nk != r->nf) return false;
        for (int i = 0; i < r->nf; i++) {
            int pi = kid(pat, i);
            if (g_nd[pi].k != HS_N_NAME) return false;
            if (nodeIs(pi, "_")) continue;
            char nm[40];
            snprintf(nm, sizeof(nm), "%.*s", (int)(g_nd[pi].b - g_nd[pi].a), g_nd[pi].a);
            letHead(o, nm, r->ft[i], &asg);
            bfmt(o, "%s.%s; ", best, r->f[i]);
            bindTop(nm, r->ft[i]);
        }
    }
    return o->ok;
}

/* `comparing f`, through `$` or parentheses */
static int comparingOf(int n) {
    int parts[4];
    if (appParts(n, parts, 4) == 2 && nameIs(parts[0], "comparing")) return parts[1];
    return -1;
}

static bool emitLet(int pat, int e, HBuf *o) {
    char name[40] = "";
    if (g_nd[pat].k == HS_N_NAME) {
        if (nodeIs(pat, "_")) return false;
        snprintf(name, sizeof(name), "%.*s", (int)(g_nd[pat].b - g_nd[pat].a), g_nd[pat].a);
    }
    int parts[16];
    int np = appParts(e, parts, 16);
    /* `fst (maximumBy ...)`: the pair's first, alone */
    if (np == 2 && name[0] && (nameIs(parts[0], "fst") || nameIs(parts[0], "snd"))) {
        int in[4];
        if (appParts(parts[1], in, 4) == 3 && (nameIs(in[0], "maximumBy") || nameIs(in[0], "minimumBy"))) {
            int kf = comparingOf(in[1]);
            if (kf < 0) return false;
            /* a pattern of two names, the other one `_` */
            static const char under[] = "_";
            int tu = mk(HS_N_TUPLE, NULL, NULL), w = mk(HS_N_NAME, under, under + 1), nn = mk(HS_N_NAME, g_nd[pat].a, g_nd[pat].b);
            if (tu < 0 || w < 0 || nn < 0) return false;
            if (nameIs(parts[0], "fst")) {
                addKid(tu, nn);
                addKid(tu, w);
            } else {
                addKid(tu, w);
                addKid(tu, nn);
            }
            return bestLet(tu, nameIs(in[0], "maximumBy"), kf, in[2], o);
        }
    }
    if (np == 3 && (nameIs(parts[0], "maximumBy") || nameIs(parts[0], "minimumBy"))) {
        int kf = comparingOf(parts[1]);
        return kf >= 0 && bestLet(pat, nameIs(parts[0], "maximumBy"), kf, parts[2], o);
    }
    if (!name[0]) return false;
    if (g_nd[e].k == HS_N_COMP) return compLet(name, e, o);
    /* `Map.fromListWith (+) [(k, v) | ...]`, `Map.fromList [...]` */
    if (np == 3 && headIs(parts[0], "Map.fromListWith")) {
        int src = parts[2];
        if (g_nd[src].k == HS_N_COMP) {
            int el = kid(src, 0);
            if (g_nd[el].k != HS_N_TUPLE || g_nd[el].nk != 2) return false;
            return mapAccum(name, parts[1], src, 1, kid(el, 0), kid(el, 1), o, false);
        }
        /* `map (\(m, _, d) -> (m, d)) parsed` */
        int mp[4];
        if (appParts(src, mp, 4) == 3 && nameIs(mp[0], "map") && g_nd[mp[1]].k == HS_N_LAM && g_nd[mp[1]].nk == 2) {
            int lam = mp[1], body = kid(lam, 1);
            if (g_nd[body].k != HS_N_TUPLE || g_nd[body].nk != 2) return false;
            char gen[3000];
            HBuf gb;
            binit(&gb, gen, sizeof(gen));
            int save = g_nnm, opens = 0;
            if (!emitGen(kid(lam, 0), mp[2], &gb, &opens)) {
                g_nnm = save;
                return false;
            }
            char kx[400], kt[64], vx[600], vt[64];
            HBuf kb, vb;
            binit(&kb, kx, sizeof(kx));
            binit(&vb, vx, sizeof(vx));
            bool ok = emitE(kid(body, 0), &kb, kt, sizeof(kt), 0) && !strcmp(kt, "Text") &&
                      emitE(kid(body, 1), &vb, vt, sizeof(vt), 5) && zeroOf(vt) && nodeIs(parts[1], "+");
            g_nnm = save;
            if (!ok) return false;
            char mt[96];
            snprintf(mt, sizeof(mt), "Map[Text, %s]", vt);
            bool asg;
            letHead(o, name, mt, &asg);
            bfmt(o, "{}; %s%s[%s] = get(%s, %s, %s) + %s; ", gen, name, kx, name, kx, zeroOf(vt), vx);
            closeLoops(o, opens);
            bindTop(name, mt);
            return o->ok;
        }
        return false;
    }
    if (np == 2 && headIs(parts[0], "Map.fromList") && g_nd[parts[1]].k == HS_N_COMP) {
        int src = parts[1], el = kid(src, 0);
        if (g_nd[el].k != HS_N_TUPLE || g_nd[el].nk != 2) return false;
        return mapAccum(name, -1, src, 1, kid(el, 0), kid(el, 1), o, true);
    }
    /* `foldl' (\acc (m, _, d) -> Map.insertWith (+) m d acc) Map.empty parsed` */
    if (np == 4 && (nameIs(parts[0], "foldl'") || nameIs(parts[0], "foldl") || nameIs(parts[0], "foldr")) &&
        headIs(parts[2], "Map.empty") && g_nd[parts[1]].k == HS_N_LAM && g_nd[parts[1]].nk == 3) {
        int lam = parts[1];
        bool right = nameIs(parts[0], "foldr");
        int accP = kid(lam, right ? 1 : 0), itemP = kid(lam, right ? 0 : 1), body = kid(lam, 2);
        int bp[8];
        if (appParts(body, bp, 8) != 5 || !headIs(bp[0], "Map.insertWith") || !sameName(bp[4], accP)) return false;
        char gen[3000];
        HBuf gb;
        binit(&gb, gen, sizeof(gen));
        int save = g_nnm, opens = 0;
        if (!emitGen(itemP, parts[3], &gb, &opens)) {
            g_nnm = save;
            return false;
        }
        if (g_nd[bp[1]].k != HS_N_SECT || g_nd[bp[1]].nk || !(nodeIs(bp[1], "+") || nodeIs(bp[1], "++"))) {
            g_nnm = save;
            return false;
        }
        char kx[400], kt[64], vx[600], vt[64];
        HBuf kb, vb;
        binit(&kb, kx, sizeof(kx));
        binit(&vb, vx, sizeof(vx));
        bool ok = emitE(bp[2], &kb, kt, sizeof(kt), 0) && !strcmp(kt, "Text") &&
                  emitE(bp[3], &vb, vt, sizeof(vt), 5) && zeroOf(vt) && (nodeIs(bp[1], "+") || isListTy(vt));
        g_nnm = save;
        if (!ok) return false;
        char mt[96];
        snprintf(mt, sizeof(mt), "Map[Text, %s]", vt);
        bool asg;
        letHead(o, name, mt, &asg);
        bfmt(o, "{}; %s%s[%s] = get(%s, %s, %s) + %s; ", gen, name, kx, name, kx, zeroOf(vt), vx);
        closeLoops(o, opens);
        bindTop(name, mt);
        return o->ok;
    }
    char x[1600], ty[64];
    HBuf xb;
    binit(&xb, x, sizeof(x));
    if (!emitE(e, &xb, ty, sizeof(ty), 0)) return false;
    bool asg;
    letHead(o, name, ty, &asg);
    bfmt(o, "%s; ", x);
    bindTop(name, ty);
    return o->ok;
}

/* `mapM_ f xs`, `forM_ xs f` */
static bool emitLoop(int xs, int f, HBuf *o) {
    int save = g_nnm, opens = 0;
    if (g_nd[f].k == HS_N_LAM && g_nd[f].nk == 2) {
        if (!emitGen(kid(f, 0), xs, o, &opens) || !emitAction(kid(f, 1), o)) {
            g_nnm = save;
            return false;
        }
        closeLoops(o, opens);
        g_nnm = save;
        return o->ok;
    }
    if (nameIs(f, "putStrLn") || nameIs(f, "print")) {
        char v[40];
        freshName("x", v, sizeof(v));
        char sx[600], st[64];
        HBuf sb;
        binit(&sb, sx, sizeof(sx));
        if (!emitE(xs, &sb, st, sizeof(st), 0) || !isListTy(st)) return false;
        bfmt(o, "loop %s in %s { fx { println(%s); } } ", v, sx, v);
        return o->ok;
    }
    return false;
}

static bool emitAction(int n, HBuf *o) {
    if (pscalStackLow()) return false;
    if (n < 0) return false;
    if (g_nd[n].k == HS_N_DO) {
        for (int i = 0; i < g_nd[n].nk; i++)
            if (!emitStmt(kid(n, i), o)) return false;
        return true;
    }
    int parts[16];
    int np = appParts(n, parts, 16);
    if (np < 1 || g_nd[parts[0]].k != HS_N_NAME) return false;
    int h = parts[0];
    if ((nameIs(h, "putStrLn") || nameIs(h, "putStr")) && np == 2) {
        HPieces ps;
        ps.n = 0;
        if (!addPieces(&ps, parts[1])) return false;
        return emitPrint(o, &ps, nameIs(h, "putStrLn"));
    }
    if (nameIs(h, "print") && np == 2) {
        HPieces ps;
        ps.n = 0;
        char ty[64];
        if (!pExprPiece(&ps, parts[1], ty, sizeof(ty))) return false;
        if (!strcmp(ty, "Text")) return false;
        return emitPrint(o, &ps, true);
    }
    if (nameIs(h, "printf") && np >= 2) {
        HPieces ps;
        ps.n = 0;
        if (!fmtPieces(&ps, parts[1], parts + 2, np - 2)) return false;
        return emitPrint(o, &ps, false);
    }
    if ((nameIs(h, "mapM_") || nameIs(h, "mapM")) && np == 3) return emitLoop(parts[2], parts[1], o);
    if ((nameIs(h, "forM_") || nameIs(h, "forM") || nameIs(h, "for_")) && np == 3) return emitLoop(parts[1], parts[2], o);
    if ((nameIs(h, "when") || nameIs(h, "unless")) && np == 3) {
        bput(o, "if ");
        if (nameIs(h, "unless")) {
            if (!emitNot(parts[1], o)) return false;
        } else {
            char ty[64];
            if (!emitE(parts[1], o, ty, sizeof(ty), 0) || strcmp(ty, "Bool")) return false;
        }
        bput(o, " { ");
        if (!emitAction(parts[2], o)) return false;
        bput(o, "} ");
        return o->ok;
    }
    return false;
}

static bool emitStmt(int n, HBuf *o) {
    if (n < 0) return false;
    if (g_nd[n].k == HS_N_LET) return emitLet(kid(n, 0), kid(n, 1), o);
    if (g_nd[n].k == HS_N_GEN) return false;
    return emitAction(n, o);
}


/* ---- top-level functions ---- */

/* `name :: A -> B -> R` in Aether's types, split at its top-level arrows;
 * `IO ()` is "IO" */
static int sigTypes(const char *a, const char *b, char ts[8][64]) {
    int n = 0, d = 0;
    const char *s = a;
    for (const char *q = a; q <= b; q++) {
        if (q < b) {
            if (*q == '(' || *q == '[') d++;
            else if (*q == ')' || *q == ']') d--;
        }
        if (q == b || (!d && q + 1 < b && q[0] == '-' && q[1] == '>')) {
            if (n >= 8) return -1;
            if (!hsType(s, q, ts[n], 64)) {
                const char *x = s, *y = q;
                trim(&x, &y);
                if (q < b || !startsWord(x, y, "IO")) return -1;
                snprintf(ts[n], 64, "IO");
            }
            n++;
            if (q == b) break;
            q++;
            s = q + 1;
        }
    }
    return n;
}

/* `name :: type` */
static bool sigName(const char *a, const char *b, const char **ne, const char **ta) {
    const char *c = a;
    if (c >= b || !(islower((unsigned char)*c) || *c == '_')) return false;
    while (c < b && wordCh(*c)) c++;
    const char *e = c;
    c = skipSpH(c, b);
    if (!startsWith(c, b, "::")) return false;
    *ne = e;
    *ta = c + 2;
    return true;
}

/* `name args = body` or `name args | guard = e` at the top level */
static bool eqName(const char *a, const char *b, const char **ne) {
    const char *c = a;
    if (c >= b || !(islower((unsigned char)*c) || *c == '_')) return false;
    while (c < b && wordCh(*c)) c++;
    *ne = c;
    for (const char *q = c; q < b; q++) {
        const char *le = litEnd(q, a, b);
        if (le) {
            q = le;
            continue;
        }
        if (*q == '=' && !symCh(q[1]) && !symCh(q[-1])) return true;
        if (*q == '|' && !symCh(q[1]) && !symCh(q[-1])) return true;
    }
    return false;
}

/* eqName over the statement from line s, its guards on the lines below */
static bool eqStmt(int s, const char **ne) {
    const char *a, *b;
    char buf[4000];
    int last;
    if (!lineCode(s, &a, &b) || !joinStmt(s, buf, sizeof(buf), &last)) return false;
    const char *je;
    if (!eqName(buf, buf + strlen(buf), &je)) return false;
    *ne = a + (je - buf);
    return true;
}

static bool splitHelper(const char *na, const char *ne, char ts[8][64], int nt) {
    if (isSplitName(na, ne)) return true;
    return nt == 3 && !strcmp(ts[0], "Text") && !strcmp(ts[1], "Text") && !strcmp(ts[2], "Text[]");
}

/* The function from the statement at s: its `::` line and equations,
 * lines *from to *to. */
static bool fnSpan(int s, int *from, int *to, char *name, size_t nn, int *sigLine) {
    const char *a, *b, *ne, *ta;
    if (!lineCode(s, &a, &b) || g_ind[s] != 0) return false;
    *sigLine = 0;
    if (sigName(a, b, &ne, &ta)) {
        *sigLine = s;
    } else if (eqStmt(s, &ne)) {
        /* its `::` line, the statement above */
        for (int p = s - 1; p >= 1; p--) {
            if (!g_start[p]) continue;
            int ps = g_start[p];
            const char *pa, *pb, *pe, *pt;
            if (lineCode(ps, &pa, &pb) && sigName(pa, pb, &pe, &pt) && pe - pa == ne - a && !strncmp(pa, a, (size_t)(ne - a)))
                *sigLine = ps;
            break;
        }
    } else {
        return false;
    }
    snprintf(name, nn, "%.*s", (int)(ne - a), a);
    *from = *sigLine ? *sigLine : s;
    *to = stmtEnd(*from);
    for (int l = *to + 1; l <= g_nl; l++) {
        if (!g_start[l]) continue;
        if (g_start[l] != l) break;
        const char *x, *y;
        if (!lineCode(l, &x, &y) || g_ind[l] != 0 || !startsWord(x, y, name) || !eqStmt(l, &ne)) break;
        *to = stmtEnd(l);
        l = *to;
    }
    return true;
}

static void learnFn(int s) {
    int from, to, sl;
    char name[40];
    if (!fnSpan(s, &from, &to, name, sizeof(name), &sl) || !sl) return;
    const char *a, *b, *ne, *ta;
    lineCode(sl, &a, &b);
    if (!sigName(a, b, &ne, &ta)) return;
    char ts[8][64];
    int nt = sigTypes(ta, b, ts);
    if (nt < 1) return;
    if (findName(name)) return;
    if (splitHelper(a, ne, ts, nt)) {
        HName *n = addName(name, strlen(name), "Text[]", NULL);
        if (n) {
            n->kind = 2;
            /* `splitComma :: String -> [String]`: its separator */
            if (nt == 2) {
                for (int l = from; l <= to; l++) {
                    const char *x, *y;
                    if (!lineCode(l, &x, &y)) continue;
                    for (const char *q = x; q + 2 < y; q++)
                        if (*q == '\'' && q[2] == '\'' && !wordCh(q > x ? q[-1] : ' ')) {
                            snprintf(n->sub, sizeof(n->sub), "%c", q[1]);
                            l = to + 1;
                            break;
                        }
                }
            }
        }
        return;
    }
    if (!strcmp(ts[nt - 1], "IO")) return;
    HName *n = addName(name, strlen(name), ts[nt - 1], NULL);
    if (n) n->kind = 1;
}

/* A function in Aether's words: `fn name(x: T) -> U { ret e; }` */
static bool fnText(int from, int to, int sl, const char *name, HBuf *o) {
    const char *a, *b, *ne, *ta;
    if (!sl || !lineCode(sl, &a, &b) || !sigName(a, b, &ne, &ta)) return false;
    char ts[8][64];
    int nt = sigTypes(ta, b, ts);
    if (nt < 1 || !strcmp(ts[nt - 1], "IO")) return false;
    /* one equation */
    int eq = 0;
    for (int l = sl + 1; l <= to; l++)
        if (g_start[l] == l) {
            if (eq) return false;
            eq = l;
        }
    if (!eq) return false;
    int last;
    if (!joinStmt(eq, g_join, sizeof(g_join), &last)) return false;
    const char *ja = g_join, *jb = g_join + strlen(g_join);
    if (hasWord(ja, jb, "where") || hasWord(ja, jb, "case") || !lex(ja, jb)) return false;
    g_nnd = 0;
    g_pos = 1;
    int save = g_nnm;
    bfmt(o, "fn %s(", name);
    int np = 0;
    while (g_tk[g_pos].t == HS_T_ID) {
        if (np >= nt - 1) {
            g_nnm = save;
            return false;
        }
        bfmt(o, "%s%.*s: %s", np ? ", " : "", (int)(g_tk[g_pos].b - g_tk[g_pos].a), g_tk[g_pos].a, ts[np]);
        addName(g_tk[g_pos].a, (size_t)(g_tk[g_pos].b - g_tk[g_pos].a), ts[np], NULL);
        np++;
        g_pos++;
    }
    if (np != nt - 1) {
        g_nnm = save;
        return false;
    }
    bfmt(o, ") -> %s { ", ts[nt - 1]);
    /* a function that calls itself */
    HName *self = addName(name, strlen(name), ts[nt - 1], NULL);
    if (self) self->kind = 1;
    bool ok = true;
    if (atOp("=")) {
        g_pos++;
        int e = pExpr(0);
        char ty[64];
        ok = e >= 0 && g_tk[g_pos].t == HS_T_END;
        if (ok) bput(o, "ret ");
        ok = ok && emitE(e, o, ty, sizeof(ty), 0);
        if (ok) bput(o, "; ");
    } else {
        bool other = false;
        while (ok && atOp("|")) {
            g_pos++;
            int c = pExpr(0);
            if (c < 0 || !atOp("=")) {
                ok = false;
                break;
            }
            g_pos++;
            int e = pExpr(0);
            char ty[64], ct[64];
            if (e < 0) {
                ok = false;
                break;
            }
            if (nameIs(c, "otherwise")) {
                bput(o, "ret ");
                ok = emitE(e, o, ty, sizeof(ty), 0);
                bput(o, "; ");
                other = true;
                break;
            }
            bput(o, "if ");
            ok = emitE(c, o, ct, sizeof(ct), 0);
            bput(o, " { ret ");
            ok = ok && emitE(e, o, ty, sizeof(ty), 0);
            bput(o, "; } ");
        }
        ok = ok && other && g_tk[g_pos].t == HS_T_END;
    }
    g_nnm = save;
    if (!ok) return false;
    bput(o, "}");
    (void)from;
    return o->ok;
}

/* ---- Aether lines already mended ---- */

static void learnAether(const char *a, const char *b) {
    int d = 0;
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(q, a, b);
        if (le) {
            q = le;
            continue;
        }
        if (*q == '{') d++;
        else if (*q == '}') d--;
        if (d != 0 || (q > a && wordCh(q[-1]))) continue;
        if (startsWord(q, b, "type")) {
            const char *c = skipSpH(q + 4, b), *ne = c;
            while (ne < b && wordCh(*ne)) ne++;
            c = skipSpH(ne, b);
            if (c >= b || *c != '{' || g_nrec >= 8) continue;
            HRec *r = &g_rec[g_nrec];
            memset(r, 0, sizeof(*r));
            snprintf(r->name, sizeof(r->name), "%.*s", (int)(ne - skipSpH(q + 4, b)), skipSpH(q + 4, b));
            c++;
            for (;;) {
                c = skipSpH(c, b);
                if (c >= b || *c == '}') break;
                const char *fe = c;
                while (fe < b && wordCh(*fe)) fe++;
                const char *colon = skipSpH(fe, b);
                if (fe == c || colon >= b || *colon != ':' || r->nf >= 8) break;
                const char *ts = skipSpH(colon + 1, b), *te = ts;
                while (te < b && *te != ';' && *te != '}') te++;
                const char *tx = ts, *ty = te;
                trim(&tx, &ty);
                snprintf(r->f[r->nf], sizeof(r->f[0]), "%.*s", (int)(fe - c), c);
                snprintf(r->ft[r->nf], sizeof(r->ft[0]), "%.*s", (int)(ty - tx), tx);
                r->nf++;
                c = te < b && *te == ';' ? te + 1 : te;
            }
            if (r->nf && !findRec(r->name)) g_nrec++;
            continue;
        }
        if (startsWord(q, b, "let")) {
            const char *c = skipSpH(q + 3, b), *ne = c;
            while (ne < b && wordCh(*ne)) ne++;
            const char *colon = skipSpH(ne, b);
            if (ne == c || colon >= b || *colon != ':') continue;
            const char *ts = skipSpH(colon + 1, b), *te = ts;
            int dd = 0;
            for (; te < b; te++) {
                if (*te == '[' || *te == '(') dd++;
                else if (*te == ']' || *te == ')') dd--;
                else if (!dd && *te == '=') break;
            }
            const char *tx = ts, *ty = te;
            trim(&tx, &ty);
            char t[64];
            snprintf(t, sizeof(t), "%.*s", (int)(ty - tx), tx);
            char nm[40];
            snprintf(nm, sizeof(nm), "%.*s", (int)(ne - c), c);
            bindTop(nm, t);
            continue;
        }
        if (startsWord(q, b, "fn")) {
            const char *c = skipSpH(q + 2, b), *ne = c;
            while (ne < b && wordCh(*ne)) ne++;
            const char *ar = NULL;
            for (const char *x = ne; x + 1 < b; x++)
                if (x[0] == '-' && x[1] == '>') {
                    ar = x + 2;
                    break;
                }
            if (!ar || ne == c) continue;
            const char *ts = skipSpH(ar, b), *te = ts;
            while (te < b && *te != '{') te++;
            const char *tx = ts, *ty = te;
            trim(&tx, &ty);
            char t[64];
            snprintf(t, sizeof(t), "%.*s", (int)(ty - tx), tx);
            HName *n = addName(c, (size_t)(ne - c), t, NULL);
            if (n) n->kind = 1;
        }
    }
}

/* ---- the forms of the other lines ---- */

enum {
    HF_IMPORT = 1, HF_COMMENT = 2, HF_MAIN = 4, HF_FN = 8, HF_LET = 16, HF_PUT = 32, HF_COMP = 64, HF_MAP = 128,
    HF_LOOP = 256, HF_BEST = 512, HF_READ = 1024, HF_SPLIT = 2048, HF_WHEN = 4096, HF_OTHER = 8192
};

static bool commentLine(int l) {
    const char *ls = lineAt(g_src, l);
    if (!ls) return false;
    const char *a = ls, *b = lineEnd(ls);
    trim(&a, &b);
    return startsWith(a, b, "--") && (b - a == 2 || !symCh(a[2]) || a[2] == '-');
}

static bool splitCall(const char *a, const char *b) {
    for (const char *q = a; q + 5 <= b; q++) {
        const char *le = litEnd(q, a, b);
        if (le) {
            q = le;
            continue;
        }
        if ((q == a || !wordCh(q[-1])) && !strncasecmp(q, "split", 5)) {
            const char *e = q;
            while (e < b && wordCh(*e)) e++;
            e = skipSpH(e, b);
            if (e < b && (*e == '\'' || *e == '"')) return true;
        }
    }
    return false;
}

static unsigned stmtForms(int s) {
    const char *a, *b;
    int last;
    char buf[4000];
    if (!lineCode(s, &a, &b) || !joinStmt(s, buf, sizeof(buf), &last)) return 0;
    if (aetherEnded(last)) return 0;
    const char *ja = buf, *jb = buf + strlen(buf);
    if (importLine(a, b)) return HF_IMPORT;
    if (startsWord(a, b, "main")) return HF_MAIN;
    const char *ne, *ta;
    if (g_ind[s] == 0 && (sigName(a, b, &ne, &ta) || eqStmt(s, &ne)))
        return HF_FN | (isSplitName(a, ne) ? HF_SPLIT : 0);
    unsigned f = 0;
    if (startsWord(ja, jb, "let")) f |= HF_LET;
    if (hasWord(ja, jb, "putStrLn") || hasWord(ja, jb, "putStr") || hasWord(ja, jb, "print") ||
        hasWord(ja, jb, "printf"))
        f |= HF_PUT;
    if (hasText(ja, jb, "|") && hasText(ja, jb, "<-")) f |= HF_COMP;
    if (hasText(ja, jb, "fromListWith") || hasText(ja, jb, "insertWith") || hasWord(ja, jb, "foldl'") ||
        hasWord(ja, jb, "foldr"))
        f |= HF_MAP;
    if (hasWord(ja, jb, "mapM_") || hasWord(ja, jb, "forM_")) f |= HF_LOOP;
    if (hasWord(ja, jb, "maximumBy") || hasWord(ja, jb, "minimumBy")) f |= HF_BEST;
    if (hasWord(ja, jb, "readMaybe")) f |= HF_READ;
    if (splitCall(ja, jb)) f |= HF_SPLIT;
    if (hasWord(ja, jb, "when") || hasWord(ja, jb, "unless")) f |= HF_WHEN;
    return f ? f : HF_OTHER;
}

static int formItems(unsigned forms, const char **items) {
    int n = 0;
    if (forms & HF_IMPORT)
        items[n++] = "`import` and `module` lines go: maps, `split`, `try_parse_int` and `format_float` are built in";
    if (forms & HF_COMMENT) items[n++] = "a comment starts with `//`";
    if (forms & HF_MAIN)
        items[n++] = "`main :: IO ()` and `main = do` go, and the lines of the `do` block are the program";
    if (forms & HF_FN) items[n++] = "a function is `fn f(x: T) -> U { ret e; }`, with the types of its `::` line";
    if (forms & HF_LET) items[n++] = "`let x = e` is `let x: T = e;`, with its type";
    if (forms & HF_PUT)
        items[n++] = "`putStrLn $ a ++ show n` is `fx { println(a, n); }`, and `printf \"%s: %.2f\\n\" a x` is "
                     "`fx { println(a, \": \", format_float(x, 2)); }`";
    if (forms & HF_COMP)
        items[n++] = "a list comprehension is a loop that adds to a list (`xs = xs + [x];`), with `continue;` for "
                     "each test that fails, and its tuple a record (`type T { a: Text; n: Int; }`)";
    if (forms & HF_READ)
        items[n++] = "`Just n <- [readMaybe s :: Maybe Int]` is `let (n, nOk) = try_parse_int(s);` with `if !nOk { "
                     "continue; }`";
    if (forms & HF_SPLIT) items[n++] = "`splitOn ',' s` is `split(s, \",\")`";
    if (forms & HF_MAP)
        items[n++] = "`Map.fromListWith (+)` and `Map.insertWith (+)` are a loop that adds with `m[k] = get(m, k, 0) "
                     "+ v;`";
    if (forms & HF_LOOP)
        items[n++] = "`mapM_` and `forM_` are `loop x in xs { ... }`, and `Map.toList m` is `sorted(keys(m))` with "
                     "`m[k]`";
    if (forms & HF_BEST)
        items[n++] = "`maximumBy (comparing f) xs` is a loop that keeps the largest, the last of equals "
                     "(`minimumBy`: the smallest, the first)";
    if (forms & HF_WHEN) items[n++] = "`when c $ s` is `if c { s }`";
    return n;
}

static void restNote(int skipFrom, int skipTo, char *note, size_t n) {
    unsigned forms = 0;
    int count = 0, first = 0, last = 0;
    note[0] = '\0';
    unsigned cache = 0;
    int cacheS = 0;
    for (int l = 1; l <= g_nl; l++) {
        if (l >= skipFrom && l <= skipTo) continue;
        unsigned f = 0;
        if (commentLine(l)) {
            f = HF_COMMENT;
        } else if (g_start[l]) {
            if (g_start[l] != cacheS) {
                cacheS = g_start[l];
                cache = stmtForms(cacheS);
            }
            f = cache;
        }
        if (!f) continue;
        forms |= f;
        count++;
        if (!first) first = l;
        last = l;
    }
    if (count < 3) return;
    const char *items[24];
    int ni = formItems(forms, items);
    HBuf nb;
    char *out = note;
    binit(&nb, out, n);
    bfmt(&nb, " %d more lines, %d to %d, are still Haskell, and the build tells them one at a time: in Aether, ",
         count, first, last);
    for (int i = 0; i < ni; i++) {
        size_t before = nb.u;
        bfmt(&nb, "%s%s", i ? "; " : "", items[i]);
        if (!nb.ok || nb.u > 1600) {
            nb.ok = true;
            nb.u = before;
            out[nb.u] = '\0';
            bput(&nb, "; the rest line by line");
            break;
        }
    }
    bput(&nb, ".");
    if (!nb.ok) note[0] = '\0';
}

static const char *withRest(char *hint, size_t hn, int skipFrom, int skipTo) {
    char note[1900];
    unsigned long sum = srcSum(g_src);
    note[0] = '\0';
    if (g_noteSum != sum) restNote(skipFrom, skipTo, note, sizeof(note));
    if (note[0]) g_noteSum = sum;
    size_t l = strlen(hint);
    if (note[0] && l + strlen(note) + 1 < hn) snprintf(hint + l, hn - l, "%s", note);
    return hint;
}

static const char *told(int from, int to, const char *out) {
    if (to > from) snprintf(g_hint, sizeof(g_hint), "this is Haskell: in Aether lines %d to %d are `%s`.", from, to, out);
    else snprintf(g_hint, sizeof(g_hint), "this is Haskell: in Aether the line is `%s`.", out);
    return withRest(g_hint, sizeof(g_hint), from, to);
}

static const char *leaveOut(int from, int to, const char *why, const char *after) {
    if (to > from)
        snprintf(g_hint, sizeof(g_hint), "this is Haskell: %s, so leave out lines %d to %d%s.", why, from, to, after);
    else
        snprintf(g_hint, sizeof(g_hint), "this is Haskell: %s, so leave out the line%s.", why, after);
    return withRest(g_hint, sizeof(g_hint), from, to);
}

/* ---- is it Haskell ---- */

static bool looksLikeHaskell(const char *src) {
    int marks = 0;
    bool strong = false;
    int n = lineCount(src);
    for (int l = 1; l <= n; l++) {
        const char *ls = lineAt(src, l);
        if (!ls) break;
        const char *a = ls, *b = codeEnd(ls, lineEnd(ls));
        bool top = *ls != ' ' && *ls != '\t';
        trim(&a, &b);
        if (a >= b || startsWith(a, b, "//")) continue;
        if (startsWord(a, b, "import") &&
            (hasWord(a, b, "qualified") || hasText(a, b, " Data.") || hasText(a, b, " Text.") ||
             hasText(a, b, " Control.") || hasText(a, b, " System."))) {
            marks++;
            strong = true;
        }
        if (hasText(a, b, ":: IO") || (endsWord(a, b, "do") && hasText(a, b, "= do"))) {
            marks++;
            strong = true;
        }
        if (hasWord(a, b, "putStrLn")) {
            marks++;
            strong = true;
        }
        static const char *const w[] = {"mapM_", "forM_", "readMaybe", "Map.fromListWith", "Map.insertWith", "foldl'",
                                  "maximumBy", "minimumBy", "Map.toList", "M.toList", NULL};
        for (int i = 0; w[i]; i++)
            if (hasWord(a, b, w[i])) marks++;
        if (hasText(a, b, "++ show")) marks++;
        const char *ne, *ta;
        if (top && sigName(a, b, &ne, &ta)) marks++;
        if (startsWith(a, b, "printf \"")) marks++;
    }
    return strong ? marks >= 1 : marks >= 3;
}

/* ---- a line ---- */

static const char *hsHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line <= 0 || !looksLikeHaskell(src)) return NULL;
    g_src = src;
    if (!buildIndex() || line > g_nl) return NULL;
    char out[3000];
    HBuf o;
    binit(&o, out, sizeof(out));
    /* `-- a comment` */
    if (commentLine(line)) {
        const char *ls = lineAt(src, line), *x = ls, *y = lineEnd(ls);
        trim(&x, &y);
        while (x < y && *x == '-') x++;
        x = skipSpH(x, y);
        bfmt(&o, "// %.*s", (int)(y - x), x);
        return o.ok ? told(line, line, out) : NULL;
    }
    int s = g_start[line];
    if (!s) return NULL;
    const char *a, *b;
    lineCode(s, &a, &b);
    /* imports: the run of them */
    if (importLine(a, b)) {
        int from = s, to = s;
        for (int l = s - 1; l >= 1; l--) {
            const char *x, *y;
            lineCode(l, &x, &y);
            if (x >= y || commentLine(l)) continue;
            if (!importLine(x, y)) break;
            from = l;
        }
        for (int l = s + 1; l <= g_nl; l++) {
            const char *x, *y;
            lineCode(l, &x, &y);
            if (x >= y || commentLine(l)) continue;
            if (!importLine(x, y)) break;
            to = l;
        }
        bool mod = false;
        for (int l = from; l <= to; l++) {
            const char *x, *y;
            lineCode(l, &x, &y);
            if (startsWord(x, y, "module")) mod = true;
        }
        return leaveOut(from, to,
                        mod ? "Aether needs no `module` line and no imports (maps, `split`, `try_parse_int` and "
                              "`format_float` are built in)"
                            : "Aether needs no imports (maps, `split`, `try_parse_int` and `format_float` are built in)",
                        "");
    }
    /* `main :: IO ()` and `main = do` */
    if (startsWord(a, b, "main") && g_ind[s] == 0) {
        const char *c = skipSpH(a + 4, b);
        int from = s, to = s;
        if (startsWith(c, b, "::")) {
            for (int l = s + 1; l <= g_nl; l++)
                if (g_start[l] == l) {
                    const char *x, *y;
                    lineCode(l, &x, &y);
                    if (startsWord(x, y, "main") && endsWord(x, y, "do")) to = l;
                    break;
                }
        } else if (endsWord(a, b, "do")) {
            for (int l = s - 1; l >= 1; l--)
                if (g_start[l] == l) {
                    const char *x, *y;
                    lineCode(l, &x, &y);
                    if (startsWord(x, y, "main") && startsWith(skipSpH(x + 4, y), y, "::")) from = l;
                    break;
                }
        } else {
            return NULL;
        }
        return leaveOut(from, to, "Aether runs a program's lines from the top",
                        to > from ? ", `main :: IO ()` and `main = do`, and keep the lines of the `do` block"
                                  : ", and keep the lines of the `do` block");
    }
    /* a function at the top level */
    const char *ne, *ta;
    if (g_ind[s] == 0 && (sigName(a, b, &ne, &ta) || eqStmt(s, &ne)) && !startsWord(a, b, "let")) {
        int from, to, sl;
        char name[40];
        if (!fnSpan(s, &from, &to, name, sizeof(name), &sl)) return NULL;
        char ts[8][64];
        int nt = 0;
        if (sl) {
            const char *x, *y, *xe, *xt;
            lineCode(sl, &x, &y);
            if (sigName(x, y, &xe, &xt)) nt = sigTypes(xt, y, ts);
        }
        if (splitHelper(name, name + strlen(name), ts, nt)) {
            char after[200];
            snprintf(after, sizeof(after), ", and `%s ',' s` is `split(s, \",\")`", name);
            return leaveOut(from, to, "Aether's `split(s, \",\")` is built in", after);
        }
        g_nnm = 0;
        g_nrec = 0;
        for (int l = 1; l < from; l++)
            if (g_start[l] == l) {
                const char *x, *y;
                lineCode(l, &x, &y);
                if (g_ind[l] == 0 && sigName(x, y, &ne, &ta)) learnFn(l);
            }
        if (!fnText(from, to, sl, name, &o) || !o.ok) return NULL;
        return told(from, to, out);
    }
    if (startsWord(a, b, "where")) return NULL;
    /* a statement of the `do` block */
    /* the names and records of the lines above */
    g_nnm = 0;
    g_nrec = 0;
    for (int l = 1; l < s; l++) {
        if (g_start[l] != l) continue;
        const char *x, *y;
        lineCode(l, &x, &y);
        int last;
        if (!joinStmt(l, g_join, sizeof(g_join), &last)) continue;
        const char *ja = g_join, *jb = g_join + strlen(g_join);
        if (aetherEnded(last) || startsWith(ja, jb, "//")) {
            learnAether(ja, jb);
            continue;
        }
        if (importLine(x, y) || startsWord(x, y, "main")) continue;
        if (g_ind[l] == 0 && (sigName(x, y, &ne, &ta) || eqStmt(l, &ne))) {
            if (sigName(x, y, &ne, &ta)) learnFn(l);
            continue;
        }
        if (!lex(ja, jb)) continue;
        g_nnd = 0;
        int st = pStmt();
        if (st < 0 || g_tk[g_pos].t != HS_T_END) continue;
        char scratch[3000];
        HBuf sb;
        binit(&sb, scratch, sizeof(scratch));
        g_sa = ja;
        g_sb = jb;
        int save = g_nnm, saveRec = g_nrec;
        if (!emitStmt(st, &sb)) {
            g_nnm = save;
            g_nrec = saveRec;
        }
    }
    int last;
    if (!joinStmt(s, g_join, sizeof(g_join), &last) || aetherEnded(last)) return NULL;
    const char *ja = g_join, *jb = g_join + strlen(g_join);
    if (!lex(ja, jb)) return NULL;
    g_nnd = 0;
    g_sa = ja;
    g_sb = jb;
    int st = pStmt();
    if (st < 0 || g_tk[g_pos].t != HS_T_END) return NULL;
    if (!emitStmt(st, &o) || !o.ok) return NULL;
    /* the last space */
    if (o.u && out[o.u - 1] == ' ') out[--o.u] = '\0';
    return told(s, last, out);
}

const char *aetherHaskellLineHint(int line) {
    hintLinesReset();
    const char *src = aetherGetLastSource();
    unsigned long sum = src ? srcSum(src) : 0;
    /* a second error on the line: its own hint, not the same words again */
    if (sum && sum == g_lastSum && line == g_lastLine) return NULL;
    g_depth = 0;
    const char *h = hsHint(line);
    g_src = NULL;
    g_sa = g_sb = NULL;
    if (h && !aetherStderrMuted()) {
        g_lastSum = sum;
        g_lastLine = line;
    }
    return h;
}
