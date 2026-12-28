/* Visual Basic lines in Aether's words.
 *
 * A hurried model with Visual Basic (VB.NET) habits writes `Module Loans`
 * around `Sub Main()`, `'` comments, `Dim lines() As String = {...}`,
 * `Dim loans As New Dictionary(Of String, Integer)`, `For Each line As
 * String In lines` closed by `Next`, `If c Then` closed by `End If`,
 * `OrElse`, `Not` and `<>`, `Continue For`, `Integer.TryParse(t, d)`,
 * `loans.ContainsKey(m)`, `loans.Add(m, 0)`, `loans(m) += 1`, and
 * `Console.WriteLine(k & ": " & n)` (a model tester's Visual Basic series,
 * round 1286, 2026-12-09). The build said only that two expressions on one
 * line need an operator between them.
 *
 * aetherVbLineHint(line) tells a parse error's line as Aether writes it,
 * then the next few lines that are still Visual Basic, and closes with the
 * count, range and forms of the rest. The whole program is read at once, so
 * each name's type is known: `xs(i)` on a list or a map is `xs[i]`, a
 * `Dim d As Integer` that only an `Integer.TryParse(t, d)` sets goes, the
 * parse declaring `d` with its `dOk`, and `&` joins texts with numbers
 * turned into text, or gives `println` its pieces. NULL when the program is
 * not plainly Visual Basic, or when no line near the error is one this file
 * can write.
 *
 * A model that takes that hint writes every line in Aether's form and keeps
 * Visual Basic inside some of them: `parts.Length`, `OrElse`,
 * `Integer.TryParse(parts[2], d)` after `let d: Int = 0;`, `for k As String
 * In ...`, `late.Count` (round 1290). An error on such a line tells it, and
 * every other line like it, in Aether at once; `Select Case m` with its
 * `Case Is < 0` lines is an `if` chain (round 1295). `loop i in 0 To n - 1 {` and `&`
 * between texts are told the same way, and a `0..length(xs) - 1` carried over from `To` is
 * named beside them (rounds 1296 and 1297). */

#include "aether/vb_hints.h"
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
} VBuf;

static void vputn(VBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) { b->ok = false; return; }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void vput(VBuf *b, const char *s) { vputn(b, s, strlen(s)); }

static void vputf(VBuf *b, const char *fmt, ...) {
    char tmp[1600];
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= sizeof(tmp)) { b->ok = false; return; }
    vput(b, tmp);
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

/* [a, b) begins with the word w, as Visual Basic writes it */
static bool kw(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    if ((size_t)(b - a) < wl || strncmp(a, w, wl) != 0) return false;
    return a + wl == b || !wordCh(a[wl]);
}

static bool spanIs(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) == wl && strncmp(a, w, wl) == 0;
}

static bool spanIsCI(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) == wl && strncasecmp(a, w, wl) == 0;
}

/* the end of a text that opens at c: `""` is a quote inside it */
static const char *qEnd(const char *c, const char *b) {
    for (const char *p = c + 1; p < b; p++)
        if (*p == '"') {
            if (p + 1 < b && p[1] == '"') { p++; continue; }
            return p;
        }
    return NULL;
}

/* the bracket that closes the one at open, or NULL */
static const char *closeOf(const char *open, const char *b) {
    int d = 0;
    for (const char *q = open; q < b; q++) {
        if (*q == '"') {
            const char *e = qEnd(q, b);
            if (!e) return NULL;
            q = e;
            continue;
        }
        if (*q == '(' || *q == '{' || *q == '[') d++;
        else if ((*q == ')' || *q == '}' || *q == ']') && --d == 0) return q;
    }
    return NULL;
}

/* the top-level pieces of [a, b) between commas; 0 for an empty span */
static int splitArgs(const char *a, const char *b, const char **pa, const char **pb, int max) {
    const char *x0 = a, *y0 = b;
    trimSp(&x0, &y0);
    if (x0 >= y0) return 0;
    int n = 0, d = 0;
    const char *s = a;
    for (const char *q = a; q <= b; q++) {
        if (q < b && *q == '"') {
            const char *e = qEnd(q, b);
            if (!e) return -1;
            q = e;
            continue;
        }
        if (q < b && (*q == '(' || *q == '{' || *q == '[')) d++;
        else if (q < b && (*q == ')' || *q == '}' || *q == ']')) d--;
        else if (q == b || (*q == ',' && d == 0)) {
            if (n >= max) return -1;
            const char *x = s, *y = q;
            trimSp(&x, &y);
            if (x >= y) return -1;
            pa[n] = x;
            pb[n] = y;
            n++;
            s = q + 1;
        }
    }
    return n;
}

/* s in [a, b), or NULL */
static const char *spanStr(const char *a, const char *b, const char *s) {
    size_t sl = strlen(s);
    for (const char *c = a; c + sl <= b; c++)
        if (strncmp(c, s, sl) == 0) return c;
    return NULL;
}

/* the first top-level whole word w in [a, b), or NULL */
static const char *topWord(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    int d = 0;
    for (const char *q = a; q < b; q++) {
        if (*q == '"') {
            const char *e = qEnd(q, b);
            if (!e) return NULL;
            q = e;
            continue;
        }
        if (*q == '(' || *q == '{' || *q == '[') d++;
        else if (*q == ')' || *q == '}' || *q == ']') d--;
        else if (d == 0 && (size_t)(b - q) >= wl && strncmp(q, w, wl) == 0 && (q == a || !wordCh(q[-1])) &&
                 (q + wl == b || !wordCh(q[wl])))
            return q;
    }
    return NULL;
}

/* any top-level space in [a, b): the text is more than one primary */
static bool compound(const char *a, const char *b) {
    int d = 0;
    for (const char *q = a; q < b; q++) {
        if (*q == '"') {
            const char *e = qEnd(q, b);
            if (!e) return true;
            q = e;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
        else if (d == 0 && *q == ' ') return true;
    }
    return false;
}

/* ---- types ---- */

enum { VK_NONE, VK_INT, VK_REAL, VK_BOOL, VK_TEXT };
enum { VS_SCALAR, VS_LIST, VS_MAP };

typedef struct {
    int k;     /* the value's kind, or the element's or the map value's */
    int shape;
    int kk;    /* a map's key kind */
} VT;

static const char *kindName(int k) {
    switch (k) {
    case VK_INT: return "Int";
    case VK_REAL: return "Real";
    case VK_BOOL: return "Bool";
    case VK_TEXT: return "Text";
    default: return NULL;
    }
}

static bool typeText(VT t, char *out, size_t n) {
    const char *k = kindName(t.k);
    if (!k) return false;
    if (t.shape == VS_LIST) snprintf(out, n, "%s[]", k);
    else if (t.shape == VS_MAP) {
        const char *kk = kindName(t.kk);
        if (!kk) return false;
        snprintf(out, n, "Map[%s, %s]", kk, k);
    } else snprintf(out, n, "%s", k);
    return true;
}

static int vbKindWord(const char *a, const char *b) {
    if (spanIsCI(a, b, "String") || spanIsCI(a, b, "Char")) return VK_TEXT;
    if (spanIsCI(a, b, "Integer") || spanIsCI(a, b, "Long") || spanIsCI(a, b, "Short") ||
        spanIsCI(a, b, "Byte") || spanIsCI(a, b, "Int32") || spanIsCI(a, b, "Int64"))
        return VK_INT;
    if (spanIsCI(a, b, "Double") || spanIsCI(a, b, "Single") || spanIsCI(a, b, "Decimal")) return VK_REAL;
    if (spanIsCI(a, b, "Boolean")) return VK_BOOL;
    return VK_NONE;
}

/* a VB type, `Integer`, `String()`, `List(Of String)`, `Dictionary(Of String,
 * Integer)`, with `New` before it or not; [a, b) is the whole type */
static bool vbType(const char *a, const char *b, VT *t, bool *isNew) {
    trimSp(&a, &b);
    *isNew = false;
    memset(t, 0, sizeof(*t));
    if (pscalStackLow()) return false;
    if (kw(a, b, "New")) {
        *isNew = true;
        a = skipSp(a + 3, b);
        /* `New List(Of String)()`: the call's `()` */
        if (b - a > 2 && b[-1] == ')' && b[-2] == '(') {
            b -= 2;
            trimSp(&a, &b);
        }
    }
    const char *p = a;
    while (p < b && (wordCh(*p) || *p == '.')) p++;
    const char *na = a, *nb = p;
    /* `System.Collections.Generic.List`: the last part */
    for (const char *c = nb; c > na; c--)
        if (c[-1] == '.') { na = c; break; }
    if (p == b) {
        t->k = vbKindWord(na, nb);
        t->shape = VS_SCALAR;
        return t->k != VK_NONE && !*isNew;
    }
    if (*p == '(' && p + 1 == b - 1 && b[-1] == ')') {
        /* `String()` */
        t->k = vbKindWord(na, nb);
        t->shape = VS_LIST;
        return t->k != VK_NONE;
    }
    if (*p != '(' || closeOf(p, b) != b - 1) return false;
    const char *in = skipSp(p + 1, b - 1);
    if (!kw(in, b - 1, "Of")) return false;
    in = skipSp(in + 2, b - 1);
    const char *pa[3], *pb[3];
    int n = splitArgs(in, b - 1, pa, pb, 3);
    if (spanIs(na, nb, "List") && n == 1) {
        bool nw;
        VT e;
        if (!vbType(pa[0], pb[0], &e, &nw) || e.shape != VS_SCALAR) return false;
        t->k = e.k;
        t->shape = VS_LIST;
        return true;
    }
    if ((spanIs(na, nb, "Dictionary") || spanIs(na, nb, "SortedDictionary")) && n == 2) {
        bool nw;
        VT kt, vt;
        if (!vbType(pa[0], pb[0], &kt, &nw) || kt.shape != VS_SCALAR) return false;
        if (!vbType(pa[1], pb[1], &vt, &nw) || vt.shape != VS_SCALAR) return false;
        t->kk = kt.k;
        t->k = vt.k;
        t->shape = VS_MAP;
        return true;
    }
    return false;
}

/* an Aether type: `Int`, `Text[]`, `Map[Text, Int]` */
static bool aethType(const char *a, const char *b, VT *t) {
    trimSp(&a, &b);
    memset(t, 0, sizeof(*t));
    if (pscalStackLow()) return false;
    if (b - a > 2 && b[-1] == ']' && b[-2] == '[') {
        if (!aethType(a, b - 2, t) || t->shape != VS_SCALAR) return false;
        t->shape = VS_LIST;
        return true;
    }
    if (kw(a, b, "Map") && skipSp(a + 3, b) < b && *skipSp(a + 3, b) == '[' && b[-1] == ']') {
        const char *in = skipSp(a + 3, b) + 1;
        const char *pa[2], *pb[2];
        if (splitArgs(in, b - 1, pa, pb, 2) != 2) return false;
        VT kt, vt;
        if (!aethType(pa[0], pb[0], &kt) || !aethType(pa[1], pb[1], &vt)) return false;
        if (kt.shape != VS_SCALAR || vt.shape != VS_SCALAR) return false;
        t->kk = kt.k;
        t->k = vt.k;
        t->shape = VS_MAP;
        return true;
    }
    if (spanIs(a, b, "Int")) t->k = VK_INT;
    else if (spanIs(a, b, "Real")) t->k = VK_REAL;
    else if (spanIs(a, b, "Bool")) t->k = VK_BOOL;
    else if (spanIs(a, b, "Text")) t->k = VK_TEXT;
    else return false;
    return true;
}

/* ---- the program's lines ---- */

enum {
    VL_BLANK, VL_COMMENT, VL_AETH, VL_MODULE, VL_ENDMODULE, VL_IMPORTS, VL_SUB, VL_ENDSUB, VL_DIM,
    VL_FOREACH, VL_FOR, VL_NEXT, VL_WHILE, VL_ENDWHILE, VL_IF, VL_ELSEIF, VL_ELSE, VL_ENDIF, VL_IFONE,
    VL_CONTINUE, VL_EXIT, VL_EXITSUB, VL_RETURN, VL_STMT, VL_OTHER, VL_SELECT, VL_CASE, VL_ENDSELECT
};

typedef struct {
    int kind;
    const char *a, *b;   /* the code, trimmed, its comment cut off */
    const char *ca, *cb; /* a `'` comment's text, or ca NULL */
    int opener, closer;  /* block links */
    int parent;          /* the block opener around the line, 0 at the top */
    bool until;          /* `Do Until` */
    bool main;           /* `Sub Main` */
} VLine;

typedef struct {
    char name[40];
    VT t;
    bool fn;
    int dimLine;    /* its `Dim`, when it has one */
    bool dimBare;   /* `Dim d As Integer`, no first value */
    int tryLine;    /* the line whose `TryParse` sets it */
    bool tryDel;    /* its `Dim` goes: the parse declares it */
} VVar;

#define VMAXV 160

typedef struct {
    const char *src;
    int n;
    VLine *L;
    VVar v[VMAXV];
    int nv;
    /* the statements a line's translation puts before it */
    char pre[600];
    size_t preU;
    /* what the told lines need said, once */
    bool nMap, nList, nTry, nAmp, nJoin, nModule, nFor, nSelect;
    char mapTxt[80], listTxt[60], tryV[40], forTxt[120], tryFn[20];
} VCtx;

static VVar *findV(VCtx *cx, const char *a, const char *b) {
    size_t n = (size_t)(b - a);
    for (int i = 0; i < cx->nv; i++)
        if (strlen(cx->v[i].name) == n && strncasecmp(cx->v[i].name, a, n) == 0) return &cx->v[i];
    return NULL;
}

static VVar *addV(VCtx *cx, const char *a, const char *b) {
    VVar *v = findV(cx, a, b);
    if (v) return v;
    if (cx->nv >= VMAXV || b - a >= 40 || !isIdent(a, b)) return NULL;
    v = &cx->v[cx->nv++];
    memset(v, 0, sizeof(*v));
    snprintf(v->name, sizeof(v->name), "%.*s", (int)(b - a), a);
    return v;
}

static const char *const kVbStarts[] = {
    "Module", "End", "Imports", "Option", "Sub", "Function", "Dim", "Const", "For", "Next", "While",
    "Do", "Loop", "If", "ElseIf", "Else", "Continue", "Exit", "Return", "Console", "Public", "Private",
    "Shared", "Friend", "Call", "Select", "Case"
};

static bool vbStart(const char *a, const char *b) {
    for (size_t i = 0; i < sizeof(kVbStarts) / sizeof(kVbStarts[0]); i++)
        if (kw(a, b, kVbStarts[i])) return true;
    return false;
}

/* An Aether line: a `//` comment, or code that ends as Aether's does. */
static bool aethLine(const char *a, const char *b) {
    if (a >= b) return false;
    if (a + 1 < b && a[0] == '/' && a[1] == '/') return true;
    if (vbStart(a, b)) return false;
    char last = b[-1];
    if (last == ';' || last == '{' || last == '}' || *a == '}') return true;
    if (kw(a, b, "let") || kw(a, b, "fn") || kw(a, b, "fx") || kw(a, b, "loop") || kw(a, b, "if")) return true;
    return false;
}

/* the start of a `'` comment outside the texts of [a, b), or b */
static const char *commentAt(const char *a, const char *b) {
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            const char *e = qEnd(c, b);
            if (!e) return b;
            c = e;
            continue;
        }
        if (*c == '\'') return c;
    }
    return b;
}

static void classify(VCtx *cx, int l) {
    VLine *L = &cx->L[l];
    memset(L, 0, sizeof(*L));
    const char *ls = lineAt(cx->src, l);
    if (!ls) { L->kind = VL_BLANK; return; }
    const char *a = ls, *b = lineEnd(ls);
    trimSp(&a, &b);
    if (a >= b) { L->kind = VL_BLANK; return; }
    if (*a == '\'' || kw(a, b, "REM")) {
        const char *t = *a == '\'' ? a + 1 : a + 3;
        while (t < b && *t == '\'') t++;
        L->kind = VL_COMMENT;
        L->ca = skipSp(t, b);
        L->cb = b;
        L->a = a;
        L->b = b;
        return;
    }
    if (aethLine(a, b)) {
        L->kind = VL_AETH;
        L->a = a;
        L->b = b;
        return;
    }
    const char *cut = commentAt(a, b);
    if (cut < b) {
        const char *t = cut + 1;
        while (t < b && *t == '\'') t++;
        L->ca = skipSp(t, b);
        L->cb = b;
    }
    trimSp(&a, &cut);
    /* a `;` a model put at a line that is still Visual Basic */
    while (cut > a && (cut[-1] == ';' || cut[-1] == ' ')) cut--;
    L->a = a;
    L->b = b = cut;
    if (a >= b) { L->kind = L->ca ? VL_COMMENT : VL_BLANK; return; }
    while (kw(a, b, "Public") || kw(a, b, "Private") || kw(a, b, "Shared") || kw(a, b, "Friend")) {
        while (a < b && wordCh(*a)) a++;
        a = skipSp(a, b);
    }
    L->a = a;
    if (kw(a, b, "Module")) { L->kind = VL_MODULE; return; }
    if (kw(a, b, "Imports") || kw(a, b, "Option")) { L->kind = VL_IMPORTS; return; }
    if (kw(a, b, "End")) {
        const char *r = skipSp(a + 3, b);
        if (kw(r, b, "Module")) L->kind = VL_ENDMODULE;
        else if (kw(r, b, "Sub") || kw(r, b, "Function")) L->kind = VL_ENDSUB;
        else if (kw(r, b, "If")) L->kind = VL_ENDIF;
        else if (kw(r, b, "While")) L->kind = VL_ENDWHILE;
        else if (kw(r, b, "Select")) L->kind = VL_ENDSELECT;
        else L->kind = VL_OTHER;
        return;
    }
    if (kw(a, b, "Select") && kw(skipSp(a + 6, b), b, "Case")) { L->kind = VL_SELECT; return; }
    if (kw(a, b, "Case")) { L->kind = VL_CASE; return; }
    if (kw(a, b, "Sub") || kw(a, b, "Function")) {
        L->kind = VL_SUB;
        const char *r = skipSp(a + (kw(a, b, "Sub") ? 3 : 8), b);
        L->main = kw(r, b, "Main");
        return;
    }
    if (kw(a, b, "Dim") || kw(a, b, "Const")) { L->kind = VL_DIM; return; }
    if (kw(a, b, "For")) {
        L->kind = kw(skipSp(a + 3, b), b, "Each") ? VL_FOREACH : VL_FOR;
        return;
    }
    if (kw(a, b, "Next")) { L->kind = VL_NEXT; return; }
    if (kw(a, b, "While")) { L->kind = VL_WHILE; return; }
    if (kw(a, b, "Do")) {
        const char *r = skipSp(a + 2, b);
        if (kw(r, b, "While")) L->kind = VL_WHILE;
        else if (kw(r, b, "Until")) { L->kind = VL_WHILE; L->until = true; }
        else L->kind = VL_OTHER;
        return;
    }
    if (kw(a, b, "Loop")) {
        L->kind = skipSp(a + 4, b) == b ? VL_ENDWHILE : VL_OTHER;
        return;
    }
    if (kw(a, b, "If")) {
        const char *th = topWord(a, b, "Then");
        if (!th) { L->kind = VL_OTHER; return; }
        L->kind = skipSp(th + 4, b) == b ? VL_IF : VL_IFONE;
        return;
    }
    if (kw(a, b, "ElseIf")) { L->kind = VL_ELSEIF; return; }
    if (kw(a, b, "Else")) {
        const char *r = skipSp(a + 4, b);
        if (r == b) L->kind = VL_ELSE;
        else if (kw(r, b, "If")) L->kind = VL_ELSEIF;
        else L->kind = VL_OTHER;
        return;
    }
    if (kw(a, b, "Continue")) { L->kind = VL_CONTINUE; return; }
    if (kw(a, b, "Exit")) {
        const char *r = skipSp(a + 4, b);
        if (kw(r, b, "Sub") || kw(r, b, "Function")) L->kind = VL_EXITSUB;
        else if (kw(r, b, "For") || kw(r, b, "While") || kw(r, b, "Do")) L->kind = VL_EXIT;
        else L->kind = VL_OTHER;
        return;
    }
    if (kw(a, b, "Return")) { L->kind = VL_RETURN; return; }
    L->kind = VL_STMT;
}

/* a lone `&` beside a text literal in [a, b), outside the texts */
static bool ampText(const char *a, const char *b) {
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            const char *e = qEnd(c, b);
            if (!e) return false;
            c = e;
            continue;
        }
        if (*c != '&' || (c + 1 < b && c[1] == '&') || (c > a && c[-1] == '&')) continue;
        const char *l = c;
        while (l > a && l[-1] == ' ') l--;
        const char *r = c + 1;
        while (r < b && *r == ' ') r++;
        if ((l > a && l[-1] == '"') || (r < b && *r == '"')) return true;
    }
    return false;
}

bool aetherLooksLikeVb(const char *src) {
    if (!src) return false;
    bool forLoop = false, next = false;
    for (const char *ls = src; ls && *ls;) {
        const char *le = lineEnd(ls), *a = ls, *b = le;
        trimSp(&a, &b);
        if (a < b) {
            if (kw(a, b, "Dim") && topWord(a, b, "As")) return true;
            if (kw(a, b, "End") && (kw(skipSp(a + 3, b), b, "Sub") || kw(skipSp(a + 3, b), b, "Module") ||
                                    kw(skipSp(a + 3, b), b, "Function") || kw(skipSp(a + 3, b), b, "If")))
                return true;
            if (kw(a, b, "Sub") && kw(skipSp(a + 3, b), b, "Main")) return true;
            if (kw(a, b, "Module")) return true;
            if (kw(a, b, "Continue") && kw(skipSp(a + 8, b), b, "For")) return true;
            /* C#'s ends with `;` (csharp_interp_writeline_fail) */
            if (kw(a, b, "Console") && a + 8 < b && a[7] == '.' && kw(a + 8, b, "WriteLine") && b[-1] != ';')
                return true;
            if (topWord(a, b, "OrElse") || topWord(a, b, "AndAlso")) return true;
            /* Visual Basic left on lines Aether's in form: `Integer.TryParse`,
             * `for k As String In` */
            if (spanStr(a, b, "Integer.TryParse(")) return true;
            if ((kw(a, b, "for") || kw(a, b, "loop")) && (topWord(a, b, "In") || topWord(a, b, "in")) &&
                (topWord(a, b, "As") || topWord(a, b, "To")))
                return true;
            /* `bands & ", "`: `&` joining a text */
            if (ampText(a, b)) return true;
            if (kw(a, b, "For") && (kw(skipSp(a + 3, b), b, "Each") || topWord(a, b, "To"))) forLoop = true;
            if (kw(a, b, "Next") && (skipSp(a + 4, b) == b || isIdent(skipSp(a + 4, b), b))) next = true;
            if (kw(a, b, "If") && topWord(a, b, "Then")) next = next || forLoop;
        }
        ls = *le ? le + 1 : NULL;
    }
    return forLoop && next;
}

/* ---- the plan ---- */

static void blocks(VCtx *cx) {
    int stack[256], sp = 0;
    for (int l = 1; l <= cx->n; l++) {
        VLine *L = &cx->L[l];
        L->parent = sp ? stack[sp - 1] : 0;
        switch (L->kind) {
        case VL_MODULE: case VL_SUB: case VL_FOREACH: case VL_FOR: case VL_WHILE: case VL_IF: case VL_SELECT:
            if (sp < 256) stack[sp++] = l;
            break;
        case VL_ELSE: case VL_ELSEIF: case VL_CASE:
            if (sp) {
                L->opener = stack[sp - 1];
                L->parent = cx->L[L->opener].parent;
            }
            break;
        case VL_ENDMODULE: case VL_ENDSUB: case VL_NEXT: case VL_ENDWHILE: case VL_ENDIF: case VL_ENDSELECT:
            if (sp) {
                int op = stack[--sp];
                L->opener = op;
                cx->L[op].closer = l;
                L->parent = cx->L[op].parent;
            }
            break;
        case VL_AETH: {
            /* `if c Then`, Visual Basic's head on an Aether line, opens one too */
            bool closes = *L->a == '}',
                 opens = L->b[-1] == '{' || (L->b - L->a > 5 && spanIs(L->b - 4, L->b, "Then") && L->b[-5] == ' ');
            if (closes && sp) {
                int op = stack[--sp];
                L->opener = op;
                if (!cx->L[op].closer) cx->L[op].closer = l;
                L->parent = cx->L[op].parent;
            }
            if (opens && sp < 256) stack[sp++] = l;
            break;
        }
        default: break;
        }
    }
}

/* ---- expressions ---- */

typedef enum { XL_FAIL, XL_OK, XL_DELETE } XlRes;

static bool xlExpr(VCtx *cx, const char *a, const char *b, VBuf *o, VT *t);

/* a VB text as Aether writes it: `""` is `\"`, `\` is `\\` */
static bool xlText(VBuf *o, const char *c, const char *e) {
    vput(o, "\"");
    for (const char *p = c + 1; p < e; p++) {
        if (*p == '"' && p + 1 < e && p[1] == '"') { vput(o, "\\\""); p++; continue; }
        if (*p == '\\') { vput(o, "\\\\"); continue; }
        vputn(o, p, 1);
    }
    vput(o, "\"");
    return o->ok;
}

/* `F2`, `N2`, `0.00`, `#0.00`, `#,##0.00`: the digits after the point */
static int fmtDigits(const char *a, const char *b) {
    if (a < b && (*a == 'F' || *a == 'f' || *a == 'N' || *a == 'n') && b - a == 2 && isdigit((unsigned char)a[1]))
        return a[1] - '0';
    const char *dot = NULL;
    for (const char *c = a; c < b; c++) {
        if (*c == '.') { if (dot) return -1; dot = c; continue; }
        if (*c != '0' && *c != '#' && *c != ',') return -1;
    }
    if (!dot) return a < b ? 0 : -1;
    int n = 0;
    for (const char *c = dot + 1; c < b; c++) n++;
    return n;
}

/* a piece of output: its Aether text and kind */
typedef struct {
    char s[400];
    int k;
    bool lit;
} Piece;

#define VMAXP 24

static bool piece(VCtx *cx, Piece *pc, const char *a, const char *b) {
    VBuf o = { pc->s, sizeof(pc->s), 0, true };
    VT t;
    if (!xlExpr(cx, a, b, &o, &t) || !o.ok) return false;
    pc->k = t.shape == VS_SCALAR ? t.k : VK_NONE;
    pc->lit = false;
    return true;
}

static bool litPiece(Piece *pc, const char *a, const char *b) {
    VBuf o = { pc->s, sizeof(pc->s), 0, true };
    vput(&o, "\"");
    for (const char *p = a; p < b; p++) {
        if (*p == '"' && p + 1 < b && p[1] == '"') { vput(&o, "\\\""); p++; continue; }
        if (*p == '\\') { vput(&o, "\\\\"); continue; }
        vputn(&o, p, 1);
    }
    vput(&o, "\"");
    pc->k = VK_TEXT;
    pc->lit = true;
    return o.ok;
}

/* `{x}` or `{x:F2}` in an interpolated text, or `{0}` in a format: a piece */
static bool holePiece(VCtx *cx, Piece *pc, const char *a, const char *b) {
    const char *colon = NULL;
    int d = 0;
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            const char *e = qEnd(c, b);
            if (!e) return false;
            c = e;
            continue;
        }
        if (*c == '(') d++;
        else if (*c == ')') d--;
        else if (*c == ',' && d == 0) return false; /* an alignment */
        else if (*c == ':' && d == 0) { colon = c; break; }
    }
    if (!colon) return piece(cx, pc, a, b);
    int dg = fmtDigits(colon + 1, b);
    if (dg < 0) return false;
    Piece in;
    if (!piece(cx, &in, a, colon)) return false;
    if (in.k == VK_INT && dg == 0) { *pc = in; return true; }
    if (in.k != VK_REAL && in.k != VK_INT) return false;
    if (in.k == VK_INT) snprintf(pc->s, sizeof(pc->s), "format_float(real(%s), %d)", in.s, dg);
    else snprintf(pc->s, sizeof(pc->s), "format_float(%s, %d)", in.s, dg);
    pc->k = VK_TEXT;
    pc->lit = false;
    return true;
}

/* `$"{k}: {n} loans"`, [a, b) from the `$` to the closing quote */
static int interpPieces(VCtx *cx, const char *a, const char *b, Piece *ps, int max) {
    int n = 0;
    const char *s = a + 2, *e = b - 1;
    const char *lit = s;
    for (const char *c = s; c < e; c++) {
        if (*c == '{' && c + 1 < e && c[1] == '{') return -1;
        if (*c == '{') {
            const char *z = c + 1;
            while (z < e && *z != '}') z++;
            if (z >= e) return -1;
            if (c > lit) {
                if (n >= max || !litPiece(&ps[n], lit, c)) return -1;
                n++;
            }
            const char *x = c + 1, *y = z;
            trimSp(&x, &y);
            if (n >= max || !holePiece(cx, &ps[n], x, y)) return -1;
            n++;
            c = z;
            lit = z + 1;
        }
    }
    if (e > lit) {
        if (n >= max || !litPiece(&ps[n], lit, e)) return -1;
        n++;
    }
    return n;
}

/* `"{0}: {1:F2}", a, b`: the format's pieces */
static int formatPieces(VCtx *cx, const char *fa, const char *fb, const char **pa, const char **pb, int na,
                        Piece *ps, int max) {
    int n = 0;
    const char *s = fa + 1, *e = fb - 1;
    const char *lit = s;
    for (const char *c = s; c < e; c++) {
        if (*c != '{') continue;
        const char *z = c + 1;
        if (z >= e || !isdigit((unsigned char)*z)) return -1;
        long idx = hintNumber(&z, e);
        const char *fmt = NULL, *fe = NULL;
        if (z < e && *z == ':') {
            fmt = z + 1;
            while (z < e && *z != '}') z++;
            fe = z;
        }
        if (z >= e || *z != '}' || idx >= na) return -1;
        if (c > lit) {
            if (n >= max || !litPiece(&ps[n], lit, c)) return -1;
            n++;
        }
        if (n >= max) return -1;
        if (fmt) {
            char hole[400];
            int hl = snprintf(hole, sizeof(hole), "%.*s:%.*s", (int)(pb[idx] - pa[idx]), pa[idx], (int)(fe - fmt), fmt);
            if (hl < 0 || (size_t)hl >= sizeof(hole)) return -1;
            /* the hole's text is ours, not the source's: hold it while it is read */
            if (!holePiece(cx, &ps[n], hole, hole + hl)) return -1;
        } else if (!piece(cx, &ps[n], pa[idx], pb[idx])) return -1;
        n++;
        c = z;
        lit = z + 1;
    }
    if (e > lit) {
        if (n >= max || !litPiece(&ps[n], lit, e)) return -1;
        n++;
    }
    return n;
}

/* pieces joined into one text: numbers turned into text */
static bool joinPieces(VBuf *o, Piece *ps, int n, VT *t) {
    for (int i = 0; i < n; i++) {
        if (i) vput(o, " + ");
        switch (ps[i].k) {
        case VK_TEXT: vput(o, ps[i].s); break;
        case VK_INT: vputf(o, "int_to_text(%s)", ps[i].s); break;
        case VK_REAL: vputf(o, "real_to_text(%s)", ps[i].s); break;
        default: return false;
        }
    }
    t->k = VK_TEXT;
    t->shape = VS_SCALAR;
    return o->ok;
}

static bool pushPre(VCtx *cx, const char *s) {
    size_t l = strlen(s);
    if (cx->preU + l + 1 >= sizeof(cx->pre)) return false;
    memcpy(cx->pre + cx->preU, s, l + 1);
    cx->preU += l;
    return true;
}

/* `Function(x) x`: the lambda that orders by the item itself */
static bool identityLambda(const char *a, const char *b) {
    trimSp(&a, &b);
    if (!kw(a, b, "Function")) return false;
    const char *p = skipSp(a + 8, b);
    if (p >= b || *p != '(') return false;
    const char *q = closeOf(p, b);
    if (!q) return false;
    const char *x = p + 1, *y = q;
    trimSp(&x, &y);
    const char *r = q + 1, *s = b;
    trimSp(&r, &s);
    return isIdent(x, y) && y - x == s - r && strncmp(x, r, (size_t)(y - x)) == 0;
}

/* the member `.Name(args)` after an object whose Aether text is obj */
static bool xlMember(VCtx *cx, VBuf *o, const char *obj, VT *t, const char *ma, const char *mb, const char *aa,
                     const char *ab, bool call) {
    const char *pa[4], *pb[4];
    int n = call ? splitArgs(aa, ab, pa, pb, 4) : 0;
    if (n < 0) return false;
    char x[400];
    VBuf xb = { x, sizeof(x), 0, true };
    VT xt;
    if ((spanIs(ma, mb, "Length") || spanIs(ma, mb, "Count")) && n == 0) {
        vputf(o, "length(%s)", obj);
        t->k = VK_INT;
        t->shape = VS_SCALAR;
        return true;
    }
    if ((spanIs(ma, mb, "ContainsKey") || spanIs(ma, mb, "Contains")) && n == 1) {
        if (!xlExpr(cx, pa[0], pb[0], &xb, &xt) || !xb.ok) return false;
        vputf(o, "%s(%s, %s)", spanIs(ma, mb, "ContainsKey") || t->shape == VS_MAP ? "has" : "contains", obj, x);
        t->k = VK_BOOL;
        t->shape = VS_SCALAR;
        return true;
    }
    if (spanIs(ma, mb, "Split") && n >= 1 && n <= 2 && t->shape == VS_SCALAR && t->k == VK_TEXT) {
        const char *s = pa[0], *e = pb[0];
        if (*s != '"' || !(e[-1] == '"' || ((e[-1] == 'c' || e[-1] == 'C') && e - 2 > s && e[-2] == '"')))
            return false;
        if (e[-1] != '"') e--;
        vputf(o, "split(%s, ", obj);
        xlText(o, s, e - 1);
        vput(o, ")");
        t->k = VK_TEXT;
        t->shape = VS_LIST;
        return true;
    }
    static const struct { const char *vb, *ae; int args, k; } same[] = {
        { "Trim", "trim", 0, VK_TEXT }, { "ToUpper", "upper", 0, VK_TEXT }, { "ToLower", "lower", 0, VK_TEXT },
        { "StartsWith", "starts_with", 1, VK_BOOL }, { "EndsWith", "ends_with", 1, VK_BOOL },
        { "IndexOf", "index_of", 1, VK_INT },
    };
    for (size_t i = 0; i < sizeof(same) / sizeof(same[0]); i++) {
        if (!spanIs(ma, mb, same[i].vb) || n != same[i].args) continue;
        if (n) {
            if (!xlExpr(cx, pa[0], pb[0], &xb, &xt) || !xb.ok) return false;
            vputf(o, "%s(%s, %s)", same[i].ae, obj, x);
        } else vputf(o, "%s(%s)", same[i].ae, obj);
        t->k = same[i].k;
        t->shape = VS_SCALAR;
        return true;
    }
    if (spanIs(ma, mb, "Substring") && (n == 1 || n == 2)) {
        if (!xlExpr(cx, pa[0], pb[0], &xb, &xt) || !xb.ok) return false;
        if (n == 1) vputf(o, "%s[%s..]", obj, x);
        else {
            char y[300];
            VBuf yb = { y, sizeof(y), 0, true };
            if (!xlExpr(cx, pa[1], pb[1], &yb, &xt) || !yb.ok) return false;
            if (strcmp(x, "0") == 0) vputf(o, "%s[0..%s]", obj, y);
            else vputf(o, "%s[%s..%s + %s]", obj, x, x, y);
        }
        t->k = VK_TEXT;
        t->shape = VS_SCALAR;
        return true;
    }
    if ((spanIs(ma, mb, "Keys") || spanIs(ma, mb, "Values")) && n == 0 && t->shape == VS_MAP) {
        bool k = spanIs(ma, mb, "Keys");
        vputf(o, "%s(%s)", k ? "keys" : "values", obj);
        t->k = k ? t->kk : t->k;
        t->shape = VS_LIST;
        return true;
    }
    if ((spanIs(ma, mb, "OrderBy") || spanIs(ma, mb, "OrderByDescending")) && n == 1 && t->shape == VS_LIST &&
        identityLambda(pa[0], pb[0])) {
        vputf(o, spanIs(ma, mb, "OrderBy") ? "sorted(%s)" : "reversed(sorted(%s))", obj);
        return true;
    }
    if ((spanIs(ma, mb, "ToList") || spanIs(ma, mb, "ToArray")) && n == 0 && t->shape == VS_LIST) {
        vput(o, obj);
        return true;
    }
    if (spanIs(ma, mb, "ToString") && t->shape == VS_SCALAR) {
        if (n == 0) {
            if (t->k == VK_TEXT) vput(o, obj);
            else if (t->k == VK_INT) vputf(o, "int_to_text(%s)", obj);
            else if (t->k == VK_REAL) vputf(o, "real_to_text(%s)", obj);
            else return false;
        } else {
            if (n != 1 || *pa[0] != '"') return false;
            int dg = fmtDigits(pa[0] + 1, pb[0] - 1);
            if (dg < 0 || (t->k != VK_REAL && t->k != VK_INT)) return false;
            if (t->k == VK_INT && dg == 0) vputf(o, "int_to_text(%s)", obj);
            else if (t->k == VK_INT) vputf(o, "format_float(real(%s), %d)", obj, dg);
            else vputf(o, "format_float(%s, %d)", obj, dg);
        }
        t->k = VK_TEXT;
        t->shape = VS_SCALAR;
        return true;
    }
    return false;
}

/* one primary from a: a text, a number, a parenthesis, a name and what
 * follows it; *end is where it stops */
static bool xlPrimary(VCtx *cx, const char *a, const char *b, VBuf *o, VT *t, const char **end) {
    memset(t, 0, sizeof(*t));
    a = skipSp(a, b);
    if (a >= b) return false;
    if (*a == '"') {
        const char *e = qEnd(a, b);
        if (!e) return false;
        xlText(o, a, e);
        *end = e + 1;
        if (*end < b && (**end == 'c' || **end == 'C') && !(*end + 1 < b && wordCh((*end)[1]))) (*end)++;
        t->k = VK_TEXT;
        return true;
    }
    if (*a == '$' && a + 1 < b && a[1] == '"') {
        const char *e = qEnd(a + 1, b);
        if (!e) return false;
        Piece ps[VMAXP];
        int n = interpPieces(cx, a, e + 1, ps, VMAXP);
        if (n <= 0) return false;
        *end = e + 1;
        return joinPieces(o, ps, n, t);
    }
    if (isdigit((unsigned char)*a)) {
        const char *p = a;
        bool real = false;
        while (p < b && (isdigit((unsigned char)*p) || *p == '.')) {
            if (*p == '.') real = true;
            p++;
        }
        vputn(o, a, (size_t)(p - a));
        if (p < b && (*p == 'D' || *p == 'R' || *p == 'F' || *p == '!' || *p == '#' || *p == '@')) {
            if (!real) vput(o, ".0");
            real = true;
            p++;
        }
        if (p < b && wordCh(*p)) return false;
        t->k = real ? VK_REAL : VK_INT;
        *end = p;
        return true;
    }
    if (*a == '(') {
        const char *q = closeOf(a, b);
        if (!q) return false;
        vput(o, "(");
        if (!xlExpr(cx, a + 1, q, o, t)) return false;
        vput(o, ")");
        *end = q + 1;
        return true;
    }
    if (!wordCh(*a) || isdigit((unsigned char)*a)) return false;
    const char *p = a;
    while (p < b && wordCh(*p)) p++;
    const char *na = a, *nb = p;
    char obj[600];
    VBuf ob = { obj, sizeof(obj), 0, true };
    /* the name's own call or index */
    const char *ca = NULL, *cb = NULL;
    if (p < b && *p == '(') {
        const char *q = closeOf(p, b);
        if (!q) return false;
        ca = p + 1;
        cb = q;
        p = q + 1;
    }
    if (spanIs(na, nb, "True") || spanIs(na, nb, "False")) {
        if (ca) return false;
        vput(&ob, spanIs(na, nb, "True") ? "true" : "false");
        t->k = VK_BOOL;
    } else if (spanIs(na, nb, "Not") || spanIs(na, nb, "Nothing") || spanIs(na, nb, "New") ||
               spanIs(na, nb, "AndAlso") || spanIs(na, nb, "OrElse") || spanIs(na, nb, "Mod")) {
        return false;
    } else if ((spanIs(na, nb, "Integer") || spanIs(na, nb, "Int32") || spanIs(na, nb, "Long") ||
                spanIs(na, nb, "Double") || spanIs(na, nb, "Decimal") || spanIs(na, nb, "Single")) &&
               !ca && p < b && *p == '.' && kw(p + 1, b, "TryParse")) {
        /* `Integer.TryParse(t, d)`: the parse declares `d` and `dOk` */
        bool isInt = spanIs(na, nb, "Integer") || spanIs(na, nb, "Int32") || spanIs(na, nb, "Long");
        const char *q = p + 1 + 8;
        if (q >= b || *q != '(') return false;
        const char *qe = closeOf(q, b);
        if (!qe) return false;
        const char *pa[3], *pb[3];
        if (splitArgs(q + 1, qe, pa, pb, 3) != 2 || !isIdent(pa[1], pb[1])) return false;
        VVar *v = findV(cx, pa[1], pb[1]);
        /* a name with no `Dim` left: the parse declares it */
        char vn[40];
        snprintf(vn, sizeof(vn), "%.*s", (int)(pb[1] - pa[1]), pa[1]);
        bool declare = !v || v->tryDel || (!v->dimLine && !v->fn && v->t.k == VK_NONE);
        if (v && v->fn) return false;
        char arg[300];
        VBuf ab = { arg, sizeof(arg), 0, true };
        VT at;
        if (!xlExpr(cx, pa[0], pb[0], &ab, &at) || !ab.ok) return false;
        char pre[500];
        if (declare)
            snprintf(pre, sizeof(pre), "let (%s, %sOk) = %s(%s); ", vn, vn, isInt ? "try_parse_int" : "try_parse_real",
                     arg);
        else
            /* its `Dim` stays: the parse sets it */
            snprintf(pre, sizeof(pre), "let (%sValue, %sOk) = %s(%s); %s = %sValue; ", vn, vn,
                     isInt ? "try_parse_int" : "try_parse_real", arg, vn, vn);
        if (!pushPre(cx, pre)) return false;
        vputf(&ob, "%sOk", vn);
        t->k = VK_BOOL;
        p = qe + 1;
        if (!cx->nTry) {
            cx->nTry = true;
            snprintf(cx->tryV, sizeof(cx->tryV), "%s", vn);
            snprintf(cx->tryFn, sizeof(cx->tryFn), "%s", isInt ? "try_parse_int" : "try_parse_real");
        }
    } else if ((spanIs(na, nb, "Math") || spanIs(na, nb, "String")) && !ca && p < b && *p == '.') {
        const char *ma = p + 1, *mb = ma;
        while (mb < b && wordCh(*mb)) mb++;
        if (mb >= b || *mb != '(') return false;
        const char *qe = closeOf(mb, b);
        if (!qe) return false;
        const char *pa[8], *pb[8];
        int n = splitArgs(mb + 1, qe, pa, pb, 8);
        if (n < 1) return false;
        Piece x, y;
        if (spanIs(na, nb, "Math") && (spanIs(ma, mb, "Max") || spanIs(ma, mb, "Min")) && n == 2) {
            if (!piece(cx, &x, pa[0], pb[0]) || !piece(cx, &y, pa[1], pb[1])) return false;
            vputf(&ob, "%s(%s, %s)", spanIs(ma, mb, "Max") ? "max" : "min", x.s, y.s);
            t->k = x.k == VK_REAL || y.k == VK_REAL ? VK_REAL : x.k;
        } else if (spanIs(na, nb, "String") && spanIs(ma, mb, "Join") && n == 2) {
            VT lt;
            char lx[400];
            VBuf lb = { lx, sizeof(lx), 0, true };
            if (!piece(cx, &x, pa[0], pb[0]) || !xlExpr(cx, pa[1], pb[1], &lb, &lt) || !lb.ok) return false;
            if (lt.shape != VS_LIST) return false;
            vputf(&ob, "join(%s, %s)", lx, x.s);
            t->k = VK_TEXT;
        } else if (spanIs(na, nb, "String") && spanIs(ma, mb, "IsNullOrEmpty") && n == 1) {
            if (!piece(cx, &x, pa[0], pb[0])) return false;
            vputf(&ob, "(%s == \"\")", x.s);
            t->k = VK_BOOL;
        } else if (spanIs(na, nb, "String") && spanIs(ma, mb, "Format") && n >= 1 && *pa[0] == '"') {
            Piece ps[VMAXP];
            int np = formatPieces(cx, pa[0], pb[0], pa + 1, pb + 1, n - 1, ps, VMAXP);
            if (np <= 0 || !joinPieces(&ob, ps, np, t)) return false;
        } else return false;
        p = qe + 1;
    } else if ((spanIs(na, nb, "FormatNumber") || spanIs(na, nb, "Format")) && ca) {
        const char *pa[3], *pb[3];
        int n = splitArgs(ca, cb, pa, pb, 3);
        Piece x;
        if (n < 1 || n > 2 || !piece(cx, &x, pa[0], pb[0])) return false;
        int dg = 2;
        if (n == 2) {
            if (spanIs(na, nb, "Format") && *pa[1] == '"') dg = fmtDigits(pa[1] + 1, pb[1] - 1);
            else if (pb[1] - pa[1] == 1 && isdigit((unsigned char)*pa[1])) dg = *pa[1] - '0';
            else return false;
        } else if (spanIs(na, nb, "Format")) return false;
        if (dg < 0 || (x.k != VK_REAL && x.k != VK_INT)) return false;
        if (x.k == VK_INT) vputf(&ob, "format_float(real(%s), %d)", x.s, dg);
        else vputf(&ob, "format_float(%s, %d)", x.s, dg);
        t->k = VK_TEXT;
    } else if ((spanIs(na, nb, "Len") || spanIs(na, nb, "UCase") || spanIs(na, nb, "LCase") ||
                spanIs(na, nb, "Trim") || spanIs(na, nb, "CDbl") || spanIs(na, nb, "CStr")) && ca) {
        Piece x;
        const char *pa[2], *pb[2];
        if (splitArgs(ca, cb, pa, pb, 2) != 1 || !piece(cx, &x, pa[0], pb[0])) return false;
        if (spanIs(na, nb, "Len")) { vputf(&ob, "length(%s)", x.s); t->k = VK_INT; }
        else if (spanIs(na, nb, "UCase")) { vputf(&ob, "upper(%s)", x.s); t->k = VK_TEXT; }
        else if (spanIs(na, nb, "LCase")) { vputf(&ob, "lower(%s)", x.s); t->k = VK_TEXT; }
        else if (spanIs(na, nb, "Trim")) { vputf(&ob, "trim(%s)", x.s); t->k = VK_TEXT; }
        else if (spanIs(na, nb, "CDbl")) {
            if (x.k == VK_REAL) vput(&ob, x.s);
            else if (x.k == VK_INT) vputf(&ob, "real(%s)", x.s);
            else return false;
            t->k = VK_REAL;
        } else {
            Piece ps[1] = { x };
            if (!joinPieces(&ob, ps, 1, t)) return false;
        }
    } else {
        VVar *v = findV(cx, na, nb);
        if (!v) {
            /* a name the program never declares: as it is, with no call */
            if (ca) return false;
            vputn(&ob, na, (size_t)(nb - na));
        } else if (v->fn) {
            if (!ca) return false;
            const char *pa[8], *pb[8];
            int n = splitArgs(ca, cb, pa, pb, 8);
            if (n < 0) return false;
            vputf(&ob, "%s(", v->name);
            for (int i = 0; i < n; i++) {
                Piece x;
                if (!piece(cx, &x, pa[i], pb[i])) return false;
                vputf(&ob, "%s%s", i ? ", " : "", x.s);
            }
            vput(&ob, ")");
            *t = v->t;
        } else {
            vput(&ob, v->name);
            *t = v->t;
            if (ca) {
                /* `xs(i)`, `m(k)`: an index */
                const char *pa[2], *pb[2];
                Piece x;
                if (t->shape == VS_SCALAR || splitArgs(ca, cb, pa, pb, 2) != 1 || !piece(cx, &x, pa[0], pb[0]))
                    return false;
                vputf(&ob, "[%s]", x.s);
                t->shape = VS_SCALAR;
            }
        }
    }
    if (!ob.ok) return false;
    /* `.Member(args)`, and an index after a list */
    while (p < b && (*p == '.' || *p == '(')) {
        if (*p == '(') {
            const char *q = closeOf(p, b);
            const char *pa[2], *pb[2];
            Piece x;
            if (!q || t->shape != VS_LIST || splitArgs(p + 1, q, pa, pb, 2) != 1 || !piece(cx, &x, pa[0], pb[0]))
                return false;
            char tmp[600];
            snprintf(tmp, sizeof(tmp), "%s[%s]", obj, x.s);
            ob.u = 0;
            vput(&ob, tmp);
            t->shape = VS_SCALAR;
            p = q + 1;
            continue;
        }
        const char *ma = p + 1, *mb = ma;
        while (mb < b && wordCh(*mb)) mb++;
        if (mb == ma) return false;
        const char *aa = NULL, *ab = NULL;
        const char *next = mb;
        bool call = false;
        if (mb < b && *mb == '(') {
            const char *q = closeOf(mb, b);
            if (!q) return false;
            aa = mb + 1;
            ab = q;
            next = q + 1;
            call = true;
        }
        char tmp[600];
        snprintf(tmp, sizeof(tmp), "%s", obj);
        ob.u = 0;
        obj[0] = '\0';
        if (!xlMember(cx, &ob, tmp, t, ma, mb, aa, ab, call) || !ob.ok) return false;
        p = next;
    }
    vput(o, obj);
    *end = p;
    return o->ok;
}

/* operands joined by `+ - * /` and `Mod` */
static bool xlArith(VCtx *cx, const char *a, const char *b, VBuf *o, VT *t) {
    memset(t, 0, sizeof(*t));
    bool any = false, real = false, text = false, all = true, slash = false;
    VT last = { 0, 0, 0 };
    int ops = 0;
    const char *p = skipSp(a, b);
    while (p < b) {
        if (*p == '-' && !any) { vput(o, "-"); p = skipSp(p + 1, b); continue; }
        VT pt;
        const char *e;
        if (!xlPrimary(cx, p, b, o, &pt, &e)) return false;
        any = true;
        last = pt;
        if (pt.shape != VS_SCALAR) all = false;
        if (pt.k == VK_REAL) real = true;
        else if (pt.k == VK_TEXT) text = true;
        else if (pt.k != VK_INT) all = false;
        p = skipSp(e, b);
        if (p >= b) break;
        const char *op = NULL;
        size_t ol = 1;
        if (*p == '+' || *p == '-' || *p == '*') op = p;
        else if (*p == '/') { op = p; slash = true; }
        else if (kw(p, b, "Mod")) { op = "%"; ol = 3; }
        else return false;
        vputf(o, " %c ", *op == 'M' ? '%' : *op);
        ops++;
        p = skipSp(p + ol, b);
        if (p >= b) return false;
        any = true;
    }
    if (!any) return false;
    if (ops == 0) { *t = last; return o->ok; }
    t->shape = VS_SCALAR;
    if (!all) t->k = VK_NONE;
    else if (text) t->k = VK_TEXT;
    else t->k = real || slash ? VK_REAL : VK_INT;
    return o->ok;
}

/* `a & b & c`: one text */
static bool xlConcat(VCtx *cx, const char *a, const char *b, VBuf *o, VT *t) {
    const char *pa[VMAXP], *pb[VMAXP];
    int n = 0, d = 0;
    const char *s = a;
    for (const char *q = a; q <= b; q++) {
        if (q < b && *q == '"') {
            const char *e = qEnd(q, b);
            if (!e) return false;
            q = e;
            continue;
        }
        if (q < b && (*q == '(' || *q == '{' || *q == '[')) d++;
        else if (q < b && (*q == ')' || *q == '}' || *q == ']')) d--;
        else if (q == b || (*q == '&' && d == 0)) {
            if (n >= VMAXP) return false;
            pa[n] = s;
            pb[n] = q;
            trimSp(&pa[n], &pb[n]);
            if (pa[n] >= pb[n]) return false;
            n++;
            s = q + 1;
        }
    }
    if (n == 1) return xlArith(cx, pa[0], pb[0], o, t);
    Piece ps[VMAXP];
    for (int i = 0; i < n; i++) {
        VBuf pb2 = { ps[i].s, sizeof(ps[i].s), 0, true };
        VT pt;
        if (!xlArith(cx, pa[i], pb[i], &pb2, &pt) || !pb2.ok) return false;
        ps[i].k = pt.shape == VS_SCALAR ? pt.k : VK_NONE;
    }
    cx->nJoin = true;
    return joinPieces(o, ps, n, t);
}

static const char *cmpOp(const char *q, const char *b, size_t *len, const char **ae) {
    if (q + 1 < b && q[0] == '<' && q[1] == '>') { *len = 2; *ae = "!="; return q; }
    if (q + 1 < b && q[0] == '<' && q[1] == '=') { *len = 2; *ae = "<="; return q; }
    if (q + 1 < b && q[0] == '>' && q[1] == '=') { *len = 2; *ae = ">="; return q; }
    if (*q == '=') { *len = 1; *ae = "=="; return q; }
    if (*q == '<') { *len = 1; *ae = "<"; return q; }
    if (*q == '>') { *len = 1; *ae = ">"; return q; }
    return NULL;
}

/* one comparison at most */
static bool xlCmp(VCtx *cx, const char *a, const char *b, VBuf *o, VT *t) {
    int d = 0;
    for (const char *q = a; q < b; q++) {
        if (*q == '"') {
            const char *e = qEnd(q, b);
            if (!e) return false;
            q = e;
            continue;
        }
        if (*q == '(' || *q == '{' || *q == '[') d++;
        else if (*q == ')' || *q == '}' || *q == ']') d--;
        else if (d == 0) {
            size_t len;
            const char *ae;
            if (!cmpOp(q, b, &len, &ae)) continue;
            VT lt, rt;
            if (!xlConcat(cx, a, q, o, &lt)) return false;
            vputf(o, " %s ", ae);
            if (!xlConcat(cx, q + len, b, o, &rt)) return false;
            t->k = VK_BOOL;
            t->shape = VS_SCALAR;
            t->kk = 0;
            return o->ok;
        }
    }
    return xlConcat(cx, a, b, o, t);
}

static bool xlNot(VCtx *cx, const char *a, const char *b, VBuf *o, VT *t) {
    if (pscalStackLow()) return false;
    trimSp(&a, &b);
    if (!kw(a, b, "Not")) return xlCmp(cx, a, b, o, t);
    char x[600];
    VBuf xb = { x, sizeof(x), 0, true };
    if (!xlNot(cx, a + 3, b, &xb, t) || !xb.ok) return false;
    if (compound(x, x + strlen(x))) vputf(o, "!(%s)", x);
    else vputf(o, "!%s", x);
    t->k = VK_BOOL;
    t->shape = VS_SCALAR;
    return o->ok;
}

static bool xlExpr(VCtx *cx, const char *a, const char *b, VBuf *o, VT *t) {
    if (pscalStackLow()) return false;
    trimSp(&a, &b);
    if (a >= b) return false;
    static const char *const ops[] = { "OrElse", "Or", "AndAlso", "And" };
    static const char *const ae[] = { "||", "||", "&&", "&&" };
    /* the loosest operator first: `Or`, then `And` */
    for (int pass = 0; pass < 2; pass++) {
        const char *best = NULL;
        int bi = -1;
        for (int i = pass * 2; i < pass * 2 + 2; i++) {
            const char *w = topWord(a, b, ops[i]);
            if (w && (!best || w < best)) { best = w; bi = i; }
        }
        if (!best) continue;
        VT lt, rt;
        if (!xlExpr(cx, a, best, o, &lt)) return false;
        vputf(o, " %s ", ae[bi]);
        if (!xlExpr(cx, best + strlen(ops[bi]), b, o, &rt)) return false;
        t->k = VK_BOOL;
        t->shape = VS_SCALAR;
        t->kk = 0;
        return o->ok;
    }
    return xlNot(cx, a, b, o, t);
}

/* ---- statements ---- */

static bool xlWrite(VCtx *cx, const char *a, const char *b, VBuf *o, bool nl) {
    const char *p = a + 7 + 1; /* `Console.` */
    const char *mb = p;
    while (mb < b && wordCh(*mb)) mb++;
    if (mb >= b || *mb != '(') {
        if (mb == b && nl) { vput(o, "fx { println(); }"); return o->ok; }
        return false;
    }
    const char *q = closeOf(mb, b);
    if (!q || skipSp(q + 1, b) != b) return false;
    const char *pa[VMAXP], *pb[VMAXP];
    int n = splitArgs(mb + 1, q, pa, pb, VMAXP);
    if (n < 0) return false;
    Piece ps[VMAXP];
    int np = 0;
    if (n >= 2) {
        if (*pa[0] != '"') return false;
        np = formatPieces(cx, pa[0], pb[0], pa + 1, pb + 1, n - 1, ps, VMAXP);
        if (np <= 0) return false;
    } else if (n == 1) {
        /* the pieces `&` joins */
        const char *sa[VMAXP], *sb[VMAXP];
        int ns = 0, d = 0;
        const char *s = pa[0];
        for (const char *c = pa[0]; c <= pb[0]; c++) {
            if (c < pb[0] && *c == '"') {
                const char *e = qEnd(c, pb[0]);
                if (!e) return false;
                c = e;
                continue;
            }
            if (c < pb[0] && (*c == '(' || *c == '{' || *c == '[')) d++;
            else if (c < pb[0] && (*c == ')' || *c == '}' || *c == ']')) d--;
            else if (c == pb[0] || (*c == '&' && d == 0)) {
                if (ns >= VMAXP) return false;
                sa[ns] = s;
                sb[ns] = c;
                trimSp(&sa[ns], &sb[ns]);
                if (sa[ns] >= sb[ns]) return false;
                ns++;
                s = c + 1;
            }
        }
        if (ns > 1) cx->nAmp = true;
        for (int i = 0; i < ns; i++) {
            if (*sa[i] == '$' && sb[i] - sa[i] > 2 && sa[i][1] == '"' && qEnd(sa[i] + 1, sb[i]) == sb[i] - 1) {
                int k = interpPieces(cx, sa[i], sb[i], ps + np, VMAXP - np);
                if (k <= 0) return false;
                np += k;
                continue;
            }
            if (np >= VMAXP) return false;
            VBuf xb = { ps[np].s, sizeof(ps[np].s), 0, true };
            VT xt;
            if (!xlArith(cx, sa[i], sb[i], &xb, &xt) || !xb.ok) return false;
            ps[np].k = xt.k;
            np++;
        }
    }
    vputf(o, "fx { %s(", nl ? "println" : "print");
    for (int i = 0; i < np; i++) vputf(o, "%s%s", i ? ", " : "", ps[i].s);
    vput(o, "); }");
    return o->ok;
}

/* the top-level assignment in [a, b): `=`, `+=`, `-=`, `*=`, `/=` or `&=` */
static const char *assignAt(const char *a, const char *b, char *op) {
    int d = 0;
    for (const char *q = a; q < b; q++) {
        if (*q == '"') {
            const char *e = qEnd(q, b);
            if (!e) return NULL;
            q = e;
            continue;
        }
        if (*q == '(' || *q == '{' || *q == '[') d++;
        else if (*q == ')' || *q == '}' || *q == ']') d--;
        else if (d == 0 && *q == '=') {
            char p = q > a ? q[-1] : ' ';
            if (p == '<' || p == '>') return NULL;
            *op = (p == '+' || p == '-' || p == '*' || p == '/' || p == '&') ? p : '=';
            return *op == '=' ? q : q - 1;
        }
    }
    return NULL;
}

static bool xlStmt(VCtx *cx, const char *a, const char *b, VBuf *o) {
    trimSp(&a, &b);
    if (kw(a, b, "Call")) a = skipSp(a + 4, b);
    if (kw(a, b, "Console") && a + 8 < b && a[7] == '.') {
        if (kw(a + 8, b, "WriteLine")) return xlWrite(cx, a, b, o, true);
        if (kw(a + 8, b, "Write")) return xlWrite(cx, a, b, o, false);
        return false;
    }
    char op;
    const char *eq = assignAt(a, b, &op);
    if (eq) {
        const char *la = a, *lb = eq;
        trimSp(&la, &lb);
        const char *ra = eq + (op == '=' ? 1 : 2), *rb = b;
        char l[400], r[600];
        VBuf lbuf = { l, sizeof(l), 0, true }, rbuf = { r, sizeof(r), 0, true };
        VT lt, rt;
        if (!xlArith(cx, la, lb, &lbuf, &lt) || !lbuf.ok || compound(l, l + strlen(l))) return false;
        if (op == '&') {
            if (!xlConcat(cx, ra, rb, &rbuf, &rt) || !rbuf.ok) return false;
            if (rt.k == VK_INT) vputf(o, "%s = %s + int_to_text(%s);", l, l, r);
            else if (rt.k == VK_TEXT) vputf(o, "%s = %s + %s;", l, l, r);
            else return false;
            return o->ok;
        }
        if (!xlExpr(cx, ra, rb, &rbuf, &rt) || !rbuf.ok) return false;
        if (op == '=') vputf(o, "%s = %s;", l, r);
        else if (op == '/' && compound(r, r + strlen(r))) vputf(o, "%s = %s / (%s);", l, l, r);
        else if (op == '/' || (op == '+' && lt.k == VK_TEXT)) vputf(o, "%s = %s %c %s;", l, l, op, r);
        else vputf(o, "%s %c= %s;", l, op, r);
        return o->ok;
    }
    /* `xs.Add(v)`, `m.Add(k, v)`, `xs.Sort()`, `m.Remove(k)`: the last member */
    if (b[-1] == ')') {
        const char *open = NULL;
        int d = 0;
        for (const char *q = b - 1; q >= a; q--) {
            if (*q == ')') d++;
            else if (*q == '(' && --d == 0) { open = q; break; }
        }
        if (!open) return false;
        const char *mb = open, *ma = mb;
        while (ma > a && wordCh(ma[-1])) ma--;
        if (ma > a && ma[-1] == '.') {
            char obj[400];
            VBuf ob = { obj, sizeof(obj), 0, true };
            VT t;
            const char *e;
            if (!xlPrimary(cx, a, ma - 1, &ob, &t, &e) || !ob.ok || e != ma - 1) return false;
            const char *pa[3], *pb[3];
            int n = splitArgs(open + 1, b - 1, pa, pb, 3);
            Piece x, y;
            if (spanIs(ma, mb, "Add") && t.shape == VS_MAP && n == 2) {
                if (!piece(cx, &x, pa[0], pb[0]) || !piece(cx, &y, pa[1], pb[1])) return false;
                vputf(o, "%s[%s] = %s;", obj, x.s, y.s);
            } else if (spanIs(ma, mb, "Add") && t.shape == VS_LIST && n == 1) {
                if (!piece(cx, &x, pa[0], pb[0])) return false;
                vputf(o, "%s = %s + [%s];", obj, obj, x.s);
                if (!cx->nList) {
                    cx->nList = true;
                    snprintf(cx->listTxt, sizeof(cx->listTxt), "%s", obj);
                }
            } else if ((spanIs(ma, mb, "Sort") || spanIs(ma, mb, "Reverse")) && t.shape == VS_LIST && n == 0) {
                vputf(o, "%s = %s(%s);", obj, spanIs(ma, mb, "Sort") ? "sorted" : "reversed", obj);
            } else if (spanIs(ma, mb, "Remove") && t.shape == VS_MAP && n == 1) {
                if (!piece(cx, &x, pa[0], pb[0])) return false;
                vputf(o, "remove(%s, %s);", obj, x.s);
            } else if (spanIs(ma, mb, "Clear") && n == 0 && t.shape != VS_SCALAR) {
                vputf(o, "%s = %s;", obj, t.shape == VS_MAP ? "{}" : "[]");
            } else return false;
            return o->ok;
        }
        /* a call of the program's own `Sub` */
        VVar *v = findV(cx, ma, mb);
        if (v && v->fn && ma == a) {
            VT t;
            const char *e;
            if (!xlPrimary(cx, a, b, o, &t, &e) || e != b) return false;
            vput(o, ";");
            return o->ok;
        }
    }
    return false;
}

/* `Dim x As Integer = 0`, `Dim xs() As String = {...}`, `Dim m As New
 * Dictionary(Of String, Integer)`, `Dim a, b As Integer` */
typedef struct {
    const char *na, *nb;
    bool arr, hasT, isNew;
    const char *ta, *tb;
    VT t;
} DimItem;

static int dimItems(const char *a, const char *b, DimItem *it, int max, const char **ea, const char **eb) {
    a = skipSp(a + (kw(a, b, "Dim") ? 3 : 5), b);
    /* `= value`: the first top-level `=` */
    char op;
    const char *eq = assignAt(a, b, &op);
    *ea = *eb = NULL;
    const char *db = b;
    if (eq) {
        if (op != '=') return -1;
        db = eq;
        *ea = eq + 1;
        *eb = b;
        trimSp(ea, eb);
    }
    const char *pa[8], *pb[8];
    int n = splitArgs(a, db, pa, pb, 8);
    if (n <= 0 || n > max) return -1;
    for (int i = 0; i < n; i++) {
        DimItem *d = &it[i];
        memset(d, 0, sizeof(*d));
        const char *x = pa[i], *y = pb[i];
        const char *as = topWord(x, y, "As");
        const char *ne = as ? as : y;
        trimSp(&x, &ne);
        if (ne - x > 2 && ne[-1] == ')' && ne[-2] == '(') {
            d->arr = true;
            ne -= 2;
        }
        if (!isIdent(x, ne)) return -1;
        d->na = x;
        d->nb = ne;
        if (as) {
            d->hasT = true;
            d->ta = skipSp(as + 2, y);
            d->tb = y;
            if (!vbType(d->ta, d->tb, &d->t, &d->isNew)) return -1;
            if (d->arr) {
                if (d->t.shape != VS_SCALAR) return -1;
                d->t.shape = VS_LIST;
            }
        }
    }
    /* `Dim a, b As Integer`: the type after the last name is theirs too */
    for (int i = n - 2; i >= 0; i--)
        if (!it[i].hasT && it[i + 1].hasT && !it[i + 1].isNew) {
            it[i].t = it[i + 1].t;
            it[i].hasT = true;
        }
    if (n > 1 && *ea) return -1;
    return n;
}

static const char *defaultOf(VT t) {
    if (t.shape == VS_LIST) return "[]";
    if (t.shape == VS_MAP) return "{}";
    switch (t.k) {
    case VK_INT: return "0";
    case VK_REAL: return "0.0";
    case VK_BOOL: return "false";
    case VK_TEXT: return "\"\"";
    default: return NULL;
    }
}

static XlRes xlDim(VCtx *cx, int l, VBuf *o) {
    VLine *L = &cx->L[l];
    DimItem it[8];
    const char *ea, *eb;
    int n = dimItems(L->a, L->b, it, 8, &ea, &eb);
    if (n <= 0) return XL_FAIL;
    if (n == 1) {
        VVar *v = findV(cx, it[0].na, it[0].nb);
        if (v && v->tryDel && v->dimLine == l) return XL_DELETE;
    }
    for (int i = 0; i < n; i++) {
        DimItem *d = &it[i];
        char ty[60];
        VT t = d->t;
        char val[700];
        VBuf vb = { val, sizeof(val), 0, true };
        if (ea && !d->isNew && kw(ea, eb, "New") && d->hasT && t.shape != VS_SCALAR) {
            /* `Dim m As Dictionary(Of String, Integer) = New Dictionary(...)` */
            vput(&vb, defaultOf(t));
        } else if (ea && !d->isNew) {
            if (*ea == '{') {
                /* `{"a", "b"}`: a list */
                const char *q = closeOf(ea, eb);
                if (q != eb - 1 || t.shape != VS_LIST) return XL_FAIL;
                const char *pa[64], *pb[64];
                int k = splitArgs(ea + 1, q, pa, pb, 64);
                if (k < 0) return XL_FAIL;
                vput(&vb, "[");
                for (int j = 0; j < k; j++) {
                    Piece x;
                    if (!piece(cx, &x, pa[j], pb[j])) return XL_FAIL;
                    vputf(&vb, "%s%s", j ? ", " : "", x.s);
                }
                vput(&vb, "]");
            } else {
                VT et;
                if (!xlExpr(cx, ea, eb, &vb, &et)) return XL_FAIL;
                if (!d->hasT) t = et;
                else if (t.k == VK_REAL && et.k == VK_INT && et.shape == VS_SCALAR && t.shape == VS_SCALAR) {
                    /* `Dim x As Double = 0`: a `Real` starts as `0.0` */
                    char tmp[700];
                    snprintf(tmp, sizeof(tmp), "%s", val);
                    vb.u = 0;
                    if (strspn(tmp, "0123456789") == strlen(tmp)) vputf(&vb, "%s.0", tmp);
                    else vputf(&vb, "real(%s)", tmp);
                }
            }
        } else if (ea && d->isNew) {
            return XL_FAIL;
        } else {
            const char *dv = defaultOf(t);
            if (!dv) return XL_FAIL;
            vput(&vb, dv);
        }
        if (!vb.ok || !typeText(t, ty, sizeof(ty))) return XL_FAIL;
        vputf(o, "%slet %.*s: %s = %s;", i ? " " : "", (int)(d->nb - d->na), d->na, ty, val);
        if (t.shape == VS_MAP && !cx->nMap) {
            cx->nMap = true;
            const char *x = d->ta, *y = d->tb;
            if (x && kw(x, y, "New")) {
                x = skipSp(x + 3, y);
                if (y - x > 2 && y[-1] == ')' && y[-2] == '(') y -= 2;
            }
            if (x) snprintf(cx->mapTxt, sizeof(cx->mapTxt), "%.*s|%s", (int)(y - x), x, ty);
        }
        if (t.shape == VS_LIST && d->isNew && !cx->nList) {
            cx->nList = true;
            snprintf(cx->listTxt, sizeof(cx->listTxt), "%.*s", (int)(d->nb - d->na), d->na);
        }
    }
    return o->ok ? XL_OK : XL_FAIL;
}

/* a `Sub` or `Function` line's parameters */
static bool xlParams(VCtx *cx, const char *a, const char *b, VBuf *o) {
    (void)cx;
    const char *pa[12], *pb[12];
    int n = splitArgs(a, b, pa, pb, 12);
    if (n < 0) return false;
    for (int i = 0; i < n; i++) {
        const char *x = pa[i], *y = pb[i];
        if (kw(x, y, "ByVal")) x = skipSp(x + 5, y);
        else if (kw(x, y, "ByRef")) return false;
        const char *as = topWord(x, y, "As");
        if (!as) return false;
        const char *ne = as;
        trimSp(&x, &ne);
        bool arr = false;
        if (ne - x > 2 && ne[-1] == ')' && ne[-2] == '(') { arr = true; ne -= 2; }
        VT t;
        bool nw;
        if (!isIdent(x, ne) || !vbType(as + 2, y, &t, &nw) || nw) return false;
        if (arr) {
            if (t.shape != VS_SCALAR) return false;
            t.shape = VS_LIST;
        }
        char ty[60];
        if (!typeText(t, ty, sizeof(ty))) return false;
        vputf(o, "%s%.*s: %s", i ? ", " : "", (int)(ne - x), x, ty);
    }
    return o->ok;
}

static XlRes xlSub(VCtx *cx, int l, VBuf *o) {
    VLine *L = &cx->L[l];
    const char *a = L->a, *b = L->b;
    bool fn = kw(a, b, "Function");
    const char *p = skipSp(a + (fn ? 8 : 3), b);
    const char *ne = p;
    while (ne < b && wordCh(*ne)) ne++;
    if (ne == p) return XL_FAIL;
    const char *q = ne;
    const char *pe = NULL;
    if (q < b && *q == '(') {
        pe = closeOf(q, b);
        if (!pe) return XL_FAIL;
    }
    const char *rest = pe ? skipSp(pe + 1, b) : skipSp(ne, b);
    if (L->main) {
        if (fn) return XL_FAIL;
        vput(o, "fn main() -> Void {");
        return o->ok ? XL_OK : XL_FAIL;
    }
    char ret[60] = "Void";
    if (fn) {
        if (!kw(rest, b, "As")) return XL_FAIL;
        VT t;
        bool nw;
        if (!vbType(rest + 2, b, &t, &nw) || nw || !typeText(t, ret, sizeof(ret))) return XL_FAIL;
    } else if (rest != b) return XL_FAIL;
    vputf(o, "fn %.*s(", (int)(ne - p), p);
    if (pe && !xlParams(cx, q + 1, pe, o)) return XL_FAIL;
    vputf(o, ") -> %s {", ret);
    return o->ok ? XL_OK : XL_FAIL;
}

static XlRes xlCond(VCtx *cx, const char *a, const char *b, VBuf *o) {
    VT t;
    if (!xlExpr(cx, a, b, o, &t)) return XL_FAIL;
    return o->ok ? XL_OK : XL_FAIL;
}

/* `Case Is < 0`, `Case 1, 2`, `Case 1 To 5`, `Case Else` under `Select Case
 * m`: a link of the `if` chain on m */
static XlRes xlCase(VCtx *cx, int l, VBuf *o) {
    VLine *L = &cx->L[l];
    int sel = L->opener;
    if (!sel || cx->L[sel].kind != VL_SELECT) return XL_FAIL;
    bool first = true;
    for (int m = sel + 1; m < l; m++)
        if (cx->L[m].kind == VL_CASE && cx->L[m].opener == sel) first = false;
    const char *a = skipSp(L->a + 4, L->b), *b = L->b;
    if (kw(a, b, "Else")) {
        if (first || skipSp(a + 4, b) != b) return XL_FAIL;
        vput(o, "} else {");
        return XL_OK;
    }
    VLine *S = &cx->L[sel];
    char x[300];
    VBuf xb = { x, sizeof(x), 0, true };
    VT xt;
    if (!xlExpr(cx, skipSp(skipSp(S->a + 6, S->b) + 4, S->b), S->b, &xb, &xt) || !xb.ok) return XL_FAIL;
    if (compound(x, x + strlen(x))) {
        char y[300];
        snprintf(y, sizeof(y), "(%s)", x);
        snprintf(x, sizeof(x), "%s", y);
    }
    char c[600];
    VBuf cb = { c, sizeof(c), 0, true };
    c[0] = '\0';
    if (kw(a, b, "Is")) {
        const char *q = skipSp(a + 2, b);
        size_t ol;
        const char *ae;
        if (cmpOp(q, b, &ol, &ae) != q) return XL_FAIL;
        char e[300];
        VBuf eb = { e, sizeof(e), 0, true };
        VT et;
        if (!xlExpr(cx, skipSp(q + ol, b), b, &eb, &et) || !eb.ok) return XL_FAIL;
        vputf(&cb, "%s %s %s", x, ae, e);
    } else {
        const char *pa[8], *pb[8];
        int n = splitArgs(a, b, pa, pb, 8);
        if (n < 1) return XL_FAIL;
        for (int i = 0; i < n; i++) {
            const char *to = topWord(pa[i], pb[i], "To");
            char e[300], f[300];
            VBuf eb = { e, sizeof(e), 0, true }, fb = { f, sizeof(f), 0, true };
            VT et;
            if (to) {
                if (!xlExpr(cx, pa[i], to, &eb, &et) || !xlExpr(cx, skipSp(to + 2, pb[i]), pb[i], &fb, &et) ||
                    !eb.ok || !fb.ok)
                    return XL_FAIL;
                vputf(&cb, n > 1 ? "%s(%s >= %s && %s <= %s)" : "%s%s >= %s && %s <= %s", i ? " || " : "", x, e, x,
                      f);
            } else {
                if (!xlExpr(cx, pa[i], pb[i], &eb, &et) || !eb.ok) return XL_FAIL;
                vputf(&cb, "%s%s == %s", i ? " || " : "", x, e);
            }
        }
    }
    if (!cb.ok) return XL_FAIL;
    vputf(o, first ? "if %s {" : "} else if %s {", c);
    return o->ok ? XL_OK : XL_FAIL;
}

static XlRes xlLineInner(VCtx *cx, int l, VBuf *o) {
    VLine *L = &cx->L[l];
    const char *a = L->a, *b = L->b;
    switch (L->kind) {
    case VL_COMMENT:
        vputf(o, "// %.*s", (int)(L->cb - L->ca), L->ca);
        return XL_OK;
    case VL_MODULE: case VL_ENDMODULE: case VL_IMPORTS:
        if (L->kind == VL_MODULE) cx->nModule = true;
        return XL_DELETE;
    case VL_SUB: return xlSub(cx, l, o);
    case VL_ENDSUB: case VL_NEXT: case VL_ENDIF: case VL_ENDWHILE: case VL_ENDSELECT:
        vput(o, "}");
        return XL_OK;
    case VL_SELECT:
        /* its `Case` lines are an `if` chain on what it tests */
        cx->nSelect = true;
        return XL_DELETE;
    case VL_CASE: return xlCase(cx, l, o);
    case VL_ELSE:
        vput(o, "} else {");
        return XL_OK;
    case VL_DIM: return xlDim(cx, l, o);
    case VL_CONTINUE: {
        const char *r = skipSp(a + 8, b);
        if (!(kw(r, b, "For") || kw(r, b, "While") || kw(r, b, "Do"))) return XL_FAIL;
        vput(o, "continue;");
        return XL_OK;
    }
    case VL_EXIT: vput(o, "break;"); return XL_OK;
    case VL_EXITSUB: vput(o, "ret;"); return XL_OK;
    case VL_RETURN: {
        const char *r = skipSp(a + 6, b);
        if (r == b) { vput(o, "ret;"); return XL_OK; }
        VT t;
        char x[700];
        VBuf xb = { x, sizeof(x), 0, true };
        if (!xlExpr(cx, r, b, &xb, &t) || !xb.ok) return XL_FAIL;
        vputf(o, "ret %s;", x);
        return o->ok ? XL_OK : XL_FAIL;
    }
    case VL_FOREACH: {
        const char *p = skipSp(skipSp(a + 3, b) + 4, b);
        const char *in = topWord(p, b, "In");
        if (!in) return XL_FAIL;
        const char *va = p, *vb = in;
        const char *as = topWord(va, vb, "As");
        if (as) vb = as;
        trimSp(&va, &vb);
        if (!isIdent(va, vb)) return XL_FAIL;
        VT t;
        char x[700];
        VBuf xb = { x, sizeof(x), 0, true };
        if (!xlExpr(cx, in + 2, b, &xb, &t) || !xb.ok) return XL_FAIL;
        if (t.shape == VS_SCALAR && t.k != VK_NONE) return XL_FAIL;
        vputf(o, "loop %.*s in %s {", (int)(vb - va), va, x);
        if (!cx->nFor && strncmp(x, "sorted(keys(", 12) == 0) {
            cx->nFor = true;
            snprintf(cx->forTxt, sizeof(cx->forTxt), "%s", x);
        }
        return o->ok ? XL_OK : XL_FAIL;
    }
    case VL_FOR: {
        const char *p = skipSp(a + 3, b);
        char op;
        const char *eq = assignAt(p, b, &op);
        if (!eq || op != '=') return XL_FAIL;
        const char *va = p, *vb = eq;
        const char *as = topWord(va, vb, "As");
        if (as) vb = as;
        trimSp(&va, &vb);
        const char *to = topWord(eq + 1, b, "To");
        if (!isIdent(va, vb) || !to || topWord(to, b, "Step")) return XL_FAIL;
        char f[300], u[400];
        VBuf fb = { f, sizeof(f), 0, true }, ub = { u, sizeof(u), 0, true };
        VT t;
        if (!xlExpr(cx, eq + 1, to, &fb, &t) || !fb.ok) return XL_FAIL;
        /* `To n - 1` is `..n`; `To n` is `..n + 1` */
        const char *ta = skipSp(to + 2, b), *tb = b;
        trimSp(&ta, &tb);
        bool minusOne = tb - ta > 3 && tb[-1] == '1' && !wordCh(tb[-2]);
        if (minusOne) {
            const char *c = tb - 1;
            while (c > ta && c[-1] == ' ') c--;
            minusOne = c > ta && c[-1] == '-';
            if (minusOne) {
                c--;
                while (c > ta && c[-1] == ' ') c--;
                tb = c;
            }
        }
        if (!xlExpr(cx, ta, tb, &ub, &t) || !ub.ok) return XL_FAIL;
        if (minusOne) vputf(o, "loop %.*s in %s..%s {", (int)(vb - va), va, f, u);
        else vputf(o, "loop %.*s in %s..%s + 1 {", (int)(vb - va), va, f, u);
        return o->ok ? XL_OK : XL_FAIL;
    }
    case VL_WHILE: {
        const char *p = kw(a, b, "Do") ? skipSp(skipSp(a + 2, b) + 5, b) : skipSp(a + 5, b);
        char x[700];
        VBuf xb = { x, sizeof(x), 0, true };
        if (xlCond(cx, p, b, &xb) != XL_OK || cx->preU) return XL_FAIL;
        if (L->until) vputf(o, "loop !(%s) {", x);
        else vputf(o, "loop %s {", x);
        return o->ok ? XL_OK : XL_FAIL;
    }
    case VL_IF: case VL_ELSEIF: {
        const char *p = skipSp(a + (kw(a, b, "ElseIf") ? 6 : kw(a, b, "Else") ? 4 : 2), b);
        if (kw(p, b, "If")) p = skipSp(p + 2, b);
        const char *th = topWord(p, b, "Then");
        if (!th) return XL_FAIL;
        char x[700];
        VBuf xb = { x, sizeof(x), 0, true };
        if (xlCond(cx, p, th, &xb) != XL_OK) return XL_FAIL;
        if (L->kind == VL_ELSEIF) {
            if (cx->preU) return XL_FAIL;
            vputf(o, "} else if %s {", x);
        } else vputf(o, "%sif %s {", cx->pre, x);
        return o->ok ? XL_OK : XL_FAIL;
    }
    case VL_IFONE: {
        const char *p = skipSp(a + 2, b);
        const char *th = topWord(p, b, "Then");
        if (!th) return XL_FAIL;
        char x[700], s1[700], s2[700] = "";
        VBuf xb = { x, sizeof(x), 0, true }, sb = { s1, sizeof(s1), 0, true }, s2b = { s2, sizeof(s2), 0, true };
        if (xlCond(cx, p, th, &xb) != XL_OK) return XL_FAIL;
        char pre[600];
        snprintf(pre, sizeof(pre), "%s", cx->pre);
        cx->preU = 0;
        cx->pre[0] = '\0';
        const char *sa = skipSp(th + 4, b), *se = b;
        const char *el = topWord(sa, b, "Else");
        if (el) se = el;
        if (!xlStmt(cx, sa, se, &sb) || !sb.ok || cx->preU) return XL_FAIL;
        if (el && (!xlStmt(cx, skipSp(el + 4, b), b, &s2b) || !s2b.ok || cx->preU)) return XL_FAIL;
        if (el) vputf(o, "%sif %s { %s } else { %s }", pre, x, s1, s2);
        else vputf(o, "%sif %s { %s }", pre, x, s1);
        return o->ok ? XL_OK : XL_FAIL;
    }
    case VL_STMT: {
        char s[900];
        VBuf sb = { s, sizeof(s), 0, true };
        if (!xlStmt(cx, a, b, &sb) || !sb.ok) return XL_FAIL;
        vputf(o, "%s%s", cx->pre, s);
        return o->ok ? XL_OK : XL_FAIL;
    }
    default: return XL_FAIL;
    }
}

static XlRes xlLine(VCtx *cx, int l, char *out, size_t n) {
    VLine *L = &cx->L[l];
    out[0] = '\0';
    if (L->kind == VL_AETH || L->kind == VL_BLANK) return XL_FAIL;
    cx->preU = 0;
    cx->pre[0] = '\0';
    VBuf o = { out, n, 0, true };
    XlRes r = xlLineInner(cx, l, &o);
    if (r == XL_FAIL || !o.ok) return XL_FAIL;
    /* a trailing `'` comment stays, as `//` */
    if (r == XL_OK && L->kind != VL_COMMENT && L->ca && L->ca < L->cb)
        vputf(&o, " // %.*s", (int)(L->cb - L->ca), L->ca);
    return o.ok ? r : XL_FAIL;
}

static bool sameCode(const char *a, const char *b, const char *t) {
    while (b > a && (b[-1] == ';' || b[-1] == ' ')) b--;
    size_t tn = strlen(t);
    while (tn > 0 && (t[tn - 1] == ';' || t[tn - 1] == ' ')) tn--;
    return (size_t)(b - a) == tn && strncmp(a, t, tn) == 0;
}

/* line l is Visual Basic this file can write, and not Aether's already */
static XlRes xlChanged(VCtx *cx, int l, char *out, size_t n) {
    XlRes r = xlLine(cx, l, out, n);
    if (r == XL_OK && sameCode(cx->L[l].a, cx->L[l].b, out) && !cx->L[l].ca) return XL_FAIL;
    return r;
}

/* ---- Visual Basic left on lines that are Aether's in form ---- */

/* the end of an Aether text that opens at c with q (`\"` escapes the quote) */
static const char *aEnd(const char *c, const char *b, char q) {
    for (const char *p = c + 1; p < b; p++) {
        if (*p == '\\') { p++; continue; }
        if (*p == q) return p;
    }
    return NULL;
}

typedef struct { bool changed, bad; } RState;

static void trimOut(VBuf *o) {
    while (o->u && o->s[o->u - 1] == ' ') o->u--;
    if (o->n) o->s[o->u] = '\0';
}

static void rsSpan(VCtx *cx, const char *a, const char *b, VBuf *o, RState *st, bool cond, bool print);

/* [a, b) rewritten into a buffer of its own */
static bool rsInto(VCtx *cx, const char *a, const char *b, char *out, size_t n, RState *st, bool print) {
    VBuf x = { out, n, 0, true };
    out[0] = '\0';
    trimSp(&a, &b);
    rsSpan(cx, a, b, &x, st, false, print);
    return x.ok;
}

/* where a type after `As` or `New` stops: a top-level `,`, `)`, `{`, `=`,
 * `;` or the word `In` */
static const char *typeEnd(const char *a, const char *b) {
    int d = 0;
    for (const char *q = a; q < b; q++) {
        if (*q == '(') d++;
        else if (*q == ')') { if (d == 0) return q; d--; }
        else if (d == 0 && (*q == ',' || *q == '{' || *q == '=' || *q == ';')) return q;
        else if (d == 0 && (q == a || !wordCh(q[-1])) && (kw(q, b, "In") || kw(q, b, "in"))) return q;
    }
    return b;
}

/* `xs.Count`, `m.ContainsKey(k)`, `xs.Add(v)` on a name the program typed:
 * the member in Aether's words; the end of what it took, or NULL */
static const char *rsMember(VCtx *cx, const char *na, const char *b, VBuf *o, RState *st) {
    const char *nb = na;
    while (nb < b && wordCh(*nb)) nb++;
    VVar *v = findV(cx, na, nb);
    if (!v || v->fn) return NULL;
    VT t = v->t;
    const char *p = nb;
    while (p < b && *p == '[') {
        const char *q = closeOf(p, b);
        if (!q || t.shape == VS_SCALAR) return NULL;
        t.shape = VS_SCALAR;
        p = q + 1;
    }
    if (p + 1 >= b || *p != '.' || !isupper((unsigned char)p[1])) return NULL;
    const char *ma = p + 1, *mb = ma;
    while (mb < b && wordCh(*mb)) mb++;
    const char *aa = NULL, *ab = NULL, *end = mb;
    bool call = mb < b && *mb == '(';
    if (call) {
        const char *q = closeOf(mb, b);
        if (!q) return NULL;
        aa = mb + 1;
        ab = q;
        end = q + 1;
    }
    char obj[300];
    if (!rsInto(cx, na, p, obj, sizeof(obj), st, false)) return NULL;
    if (spanIs(ma, mb, "Add") && call) {
        const char *pa[3], *pb[3];
        int n = splitArgs(aa, ab, pa, pb, 3);
        char x[300], y[300];
        if (t.shape == VS_LIST && n == 1 && rsInto(cx, pa[0], pb[0], x, sizeof(x), st, false))
            vputf(o, "%s = %s + [%s]", obj, obj, x);
        else if (t.shape == VS_MAP && n == 2 && rsInto(cx, pa[0], pb[0], x, sizeof(x), st, false) &&
                 rsInto(cx, pa[1], pb[1], y, sizeof(y), st, false))
            vputf(o, "%s[%s] = %s", obj, x, y);
        else return NULL;
        st->changed = true;
        return end;
    }
    char m[400];
    VBuf mbuf = { m, sizeof(m), 0, true };
    m[0] = '\0';
    if (!xlMember(cx, &mbuf, obj, &t, ma, mb, aa, ab, call) || !mbuf.ok) return NULL;
    vput(o, m);
    st->changed = true;
    return end;
}

/* `To n - 1` is `..n`, `To n` is `..n + 1`: the bound's end, and whether it
 * took the `- 1` */
static const char *minusOneEnd(const char *ta, const char *tb, bool *m1) {
    *m1 = false;
    if (tb - ta > 3 && tb[-1] == '1' && !wordCh(tb[-2])) {
        const char *c = tb - 1;
        while (c > ta && c[-1] == ' ') c--;
        if (c > ta && c[-1] == '-') {
            c--;
            while (c > ta && c[-1] == ' ') c--;
            *m1 = true;
            return c;
        }
    }
    return tb;
}

/* `for k As String In E {`, `For Each k In E {`, `loop k As String in E {`,
 * `for i = 0 To n - 1 {`: Aether's loop head written to o; where the rest
 * of the line starts, or NULL */
static const char *rsLoopHead(VCtx *cx, const char *a, const char *b, VBuf *o, RState *st) {
    bool isFor = kw(a, b, "for") || kw(a, b, "For"), isLoop = kw(a, b, "loop");
    if (!isFor && !isLoop) return NULL;
    const char *p = skipSp(a + (isFor ? 3 : 4), b);
    if (isFor && kw(p, b, "Each")) p = skipSp(p + 4, b);
    const char *ne = p;
    while (ne < b && wordCh(*ne)) ne++;
    if (ne == p || isdigit((unsigned char)*p)) return NULL;
    const char *r = skipSp(ne, b);
    bool as = kw(r, b, "As");
    const char *in = topWord(r, b, "In");
    if (!in) in = topWord(r, b, "in");
    if (in && (as ? in > r : in == r)) {
        const char *rest = skipSp(in + 2, b);
        const char *to = topWord(rest, b, "To");
        if (to) {
            /* `loop i in 0 To n - 1 {` */
            const char *eb = b;
            trimSp(&rest, &eb);
            if (topWord(to, b, "Step") || eb <= to || eb[-1] != '{') return NULL;
            eb--;
            const char *ta = skipSp(to + 2, eb), *tb = eb;
            trimSp(&ta, &tb);
            bool m1;
            tb = minusOneEnd(ta, tb, &m1);
            char f[300], u[300];
            if (!rsInto(cx, rest, to, f, sizeof(f), st, false) || !rsInto(cx, ta, tb, u, sizeof(u), st, false))
                return NULL;
            vputf(o, m1 ? "loop %.*s in %s..%s " : "loop %.*s in %s..%s + 1 ", (int)(ne - p), p, f, u);
            st->changed = true;
            return eb;
        }
        if (isLoop && !as && *in == 'i') return NULL;
        vputf(o, "loop %.*s in ", (int)(ne - p), p);
        st->changed = true;
        return rest;
    }
    if (!isFor) return NULL;
    char op;
    const char *eq = assignAt(r, b, &op);
    if (!eq || op != '=' || (!as && eq != r)) return NULL;
    const char *to = topWord(eq + 1, b, "To");
    const char *eb = b;
    trimSp(&r, &eb);
    if (!to || topWord(to, b, "Step") || eb <= to || eb[-1] != '{') return NULL;
    eb--;
    const char *ta = skipSp(to + 2, eb), *tb = eb;
    trimSp(&ta, &tb);
    bool m1;
    tb = minusOneEnd(ta, tb, &m1);
    char f[300], u[300];
    if (!rsInto(cx, eq + 1, to, f, sizeof(f), st, false) || !rsInto(cx, ta, tb, u, sizeof(u), st, false))
        return NULL;
    vputf(o, m1 ? "loop %.*s in %s..%s " : "loop %.*s in %s..%s + 1 ", (int)(ne - p), p, f, u);
    st->changed = true;
    return eb;
}

static const struct { const char *vb, *ae; } kLibCalls[] = {
    { "Contains", "contains" }, { "Has", "has" }, { "Length", "length" }, { "Len", "length" },
    { "Keys", "keys" }, { "Values", "values" }, { "Sorted", "sorted" }, { "Reversed", "reversed" },
    { "Join", "join" }, { "Split", "split" }, { "Trim", "trim" }, { "UCase", "upper" }, { "LCase", "lower" },
};

/* the end of the primary that starts at a: a text, a number, or a name with
 * its `[...]` and `(...)`; a when there is none */
static const char *primEnd(const char *a, const char *b) {
    if (a >= b) return a;
    if (*a == '"') {
        const char *e = aEnd(a, b, '"');
        return e ? e + 1 : a;
    }
    if (!wordCh(*a)) return a;
    const char *e = a;
    while (e < b && (wordCh(*e) || (*e == '.' && e + 1 < b && isdigit((unsigned char)e[1]) && isdigit((unsigned char)*a))))
        e++;
    while (e < b && (*e == '[' || *e == '(')) {
        const char *q = closeOf(e, b);
        if (!q) return a;
        e = q + 1;
    }
    return e;
}

/* the start of the primary that ends at e, or NULL */
static const char *primStart(const char *a, const char *e) {
    const char *s = e;
    if (s > a && s[-1] == '"') {
        for (s = e - 1; s > a; s--)
            if (s[-1] == '"' && (s - 1 == a || s[-2] != '\\')) return s - 1;
        return NULL;
    }
    while (s > a && (s[-1] == ']' || s[-1] == ')')) {
        int d = 0;
        const char *q = s - 1;
        for (; q >= a; q--) {
            if (*q == ']' || *q == ')') d++;
            else if ((*q == '[' || *q == '(') && --d == 0) break;
        }
        if (q < a) return NULL;
        s = q;
    }
    while (s > a && (wordCh(s[-1]) || s[-1] == '.')) s--;
    return s < e ? s : NULL;
}

/* the kind of the scalar primary [a, b), or VK_NONE */
static int primKind(VCtx *cx, const char *a, const char *b) {
    if (a >= b) return VK_NONE;
    if (*a == '"') return VK_TEXT;
    if (isdigit((unsigned char)*a)) {
        for (const char *c = a; c < b; c++)
            if (*c == '.') return VK_REAL;
        return VK_INT;
    }
    const char *ne = a;
    while (ne < b && wordCh(*ne)) ne++;
    VVar *v = findV(cx, a, ne);
    if (!v) return VK_NONE;
    VT t = v->t;
    const char *p = ne;
    if (v->fn) {
        if (p >= b || *p != '(') return VK_NONE;
        p = closeOf(p, b) + 1;
    }
    while (p < b && *p == '[') {
        if (t.shape == VS_SCALAR) return VK_NONE;
        t.shape = VS_SCALAR;
        p = closeOf(p, b) + 1;
    }
    if (p != b || t.shape != VS_SCALAR) return VK_NONE;
    return t.k;
}

static void rsSpan(VCtx *cx, const char *a, const char *b, VBuf *o, RState *st, bool cond, bool print) {
    if (pscalStackLow()) o->ok = false;
    int depth = 0;
    const char *c = a, *wrapEnd = NULL;
    while (c < b && o->ok) {
        char ch = *c;
        if (ch == '/' && c + 1 < b && c[1] == '/') { vputn(o, c, (size_t)(b - c)); return; }
        if (ch == '"' || ch == '\'') {
            const char *e = aEnd(c, b, ch);
            if (!e && ch == '\'') {
                /* a `'` comment */
                trimOut(o);
                const char *t = c + 1;
                while (t < b && *t == '\'') t++;
                t = skipSp(t, b);
                vputf(o, " // %.*s", (int)(b - t), t);
                st->changed = true;
                return;
            }
            if (!e) { vputn(o, c, (size_t)(b - c)); return; }
            vputn(o, c, (size_t)(e + 1 - c));
            c = e + 1;
            continue;
        }
        if (ch == '$') { st->bad = true; return; }
        if (ch == '(' || ch == '[') depth++;
        else if (ch == ')' || ch == ']') depth--;
        if (ch == '{' && depth == 0) cond = false;
        if (ch == '<' && c + 1 < b && c[1] == '>') {
            vput(o, "!=");
            c += 2;
            st->changed = true;
            continue;
        }
        if (ch == '&') {
            if (c + 1 < b && c[1] == '&') { vput(o, "&&"); c += 2; continue; }
            if (print) {
                trimOut(o);
                vput(o, ", ");
                c = skipSp(c + 1, b);
                st->changed = true;
                continue;
            }
            /* `bands & ", " & n`: Texts joined with `+`, a number turned
             * into text first */
            const char *le = c;
            while (le > a && le[-1] == ' ') le--;
            const char *ls = primStart(a, le);
            int lk = ls ? primKind(cx, ls, le) : VK_NONE;
            const char *rs = skipSp(c + 1, b), *re = primEnd(rs, b);
            int rk = primKind(cx, rs, re);
            if (lk == VK_NONE || rk == VK_NONE || lk == VK_BOOL || rk == VK_BOOL) { st->bad = true; return; }
            trimOut(o);
            if (lk != VK_TEXT && le != wrapEnd) {
                size_t ln = (size_t)(le - ls);
                if (o->u < ln || strncmp(o->s + o->u - ln, ls, ln) != 0) { st->bad = true; return; }
                o->u -= ln;
                o->s[o->u] = '\0';
                vputf(o, "%s(%.*s)", lk == VK_INT ? "int_to_text" : "real_to_text", (int)ln, ls);
            }
            vput(o, " + ");
            if (rk != VK_TEXT) {
                vputf(o, "%s(%.*s)", rk == VK_INT ? "int_to_text" : "real_to_text", (int)(re - rs), rs);
                c = wrapEnd = re;
            } else c = rs;
            st->changed = true;
            continue;
        }
        if (ch == '=' && cond && depth == 0) {
            if (c + 1 < b && c[1] == '=') { vput(o, "=="); c += 2; continue; }
            char pv = c > a ? c[-1] : ' ';
            if (pv != '!' && pv != '<' && pv != '>' && pv != '=') {
                vput(o, "==");
                c++;
                st->changed = true;
                continue;
            }
        }
        if (!wordCh(ch) || isdigit((unsigned char)ch) || (c > a && (wordCh(c[-1]) || c[-1] == '.'))) {
            vputn(o, c, 1);
            c++;
            continue;
        }
        const char *we = c;
        while (we < b && wordCh(*we)) we++;
        const char *nx = skipSp(we, b);
        const char *rep = NULL;
        if (spanIs(c, we, "OrElse") || spanIs(c, we, "Or")) rep = "||";
        else if (spanIs(c, we, "AndAlso") || spanIs(c, we, "And")) rep = "&&";
        else if (spanIs(c, we, "Mod")) rep = "%";
        else if (spanIs(c, we, "True")) rep = "true";
        else if (spanIs(c, we, "False")) rep = "false";
        if (rep) {
            vput(o, rep);
            c = we;
            st->changed = true;
            continue;
        }
        if (spanIs(c, we, "Not")) {
            vput(o, "!");
            c = nx;
            st->changed = true;
            continue;
        }
        if (spanIs(c, we, "Then")) {
            if (nx != b && *nx != '{') { st->bad = true; return; }
            trimOut(o);
            vput(o, nx == b ? " {" : " ");
            c = nx;
            st->changed = true;
            continue;
        }
        if ((spanIs(c, we, "Continue") || spanIs(c, we, "Exit")) &&
            (kw(nx, b, "For") || kw(nx, b, "While") || kw(nx, b, "Do"))) {
            vput(o, spanIs(c, we, "Continue") ? "continue" : "break");
            c = nx;
            while (c < b && wordCh(*c)) c++;
            st->changed = true;
            continue;
        }
        if (spanIs(c, we, "ByVal")) { c = nx; st->changed = true; continue; }
        if (spanIs(c, we, "ByRef")) { st->bad = true; return; }
        if (spanIs(c, we, "As") || spanIs(c, we, "New")) {
            bool isNew = spanIs(c, we, "New");
            const char *te = typeEnd(nx, b), *ta = nx, *tb = te;
            trimSp(&ta, &tb);
            VT t;
            bool nw;
            char tt[80];
            if (ta >= tb || !vbType(ta, tb, &t, &nw)) { st->bad = true; return; }
            if (isNew) {
                const char *d = defaultOf(t);
                if (!d) { st->bad = true; return; }
                vput(o, d);
            } else {
                if (!typeText(t, tt, sizeof(tt))) { st->bad = true; return; }
                trimOut(o);
                vputf(o, o->u && o->s[o->u - 1] == ')' ? " -> %s" : ": %s", tt);
                /* `As New List(Of String)`: the type, and its first value */
                if (nw) {
                    const char *d = defaultOf(t);
                    if (!d || tb >= b || *skipSp(tb, b) != ';') { st->bad = true; return; }
                    vputf(o, " = %s", d);
                }
            }
            c = tb;
            st->changed = true;
            continue;
        }
        if ((spanIs(c, we, "Integer") || spanIs(c, we, "Int32") || spanIs(c, we, "Long") ||
             spanIs(c, we, "Double") || spanIs(c, we, "Decimal") || spanIs(c, we, "Single")) && we < b &&
            *we == '.' && kw(we + 1, b, "TryParse")) {
            /* `Integer.TryParse(t, d)`: the parse declares `d` and `dOk` */
            bool isInt = spanIs(c, we, "Integer") || spanIs(c, we, "Int32") || spanIs(c, we, "Long");
            const char *q = we + 1 + 8;
            const char *qe = q < b && *q == '(' ? closeOf(q, b) : NULL;
            const char *pa[3], *pb[3];
            if (!qe || splitArgs(q + 1, qe, pa, pb, 3) != 2 || !isIdent(pa[1], pb[1])) { st->bad = true; return; }
            VVar *v = findV(cx, pa[1], pb[1]);
            if (v && v->fn) { st->bad = true; return; }
            char vn[40], arg[300], pre[500];
            snprintf(vn, sizeof(vn), "%.*s", (int)(pb[1] - pa[1]), pa[1]);
            if (!rsInto(cx, pa[0], pb[0], arg, sizeof(arg), st, false)) { st->bad = true; return; }
            bool declare = !v || v->tryDel || (!v->dimLine && v->t.k == VK_NONE);
            if (declare)
                snprintf(pre, sizeof(pre), "let (%s, %sOk) = %s(%s); ", vn, vn,
                         isInt ? "try_parse_int" : "try_parse_real", arg);
            else
                snprintf(pre, sizeof(pre), "let (%sValue, %sOk) = %s(%s); %s = %sValue; ", vn, vn,
                         isInt ? "try_parse_int" : "try_parse_real", arg, vn, vn);
            if (!pushPre(cx, pre)) { st->bad = true; return; }
            vputf(o, "%sOk", vn);
            if (!cx->nTry) {
                cx->nTry = true;
                snprintf(cx->tryV, sizeof(cx->tryV), "%s", vn);
                snprintf(cx->tryFn, sizeof(cx->tryFn), "%s", isInt ? "try_parse_int" : "try_parse_real");
            }
            c = qe + 1;
            st->changed = true;
            continue;
        }
        if (spanIs(c, we, "Math") && we < b && *we == '.' && (kw(we + 1, b, "Max") || kw(we + 1, b, "Min"))) {
            vput(o, kw(we + 1, b, "Max") ? "max" : "min");
            c = we + 4;
            st->changed = true;
            continue;
        }
        if (spanIs(c, we, "String") && we < b && *we == '.' && kw(we + 1, b, "Join")) {
            const char *q = we + 5;
            const char *qe = q < b && *q == '(' ? closeOf(q, b) : NULL;
            const char *pa[3], *pb[3];
            char x[300], y[300];
            if (!qe || splitArgs(q + 1, qe, pa, pb, 3) != 2 || !rsInto(cx, pa[0], pb[0], x, sizeof(x), st, false) ||
                !rsInto(cx, pa[1], pb[1], y, sizeof(y), st, false)) {
                st->bad = true;
                return;
            }
            vputf(o, "join(%s, %s)", y, x);
            c = qe + 1;
            st->changed = true;
            continue;
        }
        if ((spanIs(c, we, "println") || spanIs(c, we, "print")) && we < b && *we == '(') {
            const char *qe = closeOf(we, b);
            if (!qe) { st->bad = true; return; }
            vputn(o, c, (size_t)(we - c));
            vput(o, "(");
            rsSpan(cx, we + 1, qe, o, st, false, true);
            vput(o, ")");
            c = qe + 1;
            continue;
        }
        if (nx < b && *nx == '(' && nx == we) {
            VVar *fv = findV(cx, c, we);
            size_t i;
            for (i = 0; i < sizeof(kLibCalls) / sizeof(kLibCalls[0]); i++)
                if (spanIs(c, we, kLibCalls[i].vb)) break;
            if (i < sizeof(kLibCalls) / sizeof(kLibCalls[0]) && !(fv && fv->fn)) {
                vput(o, kLibCalls[i].ae);
                c = we;
                st->changed = true;
                continue;
            }
        }
        const char *me = rsMember(cx, c, b, o, st);
        if (me) {
            c = me;
            continue;
        }
        vputn(o, c, (size_t)(we - c));
        c = we;
    }
}

/* line l, Aether's in form, with the Visual Basic it still holds in
 * Aether's words; false when it holds none, or what it holds is not this
 * file's to write */
static bool resid(VCtx *cx, int l, char *out, size_t n) {
    VLine *L = &cx->L[l];
    out[0] = '\0';
    if (L->kind != VL_AETH || !L->a || L->a >= L->b) return false;
    const char *a = L->a, *b = L->b;
    if (a + 1 < b && a[0] == '/' && a[1] == '/') return false;
    cx->preU = 0;
    cx->pre[0] = '\0';
    char body[900];
    VBuf o = { body, sizeof(body), 0, true };
    body[0] = '\0';
    RState st = { false, false };
    bool cond = kw(a, b, "if") || kw(a, b, "loop") || kw(a, b, "while") ||
                (*a == '}' && kw(skipSp(a + 1, b), b, "else"));
    const char *h = rsLoopHead(cx, a, b, &o, &st);
    if (h) a = h;
    else if (kw(a, b, "while")) {
        vput(&o, "loop");
        a += 5;
        st.changed = true;
    }
    rsSpan(cx, a, b, &o, &st, cond, false);
    if (!o.ok || st.bad || !st.changed) return false;
    if (cx->preU && *L->a == '}') return false;
    int w = snprintf(out, n, "%s%s", cx->pre, body);
    return w > 0 && (size_t)w < n;
}

/* ---- names and the plan ---- */

static bool usesName(VLine *L, const char *name) {
    size_t n = strlen(name);
    if (!L->a) return false;
    for (const char *c = L->a; c + n <= L->b; c++)
        if (strncasecmp(c, name, n) == 0 && (c == L->a || !wordCh(c[-1])) && (c + n == L->b || !wordCh(c[n])))
            return true;
    return false;
}

/* the `Sub` or `Function` around line u, or 0 */
static int subOf(VCtx *cx, int u) {
    for (int x = cx->L[u].parent; x; x = cx->L[x].parent)
        if (cx->L[x].kind == VL_SUB || (cx->L[x].kind == VL_AETH && kw(cx->L[x].a, cx->L[x].b, "fn"))) return x;
    return 0;
}

/* line u is inside the block opened at p (p 0: the whole program) */
static bool within(VCtx *cx, int u, int p) {
    if (p == 0) return true;
    for (int x = cx->L[u].parent; x; x = cx->L[x].parent)
        if (x == p) return true;
    return false;
}

/* the kind of an item of an Aether list: `xs`, `sorted(xs)`, `keys(m)`,
 * `sorted(keys(m))`, `0..n` */
static int aethElemKind(VCtx *cx, const char *a, const char *b) {
    trimSp(&a, &b);
    if (spanStr(a, b, "..")) return VK_INT;
    while (b - a > 8 && (kw(a, b, "sorted") || kw(a, b, "reversed")) && b[-1] == ')') {
        a = skipSp(a + (kw(a, b, "sorted") ? 6 : 8), b);
        if (a >= b || *a != '(') return VK_NONE;
        a++;
        b--;
        trimSp(&a, &b);
    }
    bool k = kw(a, b, "keys"), vals = kw(a, b, "values");
    if ((k || vals) && b[-1] == ')') {
        a = skipSp(a + (k ? 4 : 6), b);
        if (a >= b || *a != '(') return VK_NONE;
        a++;
        b--;
        trimSp(&a, &b);
        VVar *m = isIdent(a, b) ? findV(cx, a, b) : NULL;
        return m && m->t.shape == VS_MAP ? (k ? m->t.kk : m->t.k) : VK_NONE;
    }
    VVar *v = isIdent(a, b) ? findV(cx, a, b) : NULL;
    return v && v->t.shape == VS_LIST ? v->t.k : VK_NONE;
}

static void names(VCtx *cx) {
    char scratch[900];
    for (int l = 1; l <= cx->n; l++) {
        VLine *L = &cx->L[l];
        const char *a = L->a, *b = L->b;
        switch (L->kind) {
        case VL_SUB: {
            bool fn = kw(a, b, "Function");
            const char *p = skipSp(a + (fn ? 8 : 3), b), *ne = p;
            while (ne < b && wordCh(*ne)) ne++;
            VVar *v = addV(cx, p, ne);
            if (!v) break;
            v->fn = true;
            if (fn) {
                const char *pe = ne < b && *ne == '(' ? closeOf(ne, b) : NULL;
                const char *rest = pe ? skipSp(pe + 1, b) : skipSp(ne, b);
                bool nw;
                if (kw(rest, b, "As")) vbType(rest + 2, b, &v->t, &nw);
            }
            /* its parameters */
            if (ne < b && *ne == '(') {
                const char *pe = closeOf(ne, b);
                const char *pa[12], *pb[12];
                int n = pe ? splitArgs(ne + 1, pe, pa, pb, 12) : -1;
                for (int i = 0; i < n; i++) {
                    const char *x = pa[i], *y = pb[i];
                    if (kw(x, y, "ByVal") || kw(x, y, "ByRef")) x = skipSp(x + 5, y);
                    const char *as = topWord(x, y, "As");
                    if (!as) continue;
                    const char *xe = as;
                    trimSp(&x, &xe);
                    bool arr = xe - x > 2 && xe[-1] == ')';
                    if (arr) xe -= 2;
                    VVar *pv = addV(cx, x, xe);
                    bool nw;
                    if (pv && vbType(as + 2, y, &pv->t, &nw) && arr) pv->t.shape = VS_LIST;
                }
            }
            break;
        }
        case VL_DIM: {
            DimItem it[8];
            const char *ea, *eb;
            int n = dimItems(a, b, it, 8, &ea, &eb);
            for (int i = 0; i < n; i++) {
                VVar *v = addV(cx, it[i].na, it[i].nb);
                if (!v) continue;
                v->dimLine = l;
                v->dimBare = !ea && n == 1;
                if (it[i].hasT) v->t = it[i].t;
                else if (ea) {
                    VBuf sb = { scratch, sizeof(scratch), 0, true };
                    cx->preU = 0;
                    xlExpr(cx, ea, eb, &sb, &v->t);
                }
            }
            break;
        }
        case VL_FOREACH: {
            const char *p = skipSp(skipSp(a + 3, b) + 4, b);
            const char *in = topWord(p, b, "In");
            if (!in) break;
            const char *va = p, *vb = in;
            const char *as = topWord(va, vb, "As");
            if (as) vb = as;
            trimSp(&va, &vb);
            VVar *v = addV(cx, va, vb);
            if (!v) break;
            bool nw;
            if (as && vbType(as + 2, in, &v->t, &nw)) break;
            VT t;
            VBuf sb = { scratch, sizeof(scratch), 0, true };
            cx->preU = 0;
            if (xlExpr(cx, in + 2, b, &sb, &t) && t.shape == VS_LIST) {
                v->t.k = t.k;
                v->t.shape = VS_SCALAR;
            }
            break;
        }
        case VL_FOR: {
            const char *p = skipSp(a + 3, b);
            char op;
            const char *eq = assignAt(p, b, &op);
            if (!eq) break;
            const char *va = p, *vb = eq;
            const char *as = topWord(va, vb, "As");
            if (as) vb = as;
            trimSp(&va, &vb);
            VVar *v = addV(cx, va, vb);
            if (v && v->t.k == VK_NONE) v->t.k = VK_INT;
            break;
        }
        case VL_AETH: {
            /* `let x: T = ...`, `let (d, dOk) = try_parse_int(...)`, `fn f(` */
            if (kw(a, b, "let")) {
                const char *p = skipSp(a + 3, b);
                if (p < b && *p == '(') {
                    const char *q = closeOf(p, b);
                    const char *pa[2], *pb[2];
                    if (!q || splitArgs(p + 1, q, pa, pb, 2) != 2) break;
                    VVar *v = addV(cx, pa[0], pb[0]), *ok = addV(cx, pa[1], pb[1]);
                    bool real = spanStr(q, b, "try_parse_real") != NULL;
                    if (v) v->t.k = real ? VK_REAL : VK_INT;
                    if (ok) ok->t.k = VK_BOOL;
                    break;
                }
                const char *ne = p;
                while (ne < b && wordCh(*ne)) ne++;
                const char *c = skipSp(ne, b);
                VVar *v = addV(cx, p, ne);
                bool asT = kw(c, b, "As");
                if (!v || c >= b || (*c != ':' && !asT)) break;
                const char *eq = asT ? c + 2 : c + 1;
                int d = 0;
                while (eq < b && !(*eq == '=' && d == 0) && *eq != ';') {
                    if (*eq == '[' || *eq == '(') d++;
                    else if (*eq == ']' || *eq == ')') d--;
                    eq++;
                }
                bool nw;
                if (asT) vbType(skipSp(c + 2, eq), eq, &v->t, &nw);
                else aethType(c + 1, eq, &v->t);
                /* `let d: Int = 0;`: a parse after it may declare `d` instead */
                v->dimLine = l;
                const char *va = eq < b && *eq == '=' ? eq + 1 : b, *vb = b;
                while (vb > va && (vb[-1] == ';' || vb[-1] == ' ')) vb--;
                va = skipSp(va, vb);
                v->dimBare = va >= vb || spanIs(va, vb, "0") || spanIs(va, vb, "0.0") || spanIs(va, vb, "\"\"") ||
                             spanIs(va, vb, "false");
            } else if (kw(a, b, "for") || kw(a, b, "For")) {
                /* `for k As String In E {`, Visual Basic's loop in Aether's form */
                const char *p = skipSp(a + 3, b);
                if (kw(p, b, "Each")) p = skipSp(p + 4, b);
                const char *ne = p;
                while (ne < b && wordCh(*ne)) ne++;
                const char *r = skipSp(ne, b);
                const char *in = topWord(r, b, "In");
                if (!in) in = topWord(r, b, "in");
                bool nw;
                if (!in && ne > p && topWord(r, b, "To")) {
                    /* `for i = 0 To n - 1 {` */
                    VVar *iv = addV(cx, p, ne);
                    if (iv) iv->t.k = VK_INT;
                    break;
                }
                VVar *v = ne > p && in ? addV(cx, p, ne) : NULL;
                if (!v) break;
                if (kw(r, b, "As") && vbType(skipSp(r + 2, in), in, &v->t, &nw)) break;
                if (topWord(in, b, "To")) { v->t.k = VK_INT; break; }
                const char *ea = skipSp(in + 2, b), *eb = b;
                if (eb > ea && eb[-1] == '{') eb--;
                trimSp(&ea, &eb);
                v->t.k = aethElemKind(cx, ea, eb);
            } else if (kw(a, b, "fn")) {
                const char *p = skipSp(a + 2, b), *ne = p;
                while (ne < b && wordCh(*ne)) ne++;
                VVar *v = addV(cx, p, ne);
                if (v) v->fn = true;
                /* `fn Mean(total: Real, n: Int) -> Real {`: its parameters, and
                 * what it gives */
                const char *pe = ne < b && *ne == '(' ? closeOf(ne, b) : NULL;
                if (!pe) break;
                const char *pa[12], *pb[12];
                int n = splitArgs(ne + 1, pe, pa, pb, 12);
                for (int i = 0; i < n; i++) {
                    const char *x = pa[i], *y = pb[i], *col = x;
                    while (col < y && *col != ':') col++;
                    if (col >= y) continue;
                    const char *xe = col;
                    trimSp(&x, &xe);
                    VVar *pv = addV(cx, x, xe);
                    if (pv) aethType(skipSp(col + 1, y), y, &pv->t);
                }
                const char *ar = skipSp(pe + 1, b);
                if (v && ar + 1 < b && ar[0] == '-' && ar[1] == '>') {
                    const char *ta = skipSp(ar + 2, b), *tb = b;
                    if (tb > ta && tb[-1] == '{') tb--;
                    trimSp(&ta, &tb);
                    aethType(ta, tb, &v->t);
                }
            } else if (kw(a, b, "loop")) {
                const char *p = skipSp(a + 4, b), *ne = p;
                while (ne < b && wordCh(*ne)) ne++;
                const char *in = skipSp(ne, b);
                if (!kw(in, b, "in")) break;
                VVar *v = addV(cx, p, ne);
                const char *ea = skipSp(in + 2, b), *eb = b;
                if (eb > ea && eb[-1] == '{') eb--;
                trimSp(&ea, &eb);
                /* `loop i in 1 To n {`, Visual Basic's range */
                if (v) v->t.k = topWord(ea, eb, "To") ? VK_INT : aethElemKind(cx, ea, eb);
            }
            break;
        }
        default: break;
        }
    }
    /* `Integer.TryParse(t, d)`: its `Dim d As Integer` goes when every use of
     * `d` is at the parse or after it, inside the parse's block */
    for (int l = 1; l <= cx->n; l++) {
        VLine *L = &cx->L[l];
        if (L->kind == VL_BLANK || L->kind == VL_COMMENT || !L->a) continue;
        /* an Aether `if` or statement that still holds the parse */
        if (L->kind == VL_AETH && (*L->a == '}' || kw(L->a, L->b, "let") || kw(L->a, L->b, "fn"))) continue;
        const char *tp = spanStr(L->a, L->b, ".TryParse(");
        if (!tp) continue;
        const char *q = tp + 9;
        const char *qe = closeOf(q, L->b);
        const char *pa[3], *pb[3];
        if (!qe || splitArgs(q + 1, qe, pa, pb, 3) != 2 || !isIdent(pa[1], pb[1])) continue;
        VVar *v = findV(cx, pa[1], pb[1]);
        if (!v || !v->dimLine || !v->dimBare || v->dimLine >= l || v->tryLine) continue;
        if (L->kind != VL_IF && L->kind != VL_IFONE && L->kind != VL_STMT && L->kind != VL_AETH) continue;
        int scope = L->parent, sub = subOf(cx, l);
        if (subOf(cx, v->dimLine) != sub) continue;
        bool ok = true;
        for (int u = 1; u <= cx->n && ok; u++) {
            if (u == v->dimLine || u == l || !usesName(&cx->L[u], v->name)) continue;
            if (cx->L[u].kind == VL_COMMENT || subOf(cx, u) != sub || u == sub) continue;
            if (u < l || !within(cx, u, scope)) ok = false;
        }
        if (!ok) continue;
        v->tryLine = l;
        v->tryDel = true;
    }
}

/* ---- the hint ---- */

enum {
    VF_COMMENT = 1, VF_DIM = 2, VF_LOOP = 4, VF_IF = 8, VF_END = 16, VF_OPS = 32, VF_CONT = 64,
    VF_INDEX = 128, VF_METHOD = 256, VF_WRITE = 512, VF_STMT = 1024, VF_SELECT = 2048
};

static unsigned formsOf(VCtx *cx, int l) {
    VLine *L = &cx->L[l];
    unsigned f = 0;
    switch (L->kind) {
    case VL_COMMENT: f |= VF_COMMENT; break;
    case VL_DIM: f |= VF_DIM; break;
    case VL_FOREACH: case VL_FOR: case VL_WHILE: f |= VF_LOOP; break;
    case VL_IF: case VL_ELSEIF: case VL_ELSE: case VL_IFONE: f |= VF_IF; break;
    case VL_ENDIF: case VL_NEXT: case VL_ENDSUB: case VL_ENDWHILE: f |= VF_END; break;
    case VL_CONTINUE: case VL_EXIT: f |= VF_CONT; break;
    case VL_SELECT: case VL_CASE: case VL_ENDSELECT: f |= VF_SELECT; break;
    case VL_STMT: f |= VF_STMT; break;
    default: break;
    }
    if (!L->a) return f;
    if (topWord(L->a, L->b, "OrElse") || topWord(L->a, L->b, "AndAlso") || topWord(L->a, L->b, "Not") ||
        spanStr(L->a, L->b, "<>"))
        f |= VF_OPS;
    if (spanStr(L->a, L->b, "Console.Write")) f |= VF_WRITE;
    static const char *const meth[] = { ".ContainsKey(", ".Add(", ".Contains(", ".Sort(" };
    for (size_t i = 0; i < sizeof(meth) / sizeof(meth[0]); i++)
        if (spanStr(L->a, L->b, meth[i])) f |= VF_METHOD;
    /* `xs(i)` on a list or a map */
    for (const char *p = L->a; p < L->b; p++) {
        if (*p != '(' || p == L->a || !wordCh(p[-1])) continue;
        const char *na = p;
        while (na > L->a && wordCh(na[-1])) na--;
        if (na > L->a && na[-1] == '.') continue;
        VVar *v = findV(cx, na, p);
        if (v && !v->fn && v->t.shape != VS_SCALAR) f |= VF_INDEX;
    }
    return f;
}

static void restNote(VCtx *cx, const bool *told, char *note, size_t n) {
    unsigned forms = 0;
    int count = 0, first = 0, last = 0;
    for (int l = 1; l <= cx->n; l++) {
        if (told[l]) continue;
        VLine *L = &cx->L[l];
        if (L->kind == VL_AETH || L->kind == VL_BLANK) continue;
        /* `skipped += 1` with no `;`: Aether's already */
        char xl[1400];
        if (xlLine(cx, l, xl, sizeof(xl)) == XL_OK && sameCode(L->a, L->b, xl) && !L->ca) continue;
        forms |= formsOf(cx, l);
        count++;
        if (!first) first = l;
        last = l;
    }
    if (count < 2) return;
    const char *items[14];
    int ni = 0;
    if (forms & VF_COMMENT) items[ni++] = "a comment begins with `//`";
    if (forms & VF_DIM) items[ni++] = "`Dim n As Integer = 0` is `let n: Int = 0;`";
    if (forms & VF_LOOP) items[ni++] = "`For Each x As String In xs` is `loop x in xs {`";
    if (forms & VF_IF) items[ni++] = "`If c Then` is `if c {`, and `Else` is `} else {`";
    if (forms & VF_END) items[ni++] = "each `End If`, `Next` and `End Sub` is `}`";
    if (forms & VF_OPS) items[ni++] = "`<>` is `!=`, `=` in a test is `==`, `OrElse` is `||`, `AndAlso` is `&&` and `Not` is `!`";
    if (forms & VF_CONT) items[ni++] = "`Continue For` is `continue;` and `Exit For` is `break;`";
    if (forms & VF_INDEX) items[ni++] = "`xs(i)` and `m(k)` are `xs[i]` and `m[k]`";
    if (forms & VF_METHOD) items[ni++] = "`m.ContainsKey(k)` is `has(m, k)`, `m.Add(k, v)` is `m[k] = v;` and `xs.Add(v)` is `xs = xs + [v];`";
    if (forms & VF_WRITE) items[ni++] = "`Console.WriteLine(a & b)` is `fx { println(a, b); }`";
    if (forms & VF_SELECT)
        items[ni++] = "`Select Case m` with `Case Is < 0` and `Case Else` is `if m < 0 { ... } else { ... }`";
    if (forms & VF_STMT) items[ni++] = "each statement ends with `;`";
    char body[1000];
    size_t bu = (size_t)snprintf(body, sizeof(body), " %d more lines, %d to %d, are still Visual Basic, and the build "
                                 "tells them a few at a time: in Aether, ", count, first, last);
    int shown = 0;
    for (int i = 0; i < ni; i++) {
        size_t il = strlen(items[i]);
        if (bu + 2 + il + 24 > 820 && shown > 0) break;
        bu += (size_t)snprintf(body + bu, sizeof(body) - bu, "%s%s", shown == 0 ? "" : "; ", items[i]);
        shown++;
    }
    if (shown < ni) snprintf(body + bu, sizeof(body) - bu, "; the rest line by line.");
    else snprintf(body + bu, sizeof(body) - bu, ".");
    size_t nl = strlen(note);
    if (nl < n) snprintf(note + nl, n - nl, "%s", body);
}

static void closerWord(VCtx *cx, int e, char *w, size_t n) {
    VLine *E = &cx->L[e];
    snprintf(w, n, "%.*s", (int)(E->b - E->a), E->a);
}

static bool isOpener(int k) {
    return k == VL_SUB || k == VL_FOREACH || k == VL_FOR || k == VL_WHILE || k == VL_IF || k == VL_SELECT;
}

static bool isCloser(int k) {
    return k == VL_ENDSUB || k == VL_NEXT || k == VL_ENDWHILE || k == VL_ENDIF || k == VL_ELSE || k == VL_ELSEIF ||
           k == VL_CASE || k == VL_ENDSELECT;
}

static PSCAL_THREAD_LOCAL char g_vbHint[4000];
static PSCAL_THREAD_LOCAL VCtx g_vcx;

static VCtx *planFor(const char *src) {
    VCtx *cx = &g_vcx;
    if (cx->L) free(cx->L);
    memset(cx, 0, sizeof(*cx));
    cx->src = src;
    hintLinesReset();
    int n = 0;
    while (lineAt(src, n + 1)) n++;
    if (n == 0 || n > 20000) return NULL;
    cx->n = n;
    cx->L = (VLine *)calloc((size_t)n + 2, sizeof(VLine));
    if (!cx->L) return NULL;
    for (int l = 1; l <= n; l++) classify(cx, l);
    blocks(cx);
    names(cx);
    cx->nMap = cx->nList = cx->nTry = cx->nAmp = cx->nJoin = cx->nModule = cx->nFor = false;
    return cx;
}

/* Lines Aether's in form that still hold Visual Basic: the error's line
 * (rl) first, then the rest in order, a `let` a parse there declares
 * deleted with it, then the forms of the lines that are still Visual
 * Basic */
static const char *residHint(VCtx *cx, int rl, const char *lead) {
    static PSCAL_THREAD_LOCAL char texts[10][700];
    int ls[10], nl = 0, more = 0, firstMore = 0;
    size_t total = 0;
    char rx[900];
    if (!resid(cx, rl, texts[0], sizeof(texts[0]))) return NULL;
    ls[nl++] = rl;
    total += strlen(texts[0]);
    for (int l = 1; l <= cx->n; l++) {
        if (l == rl || cx->L[l].kind != VL_AETH || !resid(cx, l, rx, sizeof(rx))) continue;
        if (nl >= 8 || total + strlen(rx) > 1300) {
            if (!more++) firstMore = l;
            continue;
        }
        snprintf(texts[nl], sizeof(texts[nl]), "%s", rx);
        total += strlen(rx);
        ls[nl++] = l;
    }
    /* the notes: what the told lines hold */
    cx->nMap = cx->nList = cx->nTry = cx->nAmp = cx->nJoin = cx->nFor = cx->nModule = false;
    for (int i = 0; i < nl; i++) (void)resid(cx, ls[i], rx, sizeof(rx));
    bool *told = (bool *)calloc((size_t)cx->n + 2, sizeof(bool));
    if (!told) return NULL;
    for (int i = 0; i < nl; i++) told[ls[i]] = true;
    VBuf h = { g_vbHint, sizeof(g_vbHint), 0, true };
    g_vbHint[0] = '\0';
    if (lead) vputf(&h, "%sin Aether line %d is `%s`.", lead, rl, texts[0]);
    else vputf(&h, "this line still holds Visual Basic: in Aether it is `%s`.", texts[0]);
    if (nl == 2) vputf(&h, " Line %d holds Visual Basic too: in Aether it is `%s`.", ls[1], texts[1]);
    else if (nl > 2) {
        vput(&h, " Lines ");
        for (int i = 1; i < nl; i++) vputf(&h, "%s%d", i == 1 ? "" : i == nl - 1 ? " and " : ", ", ls[i]);
        vput(&h, " hold Visual Basic too: in Aether they are ");
        for (int i = 1; i < nl; i++) vputf(&h, "%s`%s`", i == 1 ? "" : i == nl - 1 ? " and " : ", ", texts[i]);
        vput(&h, ".");
    }
    /* `let d: Int = 0;` that a told parse declares */
    for (int i = 0; i < cx->nv; i++) {
        VVar *v = &cx->v[i];
        if (!v->tryDel || !v->tryLine || !told[v->tryLine] || !v->dimLine) continue;
        vputf(&h, " Delete line %d: `let (%s, %sOk)` on line %d declares `%s`.", v->dimLine, v->name, v->name,
              v->tryLine, v->name);
        told[v->dimLine] = true;
    }
    /* `loop i in 0..length(xs) - 1 {`: Visual Basic's `To n - 1` carried
     * over, unless the loop reads `i + 1` (round 1297) */
    for (int l = 1; l <= cx->n; l++) {
        VLine *V = &cx->L[l];
        if (V->kind != VL_AETH || !kw(V->a, V->b, "loop") || V->b[-1] != '{' || !V->closer) continue;
        const char *dd = spanStr(V->a, V->b, "..");
        if (!dd) continue;
        const char *ea = dd + 2, *eb = V->b - 1, *fa = dd;
        trimSp(&ea, &eb);
        bool m1;
        const char *bnd = minusOneEnd(ea, eb, &m1);
        if (!m1 || !kw(ea, bnd, "length") || bnd[-1] != ')') continue;
        const char *p = skipSp(V->a + 4, V->b), *ne = p;
        while (ne < V->b && wordCh(*ne)) ne++;
        const char *in = skipSp(ne, V->b);
        if (ne == p || !kw(in, V->b, "in")) continue;
        const char *sa = skipSp(in + 2, V->b);
        while (fa > sa && fa[-1] == ' ') fa--;
        bool next = false;
        for (int u = l + 1; u < V->closer && !next; u++) {
            VLine *U = &cx->L[u];
            for (const char *c = U->a; c && c + (ne - p) < U->b && !next; c++) {
                if (strncmp(c, p, (size_t)(ne - p)) != 0 || (c > U->a && wordCh(c[-1])) || wordCh(c[ne - p])) continue;
                const char *q = skipSp(c + (ne - p), U->b);
                next = q < U->b && *q == '+';
            }
        }
        if (next) continue;
        vputf(&h, " Line %d's `%.*s..%.*s` leaves out the last item: `..` already stops before its end, so "
                  "`%.*s..%.*s` takes every one.", l, (int)(fa - sa), sa, (int)(eb - ea), ea, (int)(fa - sa), sa,
              (int)(bnd - ea), ea);
        break;
    }
    if (more == 1) vputf(&h, " Line %d holds Visual Basic as well.", firstMore);
    else if (more > 1) vputf(&h, " %d more lines hold Visual Basic as well, the first on line %d.", more, firstMore);
    if (cx->nTry)
        vputf(&h, " `%s(t)` gives the number and whether `t` was one: `%sOk` is what `TryParse` returned.",
              cx->tryFn, cx->tryV);
    char note[1100] = "";
    restNote(cx, told, note, sizeof(note));
    vput(&h, note);
    free(told);
    return h.ok ? g_vbHint : NULL;
}

typedef struct {
    int line;
    char text[700];
    bool del;
    int closer;
    bool closerDel;
} Told;

static const char *vbHint(int line, const char *lead) {
    const char *src = aetherGetLastSource();
    if (!src || line < 1) return NULL;
    if (!aetherLooksLikeVb(src)) return NULL;
    VCtx *cx = planFor(src);
    if (!cx || line > cx->n) return NULL;
    char xl[1400];
    /* a line Aether's in form that still holds Visual Basic, or the one
     * before it (the parser can stop a line late) */
    for (int l = line, back = 0; l >= 1 && back < 2; l--) {
        if (cx->L[l].kind == VL_BLANK) continue;
        back++;
        if (cx->L[l].kind != VL_AETH) break;
        if (resid(cx, l, xl, sizeof(xl))) return residHint(cx, l, lead);
    }
    int target = line;
    if (xlChanged(cx, line, xl, sizeof(xl)) == XL_FAIL) {
        /* the parser can stop a line late: the code line before it */
        target = 0;
        for (int l = line - 1; l >= 1 && l >= line - 2; l--) {
            if (cx->L[l].kind == VL_BLANK) continue;
            if (xlChanged(cx, l, xl, sizeof(xl)) != XL_FAIL) target = l;
            break;
        }
        if (!target) return NULL;
    }
    /* a block's end: its opener, when that is still Visual Basic */
    if (isCloser(cx->L[target].kind) && cx->L[target].opener) {
        int op = cx->L[target].opener;
        if (xlChanged(cx, op, xl, sizeof(xl)) != XL_FAIL) target = op;
    }
    /* the lines just above that are still Visual Basic: told first */
    for (int back = 0; back < 3; back++) {
        int l = target - 1;
        while (l >= 1 && cx->L[l].kind == VL_BLANK) l--;
        if (l < 1 || isCloser(cx->L[l].kind) || cx->L[l].kind == VL_ENDMODULE) break;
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
        VLine *L = &cx->L[l];
        if (L->kind == VL_BLANK || L->kind == VL_AETH) continue;
        /* a block's end whose opener is still Visual Basic, and not told: stop */
        if (l > target && (isCloser(L->kind) || L->kind == VL_ENDMODULE) && !told[L->opener] &&
            cx->L[L->opener].kind != VL_AETH)
            break;
        int nTold = 0;
        for (int i = 0; i < ni; i++)
            if (!items[i].del) nTold++;
        if (l > target && nTold >= 6 && l > line) break;
        if (l > target && nTold >= 8) break;
        XlRes lr = xlChanged(cx, l, xl, sizeof(xl));
        if (lr == XL_FAIL) {
            if (l == target) break;
            continue;
        }
        /* a `Dim` its parse declares goes with the parse's line, not before it */
        if (lr == XL_DELETE && L->kind == VL_DIM) continue;
        if (total + strlen(xl) > 1500 && ni > 0) break;
        Told *t = &items[ni];
        memset(t, 0, sizeof(*t));
        t->line = l;
        t->del = lr == XL_DELETE;
        snprintf(t->text, sizeof(t->text), "%s", xl);
        total += strlen(xl);
        told[l] = true;
        ni++;
        /* a `Select Case`'s `Case` lines, told with it; the first takes its
         * `End Select` */
        if (L->kind == VL_SELECT) {
            bool firstCase = true;
            for (int m = l + 1; m <= cx->n && ni < 12 && (!L->closer || m < L->closer); m++) {
                if (cx->L[m].opener != l || cx->L[m].kind != VL_CASE || told[m]) continue;
                char cx2[700];
                if (xlChanged(cx, m, cx2, sizeof(cx2)) != XL_OK) break;
                Told *u = &items[ni++];
                memset(u, 0, sizeof(*u));
                u->line = m;
                snprintf(u->text, sizeof(u->text), "%s", cx2);
                total += strlen(cx2);
                told[m] = true;
                if (firstCase && L->closer && cx->L[L->closer].kind != VL_AETH) {
                    u->closer = L->closer;
                    told[L->closer] = true;
                }
                firstCase = false;
            }
        }
        /* its end, told with it */
        else if ((isOpener(L->kind) || L->kind == VL_MODULE) && L->closer && cx->L[L->closer].kind != VL_AETH) {
            t->closer = L->closer;
            t->closerDel = L->kind == VL_MODULE;
            told[L->closer] = true;
        }
        /* an `If`'s `Else`, told with it */
        if (L->kind == VL_IF && L->closer)
            for (int m = l + 1; m < L->closer && ni < 12; m++) {
                if (cx->L[m].opener != l || cx->L[m].kind != VL_ELSE || told[m]) continue;
                Told *u = &items[ni++];
                memset(u, 0, sizeof(*u));
                u->line = m;
                snprintf(u->text, sizeof(u->text), "} else {");
                told[m] = true;
            }
        /* `Dim d As Integer` that the parse on line l declares */
        for (int i = 0; i < cx->nv && ni < 12; i++) {
            VVar *v = &cx->v[i];
            if (!v->tryDel || v->tryLine != l || told[v->dimLine]) continue;
            Told *u = &items[ni++];
            memset(u, 0, sizeof(*u));
            u->line = v->dimLine;
            u->del = true;
            told[v->dimLine] = true;
        }
    }
    /* in line order */
    for (int i = 1; i < ni; i++)
        for (int j = i; j > 0 && items[j].line < items[j - 1].line; j--) {
            Told t = items[j];
            items[j] = items[j - 1];
            items[j - 1] = t;
        }
    if (ni == 0) { free(told); return NULL; }
    /* the parse's notes: what the told lines hold (the walk above set them) */
    cx->nMap = cx->nList = cx->nTry = cx->nAmp = cx->nJoin = cx->nFor = false;
    cx->nModule = false;
    for (int i = 0; i < ni; i++) {
        char tmp[1400];
        (void)xlLine(cx, items[i].line, tmp, sizeof(tmp));
    }
    VBuf h = { g_vbHint, sizeof(g_vbHint), 0, true };
    g_vbHint[0] = '\0';
    if (lead) vput(&h, lead);
    int fi = 0;
    while (fi < ni && items[fi].del) fi++;
    if (fi < ni) {
        Told *t = &items[fi];
        if (t->line == line && !lead) vputf(&h, "this is Visual Basic: in Aether the line is `%s`.", t->text);
        else vputf(&h, "%sin Aether line %d is `%s`.", lead ? "" : "this is Visual Basic: ", t->line, t->text);
        if (t->closer) {
            char w[80];
            closerWord(cx, t->closer, w, sizeof(w));
            vputf(&h, " Its `%s`, line %d, becomes `}`.", w, t->closer);
        }
    } else {
        vput(&h, "this is Visual Basic:");
    }
    int rest[12], nr = 0;
    for (int i = 0; i < ni; i++)
        if (i != fi && !items[i].del) rest[nr++] = i;
    if (nr == 1) {
        Told *t = &items[rest[0]];
        vputf(&h, " Line %d is Visual Basic too: in Aether it is `%s`", t->line, t->text);
        if (t->closer) {
            char w[80];
            closerWord(cx, t->closer, w, sizeof(w));
            vputf(&h, " (its `%s`, line %d, `}`)", w, t->closer);
        }
        vput(&h, ".");
    } else if (nr > 1) {
        vput(&h, " Lines ");
        for (int i = 0; i < nr; i++) vputf(&h, "%s%d", i == 0 ? "" : i == nr - 1 ? " and " : ", ", items[rest[i]].line);
        vput(&h, " are Visual Basic too: in Aether they are ");
        for (int i = 0; i < nr; i++) {
            Told *t = &items[rest[i]];
            vputf(&h, "%s`%s`", i == 0 ? "" : i == nr - 1 ? " and " : ", ", t->text);
            if (t->closer) {
                char w[80];
                closerWord(cx, t->closer, w, sizeof(w));
                vputf(&h, " (its `%s`, line %d, `}`)", w, t->closer);
            }
        }
        vput(&h, ".");
    }
    int dels[24], nd = 0;
    bool mod = false, imp = false, tryDim = false, sel = false;
    char tryMsg[160] = "";
    for (int i = 0; i < cx->nv && !tryMsg[0]; i++) {
        VVar *v = &cx->v[i];
        if (!v->tryDel) continue;
        for (int j = 0; j < ni; j++)
            if (items[j].del && items[j].line == v->dimLine)
                snprintf(tryMsg, sizeof(tryMsg), " `let (%s, %sOk)` on line %d declares `%s`;", v->name, v->name,
                         v->tryLine, v->name);
    }
    for (int i = 0; i < ni && nd < 22; i++) {
        if (items[i].del) {
            dels[nd++] = items[i].line;
            int k = cx->L[items[i].line].kind;
            mod |= k == VL_MODULE;
            imp |= k == VL_IMPORTS;
            tryDim |= k == VL_DIM || k == VL_AETH;
            sel |= k == VL_SELECT;
        }
        if (items[i].closer && items[i].closerDel) dels[nd++] = items[i].closer;
    }
    for (int i = 1; i < nd; i++)
        for (int j = i; j > 0 && dels[j] < dels[j - 1]; j--) {
            int t = dels[j];
            dels[j] = dels[j - 1];
            dels[j - 1] = t;
        }
    if (nd) {
        vput(&h, nd == 1 ? " Delete line " : " Delete lines ");
        for (int i = 0; i < nd; i++) vputf(&h, "%s%d", i == 0 ? "" : i == nd - 1 ? " and " : ", ", dels[i]);
        vputf(&h, ":%s%s%s%s", mod ? " Aether has no `Module`: `fn main()` is the program;" : "",
              imp ? " Aether imports nothing for these;" : "", tryDim ? tryMsg : "",
              sel ? " Aether has no `Select Case`: its `Case` lines are an `if` chain;" : "");
        if (h.ok && h.u && h.s[h.u - 1] == ';') h.s[h.u - 1] = '.';
    }
    /* notes */
    if (cx->nMap) {
        char *bar = strchr(cx->mapTxt, '|');
        if (bar) {
            *bar = '\0';
            vputf(&h, " A `%s` is a `%s`: `m[k]` reads and sets it, and `has(m, k)` is `ContainsKey`.", cx->mapTxt,
                  bar + 1);
        }
    }
    if (cx->nList) vputf(&h, " An Aether list grows as it is given items: `%s.Add(v)` is `%s = %s + [v];`.",
                         cx->listTxt, cx->listTxt, cx->listTxt);
    if (cx->nTry)
        vputf(&h, " `%s(t)` gives the number and whether `t` was one: `%sOk` is what `TryParse` returned.",
              cx->tryFn, cx->tryV);
    if (cx->nAmp && cx->nJoin)
        vput(&h, " `println` takes the pieces `&` joined, separated by commas; elsewhere a `Text` is joined with `+`, "
                 "a number turned into text by `int_to_text` first.");
    else if (cx->nAmp) vput(&h, " `println` takes the pieces `&` joined, separated by commas.");
    else if (cx->nJoin) vput(&h, " A `Text` is joined with `+`, a number turned into text by `int_to_text` first.");
    if (cx->nFor) vputf(&h, " `%s` gives the map's keys in order.", cx->forTxt);
    char note[1100] = "";
    restNote(cx, told, note, sizeof(note));
    vput(&h, note);
    free(told);
    return h.ok ? g_vbHint : NULL;
}

const char *aetherVbLineHint(int line) { return vbHint(line, NULL); }

/* SCOPE-001 on a name the program uses on a line that is still Visual Basic */
const char *aetherVbNameHint(const char *ident) {
    const char *src = aetherGetLastSource();
    size_t L = ident ? strlen(ident) : 0;
    if (!src || L == 0 || L > 40 || !aetherLooksLikeVb(src)) return NULL;
    VCtx *cx = planFor(src);
    if (!cx) return NULL;
    char xl[1400];
    for (int l = 1; l <= cx->n; l++) {
        VLine *V = &cx->L[l];
        if (V->kind == VL_AETH || V->kind == VL_BLANK || V->kind == VL_COMMENT) continue;
        if (!usesName(V, ident)) continue;
        if (xlChanged(cx, l, xl, sizeof(xl)) == XL_FAIL) continue;
        char lead[120];
        snprintf(lead, sizeof(lead), "`%s` is on line %d, which is still Visual Basic: ", ident, l);
        return vbHint(l, lead);
    }
    for (int l = 1; l <= cx->n; l++) {
        VLine *V = &cx->L[l];
        if (V->kind != VL_AETH || !usesName(V, ident) || !resid(cx, l, xl, sizeof(xl))) continue;
        char lead[120];
        snprintf(lead, sizeof(lead), "`%s` is on line %d, which still holds Visual Basic: ", ident, l);
        return residHint(cx, l, lead);
    }
    return NULL;
}
