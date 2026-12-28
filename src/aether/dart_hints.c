/* Dart lines in Aether's words.
 *
 * A hurried model with Dart habits writes `import 'dart:io';`, `void main()
 * {`, `final lines = <String>[ ... ];` over several lines, `final
 * Map<String, List<double>> temps = {};`, `var skipped = 0;`, `for (final
 * line in lines) {`, `line.split(',')`, `double.tryParse(s)` tested `==
 * null`, `temps.putIfAbsent(k, () => []).add(t);`,
 * `temps.keys.toList()..sort()`, `temps[n]!`, `xs.reduce(min)`,
 * `xs.reduce((a, b) => a + b)`, `widest.isEmpty`, `n.compareTo(widest) < 0`
 * and `print('$n: ${xs.length} readings, avg ${avg.toStringAsFixed(1)}');`
 * (a model tester's Dart series, round 877, 2026-12-07). `final lines =
 * <String>[` was told `let lines = <String>[;`, cut short and still Dart, and
 * once mended that way, "less or equal is written `<=`". When the program is
 * plainly Dart, an error on a Dart line is told the line as Aether writes it
 * (a statement over several lines whole, and a short block with its header),
 * and, as for Perl, the first hint ends with the count of the other Dart
 * lines and the Aether form of each Dart form they use.
 *
 * aetherDartLineHint(line) gives that hint, or NULL when the program is not
 * Dart or the line is not one this file knows. */

#include "aether/dart_hints.h"
#include "aether/hint_lines.h"
#include "aether/parser.h"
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
} DaBuf;

static void bputn(DaBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(DaBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bfmt(DaBuf *b, const char *fmt, ...) {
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

static void binit(DaBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = true;
    s[0] = '\0';
}

static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }
static bool identStart(char c) { return isalpha((unsigned char)c) || c == '_'; }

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

static bool spanHas(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    for (const char *c = a; c + wl <= b; c++)
        if (strncmp(c, w, wl) == 0) return true;
    return false;
}

static const char *skipSp(const char *c, const char *b) {
    while (c < b && (*c == ' ' || *c == '\t')) c++;
    return c;
}

static const char *wordEnd(const char *c, const char *b) {
    while (c < b && wordCh(*c)) c++;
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

/* The last top-level `w` in [a, b), outside literals and brackets, or NULL. */
static const char *topLast(const char *a, const char *b, const char *w) {
    int d = 0;
    size_t wl = strlen(w);
    const char *found = NULL;
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(q, b);
        if (le) {
            q = le;
            continue;
        }
        if (d == 0 && (size_t)(b - q) >= wl && strncmp(q, w, wl) == 0) found = q;
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
    }
    return found;
}

/* The code of [a, b) before a `//` comment. */
static const char *codeEnd(const char *a, const char *b) {
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(q, b);
        if (le) {
            q = le;
            continue;
        }
        if (*q == '/' && q + 1 < b && q[1] == '/') return q;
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
/* the line being told: a name's declaration nearest above it is its own */
static PSCAL_THREAD_LOCAL int g_line;
static PSCAL_THREAD_LOCAL char g_daHint[3600];
static PSCAL_THREAD_LOCAL char g_join[4000];

/* ---- telling Dart from the rest ---- */

static bool isImport(const char *a, const char *b) {
    if (!startsWord(a, b, "import")) return false;
    const char *c = skipSp(a + 6, b);
    return startsWith(c, b, "'dart:") || startsWith(c, b, "\"dart:") || startsWith(c, b, "'package:") ||
           startsWith(c, b, "\"package:");
}

/* A typed literal at c, `<String>[` or `<String, int>{`. */
static bool typedLitAt(const char *a, const char *c, const char *b) {
    if (*c != '<' || (c > a && wordCh(c[-1]))) return false;
    return startsWith(c, b, "<String>[") || startsWith(c, b, "<int>[") || startsWith(c, b, "<double>[") ||
           startsWith(c, b, "<bool>[") || startsWith(c, b, "<num>[") || startsWith(c, b, "<String, ");
}

/* A mark only Dart's programs make, outside a literal, at c. */
static bool ownMarkAt(const char *a, const char *c, const char *b) {
    bool ws = c == a || !wordCh(c[-1]);
    if (startsWith(c, b, ".toStringAsFixed(")) return true;
    if (ws && (startsWith(c, b, "int.tryParse(") || startsWith(c, b, "double.tryParse(") ||
               startsWith(c, b, "int.parse(") || startsWith(c, b, "double.parse(") || startsWith(c, b, "num.parse(")))
        return true;
    /* a cascade, `keys.toList()..sort()`, not a range */
    if ((startsWith(c, b, "..sort(") || startsWith(c, b, "..add(") || startsWith(c, b, "..addAll(")) && c > a &&
        (c[-1] == ')' || c[-1] == ']' || wordCh(c[-1])))
        return true;
    /* Java's is `computeIfAbsent(k, x -> ...)` */
    if (startsWith(c, b, ".putIfAbsent(") && spanHas(c, b, "() =>")) return true;
    if (typedLitAt(a, c, b)) return true;
    /* Java's generics take no `int`, and TypeScript's map is `Map<string, number>` */
    if (ws && startsWith(c, b, "Map<String, ")) {
        const char *t = c + 12;
        if (startsWord(t, b, "int") || startsWord(t, b, "double") || startsWord(t, b, "bool") ||
            startsWord(t, b, "num") || startsWith(t, b, "List<int>") || startsWith(t, b, "List<double>") ||
            startsWith(t, b, "List<num>"))
            return true;
    }
    return false;
}

static bool looksLikeDart(const char *src) {
    int n = lineCount(src);
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(src, l, &a, &b) || a >= b) continue;
        if (isImport(a, b)) return true;
        if ((startsWith(a, b, "for (final ") || startsWith(a, b, "for(final ")) && spanHas(a, b, " in ")) return true;
        bool print = startsWord(a, b, "print");
        for (const char *c = a; c < b; c++) {
            const char *le = litEnd(c, b);
            if (le) {
                /* `print('$n: ...')`: Kotlin's and Groovy's texts take a
                 * value in double quotes only */
                if (print && *c == '\'')
                    for (const char *d = c + 1; d + 1 < le; d++)
                        if (*d == '$' && d[-1] != '\\' && (d[1] == '{' || identStart(d[1]))) return true;
                c = le;
                continue;
            }
            if (ownMarkAt(a, c, b)) return true;
        }
    }
    return false;
}

/* ---- types ---- */

/* The top-level `,` of a type's arguments [a, b). */
static const char *typeComma(const char *a, const char *b) {
    int d = 0;
    for (const char *c = a; c < b; c++) {
        if (*c == '<') d++;
        else if (*c == '>') d--;
        else if (*c == ',' && d == 0) return c;
    }
    return NULL;
}

/* The `>` that closes the `<` at lt. */
static const char *typeClose(const char *lt, const char *b) {
    int d = 0;
    for (const char *c = lt; c < b; c++) {
        if (*c == '<') d++;
        else if (*c == '>' && --d == 0) return c;
    }
    return NULL;
}

/* Dart's type [a, b) in Aether's words: `List<double>` is `Real[]`. */
static bool daType(const char *a, const char *b, char *out, size_t n) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (b > a && b[-1] == '?') b--;
    static const struct {
        const char *d, *ae;
    } kBase[] = {
        { "int", "Int" }, { "double", "Real" }, { "num", "Real" }, { "String", "Text" }, { "bool", "Bool" },
        { "void", "Void" },
    };
    for (size_t i = 0; i < sizeof(kBase) / sizeof(kBase[0]); i++)
        if (spanIs(a, b, kBase[i].d)) {
            snprintf(out, n, "%s", kBase[i].ae);
            return true;
        }
    if (b - a < 6 || b[-1] != '>') return false;
    char e[96], k[96];
    if (startsWith(a, b, "List<") || startsWith(a, b, "Iterable<")) {
        const char *s = a + (*a == 'L' ? 5 : 9);
        if (!daType(s, b - 1, e, sizeof(e)) || !strcmp(e, "Void")) return false;
        snprintf(out, n, "%s[]", e);
        return true;
    }
    if (startsWith(a, b, "Map<")) {
        const char *s = a + 4, *cm = typeComma(s, b - 1);
        if (!cm || !daType(s, cm, k, sizeof(k)) || strcmp(k, "Text") != 0 || !daType(cm + 1, b - 1, e, sizeof(e)) ||
            !strcmp(e, "Void"))
            return false;
        snprintf(out, n, "Map[Text, %s]", e);
        return true;
    }
    return false;
}

static void setTy(char *ty, size_t tn, const char *t) { snprintf(ty, tn, "%s", t ? t : ""); }

/* A list's element, a text's character, a map's value: what `x[k]` gives. */
static void indexTy(const char *t, char *out, size_t n) {
    size_t l = strlen(t);
    out[0] = '\0';
    if (!strncmp(t, "Map[Text, ", 10) && l > 11 && t[l - 1] == ']')
        snprintf(out, n, "%.*s", (int)(l - 11), t + 10);
    else if (l > 2 && !strcmp(t + l - 2, "[]"))
        snprintf(out, n, "%.*s", (int)(l - 2), t);
    else if (!strcmp(t, "Text"))
        snprintf(out, n, "Text");
}

static bool isMapTy(const char *t) { return !strncmp(t, "Map[", 4); }

/* ---- what the program says about its names ---- */

typedef struct {
    char name[48];
    char type[72];
    int line;
    bool parsed; /* `final t = double.tryParse(s);`: `t == null` is `!tOk` */
    bool fn;     /* a function, of this result */
    char ok[52]; /* that test's name: `tOk`, or the second of `let (t, ok) = ...` */
} DaName;

static PSCAL_THREAD_LOCAL DaName g_names[224];
static PSCAL_THREAD_LOCAL int g_nn;

static DaName *addName(const char *w, size_t wl, const char *type, int line, bool parsed, bool fn) {
    if (g_nn >= (int)(sizeof(g_names) / sizeof(g_names[0])) || wl == 0 || wl >= sizeof(g_names[0].name)) return NULL;
    DaName *d = &g_names[g_nn++];
    memcpy(d->name, w, wl);
    d->name[wl] = '\0';
    snprintf(d->type, sizeof(d->type), "%s", type ? type : "");
    d->line = line;
    d->parsed = parsed;
    d->fn = fn;
    snprintf(d->ok, sizeof(d->ok), "%.*sOk", (int)wl, w);
    return d;
}

/* `w`'s declaration nearest above the line being told, else the first below. */
static const DaName *findName(const char *w, size_t wl, bool fn) {
    const DaName *above = NULL, *below = NULL;
    for (int i = 0; i < g_nn; i++) {
        const DaName *d = &g_names[i];
        if (d->fn != fn || strlen(d->name) != wl || strncmp(d->name, w, wl) != 0) continue;
        if (d->line <= g_line) {
            if (!above || d->line >= above->line) above = d;
        } else if (!below || d->line < below->line)
            below = d;
    }
    return above ? above : below;
}

/* The result type of a builtin Aether call, for a program mended part way. */
static const char *builtinTy(const char *w, const char *we, const char *argTy) {
    static PSCAL_THREAD_LOCAL char out[72];
    static const char *const kText[] = { "trim", "upper", "lower", "join", "format_float", "int_to_text",
                                         "real_to_text" };
    static const char *const kBool[] = { "has", "contains", "starts_with", "ends_with" };
    static const char *const kSame[] = { "sorted", "sorted_desc", "reversed", "abs", "min", "max" };
    if (spanIs(w, we, "split") || spanIs(w, we, "keys")) return "Text[]";
    if (spanIs(w, we, "length") || spanIs(w, we, "index_of") || spanIs(w, we, "parse_int")) return "Int";
    for (size_t i = 0; i < sizeof(kText) / sizeof(kText[0]); i++)
        if (spanIs(w, we, kText[i])) return "Text";
    for (size_t i = 0; i < sizeof(kBool) / sizeof(kBool[0]); i++)
        if (spanIs(w, we, kBool[i])) return "Bool";
    for (size_t i = 0; i < sizeof(kSame) / sizeof(kSame[0]); i++)
        if (spanIs(w, we, kSame[i])) return argTy;
    if (spanIs(w, we, "min_of") || spanIs(w, we, "max_of") || spanIs(w, we, "sum") || spanIs(w, we, "get")) {
        indexTy(argTy, out, sizeof(out));
        return out;
    }
    if (spanIs(w, we, "values")) {
        char v[64];
        indexTy(argTy, v, sizeof(v));
        snprintf(out, sizeof(out), "%s%s", v, v[0] ? "[]" : "");
        return out;
    }
    return "";
}

/* ---- expressions ---- */

static bool xlExpr(DaBuf *o, const char *a, const char *b, char *ty, size_t tn);
static bool xlOperand(DaBuf *o, const char *c, const char *b, const char **end, char *ty, size_t tn);

static bool xlArg(const char *a, const char *b, char *out, size_t n, char *ty, size_t tn) {
    DaBuf x;
    binit(&x, out, n);
    return xlExpr(&x, a, b, ty, tn) && x.ok;
}

/* The arguments of the call whose `(` is at open; *after is past its `)`. */
static int callArgs(const char *open, const char *b, const char **pa, const char **pb, int max, const char **after) {
    const char *cl = matchClose(open, b);
    if (!cl) return -1;
    *after = cl + 1;
    if (skipSp(open + 1, cl) == cl) return 0;
    return splitAt(open + 1, cl, ',', pa, pb, max);
}

/* An Aether text with an operator at its top level: `!` before it needs
 * brackets. */
static bool binaryText(const char *s) {
    int d = 0;
    for (const char *c = s; *c; c++) {
        if (*c == '"') {
            for (c++; *c && *c != '"'; c++)
                if (*c == '\\' && c[1]) c++;
            if (!*c) break;
            continue;
        }
        if (*c == '(' || *c == '[' || *c == '{') d++;
        else if (*c == ')' || *c == ']' || *c == '}') d--;
        else if (d == 0 && *c == ' ') return true;
    }
    return false;
}

/* `(a, b) => a + b`, its parameters typed or not. */
static bool sumLambda(const char *a, const char *b) {
    trim(&a, &b);
    if (a >= b || *a != '(') return false;
    const char *cl = matchClose(a, b);
    const char *pa[3], *pb[3];
    if (!cl || splitAt(a + 1, cl, ',', pa, pb, 2) != 2) return false;
    const char *r = skipSp(cl + 1, b);
    if (!startsWith(r, b, "=>")) return false;
    const char *x0 = skipSp(r + 2, b), *x1 = wordEnd(x0, b);
    r = skipSp(x1, b);
    if (x1 == x0 || r >= b || *r != '+') return false;
    const char *y0 = skipSp(r + 1, b), *y1 = wordEnd(y0, b);
    if (y1 == y0 || skipSp(y1, b) != b) return false;
    const char *n0 = pb[0], *n1 = pb[1];
    while (n0 > pa[0] && wordCh(n0[-1])) n0--;
    while (n1 > pa[1] && wordCh(n1[-1])) n1--;
    size_t l0 = (size_t)(pb[0] - n0), l1 = (size_t)(pb[1] - n1), lx = (size_t)(x1 - x0), ly = (size_t)(y1 - y0);
    if (!l0 || !l1) return false;
    bool fwd = lx == l0 && ly == l1 && !strncmp(x0, n0, l0) && !strncmp(y0, n1, l1);
    bool rev = lx == l1 && ly == l0 && !strncmp(x0, n1, l1) && !strncmp(y0, n0, l0);
    return fwd || rev;
}

/* Dart's text [q, e] (e its closing quote) in Aether's words: in a print its
 * pieces as the call's arguments, elsewhere joined with `+`. */
static bool xlText(DaBuf *o, const char *q, const char *e, bool args, int *parts) {
    char rs[700];
    DaBuf run;
    binit(&run, rs, sizeof(rs));
    int np = 0;
    const char *sep = args ? ", " : " + ";
    for (const char *c = q + 1; c < e; c++) {
        if (*c == '\\' && c + 1 < e) {
            if (c[1] == '\'' || c[1] == '$') bputn(&run, c + 1, 1);
            else bputn(&run, c, 2);
            c++;
            continue;
        }
        if (*c == '"') {
            bput(&run, "\\\"");
            continue;
        }
        if (*c == '$' && c + 1 < e && (c[1] == '{' || identStart(c[1]))) {
            if (run.u) {
                bfmt(o, "%s\"%s\"", np ? sep : "", rs);
                np++;
                binit(&run, rs, sizeof(rs));
            }
            const char *xa, *xb;
            if (c[1] == '{') {
                const char *cl = matchClose(c + 1, e);
                if (!cl) return false;
                xa = c + 2;
                xb = cl;
                c = cl;
            } else {
                xa = c + 1;
                xb = wordEnd(xa, e);
                c = xb - 1;
            }
            char in[700], it[72] = "";
            if (!xlArg(xa, xb, in, sizeof(in), it, sizeof(it))) return false;
            /* a value first, `'$n items'`: `"" + n + " items"` */
            if (!args && !np && strcmp(it, "Text") != 0) {
                bput(o, "\"\"");
                np++;
            }
            if (np) bput(o, sep);
            bfmt(o, !args && binaryText(in) ? "(%s)" : "%s", in);
            np++;
            continue;
        }
        bputn(&run, c, 1);
    }
    if (run.u || !np) {
        bfmt(o, "%s\"%s\"", np ? sep : "", rs);
        np++;
    }
    if (parts) *parts = np;
    return o->ok && run.ok;
}

/* `.name` or `..name` [ (args) ] after P (of type pt), at d; *end past it.
 * The new P in p, its type in pt. */
static bool xlMember(char *p, size_t pn, char *pt, size_t ptn, const char *d, const char *b, const char **end) {
    bool cascade = d[1] == '.';
    const char *m0 = d + (cascade ? 2 : 1), *m1 = wordEnd(m0, b);
    const char *aa[4], *ab[4], *aft = m1;
    int na = -1;
    if (m1 < b && *m1 == '(') {
        na = callArgs(m1, b, aa, ab, 3, &aft);
        if (na < 0) return false;
    }
    char out[1400], nt[72], a0[700] = "", t0[72] = "", cur[1400];
    snprintf(cur, sizeof(cur), "%s", p);
    snprintf(nt, sizeof(nt), "%s", pt);
    out[0] = '\0';
#define M(s) spanIs(m0, m1, s)
    /* the arguments the forms below read as values */
    bool valueArg = na >= 1 && (M("split") || M("contains") || M("containsKey") || M("startsWith") ||
                                M("endsWith") || M("indexOf") || M("join") || M("toStringAsFixed") || M("compareTo"));
    if (valueArg && !xlArg(aa[0], ab[0], a0, sizeof(a0), t0, sizeof(t0))) return false;
    if (cascade && !(na == 0 && M("sort"))) return false;
    if (na < 0 && M("length")) {
        snprintf(out, sizeof(out), "length(%s)", cur);
        setTy(nt, sizeof(nt), "Int");
    } else if (na < 0 && (M("isEmpty") || M("isNotEmpty"))) {
        bool neg = M("isNotEmpty");
        if (!strcmp(pt, "Text")) snprintf(out, sizeof(out), "%s %s \"\"", cur, neg ? "!=" : "==");
        else snprintf(out, sizeof(out), "length(%s) %s 0", cur, neg ? ">" : "==");
        setTy(nt, sizeof(nt), "Bool");
    } else if (na < 0 && M("keys")) {
        snprintf(out, sizeof(out), "keys(%s)", cur);
        setTy(nt, sizeof(nt), "Text[]");
    } else if (na < 0 && M("values")) {
        char v[64];
        indexTy(pt, v, sizeof(v));
        snprintf(out, sizeof(out), "values(%s)", cur);
        snprintf(nt, sizeof(nt), "%s%s", v, v[0] ? "[]" : "");
    } else if (na < 0 && (M("first") || M("last"))) {
        if (M("first")) snprintf(out, sizeof(out), "%s[0]", cur);
        else snprintf(out, sizeof(out), "%s[length(%s) - 1]", cur, cur);
        indexTy(pt, nt, sizeof(nt));
    } else if (na == 0 && (M("trim") || M("toUpperCase") || M("toLowerCase"))) {
        snprintf(out, sizeof(out), "%s(%s)", M("trim") ? "trim" : M("toUpperCase") ? "upper" : "lower", cur);
        setTy(nt, sizeof(nt), "Text");
    } else if (na == 0 && M("toList")) {
        snprintf(out, sizeof(out), "%s", cur);
    } else if (na == 0 && M("abs")) {
        snprintf(out, sizeof(out), "abs(%s)", cur);
    } else if (na == 0 && M("toString")) {
        if (!strcmp(pt, "Int")) snprintf(out, sizeof(out), "int_to_text(%s)", cur);
        else if (!strcmp(pt, "Real")) snprintf(out, sizeof(out), "real_to_text(%s)", cur);
        else if (!strcmp(pt, "Text")) snprintf(out, sizeof(out), "%s", cur);
        else return false;
        setTy(nt, sizeof(nt), "Text");
    } else if (na == 0 && M("sort")) {
        snprintf(out, sizeof(out), "sorted(%s)", cur);
    } else if (na == 1 && M("split")) {
        snprintf(out, sizeof(out), "split(%s, %s)", cur, a0);
        setTy(nt, sizeof(nt), "Text[]");
    } else if (na == 1 && (M("contains") || M("containsKey") || M("startsWith") || M("endsWith"))) {
        const char *f = M("containsKey") ? "has" : M("contains") ? "contains" : M("startsWith") ? "starts_with"
                                                                                              : "ends_with";
        snprintf(out, sizeof(out), "%s(%s, %s)", f, cur, a0);
        setTy(nt, sizeof(nt), "Bool");
    } else if (na == 1 && M("indexOf")) {
        snprintf(out, sizeof(out), "index_of(%s, %s)", cur, a0);
        setTy(nt, sizeof(nt), "Int");
    } else if (na <= 1 && na >= 0 && M("join")) {
        snprintf(out, sizeof(out), "join(%s, %s)", cur, na ? a0 : "\"\"");
        setTy(nt, sizeof(nt), "Text");
    } else if (na == 1 && M("toStringAsFixed")) {
        snprintf(out, sizeof(out), "format_float(%s, %s)", cur, a0);
        setTy(nt, sizeof(nt), "Text");
    } else if (na == 1 && M("reduce")) {
        const char *x = aa[0], *y = ab[0];
        if (startsWith(x, y, "math.")) x += 5;
        const char *f = spanIs(x, y, "min") ? "min_of" : spanIs(x, y, "max") ? "max_of"
                                                     : sumLambda(aa[0], ab[0]) ? "sum" : NULL;
        if (!f) return false;
        snprintf(out, sizeof(out), "%s(%s)", f, cur);
        indexTy(pt, nt, sizeof(nt));
    } else if (na == 2 && M("fold") && sumLambda(aa[1], ab[1])) {
        snprintf(out, sizeof(out), "sum(%s)", cur);
        indexTy(pt, nt, sizeof(nt));
    } else if (na == 1 && M("compareTo")) {
        /* `a.compareTo(b) < 0` is `a < b` */
        static const char *const kCmp[] = { "<=", ">=", "==", "!=", "<", ">" };
        const char *r = skipSp(aft, b);
        size_t k;
        for (k = 0; k < sizeof(kCmp) / sizeof(kCmp[0]); k++)
            if (startsWith(r, b, kCmp[k])) break;
        if (k == sizeof(kCmp) / sizeof(kCmp[0])) return false;
        const char *z = skipSp(r + strlen(kCmp[k]), b);
        if (z >= b || *z != '0' || (z + 1 < b && (wordCh(z[1]) || z[1] == '.'))) return false;
        snprintf(out, sizeof(out), "%s %s %s", cur, kCmp[k], a0);
        setTy(nt, sizeof(nt), "Bool");
        aft = z + 1;
    } else
        return false;
#undef M
    if (strlen(out) + 1 > pn) return false;
    snprintf(p, pn, "%s", out);
    snprintf(pt, ptn, "%s", nt);
    *end = aft;
    return true;
}

/* One operand at c: a prefix, a value and what follows it; *end past it. */
static bool xlOperand(DaBuf *o, const char *c, const char *b, const char **end, char *ty, size_t tn) {
    if (pscalStackLow()) return false;
    char p[1400], pt[72] = "";
    DaBuf pb;
    binit(&pb, p, sizeof(p));
    c = skipSp(c, b);
    if (c >= b) return false;
    if (*c == '!' || *c == '-') {
        char in[1400], it[72] = "";
        DaBuf ib;
        binit(&ib, in, sizeof(in));
        if (!xlOperand(&ib, c + 1, b, end, it, sizeof(it)) || !ib.ok) return false;
        if (*c == '!') bfmt(o, binaryText(in) ? "!(%s)" : "!%s", in);
        else bfmt(o, binaryText(in) ? "-(%s)" : "-%s", in);
        setTy(ty, tn, *c == '!' ? "Bool" : it);
        return o->ok;
    }
    const char *e = NULL;
    if (isdigit((unsigned char)*c)) {
        bool real = false;
        for (e = c; e < b; e++) {
            if (isdigit((unsigned char)*e) || *e == '_') continue;
            if (*e == '.' && e + 1 < b && isdigit((unsigned char)e[1])) {
                real = true;
                continue;
            }
            if ((*e == 'e' || *e == 'E') && e + 1 < b && (isdigit((unsigned char)e[1]) || e[1] == '-')) {
                real = true;
                e++;
                continue;
            }
            break;
        }
        bputn(&pb, c, (size_t)(e - c));
        setTy(pt, sizeof(pt), real ? "Real" : "Int");
    } else if (*c == '\'' || *c == '"') {
        const char *q = litEnd(c, b);
        if (!q || q >= b) return false;
        if (!xlText(&pb, c, q, false, NULL)) return false;
        e = q + 1;
        setTy(pt, sizeof(pt), "Text");
    } else if (*c == '(') {
        const char *cl = matchClose(c, b);
        char in[1300], it[72] = "";
        if (!cl || !xlArg(c + 1, cl, in, sizeof(in), it, sizeof(it))) return false;
        bfmt(&pb, binaryText(in) ? "(%s)" : "%s", in);
        setTy(pt, sizeof(pt), it);
        e = cl + 1;
    } else if (*c == '[' || *c == '<' || *c == '{') {
        /* `[...]`, `<String>[...]`, `{}`, `<String, int>{}` */
        char lt[72] = "";
        const char *q = c;
        if (*q == '<') {
            const char *gt = typeClose(q, b);
            if (!gt) return false;
            const char *cm = typeComma(q + 1, gt);
            char k[72], v[72];
            if (cm) {
                if (!daType(q + 1, cm, k, sizeof(k)) || strcmp(k, "Text") != 0 || !daType(cm + 1, gt, v, sizeof(v)))
                    return false;
                snprintf(lt, sizeof(lt), "Map[Text, %s]", v);
            } else {
                if (!daType(q + 1, gt, v, sizeof(v))) return false;
                snprintf(lt, sizeof(lt), "%s[]", v);
            }
            q = skipSp(gt + 1, b);
            if (q >= b || (*q != '[' && *q != '{') || (*q == '[') != (cm == NULL)) return false;
        }
        const char *cl = matchClose(q, b);
        if (!cl) return false;
        const char *ia[80], *ib[80];
        int ni = skipSp(q + 1, cl) == cl ? 0 : splitAt(q + 1, cl, ',', ia, ib, 80);
        if (ni < 0) return false;
        if (ni > 0 && ia[ni - 1] == ib[ni - 1]) ni--; /* a trailing comma */
        if (*q == '{' && ni > 0) return false;
        bput(&pb, *q == '[' ? "[" : "{");
        char et[72] = "";
        for (int i = 0; i < ni; i++) {
            char in[700], it[72] = "";
            if (!xlArg(ia[i], ib[i], in, sizeof(in), it, sizeof(it))) return false;
            bfmt(&pb, "%s%s", i ? ", " : "", in);
            if (!et[0]) snprintf(et, sizeof(et), "%s", it);
        }
        bput(&pb, *q == '[' ? "]" : "}");
        if (!lt[0] && *q == '[' && et[0]) snprintf(lt, sizeof(lt), "%s[]", et);
        setTy(pt, sizeof(pt), lt);
        e = cl + 1;
    } else if (identStart(*c)) {
        const char *w1 = wordEnd(c, b);
        size_t wl = (size_t)(w1 - c);
        const char *after = skipSp(w1, b);
        if (spanIs(c, w1, "true") || spanIs(c, w1, "false")) {
            bputn(&pb, c, wl);
            setTy(pt, sizeof(pt), "Bool");
            e = w1;
        } else if (spanIs(c, w1, "null") || spanIs(c, w1, "print") || spanIs(c, w1, "new")) {
            return false;
        } else if ((spanIs(c, w1, "int") || spanIs(c, w1, "double") || spanIs(c, w1, "num")) && w1 < b && *w1 == '.') {
            /* `int.tryParse(s)`: its declaration tells it whole */
            const char *m0 = w1 + 1, *m1 = wordEnd(m0, b);
            const char *aa[2], *ab[2], *aft;
            if (m1 >= b || *m1 != '(' || callArgs(m1, b, aa, ab, 1, &aft) != 1) return false;
            char in[700], it[72];
            if (!xlArg(aa[0], ab[0], in, sizeof(in), it, sizeof(it))) return false;
            bool isInt = *c == 'i';
            if (spanIs(m0, m1, "tryParse")) {
                bfmt(&pb, "%s(%s)", isInt ? "try_parse_int" : "try_parse_real", in);
                setTy(pt, sizeof(pt), isInt ? "?Int" : "?Real");
            } else if (spanIs(m0, m1, "parse") && isInt) {
                bfmt(&pb, "parse_int(%s)", in);
                setTy(pt, sizeof(pt), "Int");
            } else
                return false;
            e = aft;
        } else if (after < b && *after == '(') {
            /* a call: the program's functions, `min(a, b)` and `max(a, b)`
             * keep their names */
            const char *aa[16], *ab[16], *aft;
            int na = callArgs(after, b, aa, ab, 16, &aft);
            if (na < 0) return false;
            bputn(&pb, c, wl);
            bput(&pb, "(");
            char a0t[72] = "";
            for (int i = 0; i < na; i++) {
                char in[700], it[72] = "";
                if (!xlArg(aa[i], ab[i], in, sizeof(in), it, sizeof(it))) return false;
                bfmt(&pb, "%s%s", i ? ", " : "", in);
                if (!i) snprintf(a0t, sizeof(a0t), "%s", it);
            }
            bput(&pb, ")");
            const DaName *f = findName(c, wl, true);
            setTy(pt, sizeof(pt), f ? f->type : builtinTy(c, w1, a0t));
            e = aft;
        } else {
            const DaName *d = findName(c, wl, false);
            /* `t == null` after `final t = double.tryParse(s);` is `!tOk` */
            if (d && d->parsed && (startsWith(after, b, "== null") || startsWith(after, b, "!= null")) &&
                (after + 7 == b || !wordCh(after[7]))) {
                bfmt(o, "%s%s", *after == '=' ? "!" : "", d->ok);
                *end = after + 7;
                setTy(ty, tn, "Bool");
                return o->ok;
            }
            bputn(&pb, c, wl);
            setTy(pt, sizeof(pt), d ? d->type : "");
            e = w1;
        }
    } else
        return false;
    if (!pb.ok) return false;

    /* what follows: `[k]`, `!`, `.name`, `..sort()`, and `?? d` after `m[k]` */
    char base[1400] = "", key[700] = "";
    bool lastMapIndex = false;
    for (;;) {
        const char *d = e;
        if (d < b && *d == '[') {
            const char *cl = matchClose(d, b);
            char in[700], it[72] = "", nt[72];
            if (!cl || !xlArg(d + 1, cl, in, sizeof(in), it, sizeof(it))) return false;
            snprintf(base, sizeof(base), "%s", p);
            snprintf(key, sizeof(key), "%s", in);
            lastMapIndex = isMapTy(pt);
            indexTy(pt, nt, sizeof(nt));
            bfmt(&pb, "[%s]", in);
            if (!pb.ok) return false;
            setTy(pt, sizeof(pt), nt);
            e = cl + 1;
            continue;
        }
        if (d < b && *d == '!' && (d + 1 >= b || d[1] != '=')) {
            e = d + 1;
            continue;
        }
        const char *dd = skipSp(d, b);
        if (dd < b && *dd == '.' && dd + 1 < b && (identStart(dd[1]) || (dd[1] == '.' && dd + 2 < b && identStart(dd[2])))) {
            if (!xlMember(p, sizeof(p), pt, sizeof(pt), dd, b, &e)) return false;
            pb.u = strlen(p);
            lastMapIndex = false;
            continue;
        }
        break;
    }
    const char *q = skipSp(e, b);
    if (startsWith(q, b, "??")) {
        if (!lastMapIndex) return false;
        char dv[700], dt[72] = "";
        DaBuf db;
        binit(&db, dv, sizeof(dv));
        const char *de;
        if (!xlOperand(&db, q + 2, b, &de, dt, sizeof(dt)) || !db.ok) return false;
        bfmt(o, "get(%s, %s, %s)", base, key, dv);
        setTy(ty, tn, pt[0] ? pt : dt);
        *end = de;
        return o->ok;
    }
    bput(o, p);
    setTy(ty, tn, pt);
    *end = e;
    return o->ok;
}

static bool xlExpr(DaBuf *o, const char *a, const char *b, char *ty, size_t tn) {
    trim(&a, &b);
    if (a >= b) return false;
    static const char *const kOps[] = { "~/", "==", "!=", "<=", ">=", "&&", "||", "<", ">", "+", "-", "*", "/", "%" };
    const size_t nOps = sizeof(kOps) / sizeof(kOps[0]);
    char first[72] = "";
    bool boolean = false, real = false, text = false, intDiv = false, one = true;
    const char *c = a;
    for (;;) {
        char t[72] = "";
        const char *e;
        if (!xlOperand(o, c, b, &e, t, sizeof(t))) return false;
        if (one && !first[0]) snprintf(first, sizeof(first), "%s", t);
        if (!strcmp(t, "Real")) real = true;
        if (!strcmp(t, "Text")) text = true;
        if (!strcmp(t, "Bool")) boolean = boolean || !one;
        c = skipSp(e, b);
        if (c >= b) break;
        size_t k;
        for (k = 0; k < nOps; k++)
            if (startsWith(c, b, kOps[k])) break;
        if (k == nOps) return false;
        if (k >= 1 && k <= 8) boolean = true;
        if (!strcmp(kOps[k], "/")) real = true;
        if (k == 0) intDiv = true;
        bfmt(o, " %s ", k == 0 ? "/" : kOps[k]);
        c = skipSp(c + strlen(kOps[k]), b);
        one = false;
    }
    if (one) setTy(ty, tn, first);
    else if (boolean) setTy(ty, tn, "Bool");
    else if (text) setTy(ty, tn, "Text");
    else if (intDiv) setTy(ty, tn, "Int");
    else if (real) setTy(ty, tn, "Real");
    else setTy(ty, tn, first);
    return o->ok;
}

/* ---- statements ---- */

/* A declaration at [a, b) (no `;`): Dart's `final x = e`, `var x = e`, `const
 * x = e`, `final T x = e`, `T x = e` or `T x` with T a Dart type, or Aether's
 * `let x = e` and `let x: T = e` with Dart in e. *ta..*te is Dart's type,
 * *aeType Aether's, *ia the value (NULL for none). */
static bool daDecl(const char *a, const char *b, const char **na, const char **ne, const char **ta, const char **te,
                   const char **aeA, const char **aeB, const char **ia) {
    const char *c = a;
    *ta = *te = *aeA = *aeB = *ia = NULL;
    bool kw = false;
    if (startsWord(c, b, "let")) {
        c = skipSp(c + 3, b);
        *na = c;
        *ne = wordEnd(c, b);
        if (*ne == c) return false;
        c = skipSp(*ne, b);
        if (c < b && *c == ':') {
            const char *x = skipSp(c + 1, b), *y = x;
            while (y < b && *y != '=') y++;
            const char *z = y;
            trim(&x, &z);
            if (x >= z) return false;
            *aeA = x;
            *aeB = z;
            c = y;
        }
        if (c >= b || *c != '=' || (c + 1 < b && c[1] == '=')) return false;
        *ia = skipSp(c + 1, b);
        return true;
    }
    if (startsWord(c, b, "late")) c = skipSp(c + 4, b);
    if (startsWord(c, b, "final") || startsWord(c, b, "var") || startsWord(c, b, "const")) {
        c = skipSp(wordEnd(c, b), b);
        kw = true;
    }
    const char *w0 = c, *w1 = wordEnd(c, b);
    if (w1 == w0 || !identStart(*w0)) return false;
    const char *after = w1;
    if (after < b && *after == '<') {
        const char *gt = typeClose(after, b);
        if (!gt) return false;
        after = gt + 1;
    }
    if (after < b && *after == '?') after++;
    const char *s = skipSp(after, b);
    if (s < b && identStart(*s)) {
        char tmp[96];
        if (!daType(w0, after, tmp, sizeof(tmp)) || !strcmp(tmp, "Void")) return false;
        *ta = w0;
        *te = after;
        *na = s;
        *ne = wordEnd(s, b);
        s = skipSp(*ne, b);
    } else {
        if (!kw || after != w1) return false;
        *na = w0;
        *ne = w1;
    }
    if (s >= b) return *ta != NULL;
    if (*s != '=' || (s + 1 < b && s[1] == '=')) return false;
    *ia = skipSp(s + 1, b);
    return true;
}

/* A bare whole number, `-1`. */
static bool intLit(const char *a, const char *b) {
    trim(&a, &b);
    if (a < b && *a == '-') a++;
    if (a >= b) return false;
    for (const char *c = a; c < b; c++)
        if (!isdigit((unsigned char)*c)) return false;
    return true;
}

static bool xlDecl(DaBuf *o, const char *a, const char *b) {
    const char *na, *ne, *ta, *te, *aeA, *aeB, *ia;
    if (!daDecl(a, b, &na, &ne, &ta, &te, &aeA, &aeB, &ia)) return false;
    int nl = (int)(ne - na);
    char at[72] = "";
    if (ta && !daType(ta, te, at, sizeof(at))) return false;
    if (aeA) snprintf(at, sizeof(at), "%.*s", (int)(aeB - aeA), aeA);
    if (!ia) {
        const char *zero = !strcmp(at, "Int") ? "0" : !strcmp(at, "Real") ? "0.0" : !strcmp(at, "Text") ? "\"\""
                           : !strcmp(at, "Bool") ? "false" : isMapTy(at) ? "{}" : "[]";
        bfmt(o, "let %.*s: %s = %s;", nl, na, at, zero);
        return o->ok;
    }
    char in[2000], it[72] = "";
    if (!xlArg(ia, b, in, sizeof(in), it, sizeof(it))) return false;
    if (it[0] == '?') {
        /* `final t = double.tryParse(s);` */
        bfmt(o, "let (%.*s, %.*sOk) = %s;", nl, na, nl, na, in);
        return o->ok;
    }
    const char *ty = at[0] ? at : it;
    if (!strcmp(ty, "Real") && intLit(ia, b)) bfmt(o, "let %.*s: Real = %s.0;", nl, na, in);
    else if (ty[0]) bfmt(o, "let %.*s: %s = %s;", nl, na, ty, in);
    else bfmt(o, "let %.*s = %s;", nl, na, in);
    return o->ok;
}

static bool xlStmts(DaBuf *o, const char *a, const char *b);

/* `print(x)` as `fx { println(...); }`, a text's values as their own
 * arguments. */
static bool xlPrint(DaBuf *o, const char *pa, const char *pb, bool line) {
    trim(&pa, &pb);
    bfmt(o, "fx { %s(", line ? "println" : "print");
    const char *q = pa < pb ? litEnd(pa, pb) : NULL;
    if (q && q == pb - 1) {
        if (!xlText(o, pa, q, true, NULL)) return false;
    } else if (pa < pb) {
        char in[1400], it[72];
        if (!xlArg(pa, pb, in, sizeof(in), it, sizeof(it))) return false;
        bput(o, in);
    }
    bput(o, "); }");
    return o->ok;
}

/* The top-level `=` of an assignment in [a, b), and in *opc the operator
 * before it (`+=`). */
static const char *topAssign(const char *a, const char *b, char *opc) {
    int d = 0;
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(q, b);
        if (le) {
            q = le;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
        else if (d == 0 && *q == '=' && q > a && q + 1 < b && q[1] != '=' && q[1] != '>' && q[-1] != '=' &&
                 q[-1] != '!' && q[-1] != '<' && q[-1] != '>') {
            *opc = strchr("+-*/?%", q[-1]) ? q[-1] : 0;
            if (*opc && q - 1 > a && (q[-2] == '~' || q[-2] == '?')) return NULL;
            return q;
        }
    }
    return NULL;
}

/* `if (c) {` / `while (c) {` / `for (...) {` heads at [a, b), up to their
 * `)`: Aether's head in o, *rest after the `)`. */
static bool xlHead(DaBuf *o, const char *a, const char *b, const char **rest, bool record, int line);

static bool xlStmt(DaBuf *o, const char *a, const char *b) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (a >= b) return true;
    if (spanIs(a, b, "continue") || spanIs(a, b, "break")) {
        bfmt(o, "%.*s;", (int)(b - a), a);
        return o->ok;
    }
    char in[2000], it[72] = "";
    if (startsWord(a, b, "return")) {
        const char *e = skipSp(a + 6, b);
        if (e >= b) {
            bput(o, "ret;");
            return o->ok;
        }
        if (!xlArg(e, b, in, sizeof(in), it, sizeof(it))) return false;
        bfmt(o, "ret %s;", in);
        return o->ok;
    }
    if (startsWord(a, b, "if")) {
        const char *rest;
        if (!xlHead(o, a, b, &rest, false, 0)) return false;
        rest = skipSp(rest, b);
        bput(o, " { ");
        if (rest < b && *rest == '{' && b[-1] == '}') {
            if (!xlStmts(o, rest + 1, b - 1)) return false;
        } else if (!xlStmt(o, rest, b)) {
            return false;
        }
        bput(o, " }");
        return o->ok;
    }
    bool print = startsWord(a, b, "print"), wr = startsWith(a, b, "stdout.write");
    if (print || wr) {
        const char *op = print ? skipSp(a + 5, b) : wordEnd(a + 7, b);
        bool line = print || spanIs(a + 7, op, "writeln");
        const char *pa[2], *pb[2], *after;
        if (op >= b || *op != '(' || callArgs(op, b, pa, pb, 1, &after) < 0 || skipSp(after, b) != b) return false;
        if (pa[0] == pb[0] && callArgs(op, b, pa, pb, 1, &after) == 0) pa[0] = pb[0] = op + 1;
        return xlPrint(o, pa[0], pb[0], line);
    }
    {
        const char *na, *ne, *ta, *te, *aeA, *aeB, *ia;
        if (daDecl(a, b, &na, &ne, &ta, &te, &aeA, &aeB, &ia)) return xlDecl(o, a, b);
    }
    /* `n++` */
    if (b - a > 2 && (!strncmp(b - 2, "++", 2) || !strncmp(b - 2, "--", 2))) {
        if (!xlArg(a, b - 2, in, sizeof(in), it, sizeof(it))) return false;
        bfmt(o, "%s %c= 1;", in, b[-1]);
        return o->ok;
    }
    if (b - a > 2 && (startsWith(a, b, "++") || startsWith(a, b, "--"))) {
        if (!xlArg(a + 2, b, in, sizeof(in), it, sizeof(it))) return false;
        bfmt(o, "%s %c= 1;", in, *a);
        return o->ok;
    }
    char opc = 0;
    const char *eq = topAssign(a, b, &opc);
    if (eq) {
        char lv[700], lt[72];
        if (opc == '?' || !xlArg(a, eq - (opc ? 1 : 0), lv, sizeof(lv), lt, sizeof(lt)) ||
            !xlArg(eq + 1, b, in, sizeof(in), it, sizeof(it)))
            return false;
        if (opc) bfmt(o, "%s %c= %s;", lv, opc, in);
        else bfmt(o, "%s = %s;", lv, in);
        return o->ok;
    }
    /* `m.putIfAbsent(k, () => []).add(x);` and `xs.add(x);` */
    const char *dot = topLast(a, b, ".add(");
    if (dot && b[-1] == ')') {
        const char *aa[2], *ab[2], *aft;
        char v[700], vt[72];
        if (callArgs(dot + 4, b, aa, ab, 1, &aft) != 1 || aft != b || !xlArg(aa[0], ab[0], v, sizeof(v), vt, sizeof(vt)))
            return false;
        const char *pi = topLast(a, dot, ".putIfAbsent(");
        if (pi) {
            const char *pa[3], *pb[3], *paft;
            char m[700], mt[72], k[700], kt[72], dv[700], dt[72];
            if (callArgs(pi + 12, dot, pa, pb, 2, &paft) != 2 || paft != dot) return false;
            const char *la = skipSp(pa[1], pb[1]);
            if (!startsWith(la, pb[1], "()")) return false;
            la = skipSp(la + 2, pb[1]);
            if (!startsWith(la, pb[1], "=>") || !xlArg(a, pi, m, sizeof(m), mt, sizeof(mt)) ||
                !xlArg(pa[0], pb[0], k, sizeof(k), kt, sizeof(kt)) || !xlArg(la + 2, pb[1], dv, sizeof(dv), dt, sizeof(dt)))
                return false;
            bfmt(o, "%s[%s] = get(%s, %s, %s) + [%s];", m, k, m, k, dv, v);
            return o->ok;
        }
        char r[700], rt[72];
        if (!xlArg(a, dot, r, sizeof(r), rt, sizeof(rt))) return false;
        bfmt(o, "%s = %s + [%s];", r, r, v);
        return o->ok;
    }
    const char *pi = topLast(a, b, ".putIfAbsent(");
    if (pi && b[-1] == ')') {
        const char *pa[3], *pb[3], *paft;
        char m[700], mt[72], k[700], kt[72], dv[700], dt[72];
        if (callArgs(pi + 12, b, pa, pb, 2, &paft) != 2 || paft != b) return false;
        const char *la = skipSp(pa[1], pb[1]);
        if (!startsWith(la, pb[1], "()")) return false;
        la = skipSp(la + 2, pb[1]);
        if (!startsWith(la, pb[1], "=>") || !xlArg(a, pi, m, sizeof(m), mt, sizeof(mt)) ||
            !xlArg(pa[0], pb[0], k, sizeof(k), kt, sizeof(kt)) || !xlArg(la + 2, pb[1], dv, sizeof(dv), dt, sizeof(dt)))
            return false;
        bfmt(o, "if !has(%s, %s) { %s[%s] = %s; }", m, k, m, k, dv);
        return o->ok;
    }
    if (b - a > 7 && !strncmp(b - 7, ".sort()", 7)) {
        if (!xlArg(a, b - 7, in, sizeof(in), it, sizeof(it))) return false;
        bfmt(o, "%s = sorted(%s);", in, in);
        return o->ok;
    }
    if (!xlArg(a, b, in, sizeof(in), it, sizeof(it))) return false;
    bfmt(o, "%s;", in);
    return o->ok;
}

/* The statements of [a, b), each ended by `;`, in Aether's words. */
static bool xlStmts(DaBuf *o, const char *a, const char *b) {
    const char *pa[16], *pb[16];
    int n = splitAt(a, b, ';', pa, pb, 16);
    if (n < 0) return false;
    bool any = false;
    for (int i = 0; i < n; i++) {
        if (pa[i] >= pb[i]) continue;
        if (any) bput(o, " ");
        if (!xlStmt(o, pa[i], pb[i])) return false;
        any = true;
    }
    return o->ok;
}

/* The inside of `for (...)` [a, b): `final x in xs` or `var i = 0; i < n;
 * i++`, as `loop x in xs`. */
static bool xlFor(DaBuf *o, const char *a, const char *b, bool record, int line) {
    trim(&a, &b);
    const char *in = NULL;
    int d = 0;
    for (const char *q = a; q < b && !in; q++) {
        const char *le = litEnd(q, b);
        if (le) {
            q = le;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
        else if (d == 0 && *q == ' ' && startsWith(q, b, " in ")) in = q;
    }
    if (in) {
        const char *x1 = in, *x0 = in;
        while (x0 > a && wordCh(x0[-1])) x0--;
        if (x0 == x1) return false;
        const char *pre = a, *pe = x0;
        trim(&pre, &pe);
        char et[72] = "";
        if (pre < pe && (startsWord(pre, pe, "final") || startsWord(pre, pe, "var")))
            pre = skipSp(wordEnd(pre, pe), pe);
        if (pre < pe && !daType(pre, pe, et, sizeof(et))) return false;
        char e[1400], t[72] = "";
        if (!xlArg(in + 4, b, e, sizeof(e), t, sizeof(t))) return false;
        if (!et[0]) indexTy(t, et, sizeof(et));
        if (record) addName(x0, (size_t)(x1 - x0), et, line, false, false);
        bfmt(o, "loop %.*s in %s", (int)(x1 - x0), x0, e);
        return o->ok;
    }
    const char *pa[4], *pb[4];
    if (splitAt(a, b, ';', pa, pb, 3) != 3) return false;
    const char *i0 = pa[0], *i1 = pb[0];
    if (!startsWord(i0, i1, "var") && !startsWord(i0, i1, "int") && !startsWord(i0, i1, "final")) return false;
    i0 = skipSp(wordEnd(i0, i1), i1);
    const char *v0 = i0, *v1 = wordEnd(v0, i1), *eq = skipSp(v1, i1);
    size_t vl = (size_t)(v1 - v0);
    char lo[400], hi[400], t[72];
    if (v1 == v0 || eq >= i1 || *eq != '=' || !xlArg(eq + 1, i1, lo, sizeof(lo), t, sizeof(t))) return false;
    const char *c0 = pa[1], *c1 = pb[1];
    if ((size_t)(c1 - c0) <= vl || strncmp(c0, v0, vl) != 0 || wordCh(c0[vl])) return false;
    const char *op = skipSp(c0 + vl, c1);
    bool le = startsWith(op, c1, "<=");
    if (!le && !startsWith(op, c1, "<")) return false;
    if (!xlArg(op + (le ? 2 : 1), c1, hi, sizeof(hi), t, sizeof(t))) return false;
    const char *s0 = pa[2], *s1 = pb[2];
    bool step = (s1 - s0 == (long)vl + 2 && ((!strncmp(s0, v0, vl) && !strncmp(s0 + vl, "++", 2)) ||
                                             (!strncmp(s0, "++", 2) && !strncmp(s0 + 2, v0, vl))));
    if (!step) return false;
    if (record) addName(v0, vl, "Int", line, false, false);
    bfmt(o, le ? "loop %.*s in %s..%s + 1" : "loop %.*s in %s..%s", (int)vl, v0, lo, hi);
    return o->ok;
}

static bool xlHead(DaBuf *o, const char *a, const char *b, const char **rest, bool record, int line) {
    bool isFor = startsWord(a, b, "for"), isWhile = startsWord(a, b, "while");
    if (!isFor && !isWhile && !startsWord(a, b, "if")) return false;
    const char *op = skipSp(wordEnd(a, b), b);
    if (op >= b || *op != '(') return false;
    const char *cl = matchClose(op, b);
    if (!cl) return false;
    *rest = cl + 1;
    if (isFor) return xlFor(o, op + 1, cl, record, line);
    char in[1400], it[72];
    if (!xlArg(op + 1, cl, in, sizeof(in), it, sizeof(it))) return false;
    bfmt(o, "%s %s", isWhile ? "while" : "if", in);
    return o->ok;
}

/* `void main() {`, `int total(List<int> xs) {` or `double sq(double x) => x * x;`
 * as Aether's `fn` line; with record, its parameters and result go in the
 * table of names. */
static bool xlFnHeader(DaBuf *o, const char *a, const char *b, bool record, int line) {
    char rt[72] = "Void";
    const char *w0 = a, *w1 = wordEnd(a, b);
    if (w1 == w0 || !identStart(*w0)) return false;
    const char *after = w1;
    if (after < b && *after == '<') {
        const char *gt = typeClose(after, b);
        if (!gt) return false;
        after = gt + 1;
    }
    if (after < b && *after == '?') after++;
    const char *s = skipSp(after, b), *n0, *n1;
    if (s < b && identStart(*s)) {
        if (!daType(w0, after, rt, sizeof(rt))) return false;
        n0 = s;
        n1 = wordEnd(s, b);
    } else {
        if (after != w1 || !spanIs(w0, w1, "main")) return false;
        n0 = w0;
        n1 = w1;
    }
    const char *op = skipSp(n1, b);
    if (op >= b || *op != '(') return false;
    const char *cl = matchClose(op, b);
    if (!cl) return false;
    const char *r = skipSp(cl + 1, b);
    bool arrow = startsWith(r, b, "=>");
    if (!arrow && !spanIs(r, b, "{")) return false;
    bool isMain = spanIs(n0, n1, "main");
    bfmt(o, "fn %.*s(", (int)(n1 - n0), n0);
    if (!isMain) {
        const char *pa[12], *pb[12];
        int np = skipSp(op + 1, cl) == cl ? 0 : splitAt(op + 1, cl, ',', pa, pb, 12);
        if (np < 0) return false;
        for (int i = 0; i < np; i++) {
            const char *x = pa[i], *y = pb[i], *nm = y;
            while (nm > x && wordCh(nm[-1])) nm--;
            const char *tend = nm;
            while (tend > x && tend[-1] == ' ') tend--;
            char at[72];
            if (nm == y || tend == x || !daType(x, tend, at, sizeof(at))) return false;
            bfmt(o, "%s%.*s: %s", i ? ", " : "", (int)(y - nm), nm, at);
            if (record) addName(nm, (size_t)(y - nm), at, line, false, false);
        }
    }
    bfmt(o, ") -> %s {", isMain ? "Void" : rt);
    if (record) addName(n0, (size_t)(n1 - n0), isMain ? "Void" : rt, line, false, true);
    if (arrow) {
        const char *ea = skipSp(r + 2, b), *eb = b;
        if (eb > ea && eb[-1] == ';') eb--;
        char in[1400], it[72];
        if (!xlArg(ea, eb, in, sizeof(in), it, sizeof(it))) return false;
        bfmt(o, " ret %s; }", in);
    }
    return o->ok;
}

/* ---- the table of names ---- */

/* The statement that starts on `line`, over the lines after it until its
 * brackets close and a `;` ends it, in buf; *last is its last line. */
static bool joinStmt(int line, char *buf, size_t n, const char **a, const char **b, int *last) {
    size_t u = 0;
    int d = 0, nl = lineCount(g_src);
    for (int l = line; l <= nl && l < line + 30; l++) {
        const char *x, *y;
        if (!lineCode(g_src, l, &x, &y)) return false;
        if (u + (size_t)(y - x) + 2 >= n) return false;
        if (u && x < y) buf[u++] = ' ';
        memcpy(buf + u, x, (size_t)(y - x));
        u += (size_t)(y - x);
        for (const char *q = x; q < y; q++) {
            const char *le = litEnd(q, y);
            if (le) {
                q = le;
                continue;
            }
            if (*q == '(' || *q == '[' || *q == '{') d++;
            else if (*q == ')' || *q == ']' || *q == '}') d--;
        }
        if (d <= 0 && y > x && y[-1] == ';') {
            buf[u] = '\0';
            *a = buf;
            *b = buf + u;
            *last = l;
            return d == 0;
        }
        if (d <= 0) return false;
    }
    return false;
}

/* The names `line` declares. */
static void noteDecls(int line, const char *a, const char *b) {
    char scratch[2400];
    DaBuf s;
    binit(&s, scratch, sizeof(scratch));
    if (xlFnHeader(&s, a, b, true, line)) return;
    /* Aether's own `fn f(a: Int) -> Int {` and `loop x in xs {` */
    if (startsWord(a, b, "fn")) {
        const char *n0 = skipSp(a + 2, b), *n1 = wordEnd(n0, b), *op = n1;
        const char *cl = op < b && *op == '(' ? matchClose(op, b) : NULL;
        if (!cl) return;
        const char *pa[12], *pb[12];
        int np = skipSp(op + 1, cl) == cl ? 0 : splitAt(op + 1, cl, ',', pa, pb, 12);
        for (int i = 0; i < np; i++) {
            const char *col = memchr(pa[i], ':', (size_t)(pb[i] - pa[i]));
            if (!col) continue;
            const char *x = pa[i], *y = col, *t0 = col + 1, *t1 = pb[i];
            trim(&x, &y);
            trim(&t0, &t1);
            char t[72];
            snprintf(t, sizeof(t), "%.*s", (int)(t1 - t0), t0);
            addName(x, (size_t)(y - x), t, line, false, false);
        }
        const char *ar = skipSp(cl + 1, b);
        if (startsWith(ar, b, "->")) {
            const char *t0 = skipSp(ar + 2, b), *t1 = t0;
            while (t1 < b && *t1 != '{') t1++;
            trim(&t0, &t1);
            char t[72];
            snprintf(t, sizeof(t), "%.*s", (int)(t1 - t0), t0);
            addName(n0, (size_t)(n1 - n0), t, line, false, true);
        }
        return;
    }
    if (startsWord(a, b, "loop")) {
        const char *x0 = skipSp(a + 4, b), *x1 = wordEnd(x0, b), *in = skipSp(x1, b);
        if (!startsWord(in, b, "in")) return;
        const char *e0 = skipSp(in + 2, b), *e1 = b;
        if (e1 > e0 && e1[-1] == '{') e1--;
        char t[72] = "", et[72] = "";
        if (spanHas(e0, e1, "..")) snprintf(et, sizeof(et), "Int");
        else if (xlArg(e0, e1, scratch, sizeof(scratch), t, sizeof(t))) indexTy(t, et, sizeof(et));
        addName(x0, (size_t)(x1 - x0), et, line, false, false);
        return;
    }
    const char *rest;
    if (startsWord(a, b, "for")) {
        binit(&s, scratch, sizeof(scratch));
        xlHead(&s, a, b, &rest, true, line);
        return;
    }
    /* `let (t, tOk) = try_parse_real(s);` */
    if (startsWord(a, b, "let") && skipSp(a + 3, b) < b && *skipSp(a + 3, b) == '(') {
        const char *op = skipSp(a + 3, b), *cl = matchClose(op, b);
        const char *pa[3], *pb[3];
        if (!cl || splitAt(op + 1, cl, ',', pa, pb, 2) != 2) return;
        bool isInt = spanHas(cl, b, "try_parse_int"), isReal = spanHas(cl, b, "try_parse_real");
        DaName *d = addName(pa[0], (size_t)(pb[0] - pa[0]), isInt ? "Int" : isReal ? "Real" : "", line,
                            isInt || isReal, false);
        if (d) snprintf(d->ok, sizeof(d->ok), "%.*s", (int)(pb[1] - pa[1]), pa[1]);
        addName(pa[1], (size_t)(pb[1] - pa[1]), "Bool", line, false, false);
        return;
    }
    const char *ja = a, *jb = b;
    int last = line;
    if (!(b > a && b[-1] == ';') && !joinStmt(line, g_join, sizeof(g_join), &ja, &jb, &last)) {
        /* `final lines = <String>[` alone: its type */
        jb = b;
    }
    if (jb > ja && jb[-1] == ';') jb--;
    const char *na, *ne, *ta, *te, *aeA, *aeB, *ia;
    if (!daDecl(ja, jb, &na, &ne, &ta, &te, &aeA, &aeB, &ia)) return;
    char t[72] = "", it[72] = "";
    if (ta) daType(ta, te, t, sizeof(t));
    if (aeA) snprintf(t, sizeof(t), "%.*s", (int)(aeB - aeA), aeA);
    bool parsed = false;
    if (ia && xlArg(ia, jb, scratch, sizeof(scratch), it, sizeof(it))) {
        if (it[0] == '?') {
            parsed = true;
            snprintf(t, sizeof(t), "%s", it + 1);
        } else if (!t[0])
            snprintf(t, sizeof(t), "%s", it);
    } else if (ia && !t[0] && typedLitAt(ia, ia, jb)) {
        const char *gt = typeClose(ia, jb);
        char e[72];
        if (gt && !typeComma(ia + 1, gt) && daType(ia + 1, gt, e, sizeof(e))) snprintf(t, sizeof(t), "%s[]", e);
    }
    addName(na, (size_t)(ne - na), t, line, parsed, false);
}

static void noteClasses(void);

static void buildNames(void) {
    unsigned long sum = srcSum(g_src);
    if (sum == g_namesSum) return;
    g_namesSum = sum;
    g_nn = 0;
    noteClasses();
    int n = lineCount(g_src);
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        g_line = l;
        noteDecls(l, a, b);
    }
}

/* ---- the other lines ---- */

enum {
    DF_IMPORT = 1u << 0,
    DF_FN = 1u << 1,
    DF_DECL = 1u << 2,
    DF_FOR = 1u << 3,
    DF_INCR = 1u << 4,
    DF_METHOD = 1u << 5,
    DF_PARSE = 1u << 6,
    DF_PUT = 1u << 7,
    DF_BANG = 1u << 8,
    DF_REDUCE = 1u << 9,
    DF_EMPTY = 1u << 10,
    DF_PRINT = 1u << 11,
};

/* A function's first line, `void main() {` or `int f(int x) {`. */
static bool fnShape(const char *a, const char *b) {
    char tmp[1600];
    DaBuf t;
    binit(&t, tmp, sizeof(tmp));
    const char *w1 = wordEnd(a, b);
    if (!spanIs(a, w1, "void") && !spanIs(a, w1, "int") && !spanIs(a, w1, "double") && !spanIs(a, w1, "String") &&
        !spanIs(a, w1, "bool") && !spanIs(a, w1, "List") && !spanIs(a, w1, "Map") && !spanIs(a, w1, "num"))
        return false;
    return xlFnHeader(&t, a, b, false, 0) || (spanIs(a, w1, "void") && spanHas(a, b, "(") && b[-1] == '{');
}

static unsigned dtFormsOf(const char *a, const char *b) {
    unsigned f = 0;
    if (isImport(a, b)) return DF_IMPORT;
    if (fnShape(a, b)) f |= DF_FN;
    {
        const char *na, *ne, *ta, *te, *aeA, *aeB, *ia, *db = b > a && b[-1] == ';' ? b - 1 : b;
        if (!startsWord(a, b, "let") && daDecl(a, db, &na, &ne, &ta, &te, &aeA, &aeB, &ia)) f |= DF_DECL;
    }
    if (startsWord(a, b, "for") && skipSp(a + 3, b) < b && *skipSp(a + 3, b) == '(') f |= DF_FOR;
    for (const char *c = a; c < b; c++) {
        const char *le = litEnd(c, b);
        if (le) {
            c = le;
            continue;
        }
        bool ws = c == a || !wordCh(c[-1]);
        if (startsWith(c, b, "++") || startsWith(c, b, "--")) f |= DF_INCR;
        if (typedLitAt(a, c, b)) f |= DF_DECL;
        if (*c == '.' && c + 1 < b && identStart(c[1])) {
            const char *m0 = c + 1, *m1 = wordEnd(m0, b);
            static const char *const kMethod[] = { "split", "trim", "length", "keys", "values", "toList", "contains",
                                                   "containsKey", "join", "toUpperCase", "toLowerCase", "startsWith",
                                                   "endsWith", "indexOf", "first", "last", "sort" };
            for (size_t i = 0; i < sizeof(kMethod) / sizeof(kMethod[0]); i++)
                if (spanIs(m0, m1, kMethod[i])) f |= DF_METHOD;
            if (spanIs(m0, m1, "tryParse") || spanIs(m0, m1, "parse")) f |= DF_PARSE;
            if (spanIs(m0, m1, "putIfAbsent") || spanIs(m0, m1, "add") || spanIs(m0, m1, "addAll")) f |= DF_PUT;
            if (spanIs(m0, m1, "reduce") || spanIs(m0, m1, "fold")) f |= DF_REDUCE;
            if (spanIs(m0, m1, "isEmpty") || spanIs(m0, m1, "isNotEmpty") || spanIs(m0, m1, "compareTo"))
                f |= DF_EMPTY;
            if (spanIs(m0, m1, "toStringAsFixed")) f |= DF_PRINT;
        }
        if (startsWith(c, b, "== null") || startsWith(c, b, "!= null")) f |= DF_PARSE;
        if (startsWith(c, b, "??")) f |= DF_PUT;
        if (*c == '!' && c > a && (c[-1] == ']' || c[-1] == ')' || wordCh(c[-1])) && (c + 1 >= b || c[1] != '='))
            f |= DF_BANG;
        if (ws && startsWord(c, b, "print") && skipSp(c + 5, b) < b && *skipSp(c + 5, b) == '(') f |= DF_PRINT;
    }
    return f;
}

static int formItems(unsigned forms, const char **items) {
    static const struct {
        unsigned f;
        const char *text;
    } kItems[] = {
        { DF_IMPORT, "`import 'dart:io';` goes" },
        { DF_FN, "`void main() {` is `fn main() -> Void {`, and a function is `fn name(x: Int) -> Int { ... }` with "
                 "`ret` for `return`" },
        { DF_DECL, "a variable is a `let` with its type: `final xs = <String>[\"a\"];` is `let xs: Text[] = "
                   "[\"a\"];`, `final Map<String, List<double>> m = {};` is `let m: Map[Text, Real[]] = {};`, `var n "
                   "= 0;` is `let n: Int = 0;`" },
        { DF_FOR, "`for (final x in xs) {` is `loop x in xs {`" },
        { DF_INCR, "`n++` is `n += 1;`" },
        { DF_METHOD, "`s.split(',')` is `split(s, \",\")`, `s.trim()` is `trim(s)`, `xs.length` is `length(xs)`, "
                     "and `m.keys.toList()..sort()` is `sorted(keys(m))`" },
        { DF_PARSE, "`final t = double.tryParse(s);` and `t == null` are `let (t, tOk) = try_parse_real(s);` and "
                    "`!tOk`" },
        { DF_PUT, "`m.putIfAbsent(k, () => []).add(x);` is `m[k] = get(m, k, []) + [x];`, and `(m[k] ?? 0)` is "
                  "`get(m, k, 0)`" },
        { DF_BANG, "`m[k]!` is `m[k]`" },
        { DF_REDUCE, "`xs.reduce(min)` is `min_of(xs)`, `xs.reduce(max)` is `max_of(xs)`, and `xs.reduce((a, b) => "
                     "a + b)` is `sum(xs)`" },
        { DF_EMPTY, "`s.isEmpty` is `s == \"\"`, `s.isNotEmpty` is `s != \"\"`, and `a.compareTo(b) < 0` is `a < b`" },
        { DF_PRINT, "`print('$n: ${x.toStringAsFixed(1)}');` is `fx { println(n, \": \", format_float(x, 1)); }`" },
    };
    int n = 0;
    for (size_t i = 0; i < sizeof(kItems) / sizeof(kItems[0]); i++)
        if (forms & kItems[i].f) items[n++] = kItems[i].text;
    return n;
}

/* Lines in a `class` body: the generic hints tell a class as a record. The
 * ranges are read once per program, with its names. */
static PSCAL_THREAD_LOCAL int g_classFrom[32], g_classTo[32], g_nClasses;

static void noteClasses(void) {
    int n = lineCount(g_src);
    g_nClasses = 0;
    for (int l = 1; l <= n && g_nClasses < 32; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || a >= b || !startsWord(a, b, "class") || b[-1] != '{') continue;
        int d = 0, k;
        for (k = l; k <= n; k++) {
            const char *x, *y;
            if (!lineCode(g_src, k, &x, &y)) break;
            for (const char *c = x; c < y; c++) {
                const char *le = litEnd(c, y);
                if (le) {
                    c = le;
                    continue;
                }
                if (*c == '{') d++;
                else if (*c == '}') d--;
            }
            if (d <= 0) break;
        }
        g_classFrom[g_nClasses] = l;
        g_classTo[g_nClasses] = k > n ? n : k;
        g_nClasses++;
        l = k;
    }
}

static bool inClass(int line) {
    for (int i = 0; i < g_nClasses; i++)
        if (line >= g_classFrom[i] && line <= g_classTo[i]) return true;
    return false;
}

static void restNote(int skipFrom, int skipTo, char *note, size_t n) {
    unsigned forms = 0;
    int count = 0, first = 0, last = 0;
    int nl = lineCount(g_src);
    note[0] = '\0';
    for (int l = 1; l <= nl; l++) {
        const char *a, *b;
        if (l >= skipFrom && l <= skipTo) continue;
        if (!lineCode(g_src, l, &a, &b) || a >= b || inClass(l)) continue;
        unsigned f = dtFormsOf(a, b);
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
    DaBuf nb;
    binit(&nb, note, n);
    bfmt(&nb, " %d more lines, %d to %d, are still Dart, and the build tells them one at a time: in Aether, ", count,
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

/* ---- blocks ---- */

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

/* After a line that opens a block: when the block's lines up to its `}`,
 * alone on its line, are at most four plain statements, appends them to o
 * in Aether's words with the `}` and returns the `}`'s line; otherwise
 * appends nothing and returns 0. */
static int joinBlock(DaBuf *o, int line) {
    int end = braceEnd(line);
    const char *ea, *eb;
    if (end <= line + 1 || end > line + 5 || !lineCode(g_src, end, &ea, &eb) || eb - ea != 1 || *ea != '}') return 0;
    char bs[1400];
    DaBuf bb;
    binit(&bb, bs, sizeof(bs));
    int saved = g_line;
    for (int l = line + 1; l < end; l++) {
        const char *x, *y;
        if (!lineCode(g_src, l, &x, &y)) return 0;
        if (x >= y) continue;
        if (y[-1] != ';') return 0;
        g_line = l;
        if (bb.u) bput(&bb, " ");
        if (!xlStmts(&bb, x, y)) {
            g_line = saved;
            return 0;
        }
    }
    g_line = saved;
    if (!bb.ok || !bb.u) return 0;
    bfmt(o, " %s }", bs);
    return o->ok ? end : 0;
}

/* ---- a line ---- */

static const char *dtHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line <= 0 || !looksLikeDart(src)) return NULL;
    g_src = src;
    buildNames();
    g_line = line;
    if (inClass(line)) return NULL;
    const char *a, *b;
    if (!lineCode(src, line, &a, &b) || a >= b) return NULL;
    char *hint = g_daHint;
    size_t hn = sizeof(g_daHint);
    if (isImport(a, b)) {
        snprintf(hint, hn, "this is Dart: Aether's builtins need no import, so leave out the line.");
        return withRest(hint, hn, line, line);
    }
    char out[2600];
    DaBuf o;
    binit(&o, out, sizeof(out));
    if (xlFnHeader(&o, a, b, false, line) && o.ok) {
        if (spanIs(a, b, out)) return NULL;
        snprintf(hint, hn, "this is Dart: in Aether the line is `%s`.", out);
        return withRest(hint, hn, line, line);
    }
    binit(&o, out, sizeof(out));
    /* `if (...) {`, `} else if (...) {`, `while (...) {`, `for (...) {` */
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
    if (startsWord(c, b, "if") || startsWord(c, b, "while") || startsWord(c, b, "for")) {
        if (!xlHead(&o, c, b, &rest, false, line)) return NULL;
        unsigned forms = dtFormsOf(a, b);
        int span = 0;
        rest = skipSp(rest, b);
        if (spanIs(rest, b, "{")) {
            bput(&o, " {");
            if (!closeFirst) span = joinBlock(&o, line);
        } else if (rest < b && *rest == '{' && b[-1] == '}') {
            bput(&o, " { ");
            if (!xlStmts(&o, rest + 1, b - 1)) return NULL;
            bput(&o, " }");
        } else if (rest < b && b[-1] == ';') {
            bput(&o, " { ");
            if (!xlStmt(&o, rest, b - 1)) return NULL;
            bput(&o, " }");
        } else
            return NULL;
        /* nothing Dart's on the line: not this file's */
        if (!o.ok || !forms) return NULL;
        if (span)
            snprintf(hint, hn, "this is Dart: in Aether lines %d to %d are `%s`.", line, span, out);
        else
            snprintf(hint, hn, "this is Dart: in Aether the line is `%s`.", out);
        return withRest(hint, hn, line, span ? span : line);
    }
    if (closeFirst) return NULL;
    /* a statement, over several lines whole */
    int last = line;
    unsigned forms = dtFormsOf(a, b);
    if (!(b > a && b[-1] == ';')) {
        if (!joinStmt(line, g_join, sizeof(g_join), &a, &b, &last)) return NULL;
        for (int l = line + 1; l <= last; l++) {
            const char *x, *y;
            if (lineCode(src, l, &x, &y)) forms |= dtFormsOf(x, y);
        }
    }
    if (!forms) return NULL;
    if (!xlStmts(&o, a, b) || !o.ok || !out[0]) return NULL;
    if (spanIs(a, b, out)) return NULL;
    if (last > line)
        snprintf(hint, hn, "this is Dart: in Aether lines %d to %d are `%s`.", line, last, out);
    else
        snprintf(hint, hn, "this is Dart: in Aether the line is `%s`.", out);
    return withRest(hint, hn, line, last);
}

const char *aetherDartLineHint(int line) {
    hintLinesReset();
    const char *src = aetherGetLastSource();
    unsigned long sum = src ? srcSum(src) : 0;
    /* a second error on the line: its own hint, not the same words again */
    if (sum && sum == g_lastSum && line == g_lastLine) return NULL;
    const char *h = dtHint(line);
    g_src = NULL;
    if (h && !aetherStderrMuted()) {
        g_lastSum = sum;
        g_lastLine = line;
    }
    return h;
}

/* The line's hint for a warning on it, FMT-001's on `print('$n: ${avg.toStringAsFixed(1)}');`
 * (a model tester's round 897: it told `print(n, ..., ", avg ${avg.toStringAsFixed(1)}")`, the
 * Dart call left inside the text and the line outside `fx`). The line's error, if any, is told the
 * same words. */
const char *aetherDartLineHintForWarning(int line) {
    hintLinesReset();
    const char *h = dtHint(line);
    g_src = NULL;
    return h;
}
