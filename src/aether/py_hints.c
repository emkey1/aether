/* Python lines in Aether's words.
 *
 * A hurried model with Python habits writes `def main():` with blocks by
 * indentation and `:`, `sales = [...]` with no type, dicts filled with
 * `totals.get(region, 0.0) + qty * price`, `parts = line.split(",")`,
 * `skipped += 1`, `try:` / `except ValueError:` around `int(...)`, a tuple
 * assignment, `for region in sorted(totals):`, `max(totals, key=lambda r:
 * ...)` for the ties, f-strings with `:.2f`, and `if __name__ ==
 * "__main__": main()` (a model tester's Python series, round 977,
 * 2026-12-08). Each was told in general words or not at all: `def` was
 * "this one is `fn main() -> Void { ... }`", a `for` line "a loop body is
 * written in braces", and nothing said where a block's `}` goes. When the
 * program is plainly Python, an error on a Python line is told the line as
 * Aether writes it: a short block whole on one line, a longer one's head
 * with the line its `}` goes after, a `try` around a parse as
 * `try_parse_int`, a dict as a `Map[Text, T]` read with `get(m, k, d)`,
 * `print(f"...")` as `println` in an `fx` block.
 *
 * aetherPyLineHint(line) gives that hint, or NULL when the program is not
 * Python or the line is not one this file knows. */

#include "aether/py_hints.h"
#include "aether/nim_hints.h"
#include "aether/js_hints.h"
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
} PBuf;

static void binit(PBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = n > 0;
    if (n) s[0] = '\0';
}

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

/* past a '...' or "..." literal starting at c (not past b) */
static const char *skipLit(const char *c, const char *b) {
    char q = *c++;
    while (c < b && *c != q) {
        if (*c == '\\' && c + 1 < b) c++;
        c++;
    }
    return c < b ? c + 1 : b;
}

/* a string literal's start: a quote, or f/r/b prefixes right before one */
static int litPrefix(const char *c, const char *b) {
    int k = 0;
    while (c + k < b && k < 2 && strchr("fFrRbBuU", c[k])) k++;
    if (c + k < b && (c[k] == '"' || c[k] == '\'')) return k;
    return -1;
}

/* a line already in Aether's words: `...;`, a block's `... {`, `}`, or
 * `fx { ...; }`, not Python's `totals = {}` */
static bool aetherLine(const char *a, const char *b) {
    if (b <= a) return false;
    if (b[-1] == ';' || *a == '}') return true;
    if (b[-1] == '{') return b - a >= 2 && b[-2] == ' ' && !hasText(a, b, " = {");
    if (b[-1] == '}') {
        for (const char *c = a; c < b; c++) {
            if (*c == '"' || *c == '\'') {
                c = skipLit(c, b) - 1;
                continue;
            }
            if (*c == ';') return true;
        }
    }
    return false;
}

/* ---- lines and units ---- */

#define PMAXL 1500
static PSCAL_THREAD_LOCAL const char *g_src;
static PSCAL_THREAD_LOCAL int g_nl;
static PSCAL_THREAD_LOCAL short g_us[PMAXL + 2];  /* the first line of a line's unit, 0 when blank */
static PSCAL_THREAD_LOCAL short g_ue[PMAXL + 2];  /* a unit's last line, at its first */
static PSCAL_THREAD_LOCAL short g_ind[PMAXL + 2]; /* a unit's indentation, at its first */
static PSCAL_THREAD_LOCAL short g_fnOf[PMAXL + 2]; /* the `def`/`fn` line a unit is in, 0 at the top */
static PSCAL_THREAD_LOCAL char g_hint[2600];
static PSCAL_THREAD_LOCAL unsigned long g_lastSum;
static PSCAL_THREAD_LOCAL int g_lastLine;

static const char *lineAt(int l) { return hintLineAt(g_src, l); }

static const char *lineEndOf(const char *ls) {
    const char *e = strchr(ls, '\n');
    return e ? e : ls + strlen(ls);
}

/* the end of a line's code: before a `#` note, or an Aether `// note`
 * (Python's `//` divides, and never starts a line or follows a `;`) */
static const char *codeEnd(const char *a, const char *b) {
    for (const char *c = a; c < b; c++) {
        if (c[0] == '/' && c + 1 < b && c[1] == '/') {
            const char *q = c;
            while (q > a && (q[-1] == ' ' || q[-1] == '\t')) q--;
            if (q == a || q[-1] == ';' || q[-1] == '{' || q[-1] == '}') return c;
        }
        int k = (c == a || !wordCh(c[-1])) ? litPrefix(c, b) : -1;
        if (*c == '"' || *c == '\'' || k > 0) {
            if (k > 0) c += k;
            c = skipLit(c, b) - 1;
            continue;
        }
        if (*c == '#') return c;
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

/* a unit's code, from its first line's start to its last line's end */
static void unitCode(int s, const char **a, const char **b) {
    const char *x, *y;
    lineCode(s, a, b);
    if (g_ue[s] > s) {
        lineCode(g_ue[s], &x, &y);
        if (y > *a) *b = y;
    }
}

static int indentOf(int l) {
    const char *ls = lineAt(l);
    int n = 0;
    for (const char *c = ls; c && (*c == ' ' || *c == '\t'); c++) n += *c == '\t' ? 4 : 1;
    return n;
}

static unsigned long srcSum(const char *src) {
    unsigned long h = 5381;
    for (const char *c = src; *c; c++) h = h * 33 + (unsigned char)*c;
    return h;
}

/* `loop r in sorted_by(rows, "item") { let n: Text = r.item;`: an Aether
 * block's head mended with its first statement on the line (the records
 * sort's hint gives it so, a model tester's Python series walked ahead): its
 * `{` opens a block, not a bracket, as a head's `{` at the line's end does */
static bool inlineHead(const char *a, const char *b) {
    if (b - a < 8 || b[-1] != ';') return false;
    if (!startsWord(a, b, "loop") && !startsWord(a, b, "if") && !startsWord(a, b, "while") &&
        !startsWord(a, b, "fx") && !(startsWord(a, b, "let") && hasText(a, b, " loop ")))
        return false;
    int d = 0;
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            c = skipLit(c, b) - 1;
            continue;
        }
        if (*c == '{') d++;
        else if (*c == '}') d--;
    }
    return d == 1;
}

static bool buildUnits(void) {
    int n = 1;
    for (const char *c = g_src; *c; c++)
        if (*c == '\n') n++;
    g_nl = n;
    if (g_nl > PMAXL) return false;
    for (int l = 0; l <= g_nl + 1; l++) g_us[l] = g_ue[l] = g_ind[l] = g_fnOf[l] = 0;
    int depth = 0, cur = 0;
    for (int l = 1; l <= g_nl; l++) {
        const char *a, *b;
        lineCode(l, &a, &b);
        if (!cur) {
            if (a >= b) continue;
            cur = l;
            g_ind[cur] = (short)indentOf(l);
        }
        g_us[l] = (short)cur;
        /* an Aether block's `{` at the end of a line already mended, `fn
         * main() -> Void {` or `loop line in sales {`, opens no bracket */
        bool aeOpen = cur == l && b - a >= 2 && b[-1] == '{' && b[-2] == ' ' &&
                      (startsWord(a, b, "fn") || startsWord(a, b, "loop") || startsWord(a, b, "if") ||
                       startsWord(a, b, "else") || startsWord(a, b, "fx") || startsWord(a, b, "type") ||
                       startsWord(a, b, "for") || startsWord(a, b, "while") || startsWith(a, b, "}"));
        for (const char *c = a; c < b; c++) {
            if (aeOpen && c == b - 1) break;
            int k = (c == a || !wordCh(c[-1])) ? litPrefix(c, b) : -1;
            if (*c == '"' || *c == '\'' || k > 0) {
                if (k > 0) c += k;
                c = skipLit(c, b) - 1;
                continue;
            }
            if (*c == '(' || *c == '[' || *c == '{') depth++;
            else if ((*c == ')' || *c == ']' || *c == '}') && depth > 0) depth--;
        }
        bool more = b > a && b[-1] == '\\';
        if (cur == l && depth == 1 && inlineHead(a, b)) depth = 0;
        if (depth == 0 && !more) {
            g_ue[cur] = (short)l;
            cur = 0;
        }
    }
    if (cur) g_ue[cur] = (short)g_nl;
    return true;
}

static int nextUnit(int s) {
    for (int l = g_ue[s] + 1; l <= g_nl; l++)
        if (g_us[l] == l) return l;
    return 0;
}

/* a unit's code ends in `:`, a Python block's head */
static bool isOpener(int s) {
    const char *a, *b;
    lineCode(g_ue[s], &a, &b);
    return b > a && b[-1] == ':';
}

/* the last line of the block a head at unit s opens (by indentation) */
static int blockEnd(int s) {
    int last = g_ue[s];
    for (int u = nextUnit(s); u; u = nextUnit(u)) {
        if (g_ind[u] <= g_ind[s]) break;
        last = g_ue[u];
    }
    return last;
}

static void markFunctions(void) {
    short stInd[64], stLine[64];
    bool stFn[64];
    int sp = 0;
    for (int s = 1; s <= g_nl; s++) {
        if (g_us[s] != s) continue;
        while (sp > 0 && stInd[sp - 1] >= g_ind[s]) sp--;
        int fn = 0;
        for (int i = sp - 1; i >= 0; i--)
            if (stFn[i]) {
                fn = stLine[i];
                break;
            }
        g_fnOf[s] = (short)fn;
        const char *a, *b;
        lineCode(s, &a, &b);
        const char *ea, *eb;
        lineCode(g_ue[s], &ea, &eb);
        bool opens = eb > ea && (eb[-1] == ':' || eb[-1] == '{');
        if (opens && sp < 64) {
            stInd[sp] = g_ind[s];
            stLine[sp] = (short)s;
            stFn[sp] = startsWord(a, b, "def") || startsWord(a, b, "fn");
            sp++;
        }
    }
}

/* ---- tokens ---- */

enum { P_ID = 1, P_NUM, P_STR, P_OP, P_END };
typedef struct {
    const char *s;
    int n, k, line;
    bool fstr;
} PTok;

#define PMAXT 1600
static PSCAL_THREAD_LOCAL PTok g_tk[PMAXT + 1];
static PSCAL_THREAD_LOCAL int g_ntk, g_pos;

static bool lexSpan(const char *a, const char *b, int line) {
    static const char *ops3[] = {"**=", "//=", NULL};
    static const char *ops2[] = {"==", "!=", "<=", ">=", "//", "**", "+=", "-=", "*=", "/=", "%=", "->", "..",
                                 "&&", "||", NULL};
    for (const char *c = a; c < b;) {
        if (*c == ' ' || *c == '\t' || *c == '\\') {
            c++;
            continue;
        }
        if (g_ntk >= PMAXT) return false;
        PTok *t = &g_tk[g_ntk];
        t->line = line;
        t->fstr = false;
        int k = (c == a || !wordCh(c[-1])) ? litPrefix(c, b) : -1;
        if (k >= 0) {
            bool f = false;
            for (int i = 0; i < k; i++)
                if (c[i] == 'f' || c[i] == 'F') f = true;
            const char *q = c + k;
            if (q + 2 < b && q[1] == q[0] && q[2] == q[0]) return false; /* a triple quote */
            const char *e = skipLit(q, b);
            if (e[-1] != *q || e - 1 == q) return false;
            t->s = c;
            t->n = (int)(e - c);
            t->k = P_STR;
            t->fstr = f;
            g_ntk++;
            c = e;
            continue;
        }
        if (isdigit((unsigned char)*c) || (*c == '.' && c + 1 < b && isdigit((unsigned char)c[1]))) {
            const char *e = c;
            while (e < b && (isalnum((unsigned char)*e) || (*e == '.' && !(e + 1 < b && e[1] == '.')) || *e == '_'))
                e++;
            t->s = c;
            t->n = (int)(e - c);
            t->k = P_NUM;
            g_ntk++;
            c = e;
            continue;
        }
        if (wordCh(*c)) {
            const char *e = c;
            while (e < b && wordCh(*e)) e++;
            t->s = c;
            t->n = (int)(e - c);
            t->k = P_ID;
            g_ntk++;
            c = e;
            continue;
        }
        int n = 1;
        for (int i = 0; ops3[i]; i++)
            if (b - c >= 3 && !strncmp(c, ops3[i], 3)) n = 3;
        if (n == 1)
            for (int i = 0; ops2[i]; i++)
                if (b - c >= 2 && !strncmp(c, ops2[i], 2)) n = 2;
        t->s = c;
        t->n = n;
        t->k = P_OP;
        g_ntk++;
        c += n;
    }
    return true;
}

static bool lexLines(int from, int to) {
    g_ntk = 0;
    g_pos = 0;
    for (int l = from; l <= to; l++) {
        const char *a, *b;
        lineCode(l, &a, &b);
        if (!lexSpan(a, b, l)) return false;
    }
    g_tk[g_ntk].k = P_END;
    g_tk[g_ntk].s = "";
    g_tk[g_ntk].n = 0;
    return true;
}

/* lexes a span of text of its own (an f-string's `{...}`) */
static bool lexText(const char *a, const char *b) {
    g_ntk = 0;
    g_pos = 0;
    if (!lexSpan(a, b, 0)) return false;
    g_tk[g_ntk].k = P_END;
    g_tk[g_ntk].s = "";
    g_tk[g_ntk].n = 0;
    return true;
}

static bool tIs(int i, const char *w) {
    if (i >= g_ntk) return false;
    return (int)strlen(w) == g_tk[i].n && strncmp(g_tk[i].s, w, (size_t)g_tk[i].n) == 0;
}

static bool at(const char *w) { return tIs(g_pos, w); }
static bool eat(const char *w) {
    if (!at(w)) return false;
    g_pos++;
    return true;
}
static bool atK(int k) { return g_pos < g_ntk ? g_tk[g_pos].k == k : k == P_END; }
static bool atEnd(void) { return g_pos >= g_ntk; }

static void tokText(int i, char *out, size_t n) {
    if (i >= g_ntk) {
        out[0] = '\0';
        return;
    }
    snprintf(out, n, "%.*s", g_tk[i].n, g_tk[i].s);
}

/* the token after the bracket that closes the one at i */
static int closeOf(int i) {
    int d = 0;
    for (int j = i; j < g_ntk; j++) {
        if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
        else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) {
            if (--d == 0) return j;
        }
    }
    return -1;
}

/* ---- types and names ---- */

enum { Y_UNK, Y_INT, Y_REAL, Y_TEXT, Y_BOOL, Y_LIST, Y_MAP, Y_NONE };
typedef struct {
    int k, e; /* e: a list's element, a map's value */
    int ee;   /* a map's value that is a list, `Map[Text, Int[]]`: its element */
} PT;

static PT mk(int k) {
    PT t = {k, Y_UNK, Y_UNK};
    return t;
}

static PT mk2(int k, int e) {
    PT t = {k, e, Y_UNK};
    return t;
}

/* the type of a map's value: `by_subject[subj]` of a `Map[Text, Int[]]` is an
 * `Int[]` (a model tester's Python series, round 1231's program walked ahead:
 * `for subj in sorted(by_subject):` had only the generic brace hint) */
static PT valT(PT m) {
    return m.e == Y_LIST ? mk2(Y_LIST, m.ee) : mk(m.e);
}

static const char *scalarName(int k) {
    switch (k) {
        case Y_INT: return "Int";
        case Y_REAL: return "Real";
        case Y_TEXT: return "Text";
        case Y_BOOL: return "Bool";
        default: return NULL;
    }
}

static const char *typeName(PT t, char *buf, size_t n) {
    if (t.k == Y_MAP && t.e == Y_LIST && scalarName(t.ee)) {
        snprintf(buf, n, "Map[Text, %s[]]", scalarName(t.ee));
        return buf;
    }
    if (t.k == Y_LIST || t.k == Y_MAP) {
        const char *e = scalarName(t.e);
        if (!e) return NULL;
        if (t.k == Y_LIST) snprintf(buf, n, "%s[]", e);
        else snprintf(buf, n, "Map[Text, %s]", e);
        return buf;
    }
    return scalarName(t.k);
}

static PT aetherType(const char *a, const char *b) {
    trim(&a, &b);
    if (startsWith(a, b, "Map[Text,")) {
        PT v = aetherType(a + 9, b - 1);
        if (v.k == Y_LIST && v.e >= Y_INT && v.e <= Y_BOOL) {
            PT m = mk2(Y_MAP, Y_LIST);
            m.ee = v.e;
            return m;
        }
        return v.k >= Y_INT && v.k <= Y_BOOL ? mk2(Y_MAP, v.k) : mk(Y_UNK);
    }
    if (b - a > 2 && b[-1] == ']' && b[-2] == '[') {
        PT e = aetherType(a, b - 2);
        return e.k >= Y_INT && e.k <= Y_BOOL ? mk2(Y_LIST, e.k) : mk(Y_UNK);
    }
    if (b - a == 3 && !strncmp(a, "Int", 3)) return mk(Y_INT);
    if (b - a == 4 && !strncmp(a, "Real", 4)) return mk(Y_REAL);
    if (b - a == 4 && !strncmp(a, "Text", 4)) return mk(Y_TEXT);
    if (b - a == 4 && !strncmp(a, "Bool", 4)) return mk(Y_BOOL);
    return mk(Y_UNK);
}

typedef struct {
    char name[40];
    PT t;
    int fn;   /* the `def`/`fn` line it belongs to, 0 at the top */
    int decl; /* the unit that declares it: its first assignment or its `let` */
} PVar;

static PSCAL_THREAD_LOCAL PVar g_var[256];
static PSCAL_THREAD_LOCAL int g_nvar;

typedef struct {
    char name[40];
    int line, np;
    char pn[8][32];
    PT pt[8];
    PT ret;
    bool aether, hasRet;
} PFn;

static PSCAL_THREAD_LOCAL PFn g_fns[32];
static PSCAL_THREAD_LOCAL int g_nfn;
static PSCAL_THREAD_LOCAL int g_curFn;  /* the function a statement is in */
static PSCAL_THREAD_LOCAL int g_curUnit; /* the unit being told */

static PVar *varFindIn(const char *s, int n, int fn) {
    PVar *top = NULL;
    for (int i = 0; i < g_nvar; i++) {
        if ((int)strlen(g_var[i].name) != n || strncmp(g_var[i].name, s, (size_t)n)) continue;
        if (g_var[i].fn == fn) return &g_var[i];
        if (g_var[i].fn == 0) top = &g_var[i];
    }
    return top;
}

static PVar *varFind(const char *s, int n) { return varFindIn(s, n, g_curFn); }

static PVar *varSet(const char *s, int n, PT t, int fn, int decl) {
    PVar *v = NULL;
    for (int i = 0; i < g_nvar; i++)
        if ((int)strlen(g_var[i].name) == n && !strncmp(g_var[i].name, s, (size_t)n) && g_var[i].fn == fn)
            v = &g_var[i];
    if (!v) {
        if (g_nvar == 256 || n >= 40) return NULL;
        v = &g_var[g_nvar++];
        snprintf(v->name, sizeof(v->name), "%.*s", n, s);
        v->fn = fn;
        v->decl = decl;
        v->t = t;
        return v;
    }
    if (decl && (!v->decl || decl < v->decl)) v->decl = decl;
    if (v->t.k == Y_UNK || ((v->t.k == Y_LIST || v->t.k == Y_MAP) && v->t.e == Y_UNK && t.k == v->t.k)) v->t = t;
    return v;
}

static PFn *fnFind(const char *s, int n) {
    for (int i = 0; i < g_nfn; i++)
        if ((int)strlen(g_fns[i].name) == n && !strncmp(g_fns[i].name, s, (size_t)n)) return &g_fns[i];
    return NULL;
}

static bool wordUsed(const char *w) {
    size_t wl = strlen(w);
    const char *end = g_src + strlen(g_src);
    for (const char *c = g_src; c + wl <= end; c++)
        if (!strncmp(c, w, wl) && (c == g_src || !wordCh(c[-1])) && !wordCh(c[wl])) return true;
    return false;
}

static bool freshName(const char *base, char *out, size_t n) {
    snprintf(out, n, "%s", base);
    for (int i = 2; wordUsed(out); i++) {
        if (i > 9) return false;
        snprintf(out, n, "%s%d", base, i);
    }
    return true;
}

/* ---- expressions ---- */

/* precedence of a written Aether expression, for parentheses */
enum { PR_TERN = 10, PR_OR = 30, PR_AND = 40, PR_NOT = 50, PR_CMP = 60, PR_ADD = 70, PR_MUL = 80, PR_UN = 90,
       PR_ATOM = 100 };

/* the test that fails a Python `all(p ...)`: `x >= 90` as `x < 90`, else `!(p)` */
static void negCmp(const char *x, int xp, char *out, size_t n) {
    static const char *ops[][2] = {{" >= ", " < "}, {" <= ", " > "}, {" == ", " != "},
                                   {" != ", " == "}, {" > ", " <= "}, {" < ", " >= "}};
    const char *hit = NULL;
    int which = -1, count = 0;
    if (xp == PR_CMP && !strchr(x, '"'))
        for (int i = 0; i < 6; i++)
            for (const char *c = strstr(x, ops[i][0]); c; c = strstr(c + 1, ops[i][0])) {
                hit = c;
                which = i;
                count++;
            }
    if (count == 1)
        snprintf(out, n, "%.*s%s%s", (int)(hit - x), x, ops[which][1], hit + strlen(ops[which][0]));
    else
        snprintf(out, n, "!(%s)", x);
}


static PSCAL_THREAD_LOCAL bool g_quiet; /* learning: types only */

static bool xE(char *out, size_t n, PT *t, int *pr);

static void paren(char *s, size_t n, int pr, int need) {
    if (pr >= need) return;
    char tmp[1400];
    snprintf(tmp, sizeof(tmp), "(%s)", s);
    snprintf(s, n, "%s", tmp);
}

/* a Python literal "..." or '...' as Aether's "..." */
static bool strLit(int i, char *out, size_t n) {
    const PTok *t = &g_tk[i];
    const char *c = t->s, *e = t->s + t->n;
    while (c < e && *c != '"' && *c != '\'') c++;
    if (c >= e) return false;
    char q = *c++;
    e--; /* the closing quote */
    PBuf o;
    binit(&o, out, n);
    bput(&o, "\"");
    for (; c < e; c++) {
        if (*c == '\\' && c + 1 < e) {
            if (c[1] == '\'' && q == '\'') bput(&o, "'");
            else bputn(&o, c, 2);
            c++;
        } else if (*c == '"' && q == '\'') bput(&o, "\\\"");
        else bputn(&o, c, 1);
    }
    bput(&o, "\"");
    return o.ok;
}

static bool isIntText(const char *s) {
    if (*s == '-') s++;
    if (!*s) return false;
    for (; *s; s++)
        if (!isdigit((unsigned char)*s)) return false;
    return true;
}

/* an Int value where a Real is wanted: `3` as `3.0`, `q` as `real(q)` */
static void toReal(char *s, size_t n, int *pr) {
    if (isIntText(s)) {
        char tmp[64];
        snprintf(tmp, sizeof(tmp), "%s.0", s);
        snprintf(s, n, "%s", tmp);
        return;
    }
    char tmp[1400];
    snprintf(tmp, sizeof(tmp), "real(%s)", s);
    snprintf(s, n, "%s", tmp);
    *pr = PR_ATOM;
}

static bool numeric(PT t) { return t.k == Y_INT || t.k == Y_REAL; }

static bool combine(const char *op, char *l, PT lt, int lp, char *r, PT rt, int rp, char *out, size_t n, PT *t,
                    int *pr) {
    char ls[1400], rs[1400];
    snprintf(ls, sizeof(ls), "%s", l);
    snprintf(rs, sizeof(rs), "%s", r);
    int need = (!strcmp(op, "+") || !strcmp(op, "-")) ? PR_ADD : PR_MUL;
    if (!strcmp(op, "+") && lt.k == Y_TEXT && rt.k == Y_TEXT) {
        *t = mk(Y_TEXT);
    } else if (!strcmp(op, "+") && lt.k == Y_LIST && rt.k == Y_LIST) {
        *t = lt.e != Y_UNK ? lt : rt;
    } else if (!strcmp(op, "*") && lt.k == Y_TEXT && rt.k == Y_INT) {
        snprintf(out, n, "repeat(%s, %s)", ls, rs);
        *t = mk(Y_TEXT);
        *pr = PR_ATOM;
        return true;
    } else if (numeric(lt) && numeric(rt)) {
        if (!strcmp(op, "//")) {
            if (lt.k != Y_INT || rt.k != Y_INT) return false;
            op = "div";
            *t = mk(Y_INT);
        } else if (!strcmp(op, "/")) {
            *t = mk(Y_REAL);
        } else if (!strcmp(op, "%")) {
            if (lt.k != Y_INT || rt.k != Y_INT) return false;
            *t = mk(Y_INT);
        } else if (lt.k == Y_REAL || rt.k == Y_REAL) {
            if (lt.k == Y_INT) toReal(ls, sizeof(ls), &lp);
            if (rt.k == Y_INT) toReal(rs, sizeof(rs), &rp);
            *t = mk(Y_REAL);
        } else {
            *t = mk(Y_INT);
        }
    } else {
        return false;
    }
    paren(ls, sizeof(ls), lp, need);
    paren(rs, sizeof(rs), rp, need + 1);
    snprintf(out, n, "%s %s %s", ls, op, rs);
    *pr = need;
    return strlen(out) < n - 1;
}

/* the type a map or list of the program holds, read from its uses:
 * `totals.get(region, 0.0)`, `totals[region] = ...`, `xs.append(x)` */
static PT containerUse(const char *name, int nl, int fn, PT start);

typedef struct {
    int a, b; /* the tokens of a positional argument, [a, b) */
} PArg;

/* the arguments of the call whose `(` is at g_pos: positional and keyword */
static int callArgs(PArg *pos, int maxPos, int *npos, char kw[][16], PArg *kwv, int maxKw, int *nkw) {
    int close = closeOf(g_pos);
    if (close < 0) return -1;
    int i = g_pos + 1;
    *npos = 0;
    *nkw = 0;
    while (i < close) {
        int d = 0, j = i;
        for (; j < close; j++) {
            if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
            else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
            else if (d == 0 && tIs(j, ",")) break;
        }
        if (j > i) {
            if (g_tk[i].k == P_ID && tIs(i + 1, "=") && !tIs(i + 1, "==")) {
                if (*nkw == maxKw) return -1;
                tokText(i, kw[*nkw], 16);
                kwv[*nkw].a = i + 2;
                kwv[*nkw].b = j;
                (*nkw)++;
            } else {
                if (*npos == maxPos) return -1;
                pos[*npos].a = i;
                pos[*npos].b = j;
                (*npos)++;
            }
        }
        i = j + 1;
    }
    return close;
}

/* translates tokens [a, b) as one expression */
static bool xRange(int a, int b, char *out, size_t n, PT *t, int *pr) {
    int saveN = g_ntk, saveP = g_pos;
    PTok saved = g_tk[b];
    g_tk[b].k = P_END;
    g_tk[b].n = 0;
    g_tk[b].s = "";
    g_ntk = b;
    g_pos = a;
    bool ok = xE(out, n, t, pr) && g_pos == b;
    g_tk[b] = saved;
    g_ntk = saveN;
    g_pos = saveP;
    return ok;
}

static bool xFString(int i, char *out, size_t n, PT *t, bool forPrint);

static bool xBuiltinCall(const char *name, char *out, size_t n, PT *t, int *pr) {
    PArg pos[8], kwv[4];
    char kw[4][16];
    int np, nk;
    int close = callArgs(pos, 8, &np, kw, kwv, 4, &nk);
    if (close < 0) return false;
    char a0[1400] = "", a1[1400] = "";
    PT t0 = mk(Y_UNK), t1 = mk(Y_UNK);
    int p0 = 0, p1 = 0;
    if (np >= 1 && !xRange(pos[0].a, pos[0].b, a0, sizeof(a0), &t0, &p0)) return false;
    if (np >= 2 && !xRange(pos[1].a, pos[1].b, a1, sizeof(a1), &t1, &p1)) return false;
    *pr = PR_ATOM;
    bool done = true;
    if (!strcmp(name, "len") && np == 1 && nk == 0) {
        snprintf(out, n, "length(%s)", a0);
        *t = mk(Y_INT);
    } else if (!strcmp(name, "int") && np == 1 && nk == 0) {
        if (t0.k == Y_TEXT) snprintf(out, n, "parse_int(%s)", a0);
        else if (t0.k == Y_REAL || t0.k == Y_BOOL) snprintf(out, n, "int(%s)", a0);
        else if (t0.k == Y_INT) snprintf(out, n, "%s", a0), *pr = p0;
        else return false;
        *t = mk(Y_INT);
    } else if (!strcmp(name, "float") && np == 1 && nk == 0) {
        if (t0.k == Y_TEXT) snprintf(out, n, "parse_float(%s)", a0);
        else if (t0.k == Y_INT) snprintf(out, n, "real(%s)", a0);
        else if (t0.k == Y_REAL) snprintf(out, n, "%s", a0), *pr = p0;
        else return false;
        *t = mk(Y_REAL);
    } else if (!strcmp(name, "str") && np == 1 && nk == 0) {
        if (t0.k == Y_INT) snprintf(out, n, "int_to_text(%s)", a0);
        else if (t0.k == Y_REAL) snprintf(out, n, "real_to_text(%s)", a0);
        else if (t0.k == Y_TEXT) snprintf(out, n, "%s", a0), *pr = p0;
        else return false;
        *t = mk(Y_TEXT);
    } else if (!strcmp(name, "abs") && np == 1 && numeric(t0)) {
        snprintf(out, n, "abs(%s)", a0);
        *t = t0;
    } else if ((!strcmp(name, "min") || !strcmp(name, "max")) && nk == 0) {
        if (np == 2 && numeric(t0) && numeric(t1)) {
            if (t0.k != t1.k) {
                if (t0.k == Y_INT) toReal(a0, sizeof(a0), &p0);
                else toReal(a1, sizeof(a1), &p1);
            }
            snprintf(out, n, "%s(%s, %s)", name, a0, a1);
            *t = mk(t0.k == Y_REAL || t1.k == Y_REAL ? Y_REAL : Y_INT);
        } else if (np == 1 && t0.k == Y_LIST && (t0.e == Y_INT || t0.e == Y_REAL)) {
            snprintf(out, n, "%s_of(%s)", name, a0);
            *t = mk(t0.e);
        } else {
            return false;
        }
    } else if (!strcmp(name, "sum") && np == 1 && nk == 0 && t0.k == Y_LIST && (t0.e == Y_INT || t0.e == Y_REAL)) {
        snprintf(out, n, "sum(%s)", a0);
        *t = mk(t0.e);
    } else if (!strcmp(name, "round") && nk == 0 && np >= 1 && numeric(t0)) {
        if (np == 1) {
            snprintf(out, n, "round(%s)", a0);
            *t = mk(Y_INT);
        } else {
            if (t0.k == Y_INT) toReal(a0, sizeof(a0), &p0);
            snprintf(out, n, "round_to(%s, %s)", a0, a1);
            *t = mk(Y_REAL);
        }
    } else if (!strcmp(name, "sorted") && np == 1 && nk == 0) {
        if (t0.k == Y_MAP) {
            snprintf(out, n, "sorted(keys(%s))", a0);
            *t = mk2(Y_LIST, Y_TEXT);
        } else if (t0.k == Y_LIST) {
            snprintf(out, n, "sorted(%s)", a0);
            *t = t0;
        } else {
            return false;
        }
    } else if (!strcmp(name, "list") && np == 1 && nk == 0 && t0.k == Y_MAP) {
        snprintf(out, n, "keys(%s)", a0);
        *t = mk2(Y_LIST, Y_TEXT);
    } else if (!strcmp(name, "length") && np == 1 && nk == 0) {
        snprintf(out, n, "length(%s)", a0);
        *t = mk(Y_INT);
    } else if (!strcmp(name, "keys") && np == 1 && nk == 0 && t0.k == Y_MAP) {
        snprintf(out, n, "keys(%s)", a0);
        *t = mk2(Y_LIST, Y_TEXT);
    } else if (!strcmp(name, "values") && np == 1 && nk == 0 && t0.k == Y_MAP && t0.e != Y_UNK) {
        snprintf(out, n, "values(%s)", a0);
        *t = mk2(Y_LIST, t0.e);
    } else if (!strcmp(name, "get") && np == 3 && nk == 0 && t0.k == Y_MAP) {
        char a2[1400];
        PT t2;
        int p2;
        if (!xRange(pos[2].a, pos[2].b, a2, sizeof(a2), &t2, &p2)) return false;
        snprintf(out, n, "get(%s, %s, %s)", a0, a1, a2);
        *t = mk(t0.e != Y_UNK ? t0.e : t2.k);
    } else if ((!strcmp(name, "trim") || !strcmp(name, "lower") || !strcmp(name, "upper")) && np == 1 &&
               t0.k == Y_TEXT) {
        snprintf(out, n, "%s(%s)", name, a0);
        *t = mk(Y_TEXT);
    } else if (!strcmp(name, "split") && np == 2 && t0.k == Y_TEXT) {
        snprintf(out, n, "split(%s, %s)", a0, a1);
        *t = mk2(Y_LIST, Y_TEXT);
    } else if ((!strcmp(name, "parse_int") || !strcmp(name, "parse_float")) && np == 1 && t0.k == Y_TEXT) {
        snprintf(out, n, "%s(%s)", name, a0);
        *t = mk(name[6] == 'i' ? Y_INT : Y_REAL);
    } else if ((!strcmp(name, "int_to_text") || !strcmp(name, "real_to_text")) && np == 1) {
        snprintf(out, n, "%s(%s)", name, a0);
        *t = mk(Y_TEXT);
    } else if (!strcmp(name, "format_float") && np == 2) {
        snprintf(out, n, "format_float(%s, %s)", a0, a1);
        *t = mk(Y_TEXT);
    } else if (!strcmp(name, "real") && np == 1 && numeric(t0)) {
        snprintf(out, n, "real(%s)", a0);
        *t = mk(Y_REAL);
    } else if (!strcmp(name, "bool") && np == 1 && nk == 0 && t0.k == Y_BOOL) {
        snprintf(out, n, "%s", a0);
        *t = t0;
        *pr = p0;
    } else {
        done = false;
    }
    if (!done) return false;
    g_pos = close + 1;
    return strlen(out) < n - 1;
}

static bool xCallUser(PFn *f, const char *name, char *out, size_t n, PT *t, int *pr) {
    PArg pos[8], kwv[4];
    char kw[4][16];
    int np, nk;
    int close = callArgs(pos, 8, &np, kw, kwv, 4, &nk);
    if (close < 0 || nk) return false;
    PBuf o;
    binit(&o, out, n);
    bfmt(&o, "%s(", name);
    for (int i = 0; i < np; i++) {
        char a[1400];
        PT at;
        int ap;
        if (!xRange(pos[i].a, pos[i].b, a, sizeof(a), &at, &ap)) return false;
        if (i < f->np && f->pt[i].k == Y_REAL && at.k == Y_INT) toReal(a, sizeof(a), &ap);
        bfmt(&o, "%s%s", i ? ", " : "", a);
    }
    bput(&o, ")");
    g_pos = close + 1;
    *t = f->hasRet ? f->ret : mk(Y_UNK);
    *pr = PR_ATOM;
    return o.ok;
}

static bool xMethod(char *recv, PT rt, char *out, size_t n, PT *t, int *pr) {
    char m[32];
    tokText(g_pos, m, sizeof(m));
    g_pos++;
    if (!at("(")) return false;
    PArg pos[6], kwv[2];
    char kw[2][16];
    int np, nk;
    int close = callArgs(pos, 6, &np, kw, kwv, 2, &nk);
    if (close < 0 || nk) return false;
    char a[3][1400] = {"", "", ""};
    PT at3[3] = {{0, 0}, {0, 0}, {0, 0}};
    for (int i = 0; i < np && i < 3; i++) {
        int ap;
        if (!xRange(pos[i].a, pos[i].b, a[i], sizeof(a[i]), &at3[i], &ap)) return false;
    }
    *pr = PR_ATOM;
    bool ok = true;
    if (rt.k == Y_TEXT) {
        if (!strcmp(m, "split") && np == 1) snprintf(out, n, "split(%s, %s)", recv, a[0]), *t = mk2(Y_LIST, Y_TEXT);
        else if (!strcmp(m, "strip") && np == 0) snprintf(out, n, "trim(%s)", recv), *t = mk(Y_TEXT);
        else if (!strcmp(m, "lower") && np == 0) snprintf(out, n, "lower(%s)", recv), *t = mk(Y_TEXT);
        else if (!strcmp(m, "upper") && np == 0) snprintf(out, n, "upper(%s)", recv), *t = mk(Y_TEXT);
        else if (!strcmp(m, "startswith") && np == 1)
            snprintf(out, n, "starts_with(%s, %s)", recv, a[0]), *t = mk(Y_BOOL);
        else if (!strcmp(m, "endswith") && np == 1)
            snprintf(out, n, "ends_with(%s, %s)", recv, a[0]), *t = mk(Y_BOOL);
        else if (!strcmp(m, "replace") && np == 2)
            snprintf(out, n, "replace(%s, %s, %s)", recv, a[0], a[1]), *t = mk(Y_TEXT);
        else if (!strcmp(m, "find") && np == 1) snprintf(out, n, "index_of(%s, %s)", recv, a[0]), *t = mk(Y_INT);
        else if (!strcmp(m, "count") && np == 1) snprintf(out, n, "count(%s, %s)", recv, a[0]), *t = mk(Y_INT);
        else if (!strcmp(m, "isdigit") && np == 0) snprintf(out, n, "is_digit(%s)", recv), *t = mk(Y_BOOL);
        else if (!strcmp(m, "join") && np == 1 && at3[0].k == Y_LIST && at3[0].e == Y_TEXT)
            snprintf(out, n, "join(%s, %s)", a[0], recv), *t = mk(Y_TEXT);
        else ok = false;
    } else if (rt.k == Y_MAP) {
        if (!strcmp(m, "get") && np == 2) {
            char d[1400];
            snprintf(d, sizeof(d), "%s", a[1]);
            int dp = PR_ATOM;
            if (rt.e == Y_REAL && at3[1].k == Y_INT) toReal(d, sizeof(d), &dp);
            snprintf(out, n, "get(%s, %s, %s)", recv, a[0], d);
            *t = valT(rt);
        } else if (!strcmp(m, "keys") && np == 0) {
            snprintf(out, n, "keys(%s)", recv);
            *t = mk2(Y_LIST, Y_TEXT);
        } else if (!strcmp(m, "values") && np == 0 && rt.e != Y_UNK) {
            snprintf(out, n, "values(%s)", recv);
            *t = mk2(Y_LIST, rt.e);
        } else {
            ok = false;
        }
    } else if (rt.k == Y_LIST) {
        if (!strcmp(m, "index") && np == 1) snprintf(out, n, "index_of(%s, %s)", recv, a[0]), *t = mk(Y_INT);
        else ok = false;
    } else {
        ok = false;
    }
    if (!ok) return false;
    g_pos = close + 1;
    return strlen(out) < n - 1;
}

static bool xAtom(char *out, size_t n, PT *t, int *pr) {
    *pr = PR_ATOM;
    if (atK(P_NUM)) {
        char v[64];
        tokText(g_pos, v, sizeof(v));
        if (strchr(v, '_') || strchr(v, 'j') || strchr(v, 'x') || strchr(v, 'o') || strchr(v, 'b')) return false;
        bool real = strchr(v, '.') || strchr(v, 'e') || strchr(v, 'E');
        if (real && v[strlen(v) - 1] == '.') snprintf(out, n, "%s0", v);
        else if (real && v[0] == '.') snprintf(out, n, "0%s", v);
        else snprintf(out, n, "%s", v);
        *t = mk(real ? Y_REAL : Y_INT);
        g_pos++;
        return true;
    }
    if (atK(P_STR)) {
        if (g_tk[g_pos].fstr) {
            int i = g_pos;
            g_pos++;
            return xFString(i, out, n, t, false) && (*pr = PR_ADD, true);
        }
        if (!strLit(g_pos, out, n)) return false;
        *t = mk(Y_TEXT);
        g_pos++;
        /* "a" "b": Python joins them */
        while (atK(P_STR) && !g_tk[g_pos].fstr) {
            char more[400];
            if (!strLit(g_pos, more, sizeof(more))) return false;
            size_t l = strlen(out);
            if (l + strlen(more) + 4 >= n) return false;
            snprintf(out + l, n - l, " + %s", more);
            *pr = PR_ADD;
            g_pos++;
        }
        return true;
    }
    if (eat("(")) {
        if (!xE(out, n, t, pr)) return false;
        if (!eat(")")) return false;
        return true;
    }
    if (at("[")) {
        int close = closeOf(g_pos);
        if (close < 0) return false;
        g_pos++;
        PBuf o;
        binit(&o, out, n);
        bput(&o, "[");
        PT el = mk(Y_UNK);
        bool first = true;
        while (g_pos < close) {
            char e[1400];
            PT et;
            int ep;
            if (!xE(e, sizeof(e), &et, &ep)) return false;
            if (at("for")) return false; /* a comprehension */
            if (el.k == Y_UNK) el = et;
            else if (el.k != et.k) {
                if (el.k == Y_REAL && et.k == Y_INT) toReal(e, sizeof(e), &ep);
                else return false;
            }
            bfmt(&o, "%s%s", first ? "" : ", ", e);
            first = false;
            if (!eat(",")) break;
        }
        if (g_pos != close) return false;
        g_pos++;
        bput(&o, "]");
        *t = mk2(Y_LIST, el.k <= Y_BOOL ? el.k : Y_UNK);
        return o.ok;
    }
    if (at("{")) {
        int close = closeOf(g_pos);
        if (close != g_pos + 1) return false; /* only `{}` */
        g_pos = close + 1;
        snprintf(out, n, "{}");
        *t = mk2(Y_MAP, Y_UNK);
        return true;
    }
    if (!atK(P_ID)) return false;
    char name[40];
    tokText(g_pos, name, sizeof(name));
    if (!strcmp(name, "True") || !strcmp(name, "False")) {
        snprintf(out, n, "%s", name[0] == 'T' ? "true" : "false");
        *t = mk(Y_BOOL);
        g_pos++;
        return true;
    }
    if (!strcmp(name, "None") || !strcmp(name, "lambda") || !strcmp(name, "not") || !strcmp(name, "and") ||
        !strcmp(name, "or") || !strcmp(name, "if") || !strcmp(name, "for") || !strcmp(name, "in"))
        return false;
    if (tIs(g_pos + 1, "(")) {
        g_pos++;
        PFn *f = fnFind(name, (int)strlen(name));
        if (f) return xCallUser(f, name, out, n, t, pr);
        return xBuiltinCall(name, out, n, t, pr);
    }
    PVar *v = varFind(name, (int)strlen(name));
    if (!v) return false;
    snprintf(out, n, "%s", name);
    *t = v->t;
    g_pos++;
    return true;
}

static bool xPostfix(char *out, size_t n, PT *t, int *pr) {
    if (!xAtom(out, n, t, pr)) return false;
    for (;;) {
        if (at(".") && g_tk[g_pos + 1].k == P_ID) {
            g_pos++;
            char recv[1400];
            snprintf(recv, sizeof(recv), "%s", out);
            if (!xMethod(recv, *t, out, n, t, pr)) return false;
            continue;
        }
        if (at("[")) {
            int close = closeOf(g_pos);
            if (close < 0) return false;
            /* a slice: `s[a:b]` */
            int colon = -1, d = 0;
            for (int j = g_pos + 1; j < close; j++) {
                if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
                else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
                else if (d == 0 && tIs(j, ":")) {
                    if (colon >= 0) return false;
                    colon = j;
                }
            }
            char base[1400];
            snprintf(base, sizeof(base), "%s", out);
            paren(base, sizeof(base), *pr, PR_ATOM);
            if (colon >= 0) {
                if (t->k != Y_TEXT && t->k != Y_LIST) return false;
                char lo[400] = "0", hi[400] = "";
                PT lt, ht;
                int lp, hp;
                if (colon > g_pos + 1 && (!xRange(g_pos + 1, colon, lo, sizeof(lo), &lt, &lp) || lt.k != Y_INT))
                    return false;
                if (close > colon + 1 && (!xRange(colon + 1, close, hi, sizeof(hi), &ht, &hp) || ht.k != Y_INT))
                    return false;
                if (lo[0] == '-' || hi[0] == '-') return false;
                snprintf(out, n, "%s[%s..%s]", base, lo, hi);
            } else {
                char ix[600];
                PT it;
                int ip;
                if (!xRange(g_pos + 1, close, ix, sizeof(ix), &it, &ip)) return false;
                if (t->k == Y_MAP) {
                    if (it.k != Y_TEXT) return false;
                    snprintf(out, n, "%s[%s]", base, ix);
                    *t = valT(*t);
                } else if (t->k == Y_LIST || t->k == Y_TEXT) {
                    if (it.k != Y_INT) return false;
                    if (ix[0] == '-' && isIntText(ix))
                        snprintf(out, n, "%s[length(%s) - %s]", base, base, ix + 1);
                    else
                        snprintf(out, n, "%s[%s]", base, ix);
                    *t = t->k == Y_LIST ? mk(t->e) : mk(Y_TEXT);
                } else {
                    return false;
                }
            }
            g_pos = close + 1;
            *pr = PR_ATOM;
            continue;
        }
        break;
    }
    return true;
}

static bool xUnary(char *out, size_t n, PT *t, int *pr) {
    if (eat("-")) {
        char x[1400];
        int xp;
        if (!xUnary(x, sizeof(x), t, &xp) || !numeric(*t)) return false;
        paren(x, sizeof(x), xp, PR_UN);
        snprintf(out, n, "-%s", x);
        *pr = PR_UN;
        return true;
    }
    if (eat("+")) return xUnary(out, n, t, pr);
    if (!xPostfix(out, n, t, pr)) return false;
    if (at("**")) return false;
    return true;
}

static bool xMul(char *out, size_t n, PT *t, int *pr) {
    if (!xUnary(out, n, t, pr)) return false;
    while (at("*") || at("/") || at("//") || at("%")) {
        char op[4];
        tokText(g_pos, op, sizeof(op));
        g_pos++;
        char l[1400], r[1400];
        snprintf(l, sizeof(l), "%s", out);
        PT lt = *t, rt;
        int lp = *pr, rp;
        if (!xUnary(r, sizeof(r), &rt, &rp)) return false;
        if (!combine(op, l, lt, lp, r, rt, rp, out, n, t, pr)) return false;
    }
    return true;
}

static bool xAdd(char *out, size_t n, PT *t, int *pr) {
    if (!xMul(out, n, t, pr)) return false;
    while (at("+") || at("-")) {
        char op[4];
        tokText(g_pos, op, sizeof(op));
        g_pos++;
        char l[1400], r[1400];
        snprintf(l, sizeof(l), "%s", out);
        PT lt = *t, rt;
        int lp = *pr, rp;
        if (!xMul(r, sizeof(r), &rt, &rp)) return false;
        if (!combine(op, l, lt, lp, r, rt, rp, out, n, t, pr)) return false;
    }
    return true;
}

static bool xCmp(char *out, size_t n, PT *t, int *pr) {
    if (!xAdd(out, n, t, pr)) return false;
    static const char *ops[] = {"==", "!=", "<=", ">=", "<", ">", NULL};
    for (int i = 0; ops[i]; i++) {
        if (!at(ops[i])) continue;
        g_pos++;
        char l[1400], r[1400];
        snprintf(l, sizeof(l), "%s", out);
        PT lt = *t, rt;
        int lp = *pr, rp;
        if (!xAdd(r, sizeof(r), &rt, &rp)) return false;
        if (numeric(lt) && numeric(rt) && lt.k != rt.k) {
            if (lt.k == Y_INT) toReal(l, sizeof(l), &lp);
            else toReal(r, sizeof(r), &rp);
        } else if (lt.k != rt.k || lt.k == Y_UNK) {
            return false;
        }
        paren(l, sizeof(l), lp, PR_ADD);
        paren(r, sizeof(r), rp, PR_ADD);
        snprintf(out, n, "%s %s %s", l, ops[i], r);
        *t = mk(Y_BOOL);
        *pr = PR_CMP;
        for (int j = 0; ops[j]; j++)
            if (at(ops[j])) return false; /* a chained comparison */
        return true;
    }
    bool notIn = at("not") && tIs(g_pos + 1, "in");
    if (at("in") || notIn) {
        g_pos += notIn ? 2 : 1;
        char l[1400], r[1400];
        snprintf(l, sizeof(l), "%s", out);
        PT lt = *t, rt;
        int rp;
        if (!xAdd(r, sizeof(r), &rt, &rp)) return false;
        if (rt.k == Y_MAP && lt.k == Y_TEXT) snprintf(out, n, "%shas(%s, %s)", notIn ? "!" : "", r, l);
        else if ((rt.k == Y_LIST && rt.e == lt.k) || (rt.k == Y_TEXT && lt.k == Y_TEXT))
            snprintf(out, n, "%scontains(%s, %s)", notIn ? "!" : "", r, l);
        else return false;
        *t = mk(Y_BOOL);
        *pr = notIn ? PR_UN : PR_ATOM;
        return true;
    }
    return true;
}

static bool xNot(char *out, size_t n, PT *t, int *pr) {
    if (eat("not") || eat("!")) {
        char x[1400];
        int xp;
        if (!xNot(x, sizeof(x), t, &xp)) return false;
        /* `if not name:` on a Text, `not xs` on a list: Python's empty test,
         * as `if xs:` is `length(xs) > 0` (a model tester's Python series,
         * round 1231's program walked ahead: the line had only the brace hint) */
        if (t->k == Y_LIST || t->k == Y_MAP || t->k == Y_TEXT) {
            paren(x, sizeof(x), xp, PR_ADD);
            snprintf(out, n, "length(%s) == 0", x);
            *t = mk(Y_BOOL);
            *pr = PR_CMP;
            return true;
        }
        if (t->k != Y_BOOL) return false;
        paren(x, sizeof(x), xp, PR_UN);
        snprintf(out, n, "!%s", x);
        *pr = PR_UN;
        return true;
    }
    return xCmp(out, n, t, pr);
}

static bool xAnd(char *out, size_t n, PT *t, int *pr) {
    if (!xNot(out, n, t, pr)) return false;
    while (eat("and") || eat("&&")) {
        if (t->k != Y_BOOL) return false;
        char l[1400], r[1400];
        snprintf(l, sizeof(l), "%s", out);
        int lp = *pr, rp;
        PT rt;
        if (!xNot(r, sizeof(r), &rt, &rp) || rt.k != Y_BOOL) return false;
        paren(l, sizeof(l), lp, PR_AND);
        paren(r, sizeof(r), rp, PR_AND + 1);
        snprintf(out, n, "%s && %s", l, r);
        *pr = PR_AND;
    }
    return true;
}

static bool xOr(char *out, size_t n, PT *t, int *pr) {
    if (!xAnd(out, n, t, pr)) return false;
    while (eat("or") || eat("||")) {
        if (t->k != Y_BOOL) return false;
        char l[1400], r[1400];
        snprintf(l, sizeof(l), "%s", out);
        int lp = *pr, rp;
        PT rt;
        if (!xAnd(r, sizeof(r), &rt, &rp) || rt.k != Y_BOOL) return false;
        paren(l, sizeof(l), lp, PR_OR);
        paren(r, sizeof(r), rp, PR_OR + 1);
        snprintf(out, n, "%s || %s", l, r);
        *pr = PR_OR;
    }
    return true;
}

static bool xE(char *out, size_t n, PT *t, int *pr) {
    if (!xOr(out, n, t, pr)) return false;
    if (at("if")) {
        g_pos++;
        char c[1400], w[1400], v[1400];
        PT ct, wt;
        int cp, wp;
        snprintf(v, sizeof(v), "%s", out);
        if (!xOr(c, sizeof(c), &ct, &cp)) return false;
        /* `" ".join(xs) if xs else "none"`: Python's empty test */
        if (ct.k == Y_LIST || ct.k == Y_MAP || ct.k == Y_TEXT) {
            char tmp[1500];
            paren(c, sizeof(c), cp, PR_ADD);
            snprintf(tmp, sizeof(tmp), "length(%s) > 0", c);
            snprintf(c, sizeof(c), "%s", tmp);
            ct = mk(Y_BOOL);
        }
        if (ct.k != Y_BOOL || !eat("else")) return false;
        if (!xE(w, sizeof(w), &wt, &wp)) return false;
        if (wt.k != t->k) {
            if (numeric(wt) && numeric(*t)) {
                if (t->k == Y_INT) toReal(v, sizeof(v), pr), *t = mk(Y_REAL);
                else toReal(w, sizeof(w), &wp);
            } else {
                return false;
            }
        }
        snprintf(out, n, "if %s { %s } else { %s }", c, v, w);
        *pr = PR_TERN;
    }
    return strlen(out) < n - 1;
}

/* an f-string: as Text (`"a" + int_to_text(n)`), or, for print, as
 * println's arguments (`"a", n`) */
static bool xFString(int i, char *out, size_t n, PT *t, bool forPrint) {
    const PTok *tk = &g_tk[i];
    const char *c = tk->s, *e = tk->s + tk->n;
    while (c < e && *c != '"' && *c != '\'') c++;
    if (c >= e) return false;
    c++;
    e--;
    PBuf o;
    binit(&o, out, n);
    char lit[600];
    size_t ll = 0;
    int parts = 0;
    /* the outer tokens: an f-string's `{...}` is lexed apart */
    PTok saveTk[64];
    int saveN = g_ntk, saveP = g_pos;
    if (saveN + 1 > 64 * 25) return false;
    PTok *keep = (PTok *)malloc(sizeof(PTok) * (size_t)(saveN + 1));
    if (!keep) return false;
    memcpy(keep, g_tk, sizeof(PTok) * (size_t)(saveN + 1));
    (void)saveTk;
    bool ok = true;
    for (const char *p = c; p <= e && ok;) {
        bool end = p == e;
        if (!end && (*p == '{' && p + 1 < e && p[1] == '{')) {
            if (ll + 1 < sizeof(lit)) lit[ll++] = '{';
            p += 2;
            continue;
        }
        if (!end && (*p == '}' && p + 1 < e && p[1] == '}')) {
            if (ll + 1 < sizeof(lit)) lit[ll++] = '}';
            p += 2;
            continue;
        }
        if (end || *p == '{') {
            if (ll) {
                lit[ll] = '\0';
                bfmt(&o, "%s\"", parts ? (forPrint ? ", " : " + ") : "");
                for (size_t k = 0; k < ll; k++) {
                    if (lit[k] == '"') bput(&o, "\\\"");
                    else bputn(&o, &lit[k], 1);
                }
                bput(&o, "\"");
                parts++;
                ll = 0;
            }
            if (end) break;
            const char *q = p + 1;
            int d = 0;
            const char *colon = NULL, *close = NULL;
            for (; q < e; q++) {
                if (*q == '\'' || *q == '"') {
                    q = skipLit(q, e) - 1;
                    continue;
                }
                if (*q == '(' || *q == '[' || *q == '{') d++;
                else if ((*q == ')' || *q == ']') && d > 0) d--;
                else if (*q == '}' && d == 0) {
                    close = q;
                    break;
                } else if (*q == '}') d--;
                else if (*q == ':' && d == 0 && !colon) colon = q;
                else if (*q == '!' && d == 0 && q + 1 < e && q[1] != '=') {
                    ok = false;
                    break;
                }
            }
            if (!ok || !close) {
                ok = false;
                break;
            }
            const char *xe = colon ? colon : close;
            char v[1400];
            PT vt;
            int vp;
            if (!lexText(p + 1, xe) || !xE(v, sizeof(v), &vt, &vp) || !atEnd()) {
                ok = false;
                break;
            }
            int prec = -1;
            if (colon) {
                /* `:.2f` only */
                const char *f = colon + 1;
                if (close - f >= 3 && f[0] == '.' && isdigit((unsigned char)f[1]) && close[-1] == 'f' &&
                    close - f == 3)
                    prec = f[1] - '0';
                else {
                    ok = false;
                    break;
                }
            }
            const char *sep = parts ? (forPrint ? ", " : " + ") : "";
            if (prec >= 0) {
                if (!numeric(vt)) {
                    ok = false;
                    break;
                }
                if (vt.k == Y_INT) toReal(v, sizeof(v), &vp);
                bfmt(&o, "%sformat_float(%s, %d)", sep, v, prec);
            } else if (forPrint) {
                if (vt.k == Y_BOOL || vt.k == Y_LIST || vt.k == Y_MAP || vt.k == Y_UNK) {
                    ok = false;
                    break;
                }
                bfmt(&o, "%s%s", sep, v);
            } else if (vt.k == Y_TEXT) {
                paren(v, sizeof(v), vp, PR_ADD + 1);
                bfmt(&o, "%s%s", sep, v);
            } else if (vt.k == Y_INT) {
                bfmt(&o, "%sint_to_text(%s)", sep, v);
            } else if (vt.k == Y_REAL) {
                bfmt(&o, "%sreal_to_text(%s)", sep, v);
            } else {
                ok = false;
                break;
            }
            parts++;
            p = close + 1;
            continue;
        }
        if (*p == '\\' && p + 1 < e) {
            if (ll + 2 < sizeof(lit)) {
                lit[ll++] = p[0];
                lit[ll++] = p[1];
            }
            p += 2;
            continue;
        }
        if (ll + 1 < sizeof(lit)) lit[ll++] = *p;
        p++;
    }
    memcpy(g_tk, keep, sizeof(PTok) * (size_t)(saveN + 1));
    free(keep);
    g_ntk = saveN;
    g_pos = saveP;
    if (!ok) return false;
    if (!parts) bput(&o, "\"\"");
    *t = mk(Y_TEXT);
    return o.ok;
}

/* ---- learning the program ---- */

static PT containerUse(const char *name, int nl, int fn, PT start) {
    PT t = start;
    for (int s = 1; s <= g_nl && t.e == Y_UNK; s++) {
        if (g_us[s] != s || g_fnOf[s] != fn) continue;
        if (!lexLines(s, g_ue[s])) continue;
        for (int i = 0; i + 3 < g_ntk && t.e == Y_UNK; i++) {
            if (g_tk[i].k != P_ID || g_tk[i].n != nl || strncmp(g_tk[i].s, name, (size_t)nl)) continue;
            if (i > 0 && tIs(i - 1, ".")) continue;
            /* `m.get(k, 0.0)` */
            if (t.k == Y_MAP && tIs(i + 1, ".") && tIs(i + 2, "get") && tIs(i + 3, "(")) {
                int close = closeOf(i + 3), d = 0, comma = -1;
                for (int j = i + 4; close > 0 && j < close; j++) {
                    if (tIs(j, "(") || tIs(j, "[")) d++;
                    else if (tIs(j, ")") || tIs(j, "]")) d--;
                    else if (d == 0 && tIs(j, ",")) comma = j;
                }
                if (comma > 0 && close == comma + 2) {
                    if (g_tk[comma + 1].k == P_NUM) {
                        char v[32];
                        tokText(comma + 1, v, sizeof(v));
                        t.e = strchr(v, '.') ? Y_REAL : Y_INT;
                    } else if (g_tk[comma + 1].k == P_STR) {
                        t.e = Y_TEXT;
                    } else if (tIs(comma + 1, "True") || tIs(comma + 1, "False")) {
                        t.e = Y_BOOL;
                    }
                }
            }
            /* `m[k] = v`, `m[k] += v` */
            bool stmt = i == 0 || tIs(i - 1, ";") || tIs(i - 1, "{");
            if (t.k == Y_MAP && tIs(i + 1, "[") && stmt) {
                int close = closeOf(i + 1);
                if (close > 0 && (tIs(close + 1, "=") || tIs(close + 1, "+="))) {
                    int save = g_pos;
                    char v[1400];
                    PT vt;
                    int vp;
                    g_pos = close + 2;
                    bool q = g_quiet;
                    g_quiet = true;
                    int saveFn = g_curFn;
                    g_curFn = fn;
                    if (xE(v, sizeof(v), &vt, &vp) && vt.k >= Y_INT && vt.k <= Y_BOOL) t.e = vt.k;
                    g_curFn = saveFn;
                    g_quiet = q;
                    g_pos = save;
                }
            }
            /* `xs = xs + [v];`, an append already mended */
            if (t.k == Y_LIST && stmt && tIs(i + 1, "=") && g_tk[i + 2].k == P_ID && g_tk[i + 2].n == nl &&
                !strncmp(g_tk[i + 2].s, name, (size_t)nl) && tIs(i + 3, "+") && tIs(i + 4, "[")) {
                int close = closeOf(i + 4);
                if (close > i + 5) {
                    char v[1400];
                    PT vt;
                    int vp;
                    int saveFn = g_curFn;
                    g_curFn = fn;
                    if (xRange(i + 5, close, v, sizeof(v), &vt, &vp) && vt.k >= Y_INT && vt.k <= Y_BOOL) t.e = vt.k;
                    g_curFn = saveFn;
                }
            }
            /* `xs.append(v)` */
            if (t.k == Y_LIST && tIs(i + 1, ".") && tIs(i + 2, "append") && tIs(i + 3, "(") && stmt) {
                int close = closeOf(i + 3);
                if (close > 0) {
                    char v[1400];
                    PT vt;
                    int vp;
                    int saveFn = g_curFn;
                    g_curFn = fn;
                    if (xRange(i + 4, close, v, sizeof(v), &vt, &vp) && vt.k >= Y_INT && vt.k <= Y_BOOL) t.e = vt.k;
                    g_curFn = saveFn;
                }
            }
            /* `m.setdefault(k, []).append(v)`: a map of lists */
            if (t.k == Y_MAP && tIs(i + 1, ".") && tIs(i + 2, "setdefault") && tIs(i + 3, "(") && stmt) {
                int c1 = closeOf(i + 3);
                if (c1 > i + 6 && tIs(c1 - 2, "[") && tIs(c1 - 1, "]") && tIs(c1 - 3, ",") && tIs(c1 + 1, ".") &&
                    tIs(c1 + 2, "append") && tIs(c1 + 3, "(")) {
                    int close = closeOf(c1 + 3);
                    char v[1400];
                    PT vt;
                    int vp;
                    int saveFn = g_curFn;
                    g_curFn = fn;
                    if (close > c1 + 4 && xRange(c1 + 4, close, v, sizeof(v), &vt, &vp) && vt.k >= Y_INT &&
                        vt.k <= Y_BOOL) {
                        t.e = Y_LIST;
                        t.ee = vt.k;
                    }
                    g_curFn = saveFn;
                }
            }
        }
    }
    return t;
}

/* the loop variable's type of `for x in <tokens a..b>` */
static PT iterType(int a, int b, int *kind) {
    *kind = 0;
    if (tIs(a, "range") && tIs(a + 1, "(")) {
        *kind = 1;
        return mk(Y_INT);
    }
    char v[1400];
    PT t;
    int p;
    if (!xRange(a, b, v, sizeof(v), &t, &p)) return mk(Y_UNK);
    if (t.k == Y_LIST) return mk(t.e);
    if (t.k == Y_MAP) return mk(Y_TEXT);
    if (t.k == Y_TEXT) return mk(Y_TEXT);
    return mk(Y_UNK);
}

/* the names an Aether line already mended declares: each `let x: T`, `let
 * (v, ok) = try_parse_int(...)` and `loop x in ... {` on it */
static void learnAetherLine(int s, int fn) {
    for (int i = 0; i < g_ntk; i++) {
        if (tIs(i, "let") && g_tk[i + 1].k == P_ID && tIs(i + 2, ":")) {
            int eq = i + 3;
            while (eq < g_ntk && !tIs(eq, "=") && !tIs(eq, ";")) eq++;
            if (eq < g_ntk && eq > i + 3) {
                PT t = aetherType(g_tk[i + 3].s, g_tk[eq].s);
                if (t.k != Y_UNK) varSet(g_tk[i + 1].s, g_tk[i + 1].n, t, fn, s);
            }
        } else if (tIs(i, "let") && tIs(i + 1, "(") && g_tk[i + 2].k == P_ID && tIs(i + 3, ",") &&
                   g_tk[i + 4].k == P_ID && tIs(i + 5, ")") && tIs(i + 6, "=")) {
            PT t = tIs(i + 7, "try_parse_int") ? mk(Y_INT) : tIs(i + 7, "try_parse_real") ? mk(Y_REAL) : mk(Y_UNK);
            if (t.k != Y_UNK) {
                varSet(g_tk[i + 2].s, g_tk[i + 2].n, t, fn, s);
                varSet(g_tk[i + 4].s, g_tk[i + 4].n, mk(Y_BOOL), fn, s);
            } else {
                /* `let (a, b) = e1, e2`, Python's tuple mended part way */
                int d = 0, comma = -1, end = i + 7;
                for (; end < g_ntk && !(d == 0 && tIs(end, ";")); end++) {
                    if (tIs(end, "(") || tIs(end, "[") || tIs(end, "{")) d++;
                    else if (tIs(end, ")") || tIs(end, "]") || tIs(end, "}")) d--;
                    else if (d == 0 && tIs(end, ",") && comma < 0) comma = end;
                }
                char v[1400];
                PT t1, t2;
                int p;
                if (comma > i + 7 && xRange(i + 7, comma, v, sizeof(v), &t1, &p) &&
                    xRange(comma + 1, end, v, sizeof(v), &t2, &p)) {
                    varSet(g_tk[i + 2].s, g_tk[i + 2].n, t1, fn, s);
                    varSet(g_tk[i + 4].s, g_tk[i + 4].n, t2, fn, s);
                }
            }
        } else if (tIs(i, "let") && g_tk[i + 1].k == P_ID && tIs(i + 2, "=") && (i == 0 || tIs(i - 1, ";") ||
                                                                              tIs(i - 1, "{"))) {
            /* `let skipped = 0`, a `let` with no type: the value's */
            int end = i + 3, d = 0;
            for (; end < g_ntk && !(d == 0 && tIs(end, ";")); end++) {
                if (tIs(end, "(") || tIs(end, "[") || tIs(end, "{")) d++;
                else if (tIs(end, ")") || tIs(end, "]") || tIs(end, "}")) d--;
            }
            char v[1400];
            PT vt;
            int vp;
            if (end > i + 3 && xRange(i + 3, end, v, sizeof(v), &vt, &vp) && vt.k >= Y_INT && vt.k <= Y_BOOL)
                varSet(g_tk[i + 1].s, g_tk[i + 1].n, vt, fn, s);
        } else if (g_tk[i].k == P_ID && tIs(i + 1, "=") && g_tk[i + 2].k == P_ID && tIs(i + 3, ";") &&
                   (i == 0 || tIs(i - 1, "{") || tIs(i - 1, ";") || tIs(i - 1, "}"))) {
            /* `best = subj;` in a mended line types Python's `best = None` */
            PVar *v = varFind(g_tk[i].s, g_tk[i].n);
            PVar *r = varFind(g_tk[i + 2].s, g_tk[i + 2].n);
            if (v && v->t.k == Y_UNK && r && r->t.k != Y_UNK && r->t.k != Y_NONE) v->t = r->t;
        } else if (tIs(i, "loop") && g_tk[i + 1].k == P_ID && tIs(i + 2, "in")) {
            int brace = i + 3, d = 0;
            bool range = false;
            for (; brace < g_ntk; brace++) {
                if (tIs(brace, "(") || tIs(brace, "[")) d++;
                else if (tIs(brace, ")") || tIs(brace, "]")) d--;
                else if (d == 0 && tIs(brace, "..")) range = true;
                else if (d == 0 && tIs(brace, "{")) break;
            }
            if (brace >= g_ntk) continue;
            if (range) {
                varSet(g_tk[i + 1].s, g_tk[i + 1].n, mk(Y_INT), fn, s);
                continue;
            }
            char v[1400];
            PT t;
            int p;
            if (!xRange(i + 3, brace, v, sizeof(v), &t, &p)) continue;
            PT et = t.k == Y_LIST ? mk(t.e) : (t.k == Y_MAP || t.k == Y_TEXT) ? mk(Y_TEXT) : mk(Y_UNK);
            if (et.k != Y_UNK) varSet(g_tk[i + 1].s, g_tk[i + 1].n, et, fn, s);
        }
    }
}

static void learnUnit(int s, bool second) {
    const char *a, *b;
    unitCode(s, &a, &b);
    int fn = g_fnOf[s];
    g_curFn = fn;
    if (!lexLines(s, g_ue[s])) return;
    /* Aether's own lines */
    if ((aetherLine(a, b) || tIs(0, "let") || tIs(0, "loop")) && !tIs(0, "fn")) {
        learnAetherLine(s, fn);
        return;
    }
    if (tIs(0, "fn") && g_tk[1].k == P_ID && tIs(2, "(")) {
        if (second) return;
        PFn *f = fnFind(g_tk[1].s, g_tk[1].n);
        if (!f && g_nfn < 32) {
            f = &g_fns[g_nfn++];
            memset(f, 0, sizeof(*f));
            snprintf(f->name, sizeof(f->name), "%.*s", g_tk[1].n, g_tk[1].s);
        }
        if (!f) return;
        f->line = s;
        f->aether = true;
        int i = 3;
        while (i < g_ntk && !tIs(i, ")")) {
            if (g_tk[i].k == P_ID && tIs(i + 1, ":") && f->np < 8) {
                int j = i + 2, d = 0;
                while (j < g_ntk && !(d == 0 && (tIs(j, ",") || tIs(j, ")")))) {
                    if (tIs(j, "[")) d++;
                    else if (tIs(j, "]")) d--;
                    j++;
                }
                snprintf(f->pn[f->np], 32, "%.*s", g_tk[i].n, g_tk[i].s);
                f->pt[f->np] = aetherType(g_tk[i + 2].s, g_tk[j].s);
                varSet(g_tk[i].s, g_tk[i].n, f->pt[f->np], s, s);
                f->np++;
                i = j;
                if (tIs(i, ")")) break;
            }
            i++;
        }
        if (tIs(i + 1, "->")) {
            int j = i + 2;
            while (j < g_ntk && !tIs(j, "{")) j++;
            f->ret = aetherType(g_tk[i + 2].s, g_tk[j].s);
            f->hasRet = f->ret.k != Y_UNK;
        }
        return;
    }
    /* Python's */
    if (tIs(0, "def") && g_tk[1].k == P_ID && tIs(2, "(")) {
        PFn *f = fnFind(g_tk[1].s, g_tk[1].n);
        if (!f && g_nfn < 32) {
            f = &g_fns[g_nfn++];
            memset(f, 0, sizeof(*f));
            snprintf(f->name, sizeof(f->name), "%.*s", g_tk[1].n, g_tk[1].s);
            f->line = s;
            for (int i = 3; i < g_ntk && !tIs(i, ")"); i++) {
                if (g_tk[i].k != P_ID || f->np == 8) continue;
                snprintf(f->pn[f->np], 32, "%.*s", g_tk[i].n, g_tk[i].s);
                f->pt[f->np] = mk(Y_UNK);
                f->np++;
                /* a type hint, `xs: list` */
                if (tIs(i + 1, ":"))
                    while (i + 1 < g_ntk && !tIs(i + 1, ",") && !tIs(i + 1, ")")) i++;
            }
        }
        if (f && !f->aether)
            for (int i = 0; i < f->np; i++)
                varSet(f->pn[i], (int)strlen(f->pn[i]), f->pt[i], s, s);
        return;
    }
    if (tIs(0, "for")) {
        int in = 1;
        while (in < g_ntk && !tIs(in, "in")) in++;
        int colon = g_ntk - 1;
        if (in >= g_ntk || !tIs(colon, ":")) return;
        if (in == 2 && g_tk[1].k == P_ID) {
            int kind;
            PT t = iterType(in + 1, colon, &kind);
            if (t.k != Y_UNK) varSet(g_tk[1].s, g_tk[1].n, t, fn, s);
        } else if (in == 4 && g_tk[1].k == P_ID && tIs(2, ",") && g_tk[3].k == P_ID) {
            /* `for i, x in enumerate(xs):`, `for k, v in m.items():` */
            if (tIs(5, "enumerate") && tIs(6, "(") && closeOf(6) == colon - 1) {
                int kind;
                PT t = iterType(7, colon - 1, &kind);
                varSet(g_tk[1].s, g_tk[1].n, mk(Y_INT), fn, s);
                if (t.k != Y_UNK) varSet(g_tk[3].s, g_tk[3].n, t, fn, s);
            } else if (tIs(colon - 1, ")") && tIs(colon - 2, "(") && tIs(colon - 3, "items") &&
                       tIs(colon - 4, ".")) {
                char v[1400];
                PT t;
                int p;
                int a0 = in + 1, b0 = colon - 4;
                if (tIs(a0, "sorted") && tIs(a0 + 1, "(")) return;
                if (xRange(a0, b0, v, sizeof(v), &t, &p) && t.k == Y_MAP) {
                    varSet(g_tk[1].s, g_tk[1].n, mk(Y_TEXT), fn, s);
                    if (t.e != Y_UNK) varSet(g_tk[3].s, g_tk[3].n, mk(t.e), fn, s);
                }
            }
        }
        return;
    }
    if (tIs(0, "return") && g_ntk > 1 && fn) {
        for (int i = 0; i < g_nfn; i++) {
            if (g_fns[i].line != fn || g_fns[i].aether) continue;
            char v[1400];
            PT t;
            int p;
            g_pos = 1;
            if (xE(v, sizeof(v), &t, &p) && t.k != Y_UNK) {
                g_fns[i].ret = t;
                g_fns[i].hasRet = true;
            }
        }
        return;
    }
    /* `try:` bodies are plain statements below; `x = e` and `a, b = e1, e2` */
    if (g_tk[0].k == P_ID && tIs(1, "=")) {
        PVar *v = varFind(g_tk[0].s, g_tk[0].n);
        g_pos = 2;
        char x[1400];
        PT t;
        int p;
        bool ok = xE(x, sizeof(x), &t, &p) && atEnd();
        if (!ok) {
            /* `best = max(m, key=...)` names a key of m */
            if ((tIs(2, "max") || tIs(2, "min")) && tIs(3, "(") && g_tk[4].k == P_ID && tIs(5, ",")) {
                PVar *m = varFind(g_tk[4].s, g_tk[4].n);
                if (m && m->t.k == Y_MAP) {
                    t = mk(Y_TEXT);
                    ok = true;
                }
            }
        }
        if (!ok) {
            if (!v) varSet(g_tk[0].s, g_tk[0].n, mk(Y_UNK), fn, s);
            return;
        }
        if ((t.k == Y_MAP || t.k == Y_LIST) && t.e == Y_UNK) t = containerUse(g_tk[0].s, g_tk[0].n, fn, t);
        if (!lexLines(s, g_ue[s])) return;
        if (!v || v->fn != fn) varSet(g_tk[0].s, g_tk[0].n, t, fn, s);
        else varSet(g_tk[0].s, g_tk[0].n, t, fn, 0);
        return;
    }
    {
        /* `name, subject, s = parts`: each name an item of the list */
        int j = 0;
        while (g_tk[j].k == P_ID && tIs(j + 1, ",")) j += 2;
        if (j >= 2 && g_tk[j].k == P_ID && tIs(j + 1, "=") && g_tk[j + 2].k == P_ID && j + 3 == g_ntk) {
            PVar *lv = varFind(g_tk[j + 2].s, g_tk[j + 2].n);
            if (lv && lv->t.k == Y_LIST && lv->t.e >= Y_INT && lv->t.e <= Y_BOOL) {
                for (int q = 0; q <= j; q += 2)
                    if (!varFind(g_tk[q].s, g_tk[q].n)) varSet(g_tk[q].s, g_tk[q].n, mk(lv->t.e), fn, s);
                return;
            }
        }
    }
    if (g_tk[0].k == P_ID && tIs(1, ",") && g_tk[2].k == P_ID && tIs(3, "=")) {
        /* `a, b = e1, e2` */
        int d = 0, comma = -1;
        for (int j = 4; j < g_ntk; j++) {
            if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
            else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
            else if (d == 0 && tIs(j, ",")) {
                if (comma >= 0) return;
                comma = j;
            }
        }
        if (comma < 0) return;
        char x[1400];
        PT t1, t2;
        int p;
        int n1 = g_tk[0].n, n2 = g_tk[2].n;
        const char *s1 = g_tk[0].s, *s2 = g_tk[2].s;
        bool ok1 = xRange(4, comma, x, sizeof(x), &t1, &p);
        bool ok2 = xRange(comma + 1, g_ntk, x, sizeof(x), &t2, &p);
        if (ok1 && !varFind(s1, n1)) varSet(s1, n1, t1, fn, s);
        if (ok2 && !varFind(s2, n2)) varSet(s2, n2, t2, fn, s);
        return;
    }
}

/* the parameters of a Python function, by the calls that pass them */
static void learnCalls(int s) {
    if (!lexLines(s, g_ue[s])) return;
    g_curFn = g_fnOf[s];
    for (int i = 0; i + 1 < g_ntk; i++) {
        if (g_tk[i].k != P_ID || !tIs(i + 1, "(") || (i > 0 && (tIs(i - 1, ".") || tIs(i - 1, "def")))) continue;
        PFn *f = fnFind(g_tk[i].s, g_tk[i].n);
        if (!f || f->aether) continue;
        int save = g_pos;
        g_pos = i + 1;
        PArg pos[8], kwv[2];
        char kw[2][16];
        int np, nk;
        int close = callArgs(pos, 8, &np, kw, kwv, 2, &nk);
        g_pos = save;
        if (close < 0) continue;
        for (int k = 0; k < np && k < f->np; k++) {
            if (f->pt[k].k != Y_UNK && !(f->pt[k].k == Y_INT)) continue;
            char v[1400];
            PT t;
            int p;
            if (xRange(pos[k].a, pos[k].b, v, sizeof(v), &t, &p) && t.k != Y_UNK) {
                if (f->pt[k].k == Y_INT && t.k == Y_REAL) f->pt[k] = t;
                else if (f->pt[k].k == Y_UNK) f->pt[k] = t;
            }
        }
    }
}

static void learnProgram(void) {
    g_nvar = 0;
    g_nfn = 0;
    bool q = g_quiet;
    g_quiet = true;
    for (int pass = 0; pass < 3; pass++) {
        for (int s = 1; s <= g_nl; s++)
            if (g_us[s] == s) learnUnit(s, pass > 0);
        for (int s = 1; s <= g_nl; s++)
            if (g_us[s] == s) learnCalls(s);
    }
    g_quiet = q;
}

/* ---- is it Python ---- */

static bool pyOpenerWord(const char *a, const char *b) {
    static const char *w[] = {"def", "if", "elif", "else", "for", "while", "try", "except", "finally", "with", "class",
                              NULL};
    for (int i = 0; w[i]; i++)
        if (startsWord(a, b, w[i])) return true;
    return false;
}

/* `totals.get(region, 0.0)`: a dict's read with a default, as no other
 * language writes it (Elixir's is `Map.get(m, k, d)`, Julia's `get(d, k,
 * d)`) */
static bool hasDictGet2(const char *a, const char *b) {
    for (const char *c = a; c + 6 < b; c++) {
        if (strncmp(c, ".get(", 5) != 0 || c == a || !wordCh(c[-1])) continue;
        const char *r = c;
        while (r > a && wordCh(r[-1])) r--;
        if (!islower((unsigned char)*r) && *r != '_') continue;
        int d = 0, commas = 0;
        for (const char *q = c + 5; q < b; q++) {
            if (*q == '"' || *q == '\'') {
                q = skipLit(q, b) - 1;
                continue;
            }
            if (*q == '(' || *q == '[' || *q == '{') d++;
            else if (*q == ')' || *q == ']' || *q == '}') {
                if (d-- == 0) break;
            } else if (*q == ',' && d == 0) commas++;
        }
        if (commas == 1) return true;
    }
    return false;
}

/* `val x`, `local count`: the word, then a name (not `val = 3`) */
static bool kwThenName(const char *a, const char *b, const char *w) {
    if (!startsWord(a, b, w)) return false;
    const char *c = a + strlen(w);
    if (c >= b || (*c != ' ' && *c != '\t')) return false;
    while (c < b && (*c == ' ' || *c == '\t')) c++;
    return c < b && (isalpha((unsigned char)*c) || *c == '_' || *c == '"');
}

/* whether the line starting at ls sits in an `fx { ... }` block: the
 * nearest line above it with less indentation opens one */
static bool inFxText(const char *src, const char *ls) {
    int ind = 0;
    for (const char *c = ls; *c == ' ' || *c == '\t'; c++) ind++;
    for (const char *e = ls; e > src;) {
        const char *ps = e - 1; /* the '\n' ending the line above */
        while (ps > src && ps[-1] != '\n') ps--;
        const char *pe = codeEnd(ps, e - 1), *pa = ps;
        int pind = 0;
        for (const char *c = ps; c < e - 1 && (*c == ' ' || *c == '\t'); c++) pind++;
        trim(&pa, &pe);
        e = ps;
        if (pa >= pe || pind >= ind) continue;
        return startsWith(pa, pe, "fx {") || startsWith(pa, pe, "fx{");
    }
    return false;
}

/* Whether the last `looksLikePython` had a Python mark of its own (a `def`
 * block, `elif`, an f-string, `.strip()`, `d.get(k, 0)`, a bare `print(...)`),
 * not only lines with no `;`: a Ruby program mended to its last bare
 * `skipped = 0` was told "this is Python" (a model tester's Ruby series,
 * walked ahead of round 1212). */
static bool g_pySure;

bool aetherPyLanguageSure(void) { return g_pySure; }

static bool looksLikePython(const char *src) {
    g_pySure = false;
    /* a Nim program's `for line in lines:` blocks are not Python's (nim_hints.c) */
    if (aetherLooksLikeNim(src)) return false;
    int strong = 0, weak = 0, dictGet = 0, bare = 0, pyMethod = 0, pyPrint = 0, pyOnly = 0;
    bool foreign = false;
    for (const char *ls = src; ls && *ls;) {
        const char *le = lineEndOf(ls), *a = ls, *b = codeEnd(ls, le);
        trim(&a, &b);
        if (b > a && b[-1] == ':' && pyOpenerWord(a, b)) strong += 3;
        else if (startsWord(a, b, "if") && hasText(a, b, "__name__")) strong += 3;
        if (startsWord(a, b, "elif")) strong += 2;
        for (const char *c = a; c + 1 < b; c++)
            if ((c[0] == 'f' || c[0] == 'F') && (c[1] == '"' || c[1] == '\'') && (c == a || !wordCh(c[-1]))) {
                strong += 2;
                break;
            }
        static const char *w[] = {"print(", "len(", ".append(", ".get(", ".strip()", ".split(", "range(", "True",
                                  "False", "None", "lambda ", " and ", " or ", "not ", "import ", NULL};
        bool fx = hasText(a, b, "fx {");
        for (int i = 0; w[i]; i++)
            if (hasText(a, b, w[i]) && !(fx && i == 0)) {
                weak++;
                break;
            }
        if (hasDictGet2(a, b)) dictGet++;
        /* `print("best", best)` with no `;`, and not in an `fx` block */
        if (startsWith(a, b, "print(") && b[-1] == ')' && !inFxText(src, ls)) pyPrint++;
        /* Python's string and list methods on a line not yet mended */
        if (!aetherLine(a, b)) {
            static const char *pm[] = {".split(", ".lower()", ".upper()", ".join(", NULL};
            static const char *po[] = {".strip()", ".append(", ".startswith(", ".endswith(", ".items()", NULL};
            for (int i = 0; pm[i]; i++)
                if (hasText(a, b, pm[i])) {
                    pyMethod++;
                    break;
                }
            for (int i = 0; po[i]; i++)
                if (hasText(a, b, po[i])) {
                    pyOnly++;
                    break;
                }
        }
        /* a C-family line, `int n = 0;` or `printf(...);`, not one mended to
         * Aether's (`ret 1.0;`, `skipped = skipped + 1;`) */
        if (b > a && (b[-1] == '{' || b[-1] == ';')) {
            static const char *cw[] = {"int", "double", "float", "char", "void", "long", "struct", "return",
                                       "public", "private", "static", "const", "var", "auto", "printf", "System",
                                       "std", "using", "namespace", "func", "function", "local", "#include", NULL};
            for (int i = 0; cw[i]; i++)
                if (startsWord(a, b, cw[i]) || (cw[i][0] == '#' && startsWith(a, b, cw[i]))) {
                    weak--;
                    break;
                }
        }
        /* a statement with no `;`, `x = e` */
        if (b > a && !strchr(";{},([:\\", b[-1]) && !startsWord(a, b, "let") &&
            (hasText(a, b, " = ") || hasText(a, b, " += ") || hasText(a, b, " -= ")))
            bare++;
        /* another language's marks: Lua, Scala, Kotlin, Ruby, Elixir, Julia,
         * Go; a word as Python names a variable (`end = len(xs)`) is not one */
        static const char *fw[] = {"local", "function", "val", "var", "defmodule", "puts", "object", "const",
                                   "fun", "func", "case class", "let mut", NULL};
        for (int i = 0; fw[i]; i++)
            if (kwThenName(a, b, fw[i])) foreign = true;
        if ((b - a == 3 && !strncmp(a, "end", 3)) || (b - a >= 3 && !strncmp(b - 3, " do", 3)) ||
            (b - a >= 5 && !strncmp(b - 5, " then", 5)) || hasText(a, b, "|>") || hasText(a, b, ":=") ||
            hasText(a, b, " <- "))
            foreign = true;
        ls = *le ? le + 1 : NULL;
    }
    if (foreign) return false;
    g_pySure = true;
    if (strong >= 2 && strong + weak >= 3) return true;
    /* a Python program mended part way: its `def` and `:` blocks are braces
     * now, and its dicts and bare assignments are left */
    if (pyOnly >= 1) return true;
    if ((dictGet >= 1 || pyPrint >= 1) && bare >= 1) return true;
    g_pySure = false;
    if (pyMethod >= 1 && bare >= 1) return true;
    /* the last of it: `total = 0` and `grades = {}` with no `let` and no
     * `;`, which no language with marks of its own above writes */
    return bare >= 2;
}

/* ---- statements ---- */

static const char *told(int from, int to, const char *out) {
    if (to > from)
        snprintf(g_hint, sizeof(g_hint), "this is Python: in Aether lines %d to %d are `%s`.", from, to, out);
    else
        snprintf(g_hint, sizeof(g_hint), "this is Python: in Aether the line is `%s`.", out);
    return g_hint;
}

static const char *leaveOut(int from, int to, const char *why) {
    if (to > from) snprintf(g_hint, sizeof(g_hint), "this is Python: %s, so leave out lines %d to %d.", why, from, to);
    else snprintf(g_hint, sizeof(g_hint), "this is Python: %s, so leave out line %d.", why, from);
    return g_hint;
}

/* whether unit s sits inside an Aether `fx { ... }` block */
static bool inFx(int s) {
    int ind = g_ind[s];
    for (int l = s - 1; l >= 1; l--) {
        if (g_us[l] != l) continue;
        if (g_ind[l] >= ind) continue;
        const char *a, *b;
        lineCode(l, &a, &b);
        return startsWith(a, b, "fx {") || startsWith(a, b, "fx{");
    }
    return false;
}

/* print(...) at g_pos (`print` itself) */
static bool xPrint(PBuf *o, int s) {
    g_pos++;
    if (!at("(")) return false;
    PArg pos[8], kwv[3];
    char kw[3][16];
    int np, nk;
    int close = callArgs(pos, 8, &np, kw, kwv, 3, &nk);
    if (close < 0) return false;
    bool newline = true, spaced = true;
    for (int k = 0; k < nk; k++) {
        if (!strcmp(kw[k], "end") && kwv[k].b == kwv[k].a + 1 && g_tk[kwv[k].a].k == P_STR &&
            g_tk[kwv[k].a].n == 2)
            newline = false;
        else if (!strcmp(kw[k], "sep") && kwv[k].b == kwv[k].a + 1 && g_tk[kwv[k].a].k == P_STR &&
                 g_tk[kwv[k].a].n == 2)
            spaced = false;
        else
            return false;
    }
    char args[1800];
    PBuf ab;
    binit(&ab, args, sizeof(args));
    for (int i = 0; i < np; i++) {
        if (i && spaced) bput(&ab, ", \" \"");
        char v[1400];
        PT t;
        int p;
        if (pos[i].b == pos[i].a + 1 && g_tk[pos[i].a].k == P_STR && g_tk[pos[i].a].fstr) {
            if (!xFString(pos[i].a, v, sizeof(v), &t, true)) return false;
        } else {
            if (!xRange(pos[i].a, pos[i].b, v, sizeof(v), &t, &p)) return false;
            if (t.k == Y_BOOL || t.k == Y_LIST || t.k == Y_MAP || t.k == Y_UNK) return false;
        }
        bfmt(&ab, "%s%s", i ? ", " : "", v);
    }
    if (!ab.ok) return false;
    if (!np) snprintf(args, sizeof(args), "\"\"");
    bool fx = inFx(s);
    bfmt(o, "%s%s(%s);%s", fx ? "" : "fx { ", newline ? "println" : "print", args, fx ? "" : " }");
    g_pos = close + 1;
    return true;
}

/* `best = max(totals, key=lambda r: (totals[r], [-ord(c) for c in r]))`:
 * the key with the largest value, ties by name, as a loop */
static bool xBestKey(PBuf *o, const char *target, bool decl) {
    bool isMax = at("max");
    g_pos++;
    if (!eat("(") || !atK(P_ID)) return false;
    char m[40];
    tokText(g_pos, m, sizeof(m));
    PVar *mv = varFind(m, (int)strlen(m));
    if (!mv || mv->t.k != Y_MAP || mv->t.e == Y_UNK) return false;
    g_pos++;
    if (!eat(",") || !eat("key") || !eat("=")) return false;
    /* the key: `m.get`, `lambda r: m[r]`, `lambda r: (m[r], r)`, `lambda r:
     * (m[r], [-ord(c) for c in r])`, `lambda r: (-m[r], r)` */
    int ties = 0; /* 0: the first in the map's order, 1: the smaller name, 2: the larger */
    bool neg = false;
    char var[32] = "k";
    if (eat(m)) {
        if (!eat(".") || !eat("get")) return false;
    } else if (eat("lambda")) {
        if (!atK(P_ID)) return false;
        tokText(g_pos, var, sizeof(var));
        g_pos++;
        if (!eat(":")) return false;
        bool tuple = eat("(");
        neg = eat("-");
        if (!eat(m) || !eat("[") || !eat(var) || !eat("]")) return false;
        if (tuple) {
            if (!eat(",")) return false;
            if (eat(var)) ties = 2;
            else if (eat("[") && eat("-") && eat("ord") && eat("(") && atK(P_ID)) {
                char cv[32];
                tokText(g_pos, cv, sizeof(cv));
                g_pos++;
                if (!eat(")") || !eat("for") || !eat(cv) || !eat("in") || !eat(var) || !eat("]")) return false;
                ties = 1;
            } else {
                return false;
            }
            if (!eat(")")) return false;
        }
    } else {
        return false;
    }
    if (!eat(")") || !atEnd()) return false;
    /* which way wins: the largest value for max, or min of a negated one */
    bool largest = isMax != neg;
    /* with min, the name order flips as well */
    if (!isMax && ties) ties = 3 - ties;
    char k[40];
    if (!freshName(var, k, sizeof(k)) && !freshName("k", k, sizeof(k))) return false;
    if (wordUsed(var) && strcmp(k, var)) {
        /* the lambda's own name is free only inside it */
    }
    snprintf(k, sizeof(k), "%s", var);
    if (varFind(k, (int)strlen(k)) || !strcmp(k, target)) {
        if (!freshName("k", k, sizeof(k))) return false;
    }
    const char *order = ties ? "sorted(keys(%s))" : "keys(%s)";
    char keysOf[120];
    snprintf(keysOf, sizeof(keysOf), order, m);
    const char *cmp = largest ? (ties == 2 ? ">=" : ">") : (ties == 2 ? "<=" : "<");
    bfmt(o, "%s%s%s = %s[0]; loop %s in %s { if %s[%s] %s %s[%s] { %s = %s; } }", decl ? "let " : "", target,
         decl ? ": Text" : "", keysOf, k, keysOf, m, k, cmp, m, target, target, k);
    return o->ok;
}

static bool xSimple(PBuf *o, int s);

/* the statements of a block's units, from `from` to `to` (lines), as one
 * line; false when one is not simple */
static bool xBlockStmts(PBuf *o, int from, int to, int depth);

/* the head of a block: `if c:` as `if c {` */
static bool xHead(PBuf *o, int s, int *kind) {
    *kind = 0;
    if (!lexLines(s, g_ue[s])) return false;
    int colon = g_ntk - 1;
    /* an inline body, `if x: continue` */
    {
        int d = 0;
        for (int j = 0; j < g_ntk; j++) {
            if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
            else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
            else if (d == 0 && tIs(j, ":") && !(j > 0 && tIs(j - 1, "lambda")) && j < g_ntk - 1) {
                bool lam = false;
                for (int k = 0; k < j; k++)
                    if (tIs(k, "lambda")) lam = true;
                if (!lam) {
                    colon = j;
                    break;
                }
            }
        }
    }
    if (!tIs(colon, ":")) return false;
    char c[1400];
    PT t;
    int p;
    if (tIs(0, "if") || tIs(0, "elif")) {
        if (!xRange(1, colon, c, sizeof(c), &t, &p)) return false;
        if (t.k == Y_LIST || t.k == Y_MAP || t.k == Y_TEXT) {
            /* `if xs:` tests that it is not empty */
            char tmp[1500];
            snprintf(tmp, sizeof(tmp), "length(%s) > 0", c);
            snprintf(c, sizeof(c), "%s", tmp);
        } else if (t.k != Y_BOOL) {
            return false;
        }
        bfmt(o, "%sif %s {", tIs(0, "elif") ? "} else " : "", c);
        *kind = tIs(0, "elif") ? 2 : 1;
    } else if (tIs(0, "else") && colon == 1) {
        bput(o, "} else {");
        *kind = 3;
    } else if (tIs(0, "while")) {
        if (tIs(1, "True") && colon == 2) {
            bput(o, "loop true {");
        } else {
            if (!xRange(1, colon, c, sizeof(c), &t, &p) || t.k != Y_BOOL) return false;
            bfmt(o, "loop %s {", c);
        }
        *kind = 4;
    } else if (tIs(0, "for")) {
        int in = 1;
        while (in < colon && !tIs(in, "in")) in++;
        if (in >= colon) return false;
        *kind = 4;
        if (in == 2 && g_tk[1].k == P_ID) {
            char x[40];
            tokText(1, x, sizeof(x));
            int a = in + 1;
            if (tIs(a, "range") && tIs(a + 1, "(") && closeOf(a + 1) == colon - 1) {
                g_pos = a + 1;
                PArg pos[3], kwv[1];
                char kw[1][16];
                int np, nk;
                if (callArgs(pos, 3, &np, kw, kwv, 1, &nk) < 0 || nk || np < 1 || np > 2) return false;
                char lo[600] = "0", hi[600];
                PT lt, ht;
                int lp, hp;
                if (np == 2 && (!xRange(pos[0].a, pos[0].b, lo, sizeof(lo), &lt, &lp) || lt.k != Y_INT)) return false;
                PArg h = pos[np - 1];
                if (!xRange(h.a, h.b, hi, sizeof(hi), &ht, &hp) || ht.k != Y_INT) return false;
                bfmt(o, "loop %s in %s..%s {", x, lo, hi);
                return o->ok;
            }
            if (!xRange(a, colon, c, sizeof(c), &t, &p)) return false;
            if (t.k == Y_MAP) {
                char tmp[1500];
                snprintf(tmp, sizeof(tmp), "keys(%s)", c);
                snprintf(c, sizeof(c), "%s", tmp);
            } else if (t.k != Y_LIST && t.k != Y_TEXT) {
                return false;
            }
            bfmt(o, "loop %s in %s {", x, c);
            return o->ok;
        }
        if (in == 4 && g_tk[1].k == P_ID && tIs(2, ",") && g_tk[3].k == P_ID) {
            char i[40], x[40];
            tokText(1, i, sizeof(i));
            tokText(3, x, sizeof(x));
            int a = in + 1;
            if (tIs(a, "enumerate") && tIs(a + 1, "(") && closeOf(a + 1) == colon - 1) {
                if (!xRange(a + 2, colon - 1, c, sizeof(c), &t, &p) || t.k != Y_LIST) return false;
                char tn[40];
                const char *et = scalarName(t.e);
                if (!et) return false;
                snprintf(tn, sizeof(tn), "%s", et);
                bfmt(o, "loop %s in 0..length(%s) { let %s: %s = %s[%s];", i, c, x, tn, c, i);
                return o->ok;
            }
            /* `for k, v in m.items():`, `sorted(m.items())` */
            bool sortedItems = tIs(a, "sorted") && tIs(a + 1, "(") && closeOf(a + 1) == colon - 1;
            int ia = sortedItems ? a + 2 : a, ib = sortedItems ? colon - 1 : colon;
            if (tIs(ib - 1, ")") && tIs(ib - 2, "(") && tIs(ib - 3, "items") && tIs(ib - 4, ".")) {
                if (!xRange(ia, ib - 4, c, sizeof(c), &t, &p) || t.k != Y_MAP) return false;
                const char *vt = scalarName(t.e);
                if (!vt) return false;
                bfmt(o, "loop %s in %s%s(%s)%s { let %s: %s = %s[%s];", i, sortedItems ? "sorted(" : "",
                     "keys", c, sortedItems ? ")" : "", x, vt, c, i);
                return o->ok;
            }
        }
        return false;
    } else {
        return false;
    }
    return o->ok;
}

/* whether tokens from r0 hold a comma at the top level */
static bool tupleComma(int r0) {
    int d = 0;
    for (int j = r0; j < g_ntk; j++) {
        if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
        else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
        else if (d == 0 && tIs(j, ",")) return true;
    }
    return false;
}

/* a statement of one unit, Python's, in Aether's words */
static bool xSimple(PBuf *o, int s) {
    if (!lexLines(s, g_ue[s])) return false;
    g_curFn = g_fnOf[s];
    if (g_ntk == 0) return false;
    if (tIs(0, "pass") && g_ntk == 1) return true;
    if ((tIs(0, "continue") || tIs(0, "break")) && g_ntk == 1) {
        bfmt(o, "%.*s;", g_tk[0].n, g_tk[0].s);
        return true;
    }
    if (tIs(0, "return")) {
        if (g_ntk == 1) {
            bput(o, "ret;");
            return true;
        }
        char v[1400];
        PT t;
        int p;
        g_pos = 1;
        if (!xE(v, sizeof(v), &t, &p) || !atEnd()) return false;
        for (int i = 0; i < g_nfn; i++)
            if (g_fns[i].line == g_curFn && g_fns[i].hasRet && g_fns[i].ret.k == Y_REAL && t.k == Y_INT)
                toReal(v, sizeof(v), &p);
        bfmt(o, "ret %s;", v);
        return true;
    }
    if (tIs(0, "print") && tIs(1, "(")) {
        g_pos = 0;
        return xPrint(o, s) && atEnd();
    }
    /* `xs.append(v)` */
    if (g_tk[0].k == P_ID && tIs(1, ".") && tIs(2, "append") && tIs(3, "(") && closeOf(3) == g_ntk - 1) {
        PVar *v = varFind(g_tk[0].s, g_tk[0].n);
        if (!v || v->t.k != Y_LIST) return false;
        char x[1400];
        PT t;
        int p;
        if (!xRange(4, g_ntk - 1, x, sizeof(x), &t, &p)) return false;
        if (v->t.e == Y_REAL && t.k == Y_INT) toReal(x, sizeof(x), &p);
        else if (v->t.e != t.k) return false;
        bfmt(o, "%.*s = %.*s + [%s];", g_tk[0].n, g_tk[0].s, g_tk[0].n, g_tk[0].s, x);
        return true;
    }
    /* `m.setdefault(k, []).append(v)`: "write `m[k] = v;`" only, which lost
     * the list (a model tester's Python series, round 1231's program walked
     * ahead). The list read with an empty default and one more item. */
    if (g_tk[0].k == P_ID && tIs(1, ".") && tIs(2, "setdefault") && tIs(3, "(")) {
        int c1 = closeOf(3), comma = -1, d = 0;
        for (int j = 4; c1 > 4 && j < c1; j++) {
            if (tIs(j, "(") || tIs(j, "[")) d++;
            else if (tIs(j, ")") || tIs(j, "]")) d--;
            else if (d == 0 && tIs(j, ",")) { comma = j; break; }
        }
        if (comma > 4 && comma + 3 == c1 && tIs(comma + 1, "[") && tIs(comma + 2, "]") && tIs(c1 + 1, ".") &&
            tIs(c1 + 2, "append") && tIs(c1 + 3, "(") && closeOf(c1 + 3) == g_ntk - 1 && c1 + 4 < g_ntk - 1) {
            char k[600], x[1400];
            PT kt, xt;
            int kp, xp;
            if (!xRange(4, comma, k, sizeof(k), &kt, &kp) || !xRange(c1 + 4, g_ntk - 1, x, sizeof(x), &xt, &xp))
                return false;
            bfmt(o, "%.*s[%s] = get(%.*s, %s, []) + [%s];", g_tk[0].n, g_tk[0].s, k, g_tk[0].n, g_tk[0].s, k, x);
            return true;
        }
    }
    /* `x op= e`, `m[k] op= e` */
    {
        int op = -1, d = 0;
        for (int j = 0; j < g_ntk; j++) {
            if (tIs(j, "(") || tIs(j, "[")) d++;
            else if (tIs(j, ")") || tIs(j, "]")) d--;
            else if (d == 0 && (tIs(j, "+=") || tIs(j, "-=") || tIs(j, "*=") || tIs(j, "/=") || tIs(j, "//=") ||
                                tIs(j, "%="))) {
                op = j;
                break;
            }
        }
        if (op > 0) {
            char lv[1400], r[1400];
            PT lt, rt;
            int lp, rp;
            if (!xRange(0, op, lv, sizeof(lv), &lt, &lp)) return false;
            g_pos = op + 1;
            if (!xE(r, sizeof(r), &rt, &rp) || !atEnd()) return false;
            char o2[4];
            snprintf(o2, sizeof(o2), "%.*s", g_tk[op].n - 1, g_tk[op].s);
            char sum[2900];
            PT st;
            int sp;
            char lv2[1400];
            snprintf(lv2, sizeof(lv2), "%s", lv);
            if (!combine(o2, lv2, lt, PR_ATOM, r, rt, rp, sum, sizeof(sum), &st, &sp)) return false;
            if (st.k != lt.k) return false;
            bfmt(o, "%s = %s;", lv, sum);
            return true;
        }
    }
    /* `a, b = e1, e2`, and `let (a, b) = e1, e2` mended part way (a model
     * tester's round 982) */
    {
        int n1 = -1, n2 = -1, r0 = -1;
        if (g_tk[0].k == P_ID && tIs(1, ",") && g_tk[2].k == P_ID && tIs(3, "=")) n1 = 0, n2 = 2, r0 = 4;
        else if (tIs(0, "let") && tIs(1, "(") && g_tk[2].k == P_ID && tIs(3, ",") && g_tk[4].k == P_ID &&
                 tIs(5, ")") && tIs(6, "="))
            n1 = 2, n2 = 4, r0 = 7;
        if (r0 > 0) {
            int d = 0, comma = -1;
            for (int j = r0; j < g_ntk; j++) {
                if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
                else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
                else if (d == 0 && tIs(j, ",")) {
                    if (comma >= 0) return false;
                    comma = j;
                }
            }
            if (comma < 0 && r0 != 7) return false;
        }
        if (r0 > 0 && !(r0 == 7 && !tupleComma(r0))) {
            int d = 0, comma = -1;
            for (int j = r0; j < g_ntk; j++) {
                if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
                else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
                else if (d == 0 && tIs(j, ",")) comma = j;
            }
            const char *names[2] = {g_tk[n1].s, g_tk[n2].s};
            int lens[2] = {g_tk[n1].n, g_tk[n2].n};
            int ra[2] = {r0, comma + 1}, rb[2] = {comma, g_ntk};
            for (int k = 0; k < 2; k++) {
                char x[1400];
                PT t;
                int p;
                if (!xRange(ra[k], rb[k], x, sizeof(x), &t, &p)) return false;
                PVar *v = varFind(names[k], lens[k]);
                bool decl = r0 == 7 || !v || v->decl == s;
                char tb[48];
                const char *tn = typeName(t, tb, sizeof(tb));
                if (decl && !tn) return false;
                if (decl) bfmt(o, "%slet %.*s: %s = %s;", k ? " " : "", lens[k], names[k], tn, x);
                else bfmt(o, "%s%.*s = %s;", k ? " " : "", lens[k], names[k], x);
            }
            return true;
        }
    }
    /* `let region: Text = parts[0].strip()` */
    if (tIs(0, "let") && g_tk[1].k == P_ID && tIs(2, ":")) {
        int eq = 3;
        while (eq < g_ntk && !tIs(eq, "=")) eq++;
        if (eq >= g_ntk || eq == 3) return false;
        const char *ta = g_tk[3].s, *tb = g_tk[eq].s;
        trim(&ta, &tb);
        PT dt = aetherType(ta, tb);
        char x[1400];
        PT t;
        int p;
        g_pos = eq + 1;
        if (!xE(x, sizeof(x), &t, &p)) return false;
        eat(";");
        if (!atEnd()) return false;
        if (dt.k == Y_REAL && t.k == Y_INT) toReal(x, sizeof(x), &p);
        else if (dt.k == Y_UNK || dt.k != t.k || ((dt.k == Y_LIST || dt.k == Y_MAP) && t.e != Y_UNK && dt.e != t.e))
            return false;
        bfmt(o, "let %.*s: %.*s = %s;", g_tk[1].n, g_tk[1].s, (int)(tb - ta), ta, x);
        return true;
    }
    /* `let (qty, qtyOk) = try_parse_int(parts[2].strip())` */
    if (tIs(0, "let") && tIs(1, "(") && g_tk[2].k == P_ID && tIs(3, ",") && g_tk[4].k == P_ID && tIs(5, ")") &&
        tIs(6, "=") && (tIs(7, "try_parse_int") || tIs(7, "try_parse_real")) && tIs(8, "(")) {
        int close = closeOf(8);
        if (close < 0 || (close != g_ntk - 1 && !(close == g_ntk - 2 && tIs(g_ntk - 1, ";")))) return false;
        char x[1400];
        PT t;
        int p;
        if (!xRange(9, close, x, sizeof(x), &t, &p) || t.k != Y_TEXT) return false;
        bfmt(o, "let (%.*s, %.*s) = %.*s(%s);", g_tk[2].n, g_tk[2].s, g_tk[4].n, g_tk[4].s, g_tk[7].n, g_tk[7].s, x);
        return true;
    }
    /* `x = e`, `m[k] = e` */
    {
        int eq = -1, d = 0;
        for (int j = 0; j < g_ntk; j++) {
            if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
            else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
            else if (d == 0 && tIs(j, "=")) {
                eq = j;
                break;
            }
        }
        if (eq == 1 && g_tk[0].k == P_ID) {
            char name[40];
            tokText(0, name, sizeof(name));
            PVar *v = varFind(name, (int)strlen(name));
            bool decl = !v || v->decl == s || (v->fn != g_curFn);
            if ((tIs(2, "max") || tIs(2, "min")) && tIs(3, "(") && tIs(5, ",") && tIs(6, "key")) {
                g_pos = 2;
                return xBestKey(o, name, decl);
            }
            /* `avg = {n: totals[n] / counts[n] for n in totals}` and `xs = [e for
             * x in c if f]`: "a map literal is `{"key": value, ...}`" only (a
             * model tester's Python series, round 1231's program walked ahead).
             * An empty one filled by a loop. */
            /* `honors = sorted(n for n in scores if all(x >= 90 for x in
             * scores[n]))`: no hint at all, "expected ')' to close argument
             * list" (the same series' program walked ahead) */
            int lb = 2, rb = g_ntk - 1;
            bool sortIt = false, bare = false;
            if (tIs(2, "sorted") && tIs(3, "(") && closeOf(3) == g_ntk - 1) {
                sortIt = true;
                if (tIs(4, "[") && closeOf(4) == g_ntk - 2) {
                    lb = 4;
                    rb = g_ntk - 2;
                } else {
                    lb = 3;
                    bare = true;
                }
            }
            if ((tIs(lb, "{") || tIs(lb, "[") || bare) && closeOf(lb) == rb && !(sortIt && tIs(lb, "{"))) {
                bool dict = tIs(lb, "{");
                int fr = -1, colon = -1, cond = -1, dd = 0;
                for (int j = lb + 1; j < rb; j++) {
                    if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) dd++;
                    else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) dd--;
                    else if (dd == 0 && fr < 0 && dict && colon < 0 && tIs(j, ":")) colon = j;
                    else if (dd == 0 && fr < 0 && tIs(j, "for")) fr = j;
                    else if (dd == 0 && fr > 0 && cond < 0 && tIs(j, "if")) cond = j;
                }
                if (fr > lb + 1 && g_tk[fr + 1].k == P_ID && tIs(fr + 2, "in") &&
                    (!dict || (colon > lb + 1 && colon < fr))) {
                    int ce = cond > 0 ? cond : rb;
                    char coll[600];
                    PT ct;
                    int cp;
                    if (!xRange(fr + 3, ce, coll, sizeof(coll), &ct, &cp)) return false;
                    PT it;
                    if (ct.k == Y_MAP) it = mk(Y_TEXT);
                    else if (ct.k == Y_LIST && scalarName(ct.e)) it = mk(ct.e);
                    else if (ct.k == Y_TEXT) it = mk(Y_TEXT);
                    else return false;
                    char xn[40];
                    tokText(fr + 1, xn, sizeof(xn));
                    PVar *xv = varFind(xn, (int)strlen(xn));
                    PT saved = xv ? xv->t : mk(Y_UNK);
                    int savedN = g_nvar;
                    if (xv) xv->t = it;
                    else varSet(xn, (int)strlen(xn), it, g_curFn, s);
                    char kx[600] = "", vx[1400] = "", fx[600] = "", pre[900] = "";
                    PT kt = mk(Y_UNK), vt = mk(Y_UNK), ft = mk(Y_BOOL);
                    int kp, vp, fp;
                    bool ok = dict ? xRange(lb + 1, colon, kx, sizeof(kx), &kt, &kp) && kt.k == Y_TEXT &&
                                         xRange(colon + 1, fr, vx, sizeof(vx), &vt, &vp)
                                   : xRange(lb + 1, fr, vx, sizeof(vx), &vt, &vp);
                    /* `if all(p for y in ys)` / `if any(...)`: a flag set in a loop */
                    if (ok && cond > 0 && (tIs(cond + 1, "all") || tIs(cond + 1, "any")) && tIs(cond + 2, "(") &&
                        closeOf(cond + 2) == rb - 1) {
                        bool isAll = tIs(cond + 1, "all");
                        int f2 = -1, d2 = 0;
                        for (int j = cond + 3; j < rb - 1 && f2 < 0; j++) {
                            if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d2++;
                            else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d2--;
                            else if (d2 == 0 && tIs(j, "for")) f2 = j;
                        }
                        ok = f2 > cond + 3 && g_tk[f2 + 1].k == P_ID && tIs(f2 + 2, "in") && f2 + 3 < rb - 1;
                        char ys[600], yn[40], px[600], flag[24];
                        PT yt, pt;
                        int yp, pp;
                        if (ok) ok = xRange(f2 + 3, rb - 1, ys, sizeof(ys), &yt, &yp) && yt.k == Y_LIST &&
                                     scalarName(yt.e);
                        if (ok) {
                            tokText(f2 + 1, yn, sizeof(yn));
                            PVar *yv = varFind(yn, (int)strlen(yn));
                            PT ysaved = yv ? yv->t : mk(Y_UNK);
                            int ysavedN = g_nvar;
                            if (yv) yv->t = mk(yt.e);
                            else varSet(yn, (int)strlen(yn), mk(yt.e), g_curFn, s);
                            ok = xRange(cond + 3, f2, px, sizeof(px), &pt, &pp) && pt.k == Y_BOOL;
                            if (yv) yv->t = ysaved;
                            else g_nvar = ysavedN;
                        }
                        if (ok) ok = freshName(isAll ? "every" : "found", flag, sizeof(flag));
                        if (ok) {
                            char test[700];
                            if (isAll) negCmp(px, pp, test, sizeof(test));
                            else snprintf(test, sizeof(test), "%s", px);
                            snprintf(pre, sizeof(pre), "let %s: Bool = %s; loop %s in %s { if %s { %s = %s; } } ", flag,
                                     isAll ? "true" : "false", yn, ys, test, flag, isAll ? "false" : "true");
                            snprintf(fx, sizeof(fx), "%s", flag);
                        }
                    } else if (ok && cond > 0) {
                        ok = xRange(cond + 1, rb, fx, sizeof(fx), &ft, &fp) && ft.k == Y_BOOL;
                    }
                    if (xv) xv->t = saved;
                    else g_nvar = savedN;
                    const char *vn = ok ? scalarName(vt.k) : NULL;
                    if (!vn || (sortIt && vt.k == Y_BOOL)) return false;
                    char tb[48], lc[640];
                    snprintf(tb, sizeof(tb), dict ? "Map[Text, %s]" : "%s[]", vn);
                    snprintf(lc, sizeof(lc), ct.k == Y_MAP ? "keys(%s)" : "%s", coll);
                    /* sorted items that are the loop's own: the loop goes in order */
                    bool inOrder = sortIt && !strcmp(vx, xn);
                    if (inOrder) {
                        char tmp[700];
                        snprintf(tmp, sizeof(tmp), "sorted(%s)", lc);
                        snprintf(lc, sizeof(lc), "%s", tmp);
                    }
                    if (decl) bfmt(o, "let %s: %s = %s; ", name, tb, dict ? "{}" : "[]");
                    else bfmt(o, "%s = %s; ", name, dict ? "{}" : "[]");
                    bfmt(o, "loop %s in %s { %s", xn, lc, pre);
                    if (cond > 0) bfmt(o, "if %s { ", fx);
                    if (dict) bfmt(o, "%s[%s] = %s;", name, kx, vx);
                    else bfmt(o, "%s = %s + [%s];", name, name, vx);
                    bput(o, cond > 0 ? " } }" : " }");
                    if (sortIt && !inOrder) bfmt(o, " %s = sorted(%s);", name, name);
                    return o->ok;
                }
            }
            char x[1400];
            PT t;
            int p;
            g_pos = 2;
            if (!xE(x, sizeof(x), &t, &p) || !atEnd()) return false;
            if (decl) {
                PT dt = v ? v->t : t;
                if ((dt.k == Y_MAP || dt.k == Y_LIST) && dt.e == Y_UNK) return false;
                if (dt.k == Y_REAL && t.k == Y_INT) toReal(x, sizeof(x), &p);
                else if (dt.k != t.k) return false;
                char tb[48];
                const char *tn = typeName(dt, tb, sizeof(tb));
                if (!tn) return false;
                bfmt(o, "let %s: %s = %s;", name, tn, x);
            } else {
                if (v->t.k == Y_REAL && t.k == Y_INT) toReal(x, sizeof(x), &p);
                else if (v->t.k != t.k && !(t.k == Y_MAP || t.k == Y_LIST)) return false;
                bfmt(o, "%s = %s;", name, x);
            }
            return true;
        }
        if (eq > 1) {
            char lv[1400], x[1400];
            PT lt, t;
            int lp, p;
            if (!xRange(0, eq, lv, sizeof(lv), &lt, &lp)) return false;
            g_pos = eq + 1;
            if (!xE(x, sizeof(x), &t, &p) || !atEnd()) return false;
            if (lt.k == Y_REAL && t.k == Y_INT) toReal(x, sizeof(x), &p);
            else if (lt.k != t.k) return false;
            bfmt(o, "%s = %s;", lv, x);
            return true;
        }
    }
    /* a call of the program's own: `main()` */
    if (g_tk[0].k == P_ID && tIs(1, "(") && closeOf(1) == g_ntk - 1) {
        PFn *f = fnFind(g_tk[0].s, g_tk[0].n);
        if (!f) return false;
        char x[1400];
        PT t;
        int p;
        g_pos = 0;
        if (!xE(x, sizeof(x), &t, &p) || !atEnd()) return false;
        bfmt(o, "%s;", x);
        return true;
    }
    return false;
}

static bool isHead(int s, const char *w) {
    const char *a, *b;
    lineCode(s, &a, &b);
    return startsWord(a, b, w);
}

/* a `try:` around parses: `let (qty, qtyOk) = try_parse_int(...); if !qtyOk
 * { ... }`; *end is the except body's last line */
static bool xTry(PBuf *o, int s, int *end) {
    int body = nextUnit(s);
    if (!body || g_ind[body] <= g_ind[s]) return false;
    int ex = 0;
    char names[3][40], oks[3][48];
    int nn = 0;
    char lets[3][1500];
    for (int u = body; u && g_ind[u] > g_ind[s]; u = nextUnit(u)) {
        if (nn == 3) return false;
        if (!lexLines(u, g_ue[u])) return false;
        g_curFn = g_fnOf[u];
        if (!(g_tk[0].k == P_ID && tIs(1, "=") && (tIs(2, "int") || tIs(2, "float")) && tIs(3, "(") &&
              closeOf(3) == g_ntk - 1))
            return false;
        char arg[1400];
        PT t;
        int p;
        if (!xRange(4, g_ntk - 1, arg, sizeof(arg), &t, &p) || t.k != Y_TEXT) return false;
        tokText(0, names[nn], sizeof(names[nn]));
        PVar *v = varFind(names[nn], (int)strlen(names[nn]));
        if (v && v->decl && v->decl < u && v->fn == g_curFn) return false;
        char base[48];
        snprintf(base, sizeof(base), "%sOk", names[nn]);
        if (!freshName(base, oks[nn], sizeof(oks[nn]))) return false;
        snprintf(lets[nn], sizeof(lets[nn]), "let (%s, %s) = %s(%s);", names[nn], oks[nn],
                 tIs(2, "int") ? "try_parse_int" : "try_parse_real", arg);
        nn++;
        ex = nextUnit(u);
    }
    if (!nn || !ex || g_ind[ex] != g_ind[s] || !isHead(ex, "except") || !isOpener(ex)) return false;
    {
        const char *a, *b;
        lineCode(ex, &a, &b);
        if (!(hasText(a, b, "ValueError") || b - a == 7)) return false;
    }
    int after = nextUnit(ex);
    if (!after || g_ind[after] <= g_ind[ex]) return false;
    int last = blockEnd(ex);
    int nx = nextUnit(ex);
    for (int u = nx; u && u <= last; u = nextUnit(u))
        if (isHead(u, "except") || isHead(u, "else") || isHead(u, "finally")) return false;
    {
        int fol = 0;
        for (int l = last + 1; l <= g_nl; l++)
            if (g_us[l] == l) {
                fol = l;
                break;
            }
        if (fol && g_ind[fol] == g_ind[s] && (isHead(fol, "except") || isHead(fol, "else") || isHead(fol, "finally")))
            return false;
    }
    for (int i = 0; i < nn; i++) bfmt(o, "%s%s", i ? " " : "", lets[i]);
    bput(o, " if ");
    for (int i = 0; i < nn; i++) bfmt(o, "%s!%s", i ? " || " : "", oks[i]);
    bput(o, " { ");
    /* the except body's names are known now */
    for (int i = 0; i < nn; i++) {
        PVar *v = varFind(names[i], (int)strlen(names[i]));
        (void)v;
    }
    if (!xBlockStmts(o, after, last, 1)) return false;
    bput(o, " }");
    *end = last;
    return o->ok;
}

/* the units of lines from..to (a block's body, all at its indentation or
 * deeper) as statements on one line */
static bool xBlockStmts(PBuf *o, int from, int to, int depth) {
    if (depth > 3) return false;
    bool first = true;
    for (int u = from; u && u <= to;) {
        if (g_us[u] != u) {
            u++;
            continue;
        }
        if (!first) bput(o, " ");
        first = false;
        const char *a, *b;
        lineCode(u, &a, &b);
        if (isOpener(u) || (startsWord(a, b, "if") && !hasText(a, b, "__name__") && hasText(a, b, ":"))) {
            if (isHead(u, "try")) {
                int end;
                if (!xTry(o, u, &end)) return false;
                u = nextUnit(g_us[end]);
                if (!u) break;
                continue;
            }
            int kind;
            if (!xHead(o, u, &kind) || kind == 2 || kind == 3) return false;
            /* an inline body */
            if (!isOpener(u)) {
                int colon = -1, d = 0;
                for (int j = 0; j < g_ntk; j++) {
                    if (tIs(j, "(") || tIs(j, "[")) d++;
                    else if (tIs(j, ")") || tIs(j, "]")) d--;
                    else if (d == 0 && tIs(j, ":")) {
                        colon = j;
                        break;
                    }
                }
                (void)colon;
                return false;
            }
            int e = blockEnd(u);
            bput(o, " ");
            if (!xBlockStmts(o, nextUnit(u), e, depth + 1)) return false;
            bput(o, " }");
            /* elif / else of the same chain */
            int nu = nextUnit(g_us[e]);
            while (kind == 1 && nu && g_ind[nu] == g_ind[u] && (isHead(nu, "elif") || isHead(nu, "else"))) {
                int k2;
                bput(o, " ");
                /* `} else ...` joins: drop the `} ` the head writes */
                char hb[1600];
                PBuf h;
                binit(&h, hb, sizeof(hb));
                if (!xHead(&h, nu, &k2) || !h.ok) return false;
                bput(o, hb + 2);
                int e2 = blockEnd(nu);
                bput(o, " ");
                if (!xBlockStmts(o, nextUnit(nu), e2, depth + 1)) return false;
                bput(o, " }");
                e = e2;
                nu = nextUnit(g_us[e2]);
                if (k2 == 3) break;
            }
            /* drop the space before a closing that follows an opening */
            u = nextUnit(g_us[e]);
            if (!u) break;
            continue;
        }
        if (!xSimple(o, u)) return false;
        u = nextUnit(u);
    }
    return o->ok;
}

/* ---- the hint ---- */

/* the opener's whole block when it is short, or its head with the line its
 * `}` goes after */
static const char *blockHint(int s) {
    char out[2400];
    PBuf o;
    binit(&o, out, sizeof(out));
    int kind;
    /* a chain's `elif`/`else`: told from its `if` */
    if (isHead(s, "elif") || isHead(s, "else")) {
        for (int l = s - 1; l >= 1; l--) {
            if (g_us[l] != l) continue;
            if (g_ind[l] < g_ind[s]) return NULL;
            if (g_ind[l] == g_ind[s]) {
                if (isHead(l, "if")) {
                    s = l;
                    break;
                }
                if (!isHead(l, "elif") && !isHead(l, "else")) return NULL;
            }
        }
    }
    if (isHead(s, "elif") || isHead(s, "else")) return NULL;
    /* the chain: `if`, then its `elif`s and `else` */
    int heads[12], nh = 0;
    heads[nh++] = s;
    int e = blockEnd(s);
    if (isHead(s, "if")) {
        for (int nu = nextUnit(g_us[e]); nu && g_ind[nu] == g_ind[s] && (isHead(nu, "elif") || isHead(nu, "else"));
             nu = nextUnit(g_us[e])) {
            if (nh == 12) return NULL;
            heads[nh++] = nu;
            e = blockEnd(nu);
            if (isHead(nu, "else")) break;
        }
    }
    /* whole, when short */
    {
        int units = 0;
        for (int u = s; u && u <= e; u = nextUnit(u)) units++;
        if (units <= 6) {
            bool ok = true;
            for (int h = 0; h < nh && ok; h++) {
                char hb[1600];
                PBuf hp;
                binit(&hp, hb, sizeof(hb));
                if (!xHead(&hp, heads[h], &kind) || !hp.ok) {
                    ok = false;
                    break;
                }
                bput(&o, h ? hb + 2 : hb);
                bput(&o, " ");
                int be = blockEnd(heads[h]);
                if (!isOpener(heads[h])) {
                    ok = false;
                    break;
                }
                if (!xBlockStmts(&o, nextUnit(heads[h]), be, 1)) ok = false;
                bput(&o, " } ");
            }
            if (ok && o.ok && o.u < 360) {
                while (o.u && o.s[o.u - 1] == ' ') o.s[--o.u] = '\0';
                return told(s, e, out);
            }
        }
    }
    /* the heads, and the `}` after the last */
    char extra[1200];
    PBuf xb;
    binit(&xb, extra, sizeof(extra));
    binit(&o, out, sizeof(out));
    for (int h = 0; h < nh; h++) {
        char hb[1600];
        PBuf hp;
        binit(&hp, hb, sizeof(hb));
        if (!xHead(&hp, heads[h], &kind) || !hp.ok || !isOpener(heads[h])) return NULL;
        if (h == 0) bput(&o, hb);
        else bfmt(&xb, ", line %d is `%s`", heads[h], hb);
    }
    if (!o.ok || !xb.ok) return NULL;
    snprintf(g_hint, sizeof(g_hint),
             "this is Python: Aether's blocks are in braces, not indentation, so in Aether the line is `%s`%s, "
             "with a `}` as a new line after line %d.",
             out, extra, e);
    return g_hint;
}

static const char *defHint(int s) {
    if (!lexLines(s, g_ue[s])) return NULL;
    char name[40];
    tokText(1, name, sizeof(name));
    PFn *f = fnFind(name, (int)strlen(name));
    if (!f) return NULL;
    int e = blockEnd(s);
    char out[1400];
    PBuf o;
    binit(&o, out, sizeof(out));
    bfmt(&o, "fn %s(", name);
    for (int i = 0; i < f->np; i++) {
        char tb[48];
        const char *tn = typeName(f->pt[i], tb, sizeof(tb));
        if (!tn) return NULL;
        bfmt(&o, "%s%s: %s", i ? ", " : "", f->pn[i], tn);
    }
    char rb[48];
    const char *rn = f->hasRet ? typeName(f->ret, rb, sizeof(rb)) : "Void";
    if (!rn) return NULL;
    bfmt(&o, ") -> %s {", rn);
    if (!o.ok) return NULL;
    snprintf(g_hint, sizeof(g_hint),
             "this is Python: Aether's blocks are in braces, not indentation, so in Aether the line is `%s`, "
             "with a `}` as a new line after line %d.",
             out, e);
    return g_hint;
}

/* whether unit s is a Python line, not one already in Aether's words */
static bool pyUnit(int s) {
    const char *a, *b;
    unitCode(s, &a, &b);
    /* `let region: Text = parts[0].strip()`, a head mended with Python's value */
    if (startsWord(a, b, "let")) return true;
    if (startsWith(a, b, "let (")) {
        /* `let (region, product) = parts[0].strip(), parts[1].strip()` */
        const char *eq = strstr(a, ") = ");
        if (eq && eq < b) {
            int d = 0;
            for (const char *c = eq + 4; c < b; c++) {
                if (*c == '"' || *c == '\'') {
                    c = skipLit(c, b) - 1;
                    continue;
                }
                if (*c == '(' || *c == '[' || *c == '{') d++;
                else if (*c == ')' || *c == ']' || *c == '}') d--;
                else if (*c == ',' && d == 0) return true;
            }
        }
        return false;
    }
    /* `loop region in sorted(totals) {`, a head mended with Python's words */
    if ((startsWord(a, b, "loop") || startsWord(a, b, "if")) && b[-1] == '{') return true;
    if (startsWord(a, b, "let") || startsWord(a, b, "fn") || startsWord(a, b, "loop")) return false;
    if (isOpener(s)) return true;
    return !aetherLine(a, b);
}

/* an Aether block's head, `loop line in sales {`, mended from Python's */
static bool aetherOpener(int s) {
    const char *a, *b;
    unitCode(s, &a, &b);
    return (b - a >= 2 && b[-1] == '{' && b[-2] == ' ' && !hasText(a, b, " = {")) || inlineHead(a, b);
}

/* the blocks opened with `{` whose `}` is missing: their indentation ends
 * at line end[i], and the next line is not a `}` at their own indentation;
 * those that end above unit s, or all of them at the end */
static int missingClosers(int s, bool all, int *opens, int *ends, int max) {
    int k = 0;
    /* only as many as the program's `{`s outnumber its `}`s: an Aether
     * program with a bracket deleted is not one whose `}`s are missing */
    int excess = 0;
    for (int l = 1; l <= g_nl; l++) {
        const char *a, *b;
        lineCode(l, &a, &b);
        for (const char *c = a; c < b; c++) {
            if (*c == '"' || *c == '\'') {
                c = skipLit(c, b) - 1;
                continue;
            }
            if (*c == '{') excess++;
            else if (*c == '}') excess--;
        }
    }
    if (excess <= 0) return 0;
    if (max > excess) max = excess;
    for (int o = 1; o <= g_nl && k < max; o++) {
        if (g_us[o] != o || !aetherOpener(o)) continue;
        int e = blockEnd(o);
        int u = nextUnit(g_us[e]);
        if (u) {
            const char *a, *b;
            lineCode(u, &a, &b);
            if (*a == '}' && g_ind[u] == g_ind[o]) continue;
        }
        /* Python's `else:` after it: told as `} else {` */
        if (u && g_ind[u] == g_ind[o] && isOpener(u) && (isHead(u, "else") || isHead(u, "elif"))) continue;
        /* all of those above unit s: the parser sees none of them */
        if (!all && e >= s) continue;
        opens[k] = o;
        ends[k] = e;
        k++;
    }
    /* by the line each goes after, the inner block's first */
    for (int i = 1; i < k; i++)
        for (int j = i; j > 0 && (ends[j] < ends[j - 1] ||
                                  (ends[j] == ends[j - 1] && g_ind[opens[j]] > g_ind[opens[j - 1]]));
             j--) {
            int t = ends[j];
            ends[j] = ends[j - 1];
            ends[j - 1] = t;
            t = opens[j];
            opens[j] = opens[j - 1];
            opens[j - 1] = t;
        }
    return k;
}

static const char *pyLineHint(int line);

/* the line's hint, and where the `}`s of blocks still open go: a line that
 * Python's indentation puts after a block mended to `{` with no `}` (a model
 * tester's round 981: `if len(parts) != 4 {` and the line after its body) */
static const char *pyLineHint(int line);

/* `totals[name] = totals.get(name, 0) + score`, then `counts[name] =
 * counts.get(name, 0) + 1` and two `setdefault(...).append(...)` lines: each
 * stopped the parser in turn, one round a line (a model tester's Python
 * series, round 1231's program walked ahead). After a one-line statement told
 * in Aether, the next statements of its block that are Python are told too. */
static const char *pyNextLines(int s, const char *h) {
    static const char kOne[] = "this is Python: in Aether the line is `";
    if (!h || strncmp(h, kOne, sizeof(kOne) - 1) != 0 || isOpener(s)) return h;
    char first[sizeof(g_hint)];
    snprintf(first, sizeof(first), "%s", h);
    int lines[3], k = 0;
    char said[3][400];
    for (int u = nextUnit(s); u && k < 3 && g_ind[u] == g_ind[s] && !isOpener(u); u = nextUnit(u)) {
        const char *hu = pyLineHint(u);
        if (!hu) break; /* Aether already, or not read: told no further */
        if (strncmp(hu, kOne, sizeof(kOne) - 1) != 0) break;
        const char *a = hu + sizeof(kOne) - 1, *e = strstr(a, "`.");
        if (!e || e - a >= (long)sizeof(said[0]) || e[2] != '\0') break;
        snprintf(said[k], sizeof(said[k]), "%.*s", (int)(e - a), a);
        lines[k++] = u;
    }
    snprintf(g_hint, sizeof(g_hint), "%s", first);
    if (!k) return g_hint;
    char tail[1400];
    PBuf o;
    binit(&o, tail, sizeof(tail));
    if (k == 1)
        bfmt(&o, " Line %d is Python too: in Aether it is `%s`.", lines[0], said[0]);
    else {
        bput(&o, " Lines ");
        for (int i = 0; i < k; i++) bfmt(&o, "%s%d", i == 0 ? "" : (i == k - 1 ? " and " : ", "), lines[i]);
        bput(&o, " are Python too: in Aether they are ");
        for (int i = 0; i < k; i++) bfmt(&o, "%s`%s`", i == 0 ? "" : (i == k - 1 ? " and " : ", "), said[i]);
        bput(&o, ".");
    }
    if (o.ok && strlen(first) + strlen(tail) < sizeof(g_hint))
        snprintf(g_hint, sizeof(g_hint), "%s%s", first, tail);
    return g_hint;
}

static const char *pyHint(int line, bool closers) {
    const char *src = aetherGetLastSource();
    if (!src || line <= 0 || !looksLikePython(src)) return NULL;
    g_src = src;
    if (!buildUnits() || line > g_nl + 1) return NULL;
    markFunctions();
    int s = line <= g_nl ? g_us[line] : 0;
    bool eof = false;
    if (!s) {
        for (int l = line + 1; l <= g_nl; l++)
            if (g_us[l]) return NULL;
        for (int l = line <= g_nl ? line : g_nl; l >= 1 && !s; l--) s = g_us[l];
        if (!s) return NULL;
        eof = true;
    } else if (!nextUnit(s)) {
        eof = true;
    }
    learnProgram();
    const char *h = line <= g_nl && g_us[line] ? pyLineHint(line) : NULL;
    if (!h && line <= g_nl && g_us[line] == line && isOpener(line) &&
        aetherPySortedLambdaHint(src, line, g_hint, sizeof(g_hint))) {
        size_t hl = strlen(g_hint);
        int e = blockEnd(line);
        if (e > line)
            snprintf(g_hint + hl, sizeof(g_hint) - hl, ", with a `}` as a new line after line %d.", e);
        h = g_hint;
    }
    if (!closers) return h;
    if (h && line <= g_nl && g_us[line] == line) h = pyNextLines(line, h);
    int opens[12], ends[12];
    int k = missingClosers(s, eof, opens, ends, 12);
    if (!k) return h;
    char tmp[sizeof(g_hint)];
    PBuf o;
    binit(&o, tmp, sizeof(tmp));
    if (h) bfmt(&o, "%s Aether's blocks close with `}`: ", h);
    else bput(&o, "this is Python: Aether's blocks close with `}`, not indentation: ");
    for (int i = 0; i < k; i++)
        bfmt(&o, "%sa `}` as a new line after line %d closes line %d's block", i == 0 ? "" : (i == k - 1 ? (k == 2 ? " and " : ", and ") : ", "),
             ends[i], opens[i]);
    bput(&o, ".");
    if (!o.ok) return h;
    snprintf(g_hint, sizeof(g_hint), "%s", tmp);
    return g_hint;
}

static const char *pyLineHint(int line) {
    int s = g_us[line];
    if (!s || !pyUnit(s)) return NULL;
    g_curUnit = s;
    g_curFn = g_fnOf[s];
    const char *a, *b;
    lineCode(s, &a, &b);
    if (startsWord(a, b, "import") || startsWord(a, b, "from"))
        return leaveOut(s, g_ue[s], "Aether's builtins need no import");
    /* `if __name__ == "__main__":` and its `main()` */
    if (startsWord(a, b, "if") && hasText(a, b, "__name__")) {
        int e = isOpener(s) ? blockEnd(s) : g_ue[s];
        const char *x, *y;
        int body = isOpener(s) ? nextUnit(s) : s;
        if (!body) return NULL;
        lineCode(body, &x, &y);
        if (body != s && nextUnit(body) && nextUnit(body) <= e) return NULL;
        const char *call = body == s ? strchr(a, ':') : x;
        if (!call || body == s) {
            if (!call) return NULL;
            call++;
            while (*call == ' ') call++;
        }
        const char *ce = y;
        if (body == s) ce = b;
        if (ce - call < 3 || ce[-1] != ')') return NULL;
        char out[200];
        snprintf(out, sizeof(out), "%.*s;", (int)(ce - call), call);
        return told(s, e, out);
    }
    if (startsWord(a, b, "def")) return defHint(s);
    if (startsWord(a, b, "try")) {
        char out[2400];
        PBuf o;
        binit(&o, out, sizeof(out));
        int end;
        if (!xTry(&o, s, &end)) return NULL;
        return told(s, end, out);
    }
    if (startsWord(a, b, "except")) {
        for (int l = s - 1; l >= 1; l--) {
            if (g_us[l] != l || g_ind[l] > g_ind[s]) continue;
            if (g_ind[l] < g_ind[s] || !isHead(l, "try")) return NULL;
            char out[2400];
            PBuf o;
            binit(&o, out, sizeof(out));
            int end;
            if (!xTry(&o, l, &end)) return NULL;
            return told(l, end, out);
        }
        return NULL;
    }
    /* `loop region in sorted(totals) {` and `if len(parts) != 4 {`: the head
     * in Aether's words, with its `}` when that is missing (a model tester's
     * round 986) */
    if ((startsWord(a, b, "loop") || startsWord(a, b, "if")) && aetherOpener(s) && g_ue[s] == s) {
        if (!lexLines(s, s) || !tIs(g_ntk - 1, "{")) return NULL;
        char hb[1600], x[1400];
        PT t;
        int p;
        if (tIs(0, "loop") && g_tk[1].k == P_ID && tIs(2, "in")) {
            for (int j = 3; j < g_ntk - 1; j++)
                if (tIs(j, "..")) return NULL;
            if (!xRange(3, g_ntk - 1, x, sizeof(x), &t, &p)) return NULL;
            if (t.k == Y_MAP) {
                char k[1500];
                snprintf(k, sizeof(k), "keys(%s)", x);
                snprintf(x, sizeof(x), "%s", k);
            } else if (t.k != Y_LIST && t.k != Y_TEXT) {
                return NULL;
            }
            snprintf(hb, sizeof(hb), "loop %.*s in %s {", g_tk[1].n, g_tk[1].s, x);
        } else {
            if (!xRange(1, g_ntk - 1, x, sizeof(x), &t, &p) || t.k != Y_BOOL) return NULL;
            snprintf(hb, sizeof(hb), "%s %s {", tIs(0, "loop") ? "loop" : "if", x);
        }
        /* the line as written already */
        const char *x0 = a, *y0 = hb;
        for (;;) {
            while (x0 < b && isspace((unsigned char)*x0)) x0++;
            while (*y0 && isspace((unsigned char)*y0)) y0++;
            if (x0 >= b || !*y0 || *x0 != *y0) break;
            x0++;
            y0++;
        }
        if (x0 >= b && !*y0) return NULL;
        int e = blockEnd(s);
        int u = nextUnit(g_us[e]);
        const char *ua = "", *ub = "";
        if (u) lineCode(u, &ua, &ub);
        bool closed = u && ((*ua == '}' && g_ind[u] == g_ind[s]) ||
                            (g_ind[u] == g_ind[s] && isOpener(u) && (isHead(u, "else") || isHead(u, "elif"))));
        if (closed) return told(s, s, hb);
        snprintf(g_hint, sizeof(g_hint), "this is Python: in Aether the line is `%s`, with a `}` as a new line after line %d.",
                 hb, e);
        return g_hint;
    }
    /* `else:` after an `if` already mended to `if c {` with no `}` (a model
     * tester's round 409): `} else {` */
    if ((isHead(s, "else") || isHead(s, "elif")) && isOpener(s)) {
        int pr = 0;
        for (int l = s - 1; l >= 1; l--) {
            if (g_us[l] != l || g_ind[l] > g_ind[s]) continue;
            if (g_ind[l] == g_ind[s]) pr = l;
            break;
        }
        if (pr && aetherOpener(pr)) {
            char hb[1600];
            PBuf h;
            binit(&h, hb, sizeof(hb));
            int kind;
            if (!xHead(&h, s, &kind) || !h.ok) return NULL;
            int e = blockEnd(s);
            int u = nextUnit(g_us[e]);
            const char *x = "", *y = "";
            if (u) lineCode(u, &x, &y);
            if (u && *x == '}' && g_ind[u] == g_ind[s]) return told(s, g_ue[s], hb);
            snprintf(g_hint, sizeof(g_hint),
                     "this is Python: Aether's blocks are in braces, not indentation, so in Aether the line is `%s`, "
                     "with a `}` as a new line after line %d.",
                     hb, e);
            return g_hint;
        }
    }
    if (isOpener(s) || ((startsWord(a, b, "if") || startsWord(a, b, "for") || startsWord(a, b, "while")) &&
                        hasText(a, b, ":")))
        return blockHint(s);
    char out[2400];
    PBuf o;
    binit(&o, out, sizeof(out));
    if (!xSimple(&o, s) || !o.ok) return NULL;
    if (!o.u) return leaveOut(s, g_ue[s], "`pass` does nothing");
    {
        /* the line as written already: the error is not its words */
        const char *ua, *ub;
        unitCode(s, &ua, &ub);
        const char *x = ua, *y = out;
        for (;;) {
            while (x < ub && isspace((unsigned char)*x)) x++;
            while (*y && isspace((unsigned char)*y)) y++;
            if (x >= ub || !*y || *x != *y) break;
            x++;
            y++;
        }
        if (x >= ub && (!*y || !strcmp(y, ";"))) return NULL;
    }
    return told(s, g_ue[s], out);
}

const char *aetherPyLineHint(int line) {
    hintLinesReset();
    const char *src = aetherGetLastSource();
    unsigned long sum = src ? srcSum(src) : 0;
    /* a second error on the line: its own hint, not the same words again */
    if (sum && sum == g_lastSum && line == g_lastLine) return NULL;
    const char *h = pyHint(line, true);
    g_src = NULL;
    if (h && !aetherStderrMuted()) {
        g_lastSum = sum;
        g_lastLine = line;
    }
    return h;
}

const char *aetherPyAssignHint(int line) {
    hintLinesReset();
    const char *h = pyHint(line, false);
    g_src = NULL;
    return h;
}
