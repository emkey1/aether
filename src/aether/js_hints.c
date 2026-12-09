/* js_hints.c -- JavaScript's expressions in Aether's words.
 *
 * A model tester's JavaScript series (round 1184 on) met hints that copied
 * its own expressions back unchanged: `loop g in Object.keys(gameSum).sort()
 * {`, `sorted(Object.keys(totals))`, and `println("low: ", low.size == 0 ?
 * "none" : [...low].sort().join(" "))`, none of them Aether (walked ahead of
 * round 1189). aetherJsExprText writes the common forms the Aether way and
 * gives up on the rest, so a caller keeps its own text when it cannot;
 * aetherJsSortHint tells a sort with a compare function, which a hint that
 * names `sorted(xs)` alone loses. */

#include "js_hints.h"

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

static const char *g_jsSrc;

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
        snprintf(cur, sizeof(cur), "\"%.*s\"", (int)(e - c - 1), c + 1);
        c = e + 1;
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
    for (;;) {
        if (c < b && *c == '.' && c + 1 < b && isalpha((unsigned char)c[1])) {
            const char *m0 = c + 1, *m1 = m0;
            while (m1 < b && jsIdent(*m1)) m1++;
            int ml = (int)(m1 - m0);
#define JSM(s) (ml == (int)strlen(s) && strncmp(m0, s, (size_t)ml) == 0)
            if (m1 < b && *m1 == '(') {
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
            const char *pe = jsClose(c, b);
            if (!pe || !jsInto(arg, sizeof(arg), c + 1, pe, depth)) return false;
            snprintf(tmp, sizeof(tmp), "%s[%s]", cur, arg);
            snprintf(cur, sizeof(cur), "%s", tmp);
            c = pe + 1;
        } else {
            break;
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
        static const char *ops[] = {"&&", "||", "==", "!=", "<=", ">=", "+", "-", "*", "/", "%", "<", ">", "!"};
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
    if (depth > 12) return false;
    jsTrim(&a, &b);
    if (a >= b) return false;
    /* `c ? x : y` at the top level: Aether's if-expression */
    const char *q = NULL;
    for (const char *s = a; (s = jsTop(s, b, "?")) != NULL; s++) {
        if (s[1] == '?' || s[1] == '.' || (s > a && s[-1] == '?')) continue;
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
    struct { char field[48], type[40], fill[160]; bool desc; } keys[4];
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
                     "Aether has no closures, so `sort` takes no compare function: sort records on their fields, the "
                     "minor key first, as the sort is stable. Declare `type %s { %s }` before `fn main`, then `let "
                     "rows: %s[] = []; loop %s in %s { rows = rows + [new %s { %s }]; } loop r in %s { let %s: %s = "
                     "r.item;`",
                     rec, fields, rec, pa, coll, rec, fill, sorted, name, item);
    else
        w = snprintf(out, n,
                     "Aether has no closures, so `sort` takes no compare function: sort records on their fields, the "
                     "minor key first, as the sort is stable. Declare `type %s { %s }` before `fn main`, then `let "
                     "rows: %s[] = []; loop %s in %s { rows = rows + [new %s { %s }]; } let %s: %s[] = []; loop r in "
                     "%s { %s = %s + [r.item]; }`",
                     rec, fields, rec, pa, coll, rec, fill, name, item, sorted, name, name);
    return w > 0 && (size_t)w < n;
}

bool aetherJsTextNeedsWords(const char *s) {
    static const char *forms[] = {"Object.", "...", "===", "!==", ".sort(", ".join(", ".size", ".toFixed(",
                                  ".toUpperCase(", ".toLowerCase(", ".includes(", ".startsWith(", ".endsWith(",
                                  " ? ", ".reverse("};
    if (!s) return false;
    for (size_t i = 0; i < sizeof(forms) / sizeof(forms[0]); i++)
        if (strstr(s, forms[i])) return true;
    return false;
}
