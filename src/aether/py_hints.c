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
static PSCAL_THREAD_LOCAL char g_hint[4600];
/* the last unit's hint in parts, for the listing of a program's other lines: the lines it tells, their Aether
 * (or that they go, and why), and the line a `}` goes after, 0 for none */
typedef struct {
    int from, to, close;
    bool leave;
    char text[3000];
    char extra[700];
} PRes;
static PSCAL_THREAD_LOCAL PRes g_r;
static PSCAL_THREAD_LOCAL int g_nextL[3], g_nextK; /* the lines pyNextLines told */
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

/* a unit's code, from its first line's start to its last line's end; one whose bracket is
 * never closed goes to the program's end, where the last line can be no line at all */
static void unitCode(int s, const char **a, const char **b) {
    lineCode(s, a, b);
    for (int l = g_ue[s]; l > s; l--) {
        const char *x, *y;
        lineCode(l, &x, &y);
        if (y > x) {
            *b = y;
            return;
        }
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

enum { PY_P_ID = 1, PY_P_NUM, PY_P_STR, PY_P_OP, PY_P_END };
typedef struct {
    const char *s;
    int n, k, line;
    bool fstr;
} PTok;

#define PMAXT 1600
static PSCAL_THREAD_LOCAL PTok g_tk[PMAXT + 1];
static PSCAL_THREAD_LOCAL int g_ntk, g_pos;

static bool lexSpan(const char *a, const char *b, int line) {
    static const char *const ops3[] = {"**=", "//=", NULL};
    static const char *const ops2[] = {"==", "!=", "<=", ">=", "//", "**", "+=", "-=", "*=", "/=", "%=", "->", "..",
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
            t->k = PY_P_STR;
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
            t->k = PY_P_NUM;
            g_ntk++;
            c = e;
            continue;
        }
        if (wordCh(*c)) {
            const char *e = c;
            while (e < b && wordCh(*e)) e++;
            t->s = c;
            t->n = (int)(e - c);
            t->k = PY_P_ID;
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
        t->k = PY_P_OP;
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
    g_tk[g_ntk].k = PY_P_END;
    g_tk[g_ntk].s = "";
    g_tk[g_ntk].n = 0;
    return true;
}

/* lexes a span of text of its own (an f-string's `{...}`) */
static bool lexText(const char *a, const char *b) {
    g_ntk = 0;
    g_pos = 0;
    if (!lexSpan(a, b, 0)) return false;
    g_tk[g_ntk].k = PY_P_END;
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
static bool atK(int k) { return g_pos < g_ntk ? g_tk[g_pos].k == k : k == PY_P_END; }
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

enum { PY_Y_UNK, PY_Y_INT, PY_Y_REAL, PY_Y_TEXT, PY_Y_BOOL, PY_Y_LIST, PY_Y_MAP, PY_Y_NONE, PY_Y_REC };
typedef struct {
    int k, e; /* e: a list's element, a map's value */
    int ee;   /* a map's value that is a list, `Map[Text, Int[]]`: its element */
    int dd;   /* a map whose missing key reads as 0, `defaultdict(int)` or `Counter()`: each read is `get(m, k, 0)` */
    int ri;   /* a map of lists of records, `Map[Text, Entry[]]` (`ee` is `PY_Y_REC`): the record's index */
} PT;

static PT mk(int k) {
    PT t = {k, PY_Y_UNK, PY_Y_UNK, 0, 0};
    return t;
}

static PT mk2(int k, int e) {
    PT t = {k, e, PY_Y_UNK, 0, 0};
    return t;
}

/* the type of a map's value: `by_subject[subj]` of a `Map[Text, Int[]]` is an
 * `Int[]` (a model tester's Python series, round 1231's program walked ahead:
 * `for subj in sorted(by_subject):` had only the generic brace hint) */
static PT valT(PT m) {
    if (m.e == PY_Y_LIST && m.ee == PY_Y_REC) {
        PT l = mk2(PY_Y_LIST, PY_Y_REC);
        l.ee = m.ri;
        return l;
    }
    return m.e == PY_Y_LIST ? mk2(PY_Y_LIST, m.ee) : m.e == PY_Y_REC ? mk2(PY_Y_REC, m.ee) : mk(m.e);
}

static const char *scalarName(int k) {
    switch (k) {
        case PY_Y_INT: return "Int";
        case PY_Y_REAL: return "Real";
        case PY_Y_TEXT: return "Text";
        case PY_Y_BOOL: return "Bool";
        default: return NULL;
    }
}

/* A Python function that gives a tuple or `None`: in Aether it gives a record and a `Bool` (a model tester's
 * round 1386, `def parse(line):` with `return (user, action, ms)` and `return None`, was told `-> Void`). A
 * `PY_Y_REC` is one of these, its `e` the record's index; a list of them is `PY_Y_LIST` with `e` `PY_Y_REC` and `ee` the
 * index. */
typedef struct {
    int fn; /* the `def` line; -1 for a class */
    char tname[40];
    int nf;
    char f[8][32];
    PT ft[8];
    /* a Python class, `@dataclass class Student:` (a model tester's round 1388): a `type` with its methods */
    bool cls;
    int head, end;     /* its `class` line and its block's last line */
    char fdef[8][48];  /* a field's literal default, `0` */
    int fl[8];         /* a field's line */
    int nm;
    char mn[8][32];
    int ml[8];         /* a method's `def` line */
    PT mret[8];        /* its `-> float` */
    bool mprop[8];     /* `@property` */
    /* a function whose returns are `return None` and `return Result(...)` of a class: the class's index + 1, its value
       the class's and its `Bool` (a model tester's Python series, walked ahead of round 1482) */
    int of;
    /* a class with `def __init__(self, name):` over `self.name = name` and `self.loans = []`: its line, its
       parameters, and for each field the parameter it is set from (its index + 1), else its default (walked ahead
       of round 1484) */
    int init, npar;
    char par[8][32];
    PT part[8];
    int fpar[8];
} PRec;
static PSCAL_THREAD_LOCAL PRec g_rec[4];
static PSCAL_THREAD_LOCAL int g_nrec;
static PSCAL_THREAD_LOCAL bool g_recCall; /* a call of one may be told: `let (e, ok) = parse(line);` */

static int recIdx(int fn) {
    for (int i = 0; i < g_nrec; i++)
        if (!g_rec[i].cls && g_rec[i].fn == fn) return i;
    return -1;
}

static int classIdx(const char *s, int n) {
    for (int i = 0; i < g_nrec; i++)
        if (g_rec[i].cls && (int)strlen(g_rec[i].tname) == n && !strncmp(g_rec[i].tname, s, (size_t)n)) return i;
    return -1;
}

/* the class and method of a `def` line, or -1 */
static int methodAt(int s, int *mi) {
    for (int i = 0; i < g_nrec; i++)
        for (int j = 0; g_rec[i].cls && j < g_rec[i].nm; j++)
            if (g_rec[i].ml[j] == s) {
                *mi = j;
                return i;
            }
    return -1;
}

static const char *typeName(PT t, char *buf, size_t n) {
    if (t.k == PY_Y_REC && t.e >= 0 && t.e < g_nrec) return g_rec[t.e].tname;
    if (t.k == PY_Y_LIST && t.e == PY_Y_REC && t.ee >= 0 && t.ee < g_nrec) {
        snprintf(buf, n, "%s[]", g_rec[t.ee].tname);
        return buf;
    }
    if (t.k == PY_Y_MAP && t.e == PY_Y_REC && t.ee >= 0 && t.ee < g_nrec) {
        snprintf(buf, n, "Map[Text, %s]", g_rec[t.ee].tname);
        return buf;
    }
    if (t.k == PY_Y_MAP && t.e == PY_Y_LIST && scalarName(t.ee)) {
        snprintf(buf, n, "Map[Text, %s[]]", scalarName(t.ee));
        return buf;
    }
    if (t.k == PY_Y_MAP && t.e == PY_Y_LIST && t.ee == PY_Y_REC && t.ri >= 0 && t.ri < g_nrec) {
        snprintf(buf, n, "Map[Text, %s[]]", g_rec[t.ri].tname);
        return buf;
    }
    if (t.k == PY_Y_LIST || t.k == PY_Y_MAP) {
        const char *e = scalarName(t.e);
        if (!e) return NULL;
        if (t.k == PY_Y_LIST) snprintf(buf, n, "%s[]", e);
        else snprintf(buf, n, "Map[Text, %s]", e);
        return buf;
    }
    return scalarName(t.k);
}

static PT aetherType(const char *a, const char *b) {
    if (pscalStackLow()) return mk(PY_Y_UNK);
    trim(&a, &b);
    if (startsWith(a, b, "Map[Text,")) {
        PT v = aetherType(a + 9, b - 1);
        if (v.k == PY_Y_LIST && v.e >= PY_Y_INT && v.e <= PY_Y_BOOL) {
            PT m = mk2(PY_Y_MAP, PY_Y_LIST);
            m.ee = v.e;
            return m;
        }
        return v.k >= PY_Y_INT && v.k <= PY_Y_BOOL ? mk2(PY_Y_MAP, v.k) : mk(PY_Y_UNK);
    }
    if (b - a > 2 && b[-1] == ']' && b[-2] == '[') {
        PT e = aetherType(a, b - 2);
        return e.k >= PY_Y_INT && e.k <= PY_Y_BOOL ? mk2(PY_Y_LIST, e.k) : mk(PY_Y_UNK);
    }
    if (b - a == 3 && !strncmp(a, "Int", 3)) return mk(PY_Y_INT);
    if (b - a == 4 && !strncmp(a, "Real", 4)) return mk(PY_Y_REAL);
    if (b - a == 4 && !strncmp(a, "Text", 4)) return mk(PY_Y_TEXT);
    if (b - a == 4 && !strncmp(a, "Bool", 4)) return mk(PY_Y_BOOL);
    return mk(PY_Y_UNK);
}

typedef struct {
    char name[40];
    PT t;
    int fn;   /* the `def`/`fn` line it belongs to, 0 at the top */
    int decl; /* the unit that declares it: its first assignment or its `let` */
} PVar;

static PSCAL_THREAD_LOCAL PVar g_var[256];
/* reading the left side of an assignment: `m[k]` of a `defaultdict(int)` stays `m[k]`, not `get(m, k, 0)` */
static PSCAL_THREAD_LOCAL bool g_lval;
static PSCAL_THREAD_LOCAL int g_nvar;

typedef struct {
    char name[40];
    int line, np;
    char pn[8][32];
    PT pt[8];
    PT ret;
    bool aether, hasRet;
    int cls; /* a class's method: the class's index + 1 */
    int ntup; /* `return entries, bad` and no `None`: its parts (Aether's `-> (Entry[], Int)`), -1 when they differ,
                 -2 when it gives `None` as well (a record and a `Bool` then, or nothing told) */
    PT tup[4];
} PFn;

/* the top-level commas of tokens a..b, at most max; -1 when there are more */
static int topCommas(int a, int b, int *cs, int max) {
    int n = 0, d = 0;
    for (int j = a; j < b; j++) {
        if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
        else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
        else if (d == 0 && tIs(j, ",")) {
            if (n == max) return -1;
            cs[n++] = j;
        }
    }
    return n;
}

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

/* the item of a list of t */
static PT itemOf(PT t) { return t.e == PY_Y_REC ? mk2(PY_Y_REC, t.ee) : mk(t.e); }

/* a list of items of t */
static PT listOf(PT t) {
    PT l = mk2(PY_Y_LIST, t.k);
    if (t.k == PY_Y_REC) l.ee = t.e;
    return l;
}

/* a Python annotation's type: `str`, `list[int]`, `dict[str, float]`, a class's name */
static PT pyAnnType(const char *a, const char *b) {
    if (pscalStackLow()) return mk(PY_Y_UNK);
    while (a < b && (*a == ' ' || *a == '\t')) a++;
    while (b > a && (b[-1] == ' ' || b[-1] == '\t')) b--;
    size_t n = (size_t)(b - a);
    if (n >= 2 && (*a == '"' || *a == '\'') && b[-1] == *a) return pyAnnType(a + 1, b - 1);
    if (n == 3 && !strncmp(a, "str", 3)) return mk(PY_Y_TEXT);
    if (n == 3 && !strncmp(a, "int", 3)) return mk(PY_Y_INT);
    if (n == 5 && !strncmp(a, "float", 5)) return mk(PY_Y_REAL);
    if (n == 4 && !strncmp(a, "bool", 4)) return mk(PY_Y_BOOL);
    if (n == 4 && (!strncmp(a, "list", 4) || !strncmp(a, "List", 4))) return mk2(PY_Y_LIST, PY_Y_UNK);
    if (n == 4 && (!strncmp(a, "dict", 4) || !strncmp(a, "Dict", 4))) return mk2(PY_Y_MAP, PY_Y_UNK);
    if (n > 6 && (!strncmp(a, "list[", 5) || !strncmp(a, "List[", 5)) && b[-1] == ']') {
        PT e = pyAnnType(a + 5, b - 1);
        if (e.k >= PY_Y_INT && e.k <= PY_Y_BOOL) return mk2(PY_Y_LIST, e.k);
        if (e.k == PY_Y_REC) return listOf(e);
        return mk2(PY_Y_LIST, PY_Y_UNK);
    }
    if (n > 6 && (!strncmp(a, "dict[", 5) || !strncmp(a, "Dict[", 5)) && b[-1] == ']') {
        const char *c = memchr(a + 5, ',', (size_t)(b - 1 - (a + 5)));
        if (!c || pyAnnType(a + 5, c).k != PY_Y_TEXT) return mk2(PY_Y_MAP, PY_Y_UNK);
        PT v = pyAnnType(c + 1, b - 1);
        if (v.k >= PY_Y_INT && v.k <= PY_Y_BOOL) return mk2(PY_Y_MAP, v.k);
        if (v.k == PY_Y_LIST && v.e >= PY_Y_INT && v.e <= PY_Y_BOOL) {
            PT m = mk2(PY_Y_MAP, PY_Y_LIST);
            m.ee = v.e;
            return m;
        }
        if (v.k == PY_Y_REC) {
            PT m = mk2(PY_Y_MAP, PY_Y_REC);
            m.ee = v.e;
            return m;
        }
        return mk2(PY_Y_MAP, PY_Y_UNK);
    }
    int ci = classIdx(a, (int)n);
    if (ci >= 0) return mk2(PY_Y_REC, ci);
    return mk(PY_Y_UNK);
}

/* `ok`, the name of a record's `Bool`, or `eOk` when the function has an `ok` already */
static void recOk(const char *s, int n, char *out, size_t on) {
    PVar *v = varFindIn("ok", 2, g_curFn);
    if (v && v->fn == g_curFn) snprintf(out, on, "%.*sOk", n, s);
    else snprintf(out, on, "ok");
}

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
    if (v->t.k == PY_Y_UNK || ((v->t.k == PY_Y_LIST || v->t.k == PY_Y_MAP) && v->t.e == PY_Y_UNK && t.k == v->t.k)) v->t = t;
    /* a map of lists whose item a later pass learned */
    else if (v->t.k == PY_Y_MAP && v->t.e == PY_Y_LIST && v->t.ee == PY_Y_UNK && t.k == PY_Y_MAP && t.e == PY_Y_LIST) v->t = t;
    return v;
}

static PFn *fnFind(const char *s, int n) {
    for (int i = 0; i < g_nfn; i++)
        if (!g_fns[i].cls && (int)strlen(g_fns[i].name) == n && !strncmp(g_fns[i].name, s, (size_t)n))
            return &g_fns[i];
    return NULL;
}

static PFn *fnAtLine(int s) {
    for (int i = 0; i < g_nfn; i++)
        if (g_fns[i].line == s) return &g_fns[i];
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

static PSCAL_THREAD_LOCAL bool g_sTop;        /* a statement told alone: it may need a type of its own */
static PSCAL_THREAD_LOCAL bool g_assignOnly;  /* the parser asks for one `a, b = ...` line, which has its own hint */
static PSCAL_THREAD_LOCAL char g_genCnt[24];   /* a generator's count, for `mean(x for x in xs)` */
static PSCAL_THREAD_LOCAL char g_sExtra[400];  /* that type, `with type Keyed { ... } before line 44` */
static PSCAL_THREAD_LOCAL char g_sWhy[200];    /* why the line is what it is, for the error line's own head */
static PSCAL_THREAD_LOCAL bool g_preOn;       /* an `if` head may have statements before it */
static PSCAL_THREAD_LOCAL char g_pre[1500];   /* those statements */
static bool genLoop(PBuf *o, int a, int b, const char *acc, int kind, PT *accT);
static bool tupleComma(int r0);

/* the `for` of a generator in tokens a..b, `x * 2 for x in xs if x > 0`, or -1 */
static int genFor(int a, int b) {
    int d = 0;
    for (int j = a; j < b; j++) {
        if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
        else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
        else if (d == 0 && tIs(j, "for"))
            return j > a && g_tk[j + 1].k == PY_P_ID &&
                           (tIs(j + 2, "in") || (tIs(j + 2, ",") && g_tk[j + 3].k == PY_P_ID && tIs(j + 4, "in")))
                       ? j
                       : -1;
    }
    return -1;
}

/* the record `Counter.most_common(n)` gives, `type Pair { key: Text; n: Int; }`, made once; its index or -1
 * (walked ahead of round 1484) */
static int pairRec(void) {
    for (int i = 0; i < g_nrec; i++)
        if (g_rec[i].fn == -2) return i;
    if (g_nrec >= 4) return -1;
    char nm[40];
    if (!freshName("Pair", nm, sizeof(nm))) return -1;
    PRec *r = &g_rec[g_nrec];
    memset(r, 0, sizeof(*r));
    r->fn = -2;
    r->head = r->end = -1;
    snprintf(r->tname, sizeof(r->tname), "%s", nm);
    r->nf = 2;
    snprintf(r->f[0], 32, "key");
    snprintf(r->f[1], 32, "n");
    r->ft[0] = mk(PY_Y_TEXT);
    r->ft[1] = mk(PY_Y_INT);
    r->fl[0] = r->fl[1] = -1;
    return g_nrec++;
}

/* whether the block around unit u, not its function, ends before unit at: a name it declares is gone there in
 * Aether, `let (r, ok) = parse(line);` in a loop before `loop r in rs` (walked ahead of round 1482) */
static bool blockGoneAt(int u, int at) {
    for (int w = u - 1; w > 0; w--) {
        if (g_us[w] != w || g_ind[w] >= g_ind[u]) continue;
        const char *a, *b;
        lineCode(w, &a, &b);
        if (a >= b) continue;
        return w != g_fnOf[u] && isOpener(w) && blockEnd(w) < at;
    }
    return false;
}

/* whether a name is free for a new loop's variable at the unit being told: no parameter or variable of the
 * function, and no loop of it around the unit */
static bool nameFreeAt(const char *nm, int nl) {
    int fnl = g_curFn;
    for (int i = 0; i < g_nfn; i++)
        if (g_fns[i].line == fnl && fnl)
            for (int k = 0; k < g_fns[i].np; k++)
                if ((int)strlen(g_fns[i].pn[k]) == nl && !strncmp(g_fns[i].pn[k], nm, (size_t)nl)) return false;
    for (int u = 1; u <= g_nl; u++) {
        if (g_us[u] != u || g_fnOf[u] != fnl || u == fnl) continue;
        const char *a, *b;
        lineCode(u, &a, &b);
        if (startsWord(a, b, "for")) {
            const char *p = a + 3;
            while (p < b && *p == ' ') p++;
            if (b - p > nl && !strncmp(p, nm, (size_t)nl) && !(isalnum((unsigned char)p[nl]) || p[nl] == '_')) {
                if (g_curUnit >= u && g_curUnit <= blockEnd(u)) return false;
                continue;
            }
        }
        /* `nm = ...`, `nm, b = ...`, `a, nm = ...` */
        for (const char *p = a; p + nl <= b; p++) {
            if (strncmp(p, nm, (size_t)nl) || (p > a && (isalnum((unsigned char)p[-1]) || p[-1] == '_' || p[-1] == '.')))
                continue;
            const char *q = p + nl;
            if (q < b && (isalnum((unsigned char)*q) || *q == '_')) continue;
            /* the first `=` outside a text and outside brackets: `f"{b}={n}"` and `enumerate(xs, start=1)` assign
               nothing (walked ahead of round 1484) */
            const char *e = NULL;
            int zd = 0;
            for (const char *z = a; z < b && !e; z++) {
                if (*z == '"' || *z == '\'') {
                    const char *zq = memchr(z + 1, *z, (size_t)(b - z - 1));
                    if (!zq) break;
                    if (p > z && p < zq) {
                        e = NULL;
                        break;
                    }
                    z = zq;
                } else if (*z == '(' || *z == '[' || *z == '{') {
                    zd++;
                } else if (*z == ')' || *z == ']' || *z == '}') {
                    zd--;
                } else if (*z == '=' && zd == 0) {
                    e = z;
                }
            }
            if (!e || p > e || (e + 1 < b && e[1] == '=') || (e > a && strchr("!<>", e[-1]))) continue;
            if (blockGoneAt(u, g_curUnit)) continue;
            return false;
        }
    }
    return true;
}

/* a helper's name for the unit being told, numbered by the earlier lines of its function holding both texts, so two
 * lines' `parts` are `parts` and `parts2` (walked ahead of round 1484) */
static bool unitName(const char *base, const char *t1, const char *t2, char *out, size_t n) {
    int k = 0;
    for (int u = 1; u < g_curUnit && u <= g_nl; u++) {
        if (g_us[u] != u || g_fnOf[u] != g_curFn) continue;
        const char *a, *b;
        lineCode(u, &a, &b);
        size_t l1 = strlen(t1), l2 = strlen(t2);
        bool h1 = false, h2 = !l2;
        for (const char *p = a; p + l1 <= b && !h1; p++) h1 = !strncmp(p, t1, l1);
        for (const char *p = a; l2 && p + l2 <= b && !h2; p++) h2 = !strncmp(p, t2, l2);
        if (h1 && h2) k++;
    }
    char nb[40];
    if (k) snprintf(nb, sizeof(nb), "%s%d", base, k + 1);
    else snprintf(nb, sizeof(nb), "%s", base);
    return freshName(nb, out, n);
}

/* the name of a list of numbers' texts, `errorsTexts` for `errors`, `loansTexts` for `members["ann"].loans`,
 * numbered by the earlier lines of the function that show the same list, `{errors}` or a `print` ending with it, so
 * two such lines' names differ (walked ahead of round 1484) */
static bool textsName(const char *v, char *out, size_t n) {
    size_t l = strlen(v), k = l;
    while (k > 0 && (isalnum((unsigned char)v[k - 1]) || v[k - 1] == '_')) k--;
    char base[48];
    if (k == l || l - k >= 30 || isdigit((unsigned char)v[k]) || (k > 0 && v[k - 1] != '.'))
        snprintf(base, sizeof(base), "shownTexts");
    else
        snprintf(base, sizeof(base), "%.*sTexts", (int)(l - k), v + k);
    int cnt = 0;
    for (int u = 1; u < g_curUnit && u <= g_nl; u++) {
        if (g_us[u] != u || g_fnOf[u] != g_curFn) continue;
        const char *a, *b;
        lineCode(u, &a, &b);
        bool pr = startsWith(a, b, "print(");
        bool hit = false;
        for (const char *p = a; p + l + 2 <= b && !hit; p++) {
            if (strncmp(p + 1, v, l)) continue;
            char c0 = *p, c1 = p[1 + l];
            hit = (c0 == '{' && c1 == '}') || (pr && (c0 == ' ' || c0 == '(' || c0 == ',') && c1 == ')');
        }
        if (hit) cnt++;
    }
    char nb[48];
    if (cnt) snprintf(nb, sizeof(nb), "%s%d", base, cnt + 1);
    else snprintf(nb, sizeof(nb), "%s", base);
    return freshName(nb, out, n);
}

/* precedence of a written Aether expression, for parentheses */
enum { PR_TERN = 10, PR_OR = 30, PR_AND = 40, PR_NOT = 50, PR_CMP = 60, PR_ADD = 70, PR_MUL = 80, PR_UN = 90,
       PR_ATOM = 100 };

/* the test that fails a Python `all(p ...)`: `x >= 90` as `x < 90`, else `!(p)` */
static void negCmp(const char *x, int xp, char *out, size_t n) {
    if (pscalStackLow()) {
        snprintf(out, n, "!(%s)", x);
        return;
    }
    static const char *const ops[][2] = {{" >= ", " < "}, {" <= ", " > "}, {" == ", " != "},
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
    else if (xp == PR_AND && !strchr(x, '"') && !strchr(x, '(') && strstr(x, " && ") &&
             !strstr(strstr(x, " && ") + 4, " && ") && !strstr(x, " || ")) {
        /* `0 <= s && s <= 100` fails as `0 > s || s > 100` */
        const char *mid = strstr(x, " && ");
        char l[700], r[700], nl[720], nr[720];
        snprintf(l, sizeof(l), "%.*s", (int)(mid - x), x);
        snprintf(r, sizeof(r), "%s", mid + 4);
        negCmp(l, PR_CMP, nl, sizeof(nl));
        negCmp(r, PR_CMP, nr, sizeof(nr));
        if (nl[0] == '!' || nr[0] == '!') snprintf(out, n, "!(%s)", x);
        else snprintf(out, n, "%s || %s", nl, nr);
    } else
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

static bool numeric(PT t) { return t.k == PY_Y_INT || t.k == PY_Y_REAL; }

static bool combine(const char *op, char *l, PT lt, int lp, char *r, PT rt, int rp, char *out, size_t n, PT *t,
                    int *pr) {
    char ls[1400], rs[1400];
    snprintf(ls, sizeof(ls), "%s", l);
    snprintf(rs, sizeof(rs), "%s", r);
    int need = (!strcmp(op, "+") || !strcmp(op, "-")) ? PR_ADD : PR_MUL;
    if (!strcmp(op, "+") && lt.k == PY_Y_TEXT && rt.k == PY_Y_TEXT) {
        *t = mk(PY_Y_TEXT);
    } else if (!strcmp(op, "+") && lt.k == PY_Y_LIST && rt.k == PY_Y_LIST) {
        *t = lt.e != PY_Y_UNK ? lt : rt;
    } else if (!strcmp(op, "*") && lt.k == PY_Y_TEXT && rt.k == PY_Y_INT) {
        snprintf(out, n, "repeat(%s, %s)", ls, rs);
        *t = mk(PY_Y_TEXT);
        *pr = PR_ATOM;
        return true;
    } else if (numeric(lt) && numeric(rt)) {
        if (!strcmp(op, "//")) {
            if (lt.k != PY_Y_INT || rt.k != PY_Y_INT) return false;
            op = "div";
            *t = mk(PY_Y_INT);
        } else if (!strcmp(op, "/")) {
            *t = mk(PY_Y_REAL);
        } else if (!strcmp(op, "%")) {
            if (lt.k != PY_Y_INT || rt.k != PY_Y_INT) return false;
            *t = mk(PY_Y_INT);
        } else if (lt.k == PY_Y_REAL || rt.k == PY_Y_REAL) {
            if (lt.k == PY_Y_INT) toReal(ls, sizeof(ls), &lp);
            if (rt.k == PY_Y_INT) toReal(rs, sizeof(rs), &rp);
            *t = mk(PY_Y_REAL);
        } else {
            *t = mk(PY_Y_INT);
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
            if (g_tk[i].k == PY_P_ID && tIs(i + 1, "=") && !tIs(i + 1, "==")) {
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
    g_tk[b].k = PY_P_END;
    g_tk[b].n = 0;
    g_tk[b].s = "";
    g_ntk = b;
    g_pos = a;
    bool ok = xE(out, n, t, pr) && g_pos == b;
    if (!ok) *t = mk(PY_Y_UNK);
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
    /* `all(p for s in xs)` in an `if`: a flag set in a loop before it (a model tester's round 1388) */
    if ((!strcmp(name, "all") || !strcmp(name, "any") || !strcmp(name, "sum") || !strcmp(name, "mean")) && at("(")) {
        int open = g_pos, close = closeOf(open);
        if (close > open && genFor(open + 1, close) > 0) {
            if (!g_preOn && !g_quiet) return false;
            int kind = !strcmp(name, "all") ? 0 : !strcmp(name, "any") ? 1 : !strcmp(name, "sum") ? 2 : 3;
            char flag[24], loop[1500];
            if (!freshName(kind == 0 ? "every" : kind == 1 ? "found" : "total", flag, sizeof(flag))) return false;
            /* `mean(x.score for x in xs)`: a total and a count, `real(total) / real(count)` (a model tester's Python
               series, walked ahead of round 1436) */
            g_genCnt[0] = '\0';
            if (kind == 3 && !freshName("count", g_genCnt, sizeof(g_genCnt))) return false;
            PBuf lb;
            binit(&lb, loop, sizeof(loop));
            PT at2;
            bool on = g_preOn;
            g_preOn = false;
            bool ok = genLoop(&lb, open + 1, close, flag, kind, &at2);
            g_preOn = on;
            if (!ok || !lb.ok) return false;
            if (g_preOn) {
                char tb[48];
                const char *tn = typeName(at2, tb, sizeof(tb));
                size_t used = strlen(g_pre);
                if (!tn) return false;
                if (kind == 3) {
                    snprintf(g_pre + used, sizeof(g_pre) - used, "let %s: %s = %s; let %s: Int = 0; %s ", flag, tn,
                             at2.k == PY_Y_REAL ? "0.0" : "0", g_genCnt, loop);
                } else {
                    snprintf(g_pre + used, sizeof(g_pre) - used, "let %s: %s = %s; %s ", flag, tn,
                             kind == 0 ? "true" : kind == 1 ? "false" : at2.k == PY_Y_REAL ? "0.0" : "0", loop);
                }
                if (strlen(g_pre) >= sizeof(g_pre) - 1) return false;
            }
            if (kind == 3) {
                snprintf(out, n, at2.k == PY_Y_REAL ? "%s / real(%s)" : "real(%s) / real(%s)", flag, g_genCnt);
                *t = mk(PY_Y_REAL);
                *pr = PR_MUL;
                g_pos = close + 1;
                return true;
            }
            snprintf(out, n, "%s", flag);
            *t = at2;
            *pr = PR_ATOM;
            g_pos = close + 1;
            return true;
        }
    }
    int close = callArgs(pos, 8, &np, kw, kwv, 4, &nk);
    if (close < 0) return false;
    /* `defaultdict(list)`: a map of lists, each read with `get(m, k, [])` (a model tester's round 1386) */
    if (!strcmp(name, "defaultdict") && np == 1 && nk == 0 && pos[0].b == pos[0].a + 1 && tIs(pos[0].a, "list")) {
        snprintf(out, n, "{}");
        *t = mk2(PY_Y_MAP, PY_Y_LIST);
        *pr = PR_ATOM;
        g_pos = close + 1;
        return true;
    }
    /* `defaultdict(int)`, `defaultdict(float)` and `Counter()`: a map whose missing key reads as 0, so each read is
       `get(m, k, 0)` (a model tester's Python series, walked ahead of round 1434) */
    if (nk == 0 && ((!strcmp(name, "Counter") && np == 0) ||
                    (!strcmp(name, "defaultdict") && np == 1 && pos[0].b == pos[0].a + 1 &&
                     (tIs(pos[0].a, "int") || tIs(pos[0].a, "float"))))) {
        snprintf(out, n, "{}");
        *t = mk2(PY_Y_MAP, np == 1 && tIs(pos[0].a, "float") ? PY_Y_REAL : PY_Y_INT);
        t->dd = 1;
        *pr = PR_ATOM;
        g_pos = close + 1;
        return true;
    }
    char a0[1400] = "", a1[1400] = "";
    PT t0 = mk(PY_Y_UNK), t1 = mk(PY_Y_UNK);
    int p0 = 0, p1 = 0;
    if (np >= 1 && !xRange(pos[0].a, pos[0].b, a0, sizeof(a0), &t0, &p0)) return false;
    if (np >= 2 && !xRange(pos[1].a, pos[1].b, a1, sizeof(a1), &t1, &p1)) return false;
    *pr = PR_ATOM;
    bool done = true;
    if (!strcmp(name, "len") && np == 1 && nk == 0) {
        snprintf(out, n, "length(%s)", a0);
        *t = mk(PY_Y_INT);
    } else if (!strcmp(name, "int") && np == 1 && nk == 0) {
        if (t0.k == PY_Y_TEXT) snprintf(out, n, "parse_int(%s)", a0);
        else if (t0.k == PY_Y_REAL || t0.k == PY_Y_BOOL) snprintf(out, n, "int(%s)", a0);
        else if (t0.k == PY_Y_INT) snprintf(out, n, "%s", a0), *pr = p0;
        else return false;
        *t = mk(PY_Y_INT);
    } else if (!strcmp(name, "float") && np == 1 && nk == 0) {
        if (t0.k == PY_Y_TEXT) snprintf(out, n, "parse_float(%s)", a0);
        else if (t0.k == PY_Y_INT) snprintf(out, n, "real(%s)", a0);
        else if (t0.k == PY_Y_REAL) snprintf(out, n, "%s", a0), *pr = p0;
        else return false;
        *t = mk(PY_Y_REAL);
    } else if (!strcmp(name, "str") && np == 1 && nk == 0) {
        if (t0.k == PY_Y_INT) snprintf(out, n, "int_to_text(%s)", a0);
        else if (t0.k == PY_Y_REAL) snprintf(out, n, "real_to_text(%s)", a0);
        else if (t0.k == PY_Y_TEXT) snprintf(out, n, "%s", a0), *pr = p0;
        else return false;
        *t = mk(PY_Y_TEXT);
    } else if (!strcmp(name, "abs") && np == 1 && numeric(t0)) {
        snprintf(out, n, "abs(%s)", a0);
        *t = t0;
    } else if ((!strcmp(name, "min") || !strcmp(name, "max")) && nk == 1 && np == 1 && g_quiet && !strcmp(kw[0], "key") &&
               t0.k == PY_Y_LIST && t0.e == PY_Y_REC) {
        /* `max(xs, key=lambda x: x.score)` of records: one of them (told as a statement; walked ahead of round
           1436) */
        snprintf(out, n, "%s[0]", a0);
        *t = itemOf(t0);
    } else if ((!strcmp(name, "min") || !strcmp(name, "max")) && nk == 0) {
        if (np == 2 && numeric(t0) && numeric(t1)) {
            if (t0.k != t1.k) {
                if (t0.k == PY_Y_INT) toReal(a0, sizeof(a0), &p0);
                else toReal(a1, sizeof(a1), &p1);
            }
            snprintf(out, n, "%s(%s, %s)", name, a0, a1);
            *t = mk(t0.k == PY_Y_REAL || t1.k == PY_Y_REAL ? PY_Y_REAL : PY_Y_INT);
        } else if (np == 1 && t0.k == PY_Y_LIST && (t0.e == PY_Y_INT || t0.e == PY_Y_REAL)) {
            snprintf(out, n, "%s_of(%s)", name, a0);
            *t = mk(t0.e);
        } else {
            return false;
        }
    } else if (!strcmp(name, "mean") && np == 1 && nk == 0 && t0.k == PY_Y_LIST && (t0.e == PY_Y_INT || t0.e == PY_Y_REAL) &&
               strlen(a0) < 300) {
        /* `mean(xs)` of `statistics`: Aether has no mean (a model tester's Python series, walked ahead of round
           1436) */
        snprintf(out, n, t0.e == PY_Y_INT ? "real(sum(%s)) / real(length(%s))" : "sum(%s) / real(length(%s))", a0, a0);
        *t = mk(PY_Y_REAL);
        *pr = PR_MUL;
    } else if (!strcmp(name, "sum") && np == 1 && nk == 0 && t0.k == PY_Y_LIST && (t0.e == PY_Y_INT || t0.e == PY_Y_REAL)) {
        snprintf(out, n, "sum(%s)", a0);
        *t = mk(t0.e);
    } else if (!strcmp(name, "round") && nk == 0 && np >= 1 && numeric(t0)) {
        if (np == 1) {
            snprintf(out, n, "round(%s)", a0);
            *t = mk(PY_Y_INT);
        } else {
            if (t0.k == PY_Y_INT) toReal(a0, sizeof(a0), &p0);
            snprintf(out, n, "round_to(%s, %s)", a0, a1);
            *t = mk(PY_Y_REAL);
        }
    } else if (!strcmp(name, "sorted") && np == 1 && nk >= 1 && g_quiet && t0.k == PY_Y_LIST) {
        /* `sorted(xs, key=...)`: its type, for what follows (told as a statement) */
        snprintf(out, n, "%s", a0);
        *t = t0;
    } else if (!strcmp(name, "sorted") && np == 1 && nk >= 1 && g_quiet && t0.k == PY_Y_MAP) {
        /* `sorted(m, key=...)`: the keys (walked ahead of round 1436) */
        snprintf(out, n, "keys(%s)", a0);
        *t = mk2(PY_Y_LIST, PY_Y_TEXT);
    } else if (!strcmp(name, "sorted") && np == 1 && nk == 0) {
        if (t0.k == PY_Y_MAP) {
            snprintf(out, n, "sorted(keys(%s))", a0);
            *t = mk2(PY_Y_LIST, PY_Y_TEXT);
        } else if (t0.k == PY_Y_LIST) {
            snprintf(out, n, "sorted(%s)", a0);
            *t = t0;
        } else {
            return false;
        }
    } else if (!strcmp(name, "list") && np == 1 && nk == 0 && t0.k == PY_Y_MAP) {
        snprintf(out, n, "keys(%s)", a0);
        *t = mk2(PY_Y_LIST, PY_Y_TEXT);
    } else if (!strcmp(name, "list") && np == 1 && nk == 0 && t0.k == PY_Y_LIST && t0.e != PY_Y_UNK) {
        /* `list(m.values())`: a list already (walked ahead of round 1484) */
        snprintf(out, n, "%s", a0);
        *t = t0;
    } else if (!strcmp(name, "length") && np == 1 && nk == 0) {
        snprintf(out, n, "length(%s)", a0);
        *t = mk(PY_Y_INT);
    } else if (!strcmp(name, "keys") && np == 1 && nk == 0 && t0.k == PY_Y_MAP) {
        snprintf(out, n, "keys(%s)", a0);
        *t = mk2(PY_Y_LIST, PY_Y_TEXT);
    } else if (!strcmp(name, "values") && np == 1 && nk == 0 && t0.k == PY_Y_MAP && t0.e != PY_Y_UNK) {
        snprintf(out, n, "values(%s)", a0);
        *t = mk2(PY_Y_LIST, t0.e);
    } else if (!strcmp(name, "get") && np == 3 && nk == 0 && t0.k == PY_Y_MAP) {
        char a2[1400];
        PT t2;
        int p2;
        if (!xRange(pos[2].a, pos[2].b, a2, sizeof(a2), &t2, &p2)) return false;
        snprintf(out, n, "get(%s, %s, %s)", a0, a1, a2);
        *t = mk(t0.e != PY_Y_UNK ? t0.e : t2.k);
    } else if ((!strcmp(name, "trim") || !strcmp(name, "lower") || !strcmp(name, "upper")) && np == 1 &&
               t0.k == PY_Y_TEXT) {
        snprintf(out, n, "%s(%s)", name, a0);
        *t = mk(PY_Y_TEXT);
    } else if (!strcmp(name, "split") && np == 2 && t0.k == PY_Y_TEXT) {
        snprintf(out, n, "split(%s, %s)", a0, a1);
        *t = mk2(PY_Y_LIST, PY_Y_TEXT);
    } else if ((!strcmp(name, "parse_int") || !strcmp(name, "parse_float")) && np == 1 && t0.k == PY_Y_TEXT) {
        snprintf(out, n, "%s(%s)", name, a0);
        *t = mk(name[6] == 'i' ? PY_Y_INT : PY_Y_REAL);
    } else if ((!strcmp(name, "int_to_text") || !strcmp(name, "real_to_text")) && np == 1) {
        snprintf(out, n, "%s(%s)", name, a0);
        *t = mk(PY_Y_TEXT);
    } else if (!strcmp(name, "format_float") && np == 2) {
        snprintf(out, n, "format_float(%s, %s)", a0, a1);
        *t = mk(PY_Y_TEXT);
    } else if (!strcmp(name, "real") && np == 1 && numeric(t0)) {
        snprintf(out, n, "real(%s)", a0);
        *t = mk(PY_Y_REAL);
    } else if (!strcmp(name, "bool") && np == 1 && nk == 0 && t0.k == PY_Y_BOOL) {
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
    int ri = f->aether ? -1 : recIdx(f->line);
    if (ri >= 0 && !g_recCall) return false; /* its record and `Bool`: only `let (e, ok) = f(...);` */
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
        if (i < f->np && f->pt[i].k == PY_Y_REAL && at.k == PY_Y_INT) toReal(a, sizeof(a), &ap);
        bfmt(&o, "%s%s", i ? ", " : "", a);
    }
    bput(&o, ")");
    g_pos = close + 1;
    *t = ri >= 0 ? mk2(PY_Y_REC, ri) : f->hasRet ? f->ret : mk(PY_Y_UNK);
    *pr = PR_ATOM;
    return o.ok;
}

/* `Student(name)`, a class's call: `new Student { name: name }`, its arguments the fields in order, or by name */
static bool xNew(int ci, char *out, size_t n, PT *t, int *pr) {
    PRec *r = &g_rec[ci];
    PArg pos[8], kwv[8];
    char kw[8][16];
    int np, nk;
    int close = callArgs(pos, 8, &np, kw, kwv, 8, &nk);
    if (close < 0 || np > (r->init ? r->npar : r->nf)) return false;
    PBuf o;
    binit(&o, out, n);
    bfmt(&o, "new %s { ", r->tname);
    if (r->init) {
        /* `Member(name)` of a class with `__init__`: each field set from a parameter, by the argument in its place;
           the others have their defaults in the type (walked ahead of round 1484) */
        if (np + nk != r->npar) return false;
        int k = 0;
        for (int fi = 0; fi < r->nf; fi++) {
            int pi = r->fpar[fi] - 1;
            if (pi < 0) continue;
            PArg a;
            if (pi < np) a = pos[pi];
            else {
                int q = -1;
                for (int j = 0; j < nk; j++)
                    if (!strcmp(kw[j], r->par[pi])) q = j;
                if (q < 0) return false;
                a = kwv[q];
            }
            char v[1400];
            PT vt;
            int vp;
            if (!xRange(a.a, a.b, v, sizeof(v), &vt, &vp)) return false;
            if (r->ft[fi].k == PY_Y_UNK && g_quiet && vt.k != PY_Y_UNK) r->ft[fi] = vt; /* learned from the call */
            if (r->ft[fi].k == PY_Y_REAL && vt.k == PY_Y_INT) toReal(v, sizeof(v), &vp);
            else if (vt.k != r->ft[fi].k) return false;
            bfmt(&o, "%s%s: %s", k++ ? ", " : "", r->f[fi], v);
        }
        bput(&o, k ? " }" : "}");
        g_pos = close + 1;
        *t = mk2(PY_Y_REC, ci);
        *pr = PR_ATOM;
        return o.ok;
    }
    int k = 0;
    for (int i = 0; i < np + nk; i++) {
        PArg a = i < np ? pos[i] : kwv[i - np];
        int fi = i < np ? i : -1;
        if (i >= np)
            for (int j = 0; j < r->nf; j++)
                if (!strcmp(r->f[j], kw[i - np])) fi = j;
        if (fi < 0) return false;
        char v[1400];
        PT vt;
        int vp;
        if (!xRange(a.a, a.b, v, sizeof(v), &vt, &vp)) return false;
        if (r->ft[fi].k == PY_Y_REAL && vt.k == PY_Y_INT) toReal(v, sizeof(v), &vp);
        else if (r->ft[fi].k != PY_Y_UNK && vt.k != r->ft[fi].k) return false;
        bfmt(&o, "%s%s: %s", k++ ? ", " : "", r->f[fi], v);
    }
    bput(&o, k ? " }" : "}");
    g_pos = close + 1;
    *t = mk2(PY_Y_REC, ci);
    *pr = PR_ATOM;
    return o.ok;
}

/* `s.name`, `s.average()` and the property `s.grade` of a class's record */
static bool xRecMember(char *recv, PT rt, char *out, size_t n, PT *t, int *pr) {
    if (rt.e < 0 || rt.e >= g_nrec || !g_rec[rt.e].cls) return false;
    PRec *r = &g_rec[rt.e];
    char m[32];
    tokText(g_pos, m, sizeof(m));
    g_pos++;
    *pr = PR_ATOM;
    for (int i = 0; i < r->nf; i++)
        if (!strcmp(r->f[i], m)) {
            if (at("(")) return false;
            snprintf(out, n, "%s.%s", recv, m);
            *t = r->ft[i];
            return true;
        }
    for (int i = 0; i < r->nm; i++) {
        if (strcmp(r->mn[i], m)) continue;
        PFn *f = fnAtLine(r->ml[i]);
        *t = f && f->hasRet ? f->ret : r->mret[i];
        if (r->mprop[i]) {
            if (at("(")) return false;
            snprintf(out, n, "%s.%s()", recv, m);
            return true;
        }
        if (!at("(")) return false;
        PArg pos[6], kwv[1];
        char kw[1][16];
        int np, nk;
        int close = callArgs(pos, 6, &np, kw, kwv, 1, &nk);
        if (close < 0 || nk) return false;
        PBuf o;
        binit(&o, out, n);
        bfmt(&o, "%s.%s(", recv, m);
        for (int j = 0; j < np; j++) {
            char v[1400];
            PT vt;
            int vp;
            if (!xRange(pos[j].a, pos[j].b, v, sizeof(v), &vt, &vp)) return false;
            if (f && j < f->np && f->pt[j].k == PY_Y_REAL && vt.k == PY_Y_INT) toReal(v, sizeof(v), &vp);
            bfmt(&o, "%s%s", j ? ", " : "", v);
        }
        bput(&o, ")");
        g_pos = close + 1;
        return o.ok;
    }
    return false;
}

static bool xMethod(char *recv, PT rt, char *out, size_t n, PT *t, int *pr) {
    char m[32];
    tokText(g_pos, m, sizeof(m));
    g_pos++;
    if (!at("(")) return false;
    if (rt.k == PY_Y_TEXT && !strcmp(m, "join")) {
        /* `", ".join(f"{b}={n}" for b, n in top)`: the texts gathered in a loop before it (walked ahead of round
           1484) */
        int open = g_pos, close = closeOf(open);
        if (close > open && genFor(open + 1, close) > 0) {
            if (!g_preOn && !g_quiet) return false;
            char acc[40], loop[1700];
            if (!unitName("parts", ".join(", " for ", acc, sizeof(acc))) return false;
            PBuf lb;
            binit(&lb, loop, sizeof(loop));
            PT at2;
            bool on = g_preOn;
            g_preOn = false;
            bool ok = genLoop(&lb, open + 1, close, acc, 4, &at2);
            g_preOn = on;
            if (!ok || !lb.ok) return false;
            if (g_preOn) {
                size_t used = strlen(g_pre);
                snprintf(g_pre + used, sizeof(g_pre) - used, "let %s: Text[] = []; %s ", acc, loop);
                if (strlen(g_pre) >= sizeof(g_pre) - 1) return false;
            }
            snprintf(out, n, "join(%s, %s)", acc, recv);
            *t = mk(PY_Y_TEXT);
            *pr = PR_ATOM;
            g_pos = close + 1;
            return strlen(out) < n - 1;
        }
    }
    if (rt.k == PY_Y_MAP && rt.e == PY_Y_INT && !strcmp(m, "most_common")) {
        /* `books.most_common(2)` of a `Counter`: a list of records sorted by count, most first, ties in the order the
           keys came; `type Pair { key: Text; n: Int; }` at the top level (walked ahead of round 1484) */
        int open = g_pos, close = closeOf(open);
        int pi = pairRec();
        if (close < 0 || pi < 0 || strlen(recv) > 200) return false;
        char cnt[1400] = "";
        if (close > open + 1) {
            PT ct;
            int cp;
            if (!xRange(open + 1, close, cnt, sizeof(cnt), &ct, &cp) || ct.k != PY_Y_INT) return false;
        }
        PT lt = mk2(PY_Y_LIST, PY_Y_REC);
        lt.ee = pi;
        if (!g_quiet) {
            if (!g_preOn || !g_sTop) return false;
            PRec *r = &g_rec[pi];
            char ln[40], kn[40];
            if (!unitName("pairs", ".most_common(", "", ln, sizeof(ln)) || !freshName("key", kn, sizeof(kn))) return false;
            size_t used = strlen(g_pre);
            snprintf(g_pre + used, sizeof(g_pre) - used,
                     "let %s: %s[] = []; loop %s in keys(%s) { %s = %s + [new %s { key: %s, n: %s[%s] }]; } ", ln,
                     r->tname, kn, recv, ln, ln, r->tname, kn, recv, kn);
            if (strlen(g_pre) >= sizeof(g_pre) - 1) return false;
            if (cnt[0]) snprintf(out, n, "sorted_by_desc(%s, \"n\")[0..min_of([%s, length(%s)])]", ln, cnt, ln);
            else snprintf(out, n, "sorted_by_desc(%s, \"n\")", ln);
            /* the type once, with the program's first `most_common` */
            bool before = false;
            for (int u = 1; u < g_curUnit && u <= g_nl && !before; u++) {
                if (g_us[u] != u) continue;
                const char *ua, *ub;
                lineCode(u, &ua, &ub);
                before = hasText(ua, ub, ".most_common(");
            }
            if (!g_sExtra[0] && !before) {
                PBuf eb;
                binit(&eb, g_sExtra, sizeof(g_sExtra));
                bfmt(&eb, ", with `type %s { key: Text; n: Int; }`", r->tname);
                if (g_curFn) bfmt(&eb, " at the top level, before line %d", g_curFn);
                else bput(&eb, " above it");
                if (!eb.ok) {
                    g_sExtra[0] = '\0';
                    return false;
                }
            }
        } else {
            snprintf(out, n, "most_common");
        }
        *t = lt;
        *pr = PR_ATOM;
        g_pos = close + 1;
        return true;
    }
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
    if (rt.k == PY_Y_TEXT) {
        if (!strcmp(m, "split") && np == 1) snprintf(out, n, "split(%s, %s)", recv, a[0]), *t = mk2(PY_Y_LIST, PY_Y_TEXT);
        /* `s.split()` splits on runs of blanks: no one Aether call does, so only its type is known */
        else if (!strcmp(m, "split") && np == 0 && g_quiet)
            snprintf(out, n, "split(%s, \" \")", recv), *t = mk2(PY_Y_LIST, PY_Y_TEXT);
        else if (!strcmp(m, "strip") && np == 0) snprintf(out, n, "trim(%s)", recv), *t = mk(PY_Y_TEXT);
        else if (!strcmp(m, "lower") && np == 0) snprintf(out, n, "lower(%s)", recv), *t = mk(PY_Y_TEXT);
        else if (!strcmp(m, "upper") && np == 0) snprintf(out, n, "upper(%s)", recv), *t = mk(PY_Y_TEXT);
        /* `name.title()`, `name.capitalize()` of a word: its first letter in upper case and the rest in lower (a
           model tester's Python series, walked ahead of round 1436) */
        else if ((!strcmp(m, "title") || !strcmp(m, "capitalize")) && np == 0 && strlen(recv) < 200)
            snprintf(out, n, "upper(%s[0..1]) + lower(%s[1..])", recv, recv), *t = mk(PY_Y_TEXT), *pr = PR_ADD;
        else if (!strcmp(m, "startswith") && np == 1)
            snprintf(out, n, "starts_with(%s, %s)", recv, a[0]), *t = mk(PY_Y_BOOL);
        else if (!strcmp(m, "endswith") && np == 1)
            snprintf(out, n, "ends_with(%s, %s)", recv, a[0]), *t = mk(PY_Y_BOOL);
        else if (!strcmp(m, "replace") && np == 2)
            snprintf(out, n, "replace(%s, %s, %s)", recv, a[0], a[1]), *t = mk(PY_Y_TEXT);
        else if (!strcmp(m, "find") && np == 1) snprintf(out, n, "index_of(%s, %s)", recv, a[0]), *t = mk(PY_Y_INT);
        else if (!strcmp(m, "count") && np == 1) snprintf(out, n, "count(%s, %s)", recv, a[0]), *t = mk(PY_Y_INT);
        else if (!strcmp(m, "isdigit") && np == 0) snprintf(out, n, "is_digit(%s)", recv), *t = mk(PY_Y_BOOL);
        else if (!strcmp(m, "join") && np == 1 && at3[0].k == PY_Y_LIST && at3[0].e == PY_Y_TEXT)
            snprintf(out, n, "join(%s, %s)", a[0], recv), *t = mk(PY_Y_TEXT);
        else ok = false;
    } else if (rt.k == PY_Y_MAP) {
        if (!strcmp(m, "get") && np == 2) {
            char d[1400];
            snprintf(d, sizeof(d), "%s", a[1]);
            int dp = PR_ATOM;
            if (rt.e == PY_Y_REAL && at3[1].k == PY_Y_INT) toReal(d, sizeof(d), &dp);
            snprintf(out, n, "get(%s, %s, %s)", recv, a[0], d);
            *t = valT(rt);
        } else if (!strcmp(m, "keys") && np == 0) {
            snprintf(out, n, "keys(%s)", recv);
            *t = mk2(PY_Y_LIST, PY_Y_TEXT);
        } else if (!strcmp(m, "values") && np == 0 && rt.e != PY_Y_UNK && rt.e != PY_Y_LIST) {
            snprintf(out, n, "values(%s)", recv);
            *t = listOf(valT(rt));
        } else {
            ok = false;
        }
    } else if (rt.k == PY_Y_LIST) {
        if (!strcmp(m, "index") && np == 1) snprintf(out, n, "index_of(%s, %s)", recv, a[0]), *t = mk(PY_Y_INT);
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
    if (atK(PY_P_NUM)) {
        char v[64];
        tokText(g_pos, v, sizeof(v));
        if (strchr(v, '_') || strchr(v, 'j') || strchr(v, 'x') || strchr(v, 'o') || strchr(v, 'b')) return false;
        bool real = strchr(v, '.') || strchr(v, 'e') || strchr(v, 'E');
        if (real && v[strlen(v) - 1] == '.') snprintf(out, n, "%s0", v);
        else if (real && v[0] == '.') snprintf(out, n, "0%s", v);
        else snprintf(out, n, "%s", v);
        *t = mk(real ? PY_Y_REAL : PY_Y_INT);
        g_pos++;
        return true;
    }
    if (atK(PY_P_STR)) {
        if (g_tk[g_pos].fstr) {
            int i = g_pos;
            g_pos++;
            return xFString(i, out, n, t, false) && (*pr = PR_ADD, true);
        }
        if (!strLit(g_pos, out, n)) return false;
        *t = mk(PY_Y_TEXT);
        g_pos++;
        /* "a" "b": Python joins them */
        while (atK(PY_P_STR) && !g_tk[g_pos].fstr) {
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
        PT el = mk(PY_Y_UNK);
        bool first = true;
        while (g_pos < close) {
            char e[1400];
            PT et;
            int ep;
            if (!xE(e, sizeof(e), &et, &ep)) return false;
            if (at("for")) return false; /* a comprehension */
            if (el.k == PY_Y_UNK) el = et;
            else if (el.k != et.k) {
                if (el.k == PY_Y_REAL && et.k == PY_Y_INT) toReal(e, sizeof(e), &ep);
                else return false;
            } else if (el.k == PY_Y_REC && el.e != et.e) {
                return false;
            }
            bfmt(&o, "%s%s", first ? "" : ", ", e);
            first = false;
            if (!eat(",")) break;
        }
        if (g_pos != close) return false;
        g_pos++;
        bput(&o, "]");
        /* `[Entry("Ann", "math", 91), ...]`: a list of records (a model tester's Python series, walked ahead of
           round 1437) */
        if (el.k == PY_Y_REC && el.e >= 0 && el.e < g_nrec) *t = listOf(el);
        else *t = mk2(PY_Y_LIST, el.k <= PY_Y_BOOL ? el.k : PY_Y_UNK);
        return o.ok;
    }
    if (at("{")) {
        int close = closeOf(g_pos);
        if (close != g_pos + 1) return false; /* only `{}` */
        g_pos = close + 1;
        snprintf(out, n, "{}");
        *t = mk2(PY_Y_MAP, PY_Y_UNK);
        return true;
    }
    if (!atK(PY_P_ID)) return false;
    char name[40];
    tokText(g_pos, name, sizeof(name));
    if (!strcmp(name, "True") || !strcmp(name, "False")) {
        snprintf(out, n, "%s", name[0] == 'T' ? "true" : "false");
        *t = mk(PY_Y_BOOL);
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
        int ci = classIdx(name, (int)strlen(name));
        if (ci >= 0) return xNew(ci, out, n, t, pr);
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
        if (at(".") && g_tk[g_pos + 1].k == PY_P_ID) {
            g_pos++;
            char recv[1400];
            snprintf(recv, sizeof(recv), "%s", out);
            if (t->k == PY_Y_REC) {
                if (!xRecMember(recv, *t, out, n, t, pr)) return false;
                continue;
            }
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
                if (t->k != PY_Y_TEXT && t->k != PY_Y_LIST) return false;
                char lo[400] = "0", hi[400] = "";
                PT lt, ht;
                int lp, hp;
                if (colon > g_pos + 1 && (!xRange(g_pos + 1, colon, lo, sizeof(lo), &lt, &lp) || lt.k != PY_Y_INT))
                    return false;
                if (close > colon + 1 && (!xRange(colon + 1, close, hi, sizeof(hi), &ht, &hp) || ht.k != PY_Y_INT))
                    return false;
                if (lo[0] == '-' || hi[0] == '-') return false;
                snprintf(out, n, "%s[%s..%s]", base, lo, hi);
            } else {
                char ix[600];
                PT it;
                int ip;
                if (!xRange(g_pos + 1, close, ix, sizeof(ix), &it, &ip)) return false;
                if (t->k == PY_Y_REC) {
                    /* `e[0]` of a record: its field */
                    PRec *r = t->e >= 0 && t->e < g_nrec && !g_rec[t->e].cls ? &g_rec[t->e] : NULL;
                    int fi = isIntText(ix) && ix[0] != '-' ? atoi(ix) : -1;
                    if (!r || fi < 0 || fi >= r->nf) return false;
                    snprintf(out, n, "%s.%s", base, r->f[fi]);
                    *t = r->ft[fi];
                } else if (t->k == PY_Y_MAP) {
                    if (it.k != PY_Y_TEXT) return false;
                    if (t->dd && !g_lval && (t->e == PY_Y_INT || t->e == PY_Y_REAL))
                        snprintf(out, n, "get(%s, %s, %s)", base, ix, t->e == PY_Y_REAL ? "0.0" : "0");
                    else
                        snprintf(out, n, "%s[%s]", base, ix);
                    *t = valT(*t);
                } else if (t->k == PY_Y_LIST || t->k == PY_Y_TEXT) {
                    if (it.k != PY_Y_INT) return false;
                    if (ix[0] == '-' && isIntText(ix))
                        snprintf(out, n, "%s[length(%s) - %s]", base, base, ix + 1);
                    else
                        snprintf(out, n, "%s[%s]", base, ix);
                    *t = t->k == PY_Y_LIST ? itemOf(*t) : mk(PY_Y_TEXT);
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
    if (pscalStackLow()) return false;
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
    static const char *const ops[] = {"==", "!=", "<=", ">=", "<", ">", NULL};
    for (int i = 0; ops[i]; i++) {
        if (!at(ops[i])) continue;
        g_pos++;
        char l[1400], r[1400];
        snprintf(l, sizeof(l), "%s", out);
        PT lt = *t, rt;
        int lp = *pr, rp;
        if (!xAdd(r, sizeof(r), &rt, &rp)) return false;
        if (numeric(lt) && numeric(rt) && lt.k != rt.k) {
            if (lt.k == PY_Y_INT) toReal(l, sizeof(l), &lp);
            else toReal(r, sizeof(r), &rp);
        } else if (lt.k != rt.k || lt.k == PY_Y_UNK) {
            return false;
        }
        paren(l, sizeof(l), lp, PR_ADD);
        paren(r, sizeof(r), rp, PR_ADD);
        snprintf(out, n, "%s %s %s", l, ops[i], r);
        *t = mk(PY_Y_BOOL);
        *pr = PR_CMP;
        for (int j = 0; ops[j]; j++) {
            if (!at(ops[j])) continue;
            /* `0 <= s <= 100` (a model tester's round 1388): two tests joined, of a middle that is a name or a
             * number */
            if (strspn(r, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.") != strlen(r)) return false;
            g_pos++;
            char r2[1400];
            PT r2t;
            int r2p;
            if (!xAdd(r2, sizeof(r2), &r2t, &r2p)) return false;
            if (numeric(rt) && numeric(r2t) && rt.k != r2t.k) {
                if (r2t.k == PY_Y_INT) toReal(r2, sizeof(r2), &r2p);
                else return false;
            } else if (rt.k != r2t.k) {
                return false;
            }
            paren(r2, sizeof(r2), r2p, PR_ADD);
            char both[1400];
            snprintf(both, sizeof(both), "%s && %s %s %s", out, r, ops[j], r2);
            snprintf(out, n, "%s", both);
            *pr = PR_AND;
            for (int k = 0; ops[k]; k++)
                if (at(ops[k])) return false;
            return true;
        }
        return true;
    }
    /* `e is None` of a record: its `Bool` */
    if (at("is") && t->k == PY_Y_REC && strspn(out, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") ==
                                         strlen(out)) {
        bool isNot = tIs(g_pos + 1, "not");
        if (!tIs(g_pos + (isNot ? 2 : 1), "None")) return false;
        g_pos += isNot ? 3 : 2;
        char okn[48];
        recOk(out, (int)strlen(out), okn, sizeof(okn));
        snprintf(out, n, "%s%s", isNot ? "" : "!", okn);
        *t = mk(PY_Y_BOOL);
        *pr = isNot ? PR_ATOM : PR_UN;
        return true;
    }
    bool notIn = at("not") && tIs(g_pos + 1, "in");
    /* `action not in ("login", "view")`: each test, joined (a model tester's round 1386) */
    if ((at("in") || notIn) && (tIs(g_pos + (notIn ? 2 : 1), "(") || tIs(g_pos + (notIn ? 2 : 1), "[")) &&
        (t->k == PY_Y_TEXT || t->k == PY_Y_INT) &&
        strspn(out, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.") == strlen(out)) {
        int open = g_pos + (notIn ? 2 : 1), close = closeOf(open);
        bool lit = close > open + 1;
        for (int j = open + 1; j < close && lit; j++) {
            bool item = (j - open) % 2 == 1;
            if (item && !(g_tk[j].k == (t->k == PY_Y_TEXT ? PY_P_STR : PY_P_NUM) && !g_tk[j].fstr)) lit = false;
            if (!item && !tIs(j, ",")) lit = false;
        }
        if (lit && (close - open) % 2 == 0) {
            char l[200], r[1400] = "";
            snprintf(l, sizeof(l), "%s", out);
            PBuf rb;
            binit(&rb, r, sizeof(r));
            int k = 0;
            for (int j = open + 1; j < close; j += 2, k++) {
                char v[200];
                if (t->k == PY_Y_TEXT) {
                    if (!strLit(j, v, sizeof(v))) return false;
                } else {
                    tokText(j, v, sizeof(v));
                }
                bfmt(&rb, "%s%s %s %s", k ? (notIn ? " && " : " || ") : "", l, notIn ? "!=" : "==", v);
            }
            if (!rb.ok) return false;
            if (k > 1 && !notIn) snprintf(out, n, "(%s)", r);
            else snprintf(out, n, "%s", r);
            g_pos = close + 1;
            *t = mk(PY_Y_BOOL);
            *pr = k > 1 ? (notIn ? PR_AND : PR_ATOM) : PR_CMP;
            return true;
        }
    }
    if (at("in") || notIn) {
        g_pos += notIn ? 2 : 1;
        char l[1400], r[1400];
        snprintf(l, sizeof(l), "%s", out);
        PT lt = *t, rt;
        int rp;
        if (!xAdd(r, sizeof(r), &rt, &rp)) return false;
        if (rt.k == PY_Y_MAP && lt.k == PY_Y_TEXT) snprintf(out, n, "%shas(%s, %s)", notIn ? "!" : "", r, l);
        else if ((rt.k == PY_Y_LIST && rt.e == lt.k) || (rt.k == PY_Y_TEXT && lt.k == PY_Y_TEXT))
            snprintf(out, n, "%scontains(%s, %s)", notIn ? "!" : "", r, l);
        else return false;
        *t = mk(PY_Y_BOOL);
        *pr = notIn ? PR_UN : PR_ATOM;
        return true;
    }
    return true;
}

static bool xNot(char *out, size_t n, PT *t, int *pr) {
    if (pscalStackLow()) return false;
    if (eat("not") || eat("!")) {
        char x[1400];
        int xp;
        if (!xNot(x, sizeof(x), t, &xp)) return false;
        /* `if not name:` on a Text, `not xs` on a list: Python's empty test,
         * as `if xs:` is `length(xs) > 0` (a model tester's Python series,
         * round 1231's program walked ahead: the line had only the brace hint) */
        if (t->k == PY_Y_LIST || t->k == PY_Y_MAP || t->k == PY_Y_TEXT) {
            paren(x, sizeof(x), xp, PR_ADD);
            snprintf(out, n, "length(%s) == 0", x);
            *t = mk(PY_Y_BOOL);
            *pr = PR_CMP;
            return true;
        }
        if (t->k != PY_Y_BOOL) return false;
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
        if (t->k != PY_Y_BOOL) return false;
        char l[1400], r[1400];
        snprintf(l, sizeof(l), "%s", out);
        int lp = *pr, rp;
        PT rt;
        if (!xNot(r, sizeof(r), &rt, &rp) || rt.k != PY_Y_BOOL) return false;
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
        if (t->k != PY_Y_BOOL) return false;
        char l[1400], r[1400];
        snprintf(l, sizeof(l), "%s", out);
        int lp = *pr, rp;
        PT rt;
        if (!xAnd(r, sizeof(r), &rt, &rp) || rt.k != PY_Y_BOOL) return false;
        paren(l, sizeof(l), lp, PR_OR);
        paren(r, sizeof(r), rp, PR_OR + 1);
        snprintf(out, n, "%s || %s", l, r);
        *pr = PR_OR;
    }
    return true;
}

static bool xTern(char *out, size_t n, PT *t, int *pr) {
    if (!xOr(out, n, t, pr)) return false;
    if (at("if")) {
        g_pos++;
        char c[1400], w[1400], v[1400];
        PT ct, wt;
        int cp, wp;
        snprintf(v, sizeof(v), "%s", out);
        if (!xOr(c, sizeof(c), &ct, &cp)) return false;
        /* `" ".join(xs) if xs else "none"`: Python's empty test */
        if (ct.k == PY_Y_LIST || ct.k == PY_Y_MAP || ct.k == PY_Y_TEXT) {
            char tmp[1500];
            paren(c, sizeof(c), cp, PR_ADD);
            snprintf(tmp, sizeof(tmp), "length(%s) > 0", c);
            snprintf(c, sizeof(c), "%s", tmp);
            ct = mk(PY_Y_BOOL);
        }
        if (ct.k != PY_Y_BOOL || !eat("else")) return false;
        if (!xE(w, sizeof(w), &wt, &wp)) return false;
        if (wt.k != t->k) {
            if (numeric(wt) && numeric(*t)) {
                if (t->k == PY_Y_INT) toReal(v, sizeof(v), pr), *t = mk(PY_Y_REAL);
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

/* What can't be read has no type, for a caller that asks for one all the same. */
static bool xE(char *out, size_t n, PT *t, int *pr) {
    if (!pscalStackLow() && xTern(out, n, t, pr)) return true;
    *t = mk(PY_Y_UNK);
    return false;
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
            int prec = -1, width = 0;
            char align = 0;
            if (colon) {
                /* `:.2f`, and a width, `:<6`, `:>6.1f`, `:5d` (a model tester's round 1388) */
                const char *f = colon + 1;
                if (f < close && (*f == '<' || *f == '>')) align = *f++;
                while (f < close && isdigit((unsigned char)*f) && width < 200) width = width * 10 + (*f++ - '0');
                if (close - f == 3 && f[0] == '.' && isdigit((unsigned char)f[1]) && f[2] == 'f')
                    prec = f[1] - '0', f += 3;
                else if (f < close && *f == 'd' && f + 1 == close && vt.k == PY_Y_INT)
                    f++;
                if (f != close || (!width && prec < 0) || (width && prec < 0 && vt.k == PY_Y_REAL)) {
                    ok = false;
                    break;
                }
            }
            const char *sep = parts ? (forPrint ? ", " : " + ") : "";
            if (width) {
                /* `repeat(" ", 6 - length(x))` beside the text, a number's on its left */
                char vx[1500];
                if (prec >= 0) {
                    if (!numeric(vt)) {
                        ok = false;
                        break;
                    }
                    if (vt.k == PY_Y_INT) toReal(v, sizeof(v), &vp);
                    snprintf(vx, sizeof(vx), "format_float(%s, %d)", v, prec);
                } else if (vt.k == PY_Y_TEXT) {
                    snprintf(vx, sizeof(vx), "%s", v);
                } else if (vt.k == PY_Y_INT) {
                    snprintf(vx, sizeof(vx), "int_to_text(%s)", v);
                } else {
                    ok = false;
                    break;
                }
                if (!align) align = vt.k == PY_Y_TEXT ? '<' : '>';
                char tx2[1500];
                snprintf(tx2, sizeof(tx2), "%s", vx);
                if (!forPrint || vt.k == PY_Y_TEXT) paren(tx2, sizeof(tx2), vt.k == PY_Y_TEXT ? vp : PR_ATOM, PR_ADD + 1);
                if (align == '<')
                    bfmt(&o, forPrint ? "%s%s, repeat(\" \", %d - length(%s))" : "%s%s + repeat(\" \", %d - length(%s))",
                         sep, forPrint && vt.k == PY_Y_INT && prec < 0 ? v : tx2, width, vx);
                else
                    bfmt(&o, forPrint ? "%srepeat(\" \", %d - length(%s)), %s" : "%srepeat(\" \", %d - length(%s)) + %s",
                         sep, width, vx, forPrint && vt.k == PY_Y_INT && prec < 0 ? v : tx2);
                parts++;
                p = close + 1;
                continue;
            }
            if (prec >= 0) {
                if (!numeric(vt)) {
                    ok = false;
                    break;
                }
                if (vt.k == PY_Y_INT) toReal(v, sizeof(v), &vp);
                bfmt(&o, "%sformat_float(%s, %d)", sep, v, prec);
            } else if (vt.k == PY_Y_LIST && vt.e == PY_Y_INT && (g_preOn || g_quiet) && strlen(v) < 200) {
                /* `{errors}` of a list of numbers, shown as `[4, 6]`: its texts gathered in a loop before it (walked
                   ahead of round 1484) */
                char ln[48], xn[40];
                if (!textsName(v, ln, sizeof(ln)) || !freshName("num", xn, sizeof(xn)) ||
                    !nameFreeAt(xn, (int)strlen(xn))) {
                    ok = false;
                    break;
                }
                if (g_preOn) {
                    size_t used = strlen(g_pre);
                    snprintf(g_pre + used, sizeof(g_pre) - used,
                             "let %s: Text[] = []; loop %s in %s { %s = %s + [int_to_text(%s)]; } ", ln, xn, v, ln, ln,
                             xn);
                    if (strlen(g_pre) >= sizeof(g_pre) - 1) {
                        ok = false;
                        break;
                    }
                }
                bfmt(&o, "%s\"[\" + join(%s, \", \") + \"]\"", sep, ln);
            } else if (forPrint) {
                if (vt.k == PY_Y_BOOL || vt.k == PY_Y_LIST || vt.k == PY_Y_MAP || vt.k == PY_Y_UNK) {
                    ok = false;
                    break;
                }
                bfmt(&o, "%s%s", sep, v);
            } else if (vt.k == PY_Y_TEXT) {
                paren(v, sizeof(v), vp, PR_ADD + 1);
                bfmt(&o, "%s%s", sep, v);
            } else if (vt.k == PY_Y_INT) {
                bfmt(&o, "%sint_to_text(%s)", sep, v);
            } else if (vt.k == PY_Y_REAL) {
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
    *t = mk(PY_Y_TEXT);
    return o.ok;
}

/* ---- learning the program ---- */

static PT containerUse(const char *name, int nl, int fn, PT start) {
    PT t = start;
    /* a map of lists, `defaultdict(list)`: its lists' item */
    if (t.k == PY_Y_MAP && t.e == PY_Y_LIST && t.ee == PY_Y_UNK) {
        for (int s = 1; s <= g_nl && t.ee == PY_Y_UNK; s++) {
            if (g_us[s] != s || g_fnOf[s] != fn || !lexLines(s, g_ue[s])) continue;
            /* `m[k].append(v)` */
            if (g_tk[0].k != PY_P_ID || g_tk[0].n != nl || strncmp(g_tk[0].s, name, (size_t)nl) || !tIs(1, "[")) continue;
            int c1 = closeOf(1);
            if (c1 < 0 || !tIs(c1 + 1, ".") || !tIs(c1 + 2, "append") || !tIs(c1 + 3, "(") ||
                closeOf(c1 + 3) != g_ntk - 1)
                continue;
            char v[1400];
            PT vt;
            int vp;
            int saveFn = g_curFn;
            g_curFn = fn;
            if (xRange(c1 + 4, g_ntk - 1, v, sizeof(v), &vt, &vp) && vt.k >= PY_Y_INT && vt.k <= PY_Y_BOOL) t.ee = vt.k;
            else if (vt.k == PY_Y_REC && vt.e >= 0 && vt.e < g_nrec) {
                /* `by_student[r.student].append(r)` of a class's values (a model tester's Python series, walked ahead
                   of round 1482) */
                t.ee = PY_Y_REC;
                t.ri = vt.e;
            }
            g_curFn = saveFn;
        }
        return t;
    }
    for (int s = 1; s <= g_nl && t.e == PY_Y_UNK; s++) {
        if (g_us[s] != s || g_fnOf[s] != fn) continue;
        if (!lexLines(s, g_ue[s])) continue;
        for (int i = 0; i + 3 < g_ntk && t.e == PY_Y_UNK; i++) {
            if (g_tk[i].k != PY_P_ID || g_tk[i].n != nl || strncmp(g_tk[i].s, name, (size_t)nl)) continue;
            if (i > 0 && tIs(i - 1, ".")) continue;
            /* `m.get(k, 0.0)` */
            if (t.k == PY_Y_MAP && tIs(i + 1, ".") && tIs(i + 2, "get") && tIs(i + 3, "(")) {
                int close = closeOf(i + 3), d = 0, comma = -1;
                for (int j = i + 4; close > 0 && j < close; j++) {
                    if (tIs(j, "(") || tIs(j, "[")) d++;
                    else if (tIs(j, ")") || tIs(j, "]")) d--;
                    else if (d == 0 && tIs(j, ",")) comma = j;
                }
                if (comma > 0 && close == comma + 2) {
                    if (g_tk[comma + 1].k == PY_P_NUM) {
                        char v[32];
                        tokText(comma + 1, v, sizeof(v));
                        t.e = strchr(v, '.') ? PY_Y_REAL : PY_Y_INT;
                    } else if (g_tk[comma + 1].k == PY_P_STR) {
                        t.e = PY_Y_TEXT;
                    } else if (tIs(comma + 1, "True") || tIs(comma + 1, "False")) {
                        t.e = PY_Y_BOOL;
                    }
                }
            }
            /* `m[k] = v`, `m[k] += v` */
            bool stmt = i == 0 || tIs(i - 1, ";") || tIs(i - 1, "{");
            if (t.k == PY_Y_MAP && tIs(i + 1, "[") && stmt) {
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
                    if (xE(v, sizeof(v), &vt, &vp) && vt.k >= PY_Y_INT && vt.k <= PY_Y_BOOL) t.e = vt.k;
                    else if (vt.k == PY_Y_REC) {
                        /* `students[name] = Student(name)`: a map of records */
                        t.e = PY_Y_REC;
                        t.ee = vt.e;
                    }
                    g_curFn = saveFn;
                    g_quiet = q;
                    g_pos = save;
                }
            }
            /* `xs = xs + [v];`, an append already mended */
            if (t.k == PY_Y_LIST && stmt && tIs(i + 1, "=") && g_tk[i + 2].k == PY_P_ID && g_tk[i + 2].n == nl &&
                !strncmp(g_tk[i + 2].s, name, (size_t)nl) && tIs(i + 3, "+") && tIs(i + 4, "[")) {
                int close = closeOf(i + 4);
                if (close > i + 5) {
                    char v[1400];
                    PT vt;
                    int vp;
                    int saveFn = g_curFn;
                    g_curFn = fn;
                    if (xRange(i + 5, close, v, sizeof(v), &vt, &vp) && vt.k >= PY_Y_INT && vt.k <= PY_Y_BOOL) t.e = vt.k;
                    else if (vt.k == PY_Y_REC) t = listOf(vt);
                    g_curFn = saveFn;
                }
            }
            /* `xs.append(v)` */
            if (t.k == PY_Y_LIST && tIs(i + 1, ".") && tIs(i + 2, "append") && tIs(i + 3, "(") && stmt) {
                int close = closeOf(i + 3);
                if (close > 0) {
                    char v[1400];
                    PT vt;
                    int vp;
                    int saveFn = g_curFn;
                    g_curFn = fn;
                    if (xRange(i + 4, close, v, sizeof(v), &vt, &vp) && vt.k >= PY_Y_INT && vt.k <= PY_Y_BOOL) t.e = vt.k;
                    else if (vt.k == PY_Y_REC) t = listOf(vt);
                    g_curFn = saveFn;
                }
            }
            /* `m.setdefault(k, []).append(v)`: a map of lists */
            if (t.k == PY_Y_MAP && tIs(i + 1, ".") && tIs(i + 2, "setdefault") && tIs(i + 3, "(") && stmt) {
                int c1 = closeOf(i + 3);
                if (c1 > i + 6 && tIs(c1 - 2, "[") && tIs(c1 - 1, "]") && tIs(c1 - 3, ",") && tIs(c1 + 1, ".") &&
                    tIs(c1 + 2, "append") && tIs(c1 + 3, "(")) {
                    int close = closeOf(c1 + 3);
                    char v[1400];
                    PT vt;
                    int vp;
                    int saveFn = g_curFn;
                    g_curFn = fn;
                    if (close > c1 + 4 && xRange(c1 + 4, close, v, sizeof(v), &vt, &vp) && vt.k >= PY_Y_INT &&
                        vt.k <= PY_Y_BOOL) {
                        t.e = PY_Y_LIST;
                        t.ee = vt.k;
                    } else if (close > c1 + 4 && vt.k == PY_Y_REC && vt.e >= 0) {
                        /* `by_name.setdefault(e.name, []).append(e)`: a map of lists of records (a model tester's
                           Python series, walked ahead of round 1436) */
                        t.e = PY_Y_LIST;
                        t.ee = PY_Y_REC;
                        t.ri = vt.e;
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
        return mk(PY_Y_INT);
    }
    char v[1400];
    PT t;
    int p;
    if (!xRange(a, b, v, sizeof(v), &t, &p)) return mk(PY_Y_UNK);
    if (t.k == PY_Y_LIST) return itemOf(t);
    if (t.k == PY_Y_MAP) return mk(PY_Y_TEXT);
    if (t.k == PY_Y_TEXT) return mk(PY_Y_TEXT);
    return mk(PY_Y_UNK);
}

/* the type written from token i up to token j, which can be the end of the lines */
static PT aetherTypeAt(int i, int j) {
    if (i >= g_ntk || i >= j) return mk(PY_Y_UNK);
    return aetherType(g_tk[i].s, j < g_ntk ? g_tk[j].s : g_tk[g_ntk - 1].s + g_tk[g_ntk - 1].n);
}

/* the names an Aether line already mended declares: each `let x: T`, `let
 * (v, ok) = try_parse_int(...)` and `loop x in ... {` on it */
static void learnAetherLine(int s, int fn) {
    for (int i = 0; i < g_ntk; i++) {
        if (tIs(i, "let") && g_tk[i + 1].k == PY_P_ID && tIs(i + 2, ":")) {
            int eq = i + 3;
            while (eq < g_ntk && !tIs(eq, "=") && !tIs(eq, ";")) eq++;
            if (eq < g_ntk && eq > i + 3) {
                PT t = aetherTypeAt(i + 3, eq);
                if (t.k != PY_Y_UNK) varSet(g_tk[i + 1].s, g_tk[i + 1].n, t, fn, s);
            }
        } else if (tIs(i, "let") && tIs(i + 1, "(") && g_tk[i + 2].k == PY_P_ID && tIs(i + 3, ",") &&
                   g_tk[i + 4].k == PY_P_ID && tIs(i + 5, ")") && tIs(i + 6, "=")) {
            PT t = tIs(i + 7, "try_parse_int") ? mk(PY_Y_INT) : tIs(i + 7, "try_parse_real") ? mk(PY_Y_REAL) : mk(PY_Y_UNK);
            if (t.k != PY_Y_UNK) {
                varSet(g_tk[i + 2].s, g_tk[i + 2].n, t, fn, s);
                varSet(g_tk[i + 4].s, g_tk[i + 4].n, mk(PY_Y_BOOL), fn, s);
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
        } else if (tIs(i, "let") && g_tk[i + 1].k == PY_P_ID && tIs(i + 2, "=") && (i == 0 || tIs(i - 1, ";") ||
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
            if (end > i + 3 && xRange(i + 3, end, v, sizeof(v), &vt, &vp) && vt.k >= PY_Y_INT && vt.k <= PY_Y_BOOL)
                varSet(g_tk[i + 1].s, g_tk[i + 1].n, vt, fn, s);
        } else if (g_tk[i].k == PY_P_ID && tIs(i + 1, "=") && g_tk[i + 2].k == PY_P_ID && tIs(i + 3, ";") &&
                   (i == 0 || tIs(i - 1, "{") || tIs(i - 1, ";") || tIs(i - 1, "}"))) {
            /* `best = subj;` in a mended line types Python's `best = None` */
            PVar *v = varFind(g_tk[i].s, g_tk[i].n);
            PVar *r = varFind(g_tk[i + 2].s, g_tk[i + 2].n);
            if (v && v->t.k == PY_Y_UNK && r && r->t.k != PY_Y_UNK && r->t.k != PY_Y_NONE) v->t = r->t;
        } else if (tIs(i, "loop") && g_tk[i + 1].k == PY_P_ID && tIs(i + 2, "in")) {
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
                varSet(g_tk[i + 1].s, g_tk[i + 1].n, mk(PY_Y_INT), fn, s);
                continue;
            }
            char v[1400];
            PT t;
            int p;
            if (!xRange(i + 3, brace, v, sizeof(v), &t, &p)) continue;
            PT et = t.k == PY_Y_LIST ? mk(t.e) : (t.k == PY_Y_MAP || t.k == PY_Y_TEXT) ? mk(PY_Y_TEXT) : mk(PY_Y_UNK);
            if (et.k != PY_Y_UNK) varSet(g_tk[i + 1].s, g_tk[i + 1].n, et, fn, s);
        }
    }
}

static void learnUnit(int s, bool second) {
    const char *a, *b;
    unitCode(s, &a, &b);
    int fn = g_fnOf[s];
    g_curFn = fn;
    g_curUnit = s;
    if (!lexLines(s, g_ue[s])) return;
    /* Aether's own lines */
    if ((aetherLine(a, b) || tIs(0, "let") || tIs(0, "loop")) && !tIs(0, "fn")) {
        learnAetherLine(s, fn);
        return;
    }
    if (tIs(0, "fn") && g_tk[1].k == PY_P_ID && tIs(2, "(")) {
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
            if (g_tk[i].k == PY_P_ID && tIs(i + 1, ":") && f->np < 8) {
                int j = i + 2, d = 0;
                while (j < g_ntk && !(d == 0 && (tIs(j, ",") || tIs(j, ")")))) {
                    if (tIs(j, "[")) d++;
                    else if (tIs(j, "]")) d--;
                    j++;
                }
                snprintf(f->pn[f->np], 32, "%.*s", g_tk[i].n, g_tk[i].s);
                f->pt[f->np] = aetherTypeAt(i + 2, j);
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
            f->ret = aetherTypeAt(i + 2, j);
            f->hasRet = f->ret.k != PY_Y_UNK;
        }
        return;
    }
    /* Python's */
    if (tIs(0, "def") && g_tk[1].k == PY_P_ID && tIs(2, "(")) {
        /* a class's method: `self` is its record (a model tester's round 1388) */
        int mi = -1, ci = methodAt(s, &mi);
        PFn *f = ci >= 0 ? fnAtLine(s) : fnFind(g_tk[1].s, g_tk[1].n);
        if (!f && g_nfn < 32) {
            f = &g_fns[g_nfn++];
            memset(f, 0, sizeof(*f));
            snprintf(f->name, sizeof(f->name), "%.*s", g_tk[1].n, g_tk[1].s);
            f->line = s;
            f->cls = ci + 1;
            int i = 3;
            if (ci >= 0 && tIs(3, "self")) i = tIs(4, ",") ? 5 : 4;
            for (; i < g_ntk && !tIs(i, ")"); i++) {
                if (g_tk[i].k != PY_P_ID || f->np == 8) continue;
                snprintf(f->pn[f->np], 32, "%.*s", g_tk[i].n, g_tk[i].s);
                f->pt[f->np] = mk(PY_Y_UNK);
                /* a type hint, `xs: list`, `n: int` */
                if (tIs(i + 1, ":")) {
                    int j = i + 2, d = 0;
                    while (j < g_ntk && !(d == 0 && (tIs(j, ",") || tIs(j, ")")))) {
                        if (tIs(j, "[")) d++;
                        else if (tIs(j, "]")) d--;
                        j++;
                    }
                    if (j > i + 2) f->pt[f->np] = pyAnnType(g_tk[i + 2].s, g_tk[j - 1].s + g_tk[j - 1].n);
                    i = j - 1;
                }
                f->np++;
            }
            /* `-> float` */
            int rp = closeOf(2);
            if (rp > 0 && tIs(rp + 1, "->") && tIs(g_ntk - 1, ":") && g_ntk - 2 >= rp + 2) {
                PT rt = pyAnnType(g_tk[rp + 2].s, g_tk[g_ntk - 2].s + g_tk[g_ntk - 2].n);
                if (rt.k != PY_Y_UNK) {
                    f->ret = rt;
                    f->hasRet = true;
                }
            }
        }
        if (f && !f->aether) {
            for (int i = 0; i < f->np; i++)
                varSet(f->pn[i], (int)strlen(f->pn[i]), f->pt[i], s, s);
            if (ci >= 0) varSet("self", 4, mk2(PY_Y_REC, ci), s, s);
        }
        return;
    }
    if (tIs(0, "for")) {
        int in = 1;
        while (in < g_ntk && !tIs(in, "in")) in++;
        int colon = g_ntk - 1;
        if (in >= g_ntk || !tIs(colon, ":")) return;
        if (in == 2 && g_tk[1].k == PY_P_ID) {
            int kind;
            PT t = iterType(in + 1, colon, &kind);
            if (t.k != PY_Y_UNK) varSet(g_tk[1].s, g_tk[1].n, t, fn, s);
        } else if (in == 4 && g_tk[1].k == PY_P_ID && tIs(2, ",") && g_tk[3].k == PY_P_ID) {
            /* `for i, x in enumerate(xs):`, `for k, v in m.items():` */
            if (tIs(5, "enumerate") && tIs(6, "(") && closeOf(6) == colon - 1) {
                int kind, ie = colon - 1;
                /* `enumerate(xs, 1)`: its start (walked ahead of round 1434) */
                if (ie - 2 > 7 && tIs(ie - 2, ",") && g_tk[ie - 1].k == PY_P_NUM) ie -= 2;
                /* `enumerate(xs, start=1)` (walked ahead of round 1484) */
                else if (ie - 4 > 7 && tIs(ie - 4, ",") && tIs(ie - 3, "start") && tIs(ie - 2, "=") &&
                         g_tk[ie - 1].k == PY_P_NUM)
                    ie -= 4;
                PT t = iterType(7, ie, &kind);
                varSet(g_tk[1].s, g_tk[1].n, mk(PY_Y_INT), fn, s);
                if (t.k != PY_Y_UNK) varSet(g_tk[3].s, g_tk[3].n, t, fn, s);
            } else if (tIs(colon - 1, ")") && tIs(colon - 2, "(") && tIs(colon - 3, "items") &&
                       tIs(colon - 4, ".")) {
                char v[1400];
                PT t;
                int p;
                int a0 = in + 1, b0 = colon - 4;
                if (tIs(a0, "sorted") && tIs(a0 + 1, "(")) return;
                if (xRange(a0, b0, v, sizeof(v), &t, &p) && t.k == PY_Y_MAP) {
                    varSet(g_tk[1].s, g_tk[1].n, mk(PY_Y_TEXT), fn, s);
                    if (t.e != PY_Y_UNK) varSet(g_tk[3].s, g_tk[3].n, mk(t.e), fn, s);
                }
            } else {
                /* `for b, n in top:` over a list of a record of two fields, `books.most_common(2)` (walked ahead of
                   round 1484) */
                char v[1400];
                PT t;
                int p;
                if (xRange(in + 1, colon, v, sizeof(v), &t, &p) && t.k == PY_Y_LIST && t.e == PY_Y_REC && t.ee >= 0 &&
                    t.ee < g_nrec && g_rec[t.ee].nf == 2) {
                    varSet(g_tk[1].s, g_tk[1].n, g_rec[t.ee].ft[0], fn, s);
                    varSet(g_tk[3].s, g_tk[3].n, g_rec[t.ee].ft[1], fn, s);
                }
            }
        }
        return;
    }
    if (tIs(0, "return") && fn && (g_ntk == 1 || (g_ntk == 2 && tIs(1, "None")))) {
        for (int i = 0; i < g_nfn; i++)
            if (g_fns[i].line == fn) g_fns[i].ntup = -2;
        if (g_ntk == 1) return;
    }
    if (tIs(0, "return") && g_ntk > 1 && fn) {
        for (int i = 0; i < g_nfn; i++) {
            if (g_fns[i].line != fn || g_fns[i].aether) continue;
            char v[1400];
            PT t;
            int p;
            {
                /* `return entries, bad`: Aether's `ret (entries, bad);` of a `-> (Entry[], Int)` (a model tester's
                   Python series, walked ahead of round 1436) */
                int a0 = 1, b0 = g_ntk, cs[3];
                if (tIs(1, "(") && closeOf(1) == g_ntk - 1) a0 = 2, b0 = g_ntk - 1;
                int nc = topCommas(a0, b0, cs, 3);
                if (nc != 0) {
                    PFn *f = &g_fns[i];
                    if (nc < 0 || f->ntup < 0) {
                        if (f->ntup != -2) f->ntup = -1;
                        continue;
                    }
                    PT pt[4];
                    bool ok = true;
                    for (int k = 0, a = a0; k <= nc && ok; k++) {
                        int b = k < nc ? cs[k] : b0;
                        char tb[48];
                        ok = xRange(a, b, v, sizeof(v), &pt[k], &p) && typeName(pt[k], tb, sizeof(tb));
                        a = b + 1;
                    }
                    if (!ok) continue;
                    if (!f->ntup) {
                        f->ntup = nc + 1;
                        for (int k = 0; k <= nc; k++) f->tup[k] = pt[k];
                    } else if (f->ntup != nc + 1) {
                        f->ntup = -1;
                    }
                    continue;
                }
            }
            g_pos = 1;
            /* the whole of it: `return name, scores` is a tuple, not `name` */
            if (xE(v, sizeof(v), &t, &p) && t.k != PY_Y_UNK && atEnd()) {
                g_fns[i].ret = t;
                g_fns[i].hasRet = true;
            }
        }
        return;
    }
    /* `try:` bodies are plain statements below; `x = e` and `a, b = e1, e2` */
    if (g_tk[0].k == PY_P_ID && tIs(1, "=")) {
        PVar *v = varFind(g_tk[0].s, g_tk[0].n);
        /* `e = parse(line)` of a function that gives a record */
        if (g_tk[2].k == PY_P_ID && tIs(3, "(") && closeOf(3) == g_ntk - 1) {
            PFn *rf = fnFind(g_tk[2].s, g_tk[2].n);
            int ri = rf && !rf->aether ? recIdx(rf->line) : -1;
            if (ri >= 0) {
                /* a class's value or `None`: the name holds the class's (walked ahead of round 1482) */
                varSet(g_tk[0].s, g_tk[0].n, mk2(PY_Y_REC, g_rec[ri].of ? g_rec[ri].of - 1 : ri), fn, v && v->fn == fn ? 0 : s);
                return;
            }
        }
        g_pos = 2;
        char x[1400];
        PT t;
        int p;
        bool ok = xE(x, sizeof(x), &t, &p) && atEnd();
        if (!ok) {
            /* `best = max(m, key=...)` names a key of m */
            if ((tIs(2, "max") || tIs(2, "min")) && tIs(3, "(") && g_tk[4].k == PY_P_ID && tIs(5, ",")) {
                PVar *m = varFind(g_tk[4].s, g_tk[4].n);
                if (m && m->t.k == PY_Y_MAP) {
                    t = mk(PY_Y_TEXT);
                    ok = true;
                } else if (m && m->t.k == PY_Y_LIST && m->t.e == PY_Y_REC) {
                    t = itemOf(m->t); /* one of a list of records */
                    ok = true;
                }
            }
        }
        /* `sorted({e.name for e in entries})`, `{...}` a set: a list as well (walked ahead of round 1436) */
        int clb = 2, crb = g_ntk - 1;
        if (tIs(2, "sorted") && tIs(3, "(") && closeOf(3) == g_ntk - 1 && (tIs(4, "[") || tIs(4, "{")) &&
            closeOf(4) == g_ntk - 2)
            clb = 4, crb = g_ntk - 2;
        /* `{n: sum(r.score for r in rs) / len(rs) for n, rs in m.items()}`: a map of the value's type (walked ahead
           of round 1482) */
        if (!ok && clb == 2 && tIs(2, "{") && closeOf(2) == crb) {
            int colon = -1, fo = -1, d = 0;
            bool pair = false;
            for (int j = 3; j < crb && fo < 0; j++) {
                if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
                else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
                else if (d == 0 && colon < 0 && tIs(j, ":")) colon = j;
                else if (d == 0 && colon > 0 && tIs(j, "for") && g_tk[j + 1].k == PY_P_ID) {
                    if (tIs(j + 2, "in")) fo = j;
                    else if (tIs(j + 2, ",") && g_tk[j + 3].k == PY_P_ID && tIs(j + 4, "in")) fo = j, pair = true;
                }
            }
            if (colon > 3 && fo > colon + 1) {
                int ie = fo + (pair ? 5 : 3), d2 = 0;
                for (; ie < crb; ie++) {
                    if (tIs(ie, "(") || tIs(ie, "[")) d2++;
                    else if (tIs(ie, ")") || tIs(ie, "]")) d2--;
                    else if (d2 == 0 && tIs(ie, "if")) break;
                }
                PT it = mk(PY_Y_UNK);
                if (pair) {
                    char mx[1400], tb0[48];
                    PT mt;
                    int mp;
                    if (ie - 4 > fo + 5 && tIs(ie - 1, ")") && tIs(ie - 2, "(") && tIs(ie - 3, "items") && tIs(ie - 4, ".") &&
                        xRange(fo + 5, ie - 4, mx, sizeof(mx), &mt, &mp) && mt.k == PY_Y_MAP &&
                        (scalarName(mt.e) || typeName(valT(mt), tb0, sizeof(tb0)))) {
                        it = mk(PY_Y_TEXT);
                        varSet(g_tk[fo + 3].s, g_tk[fo + 3].n, valT(mt), fn, s);
                    }
                } else {
                    int kind;
                    it = iterType(fo + 3, ie, &kind);
                }
                if (it.k != PY_Y_UNK) {
                    varSet(g_tk[fo + 1].s, g_tk[fo + 1].n, it, fn, s);
                    char kx2[600], vx2[1400];
                    PT kt2, vt2;
                    int kp2, vp2;
                    if (xRange(3, colon, kx2, sizeof(kx2), &kt2, &kp2) && kt2.k == PY_Y_TEXT &&
                        xRange(colon + 1, fo, vx2, sizeof(vx2), &vt2, &vp2) && scalarName(vt2.k)) {
                        t = mk2(PY_Y_MAP, vt2.k);
                        ok = true;
                    }
                    if (!lexLines(s, g_ue[s])) return;
                }
            }
        }
        if (!ok && (tIs(clb, "[") || tIs(clb, "{")) && closeOf(clb) == crb) {
            /* `[int(x) for x in rest.split()]`: a list of the item's type */
            int fo = -1, d = 0;
            bool pair = false;
            for (int j = clb + 1; j < crb && fo < 0; j++) {
                if (d == 0 && tIs(clb, "{") && tIs(j, ":")) break; /* a dict's */
                if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
                else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
                else if (d == 0 && tIs(j, "for") && g_tk[j + 1].k == PY_P_ID && tIs(j + 2, "in")) fo = j;
                else if (d == 0 && tIs(j, "for") && g_tk[j + 1].k == PY_P_ID && tIs(j + 2, ",") &&
                         g_tk[j + 3].k == PY_P_ID && tIs(j + 4, "in"))
                    fo = j, pair = true; /* `[s for s, n in m.items() if n < LOW]` (walked ahead of round 1434) */
            }
            /* `{r.subject for rs in m.values() for r in rs}`: a loop in a loop (walked ahead of round 1482) */
            int fo2 = -1;
            if (fo > clb + 1 && !pair) {
                int d3 = 0;
                for (int j = fo + 3; j < crb && fo2 < 0; j++) {
                    if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d3++;
                    else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d3--;
                    else if (d3 == 0 && tIs(j, "for") && g_tk[j + 1].k == PY_P_ID && tIs(j + 2, "in")) fo2 = j;
                }
            }
            if (fo2 > 0) {
                int ie = fo2 + 3, d2 = 0, kind;
                for (; ie < crb; ie++) {
                    if (tIs(ie, "(") || tIs(ie, "[")) d2++;
                    else if (tIs(ie, ")") || tIs(ie, "]")) d2--;
                    else if (d2 == 0 && tIs(ie, "if")) break;
                }
                PT it1 = mk(PY_Y_UNK);
                char mx[1400];
                PT mt;
                int mp;
                if (fo2 - 4 > fo + 3 && tIs(fo2 - 1, ")") && tIs(fo2 - 2, "(") && tIs(fo2 - 3, "values") &&
                    tIs(fo2 - 4, ".")) {
                    if (xRange(fo + 3, fo2 - 4, mx, sizeof(mx), &mt, &mp) && mt.k == PY_Y_MAP && mt.e != PY_Y_UNK)
                        it1 = valT(mt);
                } else {
                    it1 = iterType(fo + 3, fo2, &kind);
                }
                if (it1.k != PY_Y_UNK) {
                    varSet(g_tk[fo + 1].s, g_tk[fo + 1].n, it1, fn, s);
                    PT it2 = iterType(fo2 + 3, ie, &kind);
                    if (it2.k != PY_Y_UNK) {
                        varSet(g_tk[fo2 + 1].s, g_tk[fo2 + 1].n, it2, fn, s);
                        char x2[1400];
                        PT et;
                        int ep;
                        if (xRange(clb + 1, fo, x2, sizeof(x2), &et, &ep) && et.k != PY_Y_UNK) {
                            t = listOf(et);
                            ok = true;
                        }
                    }
                }
                if (!lexLines(s, g_ue[s])) return;
            } else if (fo > clb + 1) {
                int ie = fo + (pair ? 5 : 3), d2 = 0;
                for (; ie < crb; ie++) {
                    if (tIs(ie, "(") || tIs(ie, "[")) d2++;
                    else if (tIs(ie, ")") || tIs(ie, "]")) d2--;
                    else if (d2 == 0 && tIs(ie, "if")) break;
                }
                int kind;
                PT it = mk(PY_Y_UNK);
                if (pair) {
                    char mx[1400];
                    PT mt;
                    int mp;
                    if (ie - 4 > fo + 5 && tIs(ie - 1, ")") && tIs(ie - 2, "(") && tIs(ie - 3, "items") && tIs(ie - 4, ".") &&
                        xRange(fo + 5, ie - 4, mx, sizeof(mx), &mt, &mp) && mt.k == PY_Y_MAP && scalarName(mt.e)) {
                        it = mk(PY_Y_TEXT);
                        varSet(g_tk[fo + 3].s, g_tk[fo + 3].n, valT(mt), fn, s);
                    }
                } else {
                    it = iterType(fo + 3, ie, &kind);
                }
                if (it.k != PY_Y_UNK) {
                    varSet(g_tk[fo + 1].s, g_tk[fo + 1].n, it, fn, s);
                    char x2[1400];
                    PT et;
                    int ep;
                    if (xRange(clb + 1, fo, x2, sizeof(x2), &et, &ep) && et.k != PY_Y_UNK) {
                        t = listOf(et);
                        ok = true;
                        if (!lexLines(s, g_ue[s])) return;
                    }
                }
            }
        }
        if (!ok) {
            if (!v) varSet(g_tk[0].s, g_tk[0].n, mk(PY_Y_UNK), fn, s);
            return;
        }
        if (((t.k == PY_Y_MAP || t.k == PY_Y_LIST) && t.e == PY_Y_UNK) || (t.k == PY_Y_MAP && t.e == PY_Y_LIST && t.ee == PY_Y_UNK))
            t = containerUse(g_tk[0].s, g_tk[0].n, fn, t);
        if (!lexLines(s, g_ue[s])) return;
        if (!v || v->fn != fn) varSet(g_tk[0].s, g_tk[0].n, t, fn, s);
        else varSet(g_tk[0].s, g_tk[0].n, t, fn, 0);
        return;
    }
    {
        /* `name, sep, rest = line.partition(":")`: three texts */
        if (g_tk[0].k == PY_P_ID && tIs(1, ",") && g_tk[2].k == PY_P_ID && tIs(3, ",") && g_tk[4].k == PY_P_ID && tIs(5, "=") &&
            tIs(g_ntk - 1, ")")) {
            int c = g_ntk - 1, d = 0, open = -1;
            for (int j = c; j > 6; j--) {
                if (tIs(j, ")")) d++;
                else if (tIs(j, "(") && --d == 0) {
                    open = j;
                    break;
                }
            }
            if (open > 7 && tIs(open - 1, "partition") && tIs(open - 2, ".")) {
                for (int q = 0; q <= 4; q += 2)
                    varSet(g_tk[q].s, g_tk[q].n, mk(PY_Y_TEXT), fn, s);
                return;
            }
        }
        /* `name, scores = parsed`: a function's record, its fields in order */
        int nn = 0;
        while (g_tk[nn].k == PY_P_ID && tIs(nn + 1, ",")) nn += 2;
        if (nn >= 2 && g_tk[nn].k == PY_P_ID && tIs(nn + 1, "=") && g_tk[nn + 2].k == PY_P_ID && nn + 3 == g_ntk) {
            PVar *rv = varFind(g_tk[nn + 2].s, g_tk[nn + 2].n);
            if (rv && rv->t.k == PY_Y_REC && rv->t.e >= 0 && rv->t.e < g_nrec && !g_rec[rv->t.e].cls &&
                g_rec[rv->t.e].nf == nn / 2 + 1) {
                for (int q = 0; q <= nn; q += 2)
                    varSet(g_tk[q].s, g_tk[q].n, g_rec[rv->t.e].ft[q / 2], fn, s);
                return;
            }
        }
    }
    {
        /* `name, subject, s = parts`: each name an item of the list; a name a first pass saw with no type, `sku =
           sku.upper()` before `parts` had one, takes it now (a model tester's Python series, walked ahead of round
           1434) */
        int j = 0;
        while (g_tk[j].k == PY_P_ID && tIs(j + 1, ",")) j += 2;
        if (j >= 2 && g_tk[j].k == PY_P_ID && tIs(j + 1, "=") && g_tk[j + 2].k == PY_P_ID && j + 3 == g_ntk) {
            PVar *lv = varFind(g_tk[j + 2].s, g_tk[j + 2].n);
            if (lv && lv->t.k == PY_Y_LIST && lv->t.e >= PY_Y_INT && lv->t.e <= PY_Y_BOOL) {
                for (int q = 0; q <= j; q += 2)
                    varSet(g_tk[q].s, g_tk[q].n, mk(lv->t.e), fn, s);
                return;
            }
        }
        /* `name, book, days = row.split(",")`: a list made on the line (walked ahead of round 1484) */
        if (j >= 2 && j <= 10 && g_tk[j].k == PY_P_ID && tIs(j + 1, "=") && j + 3 < g_ntk && !tupleComma(j + 2)) {
            char v[1400];
            PT lt;
            int lp;
            if (xRange(j + 2, g_ntk, v, sizeof(v), &lt, &lp) && lt.k == PY_Y_LIST && lt.e >= PY_Y_INT &&
                lt.e <= PY_Y_BOOL) {
                char nm[6][40];
                for (int q = 0; q <= j; q += 2) tokText(q, nm[q / 2], sizeof(nm[0]));
                for (int q = 0; q <= j; q += 2) varSet(nm[q / 2], (int)strlen(nm[q / 2]), mk(lt.e), fn, s);
                return;
            }
        }
    }
    {
        /* `entries, bad = read_entries(lines)` of a function that gives a tuple: each name its part */
        int nn = 0;
        while (g_tk[nn].k == PY_P_ID && tIs(nn + 1, ",")) nn += 2;
        PFn *tf = nn >= 2 && g_tk[nn].k == PY_P_ID && tIs(nn + 1, "=") && g_tk[nn + 2].k == PY_P_ID && tIs(nn + 3, "(") &&
                          closeOf(nn + 3) == g_ntk - 1
                      ? fnFind(g_tk[nn + 2].s, g_tk[nn + 2].n)
                      : NULL;
        if (tf && !tf->aether && tf->ntup == nn / 2 + 1 && recIdx(tf->line) < 0) {
            for (int q = 0; q <= nn; q += 2) varSet(g_tk[q].s, g_tk[q].n, tf->tup[q / 2], fn, s);
            return;
        }
    }
    {
        /* `a, b = e1, e2`, and three or more, `name, book, days = parts[0], parts[1], int(parts[2])` (walked ahead of
           round 1484) */
        int nn = 0;
        while (g_tk[nn].k == PY_P_ID && tIs(nn + 1, ",")) nn += 2;
        if (nn < 2 || nn > 10 || g_tk[nn].k != PY_P_ID || !tIs(nn + 1, "=")) return;
        int cnt = nn / 2 + 1, st[6], en[6], np = 0, d = 0;
        st[0] = nn + 2;
        for (int j = nn + 2; j < g_ntk; j++) {
            if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
            else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
            else if (d == 0 && tIs(j, ",")) {
                if (np + 1 >= cnt) return;
                en[np++] = j;
                st[np] = j + 1;
            }
        }
        en[np++] = g_ntk;
        if (np != cnt) return;
        char nm[6][40];
        for (int q = 0; q < cnt; q++) tokText(2 * q, nm[q], sizeof(nm[q]));
        for (int q = 0; q < cnt; q++) {
            if (!lexLines(s, g_ue[s])) return;
            char x[1400];
            PT t;
            int p;
            bool ok = xRange(st[q], en[q], x, sizeof(x), &t, &p);
            /* `best, n = None, -1`: declared here, its type from a later assignment */
            if (!ok && en[q] == st[q] + 1 && tIs(st[q], "None")) ok = true, t = mk(PY_Y_UNK);
            if (ok) varSet(nm[q], (int)strlen(nm[q]), t, fn, s);
        }
        return;
    }
}

/* the parameters of a Python function, by the calls that pass them */
static void learnCalls(int s) {
    if (!lexLines(s, g_ue[s])) return;
    g_curFn = g_fnOf[s];
    for (int i = 0; i + 1 < g_ntk; i++) {
        if (g_tk[i].k != PY_P_ID || !tIs(i + 1, "(") || (i > 0 && (tIs(i - 1, ".") || tIs(i - 1, "def")))) continue;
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
            if (f->pt[k].k != PY_Y_UNK && !(f->pt[k].k == PY_Y_INT)) continue;
            char v[1400];
            PT t;
            int p;
            if (xRange(pos[k].a, pos[k].b, v, sizeof(v), &t, &p) && t.k != PY_Y_UNK) {
                if (f->pt[k].k == PY_Y_INT && t.k == PY_Y_REAL) f->pt[k] = t;
                else if (f->pt[k].k == PY_Y_UNK) f->pt[k] = t;
            }
        }
    }
}

/* a record's name: `parse_event` gives `Event`, `parse` and `parse_line` `Row` */
static void recName(const char *fn, char *out, size_t n) {
    static const char *const verbs[] = {"parse_", "read_", "get_", "load_", "make_", "build_", "to_", "next_", NULL};
    const char *p = fn;
    for (int i = 0; verbs[i]; i++)
        if (!strncmp(p, verbs[i], strlen(verbs[i]))) {
            p += strlen(verbs[i]);
            break;
        }
    if (!strcmp(p, "parse") || !strcmp(p, "read") || !strcmp(p, "get") || !strcmp(p, "load") || !strcmp(p, "line"))
        p = "";
    size_t k = 0;
    bool up = true;
    for (; *p && k + 1 < n; p++) {
        if (*p == '_') {
            up = true;
            continue;
        }
        out[k++] = up ? (char)toupper((unsigned char)*p) : *p;
        up = false;
    }
    out[k] = '\0';
    if (!k || !isalpha((unsigned char)out[0])) snprintf(out, n, "Row");
}

/* each `class X:` of annotated fields and methods, `@dataclass` or not: an Aether `type` (a model tester's round
 * 1388) */
/* `def __init__(self, name, limit: int = 3):` over `self.name = name`, `self.loans = []` and `self.limit = limit`:
 * the type's fields, each set from a parameter or a literal default; any other line in it, no fields from it
 * (walked ahead of round 1484) */
static void initFields(PRec *rc, int u, const char *me, const char *ub) {
    const char *p = me;
    while (p < ub && *p != '(') p++;
    if (p >= ub) return;
    p++;
    int np = 0;
    bool first = true;
    while (p < ub && *p != ')') {
        while (p < ub && (*p == ' ' || *p == ',')) p++;
        const char *q = p;
        while (q < ub && (isalnum((unsigned char)*q) || *q == '_')) q++;
        if (q == p || q - p >= 32) return;
        const char *e = q;
        int d = 0;
        while (e < ub && !(d == 0 && (*e == ',' || *e == ')'))) {
            if (*e == '[' || *e == '(') d++;
            else if (*e == ']') d--;
            e++;
        }
        if (first) {
            if (q - p != 4 || strncmp(p, "self", 4)) return;
            first = false;
        } else {
            if (np == 8) return;
            snprintf(rc->par[np], 32, "%.*s", (int)(q - p), p);
            rc->part[np] = mk(PY_Y_UNK);
            const char *c = q;
            while (c < e && *c == ' ') c++;
            if (c < e && *c == ':') {
                const char *eq = memchr(c, '=', (size_t)(e - c));
                rc->part[np] = pyAnnType(c + 1, eq ? eq : e);
            } else if (c < e) {
                return; /* a default with no type: not read */
            }
            np++;
        }
        p = e;
    }
    if (first) return;
    PRec t = *rc;
    t.npar = np;
    int ie = blockEnd(u);
    for (int w = nextUnit(u); w && w <= ie; w = nextUnit(w)) {
        const char *wa, *wb;
        lineCode(w, &wa, &wb);
        if (wa >= wb) continue;
        if (!startsWith(wa, wb, "self.") || t.nf == 8) return;
        const char *f = wa + 5, *fe = f;
        while (fe < wb && (isalnum((unsigned char)*fe) || *fe == '_')) fe++;
        if (fe == f || fe - f >= 32) return;
        const char *v = fe;
        while (v < wb && *v == ' ') v++;
        /* `self.loans: list[int] = []`: its type from the hint */
        PT ann = mk(PY_Y_UNK);
        if (v < wb && *v == ':') {
            const char *eq = memchr(v, '=', (size_t)(wb - v));
            if (!eq) return;
            ann = pyAnnType(v + 1, eq);
            if (ann.k == PY_Y_UNK) return;
            v = eq;
        }
        if (v >= wb || *v != '=' || (v + 1 < wb && v[1] == '=')) return;
        v++;
        while (v < wb && *v == ' ') v++;
        size_t vn = (size_t)(wb - v);
        int k = t.nf;
        snprintf(t.f[k], 32, "%.*s", (int)(fe - f), f);
        for (int j = 0; j < k; j++)
            if (!strcmp(t.f[j], t.f[k])) return;
        t.fl[k] = w;
        t.fpar[k] = 0;
        t.fdef[k][0] = '\0';
        for (int i = 0; i < np; i++)
            if (strlen(t.par[i]) == vn && !strncmp(t.par[i], v, vn)) t.fpar[k] = i + 1;
        if (t.fpar[k]) {
            t.ft[k] = t.part[t.fpar[k] - 1];
        } else if (vn == 2 && !strncmp(v, "[]", 2)) {
            t.ft[k] = mk2(PY_Y_LIST, PY_Y_UNK);
            snprintf(t.fdef[k], 48, "[]");
        } else if (vn == 2 && !strncmp(v, "{}", 2)) {
            t.ft[k] = mk2(PY_Y_MAP, PY_Y_UNK);
            snprintf(t.fdef[k], 48, "{}");
        } else if (vn == 4 && !strncmp(v, "True", 4)) {
            t.ft[k] = mk(PY_Y_BOOL);
            snprintf(t.fdef[k], 48, "true");
        } else if (vn == 5 && !strncmp(v, "False", 5)) {
            t.ft[k] = mk(PY_Y_BOOL);
            snprintf(t.fdef[k], 48, "false");
        } else if (vn && vn < 40 && (isdigit((unsigned char)*v) || *v == '-') && strspn(v, "-0123456789.") >= vn) {
            bool real = memchr(v, '.', vn) != NULL;
            t.ft[k] = mk(real ? PY_Y_REAL : PY_Y_INT);
            snprintf(t.fdef[k], 48, "%.*s", (int)vn, v);
        } else if (vn >= 2 && vn < 44 && (*v == '"' || *v == '\'') && v[vn - 1] == *v &&
                   !memchr(v + 1, '"', vn - 2) && !memchr(v + 1, '\\', vn - 2)) {
            t.ft[k] = mk(PY_Y_TEXT);
            snprintf(t.fdef[k], 48, "\"%.*s\"", (int)(vn - 2), v + 1);
        } else {
            return;
        }
        if (ann.k != PY_Y_UNK) {
            if (t.ft[k].k != PY_Y_UNK && t.ft[k].k != ann.k && !(ann.k == PY_Y_REAL && t.ft[k].k == PY_Y_INT)) return;
            if (ann.k == PY_Y_REAL && t.fdef[k][0] && !strchr(t.fdef[k], '.')) strcat(t.fdef[k], ".0");
            t.ft[k] = ann;
        }
        t.nf++;
    }
    t.init = u;
    *rc = t;
}

static void findClasses(void) {
    for (int s = 1; s <= g_nl && g_nrec < 4; s++) {
        if (g_us[s] != s || g_ue[s] != s || !isOpener(s)) continue;
        const char *a, *b;
        lineCode(s, &a, &b);
        if (!startsWord(a, b, "class")) continue;
        const char *c = a + 5;
        while (c < b && *c == ' ') c++;
        const char *ne = c;
        while (ne < b && (isalnum((unsigned char)*ne) || *ne == '_')) ne++;
        if (ne == c || ne - c >= 40 || !isupper((unsigned char)*c)) continue;
        const char *r = ne;
        if (r < b && *r == '(') {
            const char *q = r + 1;
            while (q < b && *q != ')') q++;
            if (q >= b) continue;
            size_t bl = (size_t)(q - r - 1);
            if (bl && !(bl == 6 && !strncmp(r + 1, "object", 6))) continue;
            r = q + 1;
        }
        if (r + 1 != b || *r != ':') continue;
        int body = nextUnit(s);
        if (!body || g_ind[body] <= g_ind[s]) continue;
        PRec rc;
        memset(&rc, 0, sizeof(rc));
        rc.cls = true;
        rc.fn = -1;
        rc.head = s;
        rc.end = blockEnd(s);
        snprintf(rc.tname, sizeof(rc.tname), "%.*s", (int)(ne - c), c);
        bool prop = false;
        for (int u = body; u && u <= rc.end; u = nextUnit(u)) {
            if (g_ind[u] != g_ind[body]) continue;
            const char *ua, *ub;
            lineCode(u, &ua, &ub);
            if (ua < ub && *ua == '@') {
                prop = startsWith(ua, ub, "@property");
                continue;
            }
            if (startsWord(ua, ub, "def")) {
                const char *m = ua + 3;
                while (m < ub && *m == ' ') m++;
                const char *me = m;
                while (me < ub && (isalnum((unsigned char)*me) || *me == '_')) me++;
                if (me - m == 8 && !strncmp(m, "__init__", 8) && !rc.init) initFields(&rc, u, me, ub);
                if (rc.nm < 8 && me > m && me - m < 32) {
                    snprintf(rc.mn[rc.nm], 32, "%.*s", (int)(me - m), m);
                    rc.ml[rc.nm] = u;
                    rc.mprop[rc.nm] = prop;
                    rc.mret[rc.nm] = mk(PY_Y_UNK);
                    const char *ar = NULL;
                    for (const char *q = me; q + 1 < ub; q++)
                        if (q[0] == '-' && q[1] == '>') ar = q + 2;
                    if (ar) rc.mret[rc.nm] = pyAnnType(ar, ub[-1] == ':' ? ub - 1 : ub);
                    rc.nm++;
                }
                prop = false;
                continue;
            }
            prop = false;
            /* a field: `name: str`, `scores: list = field(default_factory=list)`, `count: int = 0` */
            const char *q = ua;
            while (q < ub && (isalnum((unsigned char)*q) || *q == '_')) q++;
            if (q == ua || q >= ub || *q != ':' || q - ua >= 32 || rc.nf == 8) continue;
            const char *eq = NULL;
            for (const char *z = q + 1; z < ub; z++)
                if (*z == '=') {
                    eq = z;
                    break;
                }
            snprintf(rc.f[rc.nf], 32, "%.*s", (int)(q - ua), ua);
            rc.fl[rc.nf] = u;
            rc.ft[rc.nf] = pyAnnType(q + 1, eq ? eq : ub);
            if (eq) {
                const char *d = eq + 1, *de = ub;
                while (d < de && *d == ' ') d++;
                if (de - d == 4 && !strncmp(d, "True", 4)) snprintf(rc.fdef[rc.nf], 48, "true");
                else if (de - d == 5 && !strncmp(d, "False", 5)) snprintf(rc.fdef[rc.nf], 48, "false");
                else if (de > d && de - d < 40 && (isdigit((unsigned char)*d) || *d == '-') &&
                         strspn(d, "-0123456789.") >= (size_t)(de - d))
                    snprintf(rc.fdef[rc.nf], 48, "%.*s%s", (int)(de - d), d,
                             rc.ft[rc.nf].k == PY_Y_REAL && !memchr(d, '.', (size_t)(de - d)) ? ".0" : "");
                else if (de - d >= 2 && (*d == '"' || *d == '\'') && de[-1] == *d && de - d < 44 &&
                         !memchr(d + 1, '"', (size_t)(de - d - 2)) && !memchr(d + 1, '\\', (size_t)(de - d - 2)))
                    snprintf(rc.fdef[rc.nf], 48, "\"%.*s\"", (int)(de - d - 2), d + 1);
            }
            rc.nf++;
        }
        if (!rc.nf && !rc.nm) continue;
        g_rec[g_nrec++] = rc;
    }
}

/* a class's list field whose item no annotation gives: from `x.scores.extend(xs)` and `x.scores.append(v)` */
static void classFieldUse(void) {
    for (int i = 0; i < g_nrec; i++) {
        PRec *r = &g_rec[i];
        if (!r->cls) continue;
        for (int k = 0; k < r->nf; k++) {
            if (r->ft[k].k != PY_Y_LIST || r->ft[k].e != PY_Y_UNK) continue;
            for (int s = 1; s <= g_nl && r->ft[k].e == PY_Y_UNK; s++) {
                if (g_us[s] != s || !lexLines(s, g_ue[s])) continue;
                for (int j = 1; j + 3 < g_ntk; j++) {
                    if (!tIs(j - 1, ".") || !tIs(j, r->f[k]) || !tIs(j + 1, ".") || !tIs(j + 3, "(")) continue;
                    bool ext = tIs(j + 2, "extend"), app = tIs(j + 2, "append");
                    int close = closeOf(j + 3);
                    if ((!ext && !app) || close < 0) continue;
                    char v[1400];
                    PT vt;
                    int vp;
                    int save = g_curFn;
                    g_curFn = g_fnOf[s];
                    bool ok = xRange(j + 4, close, v, sizeof(v), &vt, &vp);
                    g_curFn = save;
                    if (!ok) continue;
                    if (ext && vt.k == PY_Y_LIST && vt.e != PY_Y_UNK) r->ft[k] = vt;
                    else if (app && vt.k >= PY_Y_INT && vt.k <= PY_Y_BOOL) r->ft[k] = mk2(PY_Y_LIST, vt.k);
                    else if (app && vt.k == PY_Y_REC) r->ft[k] = listOf(vt);
                    break;
                }
            }
        }
    }
}

/* each Python function whose returns are `return None` and `return (a, b, c)` of names whose types are known:
 * a record and a `Bool` in Aether */
static void findRecs(void) {
    for (int i = 0; i < g_nfn && g_nrec < 4; i++) {
        PFn *f = &g_fns[i];
        if (f->aether || f->hasRet || f->cls || recIdx(f->line) >= 0) continue;
        int s = f->line, e = blockEnd(s), none = 0, tup = 0;
        PRec r;
        memset(&r, 0, sizeof(r));
        bool bad = false;
        for (int u = nextUnit(s); u && u <= e && !bad; u = nextUnit(u)) {
            if (g_fnOf[u] != s) continue;
            const char *a, *b;
            lineCode(u, &a, &b);
            if (!startsWord(a, b, "return")) continue;
            const char *c = a + 6;
            while (c < b && *c == ' ') c++;
            if (c == b || (b - c == 4 && !strncmp(c, "None", 4))) {
                none++;
                continue;
            }
            if (*c == '(' && b[-1] == ')') {
                c++;
                b--;
            }
            char names[8][32];
            int nf = 0;
            for (const char *p = c;;) {
                while (p < b && *p == ' ') p++;
                const char *q = p;
                while (q < b && (isalnum((unsigned char)*q) || *q == '_')) q++;
                if (q == p || q - p >= 32 || nf == 8 || isdigit((unsigned char)*p)) {
                    bad = true;
                    break;
                }
                snprintf(names[nf++], 32, "%.*s", (int)(q - p), p);
                while (q < b && *q == ' ') q++;
                if (q == b) break;
                if (*q != ',') {
                    bad = true;
                    break;
                }
                p = q + 1;
            }
            if (bad || nf < 2 || (tup && nf != r.nf)) {
                bad = true;
                break;
            }
            if (!tup) {
                r.nf = nf;
                for (int k = 0; k < nf; k++) snprintf(r.f[k], sizeof(r.f[k]), "%s", names[k]);
            }
            tup++;
        }
        if (bad || !tup || !none) continue;
        for (int k = 0; k < r.nf && !bad; k++) {
            PVar *v = varFindIn(r.f[k], (int)strlen(r.f[k]), s);
            if (!v || v->fn != s ||
            !((v->t.k >= PY_Y_INT && v->t.k <= PY_Y_BOOL) || (v->t.k == PY_Y_LIST && v->t.e >= PY_Y_INT && v->t.e <= PY_Y_BOOL)))
            bad = true;
            else r.ft[k] = v->t;
        }
        if (bad) continue;
        r.fn = s;
        recName(f->name, r.tname, sizeof(r.tname));
        g_rec[g_nrec++] = r;
    }
    /* `return None` and `return Result(...)` of one class: the class's value and a `Bool` (a model tester's Python
       series, walked ahead of round 1482) */
    for (int i = 0; i < g_nfn && g_nrec < 4; i++) {
        PFn *f = &g_fns[i];
        if (f->aether || f->cls || recIdx(f->line) >= 0) continue;
        int s = f->line, e = blockEnd(s), none = 0, ci = -1;
        bool bad = false;
        for (int u = nextUnit(s); u && u <= e && !bad; u = nextUnit(u)) {
            if (g_fnOf[u] != s) continue;
            const char *a, *b;
            lineCode(u, &a, &b);
            if (!startsWord(a, b, "return")) continue;
            const char *c = a + 6;
            while (c < b && *c == ' ') c++;
            if (c == b || (b - c == 4 && !strncmp(c, "None", 4))) {
                none++;
                continue;
            }
            const char *q = c;
            while (q < b && (isalnum((unsigned char)*q) || *q == '_')) q++;
            int k = q > c ? classIdx(c, (int)(q - c)) : -1;
            if (k < 0 || q >= b || *q != '(' || b[-1] != ')' || (ci >= 0 && ci != k)) bad = true;
            else ci = k;
        }
        if (bad || ci < 0 || !none) continue;
        PRec r = g_rec[ci];
        r.cls = false;
        r.fn = s;
        r.of = ci + 1;
        r.nm = 0;
        r.head = r.end = 0;
        g_rec[g_nrec++] = r;
    }
}

/* what the passes have learned so far, as one number */
static unsigned long learnedSum(void) {
    unsigned long h = 5381u + (unsigned long)g_nvar * 33u + (unsigned long)g_nfn * 7u + (unsigned long)g_nrec * 131u;
    for (int i = 0; i < g_nvar; i++) {
        const PT *t = &g_var[i].t;
        h = h * 33u + (unsigned long)(t->k + 16 * t->e + 256 * t->ee + 4096 * t->ri + 65536 * t->dd);
    }
    /* a class's field types, learned from its calls (walked ahead of round 1484) */
    for (int i = 0; i < g_nrec; i++)
        for (int k = 0; k < g_rec[i].nf && k < 8; k++)
            h = h * 33u + (unsigned long)(g_rec[i].ft[k].k + 16 * g_rec[i].ft[k].e + 256 * g_rec[i].ft[k].ee);
    for (int i = 0; i < g_nfn; i++) {
        h = h * 33u + (unsigned long)(g_fns[i].hasRet + 2 * (g_fns[i].ntup + 1) + 16 * g_fns[i].ret.k + 256 * g_fns[i].np);
        for (int j = 0; j < g_fns[i].np && j < 8; j++) h = h * 33u + (unsigned long)(g_fns[i].pt[j].k + 16 * g_fns[i].pt[j].e);
    }
    return h;
}

static void learnProgram(void) {
    g_nvar = 0;
    g_nfn = 0;
    g_nrec = 0;
    bool q = g_quiet;
    g_quiet = true;
    findClasses();
    int passes = 3;
    unsigned long last = 0;
    for (int pass = 0; pass < passes; pass++) {
        for (int s = 1; s <= g_nl; s++)
            if (g_us[s] == s) learnUnit(s, pass > 0);
        for (int s = 1; s <= g_nl; s++)
            if (g_us[s] == s) learnCalls(s);
        classFieldUse();
        int had = g_nrec;
        findRecs();
        /* a record found: two more passes, for its calls' names and the lists they go in */
        if (g_nrec > had && passes < pass + 3) passes = pass + 3;
        /* a type still learned in the last pass: another, up to 8, for a chain of them (a loop's name, the list it
           fills, the tuple that gives the list, the map it goes in: a model tester's Python series, walked ahead of
           round 1436) */
        unsigned long sum = learnedSum();
        if (pass + 1 == passes && passes < 8 && sum != last) passes++;
        last = sum;
    }
    g_quiet = q;
}

/* ---- is it Python ---- */

static bool pyOpenerWord(const char *a, const char *b) {
    static const char *const w[] = {"def", "if", "elif", "else", "for", "while", "try", "except", "finally", "with", "class",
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
static PSCAL_THREAD_LOCAL bool g_pySure;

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
        static const char *const w[] = {"print(", "len(", ".append(", ".get(", ".strip()", ".split(", "range(", "True",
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
            static const char *const pm[] = {".split(", ".lower()", ".upper()", ".join(", NULL};
            static const char *const po[] = {".strip()", ".append(", ".startswith(", ".endswith(", ".items()", NULL};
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
            static const char *const cw[] = {"int", "double", "float", "char", "void", "long", "struct", "return",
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
        static const char *const fw[] = {"local", "function", "val", "var", "defmodule", "puts", "object", "const",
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
    g_r.from = from;
    g_r.to = to;
    g_r.close = 0;
    g_r.leave = false;
    g_r.extra[0] = '\0';
    snprintf(g_r.text, sizeof(g_r.text), "%s", out);
    if (to > from)
        snprintf(g_hint, sizeof(g_hint), "this is Python: in Aether lines %d to %d are `%s`.", from, to, out);
    else
        snprintf(g_hint, sizeof(g_hint), "this is Python: in Aether the line is `%s`.", out);
    return g_hint;
}

static const char *leaveOut(int from, int to, const char *why) {
    g_r.from = from;
    g_r.to = to;
    g_r.close = 0;
    g_r.leave = true;
    g_r.extra[0] = '\0';
    snprintf(g_r.text, sizeof(g_r.text), "%s", why);
    if (to > from) snprintf(g_hint, sizeof(g_hint), "this is Python: %s, so leave out lines %d to %d.", why, from, to);
    else snprintf(g_hint, sizeof(g_hint), "this is Python: %s, so leave out line %d.", why, from);
    return g_hint;
}

/* a block head's hint, in parts: `head` (and its `elif` heads), with a `}` as a new line after line e */
static void rClose(int s, const char *head, const char *extra, int e) {
    g_r.from = s;
    g_r.to = s;
    g_r.close = e;
    g_r.leave = false;
    snprintf(g_r.text, sizeof(g_r.text), "%s", head);
    snprintf(g_r.extra, sizeof(g_r.extra), "%s", extra);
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
        if (!strcmp(kw[k], "end") && kwv[k].b == kwv[k].a + 1 && g_tk[kwv[k].a].k == PY_P_STR &&
            g_tk[kwv[k].a].n == 2)
            newline = false;
        else if (!strcmp(kw[k], "sep") && kwv[k].b == kwv[k].a + 1 && g_tk[kwv[k].a].k == PY_P_STR &&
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
        if (pos[i].b == pos[i].a + 1 && g_tk[pos[i].a].k == PY_P_STR && g_tk[pos[i].a].fstr) {
            if (!xFString(pos[i].a, v, sizeof(v), &t, true)) return false;
        } else {
            if (!xRange(pos[i].a, pos[i].b, v, sizeof(v), &t, &p)) return false;
            if (t.k == PY_Y_LIST && t.e == PY_Y_INT && g_preOn && strlen(v) < 200) {
                /* `print("loans", xs)` of a list of numbers, shown as `[10, 30]`: its texts gathered in a loop before
                   it (walked ahead of round 1484) */
                char ln[48], xn[40];
                if (!textsName(v, ln, sizeof(ln)) || !freshName("num", xn, sizeof(xn)) ||
                    !nameFreeAt(xn, (int)strlen(xn)))
                    return false;
                size_t used = strlen(g_pre);
                snprintf(g_pre + used, sizeof(g_pre) - used,
                         "let %s: Text[] = []; loop %s in %s { %s = %s + [int_to_text(%s)]; } ", ln, xn, v, ln, ln, xn);
                if (strlen(g_pre) >= sizeof(g_pre) - 1) return false;
                snprintf(v, sizeof(v), "\"[\" + join(%s, \", \") + \"]\"", ln);
                t = mk(PY_Y_TEXT);
            }
            if (t.k == PY_Y_BOOL || t.k == PY_Y_LIST || t.k == PY_Y_MAP || t.k == PY_Y_UNK) return false;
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
    {
        /* `best = max(by_name[name], key=lambda x: x.score)`: any list of records, by a field, the first largest
           (a model tester's Python series, walked ahead of round 1436) */
        int save = g_pos;
        g_pos++;
        PArg pa[2], kv[2];
        char kw[2][16];
        int np = 0, nk = 0;
        int close = tIs(g_pos, "(") ? callArgs(pa, 2, &np, kw, kv, 2, &nk) : -1;
        g_pos = save;
        if (close == g_ntk - 1 && np == 1 && nk == 1 && !strcmp(kw[0], "key")) {
            int ka = kv[0].a, kb = kv[0].b;
            char L[1400], var[32];
            PT lt;
            int lp, fi = -1;
            if (tIs(ka, "lambda") && g_tk[ka + 1].k == PY_P_ID && tIs(ka + 2, ":") &&
                xRange(pa[0].a, pa[0].b, L, sizeof(L), &lt, &lp) && lt.k == PY_Y_LIST && lt.e == PY_Y_REC &&
                lt.ee >= 0 && lt.ee < g_nrec && strlen(L) < 300) {
                PRec *r = &g_rec[lt.ee];
                tokText(ka + 1, var, sizeof(var));
                if (kb == ka + 6 && tIs(ka + 3, var) && tIs(ka + 4, ".") && g_tk[ka + 5].k == PY_P_ID) {
                    for (int f = 0; f < r->nf; f++)
                        if (tIs(ka + 5, r->f[f])) fi = f;
                } else if (kb == ka + 7 && tIs(ka + 3, var) && tIs(ka + 4, "[") && g_tk[ka + 5].k == PY_P_NUM &&
                           tIs(ka + 6, "]")) {
                    char ix[16];
                    tokText(ka + 5, ix, sizeof(ix));
                    fi = isIntText(ix) ? atoi(ix) : -1;
                    if (fi >= r->nf) fi = -1;
                }
                if (fi >= 0 && (r->ft[fi].k == PY_Y_INT || r->ft[fi].k == PY_Y_REAL || r->ft[fi].k == PY_Y_TEXT)) {
                    char k[40];
                    if (!freshName(var, k, sizeof(k))) return false;
                    if (!strcmp(k, target) && !freshName("x", k, sizeof(k))) return false;
                    bfmt(o, "%s%s%s%s = %s[0]; loop %s in %s { if %s.%s %s %s.%s { %s = %s; } }", decl ? "let " : "",
                         target, decl ? ": " : "", decl ? r->tname : "", L, k, L, k, r->f[fi], isMax ? ">" : "<",
                         target, r->f[fi], target, k);
                    return o->ok;
                }
            }
        }
    }
    g_pos++;
    if (!eat("(") || !atK(PY_P_ID)) return false;
    char m[40];
    tokText(g_pos, m, sizeof(m));
    PVar *mv = varFind(m, (int)strlen(m));
    if (mv && mv->t.k == PY_Y_LIST && mv->t.e == PY_Y_REC && mv->t.ee >= 0 && mv->t.ee < g_nrec) {
        /* `slowest = max(events, key=lambda e: e[2])` over records: the first largest, as a loop (a model
         * tester's round 1386) */
        PRec *r = &g_rec[mv->t.ee];
        g_pos++;
        if (!eat(",") || !eat("key") || !eat("=") || !eat("lambda") || !atK(PY_P_ID)) return false;
        char var[32];
        tokText(g_pos, var, sizeof(var));
        g_pos++;
        if (!eat(":") || !eat(var) || !eat("[") || !atK(PY_P_NUM)) return false;
        char ix[16];
        tokText(g_pos, ix, sizeof(ix));
        g_pos++;
        int fi = isIntText(ix) ? atoi(ix) : -1;
        if (fi < 0 || fi >= r->nf || !eat("]") || !eat(")") || !atEnd()) return false;
        if (r->ft[fi].k != PY_Y_INT && r->ft[fi].k != PY_Y_REAL && r->ft[fi].k != PY_Y_TEXT) return false;
        char k[40];
        if (!freshName(var, k, sizeof(k))) return false;
        if (!strcmp(k, target) && !freshName("x", k, sizeof(k))) return false;
        bfmt(o, "%s%s%s%s = %s[0]; loop %s in %s { if %s.%s %s %s.%s { %s = %s; } }", decl ? "let " : "", target,
             decl ? ": " : "", decl ? r->tname : "", m, k, m, k, r->f[fi], isMax ? ">" : "<", target, r->f[fi], target,
             k);
        return o->ok;
    }
    if (!mv || mv->t.k != PY_Y_MAP || mv->t.e == PY_Y_UNK) return false;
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
        if (!atK(PY_P_ID)) return false;
        tokText(g_pos, var, sizeof(var));
        g_pos++;
        if (!eat(":")) return false;
        bool tuple = eat("(");
        neg = eat("-");
        if (!eat(m) || !eat("[") || !eat(var) || !eat("]")) return false;
        if (tuple) {
            if (!eat(",")) return false;
            if (eat(var)) ties = 2;
            else if (eat("[") && eat("-") && eat("ord") && eat("(") && atK(PY_P_ID)) {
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
static bool xSortedKey(PBuf *o, int s, int sp, const char *nm, bool forceDecl, const char *loopName);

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
        g_pre[0] = 0;
        g_preOn = tIs(0, "if");
        bool hok = xRange(1, colon, c, sizeof(c), &t, &p);
        g_preOn = false;
        if (!hok) return false;
        if (g_pre[0]) bput(o, g_pre);
        if (t.k == PY_Y_LIST || t.k == PY_Y_MAP || t.k == PY_Y_TEXT) {
            /* `if xs:` tests that it is not empty */
            char tmp[1500];
            snprintf(tmp, sizeof(tmp), "length(%s) > 0", c);
            snprintf(c, sizeof(c), "%s", tmp);
        } else if (t.k != PY_Y_BOOL) {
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
            if (!xRange(1, colon, c, sizeof(c), &t, &p) || t.k != PY_Y_BOOL) return false;
            bfmt(o, "loop %s {", c);
        }
        *kind = 4;
    } else if (tIs(0, "for")) {
        int in = 1;
        while (in < colon && !tIs(in, "in")) in++;
        if (in >= colon) return false;
        *kind = 4;
        if (in == 2 && g_tk[1].k == PY_P_ID) {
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
                if (np == 2 && (!xRange(pos[0].a, pos[0].b, lo, sizeof(lo), &lt, &lp) || lt.k != PY_Y_INT)) return false;
                PArg h = pos[np - 1];
                if (!xRange(h.a, h.b, hi, sizeof(hi), &ht, &hp) || ht.k != PY_Y_INT) return false;
                bfmt(o, "loop %s in %s..%s {", x, lo, hi);
                return o->ok;
            }
            /* `for name in sorted(averages, key=lambda n: (-averages[n], n)):`: the list sorted first, as
               `names = sorted(...)` is, then a loop over it (walked ahead of round 1482) */
            if (tIs(a, "sorted") && tIs(a + 1, "(") && closeOf(a + 1) == colon - 1) {
                bool keyArg = false;
                for (int j = a + 3; j + 1 < colon - 1; j++)
                    if (tIs(j - 1, ",") && tIs(j, "key") && tIs(j + 1, "=")) keyArg = true;
                if (keyArg) {
                    char nm[40], base[40];
                    snprintf(base, sizeof(base), "%ss", strlen(x) > 1 ? x : "order");
                    if (!freshName(base, nm, sizeof(nm)) && !freshName("order", nm, sizeof(nm))) return false;
                    if (!xSortedKey(o, s, a, nm, true, x)) return false;
                    bfmt(o, " loop %s in %s {", x, nm);
                    return o->ok;
                }
            }
            if (!xRange(a, colon, c, sizeof(c), &t, &p)) return false;
            if (t.k == PY_Y_MAP) {
                char tmp[1500];
                snprintf(tmp, sizeof(tmp), "keys(%s)", c);
                snprintf(c, sizeof(c), "%s", tmp);
            } else if (t.k != PY_Y_LIST && t.k != PY_Y_TEXT) {
                return false;
            }
            if (tIs(a, "[") && closeOf(a) == colon - 1) {
                /* `for line in ["a,1", "b,2"]:`: a loop over a list literal is TYPE-001 in Aether, so the list is
                 * named first */
                char tb[48], nm[40], base[40];
                const char *tn = typeName(t, tb, sizeof(tb));
                snprintf(base, sizeof(base), "%ss", x);
                if (!tn || (!freshName(base, nm, sizeof(nm)) && !freshName("items", nm, sizeof(nm)))) return false;
                bfmt(o, "let %s: %s = %s; loop %s in %s {", nm, tn, c, x, nm);
                return o->ok;
            }
            bfmt(o, "loop %s in %s {", x, c);
            return o->ok;
        }
        if (in == 4 && g_tk[1].k == PY_P_ID && tIs(2, ",") && g_tk[3].k == PY_P_ID) {
            char i[40], x[40];
            tokText(1, i, sizeof(i));
            tokText(3, x, sizeof(x));
            int a = in + 1;
            if (tIs(a, "enumerate") && tIs(a + 1, "(") && closeOf(a + 1) == colon - 1) {
                /* `enumerate(xs, 1)`: i from 1, the item `xs[i - 1]` (a model tester's Python series, walked ahead of
                   round 1434) */
                int ie = colon - 1;
                char k0[24] = "";
                if (ie - 2 > a + 2 && tIs(ie - 2, ",") && g_tk[ie - 1].k == PY_P_NUM && g_tk[ie - 1].n < 8) {
                    tokText(ie - 1, k0, sizeof(k0));
                    for (const char *d = k0; *d; d++)
                        if (!isdigit((unsigned char)*d)) return false;
                    ie -= 2;
                } else if (ie - 4 > a + 2 && tIs(ie - 4, ",") && tIs(ie - 3, "start") && tIs(ie - 2, "=") &&
                           g_tk[ie - 1].k == PY_P_NUM && g_tk[ie - 1].n < 8) {
                    /* `enumerate(xs, start=1)` (walked ahead of round 1484) */
                    tokText(ie - 1, k0, sizeof(k0));
                    for (const char *d = k0; *d; d++)
                        if (!isdigit((unsigned char)*d)) return false;
                    ie -= 4;
                }
                if (!xRange(a + 2, ie, c, sizeof(c), &t, &p) || t.k != PY_Y_LIST) return false;
                char tn[40], tb2[48];
                /* a list of records too, `for rank, m in enumerate(ranked, 1):` (walked ahead of round 1484) */
                const char *et = t.e == PY_Y_REC ? typeName(itemOf(t), tb2, sizeof(tb2)) : scalarName(t.e);
                if (!et) return false;
                snprintf(tn, sizeof(tn), "%s", et);
                if (k0[0] && strcmp(k0, "0")) {
                    if (p < PR_ATOM) return false;
                    bfmt(o, "loop %s in %s..length(%s) + %s { let %s: %s = %s[%s - %s];", i, k0, c, k0, x, tn, c, i, k0);
                } else
                    bfmt(o, "loop %s in 0..length(%s) { let %s: %s = %s[%s];", i, c, x, tn, c, i);
                return o->ok;
            }
            {
                /* `for b, n in top:` over a list of a record of two fields, `books.most_common(2)`: each one's fields
                   (walked ahead of round 1484) */
                bool items = tIs(colon - 1, ")") && tIs(colon - 2, "(") && tIs(colon - 3, "items");
                char pn[40], tb0[48], tb1[48], hpre[sizeof(g_pre)];
                /* its list's own loop, `books.most_common()`, goes before it */
                bool preWas = g_preOn;
                g_pre[0] = '\0';
                g_preOn = !g_quiet;
                bool xok = !items && xRange(a, colon, c, sizeof(c), &t, &p);
                g_preOn = preWas;
                snprintf(hpre, sizeof(hpre), "%s", g_pre);
                g_pre[0] = '\0';
                if (xok && t.k == PY_Y_LIST && t.e == PY_Y_REC && t.ee >= 0 && t.ee < g_nrec && g_rec[t.ee].nf == 2) {
                    PRec *r = &g_rec[t.ee];
                    const char *t0 = typeName(r->ft[0], tb0, sizeof(tb0)), *t1 = typeName(r->ft[1], tb1, sizeof(tb1));
                    if (!t0 || !t1 || !freshName("pair", pn, sizeof(pn)) || !strcmp(i, x)) return false;
                    bfmt(o, "%sloop %s in %s { let %s: %s = %s.%s; let %s: %s = %s.%s;", hpre, pn, c, i, t0, pn,
                         r->f[0], x, t1, pn, r->f[1]);
                    return o->ok;
                }
            }
            /* `for k, v in m.items():`, `sorted(m.items())` */
            bool sortedItems = tIs(a, "sorted") && tIs(a + 1, "(") && closeOf(a + 1) == colon - 1;
            int ia = sortedItems ? a + 2 : a, ib = sortedItems ? colon - 1 : colon;
            if (tIs(ib - 1, ")") && tIs(ib - 2, "(") && tIs(ib - 3, "items") && tIs(ib - 4, ".")) {
                if (!xRange(ia, ib - 4, c, sizeof(c), &t, &p) || t.k != PY_Y_MAP) return false;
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

/* whether a function compares the name with `None` anywhere: `x is None`, `x == None`, `x is not None` */
static bool noneTested(const char *nm, int nl, int fn) {
    for (int s = 1; s <= g_nl; s++) {
        if (g_us[s] != s || g_fnOf[s] != fn) continue;
        const char *a, *b;
        lineCode(s, &a, &b);
        for (const char *p = a; p + nl <= b; p++) {
            if (strncmp(p, nm, (size_t)nl) || (p > a && (isalnum((unsigned char)p[-1]) || p[-1] == '_'))) continue;
            const char *q = p + nl;
            if (q < b && (isalnum((unsigned char)*q) || *q == '_')) continue;
            while (q < b && *q == ' ') q++;
            if (startsWith(q, b, "is") || startsWith(q, b, "==") || startsWith(q, b, "!=")) {
                const char *r = q + 2;
                while (r < b && (*r == ' ' || isalpha((unsigned char)*r))) {
                    if (startsWith(r, b, "None")) return true;
                    r++;
                }
            }
        }
    }
    return false;
}

/* join's list (kind 4): each item a text, a number as one (walked ahead of round 1484) */
static bool genJoinBody(char *body, size_t n, const char *acc, const char *e, PT et, int ep, PT *accT) {
    (void)ep;
    if (et.k == PY_Y_TEXT) snprintf(body, n, "%s = %s + [%s];", acc, acc, e);
    else if (et.k == PY_Y_INT) snprintf(body, n, "%s = %s + [int_to_text(%s)];", acc, acc, e);
    else return false;
    *accT = mk2(PY_Y_LIST, PY_Y_TEXT);
    return true;
}

/* a generator over two names, `f"{b}={n}" for b, n in top`: tokens a..fr its value, cs..ce its collection, cond its
 * `if` or -1, b its end; `m.items()` as each key and its value, a list of a record of two fields as each one's
 * fields (walked ahead of round 1484) */
static bool genLoop2(PBuf *o, int a, int fr, int cs, int ce, int cond, int b, const char *acc, int kind, PT *accT) {
    char xn[40], yn[40], coll[1400], head[1700];
    tokText(fr + 1, xn, sizeof(xn));
    tokText(fr + 3, yn, sizeof(yn));
    if (!strcmp(xn, yn) || !nameFreeAt(xn, (int)strlen(xn)) || !nameFreeAt(yn, (int)strlen(yn))) return false;
    PT ct, xt, yt;
    int cp;
    if (ce - 4 > cs && tIs(ce - 1, ")") && tIs(ce - 2, "(") && tIs(ce - 3, "items") && tIs(ce - 4, ".")) {
        if (!xRange(cs, ce - 4, coll, sizeof(coll), &ct, &cp) || ct.k != PY_Y_MAP || ct.e == PY_Y_UNK || cp < PR_ATOM)
            return false;
        xt = mk(PY_Y_TEXT);
        yt = valT(ct);
        char tb[48];
        const char *tn = typeName(yt, tb, sizeof(tb));
        if (!tn) return false;
        snprintf(head, sizeof(head), "loop %s in keys(%s) { let %s: %s = %s[%s]; ", xn, coll, yn, tn, coll, xn);
    } else {
        if (!xRange(cs, ce, coll, sizeof(coll), &ct, &cp) || ct.k != PY_Y_LIST || ct.e != PY_Y_REC || ct.ee < 0 ||
            ct.ee >= g_nrec)
            return false;
        PRec *r = &g_rec[ct.ee];
        if (r->nf != 2) return false;
        char pn[40], tb0[48], tb1[48];
        if (!freshName("pair", pn, sizeof(pn))) return false;
        xt = r->ft[0];
        yt = r->ft[1];
        const char *t0 = typeName(xt, tb0, sizeof(tb0)), *t1 = typeName(yt, tb1, sizeof(tb1));
        if (!t0 || !t1) return false;
        snprintf(head, sizeof(head), "loop %s in %s { let %s: %s = %s.%s; let %s: %s = %s.%s; ", pn, coll, xn, t0, pn,
                 r->f[0], yn, t1, pn, r->f[1]);
    }
    PVar *xv = varFind(xn, (int)strlen(xn)), *yv = varFind(yn, (int)strlen(yn));
    PT xs = xv ? xv->t : mk(PY_Y_UNK), ys = yv ? yv->t : mk(PY_Y_UNK);
    int savedN = g_nvar;
    if (xv) xv->t = xt;
    else varSet(xn, (int)strlen(xn), xt, g_curFn, 0);
    yv = varFind(yn, (int)strlen(yn));
    if (yv) yv->t = yt;
    else varSet(yn, (int)strlen(yn), yt, g_curFn, 0);
    char e[1400], c[1400] = "";
    PT et, cT = mk(PY_Y_BOOL);
    int ep, cpp;
    bool ok = xRange(a, fr, e, sizeof(e), &et, &ep) &&
              (cond < 0 || (xRange(cond + 1, b, c, sizeof(c), &cT, &cpp) && cT.k == PY_Y_BOOL));
    xv = varFind(xn, (int)strlen(xn));
    if (xv) xv->t = xs;
    yv = varFind(yn, (int)strlen(yn));
    if (yv) yv->t = ys;
    g_nvar = savedN;
    if (!ok) return false;
    char body[1500];
    if (kind == 4) {
        if (!genJoinBody(body, sizeof(body), acc, e, et, ep, accT)) return false;
    } else if (kind == 2 && numeric(et)) {
        paren(e, sizeof(e), ep, PR_ADD + 1);
        snprintf(body, sizeof(body), "%s = %s + %s;", acc, acc, e);
        *accT = et;
    } else {
        return false;
    }
    if (cond > 0) bfmt(o, "%sif %s { %s } }", head, c, body);
    else bfmt(o, "%s%s }", head, body);
    return o->ok;
}

/* a generator's loop, `E for x in X if C` in tokens a..b, adding into acc: `all` (kind 0) clears it when E
 * fails, `any` (1) sets it when E holds, `sum` (2) adds E */
static bool genLoop(PBuf *o, int a, int b, const char *acc, int kind, PT *accT) {
    int fr = genFor(a, b);
    if (fr < 0) return false;
    /* `for b, n in top`, a list of a record of two fields, or `for k, v in m.items()` (walked ahead of round 1484) */
    bool two = tIs(fr + 2, ",");
    int cs = two ? fr + 5 : fr + 3;
    char cnt[24];
    snprintf(cnt, sizeof(cnt), "%s", g_genCnt);
    if (kind == 3 && !cnt[0]) return false;
    int cond = -1, d = 0;
    for (int j = cs; j < b; j++) {
        if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
        else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
        else if (d == 0 && (tIs(j, "for") || tIs(j, "lambda"))) return false;
        else if (d == 0 && tIs(j, "if") && cond < 0) cond = j;
    }
    char xn[40], coll[1400];
    tokText(fr + 1, xn, sizeof(xn));
    if (!nameFreeAt(xn, (int)strlen(xn))) return false;
    PT ct, it;
    int cp;
    if (two) return genLoop2(o, a, fr, cs, cond > 0 ? cond : b, cond, b, acc, kind, accT);
    if (!xRange(fr + 3, cond > 0 ? cond : b, coll, sizeof(coll), &ct, &cp)) return false;
    if (ct.k == PY_Y_LIST && ct.e != PY_Y_UNK) it = itemOf(ct);
    else if (ct.k == PY_Y_MAP) {
        char tmp[1500];
        snprintf(tmp, sizeof(tmp), "keys(%s)", coll);
        snprintf(coll, sizeof(coll), "%s", tmp);
        it = mk(PY_Y_TEXT);
    } else if (ct.k == PY_Y_TEXT) it = mk(PY_Y_TEXT);
    else return false;
    PVar *xv = varFind(xn, (int)strlen(xn));
    PT saved = xv ? xv->t : mk(PY_Y_UNK);
    int savedN = g_nvar;
    if (xv) xv->t = it;
    else varSet(xn, (int)strlen(xn), it, g_curFn, 0);
    char e[1400], c[1400] = "";
    PT et, cT = mk(PY_Y_BOOL);
    int ep, cpp;
    bool ok = xRange(a, fr, e, sizeof(e), &et, &ep) && (cond < 0 || (xRange(cond + 1, b, c, sizeof(c), &cT, &cpp) &&
                                                                     cT.k == PY_Y_BOOL));
    if (xv) xv->t = saved;
    else g_nvar = savedN;
    if (!ok) return false;
    char body[1500];
    if (kind == 4) {
        if (!genJoinBody(body, sizeof(body), acc, e, et, ep, accT)) return false;
    } else if (kind == 0 || kind == 1) {
        if (et.k != PY_Y_BOOL) return false;
        char test[1500];
        if (kind == 0) negCmp(e, ep, test, sizeof(test));
        else snprintf(test, sizeof(test), "%s", e);
        snprintf(body, sizeof(body), "if %s { %s = %s; }", test, acc, kind == 0 ? "false" : "true");
        *accT = mk(PY_Y_BOOL);
    } else {
        if (!numeric(et)) return false;
        paren(e, sizeof(e), ep, PR_ADD + 1);
        if (kind == 3) snprintf(body, sizeof(body), "%s = %s + %s; %s = %s + 1;", acc, acc, e, cnt, cnt);
        else snprintf(body, sizeof(body), "%s = %s + %s;", acc, acc, e);
        *accT = et;
    }
    if (cond > 0) bfmt(o, "loop %s in %s { if %s { %s } }", xn, coll, c, body);
    else bfmt(o, "loop %s in %s { %s }", xn, coll, body);
    return o->ok;
}

/* `xs = sorted({r.subject for rs in m.values() for r in rs})`, tokens lb..rb the brackets: the list filled in a
 * loop in a loop, `m.values()` of a map as each key's value (walked ahead of round 1482) */
static bool xNestedComp(PBuf *o, const char *name, bool decl, int lb, int rb, int fr, int fr2, int cond, bool set,
                        bool sortIt) {
    char c1[600], c2[600], xn[40], yn[40], kn[40], vx[1400], fx[600] = "", head[900];
    PT t1, t2, vt, ft, it1;
    int p1, p2, vp, fp;
    tokText(fr + 1, xn, sizeof(xn));
    tokText(fr2 + 1, yn, sizeof(yn));
    if (!strcmp(xn, yn) || !nameFreeAt(xn, (int)strlen(xn)) || !nameFreeAt(yn, (int)strlen(yn))) return false;
    if (fr2 - 4 > fr + 3 && tIs(fr2 - 1, ")") && tIs(fr2 - 2, "(") && tIs(fr2 - 3, "values") && tIs(fr2 - 4, ".")) {
        char tb[48];
        if (!xRange(fr + 3, fr2 - 4, c1, sizeof(c1), &t1, &p1) || t1.k != PY_Y_MAP || t1.e == PY_Y_UNK || p1 < PR_ATOM)
            return false;
        it1 = valT(t1);
        const char *tn = typeName(it1, tb, sizeof(tb));
        if (!tn || !freshName("key", kn, sizeof(kn))) return false;
        snprintf(head, sizeof(head), "loop %s in keys(%s) { let %s: %s = %s[%s]; ", kn, c1, xn, tn, c1, kn);
    } else {
        if (!xRange(fr + 3, fr2, c1, sizeof(c1), &t1, &p1) || t1.k != PY_Y_LIST || t1.e == PY_Y_UNK) return false;
        it1 = itemOf(t1);
        snprintf(head, sizeof(head), "loop %s in %s { ", xn, c1);
    }
    PVar *xv = varFind(xn, (int)strlen(xn));
    PT xsaved = xv ? xv->t : mk(PY_Y_UNK);
    int savedN = g_nvar;
    if (xv) xv->t = it1;
    else varSet(xn, (int)strlen(xn), it1, g_curFn, 0);
    bool ok = xRange(fr2 + 3, cond > 0 ? cond : rb, c2, sizeof(c2), &t2, &p2) && t2.k == PY_Y_LIST && t2.e != PY_Y_UNK;
    PVar *yv = NULL;
    PT ysaved = mk(PY_Y_UNK);
    if (ok) {
        yv = varFind(yn, (int)strlen(yn));
        ysaved = yv ? yv->t : mk(PY_Y_UNK);
        if (yv) yv->t = itemOf(t2);
        else varSet(yn, (int)strlen(yn), itemOf(t2), g_curFn, 0);
        ok = xRange(lb + 1, fr, vx, sizeof(vx), &vt, &vp) && scalarName(vt.k) && !(sortIt && vt.k == PY_Y_BOOL);
        if (ok && cond > 0) ok = xRange(cond + 1, rb, fx, sizeof(fx), &ft, &fp) && ft.k == PY_Y_BOOL;
    }
    if (yv) yv->t = ysaved;
    if (xv) xv->t = xsaved;
    g_nvar = savedN;
    if (!ok) return false;
    if (decl) bfmt(o, "let %s: %s[] = []; ", name, scalarName(vt.k));
    else bfmt(o, "%s = []; ", name);
    bfmt(o, "%sloop %s in %s { ", head, yn, c2);
    if (cond > 0) bfmt(o, "if %s { ", fx);
    if (set) bfmt(o, "if !contains(%s, %s) { %s = %s + [%s]; }", name, vx, name, name, vx);
    else bfmt(o, "%s = %s + [%s];", name, name, vx);
    bput(o, cond > 0 ? " } } }" : " } }");
    if (sortIt) bfmt(o, " %s = sorted(%s);", name, name);
    return o->ok;
}

/* `ranked = sorted(xs, key=lambda s: (-s.average(), s.name))` of records (a model tester's round 1388):
 * `sorted_by` for each key from the last, and a method's value through a record that holds it */
static bool xSortedKey(PBuf *o, int s, int sp, const char *nm, bool forceDecl, const char *loopName) {
    g_pos = sp + 1;
    PArg pos[2], kwv[2];
    char kw[2][16];
    int np, nk;
    if (callArgs(pos, 2, &np, kw, kwv, 2, &nk) < 0 || np != 1 || nk < 1) return false;
    int ka = -1, kb = -1;
    bool rev = false;
    for (int i = 0; i < nk; i++) {
        if (!strcmp(kw[i], "key")) ka = kwv[i].a, kb = kwv[i].b;
        else if (!strcmp(kw[i], "reverse") && kwv[i].b == kwv[i].a + 1 && tIs(kwv[i].a, "True")) rev = true;
        else return false;
    }
    if (ka < 0 || !tIs(ka, "lambda") || g_tk[ka + 1].k != PY_P_ID || !tIs(ka + 2, ":") || kb <= ka + 3) return false;
    char L[1400], vn[40];
    PT lt;
    int lp;
    if (!xRange(pos[0].a, pos[0].b, L, sizeof(L), &lt, &lp)) return false;
    /* `sorted(by_name, key=lambda n: (-mean(...), n))`: a map's keys (a model tester's Python series, walked
       ahead of round 1436) */
    bool mapKeys = lt.k == PY_Y_MAP && lt.e != PY_Y_UNK && strlen(L) < 300;
    if (!mapKeys && (lt.k != PY_Y_LIST || lt.e != PY_Y_REC || lt.ee < 0 || lt.ee >= g_nrec)) return false;
    PRec *r = mapKeys ? NULL : &g_rec[lt.ee];
    PT itemT = mapKeys ? mk(PY_Y_TEXT) : mk2(PY_Y_REC, lt.ee);
    tokText(ka + 1, vn, sizeof(vn));
    /* `for n in sorted(avg, key=lambda n: ...)`: the keyed list's loop comes first and ends, so it may take the
       loop's own name (walked ahead of round 1482) */
    if (!(loopName && !strcmp(vn, loopName)) && !nameFreeAt(vn, (int)strlen(vn))) return false;
    /* the keys: `(k1, k2)` or one */
    int ks[4], ke[4], nkey = 0;
    if (tIs(ka + 3, "(") && closeOf(ka + 3) == kb - 1 && tupleComma(ka + 4)) {
        int st = ka + 4, d = 0;
        for (int j = ka + 4; j <= kb - 1; j++) {
            if (j == kb - 1 || (d == 0 && tIs(j, ","))) {
                if (nkey == 4 || j == st) return false;
                ks[nkey] = st, ke[nkey++] = j;
                st = j + 1;
                continue;
            }
            if (tIs(j, "(") || tIs(j, "[")) d++;
            else if (tIs(j, ")") || tIs(j, "]")) d--;
        }
    } else {
        ks[0] = ka + 3, ke[0] = kb, nkey = 1;
    }
    char kx[4][600];
    PT kt[4];
    bool neg[4], plain = true;
    int pf[4];
    PVar *xv = varFind(vn, (int)strlen(vn));
    PT saved = xv ? xv->t : mk(PY_Y_UNK);
    int savedN = g_nvar;
    if (xv) xv->t = itemT;
    else varSet(vn, (int)strlen(vn), itemT, g_curFn, 0);
    bool ok = true;
    /* a key's own loops, `mean(x.score for x in by_name[n])`, go inside the loop that builds the keyed list */
    char kpre[sizeof(g_pre)];
    bool preWas = g_preOn;
    g_pre[0] = '\0';
    g_preOn = !g_quiet;
    for (int i = 0; i < nkey && ok; i++) {
        neg[i] = tIs(ks[i], "-");
        int a0 = ks[i] + (neg[i] ? 1 : 0);
        int kp;
        ok = xRange(a0, ke[i], kx[i], sizeof(kx[i]), &kt[i], &kp) &&
             (numeric(kt[i]) || (kt[i].k == PY_Y_TEXT && !neg[i]));
        pf[i] = -1;
        if (ok && r && ke[i] == a0 + 3 && tIs(a0, vn) && tIs(a0 + 1, "."))
            for (int f = 0; f < r->nf; f++)
                if (tIs(a0 + 2, r->f[f])) pf[i] = f;
        if (pf[i] < 0) plain = false;
    }
    g_preOn = preWas;
    snprintf(kpre, sizeof(kpre), "%s", g_pre);
    g_pre[0] = '\0';
    if (kpre[0]) plain = false;
    if (xv) xv->t = saved;
    else g_nvar = savedN;
    if (!ok) return false;
    PVar *v = varFind(nm, (int)strlen(nm));
    bool decl = forceDecl || !v || v->decl == s || v->fn != g_curFn;
    char tb[48], sx[1400];
    const char *tn = mapKeys ? "Text[]" : typeName(lt, tb, sizeof(tb));
    if (!tn) return false;
    if (mapKeys) {
        char tmp[1400];
        snprintf(tmp, sizeof(tmp), "keys(%s)", L);
        snprintf(L, sizeof(L), "%s", tmp);
    }
    if (plain) {
        snprintf(sx, sizeof(sx), "%s", L);
        for (int i = nkey - 1; i >= 0; i--) {
            char tmp[1500];
            snprintf(tmp, sizeof(tmp), "sorted_by%s(%s, \"%s\")", neg[i] != rev ? "_desc" : "", sx, r->f[pf[i]]);
            snprintf(sx, sizeof(sx), "%s", tmp);
        }
        if (decl) bfmt(o, "let %s: %s = %s;", nm, tn, sx);
        else bfmt(o, "%s = %s;", nm, sx);
        return true;
    }
    if (!g_sTop) return false;
    char ty[40], ln[40], kd[40];
    if (!freshName("Keyed", ty, sizeof(ty)) || !freshName("keyed", ln, sizeof(ln)) ||
        !freshName("kd", kd, sizeof(kd)))
        return false;
    snprintf(sx, sizeof(sx), "%s", ln);
    for (int i = nkey - 1; i >= 0; i--) {
        char tmp[1500];
        snprintf(tmp, sizeof(tmp), "sorted_by%s(%s, \"k%d\")", neg[i] != rev ? "_desc" : "", sx, i + 1);
        snprintf(sx, sizeof(sx), "%s", tmp);
    }
    bfmt(o, "let %s: %s[] = []; loop %s in %s { %s%s = %s + [new %s { item: %s", ln, ty, vn, L, kpre, ln, ln, ty, vn);
    for (int i = 0; i < nkey; i++) bfmt(o, ", k%d: %s", i + 1, kx[i]);
    bput(o, " }]; } ");
    if (decl) bfmt(o, "let %s: %s = []; ", nm, tn);
    else bfmt(o, "%s = []; ", nm);
    bfmt(o, "loop %s in %s { %s = %s + [%s.item]; }", kd, sx, nm, nm, kd);
    PBuf eb;
    binit(&eb, g_sExtra, sizeof(g_sExtra));
    bfmt(&eb, ", with `type %s { item: %s; ", ty, r ? r->tname : "Text");
    for (int i = 0; i < nkey; i++) {
        char kb2[48];
        const char *kn = typeName(kt[i], kb2, sizeof(kb2));
        if (!kn) return false;
        bfmt(&eb, "k%d: %s; ", i + 1, kn);
    }
    if (g_curFn) bfmt(&eb, "}` at the top level, before line %d", g_curFn);
    else bput(&eb, "}` above it");
    if (!eb.ok) {
        g_sExtra[0] = '\0';
        return false;
    }
    return true;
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
        int ri = recIdx(g_curFn);
        if (ri >= 0) {
            /* a function that gives a record: `return None` and `return (a, b)` */
            PRec *r = &g_rec[ri];
            if (g_ntk == 1 || (g_ntk == 2 && tIs(1, "None"))) {
                bfmt(o, "ret (new %s { }, false);", r->tname);
                return true;
            }
            if (r->of) {
                /* `return Result(parts[0], kind, score)`: the class's value, there */
                char v[1400];
                PT t;
                int p;
                if (!xRange(1, g_ntk, v, sizeof(v), &t, &p) || t.k != PY_Y_REC || t.e != r->of - 1) return false;
                bfmt(o, "ret (%s, true);", v);
                return true;
            }
            int a0 = 1, b0 = g_ntk;
            if (tIs(1, "(") && closeOf(1) == g_ntk - 1) {
                a0 = 2;
                b0 = g_ntk - 1;
            }
            bfmt(o, "ret (new %s { ", r->tname);
            int k = 0;
            for (int j = a0; j < b0 && k < r->nf; k++) {
                int c = j, d = 0;
                while (c < b0 && !(d == 0 && tIs(c, ","))) {
                    if (tIs(c, "(") || tIs(c, "[")) d++;
                    else if (tIs(c, ")") || tIs(c, "]")) d--;
                    c++;
                }
                char v[600];
                PT t;
                int p;
                if (!xRange(j, c, v, sizeof(v), &t, &p)) return false;
                if (r->ft[k].k == PY_Y_REAL && t.k == PY_Y_INT) toReal(v, sizeof(v), &p);
                else if (t.k != r->ft[k].k) return false;
                bfmt(o, "%s%s: %s", k ? ", " : "", r->f[k], v);
                j = c + 1;
            }
            if (k != r->nf) return false;
            bput(o, " }, true);");
            return true;
        }
        if (g_ntk == 1) {
            bput(o, "ret;");
            return true;
        }
        char v[1400];
        PT t;
        int p;
        {
            /* `return entries, bad` of a function that gives a tuple: `ret (entries, bad);` */
            PFn *tf = fnAtLine(g_curFn);
            int a0 = 1, b0 = g_ntk, cs[3];
            if (tIs(1, "(") && closeOf(1) == g_ntk - 1) a0 = 2, b0 = g_ntk - 1;
            int nc = topCommas(a0, b0, cs, 3);
            if (tf && tf->ntup > 1 && nc + 1 == tf->ntup) {
                bput(o, "ret (");
                for (int k = 0, a = a0; k <= nc; k++) {
                    int b = k < nc ? cs[k] : b0;
                    if (!xRange(a, b, v, sizeof(v), &t, &p)) return false;
                    if (tf->tup[k].k == PY_Y_REAL && t.k == PY_Y_INT) toReal(v, sizeof(v), &p);
                    else if (t.k != tf->tup[k].k) return false;
                    bfmt(o, "%s%s", k ? ", " : "", v);
                    a = b + 1;
                }
                bput(o, ");");
                return true;
            }
        }
        g_pos = 1;
        /* `return sum(max(0, d - 14) * 0.25 for d in self.loans)`: the generator's loop before it (walked ahead of
           round 1484) */
        bool preWas = g_preOn;
        g_pre[0] = '\0';
        g_preOn = !g_quiet;
        bool rok = xE(v, sizeof(v), &t, &p) && atEnd();
        g_preOn = preWas;
        char rpre[sizeof(g_pre)];
        snprintf(rpre, sizeof(rpre), "%s", g_pre);
        g_pre[0] = '\0';
        if (!rok) return false;
        for (int i = 0; i < g_nfn; i++)
            if (g_fns[i].line == g_curFn && g_fns[i].hasRet && g_fns[i].ret.k == PY_Y_REAL && t.k == PY_Y_INT)
                toReal(v, sizeof(v), &p);
        bfmt(o, "%sret %s;", rpre, v);
        return true;
    }
    if (tIs(0, "print") && tIs(1, "(")) {
        g_pos = 0;
        /* a value's own loop, a `join` over a generator or a list shown as `[4, 6]`, goes before it (walked ahead
           of round 1484) */
        char pb[2200];
        PBuf pbuf;
        binit(&pbuf, pb, sizeof(pb));
        bool preWas = g_preOn;
        g_pre[0] = '\0';
        g_preOn = !g_quiet;
        bool pok = xPrint(&pbuf, s) && atEnd() && pbuf.ok;
        g_preOn = preWas;
        if (pok && g_pre[0]) bput(o, g_pre);
        g_pre[0] = '\0';
        if (!pok) return false;
        bput(o, pb);
        return o->ok;
    }
    /* `name, sep, rest = line.partition(":")` (a model tester's round 1388): the three texts by `index_of` */
    if (g_tk[0].k == PY_P_ID && tIs(1, ",") && g_tk[2].k == PY_P_ID && tIs(3, ",") && g_tk[4].k == PY_P_ID && tIs(5, "=") &&
        tIs(g_ntk - 1, ")")) {
        int c = g_ntk - 1, d = 0, open = -1;
        for (int j = c; j > 6; j--) {
            if (tIs(j, ")")) d++;
            else if (tIs(j, "(") && --d == 0) {
                open = j;
                break;
            }
        }
        if (open > 7 && tIs(open - 1, "partition") && tIs(open - 2, ".") && g_tk[open + 1].k == PY_P_STR &&
            open + 2 == c) {
            char x[1400], sep[200], at[48], nm[3][40];
            PT xt;
            int xp;
            if (!xRange(6, open - 2, x, sizeof(x), &xt, &xp) || xt.k != PY_Y_TEXT || !strLit(open + 1, sep, sizeof(sep)))
                return false;
            int sl = (int)strlen(sep) - 2; /* its quotes */
            if (sl < 1 || strchr(sep + 1, '\\')) return false;
            paren(x, sizeof(x), xp, PR_ATOM);
            if (!freshName("sepAt", at, sizeof(at))) return false;
            bool decl[3];
            for (int q = 0; q < 3; q++) {
                tokText(q * 2, nm[q], sizeof(nm[q]));
                PVar *v = varFind(nm[q], (int)strlen(nm[q]));
                decl[q] = !v || v->decl == s || v->fn != g_curFn;
            }
            bfmt(o, "let %s: Int = index_of(%s, %s); %s%s%s = %s; %s%s%s = \"\"; %s%s%s = \"\"; if %s >= 0 { %s = %s[0..%s]; "
                    "%s = %s; %s = %s[%s + %d..length(%s)]; }",
                 at, x, sep, decl[0] ? "let " : "", nm[0], decl[0] ? ": Text" : "", x, decl[1] ? "let " : "", nm[1],
                 decl[1] ? ": Text" : "", decl[2] ? "let " : "", nm[2], decl[2] ? ": Text" : "", at, nm[0], x, at,
                 nm[1], sep, nm[2], x, at, sl, x);
            return true;
        }
    }
    /* `ranked = sorted(xs, key=lambda ...)`: `xSortedKey` */
    bool keyArg = false;
    for (int j = 5; j + 1 < g_ntk; j++)
        if (tIs(j - 1, ",") && tIs(j, "key") && tIs(j + 1, "=")) keyArg = true;
    if (keyArg && g_tk[0].k == PY_P_ID && tIs(1, "=") && tIs(2, "sorted") && tIs(3, "(") && closeOf(3) == g_ntk - 1) {
        char nm[40];
        tokText(0, nm, sizeof(nm));
        return xSortedKey(o, s, 2, nm, false, NULL);
    }
    /* `a_count = sum(1 for s in xs if s.grade == "A")`, `ok = all(...)`: a loop that adds into it (a model tester's
     * round 1388) */
    if (g_tk[0].k == PY_P_ID && tIs(1, "=") && (tIs(2, "sum") || tIs(2, "all") || tIs(2, "any")) && tIs(3, "(") &&
        closeOf(3) == g_ntk - 1 && genFor(4, g_ntk - 1) > 0) {
        char nm[40], loop[1500], tb[48];
        tokText(0, nm, sizeof(nm));
        int kind = tIs(2, "all") ? 0 : tIs(2, "any") ? 1 : 2;
        PBuf lb;
        binit(&lb, loop, sizeof(loop));
        PT at2;
        if (!genLoop(&lb, 4, g_ntk - 1, nm, kind, &at2) || !lb.ok) return false;
        PVar *v = varFind(nm, (int)strlen(nm));
        bool decl = !v || v->decl == s || v->fn != g_curFn;
        const char *tn = typeName(at2, tb, sizeof(tb));
        const char *init = kind == 0 ? "true" : kind == 1 ? "false" : at2.k == PY_Y_REAL ? "0.0" : "0";
        if (!tn) return false;
        if (decl) bfmt(o, "let %s: %s = %s; %s", nm, tn, init, loop);
        else bfmt(o, "%s = %s; %s", nm, init, loop);
        return true;
    }
    /* `name, scores = parsed` of a function's record: its fields */
    {
        int nn = 0;
        while (g_tk[nn].k == PY_P_ID && tIs(nn + 1, ",")) nn += 2;
        if (nn >= 2 && g_tk[nn].k == PY_P_ID && tIs(nn + 1, "=") && g_tk[nn + 2].k == PY_P_ID && nn + 3 == g_ntk) {
            PVar *rv = varFind(g_tk[nn + 2].s, g_tk[nn + 2].n);
            if (rv && rv->t.k == PY_Y_REC && rv->t.e >= 0 && rv->t.e < g_nrec && !g_rec[rv->t.e].cls &&
                g_rec[rv->t.e].nf == nn / 2 + 1) {
                PRec *r = &g_rec[rv->t.e];
                for (int q = 0; q <= nn; q += 2) {
                    char nm[40], tb[48];
                    tokText(q, nm, sizeof(nm));
                    PVar *v = varFind(nm, (int)strlen(nm));
                    bool decl = !v || v->decl == s || v->fn != g_curFn;
                    const char *tn = typeName(r->ft[q / 2], tb, sizeof(tb));
                    if (!tn) return false;
                    if (decl) bfmt(o, "%slet %s: %s = %.*s.%s;", q ? " " : "", nm, tn, g_tk[nn + 2].n, g_tk[nn + 2].s,
                                   r->f[q / 2]);
                    else bfmt(o, "%s%s = %.*s.%s;", q ? " " : "", nm, g_tk[nn + 2].n, g_tk[nn + 2].s, r->f[q / 2]);
                }
                return true;
            }
        }
    }
    /* `sku, kind, qty = parts`: each name an item of the list (a model tester's Python series, walked ahead of round
       1434) */
    {
        int nn = 0;
        while (g_tk[nn].k == PY_P_ID && tIs(nn + 1, ",")) nn += 2;
        if (nn >= 2 && g_tk[nn].k == PY_P_ID && tIs(nn + 1, "=") && g_tk[nn + 2].k == PY_P_ID && nn + 3 == g_ntk) {
            PVar *lv = varFind(g_tk[nn + 2].s, g_tk[nn + 2].n);
            if (lv && lv->t.k == PY_Y_LIST && lv->t.e >= PY_Y_INT && lv->t.e <= PY_Y_BOOL) {
                for (int q = 0; q <= nn; q += 2)
                    if (g_tk[q].n == g_tk[nn + 2].n && !strncmp(g_tk[q].s, g_tk[nn + 2].s, (size_t)g_tk[q].n)) return false;
                snprintf(g_sWhy, sizeof(g_sWhy), "`%.*s` is a list, not a tuple: read it by position", g_tk[nn + 2].n,
                         g_tk[nn + 2].s);
                for (int q = 0; q <= nn; q += 2) {
                    char nm[40], tb[48];
                    tokText(q, nm, sizeof(nm));
                    PVar *v = varFind(nm, (int)strlen(nm));
                    bool decl = !v || v->decl == s || v->fn != g_curFn;
                    const char *tn = typeName(mk(lv->t.e), tb, sizeof(tb));
                    if (!tn || (v && v->t.k != lv->t.e)) return false;
                    if (decl) bfmt(o, "%slet %s: %s = %.*s[%d];", q ? " " : "", nm, tn, g_tk[nn + 2].n, g_tk[nn + 2].s, q / 2);
                    else bfmt(o, "%s%s = %.*s[%d];", q ? " " : "", nm, g_tk[nn + 2].n, g_tk[nn + 2].s, q / 2);
                }
                return true;
            }
        }
        /* `name, book, days = row.split(",")`: the list named first, then each name an item of it (walked ahead of
           round 1484) */
        /* only in a program sure to be Python: `name, score = e.split(":")` in an Aether program has the parser's own
           hint, which keeps the receiver as the file has it */
        if (g_pySure && !g_assignOnly && nn >= 2 && nn <= 10 && g_tk[nn].k == PY_P_ID && tIs(nn + 1, "=") && nn + 3 < g_ntk &&
            !tupleComma(nn + 2)) {
            char v[1400], ln[40], tb[48], ltb[48];
            PT lt;
            int lp;
            if (xRange(nn + 2, g_ntk, v, sizeof(v), &lt, &lp) && lt.k == PY_Y_LIST && lt.e >= PY_Y_INT &&
                lt.e <= PY_Y_BOOL) {
                const char *tn = typeName(mk(lt.e), tb, sizeof(tb)), *ltn = typeName(lt, ltb, sizeof(ltb));
                if (!tn || !ltn || !unitName("fields", ".split(", "", ln, sizeof(ln))) return false;
                bfmt(o, "let %s: %s = %s;", ln, ltn, v);
                for (int q = 0; q <= nn; q += 2) {
                    char nm[40];
                    tokText(q, nm, sizeof(nm));
                    if (!strcmp(nm, ln)) return false;
                    PVar *vv = varFind(nm, (int)strlen(nm));
                    bool decl = !vv || vv->decl == s || vv->fn != g_curFn;
                    if (vv && vv->t.k != lt.e) return false;
                    if (decl) bfmt(o, " let %s: %s = %s[%d];", nm, tn, ln, q / 2);
                    else bfmt(o, " %s = %s[%d];", nm, ln, q / 2);
                }
                return true;
            }
        }
    }
    /* `students[name].scores.extend(scores)`, `self.items.append(x)`: the list set again */
    if (g_ntk > 5 && tIs(g_ntk - 1, ")")) {
        int open = -1, d = 0;
        for (int j = g_ntk - 1; j > 0; j--) {
            if (tIs(j, ")")) d++;
            else if (tIs(j, "(") && --d == 0) {
                open = j;
                break;
            }
        }
        /* `xs.extend(ys)`, or a record's field, `s.scores.append(x)`; `m[k].append(v)` has its own form below */
        if (open > 2 && tIs(open - 2, ".") && (tIs(open - 1, "extend") || tIs(open - 1, "append")) &&
            ((open == 3 && tIs(open - 1, "extend")) || (open > 4 && g_tk[open - 3].k == PY_P_ID && tIs(open - 4, ".")))) {
            bool ext = tIs(open - 1, "extend");
            char lv[1400], x[1400];
            PT lt, xt;
            int lp, xp;
            if (!xRange(0, open - 2, lv, sizeof(lv), &lt, &lp) || lt.k != PY_Y_LIST ||
                !xRange(open + 1, g_ntk - 1, x, sizeof(x), &xt, &xp))
                return false;
            if (ext) {
                if (xt.k != PY_Y_LIST || (xt.e != lt.e && lt.e != PY_Y_UNK)) return false;
                paren(x, sizeof(x), xp, PR_ADD + 1);
                bfmt(o, "%s = %s + %s;", lv, lv, x);
            } else {
                if (lt.e == PY_Y_REAL && xt.k == PY_Y_INT) toReal(x, sizeof(x), &xp);
                else if (xt.k != lt.e) return false;
                bfmt(o, "%s = %s + [%s];", lv, lv, x);
            }
            return true;
        }
    }
    /* `main()`, a call of a function that gives nothing, as a statement */
    if (g_tk[0].k == PY_P_ID && tIs(1, "(") && closeOf(1) == g_ntk - 1) {
        PFn *cf = fnFind(g_tk[0].s, g_tk[0].n);
        if (cf && !cf->hasRet && (cf->aether || recIdx(cf->line) < 0)) {
            char v[1400];
            PT t;
            int p;
            g_pos = 0;
            if (!xE(v, sizeof(v), &t, &p) || !atEnd()) return false;
            bfmt(o, "%s;", v);
            return true;
        }
    }
    /* `e = parse(line)` of a function that gives a record: its record and its `Bool` */
    if (g_tk[0].k == PY_P_ID && tIs(1, "=") && g_tk[2].k == PY_P_ID && tIs(3, "(") && closeOf(3) == g_ntk - 1) {
        PFn *rf = fnFind(g_tk[2].s, g_tk[2].n);
        if (rf && !rf->aether && recIdx(rf->line) >= 0) {
            char v[1400], okn[48];
            PT t;
            int p;
            g_pos = 2;
            g_recCall = true;
            bool ok = xE(v, sizeof(v), &t, &p) && atEnd();
            g_recCall = false;
            if (!ok) return false;
            recOk(g_tk[0].s, g_tk[0].n, okn, sizeof(okn));
            bfmt(o, "let (%.*s, %s) = %s;", g_tk[0].n, g_tk[0].s, okn, v);
            return true;
        }
    }
    /* `xs.append(v)` */
    if (g_tk[0].k == PY_P_ID && tIs(1, ".") && tIs(2, "append") && tIs(3, "(") && closeOf(3) == g_ntk - 1) {
        PVar *v = varFind(g_tk[0].s, g_tk[0].n);
        if (!v || v->t.k != PY_Y_LIST) return false;
        char x[1400];
        PT t;
        int p;
        if (!xRange(4, g_ntk - 1, x, sizeof(x), &t, &p)) return false;
        if (v->t.e == PY_Y_REAL && t.k == PY_Y_INT) toReal(x, sizeof(x), &p);
        else if (v->t.e != t.k) return false;
        bfmt(o, "%.*s = %.*s + [%s];", g_tk[0].n, g_tk[0].s, g_tk[0].n, g_tk[0].s, x);
        return true;
    }
    /* `m[k].append(v)` on a map of lists, a `defaultdict(list)` (a model tester's round 1386) */
    if (g_tk[0].k == PY_P_ID && tIs(1, "[")) {
        int c1 = closeOf(1);
        PVar *v = varFind(g_tk[0].s, g_tk[0].n);
        if (c1 > 2 && tIs(c1 + 1, ".") && tIs(c1 + 2, "append") && tIs(c1 + 3, "(") && closeOf(c1 + 3) == g_ntk - 1 &&
            v && v->t.k == PY_Y_MAP && v->t.e == PY_Y_LIST && v->t.ee != PY_Y_UNK) {
            char k[600], x[1400];
            PT kt, xt;
            int kp, xp;
            if (!xRange(2, c1, k, sizeof(k), &kt, &kp) || kt.k != PY_Y_TEXT ||
                !xRange(c1 + 4, g_ntk - 1, x, sizeof(x), &xt, &xp))
                return false;
            if (v->t.ee == PY_Y_REAL && xt.k == PY_Y_INT) toReal(x, sizeof(x), &xp);
            else if (xt.k != v->t.ee) return false;
            bfmt(o, "%.*s[%s] = get(%.*s, %s, []) + [%s];", g_tk[0].n, g_tk[0].s, k, g_tk[0].n, g_tk[0].s, k, x);
            return true;
        }
    }
    /* `m.setdefault(k, []).append(v)`: "write `m[k] = v;`" only, which lost
     * the list (a model tester's Python series, round 1231's program walked
     * ahead). The list read with an empty default and one more item. */
    if (g_tk[0].k == PY_P_ID && tIs(1, ".") && tIs(2, "setdefault") && tIs(3, "(")) {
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
            g_lval = true;
            bool lok = xRange(0, op, lv, sizeof(lv), &lt, &lp);
            g_lval = false;
            if (!lok) return false;
            g_pos = op + 1;
            if (!xE(r, sizeof(r), &rt, &rp) || !atEnd()) return false;
            char o2[4];
            snprintf(o2, sizeof(o2), "%.*s", g_tk[op].n - 1, g_tk[op].s);
            char sum[2900];
            PT st;
            int sp;
            char lv2[1400];
            PT lt2;
            int lp2;
            /* the value read: `get(m, k, 0)` of a `defaultdict(int)` */
            if (!xRange(0, op, lv2, sizeof(lv2), &lt2, &lp2)) return false;
            if (!combine(o2, lv2, lt, PR_ATOM, r, rt, rp, sum, sizeof(sum), &st, &sp)) return false;
            if (st.k != lt.k) return false;
            bfmt(o, "%s = %s;", lv, sum);
            return true;
        }
    }
    /* `entries, bad = read_entries(lines)` of a function that gives a tuple: `let (entries, bad) = ...;` (a model
       tester's Python series, walked ahead of round 1436) */
    {
        int nn = 0;
        while (g_tk[nn].k == PY_P_ID && tIs(nn + 1, ",")) nn += 2;
        PFn *tf = nn >= 2 && g_tk[nn].k == PY_P_ID && tIs(nn + 1, "=") && g_tk[nn + 2].k == PY_P_ID && tIs(nn + 3, "(") &&
                          closeOf(nn + 3) == g_ntk - 1
                      ? fnFind(g_tk[nn + 2].s, g_tk[nn + 2].n)
                      : NULL;
        if (tf && !tf->aether && tf->ntup == nn / 2 + 1 && recIdx(tf->line) < 0) {
            for (int q = 0; q <= nn; q += 2) {
                PVar *v = varFind(g_tk[q].s, g_tk[q].n);
                if (v && v->decl != s && v->fn == g_curFn) return false;
            }
            char c[1400];
            PT ct;
            int cp;
            if (!xRange(nn + 2, g_ntk, c, sizeof(c), &ct, &cp)) return false;
            bput(o, "let (");
            for (int q = 0; q <= nn; q += 2) bfmt(o, "%s%.*s", q ? ", " : "", g_tk[q].n, g_tk[q].s);
            bfmt(o, ") = %s;", c);
            return true;
        }
    }
    /* `parts = raw.split()`: split on runs of blanks, so `split(s, " ")` without its empty pieces (a model tester's
       Python series, walked ahead of round 1436) */
    if (g_tk[0].k == PY_P_ID && tIs(1, "=") && g_ntk > 6 && tIs(g_ntk - 1, ")") && tIs(g_ntk - 2, "(") &&
        tIs(g_ntk - 3, "split") && tIs(g_ntk - 4, ".")) {
        char e[1400], nm[40], w[40];
        PT et;
        int ep;
        if (!xRange(2, g_ntk - 4, e, sizeof(e), &et, &ep) || et.k != PY_Y_TEXT) return false;
        tokText(0, nm, sizeof(nm));
        if (!freshName("word", w, sizeof(w))) return false;
        PVar *v = varFind(nm, (int)strlen(nm));
        bool decl = !v || v->decl == s || v->fn != g_curFn;
        if (decl) bfmt(o, "let %s: Text[] = []; ", nm);
        else bfmt(o, "%s = []; ", nm);
        bfmt(o, "loop %s in split(%s, \" \") { if %s != \"\" { %s = %s + [%s]; } }", w, e, w, nm, nm, w);
        return true;
    }
    /* `a, b = e1, e2`, and `let (a, b) = e1, e2` mended part way (a model
     * tester's round 982) */
    {
        /* three or more: `name, book, days = parts[0], parts[1], int(parts[2])` (walked ahead of round 1484) */
        int nn = 0;
        while (g_tk[nn].k == PY_P_ID && tIs(nn + 1, ",")) nn += 2;
        if (nn >= 4 && nn <= 10 && g_tk[nn].k == PY_P_ID && tIs(nn + 1, "=")) {
            int cnt = nn / 2 + 1, st[6], en[6], np = 0, d = 0;
            st[0] = nn + 2;
            for (int j = nn + 2; j < g_ntk; j++) {
                if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d++;
                else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d--;
                else if (d == 0 && tIs(j, ",")) {
                    if (np + 1 >= cnt) return false;
                    en[np++] = j;
                    st[np] = j + 1;
                }
            }
            en[np++] = g_ntk;
            if (np != cnt) return false;
            for (int q = 0; q < cnt; q++) {
                char x[1400], nm[40], tb[48];
                PT t;
                int p;
                tokText(2 * q, nm, sizeof(nm));
                if (!xRange(st[q], en[q], x, sizeof(x), &t, &p)) return false;
                PVar *v = varFind(nm, (int)strlen(nm));
                bool decl = !v || v->decl == s;
                const char *tn = typeName(t, tb, sizeof(tb));
                if (decl && !tn) return false;
                if (decl) bfmt(o, "%slet %s: %s = %s;", q ? " " : "", nm, tn, x);
                else bfmt(o, "%s%s = %s;", q ? " " : "", nm, x);
            }
            return true;
        }
    }
    {
        int n1 = -1, n2 = -1, r0 = -1;
        if (g_tk[0].k == PY_P_ID && tIs(1, ",") && g_tk[2].k == PY_P_ID && tIs(3, "=")) n1 = 0, n2 = 2, r0 = 4;
        else if (tIs(0, "let") && tIs(1, "(") && g_tk[2].k == PY_P_ID && tIs(3, ",") && g_tk[4].k == PY_P_ID &&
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
                PVar *v = varFind(names[k], lens[k]);
                if (rb[k] == ra[k] + 1 && tIs(ra[k], "None") && v && v->decl == s && v->t.k >= PY_Y_INT &&
                    v->t.k <= PY_Y_BOOL && !noneTested(names[k], lens[k], g_curFn)) {
                    /* `best_name, best_score = None, -1` (a model tester's round 1388): a start value of the type
                     * a later assignment gives it */
                    snprintf(x, sizeof(x), "%s", v->t.k == PY_Y_TEXT ? "\"\"" : v->t.k == PY_Y_INT ? "0" :
                                                  v->t.k == PY_Y_REAL ? "0.0" : "false");
                    t = v->t;
                } else if (!xRange(ra[k], rb[k], x, sizeof(x), &t, &p)) {
                    return false;
                }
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
    if (tIs(0, "let") && g_tk[1].k == PY_P_ID && tIs(2, ":")) {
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
        if (dt.k == PY_Y_REAL && t.k == PY_Y_INT) toReal(x, sizeof(x), &p);
        else if (dt.k == PY_Y_UNK || dt.k != t.k || ((dt.k == PY_Y_LIST || dt.k == PY_Y_MAP) && t.e != PY_Y_UNK && dt.e != t.e))
            return false;
        bfmt(o, "let %.*s: %.*s = %s;", g_tk[1].n, g_tk[1].s, (int)(tb - ta), ta, x);
        return true;
    }
    /* `let (qty, qtyOk) = try_parse_int(parts[2].strip())` */
    if (tIs(0, "let") && tIs(1, "(") && g_tk[2].k == PY_P_ID && tIs(3, ",") && g_tk[4].k == PY_P_ID && tIs(5, ")") &&
        tIs(6, "=") && (tIs(7, "try_parse_int") || tIs(7, "try_parse_real")) && tIs(8, "(")) {
        int close = closeOf(8);
        if (close < 0 || (close != g_ntk - 1 && !(close == g_ntk - 2 && tIs(g_ntk - 1, ";")))) return false;
        char x[1400];
        PT t;
        int p;
        if (!xRange(9, close, x, sizeof(x), &t, &p) || t.k != PY_Y_TEXT) return false;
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
        if (eq == 1 && g_tk[0].k == PY_P_ID) {
            char name[40];
            tokText(0, name, sizeof(name));
            PVar *v = varFind(name, (int)strlen(name));
            bool decl = !v || v->decl == s || (v->fn != g_curFn);
            bool keyed = false;
            if ((tIs(2, "max") || tIs(2, "min")) && tIs(3, "(") && closeOf(3) == g_ntk - 1)
                for (int j = 5, d = 0; j + 1 < g_ntk - 1 && !keyed; j++) {
                    if (tIs(j - 1, "(") || tIs(j - 1, "[")) d++;
                    else if (tIs(j - 1, ")") || tIs(j - 1, "]")) d--;
                    if (d == 0 && tIs(j - 1, ",") && tIs(j, "key") && tIs(j + 1, "=")) keyed = true;
                }
            if (keyed) {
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
                if ((tIs(4, "[") || tIs(4, "{")) && closeOf(4) == g_ntk - 2) {
                    lb = 4;
                    rb = g_ntk - 2;
                } else {
                    lb = 3;
                    bare = true;
                }
            }
            if ((tIs(lb, "{") || tIs(lb, "[") || bare) && closeOf(lb) == rb) {
                bool dict = tIs(lb, "{");
                int fr = -1, colon = -1, cond = -1, dd = 0;
                for (int j = lb + 1; j < rb; j++) {
                    if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) dd++;
                    else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) dd--;
                    else if (dd == 0 && fr < 0 && dict && colon < 0 && tIs(j, ":")) colon = j;
                    else if (dd == 0 && fr < 0 && tIs(j, "for")) fr = j;
                    else if (dd == 0 && fr > 0 && cond < 0 && tIs(j, "if")) cond = j;
                }
                /* `{e.name for e in entries if e.score < PASS}`: a set, each item once (a model tester's Python
                   series, walked ahead of round 1436) */
                bool set = dict && colon < 0;
                if (set) dict = false;
                if (sortIt && dict) return false;
                /* `sorted({r.subject for rs in by_student.values() for r in rs})`: a loop in a loop, the inner over
                   each outer item (walked ahead of round 1482) */
                int fr2 = -1;
                if (fr > lb + 1 && !dict) {
                    int d3 = 0;
                    for (int j = fr + 3; j < rb && fr2 < 0; j++) {
                        if (tIs(j, "(") || tIs(j, "[") || tIs(j, "{")) d3++;
                        else if (tIs(j, ")") || tIs(j, "]") || tIs(j, "}")) d3--;
                        else if (d3 == 0 && tIs(j, "for")) fr2 = j;
                    }
                }
                if (fr2 > 0) {
                    if (g_tk[fr + 1].k != PY_P_ID || !tIs(fr + 2, "in") || g_tk[fr2 + 1].k != PY_P_ID ||
                        !tIs(fr2 + 2, "in") || (cond > 0 && cond < fr2))
                        return false;
                    return xNestedComp(o, name, decl, lb, rb, fr, fr2, cond, set, sortIt);
                }
                /* `[s for s, n in stock.items() if n < LOW]`: the key and its value (a model tester's Python
                   series, walked ahead of round 1434) */
                bool pair = fr > lb + 1 && g_tk[fr + 1].k == PY_P_ID && tIs(fr + 2, ",") && g_tk[fr + 3].k == PY_P_ID &&
                            tIs(fr + 4, "in");
                int ce0 = cond > 0 ? cond : rb;
                if (pair && !(ce0 - 4 > fr + 5 && tIs(ce0 - 1, ")") && tIs(ce0 - 2, "(") && tIs(ce0 - 3, "items") &&
                              tIs(ce0 - 4, ".")))
                    return false;
                if (fr > lb + 1 && g_tk[fr + 1].k == PY_P_ID && (tIs(fr + 2, "in") || pair) &&
                    (!dict || (colon > lb + 1 && colon < fr))) {
                    int ce = pair ? ce0 - 4 : ce0;
                    char coll[600];
                    PT ct;
                    int cp;
                    if (!xRange(pair ? fr + 5 : fr + 3, ce, coll, sizeof(coll), &ct, &cp)) return false;
                    char pn[40] = "";
                    PT pt0 = mk(PY_Y_UNK);
                    if (pair) {
                        /* `{n: sum(r.score for r in rs) / len(rs) for n, rs in by_name.items()}`: a map of lists too
                           (walked ahead of round 1482) */
                        char tb0[48];
                        if (ct.k != PY_Y_MAP || cp < PR_ATOM ||
                            !(scalarName(ct.e) || (ct.e == PY_Y_LIST && typeName(valT(ct), tb0, sizeof(tb0)))))
                            return false;
                        tokText(fr + 3, pn, sizeof(pn));
                        pt0 = valT(ct);
                    }
                    PVar *pv = pair ? varFind(pn, (int)strlen(pn)) : NULL;
                    PT psaved = pv ? pv->t : mk(PY_Y_UNK);
                    int psavedN = g_nvar;
                    if (pair) {
                        if (pv) pv->t = pt0;
                        else varSet(pn, (int)strlen(pn), pt0, g_curFn, s);
                    }
                    PT it;
                    if (ct.k == PY_Y_MAP) it = mk(PY_Y_TEXT);
                    else if (ct.k == PY_Y_LIST && scalarName(ct.e)) it = mk(ct.e);
                    else if (ct.k == PY_Y_LIST && ct.e == PY_Y_REC && ct.ee >= 0 && ct.ee < g_nrec)
                        it = mk2(PY_Y_REC, ct.ee); /* `[x.score for x in by_name[name]]` (walked ahead of round 1436) */
                    else if (ct.k == PY_Y_TEXT) it = mk(PY_Y_TEXT);
                    else return false;
                    char xn[40];
                    tokText(fr + 1, xn, sizeof(xn));
                    PVar *xv = varFind(xn, (int)strlen(xn));
                    PT saved = xv ? xv->t : mk(PY_Y_UNK);
                    int savedN = g_nvar;
                    if (xv) xv->t = it;
                    else varSet(xn, (int)strlen(xn), it, g_curFn, s);
                    char kx[600] = "", vx[1400] = "", fx[600] = "", pre[900] = "", vpre[sizeof(g_pre)] = "";
                    PT kt = mk(PY_Y_UNK), vt = mk(PY_Y_UNK), ft = mk(PY_Y_BOOL);
                    int kp, vp, fp;
                    /* a value's own loop, `sum(r.score for r in rs)`, goes in the loop before it (walked ahead of
                       round 1482) */
                    bool preWas = g_preOn;
                    g_pre[0] = '\0';
                    g_preOn = !g_quiet;
                    bool ok = dict ? xRange(lb + 1, colon, kx, sizeof(kx), &kt, &kp) && kt.k == PY_Y_TEXT &&
                                         xRange(colon + 1, fr, vx, sizeof(vx), &vt, &vp)
                                   : xRange(lb + 1, fr, vx, sizeof(vx), &vt, &vp);
                    g_preOn = preWas;
                    snprintf(vpre, sizeof(vpre), "%s", g_pre);
                    g_pre[0] = '\0';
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
                        ok = f2 > cond + 3 && g_tk[f2 + 1].k == PY_P_ID && tIs(f2 + 2, "in") && f2 + 3 < rb - 1;
                        char ys[600], yn[40], px[600], flag[24];
                        PT yt, pt;
                        int yp, pp;
                        if (ok) ok = xRange(f2 + 3, rb - 1, ys, sizeof(ys), &yt, &yp) && yt.k == PY_Y_LIST &&
                                     scalarName(yt.e);
                        if (ok) {
                            tokText(f2 + 1, yn, sizeof(yn));
                            PVar *yv = varFind(yn, (int)strlen(yn));
                            PT ysaved = yv ? yv->t : mk(PY_Y_UNK);
                            int ysavedN = g_nvar;
                            if (yv) yv->t = mk(yt.e);
                            else varSet(yn, (int)strlen(yn), mk(yt.e), g_curFn, s);
                            ok = xRange(cond + 3, f2, px, sizeof(px), &pt, &pp) && pt.k == PY_Y_BOOL;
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
                        ok = xRange(cond + 1, rb, fx, sizeof(fx), &ft, &fp) && ft.k == PY_Y_BOOL;
                    }
                    if (xv) xv->t = saved;
                    else g_nvar = savedN;
                    if (pair) {
                        if (pv) pv->t = psaved;
                        else if (g_nvar > psavedN) g_nvar = psavedN;
                    }
                    const char *vn = ok ? scalarName(vt.k) : NULL;
                    if (!vn || (sortIt && vt.k == PY_Y_BOOL)) return false;
                    char tb[48], lc[640];
                    snprintf(tb, sizeof(tb), dict ? "Map[Text, %s]" : "%s[]", vn);
                    snprintf(lc, sizeof(lc), ct.k == PY_Y_MAP ? "keys(%s)" : "%s", coll);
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
                    if (pair) {
                        char tb2[48];
                        const char *pt = typeName(pt0, tb2, sizeof(tb2));
                        if (!pt) return false;
                        bfmt(o, "let %s: %s = %s[%s]; ", pn, pt, coll, xn);
                    }
                    if (vpre[0]) bput(o, vpre);
                    if (cond > 0) bfmt(o, "if %s { ", fx);
                    if (dict) bfmt(o, "%s[%s] = %s;", name, kx, vx);
                    else if (set) bfmt(o, "if !contains(%s, %s) { %s = %s + [%s]; }", name, vx, name, name, vx);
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
            /* a value's own loop, `top = books.most_common(2)`, goes before it (walked ahead of round 1484) */
            bool preWas = g_preOn;
            g_pre[0] = '\0';
            g_preOn = !g_quiet;
            bool aok = xE(x, sizeof(x), &t, &p) && atEnd();
            g_preOn = preWas;
            char apre[sizeof(g_pre)];
            snprintf(apre, sizeof(apre), "%s", g_pre);
            g_pre[0] = '\0';
            if (!aok) return false;
            bput(o, apre);
            if (decl) {
                PT dt = v ? v->t : t;
                if ((dt.k == PY_Y_MAP || dt.k == PY_Y_LIST) && dt.e == PY_Y_UNK) return false;
                if (dt.k == PY_Y_REAL && t.k == PY_Y_INT) toReal(x, sizeof(x), &p);
                else if (dt.k != t.k) return false;
                char tb[48];
                const char *tn = typeName(dt, tb, sizeof(tb));
                if (!tn) return false;
                bfmt(o, "let %s: %s = %s;", name, tn, x);
            } else {
                if (v->t.k == PY_Y_REAL && t.k == PY_Y_INT) toReal(x, sizeof(x), &p);
                else if (v->t.k != t.k && !(t.k == PY_Y_MAP || t.k == PY_Y_LIST)) return false;
                bfmt(o, "%s = %s;", name, x);
            }
            return true;
        }
        if (eq > 1) {
            char lv[1400], x[1400];
            PT lt, t;
            int lp, p;
            g_lval = true;
            bool lok = xRange(0, eq, lv, sizeof(lv), &lt, &lp);
            g_lval = false;
            if (!lok) return false;
            g_pos = eq + 1;
            if (!xE(x, sizeof(x), &t, &p) || !atEnd()) return false;
            if (lt.k == PY_Y_REAL && t.k == PY_Y_INT) toReal(x, sizeof(x), &p);
            else if (lt.k != t.k) return false;
            bfmt(o, "%s = %s;", lv, x);
            return true;
        }
    }
    /* a call of the program's own: `main()` */
    if (g_tk[0].k == PY_P_ID && tIs(1, "(") && closeOf(1) == g_ntk - 1) {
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
/* `try:` with `scores = [int(x) for x in rest.split()]` and an `except ValueError:` that leaves (a model tester's
 * round 1388): a loop of `try_parse_int` */
static bool xTryList(PBuf *o, int s, int *end) {
    int body = nextUnit(s);
    if (!body || g_ind[body] <= g_ind[s]) return false;
    int ex = nextUnit(body);
    if (!ex || g_ind[ex] != g_ind[s] || !isHead(ex, "except") || !isOpener(ex)) return false;
    {
        const char *a, *b;
        lineCode(ex, &a, &b);
        if (!(hasText(a, b, "ValueError") || b - a == 7)) return false;
    }
    int after = nextUnit(ex);
    if (!after || g_ind[after] <= g_ind[ex]) return false;
    int last = blockEnd(ex), lastU = 0;
    for (int u = after; u && u <= last; u = nextUnit(u)) {
        if (isHead(u, "except") || isHead(u, "else") || isHead(u, "finally")) return false;
        if (g_ind[u] == g_ind[after]) lastU = u;
    }
    {
        int fol = 0;
        for (int l = last + 1; l <= g_nl; l++)
            if (g_us[l] == l) {
                fol = l;
                break;
            }
        if (fol && g_ind[fol] == g_ind[s] && (isHead(fol, "except") || isHead(fol, "else") || isHead(fol, "finally")))
            return false;
        const char *a, *b;
        lineCode(lastU, &a, &b);
        if (!lastU || !(startsWord(a, b, "return") || startsWord(a, b, "continue") || startsWord(a, b, "break")))
            return false;
    }
    if (!lexLines(body, g_ue[body])) return false;
    g_curFn = g_fnOf[body];
    if (!(g_ntk > 12 && g_tk[0].k == PY_P_ID && tIs(1, "=") && tIs(2, "[") && closeOf(2) == g_ntk - 1 &&
          (tIs(3, "int") || tIs(3, "float")) && tIs(4, "(") && g_tk[5].k == PY_P_ID && tIs(6, ")") && tIs(7, "for") &&
          g_tk[8].k == PY_P_ID && g_tk[8].n == g_tk[5].n && !strncmp(g_tk[8].s, g_tk[5].s, (size_t)g_tk[5].n) &&
          tIs(9, "in")))
        return false;
    for (int j = 10, d = 0; j < g_ntk - 1; j++) {
        if (tIs(j, "(") || tIs(j, "[")) d++;
        else if (tIs(j, ")") || tIs(j, "]")) d--;
        else if (d == 0 && (tIs(j, "if") || tIs(j, "for"))) return false;
    }
    bool isInt = tIs(3, "int");
    bool words = g_ntk - 1 - 10 > 4 && tIs(g_ntk - 2, ")") && tIs(g_ntk - 3, "(") && tIs(g_ntk - 4, "split") &&
                 tIs(g_ntk - 5, ".");
    char coll[1400], xn[40], vn[40], nn[40], okn[48];
    PT ct;
    int cp;
    if (words) {
        char e[1400];
        if (!xRange(10, g_ntk - 5, e, sizeof(e), &ct, &cp) || ct.k != PY_Y_TEXT) return false;
        snprintf(coll, sizeof(coll), "split(%s, \" \")", e);
    } else if (!xRange(10, g_ntk - 1, coll, sizeof(coll), &ct, &cp) || ct.k != PY_Y_LIST || ct.e != PY_Y_TEXT) {
        return false;
    }
    tokText(0, vn, sizeof(vn));
    tokText(8, xn, sizeof(xn));
    if (!nameFreeAt(xn, (int)strlen(xn)) || !freshName(isInt ? "n" : "f", nn, sizeof(nn))) return false;
    snprintf(okn, sizeof(okn), "%sOk", nn);
    if (wordUsed(okn)) return false;
    PVar *v = varFind(vn, (int)strlen(vn));
    bool decl = !v || v->decl == body || v->fn != g_curFn;
    if (decl) bfmt(o, "let %s: %s = []; ", vn, isInt ? "Int[]" : "Real[]");
    else bfmt(o, "%s = []; ", vn);
    bfmt(o, "loop %s in %s { ", xn, coll);
    /* `split(s, " ")` keeps the empty words between two blanks, where Python's `split()` has none */
    if (words) bfmt(o, "if length(%s) > 0 { ", xn);
    bfmt(o, "let (%s, %s) = %s(%s%s%s); if !%s { ", nn, okn, isInt ? "try_parse_int" : "try_parse_real",
         words ? "" : "trim(", xn, words ? "" : ")", okn);
    if (!xBlockStmts(o, after, last, 1)) return false;
    bfmt(o, " } %s = %s + [%s];%s }", vn, vn, nn, words ? " }" : "");
    *end = last;
    return o->ok;
}

static bool xTry(PBuf *o, int s, int *end) {
    {
        PBuf save = *o;
        if (xTryList(o, s, end)) return true;
        *o = save;
        if (o->n) o->s[o->u] = '\0';
    }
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
        if (!(g_tk[0].k == PY_P_ID && tIs(1, "=") && (tIs(2, "int") || tIs(2, "float")) && tIs(3, "(") &&
              closeOf(3) == g_ntk - 1))
            return false;
        char arg[1400];
        PT t;
        int p;
        if (!xRange(4, g_ntk - 1, arg, sizeof(arg), &t, &p) || t.k != PY_Y_TEXT) return false;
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
    if (pscalStackLow()) return false;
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
static const char *blockHintIn(int s, const int *heads, int nh, int e, int *kindp);

static const char *blockHint(int s) {
    int kind = 0;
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
    /* a head may need a type of its own, `type Keyed { ... }` (walked ahead of round 1482) */
    g_sExtra[0] = '\0';
    g_sTop = true;
    const char *bh = blockHintIn(s, heads, nh, e, &kind);
    g_sTop = false;
    g_sExtra[0] = '\0';
    return bh;
}

static const char *blockHintIn(int s, const int *heads, int nh, int e, int *kindp) {
    char out[2400];
    PBuf o;
    binit(&o, out, sizeof(out));
    int kind = *kindp;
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
            if (ok && o.ok && o.u < 360 && !g_sExtra[0]) {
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
    if (g_sExtra[0]) bput(&xb, g_sExtra);
    if (!o.ok || !xb.ok) return NULL;
    snprintf(g_hint, sizeof(g_hint),
             "this is Python: Aether's blocks are in braces, not indentation, so in Aether the line is `%s`%s, "
             "with a `}` as a new line after line %d.",
             out, extra, e);
    rClose(s, out, extra, e);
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
    int ri = recIdx(s);
    if (ri >= 0) {
        /* a tuple or `None`: a record and a `Bool` */
        PRec *r = &g_rec[ri];
        char ty[600], ex[1200], call[200] = "", cv[40] = "";
        PBuf t, x;
        binit(&t, ty, sizeof(ty));
        binit(&x, ex, sizeof(ex));
        if (r->of) {
            /* a class's value or `None`: the class's value and a `Bool`, no other type (walked ahead of round 1482) */
            bfmt(&o, ") -> (%s, Bool) {", r->tname);
            if (!o.ok) return NULL;
            snprintf(g_hint, sizeof(g_hint),
                     "this is Python: in Aether a function that gives a `%s` or `None` gives a `%s` and a `Bool`, and its "
                     "blocks are in braces, so the line is `%s`, with a `}` as a new line after line %d. Its `return "
                     "None` is `ret (new %s { }, false);` and its other `return x` is `ret (x, true);`.",
                     r->tname, r->tname, out, e, r->tname);
            rClose(s, out, "", e);
            return g_hint;
        }
        bfmt(&t, "type %s { ", r->tname);
        for (int k = 0; k < r->nf; k++) {
            char tb[48];
            bfmt(&t, "%s: %s; ", r->f[k], typeName(r->ft[k], tb, sizeof(tb)));
        }
        bput(&t, "}");
        bfmt(&o, ") -> (%s, Bool) {", r->tname);
        bput(&x, "Its `return (");
        for (int k = 0; k < r->nf; k++) bfmt(&x, "%s%s", k ? ", " : "", r->f[k]);
        bfmt(&x, ")` is `ret (new %s { ", r->tname);
        for (int k = 0; k < r->nf; k++) bfmt(&x, "%s%s: %s", k ? ", " : "", r->f[k], r->f[k]);
        bfmt(&x, " }, true);` and its `return None` is `ret (new %s { }, false);`", r->tname);
        /* where it is called: `e = parse(line)` */
        for (int u = 1; u <= g_nl && !call[0]; u++) {
            if (g_us[u] != u) continue;
            const char *ua, *ub;
            lineCode(u, &ua, &ub);
            const char *eq = strstr(ua, " = ");
            if (!eq || eq >= ub || ub - ua > 150) continue;
            const char *nm = ua;
            while (nm < eq && (isalnum((unsigned char)*nm) || *nm == '_')) nm++;
            if (nm != eq || eq == ua) continue;
            const char *c = eq + 3;
            size_t fl = strlen(name);
            if (strncmp(c, name, fl) || c[fl] != '(' || ub[-1] != ')') continue;
            snprintf(call, sizeof(call), "%.*s", (int)(ub - ua), ua);
            snprintf(cv, sizeof(cv), "%.*s", (int)(eq - ua), ua);
            int save = g_curFn;
            g_curFn = g_fnOf[u];
            char okn[48];
            recOk(cv, (int)strlen(cv), okn, sizeof(okn));
            g_curFn = save;
            bfmt(&x, "; where it is called, `%s` is `let (%s, %s) = %.*s;`, `%s is None` is `!%s`", call, cv, okn,
                 (int)(ub - (eq + 3)), eq + 3, cv, okn);
            bput(&x, ", and ");
            for (int k = 0; k < r->nf; k++)
                bfmt(&x, "%s`%s[%d]`", k == 0 ? "" : (k == r->nf - 1 ? " and " : ", "), cv, k);
            bput(&x, " are ");
            for (int k = 0; k < r->nf; k++)
                bfmt(&x, "%s`%s.%s`", k == 0 ? "" : (k == r->nf - 1 ? " and " : ", "), cv, r->f[k]);
        }
        bput(&x, ".");
        if (!o.ok || !t.ok || !x.ok) return NULL;
        snprintf(g_hint, sizeof(g_hint),
                 "this is Python: in Aether a function that gives a tuple or `None` gives a record and a `Bool`, and "
                 "its blocks are in braces, so the line is `%s`, with `%s` as a line before it and a `}` as a new line "
                 "after line %d. %s",
                 out, ty, e, ex);
        char extra[700];
        snprintf(extra, sizeof(extra), " with `%s` before it", ty);
        rClose(s, out, extra, e);
        return g_hint;
    }
    char rb[200];
    const char *rn = f->hasRet ? typeName(f->ret, rb, sizeof(rb)) : "Void";
    if (f->ntup > 1) {
        /* `return entries, bad`: a pair */
        PBuf rt;
        binit(&rt, rb, sizeof(rb));
        bput(&rt, "(");
        for (int k = 0; k < f->ntup; k++) {
            char tb[48];
            const char *tn = typeName(f->tup[k], tb, sizeof(tb));
            if (!tn) return NULL;
            bfmt(&rt, "%s%s", k ? ", " : "", tn);
        }
        bput(&rt, ")");
        if (!rt.ok) return NULL;
        rn = rb;
    } else if (f->ntup == -1) {
        return NULL;
    }
    if (!rn) return NULL;
    if (!f->hasRet && f->ntup < 2)
        /* `return (user, action, ms)` and `return None`: a value of a type this file does not know is not `-> Void`
         * (a model tester's round 1386) */
        for (int u = nextUnit(s); u && u <= e; u = nextUnit(u)) {
            const char *ra, *rb2;
            lineCode(u, &ra, &rb2);
            if (startsWord(ra, rb2, "return") && rb2 - ra > 6) return NULL;
            if (startsWord(ra, rb2, "ret") && rb2 - ra > 4 && rb2[-1] == ';' && !startsWith(ra, rb2, "ret;")) return NULL;
        }
    bfmt(&o, ") -> %s {", rn);
    if (!o.ok) return NULL;
    snprintf(g_hint, sizeof(g_hint),
             "this is Python: Aether's blocks are in braces, not indentation, so in Aether the line is `%s`, "
             "with a `}` as a new line after line %d.",
             out, e);
    rClose(s, out, "", e);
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
    /* a decorator, `@dataclass` above `class Student:` */
    if (a < b && *a == '@') {
        int nx = nextUnit(s);
        const char *na, *nb;
        if (!nx) return false;
        unitCode(nx, &na, &nb);
        return (startsWord(na, nb, "class") || startsWord(na, nb, "def")) && isOpener(nx);
    }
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
    for (int i = 0; i < k; i++) g_nextL[i] = lines[i];
    g_nextK = k;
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

/* the forms for a program's lines the listing leaves untold, each for the Python words that call for it */
static const struct {
    const char *trig[5];
    bool opener;
    const char *text;
} kPyForms[] = {
    { { "None", NULL }, false,
      "a function that gives a tuple or `None` gives a record and a `Bool`: `type Event { user: Text; ms: Int; }`, "
      "`fn parse(line: Text) -> (Event, Bool) {`, `ret (new Event { user: user, ms: ms }, true);` and `ret (new Event "
      "{ }, false);`, and then `e = parse(line)` with `if e is None:` is `let (e, ok) = parse(line);` with `if !ok {`, "
      "and `e[0]` is `e.user`" },
    { { "try", "except", NULL }, false,
      "`try:` with `n = int(s)` and `except ValueError:` is `let (n, nOk) = try_parse_int(s);` with `if !nOk { ... }`, "
      "and `float(s)` is `try_parse_real(s)`" },
    { { ".append(", "defaultdict(", NULL }, false,
      "`xs = []` is `let xs: Int[] = [];` and `xs.append(x)` is `xs = xs + [x];`; `d = defaultdict(list)` is `let d: "
      "Map[Text, Int[]] = {};`, and `d[k].append(x)` is `if !has(d, k) { d[k] = []; } d[k] = d[k] + [x];`" },
    { { "key=", NULL }, false,
      "`sorted(m.items(), key=lambda kv: (-kv[1], kv[0]))` is a list of records sorted twice: `type Pair { key: Text; "
      "n: Int; }`, `loop k in keys(m) { pairs = pairs + [new Pair { key: k, n: m[k] }]; }`, then "
      "`sorted_by_desc(sorted_by(pairs, \"key\"), \"n\")`; and `max(xs, key=lambda e: e.ms)` is a loop that keeps the "
      "first largest, `if e.ms > best.ms { best = e; }`" },
    { { ".join(", NULL }, false,
      "`\", \".join(xs)` is `join(xs, \", \")`, and over a generator, `\", \".join(f\"{a}={n}\" for a, n in pairs)`, "
      "the `Text[]` is built in a loop first: `loop p in pairs { shown = shown + [p.key + \"=\" + int_to_text(p.n)]; "
      "}`, then `join(shown, \", \")`" },
    { { ".get(", "= {}", ".items()", NULL }, false,
      "`d = {}` is `let d: Map[Text, Int] = {};`, `d.get(k, 0)` is `get(d, k, 0)`, `for k in sorted(d):` is `loop k in "
      "sorted(keys(d)) {`, and `d.items()` is a loop over `keys(d)` with `d[k]`" },
    { { "print(", NULL }, false,
      "`print(f\"{a}: {n:.1f}\")` is `fx { println(a, \": \", format_float(n, 1)); }`, and `str(n)` is "
      "`int_to_text(n)`" },
    { { ".strip(", ".lower(", ".split(", "len(", " in (" }, false,
      "`s.strip().lower()` is `lower(trim(s))`, `s.split(\",\")` is `split(s, \",\")`, `len(xs)` is `length(xs)`, and "
      "`x not in (\"a\", \"b\")` is `x != \"a\" && x != \"b\"`" },
    { { "def ", NULL }, false,
      "`def f(s, n):` is `fn f(s: Text, n: Int) -> Real {`, each parameter and the result with its type (`-> Void` "
      "when it gives nothing), and `return x` is `ret x;`" },
    { { NULL }, true,
      "a block is in braces: `for x in xs:` is `loop x in xs {`, `if c:` is `if c {`, and a block's `}` goes on a new "
      "line after its last line" },
    { { "__name__", NULL }, false, "`if __name__ == \"__main__\":` with `main()` is `main();` as the last line" },
};

/* The program's other Python lines after the error line's hint: each that this file reads, in Aether, and the
 * forms for the rest. A first hint that said only "leave out line 1" for `from collections import defaultdict`
 * left a 50-line program to a round a line (a model tester's round 1386, the first of a Python series). */
/* a local that Aether would refuse beside a top-level name, `low` in `main` with `LOW = 6` at the top (NAME-001: a
 * local may not reuse a top-level name, nor differ from one only by case): the told lines name it apart (a model
 * tester's Python series, walked ahead of round 1434) */
typedef struct {
    int fn;
    char from[40], to[40], top[40];
} PRen;

static bool sameNoCase(const char *a, const char *b) {
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    return !*a && !*b;
}

static int findRenames(PRen *r, int max) {
    int nr = 0;
    for (int j = 0; j < g_nvar && nr < max; j++) {
        if (!g_var[j].fn) continue;
        for (int i = 0; i < g_nvar; i++) {
            if (g_var[i].fn || !sameNoCase(g_var[i].name, g_var[j].name)) continue;
            bool dup = false;
            for (int q = 0; q < nr; q++)
                if (r[q].fn == g_var[j].fn && !strcmp(r[q].from, g_var[j].name)) dup = true;
            char base[48];
            snprintf(base, sizeof(base), "%s2", g_var[j].name);
            if (dup || strlen(base) >= sizeof(r[nr].to) || !freshName(base, r[nr].to, sizeof(r[nr].to))) break;
            r[nr].fn = g_var[j].fn;
            snprintf(r[nr].from, sizeof(r[nr].from), "%s", g_var[j].name);
            snprintf(r[nr].top, sizeof(r[nr].top), "%s", g_var[i].name);
            nr++;
            break;
        }
    }
    return nr;
}

/* the name `from` as `to` in told Aether: not a string's words, a `.field`, or a field of `new T { f: ... }` or
 * `type T { f: ...; }`; whether it was there */
static bool renameIn(char *buf, size_t n, const char *from, const char *to) {
    char out[4000];
    size_t u = 0, fl = strlen(from), tl = strlen(to);
    int recAt[16], nrd = 0, depth = 0;
    bool pendRec = false, did = false;
    for (const char *p = buf; *p;) {
        if (u + tl + 4 >= sizeof(out)) return false;
        if (*p == '"') {
            out[u++] = *p++;
            while (*p && *p != '"' && u + 4 < sizeof(out)) {
                if (*p == '\\' && p[1]) out[u++] = *p++;
                out[u++] = *p++;
            }
            if (*p) out[u++] = *p++;
            continue;
        }
        if (*p == '{') {
            depth++;
            if (pendRec && nrd < 16) recAt[nrd++] = depth;
            pendRec = false;
            out[u++] = *p++;
            continue;
        }
        if (*p == '}') {
            if (nrd && recAt[nrd - 1] == depth) nrd--;
            depth--;
            out[u++] = *p++;
            continue;
        }
        if (isalpha((unsigned char)*p) || *p == '_') {
            const char *q = p;
            while (isalnum((unsigned char)*q) || *q == '_') q++;
            size_t len = (size_t)(q - p);
            if ((len == 3 && !strncmp(p, "new", 3)) || (len == 4 && !strncmp(p, "type", 4))) pendRec = true;
            const char *r = q;
            while (*r == ' ') r++;
            bool field = nrd && recAt[nrd - 1] == depth && *r == ':';
            bool member = p > buf && p[-1] == '.';
            if (len == fl && !strncmp(p, from, fl) && !field && !member) {
                memcpy(out + u, to, tl);
                u += tl;
                did = true;
            } else {
                if (u + len + 4 >= sizeof(out)) return false;
                memcpy(out + u, p, len);
                u += len;
            }
            p = q;
            continue;
        }
        out[u++] = *p++;
    }
    out[u] = 0;
    if (u + 1 > n) return false;
    memcpy(buf, out, u + 1);
    return did;
}

static const char *pyWhole(const char *h, int ef, int et) {
    /* the error line has no hint of its own, `def parse(line):` of a function whose record is not known: the
       program's other lines still have theirs, and it is counted with the lines still Python (a model tester's
       Python series, walked ahead of round 1434) */
    bool own = h != NULL;
    if (!own) {
        const char *ea = ef > 0 && ef <= g_nl ? lineAt(ef) : NULL;
        while (ea && (*ea == ' ' || *ea == '\t')) ea++;
        if (!ea || strncmp(ea, "def ", 4)) return NULL;
        h = "this is Python: in Aether a function is `fn name(arg: Type) -> Type { ... }`.";
        ef = et = -1;
    }
    char head[sizeof(g_hint)];
    snprintf(head, sizeof(head), "%s", h);
    PRen ren[4];
    int nren = findRenames(ren, 4);
    bool renUsed[4] = {false, false, false, false};
    for (int q = 0; q < nren; q++)
        if (ef > 0 && (ef == ren[q].fn || g_fnOf[ef] == ren[q].fn) && renameIn(head, sizeof(head), ren[q].from, ren[q].to))
            renUsed[q] = true;
    size_t hl = strlen(head);
    if (hl > 2400) return h;
    char tx[3400];
    size_t room = sizeof(g_hint) - 250 - hl, tu = 0, budget = room > 3800 ? 3200 : (room > 600 ? room - 600 : 0);
    int nf[48], nt[48], off[48], k = 0;
    int pend = 0, pmin = 0, pmax = 0, skip = 0, closes = 0;
    int lvf[4], lvt[4], nlv = 0;
    char lvw[4][240];
    unsigned forms = 0;
    for (int u = 1; u <= g_nl; u++) {
        if (g_us[u] != u || u <= skip || (u >= ef && u <= et)) continue;
        bool listed = false;
        for (int i = 0; i < g_nextK; i++)
            if (g_nextL[i] == u) listed = true;
        if (listed) continue;
        const char *ua, *ub;
        unitCode(u, &ua, &ub);
        if (ua >= ub || !pyUnit(u)) continue;
        g_r.from = 0;
        const char *hu = pyLineHint(u);
        if (hu && g_r.from && g_r.from < u) continue; /* told with an earlier line: an `elif` with its `if` */
        /* an Aether `let` already, `let LINES: Text[] = [...];` */
        if (!hu && startsWord(ua, ub, "let") && ub > ua && ub[-1] == ';') continue;
        /* a line to leave out, `@dataclass` (a model tester's round 1388) */
        if (hu && g_r.from == u && g_r.leave && nlv < 4 && strlen(g_r.text) < sizeof(lvw[0])) {
            lvf[nlv] = g_r.from;
            lvt[nlv] = g_r.to;
            snprintf(lvw[nlv++], sizeof(lvw[0]), "%s", g_r.text);
            skip = g_r.to;
            continue;
        }
        char one[3900];
        bool fits = false;
        /* a line cut short in g_r is not told */
        if (hu && g_r.from == u && !g_r.leave && strlen(g_r.text) + 1 < sizeof(g_r.text) &&
            strlen(g_r.extra) + 1 < sizeof(g_r.extra)) {
            for (int q = 0; q < nren; q++)
                if ((u == ren[q].fn || g_fnOf[u] == ren[q].fn) && renameIn(g_r.text, sizeof(g_r.text), ren[q].from, ren[q].to))
                    renUsed[q] = true;
            if (g_r.close)
                snprintf(one, sizeof(one), "`%s`%s (its `}` on a new line after line %d)", g_r.text, g_r.extra, g_r.close);
            else
                snprintf(one, sizeof(one), "`%s`%s", g_r.text, g_r.extra);
            fits = k < 48 && tu + strlen(one) + 8 < budget && tu + strlen(one) + 8 < sizeof(tx);
        }
        if (!fits) {
            /* still Python: counted, with the forms its words call for; a `try` untold is untold whole, since its
             * body read alone, `ms = int(s)`, is not what it is in the `try` */
            bool whole = !hu && isOpener(u) && (isHead(u, "try") || isHead(u, "except") || isHead(u, "finally") ||
                                                isHead(u, "with"));
            int last = hu && g_r.from == u ? (g_r.close ? g_ue[u] : g_r.to) : (whole ? blockEnd(u) : g_ue[u]);
            if (!pend) pmin = u;
            for (int w = u; w && w <= last; w = nextUnit(w)) {
                const char *wa, *wb;
                unitCode(w, &wa, &wb);
                if (w != u && (wa >= wb || !pyUnit(w))) continue;
                pend++;
                for (size_t f = 0; f < sizeof(kPyForms) / sizeof(kPyForms[0]); f++) {
                    if (kPyForms[f].opener && isOpener(w)) forms |= 1u << f;
                    for (int j = 0; j < 5 && kPyForms[f].trig[j]; j++)
                        if (hasText(wa, wb, kPyForms[f].trig[j])) forms |= 1u << f;
                }
                if (!whole && !(hu && g_r.from == u && !g_r.close)) break;
            }
            if (last > pmax) pmax = last;
            if (whole || (hu && g_r.from == u && !g_r.close)) skip = last;
            continue;
        }
        if (g_r.close) closes++;
        nf[k] = g_r.from;
        nt[k] = g_r.to;
        off[k] = (int)tu;
        memcpy(tx + tu, one, strlen(one) + 1);
        tu += strlen(one) + 1;
        k++;
        skip = g_r.close ? g_ue[u] : g_r.to;
    }
    /* `# events: user,action,ms`: Python's comments */
    int cl[8], nc = 0;
    for (int l = 1; l <= g_nl && nc < 8; l++) {
        if (g_us[l] || (l >= ef && l <= et)) continue;
        const char *ca = lineAt(l);
        if (!ca) continue;
        while (*ca == ' ' || *ca == '\t') ca++;
        if (*ca == '#') cl[nc++] = l;
    }
    if (!k && !pend && !nc && !nlv) return own ? h : NULL;
    if (!own && !k) return NULL;
    char out[sizeof(g_hint)];
    PBuf o;
    binit(&o, out, sizeof(out));
    bput(&o, head);
    if (k == 1) {
        if (nt[0] > nf[0]) bfmt(&o, " Lines %d to %d are Python as well: in Aether they are %s.", nf[0], nt[0], tx + off[0]);
        else bfmt(&o, " Line %d is Python as well: in Aether it is %s.", nf[0], tx + off[0]);
    } else if (k > 1) {
        bput(&o, " Lines ");
        for (int i = 0; i < k; i++) {
            bput(&o, i == 0 ? "" : (i == k - 1 ? " and " : ", "));
            if (nt[i] > nf[i]) bfmt(&o, "%d to %d", nf[i], nt[i]);
            else bfmt(&o, "%d", nf[i]);
        }
        bput(&o, " are Python as well: in Aether they are ");
        for (int i = 0; i < k; i++) bfmt(&o, "%s%s", i == 0 ? "" : (i == k - 1 ? " and " : ", "), tx + off[i]);
        bput(&o, ".");
    }
    for (int q = 0; q < nren; q++) {
        if (!renUsed[q]) continue;
        PFn *rf = fnAtLine(ren[q].fn);
        bfmt(&o, " In `%s`, `%s` is `%s` in those lines: in Aether a local may not %s the top-level `%s`.",
             rf ? rf->name : "its function", ren[q].from, ren[q].to,
             strcmp(ren[q].from, ren[q].top) ? "differ only by case from" : "reuse the name of", ren[q].top);
    }
    for (int i = 0; i < nlv; i++) {
        if (lvt[i] > lvf[i]) bfmt(&o, " Leave out lines %d to %d as well: %s.", lvf[i], lvt[i], lvw[i]);
        else bfmt(&o, " Leave out line %d as well: %s.", lvf[i], lvw[i]);
    }
    if (nc == 1) bfmt(&o, " Line %d is a comment: in Aether it starts with `//`, not `#`.", cl[0]);
    else if (nc > 1) {
        bput(&o, " Lines ");
        for (int i = 0; i < nc; i++) bfmt(&o, "%s%d", i == 0 ? "" : (i == nc - 1 ? " and " : ", "), cl[i]);
        bput(&o, " are comments: in Aether they start with `//`, not `#`.");
    }
    if (pend) {
        if (pend == 1 && pmax == pmin) bfmt(&o, " Line %d is still Python", pmin);
        else bfmt(&o, " %d more line%s, %d to %d, %s still Python", pend, pend == 1 ? "" : "s", pmin, pmax, pend == 1 ? "is" : "are");
        int nfm = 0;
        for (size_t f = 0; f < sizeof(kPyForms) / sizeof(kPyForms[0]) && nfm < 5; f++) {
            if (!(forms & (1u << f))) continue;
            if (kPyForms[f].opener && closes) continue; /* the told lines show the braces already */
            if (o.u + strlen(kPyForms[f].text) + 12 > sizeof(g_hint) - 120) continue;
            bfmt(&o, "%s%s", nfm == 0 ? ": in Aether, " : "; ", kPyForms[f].text);
            nfm++;
        }
        bput(&o, ".");
    }
    if (!o.ok) return own ? h : NULL;
    snprintf(g_hint, sizeof(g_hint), "%s", out);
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
    g_nextK = 0;
    g_r.from = 0;
    /* `for n in sorted(avg, key=lambda n: (-avg[n], n)):` over a map the program declares in Aether: one loop over
       its rows sorted, ahead of the reader's own form, a keyed list and a loop over its names (walked ahead of round
       1482) */
    const char *h = NULL;
    if (line <= g_nl && g_us[line] == line && isOpener(line) &&
        aetherPySortedLambdaHint(src, line, g_hint, sizeof(g_hint))) {
        size_t hl = strlen(g_hint);
        int e = blockEnd(line);
        if (e > line)
            snprintf(g_hint + hl, sizeof(g_hint) - hl, ", with a `}` as a new line after line %d.", e);
        h = g_hint;
    } else if (line <= g_nl && g_us[line]) {
        h = pyLineHint(line);
    }
    /* the lines the error line's own hint tells */
    int ef = g_r.from ? g_r.from : (line <= g_nl ? g_us[line] : 0), et = g_r.from ? g_r.to : ef;
    if (!closers) return h;
    if (h && line <= g_nl && g_us[line] == line) h = pyNextLines(line, h);
    int opens[12], ends[12];
    int k = missingClosers(s, eof, opens, ends, 12);
    if (!k) return pyWhole(h, ef, et);
    char tmp[sizeof(g_hint)];
    PBuf o;
    binit(&o, tmp, sizeof(tmp));
    if (h) bfmt(&o, "%s Aether's blocks close with `}`: ", h);
    else bput(&o, "this is Python: Aether's blocks close with `}`, not indentation: ");
    for (int i = 0; i < k; i++)
        bfmt(&o, "%sa `}` as a new line after line %d closes line %d's block", i == 0 ? "" : (i == k - 1 ? (k == 2 ? " and " : ", and ") : ", "),
             ends[i], opens[i]);
    bput(&o, ".");
    if (!o.ok) return pyWhole(h, ef, et);
    snprintf(g_hint, sizeof(g_hint), "%s", tmp);
    return pyWhole(g_hint, ef, et);
}

/* `class Student:`: `type Student {`, its `}` after the class's last line */
static const char *classHint(int ci) {
    PRec *r = &g_rec[ci];
    char head[80];
    snprintf(head, sizeof(head), "type %s {", r->tname);
    snprintf(g_hint, sizeof(g_hint),
             "this is Python: a class is a `type` in Aether, with its fields, `name: Text;`, and its methods inside "
             "it, so the line is `%s`, with a `}` as a new line after line %d.",
             head, r->end);
    rClose(r->head, head, "", r->end);
    return g_hint;
}

/* `def average(self) -> float:` in a class: `fn average() -> Real {`, inside the `type` */
static const char *methodHint(int s, int ci, int mi) {
    PRec *r = &g_rec[ci];
    PFn *f = fnAtLine(s);
    if (!f) return NULL;
    int e = blockEnd(s);
    char out[600], rb[48];
    PBuf o;
    binit(&o, out, sizeof(out));
    bfmt(&o, "fn %s(", r->mn[mi]);
    for (int i = 0; i < f->np; i++) {
        char tb[48];
        const char *tn = typeName(f->pt[i], tb, sizeof(tb));
        if (!tn) return NULL;
        bfmt(&o, "%s%s: %s", i ? ", " : "", f->pn[i], tn);
    }
    const char *rn = f->hasRet ? typeName(f->ret, rb, sizeof(rb)) : "Void";
    if (!rn) return NULL;
    if (!f->hasRet)
        for (int u = nextUnit(s); u && u <= e; u = nextUnit(u)) {
            const char *ra, *re;
            lineCode(u, &ra, &re);
            if (g_fnOf[u] == s && startsWord(ra, re, "return") && re - ra > 6) return NULL;
        }
    bfmt(&o, ") -> %s {", rn);
    if (!o.ok) return NULL;
    char prop[200] = "";
    if (r->mprop[mi])
        snprintf(prop, sizeof(prop), " Where it is read, `x.%s` is the call `x.%s()`.", r->mn[mi], r->mn[mi]);
    snprintf(g_hint, sizeof(g_hint),
             "this is Python: a method is written inside the `type`, with no `self` parameter (`self.x` stays as it "
             "is), so in Aether the line is `%s`, with a `}` as a new line after line %d.%s",
             out, e, prop);
    rClose(s, out, "", e);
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
    /* a class, `@dataclass` with `class Student:`, is a `type` (a model tester's round 1388) */
    if (*a == '@') {
        int nx = nextUnit(s);
        const char *na = "", *nb = "";
        if (nx) lineCode(nx, &na, &nb);
        if (startsWith(a, b, "@dataclass") && nx && startsWord(na, nb, "class") && classIdx(na + 6, 0) < 0)
            return leaveOut(s, s, "a `type` is Aether's record, and needs no `@dataclass`");
        if (startsWith(a, b, "@property") && nx && startsWord(na, nb, "def")) {
            int mi = -1, ci = methodAt(nx, &mi);
            if (ci < 0) return NULL;
            char why[240];
            snprintf(why, sizeof(why), "Aether has no properties: `%s` is a method, read with `()` as `x.%s()`",
                     g_rec[ci].mn[mi], g_rec[ci].mn[mi]);
            return leaveOut(s, s, why);
        }
        return NULL;
    }
    for (int i = 0; i < g_nrec; i++) {
        PRec *r = &g_rec[i];
        if (!r->cls) continue;
        if (r->head == s) return classHint(i);
        if (r->init == s)
            return leaveOut(s, s, "Aether makes a record with `new`, `new T { name: x }`, so `__init__` goes, and each "
                                  "line under it that sets a field is that field in the type");
        for (int k = 0; k < r->nf; k++) {
            if (r->fl[k] != s) continue;
            char tb[48], fo[200];
            const char *tn = typeName(r->ft[k], tb, sizeof(tb));
            if (!tn) return NULL;
            if (r->fdef[k][0]) snprintf(fo, sizeof(fo), "%s: %s = %s;", r->f[k], tn, r->fdef[k]);
            else snprintf(fo, sizeof(fo), "%s: %s;", r->f[k], tn);
            return told(s, s, fo);
        }
    }
    {
        int mi = -1, ci = startsWord(a, b, "def") ? methodAt(s, &mi) : -1;
        if (ci >= 0) return methodHint(s, ci, mi);
    }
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
    {
        /* `main()` at the end, with no `if __name__`: a call of the program's own function, `main();` (a model
           tester's Python series, walked ahead of round 1434) */
        const char *n = a;
        while (n < b && (isalnum((unsigned char)*n) || *n == '_')) n++;
        PFn *mf = n > a && b - n == 2 && n[0] == '(' && n[1] == ')' && g_ind[s] == 0 && !g_fnOf[s] ? fnFind(a, (int)(n - a)) : NULL;
        if (mf && !mf->aether && !mf->cls && mf->np == 0) {
            char out[80];
            snprintf(out, sizeof(out), "%.*s;", (int)(b - a), a);
            return told(s, s, out);
        }
    }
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
        if (tIs(0, "loop") && g_tk[1].k == PY_P_ID && tIs(2, "in")) {
            for (int j = 3; j < g_ntk - 1; j++)
                if (tIs(j, "..")) return NULL;
            if (!xRange(3, g_ntk - 1, x, sizeof(x), &t, &p)) return NULL;
            if (t.k == PY_Y_MAP) {
                char k[1500];
                snprintf(k, sizeof(k), "keys(%s)", x);
                snprintf(x, sizeof(x), "%s", k);
            } else if (t.k != PY_Y_LIST && t.k != PY_Y_TEXT) {
                return NULL;
            }
            snprintf(hb, sizeof(hb), "loop %.*s in %s {", g_tk[1].n, g_tk[1].s, x);
        } else {
            if (!xRange(1, g_ntk - 1, x, sizeof(x), &t, &p) || t.k != PY_Y_BOOL) return NULL;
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
        rClose(s, hb, "", e);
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
            rClose(s, hb, "", e);
            return g_hint;
        }
    }
    if (isOpener(s) || ((startsWord(a, b, "if") || startsWord(a, b, "for") || startsWord(a, b, "while")) &&
                        hasText(a, b, ":")))
        return blockHint(s);
    char out[2400];
    PBuf o;
    binit(&o, out, sizeof(out));
    g_sExtra[0] = '\0';
    g_sWhy[0] = '\0';
    g_sTop = true;
    bool sok = xSimple(&o, s);
    g_sTop = false;
    if (!sok || !o.ok) return NULL;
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
    if (g_sExtra[0]) {
        /* a statement that needs a type of its own, `type Keyed { ... }` */
        char ex[sizeof(g_sExtra)];
        snprintf(ex, sizeof(ex), "%s", g_sExtra);
        told(s, g_ue[s], out);
        snprintf(g_r.extra, sizeof(g_r.extra), "%s", ex);
        snprintf(g_hint, sizeof(g_hint), "this is Python: in Aether the line is `%s`%s.", out, ex);
        return g_hint;
    }
    if (g_sWhy[0] && g_ue[s] == s) {
        char why[sizeof(g_sWhy)];
        snprintf(why, sizeof(why), "%s", g_sWhy);
        told(s, s, out);
        snprintf(g_hint, sizeof(g_hint), "this is Python: %s, so in Aether the line is `%s`.", why, out);
        return g_hint;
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

/* A `#` comment's line in a Python program, `// ...`, and the program's other Python lines (a model tester's
 * round 1386: with `from collections import defaultdict` left out, the next error was "`#` does not start a
 * comment", which said nothing of the 45 lines after it). */
const char *aetherPyCommentHint(int line) {
    hintLinesReset();
    const char *src = aetherGetLastSource();
    if (!src || line <= 0 || !looksLikePython(src)) return NULL;
    g_src = src;
    const char *r = NULL;
    if (buildUnits() && line <= g_nl && !g_us[line]) {
        markFunctions();
        learnProgram();
        g_nextK = 0;
        const char *a = lineAt(line);
        const char *e = a ? lineEndOf(a) : NULL;
        if (a) {
            while (a < e && (*a == ' ' || *a == '\t')) a++;
            while (e > a && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r')) e--;
        }
        if (a && a < e && *a == '#' && e - a < 400) {
            const char *t = a + 1;
            while (t < e && *t == ' ') t++;
            char h[600];
            snprintf(h, sizeof(h), "this is Python: in Aether a comment starts with `//`, not `#`, so the line is `// %.*s`.",
                     (int)(e - t), t);
            r = pyWhole(h, line, line);
            if (r == h) {
                snprintf(g_hint, sizeof(g_hint), "%s", h);
                r = g_hint;
            }
        }
    }
    g_src = NULL;
    return r;
}

const char *aetherPyAssignHint(int line) {
    hintLinesReset();
    g_assignOnly = true;
    const char *h = pyHint(line, false);
    g_assignOnly = false;
    g_src = NULL;
    return h;
}
