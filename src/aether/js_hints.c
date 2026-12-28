/* js_hints.c -- JavaScript's and Ruby's expressions in Aether's words.
 *
 * A model tester's JavaScript series (round 1184 on) met hints that copied
 * its own expressions back unchanged: `loop g in Object.keys(gameSum).sort()
 * {`, `sorted(Object.keys(totals))`, and `println("low: ", low.size == 0 ?
 * "none" : [...low].sort().join(" "))`, none of them Aether (walked ahead of
 * round 1189). aetherJsExprText writes the common forms the Aether way and
 * gives up on the rest, so a caller keeps its own text when it cannot;
 * aetherJsSortHint tells a sort with a compare function, which a hint that
 * names `sorted(xs)` alone loses.
 *
 * A Ruby mode (aetherRbExprText) reads Ruby's forms with the same code: methods
 * called without parentheses (`single.sort`, `counts.keys`), the predicates
 * that end in `?` (`single.empty?`), `format('%.2f', x)` and `'%.2f' % x`; it
 * serves the hints of a model tester's Ruby series (walked ahead of round
 * 1207), with aetherRbSortByHint, aetherRbSelectHint, aetherRbCondHint and
 * aetherRbSplitHint. */

#include "js_hints.h"
#include "aether/parser.h"

#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char *p;
    size_t n, k;
    bool ok;
} JsBuf;

static void jsInit(JsBuf *b, char *p, size_t n) {
    b->p = p;
    b->n = n;
    b->k = 0;
    b->ok = n > 0;
    if (n) p[0] = '\0';
}

static void jsPut(JsBuf *b, const char *s, size_t l) {
    if (!b->ok) return;
    if (b->k + l + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->p + b->k, s, l);
    b->k += l;
    b->p[b->k] = '\0';
}

static void jsPuts(JsBuf *b, const char *s) { jsPut(b, s, strlen(s)); }

static PSCAL_THREAD_LOCAL const char *g_jsSrc;
static PSCAL_THREAD_LOCAL bool g_jsRuby;

static bool jsIdent(char c) { return isalnum((unsigned char)c) || c == '_' || c == '$'; }

static void jsTrim(const char **a, const char **b) {
    while (*a < *b && (**a == ' ' || **a == '\t')) (*a)++;
    while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t')) (*b)--;
}

/* The bracket that closes the one at `a`, quotes skipped, or NULL. */
static const char *jsClose(const char *a, const char *b) {
    int d = 0;
    char q = 0;
    for (const char *c = a; c < b; c++) {
        if (q) {
            if (*c == '\\') c++;
            else if (*c == q) q = 0;
            continue;
        }
        if (*c == '"' || *c == '\'' || *c == '`') q = *c;
        else if (*c == '(' || *c == '[' || *c == '{') d++;
        else if (*c == ')' || *c == ']' || *c == '}') {
            if (--d == 0) return c;
            if (d < 0) return NULL;
        }
    }
    return NULL;
}

/* `pat` at the top level of [a, b) (outside quotes and brackets), or NULL. */
static const char *jsTop(const char *a, const char *b, const char *pat) {
    size_t pl = strlen(pat);
    int d = 0;
    char q = 0;
    for (const char *c = a; c + pl <= b; c++) {
        if (q) {
            if (*c == '\\') c++;
            else if (*c == q) q = 0;
            continue;
        }
        if (*c == '"' || *c == '\'' || *c == '`') { q = *c; continue; }
        if (*c == '(' || *c == '[' || *c == '{') d++;
        else if (*c == ')' || *c == ']' || *c == '}') d--;
        else if (d == 0 && strncmp(c, pat, pl) == 0) return c;
    }
    return NULL;
}

/* Whether the program makes `name` a set: `name = new Set(`, or a map to
 * Bool as the hints write one. */
static bool jsNameIsSet(const char *name, size_t nl) {
    if (!g_jsSrc || !nl || nl > 60) return false;
    char pat[96];
    snprintf(pat, sizeof(pat), "%.*s = new Set(", (int)nl, name);
    if (strstr(g_jsSrc, pat)) return true;
    snprintf(pat, sizeof(pat), "%.*s: Map[Text, Bool]", (int)nl, name);
    if (strstr(g_jsSrc, pat)) return true;
    snprintf(pat, sizeof(pat), "%.*s: Set", (int)nl, name);
    return strstr(g_jsSrc, pat) != NULL;
}

static bool jsExpr(JsBuf *o, const char *a, const char *b, int depth);
static bool jsOperand(JsBuf *o, const char **pc, const char *b, int depth);

/* Whether a `type` the program declares has a field `name`: Ruby's `r.revenue`
 * on such a record is Aether's field, not a method to give up on (a model
 * tester's round 1219: `#{format('%.2f', r.revenue)}` was copied whole). */
static bool jsRecordField(const char *name, size_t nl) {
    if (!g_jsSrc || !nl || nl > 60) return false;
    for (const char *t = strstr(g_jsSrc, "type "); t; t = strstr(t + 1, "type ")) {
        if (t > g_jsSrc && t[-1] != '\n' && t[-1] != ' ' && t[-1] != '\t') continue;
        const char *o = strchr(t, '{');
        if (!o) break;
        const char *e = strchr(o, '}');
        if (!e) break;
        for (const char *f = o + 1; f + nl < e; f++) {
            if (strncmp(f, name, nl) != 0 || jsIdent(f[-1]) || jsIdent(f[nl])) continue;
            const char *c = f + nl;
            while (c < e && *c == ' ') c++;
            if (*c == ':') return true;
        }
    }
    return false;
}

/* Whether the program declares `name` a Text, `name: Text =` or `let name =
 * "..."`. */
static bool jsNameIsText(const char *name) {
    size_t nl = strlen(name);
    if (!g_jsSrc || !nl || nl > 60) return false;
    for (size_t i = 0; i < nl; i++)
        if (!jsIdent(name[i])) return false;
    char pat[96];
    snprintf(pat, sizeof(pat), "%s: Text ", name);
    for (const char *d = strstr(g_jsSrc, pat); d; d = strstr(d + 1, pat))
        if (d == g_jsSrc || !jsIdent(d[-1])) return true;
    return false;
}

/* A format string's one conversion, [a, b) inside its quotes: `%.2f` gives
 * 2, `%d` and `%s` give -2 (the value as it prints), anything else -1. */
static int jsFloatFormat(const char *a, const char *b) {
    if (b - a == 2 && a[0] == '%' && (a[1] == 'd' || a[1] == 's')) return -2;
    if (b - a < 4 || a[0] != '%' || a[1] != '.' || b[-1] != 'f') return -1;
    int v = 0;
    for (const char *c = a + 2; c < b - 1; c++) {
        if (!isdigit((unsigned char)*c)) return -1;
        if (v <= 12) v = v * 10 + (*c - '0');
    }
    return b - a - 3 > 0 && v <= 12 ? v : -1;
}

/* `a, b` of a call or a list, each translated. */
static bool jsList(JsBuf *o, const char *a, const char *b, int depth) {
    jsTrim(&a, &b);
    bool first = true;
    while (a < b) {
        const char *comma = jsTop(a, b, ",");
        const char *e = comma ? comma : b;
        if (!first) jsPuts(o, ", ");
        if (!jsExpr(o, a, e, depth + 1)) return false;
        first = false;
        a = comma ? comma + 1 : b;
    }
    return o->ok;
}

static bool jsInto(char *out, size_t n, const char *a, const char *b, int depth) {
    JsBuf t;
    jsInit(&t, out, n);
    return jsExpr(&t, a, b, depth + 1) && t.ok;
}

/* One operand: a primary and the `.method(...)`, `.field` and `[i]` after it. */
static bool jsOperand(JsBuf *o, const char **pc, const char *b, int depth) {
    if (pscalStackLow()) return false;
    const char *c = *pc;
    char cur[400], tmp[400], arg[300];
    if (*c == '"' || *c == '\'') {
        char q = *c;
        const char *e = c + 1;
        while (e < b && *e != q) {
            if (*e == '\\') e++;
            e++;
        }
        if (e >= b) return false;
        if (q == '\'' && memchr(c + 1, '"', (size_t)(e - c - 1))) return false;
        if (g_jsRuby && q == '"' && jsTop(c + 1, e, "#{")) return false;
        snprintf(cur, sizeof(cur), "\"%.*s\"", (int)(e - c - 1), c + 1);
        /* Ruby's `'%.2f' % x` */
        int prec = g_jsRuby ? jsFloatFormat(c + 1, e) : -1;
        const char *nx = e + 1;
        while (nx < b && *nx == ' ') nx++;
        if (prec != -1 && nx < b && *nx == '%' && nx + 1 < b && nx[1] != '=') {
            nx++;
            while (nx < b && *nx == ' ') nx++;
            JsBuf t;
            jsInit(&t, arg, sizeof(arg));
            if (!jsOperand(&t, &nx, b, depth + 1) || !t.ok) return false;
            if (prec >= 0) snprintf(cur, sizeof(cur), "format_float(%s, %d)", arg, prec);
            else snprintf(cur, sizeof(cur), "%s", arg);
            c = nx;
        } else {
            c = e + 1;
        }
    } else if (*c == '`') {
        return false;
    } else if (isdigit((unsigned char)*c)) {
        const char *e = c;
        while (e < b && (isdigit((unsigned char)*e) || *e == '.')) e++;
        snprintf(cur, sizeof(cur), "%.*s", (int)(e - c), c);
        c = e;
    } else if (*c == '(') {
        const char *e = jsClose(c, b);
        if (!e || !jsInto(arg, sizeof(arg), c + 1, e, depth)) return false;
        snprintf(cur, sizeof(cur), "(%s)", arg);
        c = e + 1;
    } else if (*c == '[') {
        const char *e = jsClose(c, b);
        if (!e) return false;
        const char *i0 = c + 1, *i1 = e;
        jsTrim(&i0, &i1);
        if (i1 - i0 > 3 && strncmp(i0, "...", 3) == 0) {
            /* `[...low]`: a set's keys, or a copy of a list */
            const char *n0 = i0 + 3, *n1 = n0;
            while (n1 < i1 && jsIdent(*n1)) n1++;
            if (n1 != i1 || n1 == n0) return false;
            if (jsNameIsSet(n0, (size_t)(n1 - n0)))
                snprintf(cur, sizeof(cur), "keys(%.*s)", (int)(n1 - n0), n0);
            else
                snprintf(cur, sizeof(cur), "%.*s", (int)(n1 - n0), n0);
        } else {
            JsBuf t;
            jsInit(&t, arg, sizeof(arg));
            if (!jsList(&t, i0, i1, depth) || !t.ok) return false;
            snprintf(cur, sizeof(cur), "[%s]", arg);
        }
        c = e + 1;
    } else if (jsIdent(*c)) {
        const char *e = c;
        while (e < b && jsIdent(*e)) e++;
        size_t il = (size_t)(e - c);
        if (il == 6 && strncmp(c, "Object", 6) == 0 && e < b && *e == '.') {
            /* `Object.keys(m)`, `Object.values(m)` */
            const char *m0 = e + 1, *m1 = m0;
            while (m1 < b && jsIdent(*m1)) m1++;
            bool isKeys = m1 - m0 == 4 && strncmp(m0, "keys", 4) == 0;
            bool isValues = m1 - m0 == 6 && strncmp(m0, "values", 6) == 0;
            if ((!isKeys && !isValues) || m1 >= b || *m1 != '(') return false;
            const char *pe = jsClose(m1, b);
            if (!pe || !jsInto(arg, sizeof(arg), m1 + 1, pe, depth)) return false;
            snprintf(cur, sizeof(cur), "%s(%s)", isKeys ? "keys" : "values", arg);
            c = pe + 1;
        } else if (g_jsRuby && ((il == 3 && (!strncmp(c, "nil", 3) || !strncmp(c, "and", 3) || !strncmp(c, "not", 3) ||
                                              !strncmp(c, "end", 3))) ||
                                (il == 2 && (!strncmp(c, "or", 2) || !strncmp(c, "do", 2))) ||
                                (il == 4 && (!strncmp(c, "puts", 4) || !strncmp(c, "then", 4))) ||
                                (il == 7 && !strncmp(c, "Integer", 7)) || (il == 5 && !strncmp(c, "Float", 5)))) {
            return false;
        } else if (g_jsRuby && ((il == 6 && !strncmp(c, "format", 6)) || (il == 7 && !strncmp(c, "sprintf", 7))) &&
                   e < b && *e == '(') {
            /* `format('%.2f', x)` */
            const char *pe = jsClose(e, b);
            if (!pe) return false;
            const char *f0 = e + 1, *comma = jsTop(f0, pe, ",");
            if (!comma) return false;
            const char *f1 = comma;
            jsTrim(&f0, &f1);
            if (f1 - f0 < 2 || (*f0 != '\'' && *f0 != '"') || f1[-1] != *f0 || jsTop(comma + 1, pe, ","))
                return false;
            int prec = jsFloatFormat(f0 + 1, f1 - 1);
            if (prec == -1 || !jsInto(arg, sizeof(arg), comma + 1, pe, depth)) return false;
            if (prec >= 0) snprintf(cur, sizeof(cur), "format_float(%s, %d)", arg, prec);
            else snprintf(cur, sizeof(cur), "%s", arg);
            c = pe + 1;
        } else if ((il == 4 && (strncmp(c, "Math", 4) == 0 || strncmp(c, "JSON", 4) == 0)) ||
                   (il == 6 && (strncmp(c, "Number", 6) == 0 || strncmp(c, "String", 6) == 0)) ||
                   (il == 8 && strncmp(c, "parseInt", 8) == 0) || (il == 10 && strncmp(c, "parseFloat", 10) == 0) ||
                   (il == 3 && strncmp(c, "new", 3) == 0) || (il == 8 && strncmp(c, "function", 8) == 0)) {
            return false;
        } else if (e < b && *e == '(') {
            const char *pe = jsClose(e, b);
            if (!pe) return false;
            JsBuf t;
            jsInit(&t, arg, sizeof(arg));
            if (!jsList(&t, e + 1, pe, depth) || !t.ok) return false;
            snprintf(cur, sizeof(cur), "%.*s(%s)", (int)il, c, arg);
            c = pe + 1;
        } else {
            snprintf(cur, sizeof(cur), "%.*s", (int)il, c);
            c = e;
        }
    } else {
        return false;
    }
    /* the postfix chain */
    bool cmp = false; /* `cur` is a comparison, `length(xs) == 0` */
    for (;;) {
        if (c < b && *c == '.' && c + 1 < b && isalpha((unsigned char)c[1])) {
            if (cmp) return false;
            const char *m0 = c + 1, *m1 = m0;
            while (m1 < b && jsIdent(*m1)) m1++;
            int ml = (int)(m1 - m0);
            /* Ruby's `empty?`; a `!` method changes its receiver */
            bool pred = false;
            if (g_jsRuby && m1 < b && *m1 == '!' && (m1 + 1 >= b || m1[1] != '=')) return false;
            if (g_jsRuby && m1 < b && *m1 == '?') {
                pred = true;
                m1++;
            }
#define JSM(s) (ml == (int)strlen(s) && strncmp(m0, s, (size_t)ml) == 0)
            if (pred && m1 < b && *m1 == '(') {
                const char *pe = jsClose(m1, b);
                if (!pe || !jsInto(arg, sizeof(arg), m1 + 1, pe, depth)) return false;
                if (JSM("include")) snprintf(tmp, sizeof(tmp), "contains(%s, %s)", cur, arg);
                else if (JSM("start_with")) snprintf(tmp, sizeof(tmp), "starts_with(%s, %s)", cur, arg);
                else if (JSM("end_with")) snprintf(tmp, sizeof(tmp), "ends_with(%s, %s)", cur, arg);
                else if (JSM("key") || JSM("has_key")) snprintf(tmp, sizeof(tmp), "has(%s, %s)", cur, arg);
                else return false;
                snprintf(cur, sizeof(cur), "%s", tmp);
                c = pe + 1;
            } else if (pred) {
                if (JSM("empty") && jsNameIsText(cur)) snprintf(tmp, sizeof(tmp), "%s == \"\"", cur);
                else if (JSM("empty")) snprintf(tmp, sizeof(tmp), "length(%s) == 0", cur);
                else if (JSM("zero")) snprintf(tmp, sizeof(tmp), "%s == 0", cur);
                else return false;
                snprintf(cur, sizeof(cur), "%s", tmp);
                cmp = true;
                c = m1;
            } else if (g_jsRuby && !(m1 < b && *m1 == '(')) {
                if (JSM("sort")) snprintf(tmp, sizeof(tmp), "sorted(%s)", cur);
                else if (JSM("reverse")) snprintf(tmp, sizeof(tmp), "reversed(%s)", cur);
                else if (JSM("keys")) snprintf(tmp, sizeof(tmp), "keys(%s)", cur);
                else if (JSM("values")) snprintf(tmp, sizeof(tmp), "values(%s)", cur);
                else if (JSM("sum")) snprintf(tmp, sizeof(tmp), "sum(%s)", cur);
                else if (JSM("size") || JSM("length") || JSM("count")) snprintf(tmp, sizeof(tmp), "length(%s)", cur);
                else if (JSM("upcase")) snprintf(tmp, sizeof(tmp), "upper(%s)", cur);
                else if (JSM("downcase")) snprintf(tmp, sizeof(tmp), "lower(%s)", cur);
                else if (JSM("strip")) snprintf(tmp, sizeof(tmp), "trim(%s)", cur);
                else if (JSM("first")) snprintf(tmp, sizeof(tmp), "%s[0]", cur);
                else if (JSM("min")) snprintf(tmp, sizeof(tmp), "min_of(%s)", cur);
                else if (JSM("max")) snprintf(tmp, sizeof(tmp), "max_of(%s)", cur);
                else if (jsRecordField(m0, (size_t)(m1 - m0))) snprintf(tmp, sizeof(tmp), "%s.%.*s", cur, (int)(m1 - m0), m0);
                else return false;
                snprintf(cur, sizeof(cur), "%s", tmp);
                c = m1;
            } else if (m1 < b && *m1 == '(') {
                const char *pe = jsClose(m1, b);
                if (!pe) return false;
                const char *x0 = m1 + 1, *x1 = pe;
                jsTrim(&x0, &x1);
                bool empty = x0 == x1;
                if (!empty && !jsInto(arg, sizeof(arg), x0, x1, depth)) return false;
                if (JSM("sort") && empty) snprintf(tmp, sizeof(tmp), "sorted(%s)", cur);
                else if (JSM("reverse") && empty) snprintf(tmp, sizeof(tmp), "reversed(%s)", cur);
                else if (JSM("join") && !empty) snprintf(tmp, sizeof(tmp), "join(%s, %s)", cur, arg);
                else if (JSM("toFixed") && !empty) snprintf(tmp, sizeof(tmp), "format_float(%s, %s)", cur, arg);
                else if (JSM("toUpperCase") && empty) snprintf(tmp, sizeof(tmp), "upper(%s)", cur);
                else if (JSM("toLowerCase") && empty) snprintf(tmp, sizeof(tmp), "lower(%s)", cur);
                else if (JSM("trim") && empty) snprintf(tmp, sizeof(tmp), "trim(%s)", cur);
                else if (JSM("includes") && !empty) snprintf(tmp, sizeof(tmp), "contains(%s, %s)", cur, arg);
                else if (JSM("startsWith") && !empty) snprintf(tmp, sizeof(tmp), "starts_with(%s, %s)", cur, arg);
                else if (JSM("endsWith") && !empty) snprintf(tmp, sizeof(tmp), "ends_with(%s, %s)", cur, arg);
                else if (JSM("split") && !empty) snprintf(tmp, sizeof(tmp), "split(%s, %s)", cur, arg);
                else if (JSM("has") && !empty) snprintf(tmp, sizeof(tmp), "has(%s, %s)", cur, arg);
                else if (JSM("keys") && empty) snprintf(tmp, sizeof(tmp), "keys(%s)", cur);
                else if (JSM("values") && empty) snprintf(tmp, sizeof(tmp), "values(%s)", cur);
                else if (g_jsRuby && JSM("count") && !empty) snprintf(tmp, sizeof(tmp), "count(%s, %s)", cur, arg);
                else return false;
                snprintf(cur, sizeof(cur), "%s", tmp);
                c = pe + 1;
            } else {
                if (JSM("length") || JSM("size")) snprintf(tmp, sizeof(tmp), "length(%s)", cur);
                else snprintf(tmp, sizeof(tmp), "%s.%.*s", cur, ml, m0);
                snprintf(cur, sizeof(cur), "%s", tmp);
                c = m1;
            }
#undef JSM
        } else if (c < b && *c == '[') {
            if (cmp) return false;
            const char *pe = jsClose(c, b);
            if (!pe || !jsInto(arg, sizeof(arg), c + 1, pe, depth)) return false;
            snprintf(tmp, sizeof(tmp), "%s[%s]", cur, arg);
            snprintf(cur, sizeof(cur), "%s", tmp);
            c = pe + 1;
        } else {
            break;
        }
    }
    /* `!xs.empty?` */
    if (cmp && o->k && o->p[o->k - 1] == '!') {
        o->k--;
        o->p[o->k] = '\0';
        char *eq = strstr(cur, " == ");
        if (!eq) return false;
        if (strcmp(eq, " == \"\"") == 0) {
            eq[1] = '!'; /* `item != ""` */
        } else if (strncmp(cur, "length(", 7) == 0 && strcmp(eq, " == 0") == 0) {
            eq[1] = '>'; /* `length(xs) > 0` */
            memmove(eq + 2, eq + 3, strlen(eq + 3) + 1);
        } else {
            eq[1] = '!';
        }
    }
    jsPuts(o, cur);
    *pc = c;
    return o->ok;
}

/* An expression with no top-level ternary: operands and operators. */
static bool jsSeq(JsBuf *o, const char *a, const char *b, int depth) {
    const char *c = a;
    while (c < b) {
        if (*c == ' ' || *c == '\t') {
            while (c < b && (*c == ' ' || *c == '\t')) c++;
            if (o->k && o->p[o->k - 1] != ' ' && o->p[o->k - 1] != '(' && c < b) jsPuts(o, " ");
            continue;
        }
        if (!strncmp(c, "=>", 2) || !strncmp(c, "??", 2) || !strncmp(c, "?.", 2) || *c == '?' ||
            (*c == '=' && c[1] != '=') || !strncmp(c, "++", 2) || !strncmp(c, "--", 2))
            return false;
        if (!strncmp(c, "===", 3) || !strncmp(c, "!==", 3)) {
            jsPuts(o, *c == '=' ? "==" : "!=");
            c += 3;
            continue;
        }
        static const char *const ops[] = {"&&", "||", "==", "!=", "<=", ">=", "+", "-", "*", "/", "%", "<", ">", "!"};
        bool matched = false;
        for (size_t i = 0; i < sizeof(ops) / sizeof(ops[0]); i++) {
            size_t l = strlen(ops[i]);
            if (strncmp(c, ops[i], l) == 0) {
                jsPuts(o, ops[i]);
                c += l;
                matched = true;
                break;
            }
        }
        if (matched) continue;
        if (!jsOperand(o, &c, b, depth)) return false;
    }
    return o->ok;
}

static bool jsExpr(JsBuf *o, const char *a, const char *b, int depth) {
    if (pscalStackLow()) return false;
    if (depth > 12) return false;
    jsTrim(&a, &b);
    if (a >= b) return false;
    /* `c ? x : y` at the top level: Aether's if-expression */
    const char *q = NULL;
    for (const char *s = a; (s = jsTop(s, b, "?")) != NULL; s++) {
        if (s[1] == '?' || s[1] == '.' || (s > a && s[-1] == '?')) continue;
        if (g_jsRuby && s > a && jsIdent(s[-1])) continue; /* `xs.empty?` */
        q = s;
        break;
    }
    if (q) {
        /* the `:` that matches it, nested ternaries counted */
        int nest = 0;
        const char *col = NULL;
        for (const char *s = q + 1; s < b;) {
            const char *nq = jsTop(s, b, "?"), *nc = jsTop(s, b, ":");
            if (!nc) break;
            if (nq && nq < nc) {
                nest++;
                s = nq + 1;
                continue;
            }
            if (nest == 0) {
                col = nc;
                break;
            }
            nest--;
            s = nc + 1;
        }
        if (!col) return false;
        char cond[300], x[300], y[300];
        if (!jsInto(cond, sizeof(cond), a, q, depth) || !jsInto(x, sizeof(x), q + 1, col, depth) ||
            !jsInto(y, sizeof(y), col + 1, b, depth))
            return false;
        jsPuts(o, "if ");
        jsPuts(o, cond);
        jsPuts(o, " { ");
        jsPuts(o, x);
        jsPuts(o, " } else { ");
        jsPuts(o, y);
        jsPuts(o, " }");
        return o->ok;
    }
    return jsSeq(o, a, b, depth);
}

bool aetherJsExprText(const char *src, const char *a, const char *b, char *out, size_t n) {
    if (!a || !b || b <= a || !out || n == 0) return false;
    g_jsSrc = src;
    JsBuf o;
    jsInit(&o, out, n);
    bool ok = jsExpr(&o, a, b, 0) && o.ok;
    g_jsSrc = NULL;
    if (!ok) out[0] = '\0';
    return ok;
}

bool aetherRbExprText(const char *src, const char *a, const char *b, char *out, size_t n) {
    g_jsRuby = true;
    bool ok = aetherJsExprText(src ? src : aetherGetLastSource(), a, b, out, n);
    g_jsRuby = false;
    return ok;
}

/* ---- a sort with a compare function ---- */

/* `expr` with the parameter `from` written as `to` (whole words only). */
static void jsSwapParam(const char *a, const char *b, const char *from, const char *to, char *out, size_t n) {
    size_t fl = strlen(from), k = 0;
    for (const char *c = a; c < b && k + 1 < n;) {
        if ((c == a || !jsIdent(c[-1])) && (size_t)(b - c) >= fl && strncmp(c, from, fl) == 0 &&
            (c + fl == b || !jsIdent(c[fl])) && (c == a || c[-1] != '.')) {
            for (const char *t = to; *t && k + 1 < n; t++) out[k++] = *t;
            c += fl;
        } else {
            out[k++] = *c++;
        }
    }
    out[k] = '\0';
}

static bool jsSpanEq(const char *a, const char *b, const char *s) {
    size_t l = strlen(s);
    return (size_t)(b - a) == l && strncmp(a, s, l) == 0;
}

/* The value type of map `m` as the program declares it, `m: Map[Text, T]`. */
static void jsMapValueType(const char *src, const char *m, char *out, size_t n) {
    snprintf(out, n, "Int");
    if (!src) return;
    char pat[96];
    snprintf(pat, sizeof(pat), "%s: Map[Text, ", m);
    const char *d = strstr(src, pat);
    if (!d) return;
    d += strlen(pat);
    const char *e = strchr(d, ']');
    if (e && e > d && e - d < 30) snprintf(out, n, "%.*s", (int)(e - d), d);
}

/* One key of a sort: a record field, its type, the value it is filled with
 * (empty for the item itself), and its direction. */
typedef struct {
    char field[48], type[40], fill[160];
    bool desc;
} JsSortKey;

/* The records sort, told with `lead` first: declare a record of the item and
 * its keys, fill a list of them from `coll` (each item named `pa`), and sort
 * it on its fields, the minor key first. `loop`: the sorted items are read in
 * a loop, each named `name`; otherwise `name` is the list. */
static bool jsSortEmit(const char *lead, const char *rec, const char *item, const char *pa, const char *coll,
                       const JsSortKey *keys, int nk, bool loop, const char *name, char *out, size_t n) {
    char fields[300] = "", fill[400] = "", sorted[400] = "rows", tmp[400];
    JsBuf fb, lb;
    jsInit(&fb, fields, sizeof(fields));
    jsInit(&lb, fill, sizeof(fill));
    jsPuts(&fb, "item: ");
    jsPuts(&fb, item);
    jsPuts(&fb, ";");
    jsPuts(&lb, "item: ");
    jsPuts(&lb, pa);
    for (int i = 0; i < nk; i++) {
        if (!keys[i].fill[0]) continue;
        bool dup = false;
        for (int j = 0; j < i; j++) dup |= strcmp(keys[i].field, keys[j].field) == 0;
        if (dup) continue;
        jsPuts(&fb, " ");
        jsPuts(&fb, keys[i].field);
        jsPuts(&fb, ": ");
        jsPuts(&fb, keys[i].type);
        jsPuts(&fb, ";");
        jsPuts(&lb, ", ");
        jsPuts(&lb, keys[i].field);
        jsPuts(&lb, ": ");
        jsPuts(&lb, keys[i].fill);
    }
    if (!fb.ok || !lb.ok) return false;
    for (int i = nk - 1; i >= 0; i--) {
        snprintf(tmp, sizeof(tmp), "%s(%s, \"%s\")", keys[i].desc ? "sorted_by_desc" : "sorted_by", sorted,
                 keys[i].field);
        snprintf(sorted, sizeof(sorted), "%s", tmp);
    }
    int w;
    if (loop)
        w = snprintf(out, n,
                     "%s: sort records on their fields, the minor key first, as the sort is stable. Declare `type %s "
                     "{ %s }` before `fn main`, then `let rows: %s[] = []; loop %s in %s { rows = rows + [new %s { %s "
                     "}]; } loop r in %s { let %s: %s = r.item;`",
                     lead, rec, fields, rec, pa, coll, rec, fill, sorted, name, item);
    else
        w = snprintf(out, n,
                     "%s: sort records on their fields, the minor key first, as the sort is stable. Declare `type %s "
                     "{ %s }` before `fn main`, then `let rows: %s[] = []; loop %s in %s { rows = rows + [new %s { %s "
                     "}]; } let %s: %s[] = []; loop r in %s { %s = %s + [r.item]; }`",
                     lead, rec, fields, rec, pa, coll, rec, fill, name, item, sorted, name, name);
    return w > 0 && (size_t)w < n;
}

bool aetherJsSortHint(const char *src, int line, const char *recvType, char *out, size_t n) {
    if (!src || line < 1 || !recvType) return false;
    const char *ls = src;
    for (int l = 1; l < line && ls; l++) {
        ls = strchr(ls, '\n');
        if (ls) ls++;
    }
    if (!ls) return false;
    const char *le = strchr(ls, '\n');
    if (!le) le = ls + strlen(ls);
    const char *srt = NULL;
    for (const char *s = ls; s + 6 < le; s++)
        if (strncmp(s, ".sort(", 6) == 0) { srt = s; break; }
    if (!srt) return false;
    const char *pe = jsClose(srt + 5, le);
    if (!pe) return false;
    /* `(a, b) => body` */
    const char *c = srt + 6;
    while (*c == ' ') c++;
    if (*c != '(') return false;
    const char *pc = jsClose(c, pe);
    if (!pc) return false;
    char pa[24], pb[24];
    {
        const char *x0 = c + 1, *x1 = x0;
        while (x1 < pc && jsIdent(*x1)) x1++;
        const char *y0 = x1;
        while (y0 < pc && (*y0 == ' ' || *y0 == ',')) y0++;
        const char *y1 = y0;
        while (y1 < pc && jsIdent(*y1)) y1++;
        if (x1 == x0 || y1 == y0 || x1 - x0 > 20 || y1 - y0 > 20) return false;
        snprintf(pa, sizeof(pa), "%.*s", (int)(x1 - x0), x0);
        snprintf(pb, sizeof(pb), "%.*s", (int)(y1 - y0), y0);
    }
    const char *ar = pc + 1;
    while (*ar == ' ') ar++;
    if (strncmp(ar, "=>", 2) != 0) return false;
    const char *body = ar + 2, *bodyEnd = pe;
    jsTrim(&body, &bodyEnd);
    if (body < bodyEnd && *body == '{') return false;
    /* the receiver: after `= ` or `of `, up to `.sort(` */
    const char *r0 = NULL;
    const char *eq = NULL;
    for (const char *s = ls; s < srt; s++)
        if (*s == '=' && s[1] != '=' && s[1] != '>' && (s == ls || (s[-1] != '=' && s[-1] != '!' && s[-1] != '<' && s[-1] != '>')))
            eq = s;
    const char *of = NULL;
    for (const char *s = ls; s + 4 <= srt; s++)
        if (strncmp(s, " of ", 4) == 0) of = s;
    if (of) r0 = of + 4;
    else if (eq) r0 = eq + 1;
    if (!r0) return false;
    while (*r0 == ' ') r0++;
    char coll[160];
    if (!aetherJsExprText(src, r0, srt, coll, sizeof(coll))) return false;
    /* the result's name: `const order = ...` or the loop's `for (const p of` */
    char name[48] = "";
    const char *h = ls;
    while (*h == ' ' || *h == '\t') h++;
    bool loop = false;
    if (!strncmp(h, "for (", 5) || !strncmp(h, "for(", 4)) {
        loop = true;
        h = strchr(h, '(') + 1;
    }
    if (!strncmp(h, "const ", 6)) h += 6;
    else if (!strncmp(h, "let ", 4)) h += 4;
    else if (!strncmp(h, "var ", 4)) h += 4;
    const char *n1 = h;
    while (jsIdent(*n1)) n1++;
    if (n1 == h || n1 - h > 40) return false;
    snprintf(name, sizeof(name), "%.*s", (int)(n1 - h), h);
    size_t rtl = strlen(recvType);
    char item[64];
    if (rtl < 3 || rtl - 2 >= sizeof(item) || strcmp(recvType + rtl - 2, "[]") != 0) return false;
    snprintf(item, sizeof(item), "%.*s", (int)rtl - 2, recvType);
    /* the terms of `t1 || t2 || ...`, the major key first */
    JsSortKey keys[4];
    int nk = 0;
    for (const char *t0 = body; t0 < bodyEnd && nk < 4;) {
        const char *orr = jsTop(t0, bodyEnd, "||");
        const char *t1 = orr ? orr : bodyEnd, *u0 = t0, *u1 = t1;
        jsTrim(&u0, &u1);
        const char *lc = jsTop(u0, u1, ".localeCompare(");
        const char *minus = jsTop(u0, u1, " - ");
        const char *x0, *x1, *y0, *y1;
        if (lc) {
            const char *lp = lc + 14, *lq = jsClose(lp, u1);
            if (!lq) return false;
            x0 = u0; x1 = lc; y0 = lp + 1; y1 = lq;
        } else if (minus) {
            x0 = u0; x1 = minus; y0 = minus + 3; y1 = u1;
        } else {
            return false;
        }
        jsTrim(&x0, &x1);
        jsTrim(&y0, &y1);
        /* x is the key of one parameter, y the same key of the other */
        char xs[160], ya[160];
        jsSwapParam(y0, y1, pb, "\x01", ya, sizeof(ya));
        jsSwapParam(ya, ya + strlen(ya), pa, pb, xs, sizeof(xs));
        jsSwapParam(xs, xs + strlen(xs), "\x01", pa, ya, sizeof(ya));
        if (!jsSpanEq(x0, x1, ya)) return false;
        bool xIsA = false;
        char ka[160];
        jsSwapParam(x0, x1, pa, "\x02", ka, sizeof(ka));
        xIsA = strchr(ka, '\x02') != NULL;
        bool desc = !xIsA;
        /* the key written with the first parameter */
        char keyA[160];
        if (xIsA) snprintf(keyA, sizeof(keyA), "%.*s", (int)(x1 - x0), x0);
        else snprintf(keyA, sizeof(keyA), "%.*s", (int)(y1 - y0), y0);
        if (jsSpanEq(keyA, keyA + strlen(keyA), pa)) {
            snprintf(keys[nk].field, sizeof(keys[nk].field), "item");
            snprintf(keys[nk].type, sizeof(keys[nk].type), "%s", item);
            keys[nk].fill[0] = '\0';
        } else {
            /* `totals[a]`: a map's value, the field in the map's name */
            const char *k0 = keyA, *k1 = k0;
            while (jsIdent(*k1)) k1++;
            char want[64];
            snprintf(want, sizeof(want), "[%s]", pa);
            if (k1 == k0 || k1 - k0 > 40 || strcmp(k1, want) != 0) return false;
            snprintf(keys[nk].field, sizeof(keys[nk].field), "%.*s", (int)(k1 - k0), k0);
            jsMapValueType(src, keys[nk].field, keys[nk].type, sizeof(keys[nk].type));
            snprintf(keys[nk].fill, sizeof(keys[nk].fill), "%s", keyA);
        }
        keys[nk].desc = desc;
        nk++;
        t0 = orr ? orr + 2 : bodyEnd;
    }
    if (nk < 1) return false;
    bool anyMap = false;
    for (int i = 0; i < nk; i++) anyMap |= keys[i].fill[0] != '\0';
    if (!anyMap) return false;
    char rec[64];
    snprintf(rec, sizeof(rec), "%c%sRow", toupper((unsigned char)name[0]), name + 1);
    return jsSortEmit("Aether has no closures, so `sort` takes no compare function", rec, item, pa, coll, keys, nk,
                      loop, name, out, n);
}

/* ---- Ruby's blocks and predicates ---- */

/* Line `line` (from 1) of `src`, [*ls, *le). */
static bool jsLine(const char *src, int line, const char **ls, const char **le) {
    if (!src || line < 1) return false;
    const char *s = src;
    for (int l = 1; l < line && s; l++) {
        s = strchr(s, '\n');
        if (s) s++;
    }
    if (!s) return false;
    *ls = s;
    *le = strchr(s, '\n');
    if (!*le) *le = s + strlen(s);
    return true;
}

/* `name: Map[K, V]` as the program declares it: K into `key`, V into `val`;
 * Ruby's `name = Hash.new(0.0)` gives Text and Real. Defaults Text and Int. */
static void rbMapTypes(const char *src, const char *name, char *key, size_t kn, char *val, size_t vn) {
    snprintf(key, kn, "Text");
    snprintf(val, vn, "Int");
    if (!src || !name[0]) return;
    char pat[96];
    snprintf(pat, sizeof(pat), "%s: Map[", name);
    const char *d = strstr(src, pat);
    if (d) {
        d += strlen(pat);
        const char *c = strchr(d, ','), *e = c ? strchr(c, ']') : NULL;
        if (c && e && c - d < 30 && e - c < 40) {
            snprintf(key, kn, "%.*s", (int)(c - d), d);
            c++;
            while (*c == ' ') c++;
            snprintf(val, vn, "%.*s", (int)(e - c), c);
        }
        return;
    }
    snprintf(pat, sizeof(pat), "%s = Hash.new(0.", name);
    if (strstr(src, pat)) snprintf(val, vn, "Real");
}

/* The element type of list `name`, `name: T[]`; default Text. */
static void rbListType(const char *src, const char *name, char *out, size_t n) {
    snprintf(out, n, "Text");
    if (!src || !name[0]) return;
    char pat[96];
    snprintf(pat, sizeof(pat), "%s: ", name);
    for (const char *d = strstr(src, pat); d; d = strstr(d + 1, pat)) {
        if (d > src && jsIdent(d[-1])) continue;
        const char *t0 = d + strlen(pat), *t1 = t0;
        while (jsIdent(*t1)) t1++;
        if (t1 > t0 && t1[0] == '[' && t1[1] == ']' && t1 - t0 < 30) {
            snprintf(out, n, "%.*s", (int)(t1 - t0), t0);
            return;
        }
    }
}

/* `{ |a, b| body }` at `bo` (the `{`): the parameters and the body. */
static bool rbBlock(const char *bo, const char *le, char *p1, char *p2, size_t pn, const char **b0, const char **b1,
                    const char **after) {
    if (bo >= le || *bo != '{') return false;
    const char *bc = jsClose(bo, le);
    if (!bc) return false;
    const char *pp = bo + 1;
    while (pp < bc && *pp == ' ') pp++;
    if (pp >= bc || *pp != '|') return false;
    const char *pq = memchr(pp + 1, '|', (size_t)(bc - pp - 1));
    if (!pq) return false;
    p1[0] = p2[0] = '\0';
    const char *x = pp + 1;
    for (int i = 0; i < 2 && x < pq; i++) {
        while (x < pq && (*x == ' ' || *x == ',')) x++;
        const char *y = x;
        while (y < pq && jsIdent(*y)) y++;
        if (y == x || (size_t)(y - x) >= pn) return false;
        snprintf(i ? p2 : p1, pn, "%.*s", (int)(y - x), x);
        x = y;
        while (x < pq && *x == ' ') x++;
        if (x < pq && *x != ',') return false;
    }
    if (!p1[0]) return false;
    *b0 = pq + 1;
    *b1 = bc;
    jsTrim(b0, b1);
    *after = bc + 1;
    return *b1 > *b0;
}

/* The statement's assigned name, `single` in `single = ...` or `let single =
 * ...`, and where its value starts; false when the line assigns nothing. */
static bool rbAssigned(const char *ls, const char *lim, char *name, size_t n, const char **val) {
    const char *h = ls;
    while (h < lim && (*h == ' ' || *h == '\t')) h++;
    if (!strncmp(h, "let ", 4)) h += 4;
    const char *e = h;
    while (e < lim && jsIdent(*e)) e++;
    if (e == h || (size_t)(e - h) >= n) return false;
    const char *q = e;
    if (q < lim && *q == ':') { /* `let single: Text[] = ...` */
        while (q < lim && *q != '=') q++;
    }
    while (q < lim && *q == ' ') q++;
    if (q >= lim || *q != '=' || q[1] == '=') return false;
    snprintf(name, n, "%.*s", (int)(e - h), h);
    q++;
    while (q < lim && *q == ' ') q++;
    *val = q;
    return true;
}

/* `name` alone, or `keys(name)`: the map's name into `m`. */
static bool rbKeysOf(const char *coll, char *m, size_t n) {
    const char *c = coll;
    bool inKeys = !strncmp(c, "keys(", 5);
    if (inKeys) c += 5;
    const char *e = c;
    while (jsIdent(*e)) e++;
    if (e == c || (size_t)(e - c) >= n) return false;
    if (inKeys ? strcmp(e, ")") != 0 : *e != '\0') return false;
    snprintf(m, n, "%.*s", (int)(e - c), c);
    return true;
}

bool aetherRbSortByHint(const char *src, int line, char *out, size_t n) {
    const char *ls, *le;
    if (!jsLine(src, line, &ls, &le)) return false;
    const char *sb = NULL;
    for (const char *s = ls; s + 8 <= le; s++)
        if (!strncmp(s, ".sort_by", 8) && !jsIdent(s[8])) { sb = s; break; }
    if (!sb) return false;
    const char *bo = sb + 8;
    while (bo < le && *bo == ' ') bo++;
    char p1[24], p2[24];
    const char *b0, *b1, *after;
    if (!rbBlock(bo, le, p1, p2, sizeof(p1), &b0, &b1, &after)) return false;
    /* `counts.sort_by { |w, c| -c }` gives pairs, which the map hint tells as
     * records of its own (`ruby_sort_by_fail`) */
    if (p2[0]) return false;
    char name[48] = "";
    const char *r0 = ls;
    if (!rbAssigned(ls, sb, name, sizeof(name), &r0)) {
        while (r0 < sb && (*r0 == ' ' || *r0 == '\t')) r0++;
        name[0] = '\0';
    }
    char coll[160], mapName[48] = "", keyT[40], valT[40];
    if (!aetherRbExprText(src, r0, sb, coll, sizeof(coll))) return false;
    bool isMap = rbKeysOf(coll, mapName, sizeof(mapName));
    if (isMap && strncmp(coll, "keys(", 5) != 0) return false;
    char itemT[40];
    if (isMap) {
        rbMapTypes(src, mapName, keyT, sizeof(keyT), valT, sizeof(valT));
        snprintf(itemT, sizeof(itemT), "%s", keyT);
    } else {
        rbListType(src, coll, itemT, sizeof(itemT));
    }
    /* the keys, `[-revenue[i], i]` or one */
    const char *k0 = b0, *k1 = b1;
    if (*k0 == '[') {
        if (jsClose(k0, k1 + 1) != k1 - 1) return false;
        k0++;
        k1--;
    }
    JsSortKey keys[4];
    int nk = 0;
    bool anyMap = false;
    while (k0 < k1 && nk < 4) {
        const char *comma = jsTop(k0, k1, ",");
        const char *e0 = k0, *e1 = comma ? comma : k1;
        jsTrim(&e0, &e1);
        bool desc = false;
        if (e0 < e1 && *e0 == '-') {
            desc = true;
            e0++;
            while (e0 < e1 && *e0 == ' ') e0++;
        }
        JsSortKey *k = &keys[nk];
        k->desc = desc;
        k->fill[0] = '\0';
        if (jsSpanEq(e0, e1, p1)) {
            snprintf(k->field, sizeof(k->field), "item");
            snprintf(k->type, sizeof(k->type), "%s", itemT);
        } else {
            /* `revenue[i]` */
            const char *m1 = e0;
            while (m1 < e1 && jsIdent(*m1)) m1++;
            char want[40];
            snprintf(want, sizeof(want), "[%s]", p1);
            if (m1 == e0 || m1 - e0 > 40 || !jsSpanEq(m1, e1, want)) return false;
            snprintf(k->field, sizeof(k->field), "%.*s", (int)(m1 - e0), e0);
            char kt[40];
            rbMapTypes(src, k->field, kt, sizeof(kt), k->type, sizeof(k->type));
            snprintf(k->fill, sizeof(k->fill), "%.*s", (int)(e1 - e0), e0);
        }
        anyMap |= k->fill[0] != '\0';
        nk++;
        k0 = comma ? comma + 1 : k1;
    }
    if (!nk || !anyMap || k0 < k1) return false;
    /* what follows: `.reverse`, then `.each do |i|` or nothing */
    const char *a = after;
    while (a < le && *a == ' ') a++;
    if (!strncmp(a, ".reverse", 8) && !jsIdent(a[8])) {
        for (int i = 0; i < nk; i++) keys[i].desc = !keys[i].desc;
        a += 8;
    }
    bool loop = false;
    if (!strncmp(a, ".each", 5) && !jsIdent(a[5])) {
        const char *x = a + 5;
        while (x < le && *x == ' ') x++;
        if (!strncmp(x, "do", 2)) x += 2;
        else if (*x == '{') x++;
        else return false;
        while (x < le && *x == ' ') x++;
        if (*x != '|') return false;
        const char *y = ++x;
        while (y < le && jsIdent(*y)) y++;
        if (y == x || *y != '|' || (size_t)(y - x) >= sizeof(name)) return false;
        snprintf(name, sizeof(name), "%.*s", (int)(y - x), x);
        loop = true;
    } else {
        while (a < le && (*a == ' ' || *a == ';' || *a == '\r')) a++;
        if (a < le || !name[0]) return false;
    }
    const char *major = NULL;
    for (int i = 0; i < nk && !major; i++)
        if (keys[i].fill[0]) major = keys[i].field;
    char rec[64];
    snprintf(rec, sizeof(rec), "%c%sRow", toupper((unsigned char)major[0]), major + 1);
    return jsSortEmit("Aether has no closures, so `sort_by` takes no block", rec, itemT, p1, coll, keys, nk, loop,
                      name, out, n);
}

/* Python's `for n in sorted(avg, key=lambda n: (-avg[n], n)):` (a model
 * tester's Python series, round 1231's program walked ahead: the line had no
 * hint at all, only "expected ')' to close argument list"). The records sort,
 * as Ruby's `sort_by` is told. Keys: `m[p]`, `-m[p]`, `(m[p], p)`, `(-m[p],
 * p)`, with `reverse=True` or not. */
bool aetherPySortedLambdaHint(const char *src, int line, char *out, size_t n) {
    const char *ls, *le;
    if (!jsLine(src, line, &ls, &le)) return false;
    while (ls < le && (*ls == ' ' || *ls == '\t')) ls++;
    while (le > ls && (le[-1] == ' ' || le[-1] == '\r' || le[-1] == '\t')) le--;
    if (le - ls < 20 || strncmp(ls, "for ", 4) != 0 || le[-1] != ':') return false;
    const char *c = ls + 4;
    char name[40], m[48], pa[24];
    const char *x = c;
    while (jsIdent(*x)) x++;
    if (x == c || (size_t)(x - c) >= sizeof(name)) return false;
    snprintf(name, sizeof(name), "%.*s", (int)(x - c), c);
    if (strncmp(x, " in sorted(", 11) != 0) return false;
    c = x + 11;
    x = c;
    while (jsIdent(*x)) x++;
    if (x == c || (size_t)(x - c) >= sizeof(m)) return false;
    snprintf(m, sizeof(m), "%.*s", (int)(x - c), c);
    if (strncmp(x, ", key=lambda ", 13) != 0) return false;
    c = x + 13;
    x = c;
    while (jsIdent(*x)) x++;
    if (x == c || (size_t)(x - c) >= sizeof(pa) || *x != ':') return false;
    snprintf(pa, sizeof(pa), "%.*s", (int)(x - c), c);
    c = x + 1;
    while (*c == ' ') c++;
    bool tuple = false, neg = false, ties = false, rev = false;
    if (*c == '(') { tuple = true; c++; }
    if (*c == '-') { neg = true; c++; }
    char want[120];
    snprintf(want, sizeof(want), "%s[%s]", m, pa);
    if (strncmp(c, want, strlen(want)) != 0) return false;
    c += strlen(want);
    if (tuple) {
        snprintf(want, sizeof(want), ", %s)", pa);
        if (strncmp(c, want, strlen(want)) != 0) return false;
        c += strlen(want);
        ties = true;
    }
    if (!strncmp(c, ", reverse=True", 14)) { rev = true; c += 14; }
    if (strncmp(c, "):", 2) != 0 || c + 2 != le) return false;
    JsSortKey keys[2];
    memset(keys, 0, sizeof(keys));
    int nk = 0;
    snprintf(keys[nk].field, sizeof(keys[nk].field), "%s", strcmp(m, "item") ? m : "value");
    {
        /* the map's value type as the program declares it; none, no hint */
        char pat[96];
        snprintf(pat, sizeof(pat), "%s: Map[Text, ", m);
        if (!strstr(src, pat)) return false;
    }
    jsMapValueType(src, m, keys[nk].type, sizeof(keys[nk].type));
    snprintf(keys[nk].fill, sizeof(keys[nk].fill), "%s[%s]", m, pa);
    keys[nk++].desc = neg != rev;
    if (ties) {
        snprintf(keys[nk].field, sizeof(keys[nk].field), "item");
        snprintf(keys[nk].type, sizeof(keys[nk].type), "Text");
        keys[nk++].desc = rev;
    }
    char rec[64], coll[80];
    snprintf(rec, sizeof(rec), "%c%sRow", toupper((unsigned char)keys[0].field[0]), keys[0].field + 1);
    snprintf(coll, sizeof(coll), "keys(%s)", m);
    return jsSortEmit("this is Python: Aether has no closures, so `sorted` takes no `key=lambda`", rec, "Text", pa,
                      coll, keys, nk, true, name, out, n);
}

bool aetherRbSelectHint(const char *src, int line, char *out, size_t n) {
    const char *ls, *le;
    if (!jsLine(src, line, &ls, &le)) return false;
    const char *sel = NULL;
    bool reject = false;
    for (const char *s = ls; s + 7 <= le && !sel; s++)
        if ((!strncmp(s, ".select", 7) || !strncmp(s, ".reject", 7)) && !jsIdent(s[7])) {
            sel = s;
            reject = s[1] == 'r';
        }
    if (!sel) return false;
    char name[48], p1[24], p2[24];
    const char *r0, *b0, *b1, *after;
    if (!rbAssigned(ls, sel, name, sizeof(name), &r0)) return false;
    const char *bo = sel + 7;
    while (bo < le && *bo == ' ') bo++;
    if (!rbBlock(bo, le, p1, p2, sizeof(p1), &b0, &b1, &after)) return false;
    char recv[96];
    if (!aetherRbExprText(src, r0, sel, recv, sizeof(recv))) return false;
    const char *re = recv;
    while (jsIdent(*re)) re++;
    if (*re || re == recv) return false; /* a plain name */
    /* the test, its parameters written the Aether way */
    char body[300], cond[300], tmp[300];
    snprintf(body, sizeof(body), "%.*s", (int)(b1 - b0), b0);
    bool isMap = p2[0] != '\0';
    const char *kv = isMap ? (strcmp(p1, "_") == 0 ? "k" : p1) : p1;
    if (isMap) {
        char mk[140];
        snprintf(mk, sizeof(mk), "%s[%s]", recv, kv);
        jsSwapParam(body, body + strlen(body), p2, mk, tmp, sizeof(tmp));
        snprintf(body, sizeof(body), "%s", tmp);
    }
    if (!aetherRbExprText(src, body, body + strlen(body), cond, sizeof(cond))) return false;
    if (reject) {
        snprintf(tmp, sizeof(tmp), "!(%s)", cond);
        snprintf(cond, sizeof(cond), "%s", tmp);
    }
    /* what follows the block */
    const char *a = after;
    while (a < le && *a == ' ') a++;
    bool wantKeys = false, sortIt = false, countIt = false;
    if (isMap && !strncmp(a, ".keys", 5) && !jsIdent(a[5])) {
        wantKeys = true;
        a += 5;
    }
    if (!strncmp(a, ".sort", 5) && !jsIdent(a[5])) {
        sortIt = true;
        a += 5;
    } else if (!strncmp(a, ".size", 5) && !jsIdent(a[5])) {
        countIt = true;
        a += 5;
    } else if (!strncmp(a, ".count", 6) && !jsIdent(a[6])) {
        countIt = true;
        a += 6;
    } else if (!strncmp(a, ".length", 7) && !jsIdent(a[7])) {
        countIt = true;
        a += 7;
    }
    while (a < le && (*a == ' ' || *a == ';' || *a == '\r')) a++;
    if (a != le) return false;
    const char *verb = reject ? "reject" : "select";
    char keyT[40], valT[40], elT[40], seq[140];
    int w;
    if (isMap) {
        rbMapTypes(src, recv, keyT, sizeof(keyT), valT, sizeof(valT));
        snprintf(seq, sizeof(seq), sortIt ? "sorted(keys(%s))" : "keys(%s)", recv);
        if (countIt)
            w = snprintf(out, n, "Aether has no closures, so `%s` takes no block: count in a loop, `let %s: Int = 0; "
                         "loop %s in keys(%s) { if %s { %s += 1; } }`", verb, name, kv, recv, cond, name);
        else if (wantKeys)
            w = snprintf(out, n, "Aether has no closures, so `%s` takes no block: build the list in a loop, `let %s: "
                         "%s[] = []; loop %s in %s { if %s { %s = %s + [%s]; } }`", verb, name, keyT, kv, seq, cond,
                         name, name, kv);
        else if (!sortIt)
            w = snprintf(out, n, "Aether has no closures, so `%s` takes no block: build the map in a loop, `let %s: "
                         "Map[%s, %s] = {}; loop %s in keys(%s) { if %s { %s[%s] = %s[%s]; } }`", verb, name, keyT,
                         valT, kv, recv, cond, name, kv, recv, kv);
        else
            return false;
    } else {
        rbListType(src, recv, elT, sizeof(elT));
        snprintf(seq, sizeof(seq), sortIt ? "sorted(%s)" : "%s", recv);
        if (countIt)
            w = snprintf(out, n, "Aether has no closures, so `%s` takes no block: count in a loop, `let %s: Int = 0; "
                         "loop %s in %s { if %s { %s += 1; } }`", verb, name, kv, recv, cond, name);
        else
            w = snprintf(out, n, "Aether has no closures, so `%s` takes no block: build the list in a loop, `let %s: "
                         "%s[] = []; loop %s in %s { if %s { %s = %s + [%s]; } }`", verb, name, elT, kv, seq, cond,
                         name, name, kv);
    }
    return w > 0 && (size_t)w < n;
}

bool aetherRbCondHint(const char *src, const char *at, char *out, size_t n) {
    if (!src || !at) return false;
    const char *ls = at, *le = at;
    while (ls > src && ls[-1] != '\n') ls--;
    while (*le && *le != '\n') le++;
    const char *h = ls;
    while (h < le && (*h == ' ' || *h == '\t')) h++;
    if (h < le && *h == '}') {
        h++;
        while (h < le && *h == ' ') h++;
    }
    /* the statement around the test */
    enum { JS_K_NEXT, JS_K_BREAK, JS_K_RETURN, JS_K_IF, JS_K_ELSIF, JS_K_UNLESS } kind;
    const char *c0;
    char retVal[80] = "";
    if (!strncmp(h, "next if ", 8)) { kind = JS_K_NEXT; c0 = h + 8; }
    else if (!strncmp(h, "break if ", 9)) { kind = JS_K_BREAK; c0 = h + 9; }
    else if (!strncmp(h, "if ", 3)) { kind = JS_K_IF; c0 = h + 3; }
    else if (!strncmp(h, "elsif ", 6)) { kind = JS_K_ELSIF; c0 = h + 6; }
    else if (!strncmp(h, "unless ", 7)) { kind = JS_K_UNLESS; c0 = h + 7; }
    else if (!strncmp(h, "return ", 7)) {
        const char *ri = jsTop(h + 7, le, " if ");
        if (!ri) {
            if (strncmp(h + 7, "if ", 3)) return false;
            ri = h + 6;
        } else {
            const char *v0 = h + 7, *v1 = ri;
            jsTrim(&v0, &v1);
            if (v1 > v0 && !aetherRbExprText(src, v0, v1, retVal, sizeof(retVal))) return false;
        }
        kind = JS_K_RETURN;
        c0 = ri + 4;
    } else {
        return false;
    }
    const char *c1 = le;
    const char *hash = jsTop(c0, c1, "#");
    if (hash) c1 = hash;
    /* `if ps.nil? { continue; }`: the test ends at its block */
    bool oneLine = false;
    {
        int d = 0;
        char q = 0;
        for (const char *c = c0; c < c1; c++) {
            if (q) {
                if (*c == '\\') c++;
                else if (*c == q) q = 0;
                continue;
            }
            if (*c == '"' || *c == '\'') q = *c;
            else if (*c == '(' || *c == '[') d++;
            else if (*c == ')' || *c == ']') d--;
            else if (*c == '{' && d == 0) {
                oneLine = jsClose(c, c1) != NULL;
                c1 = c;
                break;
            }
        }
    }
    jsTrim(&c0, &c1);
    while (c1 > c0 && (c1[-1] == ';' || c1[-1] == '{' || c1[-1] == ' ' || c1[-1] == '\r')) c1--;
    if (c1 - c0 > 5 && !strncmp(c1 - 5, " then", 5)) c1 -= 5;
    if (c1 <= c0) return false;
    if (jsTop(c0, c1, "&&") || jsTop(c0, c1, " and ") || jsTop(c0, c1, " or ")) return false;
    char kept[400] = "", dropped[200] = "", oks[300] = "", preds[80] = "", parses[300] = "";
    int nKept = 0, nDropped = 0, nOk = 0;
    for (const char *t0 = c0; t0 < c1;) {
        const char *orr = jsTop(t0, c1, "||");
        const char *u0 = t0, *u1 = orr ? orr : c1;
        jsTrim(&u0, &u1);
        if (u1 <= u0) return false;
        /* the predicates named, in order */
        for (const char *q = u0; q < u1; q++) {
            if (*q != '?' || q == u0 || !jsIdent(q[-1])) continue;
            const char *w0 = q;
            while (w0 > u0 && jsIdent(w0[-1])) w0--;
            if (w0 == u0 || w0[-1] != '.') continue;
            char pn[32];
            snprintf(pn, sizeof(pn), "`%.*s?`", (int)(q - w0), w0);
            if (!strstr(preds, pn) && strlen(preds) + strlen(pn) + 8 < sizeof(preds)) {
                if (preds[0]) strcat(preds, ",");
                strcat(preds, pn);
            }
        }
        const char *id1 = u0;
        while (id1 < u1 && jsIdent(*id1)) id1++;
        if (id1 > u0 && u1 - id1 == 5 && !strncmp(id1, ".nil?", 5)) {
            char pat[64];
            snprintf(pat, sizeof(pat), "let (%.*s, ", (int)(id1 - u0), u0);
            const char *d = strstr(src, pat);
            /* `q = Integer(qs)` still Ruby's: told with the `let (...)` it
             * becomes (round 1214's line 15) */
            const char *call = NULL;
            bool isInt = false;
            for (int f = 0; f < 2 && !call && !d; f++) {
                snprintf(pat, sizeof(pat), "%.*s = %s(", (int)(id1 - u0), u0, f ? "Float" : "Integer");
                for (const char *r = strstr(src, pat); r; r = strstr(r + 1, pat))
                    if (r == src || !jsIdent(r[-1])) {
                        call = r;
                        isInt = f == 0;
                        break;
                    }
            }
            if (call) {
                const char *a0 = strchr(call, '(') + 1, *a1 = a0;
                int dd = 0;
                while (*a1 && *a1 != '\n' && !(dd == 0 && (*a1 == ',' || *a1 == ')'))) {
                    if (*a1 == '(') dd++;
                    else if (*a1 == ')') dd--;
                    a1++;
                }
                if ((*a1 != ',' && *a1 != ')') || a1 == a0 || a1 - a0 > 60) return false;
                const char *s1 = call;
                while (*s1 && *s1 != '\n') s1++;
                while (s1 > call && (s1[-1] == ' ' || s1[-1] == '\t' || s1[-1] == '\r' || s1[-1] == ';')) s1--;
                if (s1 - call > 80) return false;
                int ln = 1;
                for (const char *c = src; c < call; c++) ln += *c == '\n';
                int il = (int)(id1 - u0);
                char term[60], note[120], pn[240];
                snprintf(term, sizeof(term), "!%.*sOk", il, u0);
                if (strlen(kept) + strlen(term) + 5 >= sizeof(kept)) return false;
                if (nKept++) strcat(kept, " || ");
                strcat(kept, term);
                snprintf(note, sizeof(note), "%s`%.*s.nil?` is `!%.*sOk`", nOk ? " and " : "", il, u0, il, u0);
                snprintf(pn, sizeof(pn), "%sline %d's `%.*s` is `let (%.*s, %.*sOk) = %s(%.*s);`",
                         parses[0] ? ", and " : "", ln, (int)(s1 - call), call, il, u0, il, u0,
                         isInt ? "try_parse_int" : "try_parse_real", (int)(a1 - a0), a0);
                if (strlen(oks) + strlen(note) + 1 >= sizeof(oks) || strlen(parses) + strlen(pn) + 1 >= sizeof(parses))
                    return false;
                strcat(oks, note);
                strcat(parses, pn);
                nOk++;
            } else if (d) {
                snprintf(pat, sizeof(pat), "let (%.*s, ", (int)(id1 - u0), u0);
                const char *o0 = d + strlen(pat), *o1 = o0;
                while (jsIdent(*o1)) o1++;
                if (*o1 != ')' || o1 == o0) return false;
                char term[60];
                snprintf(term, sizeof(term), "!%.*s", (int)(o1 - o0), o0);
                if (strlen(kept) + strlen(term) + 5 >= sizeof(kept)) return false;
                if (nKept++) strcat(kept, " || ");
                strcat(kept, term);
                char note[120];
                snprintf(note, sizeof(note), "%s`%.*s.nil?` is `!%.*s`", nOk ? " and " : "", (int)(id1 - u0), u0,
                         (int)(o1 - o0), o0);
                if (strlen(oks) + strlen(note) + 1 >= sizeof(oks)) return false;
                strcat(oks, note);
                nOk++;
            } else {
                char note[60];
                snprintf(note, sizeof(note), "%s`%.*s`", nDropped ? " and " : "", (int)(u1 - u0), u0);
                if (strlen(dropped) + strlen(note) + 1 >= sizeof(dropped)) return false;
                strcat(dropped, note);
                nDropped++;
            }
        } else {
            char term[200];
            if (!aetherRbExprText(src, u0, u1, term, sizeof(term))) return false;
            if (strlen(kept) + strlen(term) + 5 >= sizeof(kept)) return false;
            if (nKept++) strcat(kept, " || ");
            strcat(kept, term);
        }
        t0 = orr ? orr + 2 : c1;
    }
    if (!preds[0]) return false;
    /* "`nil?` and `empty?`" */
    char predList[100] = "";
    {
        int np = 1;
        for (const char *q = preds; *q; q++) np += *q == ',';
        int i = 0;
        for (const char *q = preds; *q;) {
            const char *e = strchr(q, ',');
            size_t l = e ? (size_t)(e - q) : strlen(q);
            const char *sep = i == 0 ? "" : (i == np - 1 ? " and " : ", ");
            size_t pl = strlen(predList);
            snprintf(predList + pl, sizeof(predList) - pl, "%s%.*s", sep, (int)l, q);
            i++;
            q = e ? e + 1 : q + l;
        }
    }
    int w;
    if (!nKept) {
        bool guards = (kind == JS_K_IF || kind == JS_K_UNLESS || kind == JS_K_ELSIF) && !oneLine;
        w = snprintf(out, n, "Ruby's %s %s not Aether's, and Aether has no `nil`: a value is always there, so %s is "
                     "never true and %s.", predList, strchr(predList, ' ') ? "are" : "is", dropped,
                     guards ? "what it guards never runs" : "the line can go");
        return w > 0 && (size_t)w < n;
    }
    char stmt[500];
    switch (kind) {
    case JS_K_NEXT: snprintf(stmt, sizeof(stmt), "if %s { continue; }", kept); break;
    case JS_K_BREAK: snprintf(stmt, sizeof(stmt), "if %s { break; }", kept); break;
    case JS_K_RETURN: snprintf(stmt, sizeof(stmt), "if %s { return%s%s; }", kept, retVal[0] ? " " : "", retVal); break;
    case JS_K_IF: snprintf(stmt, sizeof(stmt), "if %s {", kept); break;
    case JS_K_ELSIF: snprintf(stmt, sizeof(stmt), "} else if %s {", kept); break;
    case JS_K_UNLESS: snprintf(stmt, sizeof(stmt), nKept == 1 && !strchr(kept, ' ') ? "if !%s {" : "if !(%s) {", kept);
        break;
    }
    char notes[800] = "", tail[320] = "";
    if (parses[0]) snprintf(tail, sizeof(tail), ", and %s", parses);
    if (nDropped && nOk)
        snprintf(notes, sizeof(notes), ": a value is never `nil`, so %s drop%s out, and %s%s", dropped,
                 nDropped > 1 ? "" : "s", oks, tail);
    else if (nDropped)
        snprintf(notes, sizeof(notes), ": a value is never `nil`, so %s drop%s out", dropped, nDropped > 1 ? "" : "s");
    else if (nOk)
        snprintf(notes, sizeof(notes), ": %s, %s Bool of its `let (...)`%s", oks, nOk > 1 ? "each the" : "the", tail);
    w = snprintf(out, n, "Ruby's %s %s not Aether's%s; write `%s`.", predList, strchr(predList, ' ') ? "are" : "is",
                 notes, stmt);
    return w > 0 && (size_t)w < n;
}

bool aetherJsTextNeedsWords(const char *s) {
    static const char *const forms[] = {"Object.", "...", "===", "!==", ".sort(", ".join(", ".size", ".toFixed(",
                                  ".toUpperCase(", ".toLowerCase(", ".includes(", ".startsWith(", ".endsWith(",
                                  " ? ", ".reverse("};
    if (!s) return false;
    for (size_t i = 0; i < sizeof(forms) / sizeof(forms[0]); i++)
        if (strstr(s, forms[i])) return true;
    return false;
}
