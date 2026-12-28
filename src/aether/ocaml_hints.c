/* OCaml lines in Aether's words.
 *
 * A hurried model with OCaml habits writes `let lines = [ "a"; "b" ]`,
 * `let skipped = ref 0` with `incr skipped` and `!skipped`, `Hashtbl.create
 * 16`, a function as `let is_time t = match String.split_on_char ':' t with |
 * [h; m] -> ... | _ -> false`, `let () =` for its entry, `List.iter (fun line
 * -> ...) lines`, `Printf.printf "%s: %d\n" lvl n`, and `Hashtbl.fold` into a
 * list of pairs sorted by `List.sort (fun (a, x) (b, y) -> ...)` (a model
 * tester's OCaml series, round 1045, 2026-12-08). Each such line drew
 * "missing operator or `=` between ..." or "expected ')' to close argument
 * list" with a hint that told no line. When the program is plainly OCaml, an
 * error on an OCaml line is told the line as Aether writes it, and, as for
 * Elixir (elixir_hints.c), the first hint ends with the count of the other
 * OCaml lines and the Aether form of each OCaml form they use.
 *
 * Pairs: Aether's lists hold no tuples. A program that gathers its table into
 * pairs with `Hashtbl.fold (fun k v acc -> (k, v) :: acc) m []` is told a
 * record, `type Pair { k: Text; v: Int; }`, named after the fold's own
 * names, and its `fst p`, `snd p`, `List.sort` and `List.iter (fun (a, b) ->
 * ...)` lines are told with those fields.
 *
 * aetherOcamlLineHint(line) gives that hint, or NULL when the program is not
 * OCaml or the line is not one this file knows. */

#include "aether/fsharp_hints.h"
#include "aether/ocaml_hints.h"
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
} OBuf;

static void bputn(OBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(OBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bfmt(OBuf *b, const char *fmt, ...) {
    char tmp[1400];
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

static void binit(OBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = true;
    s[0] = '\0';
}

static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }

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

static bool endsWith(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return (size_t)(b - a) >= wl && strncmp(b - wl, w, wl) == 0;
}

static bool endsWord(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    return endsWith(a, b, w) && (b - wl == a || !wordCh(b[-(long)wl - 1]));
}

static const char *skipSp(const char *c, const char *b) {
    while (c < b && (*c == ' ' || *c == '\t')) c++;
    return c;
}

static const char *wordEnd(const char *c, const char *b) {
    while (c < b && wordCh(*c)) c++;
    return c;
}

/* A name with its modules, `String.split_on_char`. */
static const char *dottedEnd(const char *c, const char *b) {
    const char *e = wordEnd(c, b);
    while (e + 1 < b && *e == '.' && (isalpha((unsigned char)e[1]) || e[1] == '_')) e = wordEnd(e + 1, b);
    return e;
}

static const char *lineAt(const char *src, int line) { return hintLineAt(src, line); }

static const char *lineEnd(const char *ls) {
    const char *e = strchr(ls, '\n');
    return e ? e : ls + strlen(ls);
}

static int indentOf(const char *ls) {
    int n = 0;
    while (ls[n] == ' ' || ls[n] == '\t') n++;
    return n;
}

/* The closing quote of the string that opens at q, or b. */
static const char *skipQuote(const char *q, const char *b) {
    for (q++; q < b && *q != '"'; q++)
        if (*q == '\\' && q + 1 < b) q++;
    return q < b ? q : b;
}

/* The end of a char literal at q (`'c'`, `'\n'`), or NULL. */
static const char *charLitEnd(const char *q, const char *b) {
    if (q + 2 < b && q[1] != '\\' && q[1] != '\'' && q[2] == '\'') return q + 3;
    if (q + 3 < b && q[1] == '\\' && q[3] == '\'') return q + 4;
    return NULL;
}

/* The code of [a, b) before a `(*` comment. */
static const char *codeEnd(const char *a, const char *b) {
    for (const char *q = a; q < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            continue;
        }
        if (*q == '\'') {
            const char *e = charLitEnd(q, b);
            if (e) q = e - 1;
            continue;
        }
        if (q + 1 < b && q[0] == '(' && q[1] == '*') return q;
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

static int lineOfPtr(const char *src, const char *at) {
    int n = 1;
    for (const char *c = src; c < at && *c; c++)
        if (*c == '\n') n++;
    return n;
}

static unsigned long srcSum(const char *src) {
    unsigned long h = 5381;
    for (const char *c = src; *c; c++) h = h * 33 + (unsigned char)*c;
    return h ? h : 1;
}

/* The bracket that closes the one at `open`, strings and char literals
 * skipped, or NULL before b. */
static const char *matchClose(const char *open, const char *b) {
    int d = 0;
    for (const char *q = open; q < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            if (q >= b) return NULL;
            continue;
        }
        if (*q == '\'') {
            const char *e = charLitEnd(q, b);
            if (e) q = e - 1;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') {
            if (--d == 0) return q;
            if (d < 0) return NULL;
        }
    }
    return NULL;
}

/* The top-level pieces of [a, b) split at `sep`. */
static int splitAt(const char *a, const char *b, char sep, const char **pa, const char **pb, int max) {
    int n = 0, d = 0;
    const char *s = a;
    const char *x0 = a, *y0 = b;
    trim(&x0, &y0);
    if (x0 >= y0) return 0;
    for (const char *q = a; q <= b; q++) {
        if (q < b && *q == '"') {
            q = skipQuote(q, b);
            continue;
        }
        if (q < b && *q == '\'') {
            const char *e = charLitEnd(q, b);
            if (e) q = e - 1;
            continue;
        }
        if (q < b && (*q == '(' || *q == '[' || *q == '{')) d++;
        else if (q < b && (*q == ')' || *q == ']' || *q == '}')) d--;
        else if (q == b || (*q == sep && d == 0)) {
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

/* The top-level keyword `w` (a whole word) in [a, b), or NULL. */
static const char *keywordAt(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    int d = 0;
    for (const char *q = a; q + wl <= b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            if (q >= b) return NULL;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
        else if (d == 0 && strncmp(q, w, wl) == 0 && (q == a || !wordCh(q[-1])) &&
                 (q + wl == b || !wordCh(q[wl])))
            return q;
    }
    return NULL;
}

/* The top-level operator `op` in [a, b), or NULL. */
static const char *opAt(const char *a, const char *b, const char *op) {
    size_t ol = strlen(op);
    int d = 0;
    for (const char *q = a; q + ol <= b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            if (q >= b) return NULL;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
        else if (d == 0 && strncmp(q, op, ol) == 0) return q;
    }
    return NULL;
}

static PSCAL_THREAD_LOCAL const char *g_src;
/* the program the note on the other lines was given for, and the last line
 * hinted: the note once per program, a line's hint once */
static PSCAL_THREAD_LOCAL unsigned long g_noteSum, g_lastSum;
static PSCAL_THREAD_LOCAL int g_lastLine;
static PSCAL_THREAD_LOCAL char g_ocHint[3000];
/* the record a fold's pairs become: `Pair { k: Text; v: Int; }` */
static PSCAL_THREAD_LOCAL char g_pairK[32], g_pairV[32];
/* the told line dropped a `(fun ...)` argument */
static PSCAL_THREAD_LOCAL bool g_droppedFun;
/* the program declares `type Pair` already */
static PSCAL_THREAD_LOCAL bool g_pairDeclared;

/* ---- telling OCaml from the rest ---- */

static bool looksLikeOcaml(const char *src) {
    unsigned marks = 0;
    bool strong = false;
    int n = lineCount(src);
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(src, l, &a, &b) || a >= b) continue;
        if (startsWith(a, b, "let () =")) marks |= 1u << 0;
        if (strstr(a, "Printf.printf") && strstr(a, "Printf.printf") < b) marks |= 1u << 1;
        for (const char *q = a; q + 15 < b && !strong; q++)
            if ((q == a || !wordCh(q[-1])) &&
                (strncmp(q, "Printf.printf \"", 15) == 0 || strncmp(q, "Printf.sprintf \"", 16) == 0))
                strong = true;
        if (startsWord(a, b, "print_endline") || startsWord(a, b, "print_string")) marks |= 1u << 2;
        for (const char *q = a; q + 5 < b; q++)
            if (strncmp(q, "List.", 5) == 0 && (q == a || !wordCh(q[-1]))) { marks |= 1u << 3; break; }
        for (const char *q = a; q + 8 < b; q++)
            if (strncmp(q, "Hashtbl.", 8) == 0) { marks |= 1u << 4; break; }
        for (const char *q = a; q + 7 < b; q++)
            if (strncmp(q, "String.", 7) == 0 && (q == a || !wordCh(q[-1])) && q[7] >= 'a' && q[7] <= 'z') {
                marks |= 1u << 5;
                break;
            }
        for (const char *q = a; q + 13 < b; q++)
            if (strncmp(q, "int_of_string", 13) == 0 || strncmp(q, "string_of_int", 13) == 0) { marks |= 1u << 6; break; }
        if (startsWord(a, b, "incr") || startsWord(a, b, "decr")) marks |= 1u << 7;
        for (const char *q = a; q + 5 < b; q++)
            if (strncmp(q, "= ref ", 6) == 0) { marks |= 1u << 7; break; }
        if (startsWord(a, b, "let") && endsWord(a, b, "in")) marks |= 1u << 8;
        if (startsWith(a, b, "let rec ")) marks |= 1u << 9;
        if (startsWith(a, b, "| _ ->") || (startsWord(a, b, "match") && endsWord(a, b, "with")))
            marks |= 1u << 10;
        if (endsWith(a, b, ";;")) marks |= 1u << 11;
        for (const char *q = a; q + 5 < b; q++)
            if (strncmp(q, "(fun ", 5) == 0) { marks |= 1u << 12; break; }
    }
    int k = 0;
    for (unsigned m = marks; m; m &= m - 1) k++;
    /* `Printf.printf "fmt" a b` is OCaml's alone: the last lines of a
     * program mended from the top hold little else */
    return k >= 3 || strong;
}

/* `Hashtbl.fold (fun k v acc -> (k, v) :: acc) m []` anywhere: its names. */
static void findPairNames(const char *src) {
    g_pairK[0] = g_pairV[0] = '\0';
    g_pairDeclared = false;
    /* a `type Pair { ... }` declared already, by the fold's hint or another
     * (a model tester's round 1058 took TUP-001's `a` and `b`): its first two
     * field names, on one line or several */
    const char *q = strstr(src, "type Pair {");
    if (q) {
        q += 11;
        const char *e = strchr(q, '}');
        if (e) {
            const char *k0 = q;
            while (k0 < e && isspace((unsigned char)*k0)) k0++;
            const char *k1 = wordEnd(k0, e);
            const char *semi = memchr(k1, ';', (size_t)(e - k1));
            const char *v0 = semi ? semi + 1 : e;
            while (v0 < e && isspace((unsigned char)*v0)) v0++;
            const char *v1 = wordEnd(v0, e);
            const char *c = k1;
            while (c < e && *c == ' ') c++;
            if (k1 > k0 && c < e && *c == ':' && v1 > v0 && k1 - k0 < 31 && v1 - v0 < 31) {
                snprintf(g_pairK, sizeof(g_pairK), "%.*s", (int)(k1 - k0), k0);
                snprintf(g_pairV, sizeof(g_pairV), "%.*s", (int)(v1 - v0), v0);
                g_pairDeclared = true;
                return;
            }
        }
    }
    /* `Hashtbl.fold (fun k v acc -> (k, v) :: acc) m []`: its names */
    q = strstr(src, "Hashtbl.fold (fun ");
    if (!q) return;
    q += 18;
    const char *e = lineEnd(q);
    const char *k0 = skipSp(q, e), *k1 = wordEnd(k0, e);
    const char *v0 = skipSp(k1, e), *v1 = wordEnd(v0, e);
    if (k1 == k0 || v1 == v0 || k1 - k0 >= 31 || v1 - v0 >= 31) return;
    snprintf(g_pairK, sizeof(g_pairK), "%.*s", (int)(k1 - k0), k0);
    snprintf(g_pairV, sizeof(g_pairV), "%.*s", (int)(v1 - v0), v0);
}

/* ---- expressions ---- */

enum { OT_ATOM, OT_OP };
typedef struct {
    const char *a, *b;
    int kind;
} OTok;

static bool isKeyword(const char *a, const char *b) {
    static const char *const kw[] = { "fun", "function", "match", "with", "let", "in", "then", "else",
                                "begin", "end", "if", "when", "of", "rec", "do", "done", "for", "while", NULL };
    for (int i = 0; kw[i]; i++)
        if (spanIs(a, b, kw[i])) return true;
    return false;
}

static int otokens(const char *a, const char *b, OTok *t, int max) {
    int n = 0;
    const char *q = skipSp(a, b);
    while (q < b) {
        if (n >= max) return -1;
        const char *s = q;
        int kind = OT_ATOM;
        if (*q == '"') {
            q = skipQuote(q, b);
            if (q >= b) return -1;
            q++;
        } else if (*q == '\'') {
            const char *e = charLitEnd(q, b);
            if (!e) return -1;
            q = e;
        } else if (*q == '(' || *q == '[') {
            const char *c = matchClose(q, b);
            if (!c) return -1;
            q = c + 1;
        } else if (*q == '!' && q + 1 < b && (isalpha((unsigned char)q[1]) || q[1] == '_')) {
            q = wordEnd(q + 1, b);
        } else if (*q == '~' && q + 1 < b && isalpha((unsigned char)q[1])) {
            q = wordEnd(q + 1, b);
            if (q >= b || *q != ':') return -1;
            q++;
            if (q >= b) return -1;
            if (*q == '(') {
                const char *c = matchClose(q, b);
                if (!c) return -1;
                q = c + 1;
            } else if (*q == '"') {
                q = skipQuote(q, b) + 1;
            } else {
                const char *w = q;
                if (*q == '-') q++;
                q = dottedEnd(q, b);
                if (q == w) return -1;
            }
        } else if (isdigit((unsigned char)*q) ||
                   (*q == '-' && q + 1 < b && isdigit((unsigned char)q[1]) && (n == 0 || t[n - 1].kind == OT_OP))) {
            q++;
            while (q < b && (isdigit((unsigned char)*q) || *q == '.' || *q == '_')) q++;
        } else if (isalpha((unsigned char)*q) || *q == '_') {
            q = dottedEnd(q, b);
            if (isKeyword(s, q)) return -1;
            if (spanIs(s, q, "mod") || spanIs(s, q, "land") || spanIs(s, q, "lor")) kind = OT_OP;
        } else {
            static const char *const ops[] = { "<>", "<=", ">=", "&&", "||", "::", "->", ":=", "==", "!=", "=", "<", ">",
                                         "+.", "-.", "*.", "/.", "+", "-", "*", "/", "^", "@", ",", NULL };
            int i = 0;
            for (; ops[i]; i++)
                if (startsWith(q, b, ops[i])) break;
            if (!ops[i]) return -1;
            q += strlen(ops[i]);
            kind = OT_OP;
        }
        t[n].a = s;
        t[n].b = q;
        t[n].kind = kind;
        n++;
        q = skipSp(q, b);
    }
    return n;
}

static bool xlExpr(OBuf *o, const char *a, const char *b, int depth);

static bool isWordTok(const OTok *t) {
    return t->kind == OT_ATOM && (isalpha((unsigned char)*t->a) || *t->a == '_') && dottedEnd(t->a, t->b) == t->b;
}

static bool hasTopComma(const char *a, const char *b) { return opAt(a, b, ",") != NULL; }

/* One atom: a string, a char as a one-letter Text, a number, a name, `!r`,
 * a list, or a parenthesised expression. */
static bool xlAtom(OBuf *o, const OTok *t, int depth) {
    const char *a = t->a, *b = t->b;
    if (*a == '"') {
        bputn(o, a, (size_t)(b - a));
        return true;
    }
    if (*a == '\'') {
        if (a[1] == '"') bput(o, "\"\\\"\"");
        else if (a[1] == '\\' && a[2] == '\'') bput(o, "\"'\"");
        else {
            bput(o, "\"");
            bputn(o, a + 1, (size_t)(b - a - 2));
            bput(o, "\"");
        }
        return true;
    }
    if (*a == '!') {
        bputn(o, a + 1, (size_t)(b - a - 1));
        return true;
    }
    if (*a == '[') {
        const char *ia = a + 1, *ib = b - 1;
        trim(&ia, &ib);
        if (ia >= ib) {
            bput(o, "[]");
            return true;
        }
        const char *pa[32], *pb[32];
        int n = splitAt(ia, ib, ';', pa, pb, 32);
        if (n <= 0) return false;
        bput(o, "[");
        for (int i = 0; i < n; i++) {
            if (i) bput(o, ", ");
            if (!xlExpr(o, pa[i], pb[i], depth + 1)) return false;
        }
        bput(o, "]");
        return true;
    }
    if (*a == '(') {
        const char *ia = a + 1, *ib = b - 1;
        trim(&ia, &ib);
        if (ia >= ib) return false; /* `()` */
        bput(o, "(");
        if (!xlExpr(o, ia, ib, depth + 1)) return false;
        bput(o, ")");
        return true;
    }
    if (*a == '~') return false;
    if (isdigit((unsigned char)*a) || *a == '-') {
        bputn(o, a, (size_t)(b - a));
        return true;
    }
    if (isWordTok(t)) {
        for (const char *c = a; c < b; c++)
            if (*c == '.') return false; /* a library value on its own */
        bputn(o, a, (size_t)(b - a));
        return true;
    }
    return false;
}

/* An argument: a parenthesised one loses its parentheses unless it is a pair. */
static bool xlArg(OBuf *o, const OTok *t, int depth) {
    if (pscalStackLow()) return false;
    if (*t->a == '(') {
        const char *ia = t->a + 1, *ib = t->b - 1;
        trim(&ia, &ib);
        if (ia < ib && !hasTopComma(ia, ib)) return xlExpr(o, ia, ib, depth + 1);
    }
    return xlAtom(o, t, depth);
}

/* An argument in a spot an operator binds: parenthesised when it has a space. */
static bool xlArgTight(OBuf *o, const OTok *t, int depth) {
    char tmp[600];
    OBuf x;
    binit(&x, tmp, sizeof(tmp));
    if (!xlArg(&x, t, depth) || !x.ok) return false;
    if (strchr(tmp, ' ')) bfmt(o, "(%s)", tmp);
    else bput(o, tmp);
    return true;
}

/* `f a b` as Aether writes it. */
static bool xlApp(OBuf *o, const OTok *t, int n, int depth) {
    if (pscalStackLow()) return false;
    if (n == 1) return xlAtom(o, t, depth);
    if (!isWordTok(&t[0])) return false;
    const char *na = t[0].a, *nb = t[0].b;
    int argc = n - 1;
    const OTok *g = t + 1;
#define NAME(s) spanIs(na, nb, s)
    if (NAME("Option.value") && argc == 2 && *g[0].a == '(' && startsWith(g[1].a, g[1].b, "~default:")) {
        OTok in[8];
        const char *ia = g[0].a + 1, *ib = g[0].b - 1;
        int m = otokens(ia, ib, in, 8);
        if (m != 3 || !spanIs(in[0].a, in[0].b, "Hashtbl.find_opt")) return false;
        OTok d = { g[1].a + 9, g[1].b, OT_ATOM };
        bput(o, "get(");
        if (!xlArg(o, &in[1], depth) ) return false;
        bput(o, ", ");
        if (!xlArg(o, &in[2], depth)) return false;
        bput(o, ", ");
        if (!xlArg(o, &d, depth)) return false;
        bput(o, ")");
        return true;
    }
    static const struct {
        const char *name;
        int argc;
        const char *pre, *mid, *post; /* pre a0 mid a1 post, or a template below */
    } kOne[] = {
        { "String.length", 1, "length(", NULL, ")" },
        { "List.length", 1, "length(", NULL, ")" },
        { "Array.length", 1, "length(", NULL, ")" },
        { "String.trim", 1, "trim(", NULL, ")" },
        { "String.uppercase_ascii", 1, "upper(", NULL, ")" },
        { "String.lowercase_ascii", 1, "lower(", NULL, ")" },
        { "int_of_string_opt", 1, "try_parse_int(", NULL, ")" },
        { "int_of_string", 1, "parse_int(", NULL, ")" },
        { "float_of_string", 1, "parse_float(", NULL, ")" },
        { "string_of_int", 1, "int_to_text(", NULL, ")" },
        { "float_of_int", 1, "real(", NULL, ")" },
        { "abs", 1, "abs(", NULL, ")" },
        { "Hashtbl.mem", 2, "has(", ", ", ")" },
        { "max", 2, "max(", ", ", ")" },
        { "min", 2, "min(", ", ", ")" },
        { "compare", 2, "compare(", ", ", ")" },
        { "String.compare", 2, "compare(", ", ", ")" },
    };
    for (size_t i = 0; i < sizeof(kOne) / sizeof(kOne[0]); i++) {
        if (!NAME(kOne[i].name)) continue;
        if (argc != kOne[i].argc) return false;
        bput(o, kOne[i].pre);
        if (!xlArg(o, &g[0], depth)) return false;
        if (argc == 2) {
            bput(o, kOne[i].mid);
            if (!xlArg(o, &g[1], depth)) return false;
        }
        bput(o, kOne[i].post);
        return true;
    }
    if (NAME("String.concat") && argc == 2) {
        bput(o, "join(");
        if (!xlArg(o, &g[1], depth)) return false;
        bput(o, ", ");
        if (!xlArg(o, &g[0], depth)) return false;
        bput(o, ")");
        return true;
    }
    if (NAME("String.split_on_char") && argc == 2) {
        bput(o, "split(");
        if (!xlArg(o, &g[1], depth)) return false;
        bput(o, ", ");
        if (!xlArg(o, &g[0], depth)) return false;
        bput(o, ")");
        return true;
    }
    if (NAME("String.sub") && argc == 3 && spanIs(g[1].a, g[1].b, "0")) {
        if (!xlArgTight(o, &g[0], depth)) return false;
        bput(o, "[0..");
        if (!xlArgTight(o, &g[2], depth)) return false;
        bput(o, "]");
        return true;
    }
    if (NAME("String.sub") && argc == 3) {
        if (!xlArgTight(o, &g[0], depth)) return false;
        bput(o, "[");
        if (!xlArgTight(o, &g[1], depth)) return false;
        bput(o, "..");
        if (!xlArgTight(o, &g[1], depth)) return false;
        bput(o, " + ");
        if (!xlArgTight(o, &g[2], depth)) return false;
        bput(o, "]");
        return true;
    }
    if ((NAME("Hashtbl.find") || NAME("List.nth")) && argc == 2) {
        if (!xlArgTight(o, &g[0], depth)) return false;
        bput(o, "[");
        if (!xlArg(o, &g[1], depth)) return false;
        bput(o, "]");
        return true;
    }
    if (NAME("List.hd") && argc == 1) {
        if (!xlArgTight(o, &g[0], depth)) return false;
        bput(o, "[0]");
        return true;
    }
    if (NAME("not") && argc == 1) {
        bput(o, "!");
        return xlArgTight(o, &g[0], depth);
    }
    if ((NAME("fst") || NAME("snd")) && argc == 1 && g_pairK[0]) {
        if (!xlArgTight(o, &g[0], depth)) return false;
        bfmt(o, ".%s", NAME("fst") ? g_pairK : g_pairV);
        return true;
    }
#undef NAME
    for (const char *c = na; c < nb; c++)
        if (*c == '.') return false; /* a library call this file does not know */
    if (spanIs(na, nb, "fst") || spanIs(na, nb, "snd") || spanIs(na, nb, "ref") || spanIs(na, nb, "ignore"))
        return false;
    /* the program's own function: a `(fun ...)` argument is dropped (Aether
     * passes no functions), and a pair is the fold's `Pair` record */
    bputn(o, na, (size_t)(nb - na));
    bput(o, "(");
    int put = 0;
    for (int i = 0; i < argc; i++) {
        if (*g[i].a == '(' && startsWord(skipSp(g[i].a + 1, g[i].b), g[i].b, "fun")) {
            g_droppedFun = true;
            continue;
        }
        if (put++) bput(o, ", ");
        if (*g[i].a == '(' && g_pairK[0]) {
            const char *pa[3], *pb[3];
            if (splitAt(g[i].a + 1, g[i].b - 1, ',', pa, pb, 3) == 2) {
                bfmt(o, "new Pair { %s: ", g_pairK);
                if (!xlExpr(o, pa[0], pb[0], depth + 1)) return false;
                bfmt(o, ", %s: ", g_pairV);
                if (!xlExpr(o, pa[1], pb[1], depth + 1)) return false;
                bput(o, " }");
                continue;
            }
        }
        if (!xlArg(o, &g[i], depth)) return false;
    }
    bput(o, ")");
    return true;
}

static bool xlExpr(OBuf *o, const char *a, const char *b, int depth) {
    if (depth > 6) return false;
    trim(&a, &b);
    if (a >= b) return false;
    OTok t[48];
    int n = otokens(a, b, t, 48);
    if (n <= 0) return false;
    int i = 0;
    bool wantOperand = true;
    while (i < n) {
        if (t[i].kind == OT_OP) {
            const char *oa = t[i].a, *ob = t[i].b;
            if (wantOperand) {
                if (spanIs(oa, ob, "-") || spanIs(oa, ob, "-.")) bput(o, "-");
                else return false;
                i++;
                continue;
            }
            const char *out = NULL;
            if (spanIs(oa, ob, "=") || spanIs(oa, ob, "==")) out = " == ";
            else if (spanIs(oa, ob, "<>") || spanIs(oa, ob, "!=")) out = " != ";
            else if (spanIs(oa, ob, "^") || spanIs(oa, ob, "@") || spanIs(oa, ob, "+.")) out = " + ";
            else if (spanIs(oa, ob, "-.")) out = " - ";
            else if (spanIs(oa, ob, "*.")) out = " * ";
            else if (spanIs(oa, ob, "/.")) out = " / ";
            else if (spanIs(oa, ob, "mod")) out = " % ";
            else if (spanIs(oa, ob, ",")) out = ", ";
            else if (spanIs(oa, ob, "::") || spanIs(oa, ob, "->") || spanIs(oa, ob, ":=") || spanIs(oa, ob, "land") ||
                     spanIs(oa, ob, "lor"))
                return false;
            if (out) bput(o, out);
            else {
                bput(o, " ");
                bputn(o, oa, (size_t)(ob - oa));
                bput(o, " ");
            }
            wantOperand = true;
            i++;
            continue;
        }
        int j = i;
        while (j < n && t[j].kind == OT_ATOM) j++;
        if (!xlApp(o, t + i, j - i, depth)) return false;
        wantOperand = false;
        i = j;
    }
    return !wantOperand && o->ok;
}

/* ---- statements ---- */

static bool xlStmt(OBuf *o, const char *a, const char *b, int depth, bool value);
static bool subNames(const char *in, char *out, size_t n, char nm[][32], char rep[][48], int k);

/* [a, b) without a trailing `;;`, `;` or, after a `let`, ` in`. */
static void stripTail(const char **a, const char **b) {
    trim(a, b);
    while (*b > *a && ((*b)[-1] == ';')) (*b)--;
    trim(a, b);
    if (startsWord(*a, *b, "let") && endsWord(*a, *b, "in")) {
        *b -= 2;
        trim(a, b);
    }
}

/* `if c then x else y` with `then` and `else` at the top level. */
static bool xlIf(OBuf *o, const char *a, const char *b, int depth, bool value) {
    const char *th = keywordAt(a, b, "then");
    if (!th) return false;
    const char *el = keywordAt(th + 4, b, "else");
    bput(o, "if ");
    if (!xlExpr(o, a + 2, th, depth + 1)) return false;
    bput(o, " { ");
    if (!xlStmt(o, th + 4, el ? el : b, depth + 1, value)) return false;
    bput(o, " }");
    if (el) {
        bput(o, " else { ");
        if (!xlStmt(o, el + 4, b, depth + 1, value)) return false;
        bput(o, " }");
    }
    return true;
}

/* One OCaml statement as Aether's: a `let`, a ref's `incr`, `:=`, a table's
 * `replace`, a print, an `if`, a one-line `List.iter`, or a call. With
 * `value`, an expression is the function's value: `ret e;`. */
static bool xlStmt(OBuf *o, const char *a, const char *b, int depth, bool value) {
    if (pscalStackLow()) return false;
    if (depth > 5) return false;
    stripTail(&a, &b);
    if (a >= b) return false;
    /* a sequence, `a; b` */
    {
        const char *pa[8], *pb[8];
        int n = splitAt(a, b, ';', pa, pb, 8);
        if (n > 1) {
            for (int i = 0; i < n; i++) {
                if (pa[i] >= pb[i]) continue;
                if (i) bput(o, " ");
                if (!xlStmt(o, pa[i], pb[i], depth + 1, value && i == n - 1)) return false;
            }
            return true;
        }
    }
    if (startsWord(a, b, "if")) return xlIf(o, a, b, depth, value);
    if (startsWord(a, b, "let")) {
        const char *q = skipSp(a + 3, b);
        if (*q == '(' || startsWord(q, b, "rec")) return false;
        const char *n0 = q, *n1 = wordEnd(q, b);
        if (n1 == n0) return false;
        q = skipSp(n1, b);
        if (q >= b || *q != '=' || (q + 1 < b && q[1] == '=')) return false;
        const char *r = skipSp(q + 1, b);
        if (startsWord(r, b, "ref")) {
            bfmt(o, "let %.*s = ", (int)(n1 - n0), n0);
            if (!xlExpr(o, r + 3, b, depth + 1)) return false;
            bput(o, ";");
            return true;
        }
        if (startsWord(r, b, "Hashtbl.create")) {
            bfmt(o, "let %.*s: Map[Text, Int] = {};", (int)(n1 - n0), n0);
            return true;
        }
        if (startsWord(r, b, "match") || startsWord(r, b, "fun") || startsWord(r, b, "function")) return false;
        bfmt(o, "let %.*s = ", (int)(n1 - n0), n0);
        if (!xlExpr(o, r, b, depth + 1)) return false;
        bput(o, ";");
        return true;
    }
    if (startsWord(a, b, "incr") || startsWord(a, b, "decr")) {
        const char *x0 = skipSp(a + 4, b), *x1 = wordEnd(x0, b);
        if (x1 == x0 || skipSp(x1, b) != b) return false;
        bfmt(o, "%.*s %s= 1;", (int)(x1 - x0), x0, *a == 'i' ? "+" : "-");
        return true;
    }
    const char *as = opAt(a, b, ":=");
    if (as) {
        const char *x0 = a, *x1 = as;
        trim(&x0, &x1);
        if (wordEnd(x0, x1) != x1 || x1 == x0) return false;
        bfmt(o, "%.*s = ", (int)(x1 - x0), x0);
        if (!xlExpr(o, as + 2, b, depth + 1)) return false;
        bput(o, ";");
        return true;
    }
    OTok t[24];
    int n = otokens(a, b, t, 24);
    if (startsWord(a, b, "List.iter")) {
        /* `List.iter (fun x -> body) xs` on one line */
        const char *p = skipSp(a + 9, b);
        if (p >= b || *p != '(') return false;
        const char *c = matchClose(p, b);
        if (!c) return false;
        const char *f = skipSp(p + 1, c);
        if (!startsWord(f, c, "fun")) return false;
        f = skipSp(f + 3, c);
        const char *ar = opAt(f, c, "->");
        if (!ar) return false;
        const char *x0 = f, *x1 = ar;
        trim(&x0, &x1);
        const char *xs0 = skipSp(c + 1, b), *xs1 = b;
        trim(&xs0, &xs1);
        if (xs0 >= xs1) return false;
        char body[700];
        OBuf bb;
        binit(&bb, body, sizeof(body));
        if (*x0 == '(' && g_pairK[0]) {
            /* `(fun (lvl, n) -> ...)` over the pairs: a record's fields */
            const char *pa[2], *pb[2];
            if (splitAt(x0 + 1, x1 - 1, ',', pa, pb, 2) != 2) return false;
            char inner[700];
            OBuf ib;
            binit(&ib, inner, sizeof(inner));
            if (!xlStmt(&ib, ar + 2, c, depth + 1, false) || !ib.ok) return false;
            /* each name of the pattern becomes `p.k` / `p.v` */
            char nm[2][32], rp[2][48];
            for (int k = 0; k < 2; k++) {
                if (wordEnd(pa[k], pb[k]) != pb[k] || pb[k] - pa[k] >= 31) return false;
                snprintf(nm[k], 32, "%.*s", (int)(pb[k] - pa[k]), pa[k]);
                snprintf(rp[k], 48, "p.%s", k ? g_pairV : g_pairK);
            }
            if (!subNames(inner, body, sizeof(body), nm, rp, 2)) return false;
            bput(o, "loop p in ");
            if (!xlExpr(o, xs0, xs1, depth + 1)) return false;
            bfmt(o, " { %s }", body);
            return true;
        }
        if (wordEnd(x0, x1) != x1 || x1 == x0) return false;
        if (!xlStmt(&bb, ar + 2, c, depth + 1, false) || !bb.ok) return false;
        bfmt(o, "loop %.*s in ", (int)(x1 - x0), x0);
        if (!xlExpr(o, xs0, xs1, depth + 1)) return false;
        bfmt(o, " { %s }", body);
        return true;
    }
    if (n <= 0) return false;
    if (isWordTok(&t[0])) {
        const char *na = t[0].a, *nb = t[0].b;
        if ((spanIs(na, nb, "Hashtbl.replace") || spanIs(na, nb, "Hashtbl.add")) && n == 4) {
            if (!xlArgTight(o, &t[1], depth)) return false;
            bput(o, "[");
            if (!xlArg(o, &t[2], depth)) return false;
            bput(o, "] = ");
            if (!xlArg(o, &t[3], depth)) return false;
            bput(o, ";");
            return true;
        }
        if (spanIs(na, nb, "Printf.printf") && n >= 2 && *t[1].a == '"') {
            bput(o, "fx { printf(");
            bputn(o, t[1].a, (size_t)(t[1].b - t[1].a));
            for (int i = 2; i < n; i++) {
                if (t[i].kind != OT_ATOM) return false;
                bput(o, ", ");
                if (!xlArg(o, &t[i], depth)) return false;
            }
            bput(o, "); }");
            return true;
        }
        if ((spanIs(na, nb, "print_endline") || spanIs(na, nb, "print_string") || spanIs(na, nb, "print_int")) &&
            n >= 2) {
            bfmt(o, "fx { %s(", spanIs(na, nb, "print_endline") ? "println" : "print");
            if (!xlExpr(o, t[1].a, b, depth + 1)) return false;
            bput(o, "); }");
            return true;
        }
    }
    if (value) {
        bput(o, "ret ");
        if (!xlExpr(o, a, b, depth + 1)) return false;
        bput(o, ";");
        return true;
    }
    /* a call as a statement */
    if (n < 2 || !isWordTok(&t[0])) return false;
    for (int i = 1; i < n; i++)
        if (t[i].kind != OT_ATOM) return false;
    if (!xlExpr(o, a, b, depth + 1)) return false;
    bput(o, ";");
    return true;
}

/* ---- the other lines ---- */

enum {
    OF_REF = 1u << 0,
    OF_IN = 1u << 1,
    OF_FN = 1u << 2,
    OF_MATCH = 1u << 3,
    OF_ITER = 1u << 4,
    OF_PRINT = 1u << 5,
    OF_HASH = 1u << 6,
    OF_STRING = 1u << 7,
    OF_SORT = 1u << 8,
    OF_IF = 1u << 9,
    OF_OPS = 1u << 10,
    OF_PAIRS = 1u << 11,
};

static bool spanHas(const char *a, const char *b, const char *w) {
    size_t wl = strlen(w);
    for (const char *c = a; c + wl <= b; c++)
        if (strncmp(c, w, wl) == 0) return true;
    return false;
}

static unsigned ocFormsOf(const char *a, const char *b) {
    unsigned f = 0;
    if (spanHas(a, b, "= ref ") || startsWord(a, b, "incr") || startsWord(a, b, "decr") || spanHas(a, b, ":="))
        f |= OF_REF;
    for (const char *q = a; q + 1 < b; q++)
        if (*q == '!' && (isalpha((unsigned char)q[1]) || q[1] == '_') && (q == a || !wordCh(q[-1]))) f |= OF_REF;
    if (startsWord(a, b, "let") && endsWord(a, b, "in")) f |= OF_IN;
    if (startsWith(a, b, "let ()") || (startsWord(a, b, "let") && endsWith(a, b, "=")) || startsWith(a, b, "let rec "))
        f |= OF_FN;
    if (startsWord(a, b, "match") || startsWith(a, b, "(match") || startsWith(a, b, "|")) f |= OF_MATCH;
    if (spanHas(a, b, "List.iter")) f |= OF_ITER;
    if (spanHas(a, b, "Printf.printf") || spanHas(a, b, "print_endline") || spanHas(a, b, "print_string")) f |= OF_PRINT;
    if (spanHas(a, b, "Hashtbl.") && !spanHas(a, b, "Hashtbl.fold")) f |= OF_HASH;
    if (spanHas(a, b, "String.") || spanHas(a, b, "int_of_string") || spanHas(a, b, "string_of_int") ||
        spanHas(a, b, "List.length"))
        f |= OF_STRING;
    if (spanHas(a, b, "List.sort")) f |= OF_SORT;
    if (keywordAt(a, b, "then")) f |= OF_IF;
    if (spanHas(a, b, "<>") || spanHas(a, b, " ^ ") || spanHas(a, b, " mod ")) f |= OF_OPS;
    if (spanHas(a, b, "Hashtbl.fold") || spanHas(a, b, "fst ") || spanHas(a, b, "snd ") || spanHas(a, b, ":: acc"))
        f |= OF_PAIRS;
    return f;
}

static int formItems(unsigned forms, const char **items) {
    static const struct {
        unsigned f;
        const char *text;
    } kItems[] = {
        { OF_FN, "a function is `fn f(x: T) -> R { ... }`, its value given with `ret`, and `let () =` is "
                 "`fn main() -> Void {`" },
        { OF_REF, "a variable changes in place: `let n = ref 0` is `let n = 0;`, `incr n` is `n += 1;`, `n := v` is "
                  "`n = v;` and `!n` is `n`" },
        { OF_IN, "`let x = e in` is `let x = e;`" },
        { OF_MATCH, "no `match`: its arms are an `if` chain, `if c { ... } else { ... }`" },
        { OF_ITER, "`List.iter (fun x -> ...) xs` is `loop x in xs { ... }`" },
        { OF_PRINT, "`Printf.printf \"%s: %d\\n\" a n` is `fx { printf(\"%s: %d\\n\", a, n); }`" },
        { OF_HASH, "`Hashtbl.create 16` is `{}`, `Hashtbl.replace m k v` is `m[k] = v;`, and `Option.value "
                   "(Hashtbl.find_opt m k) ~default:0` is `get(m, k, 0)`" },
        { OF_STRING, "`String.split_on_char ' ' s` is `split(s, \" \")`, `String.length s` is `length(s)`, "
                     "`String.sub s a n` is `s[a..a + n]`, `String.concat \" \" xs` is `join(xs, \" \")`, and "
                     "`int_of_string_opt s` is `try_parse_int(s)`, which gives `(n, ok)`" },
        { OF_PAIRS, "a list holds no pairs: a record does, `type Pair { k: Text; v: Int; }`, gathered with `loop k "
                    "in keys(m) { ... }`" },
        { OF_SORT, "`List.sort` on records is `sorted_by(rs, \"field\")`, minor key first: "
                   "`sorted_by_desc(sorted_by(rs, \"k\"), \"v\")`" },
        { OF_IF, "`if c then a else b` is `if c { a } else { b }`" },
        { OF_OPS, "`<>` is `!=`, `=` comparing is `==`, `^` is `+`, and `mod` is `%`" },
    };
    /* a `type Pair` declared already (a model tester's round 1059): the note
     * names its fields rather than ask for another record */
    static PSCAL_THREAD_LOCAL char pairsDeclared[240];
    if (g_pairDeclared)
        snprintf(pairsDeclared, sizeof(pairsDeclared),
                 "a list holds no pairs, but the `Pair` record declared above does: `fst p` is `p.%s` and `snd p` "
                 "is `p.%s`",
                 g_pairK, g_pairV);
    int n = 0;
    for (size_t i = 0; i < sizeof(kItems) / sizeof(kItems[0]); i++)
        if (forms & kItems[i].f)
            items[n++] = (kItems[i].f == OF_PAIRS && g_pairDeclared) ? pairsDeclared : kItems[i].text;
    return n;
}

static void restNote(int skipFrom, int skipTo, char *note, size_t n) {
    unsigned forms = 0;
    int count = 0, first = 0, last = 0;
    int nl = lineCount(g_src);
    note[0] = '\0';
    for (int l = 1; l <= nl; l++) {
        const char *a, *b;
        if (l >= skipFrom && l <= skipTo) continue;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        unsigned f = ocFormsOf(a, b);
        if (f) {
            forms |= f;
            count++;
            if (!first) first = l;
            last = l;
        }
    }
    if (count < 3) return;
    const char *items[16];
    int ni = formItems(forms, items);
    OBuf nb;
    binit(&nb, note, n);
    bfmt(&nb, " %d more lines, %d to %d, are still OCaml, and the build tells them one at a time: in Aether, ",
         count, first, last);
    for (int i = 0; i < ni; i++) {
        size_t before = nb.u;
        bfmt(&nb, "%s%s", i ? "; " : "", items[i]);
        if (!nb.ok || nb.u > 560) {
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

static const char *withRest(char *hint, size_t hn, int from, int to) {
    char note[1600];
    unsigned long sum = srcSum(g_src);
    note[0] = '\0';
    if (g_noteSum != sum) restNote(from, to, note, sizeof(note));
    if (note[0]) g_noteSum = sum;
    size_t l = strlen(hint);
    if (note[0] && l + strlen(note) + 1 < hn) snprintf(hint + l, hn - l, "%s", note);
    return hint;
}

/* ---- blocks ---- */

/* The last line of the body that starts below `line` (indented `ind`): the
 * line before the next one at `ind` or less, blank lines left out. */
static int bodyEnd(int line, int ind) {
    int n = lineCount(g_src), last = line;
    for (int l = line + 1; l <= n; l++) {
        const char *ls = lineAt(g_src, l), *a, *b;
        if (!ls || !lineCode(g_src, l, &a, &b) || a >= b) continue;
        if (indentOf(ls) <= ind) break;
        last = l;
    }
    return last;
}

/* A function head, `let f x y =` or `let rec f x y =`, as `fn f(x: T, y: T) -> R {`. */
static bool fnHead(const char *a, const char *b, char *out, size_t n, const char **bodyAt) {
    const char *q = skipSp(a + 3, b);
    if (startsWord(q, b, "rec")) q = skipSp(q + 3, b);
    const char *n0 = q, *n1 = wordEnd(q, b);
    if (n1 == n0 || n1 - n0 > 40) return false;
    OBuf o;
    binit(&o, out, n);
    bfmt(&o, "fn %.*s(", (int)(n1 - n0), n0);
    int na = 0;
    q = skipSp(n1, b);
    while (q < b && *q != '=') {
        const char *x0 = q, *x1 = wordEnd(q, b);
        if (x1 == x0) return false;
        bfmt(&o, "%s%.*s: T", na ? ", " : "", (int)(x1 - x0), x0);
        na++;
        q = skipSp(x1, b);
    }
    if (q >= b || na == 0 || (q + 1 < b && q[1] == '=')) return false;
    bput(&o, ") -> R {");
    *bodyAt = skipSp(q + 1, b);
    return o.ok;
}

/* ---- match ---- */

typedef struct {
    int line;
    const char *pa, *pb;   /* the pattern */
    const char *ca, *cb;   /* `when` condition, or NULL */
    const char *ba, *bb;   /* the body on the arm's own line, maybe empty */
} OArm;

static int matchArms(int line, int ind, OArm *arm, int max) {
    int n = lineCount(g_src), k = 0, armInd = -1;
    for (int l = line + 1; l <= n && k < max; l++) {
        const char *ls = lineAt(g_src, l), *a, *b;
        if (!ls || !lineCode(g_src, l, &a, &b) || a >= b) continue;
        int li = indentOf(ls);
        if (li < ind) break;
        if (*a != '|') {
            if (li <= ind) break;
            continue;
        }
        if (armInd < 0) armInd = li;
        if (li > armInd) continue; /* an arm of a match inside this one's body */
        if (li < armInd) break;
        const char *p = skipSp(a + 1, b);
        const char *ar = opAt(p, b, "->");
        if (!ar) return -1;
        arm[k].line = l;
        const char *w = keywordAt(p, ar, "when");
        arm[k].pa = p;
        arm[k].pb = w ? w : ar;
        trim(&arm[k].pa, &arm[k].pb);
        arm[k].ca = w ? w + 4 : NULL;
        arm[k].cb = w ? ar : NULL;
        if (w) trim(&arm[k].ca, &arm[k].cb);
        arm[k].ba = skipSp(ar + 2, b);
        arm[k].bb = b;
        k++;
    }
    return k;
}

/* Replace each whole-word name of `nm` in `in` with its `rep`. */
static bool subNames(const char *in, char *out, size_t n, char nm[][32], char rep[][48], int k) {
    OBuf o;
    binit(&o, out, n);
    for (const char *s = in; *s;) {
        if (*s == '"') {
            const char *e = skipQuote(s, s + strlen(s));
            bputn(&o, s, (size_t)(e - s + (*e ? 1 : 0)));
            s = *e ? e + 1 : e;
            continue;
        }
        int hit = -1;
        for (int i = 0; i < k && hit < 0; i++) {
            size_t l = strlen(nm[i]);
            if (l && strncmp(s, nm[i], l) == 0 && (s == in || (!wordCh(s[-1]) && s[-1] != '.')) && !wordCh(s[l]))
                hit = i;
        }
        if (hit >= 0) {
            bput(&o, rep[hit]);
            s += strlen(nm[hit]);
        } else {
            bputn(&o, s, 1);
            s++;
        }
    }
    return o.ok;
}

/* An arm's body on its own line, as a statement or the function's value. */
static bool armBody(OBuf *o, const OArm *r, bool value) {
    const char *a = r->ba, *b = r->bb;
    trim(&a, &b);
    /* the `)` that closes a `(match ...)` begun on an earlier line */
    int bal = 0;
    for (const char *q = a; q < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            continue;
        }
        if (*q == '(') bal++;
        else if (*q == ')') bal--;
    }
    while (bal < 0 && b > a && b[-1] == ')') {
        b--;
        bal++;
    }
    trim(&a, &b);
    if (a >= b) return false;
    return xlStmt(o, a, b, 1, value);
}

/* `match String.split_on_char ':' t with | [h; m] -> ... | _ -> ...` as an `if`
 * chain on `parts`. */
static bool matchSplit(int line, const char *ea, const char *eb, const OArm *arm, int na, bool value, OBuf *o) {
    bool closed = false;
    OTok t[8];
    int n = otokens(ea, eb, t, 8);
    /* the list: `parts` from a split, or a name of the program's */
    char lname[40] = "parts";
    if (n == 3 && spanIs(t[0].a, t[0].b, "String.split_on_char")) {
        char split[200];
        OBuf sb;
        binit(&sb, split, sizeof(split));
        if (!xlApp(&sb, t, 3, 0) || !sb.ok) return false;
        bfmt(o, "no `match`: line %d is `let parts = %s;`, and its arms are an `if` chain on `length(parts)`", line,
             split);
    } else if (n == 1 && wordEnd(ea, eb) == eb && eb - ea < 39) {
        snprintf(lname, sizeof(lname), "%.*s", (int)(eb - ea), ea);
        bool listArms = false;
        for (int i = 0; i < na; i++)
            if (*arm[i].pa == '[' || opAt(arm[i].pa, arm[i].pb, "::")) listArms = true;
        if (!listArms) return false;
        bfmt(o, "no `match`: line %d, `match %s with`, goes, and its arms are an `if` chain on `length(%s)`", line,
             lname, lname);
    } else {
        return false;
    }
    for (int i = 0; i < na; i++) {
        const OArm *r = &arm[i];
        char cond[300] = "", binds[400] = "";
        OBuf cb, bb;
        binit(&cb, cond, sizeof(cond));
        binit(&bb, binds, sizeof(binds));
        char nm[8][32], rep[8][48];
        int k = 0;
        bool dflt = spanIs(r->pa, r->pb, "_");
        if (!dflt && *r->pa == '[') {
            const char *pa[8], *pb[8];
            const char *ia = r->pa + 1, *ib = r->pb - 1;
            int m = (ia < ib) ? splitAt(ia, ib, ';', pa, pb, 8) : 0;
            if (m < 0) return false;
            bfmt(&cb, "length(%s) == %d", lname, m);
            for (int j = 0; j < m; j++) {
                if (spanIs(pa[j], pb[j], "_")) continue;
                if (wordEnd(pa[j], pb[j]) != pb[j] || k == 8 || pb[j] - pa[j] >= 31) return false;
                snprintf(nm[k], 32, "%.*s", (int)(pb[j] - pa[j]), pa[j]);
                snprintf(rep[k], 48, "%s[%d]", lname, j);
                bfmt(&bb, " let %s = %s;", nm[k], rep[k]);
                k++;
            }
        } else if (!dflt) {
            const char *pa[8], *pb[8];
            int m = 0;
            const char *s = r->pa;
            while (m < 8) {
                const char *c = opAt(s, r->pb, "::");
                const char *x = s, *y = c ? c : r->pb;
                trim(&x, &y);
                pa[m] = x;
                pb[m] = y;
                m++;
                if (!c) break;
                s = c + 2;
            }
            if (m < 2) return false;
            bfmt(&cb, "length(%s) >= %d", lname, m - 1);
            for (int j = 0; j < m; j++) {
                if (spanIs(pa[j], pb[j], "_")) continue;
                if (wordEnd(pa[j], pb[j]) != pb[j] || k == 8 || pb[j] - pa[j] >= 31) return false;
                snprintf(nm[k], 32, "%.*s", (int)(pb[j] - pa[j]), pa[j]);
                if (j < m - 1) snprintf(rep[k], 48, "%s[%d]", lname, j);
                else snprintf(rep[k], 48, "%s[%d..]", lname, j);
                bfmt(&bb, " let %s = %s;", nm[k], rep[k]);
                k++;
            }
        }
        if (r->ca) {
            char c1[300], c2[340];
            OBuf x;
            binit(&x, c1, sizeof(c1));
            if (!xlExpr(&x, r->ca, r->cb, 0) || !x.ok) return false;
            if (!subNames(c1, c2, sizeof(c2), nm, rep, k)) return false;
            bfmt(&cb, " && %s", c2);
        }
        if (!cb.ok || !bb.ok) return false;
        char body[400] = "";
        OBuf yb;
        binit(&yb, body, sizeof(body));
        bool oneLine = armBody(&yb, r, value) && yb.ok;
        const char *head = i == 0 ? "if" : "} else if";
        closed = dflt && oneLine;
        if (dflt)
            bfmt(o, "%s line %d, `| _ -> ...`, is `} else {%s%s%s`", i ? "," : ":", r->line, oneLine ? " " : "",
                 oneLine ? body : "", oneLine ? " }" : "");
        else
            bfmt(o, "%s line %d is `%s %s {%s%s%s`", i ? "," : ":", r->line, head, cond, binds, oneLine ? " " : "",
                 oneLine ? body : "");
    }
    /* a told `} else { ... }` closes the chain itself (a model tester's round
     * 1056 rightly added none) */
    if (!closed) bput(o, "; and a `}` closes the chain after its last arm");
    return o->ok;
}

/* `match int_of_string_opt h, int_of_string_opt m with | Some a, Some b -> ...
 * | _ -> ...`, or one `int_of_string_opt`, as `try_parse_int` and an `if`. */
static bool matchParse(int line, const char *ea, const char *eb, const OArm *arm, int na, bool value, OBuf *o) {
    const char *ep[4], *epe[4];
    int ne = splitAt(ea, eb, ',', ep, epe, 4);
    if (ne < 1 || na < 2) return false;
    const OArm *some = &arm[0];
    const char *pp[4], *ppe[4];
    int np = splitAt(some->pa, some->pb, ',', pp, ppe, 4);
    if (np != ne || some->ca) return false;
    char lets[500] = "", cond[200] = "";
    OBuf lb, cb;
    binit(&lb, lets, sizeof(lets));
    binit(&cb, cond, sizeof(cond));
    for (int i = 0; i < ne; i++) {
        OTok t[4];
        int n = otokens(ep[i], epe[i], t, 4);
        if (n != 2 || !spanIs(t[0].a, t[0].b, "int_of_string_opt")) return false;
        const char *s = pp[i];
        if (!startsWord(s, ppe[i], "Some")) return false;
        const char *v0 = skipSp(s + 4, ppe[i]), *v1 = wordEnd(v0, ppe[i]);
        if (v1 == v0 || v1 != ppe[i]) return false;
        char arg[200];
        OBuf ab;
        binit(&ab, arg, sizeof(arg));
        if (!xlArg(&ab, &t[1], 0) || !ab.ok) return false;
        if (ne == 1) {
            bfmt(&lb, "%slet (%.*s, ok) = try_parse_int(%s);", i ? " " : "", (int)(v1 - v0), v0, arg);
            bput(&cb, "ok");
        } else {
            bfmt(&lb, "%slet (%.*s, ok_%.*s) = try_parse_int(%s);", i ? " " : "", (int)(v1 - v0), v0,
                 (int)(v1 - v0), v0, arg);
            bfmt(&cb, "%sok_%.*s", i ? " && " : "", (int)(v1 - v0), v0);
        }
    }
    if (!lb.ok || !cb.ok) return false;
    char b1[400] = "", b2[400] = "";
    OBuf y1, y2;
    binit(&y1, b1, sizeof(b1));
    binit(&y2, b2, sizeof(b2));
    bool one1 = armBody(&y1, &arm[0], value) && y1.ok;
    bool one2 = armBody(&y2, &arm[na - 1], value) && y2.ok;
    bfmt(o, "no `match`: line %d is `%s`, and its arms are an `if`: line %d is `if %s {%s%s`", line, lets,
         arm[0].line, cond, one1 ? " " : "", one1 ? b1 : "");
    bfmt(o, ", and line %d is `} else {%s%s%s`", arm[na - 1].line, one2 ? " " : "", one2 ? b2 : "",
         one2 ? " }" : "");
    return o->ok;
}

/* Whether the match on `line` is a function's value: the line above is the
 * function's head, `let f x =`, or an arm whose body it is. */
/* Whether the match on `line` gives a function's value: the head of the
 * top-level definition it sits in is a function's, `let f x =` or an `fn`
 * that gives a value, not `let () =` or a `-> Void` one. */
static bool matchIsValue(int line) {
    for (int l = line - 1; l >= 1; l--) {
        const char *ls = lineAt(g_src, l), *a, *b;
        if (!ls || !lineCode(g_src, l, &a, &b) || a >= b || indentOf(ls) > 0) continue;
        char head[300];
        const char *body = NULL;
        if (startsWord(a, b, "let")) return fnHead(a, b, head, sizeof(head), &body);
        if (startsWord(a, b, "fn")) return !spanHas(a, b, "-> Void");
        return false;
    }
    return false;
}

static bool matchHint(int line, OBuf *o) {
    const char *ls = lineAt(g_src, line), *a, *b;
    if (!ls || !lineCode(g_src, line, &a, &b)) return false;
    if (*a == '(') a = skipSp(a + 1, b);
    if (*a == '|') {
        /* `| [h; m] -> (match ... with` */
        const char *ar = opAt(a, b, "->");
        if (!ar) return false;
        a = skipSp(ar + 2, b);
        if (*a == '(') a = skipSp(a + 1, b);
    }
    if (!startsWord(a, b, "match") || !endsWord(a, b, "with")) return false;
    const char *ea = a + 5, *eb = b - 4;
    trim(&ea, &eb);
    OArm arm[12];
    int na = matchArms(line, indentOf(ls), arm, 12);
    if (na <= 0) return false;
    bool value = matchIsValue(line);
    if (matchSplit(line, ea, eb, arm, na, value, o)) return true;
    o->u = 0;
    o->s[0] = '\0';
    o->ok = true;
    if (matchParse(line, ea, eb, arm, na, value, o)) return true;
    o->u = 0;
    o->s[0] = '\0';
    o->ok = true;
    bput(o, "no `match`: its arms are an `if` chain, `if x == a { ... } else if x == b { ... } else { ... }`");
    return true;
}

/* The match whose arm is on `line`: the nearest line above that ends in `with`. */
static int matchOfArm(int line) {
    const char *ls = lineAt(g_src, line);
    if (!ls) return 0;
    int ind = indentOf(ls);
    for (int l = line - 1; l >= 1; l--) {
        const char *ll = lineAt(g_src, l), *a, *b;
        if (!ll || !lineCode(g_src, l, &a, &b) || a >= b) continue;
        if (endsWord(a, b, "with") && indentOf(ll) <= ind) return l;
        if (indentOf(ll) < ind && *a != '|') return 0;
    }
    return 0;
}

/* ---- the line ---- */

static const char *ocHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src) return NULL;
    g_src = src;
    if (!looksLikeOcaml(src)) return NULL;
    /* an F# program is F#'s (fsharp_hints.c, a model tester's round 1358) */
    if (aetherLooksLikeFSharp(src)) return NULL;
    findPairNames(src);
    const char *ls = lineAt(src, line), *a, *b;
    if (!ls || !lineCode(src, line, &a, &b) || a >= b) return NULL;
    char *hint = g_ocHint;
    size_t hn = sizeof(g_ocHint);
    OBuf o;
    binit(&o, hint, hn);
    int ind = indentOf(ls);

    /* the entry, `let () =` */
    if (startsWith(a, b, "let ()") && endsWith(a, b, "=")) {
        int end = bodyEnd(line, ind);
        bfmt(&o, "`let () =` is the program's entry: line %d is `fn main() -> Void {`", line);
        if (end > line) bfmt(&o, ", and a `}` closes it after line %d, its last", end);
        bput(&o, ".");
        return o.ok ? withRest(hint, hn, line, line) : NULL;
    }
    /* a function's head */
    if (startsWord(a, b, "let")) {
        char head[300];
        const char *body = NULL;
        if (fnHead(a, b, head, sizeof(head), &body)) {
            int end = bodyEnd(line, ind);
            bfmt(&o, "a function is `fn`, with typed parameters and its body in braces: line %d is `%s`, each `T` the "
                     "type of that parameter and `R` the type it gives back",
                 line, head);
            /* a parameter the body calls, `cmp x best`: Aether passes no functions */
            {
                const char *q = skipSp(a + 3, b);
                if (startsWord(q, b, "rec")) q = skipSp(q + 3, b);
                q = skipSp(wordEnd(q, b), b);
                int end2 = bodyEnd(line, ind);
                while (q < b && *q != '=') {
                    const char *x0 = q, *x1 = wordEnd(q, b);
                    if (x1 == x0) break;
                    bool called = false;
                    for (int l = line; l <= end2 && !called; l++) {
                        const char *la, *lb;
                        if (!lineCode(g_src, l, &la, &lb)) continue;
                        if (l == line) la = q + (x1 - x0) + 1 < lb ? strchr(q, '=') : lb;
                        if (!la) continue;
                        for (const char *c = la; c + (x1 - x0) < lb; c++) {
                            if (strncmp(c, x0, (size_t)(x1 - x0)) != 0 || (c > la && wordCh(c[-1])) ||
                                wordCh(c[x1 - x0]))
                                continue;
                            const char *nx = c + (x1 - x0);
                            if (nx < lb && *nx == ' ') {
                                nx = skipSp(nx, lb);
                                if (nx < lb && (wordCh(*nx) || *nx == '(' || *nx == '"') &&
                                    !startsWord(nx, lb, "then") && !startsWord(nx, lb, "else") &&
                                    !startsWord(nx, lb, "with") && !startsWord(nx, lb, "in") &&
                                    !startsWord(nx, lb, "mod") && !startsWord(nx, lb, "when")) {
                                    called = true;
                                    break;
                                }
                            }
                        }
                    }
                    if (called) {
                        bfmt(&o, ". Aether passes no functions, and the body calls `%.*s`: drop that parameter and "
                                 "write the comparison in the body itself, or a loop where the function was used",
                             (int)(x1 - x0), x0);
                        break;
                    }
                    q = skipSp(x1, b);
                }
            }
            if (body && body < b) {
                char v[500];
                OBuf vb;
                binit(&vb, v, sizeof(v));
                if (xlStmt(&vb, body, b, 0, true) && vb.ok) bfmt(&o, ", with `%s }` after it on the line", v);
            } else if (end > line) {
                bfmt(&o, "; the body gives its value with `ret`, and a `}` closes it after line %d", end);
            }
            bput(&o, ".");
            return o.ok ? withRest(hint, hn, line, line) : NULL;
        }
    }
    /* `let counts = Hashtbl.create 16`, whatever follows the call */
    if (startsWord(a, b, "let")) {
        const char *q = skipSp(a + 3, b), *n1 = wordEnd(q, b);
        const char *r = skipSp(n1, b);
        /* `let counts: Map[Text, Int] = Hashtbl.create; 16;`, a type mended
         * in already (a model tester's round 1050) */
        const char *ty0 = NULL, *ty1 = NULL;
        if (n1 > q && r < b && *r == ':') {
            const char *eq = opAt(r + 1, b, "=");
            if (eq) {
                ty0 = skipSp(r + 1, eq);
                ty1 = eq;
                trim(&ty0, &ty1);
                r = eq;
            }
        }
        if (n1 > q && r < b && *r == '=' && startsWord(skipSp(r + 1, b), b, "Hashtbl.create")) {
            if (ty0 && ty0 < ty1 && startsWord(ty0, ty1, "Map"))
                bfmt(&o, "a table is a map, and an empty one is `{}`: line %d is `let %.*s: %.*s = {};`, with no "
                         "`Hashtbl.create` and no size.",
                     line, (int)(n1 - q), q, (int)(ty1 - ty0), ty0);
            else
                bfmt(&o, "a table is a map, `{}` with its key and value types: line %d is `let %.*s: Map[Text, Int] = "
                         "{};`, with the types the program puts in it.",
                     line, (int)(n1 - q), q);
            return o.ok ? withRest(hint, hn, line, line) : NULL;
        }
    }
    /* `match ... with` and its arms */
    {
        int ml = (*a == '|' && !endsWord(a, b, "with")) ? matchOfArm(line) : line;
        if (ml > 0 && matchHint(ml, &o)) {
            bput(&o, ".");
            return o.ok ? withRest(hint, hn, ml, ml) : NULL;
        }
        binit(&o, hint, hn);
    }
    /* `List.iter (fun x ->` with its body below */
    if (startsWord(a, b, "List.iter") && endsWith(a, b, "->")) {
        const char *p = skipSp(a + 9, b);
        if (*p == '(') {
            const char *src0 = src;
            const char *c = matchClose(p, src0 + strlen(src0));
            const char *f = skipSp(p + 1, b);
            if (c && startsWord(f, b, "fun")) {
                const char *x0 = skipSp(f + 3, b), *x1 = b - 2;
                trim(&x0, &x1);
                int cl = lineOfPtr(src0, c);
                const char *xs0 = c + 1, *xs1 = lineEnd(c);
                xs1 = codeEnd(xs0, xs1);
                while (xs1 > xs0 && (xs1[-1] == ';' || xs1[-1] == ' ')) xs1--;
                trim(&xs0, &xs1);
                char xs[200];
                OBuf xb;
                binit(&xb, xs, sizeof(xs));
                if (wordEnd(x0, x1) == x1 && x1 > x0 && xs0 < xs1 && xlExpr(&xb, xs0, xs1, 0) && xb.ok) {
                    bfmt(&o, "`List.iter (fun %.*s -> ...) %s` is a loop: line %d is `loop %.*s in %s {`, and line %d, "
                             "`)%.*s;`, is `}`.",
                         (int)(x1 - x0), x0, xs, line, (int)(x1 - x0), x0, xs, cl, (int)(xs1 - c - 1), c + 1);
                    return o.ok ? withRest(hint, hn, line, line) : NULL;
                }
            }
        }
    }
    /* `let pairs = Hashtbl.fold (fun k v acc -> (k, v) :: acc) m [] in` */
    if (startsWord(a, b, "let") && spanHas(a, b, "Hashtbl.fold (fun ") && g_pairK[0]) {
        const char *q = skipSp(a + 3, b), *n1 = wordEnd(q, b);
        const char *c = strstr(a, "Hashtbl.fold (") + 13;
        const char *ce = matchClose(c, b);
        if (n1 > q && ce) {
            const char *m0 = skipSp(ce + 1, b), *m1 = wordEnd(m0, b);
            if (m1 > m0) {
                if (g_pairDeclared)
                    bfmt(&o, "a list holds no pairs, but the `Pair` record declared above does");
                else
                    bfmt(&o, "a list holds no pairs, but a record does: declare `type Pair { %s: Text; %s: Int; }` "
                             "above the function, with the types the table holds",
                         g_pairK, g_pairV);
                bfmt(&o, ", and line %d is `let %.*s: Pair[] = []; loop %s in keys(%.*s) { %.*s = %.*s + [new Pair { "
                         "%s: %s, %s: %.*s[%s] }]; }`.",
                     line, (int)(n1 - q), q, g_pairK, (int)(m1 - m0), m0, (int)(n1 - q), q,
                     (int)(n1 - q), q, g_pairK, g_pairK, g_pairV, (int)(m1 - m0), m0, g_pairK);
                return o.ok ? withRest(hint, hn, line, line) : NULL;
            }
        }
    }
    /* `let sorted = List.sort (fun (a, x) (b, y) -> if x <> y then y - x else
     * String.compare a b) pairs in` */
    if (startsWord(a, b, "let") && spanHas(a, b, "List.sort (fun (") && g_pairK[0]) {
        const char *q = skipSp(a + 3, b), *n1 = wordEnd(q, b);
        const char *c = strstr(a, "List.sort (") + 10;
        const char *ce = matchClose(c, b);
        if (n1 > q && ce) {
            const char *f = skipSp(c + 1, ce);
            f = skipSp(f + 3, ce); /* past `fun` */
            const char *p1 = f, *p1e = matchClose(p1, ce);
            const char *p2 = p1e ? skipSp(p1e + 1, ce) : NULL, *p2e = (p2 && *p2 == '(') ? matchClose(p2, ce) : NULL;
            const char *ar = p2e ? opAt(p2e + 1, ce, "->") : NULL;
            const char *pa[2], *pb[2], *qa[2], *qb[2];
            if (ar && splitAt(p1 + 1, p1e, ',', pa, pb, 2) == 2 && splitAt(p2 + 1, p2e, ',', qa, qb, 2) == 2) {
                const char *body = skipSp(ar + 2, ce), *be = ce;
                trim(&body, &be);
                /* `if x <> y then y - x else String.compare a b` */
                const char *th = keywordAt(body, be, "then"), *el = th ? keywordAt(th, be, "else") : NULL;
                if (th && el && startsWord(body, be, "if")) {
                    const char *d0 = skipSp(th + 4, el), *d1 = el;
                    trim(&d0, &d1);
                    const char *t0 = skipSp(el + 4, be), *t1 = be;
                    trim(&t0, &t1);
                    char want1[64], want2[64];
                    snprintf(want1, sizeof(want1), "%.*s - %.*s", (int)(qb[1] - qa[1]), qa[1], (int)(pb[1] - pa[1]),
                             pa[1]);
                    snprintf(want2, sizeof(want2), "%.*s - %.*s", (int)(pb[1] - pa[1]), pa[1], (int)(qb[1] - qa[1]),
                             qa[1]);
                    bool desc = spanIs(d0, d1, want1), asc = spanIs(d0, d1, want2);
                    const char *tc = t0;
                    if (startsWord(tc, t1, "String.compare")) tc = skipSp(tc + 14, t1);
                    else if (startsWord(tc, t1, "compare")) tc = skipSp(tc + 7, t1);
                    else tc = NULL;
                    char ab[64], ba[64];
                    snprintf(ab, sizeof(ab), "%.*s %.*s", (int)(pb[0] - pa[0]), pa[0], (int)(qb[0] - qa[0]), qa[0]);
                    snprintf(ba, sizeof(ba), "%.*s %.*s", (int)(qb[0] - qa[0]), qa[0], (int)(pb[0] - pa[0]), pa[0]);
                    bool tieAsc = tc && spanIs(tc, t1, ab), tieDesc = tc && spanIs(tc, t1, ba);
                    const char *l0 = skipSp(ce + 1, b), *l1 = wordEnd(l0, b);
                    if ((desc || asc) && (tieAsc || tieDesc) && l1 > l0) {
                        bfmt(&o, "records sort by field, the minor key first: line %d is `let %.*s = %s(%s(%.*s, "
                                 "\"%s\"), \"%s\");`, with `%.*s` the `Pair` records.",
                             line, (int)(n1 - q), q, desc ? "sorted_by_desc" : "sorted_by",
                             tieAsc ? "sorted_by" : "sorted_by_desc", (int)(l1 - l0), l0, g_pairK, g_pairV,
                             (int)(l1 - l0), l0);
                        return o.ok ? withRest(hint, hn, line, line) : NULL;
                    }
                }
            }
        }
    }
    /* the `) xs;` that closes a `List.iter (fun x ->` */
    if (*a == ')') {
        const char *close = a;
        for (int l = line - 1; l >= 1; l--) {
            const char *pa, *pb;
            if (!lineCode(src, l, &pa, &pb) || pa >= pb) continue;
            if (startsWord(pa, pb, "List.iter") && endsWith(pa, pb, "->")) {
                const char *p = skipSp(pa + 9, pb);
                if (*p == '(' && matchClose(p, src + strlen(src)) == close) {
                    bfmt(&o, "line %d closes the loop line %d opens: it is `}`.", line, l);
                    return o.ok ? withRest(hint, hn, line, line) : NULL;
                }
                break;
            }
        }
    }
    /* any other line, as one statement */
    {
        char st[900];
        OBuf sb;
        binit(&sb, st, sizeof(st));
        bool value = false;
        g_droppedFun = false;
        if (xlStmt(&sb, a, b, 0, value) && sb.ok) {
            bfmt(&o, "in Aether, line %d is `%s`", line, st);
            if (g_droppedFun)
                bput(&o, ", without the `fun` argument: Aether passes no functions, so the function called makes "
                         "that comparison in its own body");
            bput(&o, ".");
            return o.ok ? withRest(hint, hn, line, line) : NULL;
        }
    }
    return NULL;
}

const char *aetherOcamlLineHint(int line) {
    hintLinesReset();
    const char *src = aetherGetLastSource();
    unsigned long sum = src ? srcSum(src) : 0;
    /* a second error on the line: its own hint, not the same words again */
    if (sum && sum == g_lastSum && line == g_lastLine) return NULL;
    const char *h = ocHint(line);
    g_src = NULL;
    if (h && !aetherStderrMuted()) {
        g_lastSum = sum;
        g_lastLine = line;
    }
    return h;
}
