/* Perl lines in Aether's words.
 *
 * A hurried model with Perl habits writes `use strict; use warnings;`, `sub
 * main { ... }` and a call `main();`, `my @lines = (...);`, `my %sum;`,
 * `foreach my $line (@lines) {`, `my @f = split /\s+/, $line;`, `next unless
 * @f == 3;`, `my ($name, $subj, $score) = @f;`, `$score =~ /^\d+$/`,
 * `$sum{$name} += $score;`, `$cnt{$name}++;`, `sort { $avg{$b} <=> $avg{$a}
 * || $a cmp $b } keys %avg` and `printf("%s: %.1f\n", $n, $avg{$n});` (a
 * model tester's Perl series, round 850, 2026-12-07). The parser stopped at
 * `sub main {` with "missing operator or `=` between `sub` and `main`?",
 * `my ($name, $subj, $score) = @f;` was told `my (name, subj, score) = @f;`,
 * still Perl, and `keys %sum` was read as a remainder. When the program is
 * plainly Perl, an error on a Perl line is told the line as Aether writes it,
 * and, as for Lua, Scala, Julia and Elixir, the first hint ends with the count
 * of the other Perl lines and the Aether form of each Perl form they use.
 *
 * aetherPerlLineHint(line) gives that hint, or NULL when the program is not
 * Perl or the line is not one this file knows. */

#include "aether/perl_hints.h"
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
} PlBuf;

static void bputn(PlBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(PlBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bfmt(PlBuf *b, const char *fmt, ...) {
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

static void binit(PlBuf *b, char *s, size_t n) {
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

/* w inside [a, b). */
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

/* ---- literals: "..." and '...', and a /regex/ where one can start ---- */

static const char *skipQuote(const char *q, const char *b) {
    char qc = *q;
    for (q++; q < b && *q != qc; q++)
        if (*q == '\\' && q + 1 < b) q++;
    return q < b ? q : b;
}

/* A `/` at q opens a regular expression: after `=~`, `!~`, `(`, `,`, `split`
 * or at the start, not after a value (a division). */
static bool regexAt(const char *a, const char *q) {
    if (*q != '/') return false;
    const char *p = q;
    while (p > a && (p[-1] == ' ' || p[-1] == '\t')) p--;
    if (p == a) return true;
    char c = p[-1];
    if (c == '~' || c == '(' || c == ',' || c == '!' || c == '{') return true;
    return p - a >= 5 && strncmp(p - 5, "split", 5) == 0 && (p - 5 == a || !wordCh(p[-6]));
}

/* The closing mark of the literal that opens at q, or NULL when none does. */
static const char *litEnd(const char *a, const char *q, const char *b) {
    if (*q == '"' || *q == '\'') return skipQuote(q, b);
    if (*q == '/' && regexAt(a, q)) return skipQuote(q, b);
    return NULL;
}

static const char *matchClose(const char *a, const char *open, const char *b) {
    char o = *open, c = o == '(' ? ')' : o == '[' ? ']' : '}';
    int d = 0;
    for (const char *q = open; q < b; q++) {
        const char *le = litEnd(a, q, b);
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
    const char *x0 = a, *y0 = b;
    trim(&x0, &y0);
    if (x0 >= y0) return 0;
    const char *s = a;
    for (const char *q = a; q <= b; q++) {
        if (q < b) {
            const char *le = litEnd(a, q, b);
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

/* The top-level word `w` in [a, b), outside literals and brackets, or NULL. */
static const char *topWord(const char *a, const char *b, const char *w) {
    int d = 0;
    size_t wl = strlen(w);
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(a, q, b);
        if (le) {
            q = le;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') d--;
        else if (d == 0 && (size_t)(b - q) >= wl && strncmp(q, w, wl) == 0 && (q == a || !wordCh(q[-1])) &&
                 (q + wl == b || !wordCh(q[wl])) && (q == a || q[-1] != '$'))
            return q;
    }
    return NULL;
}

/* The code of [a, b) before a `#` comment (`$#xs` is not one). */
static const char *codeEnd(const char *a, const char *b) {
    for (const char *q = a; q < b; q++) {
        const char *le = litEnd(a, q, b);
        if (le) {
            q = le;
            continue;
        }
        if (*q == '#' && (q == a || q[-1] != '$')) return q;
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
/* the program the note on the other lines was given for, and the last line
 * hinted: the note once per program, a line's hint once */
static PSCAL_THREAD_LOCAL unsigned long g_noteSum, g_lastSum;
static PSCAL_THREAD_LOCAL int g_lastLine;
static PSCAL_THREAD_LOCAL char g_plHint[3000];
/* the line being told: a name a regex tested as a number on a line before
 * it is read as its number, `scoreNum` */
static PSCAL_THREAD_LOCAL int g_line;
static PSCAL_THREAD_LOCAL char g_join[4000];

/* ---- telling Perl from the rest ---- */

static bool isPragma(const char *a, const char *b) {
    return startsWord(a, b, "use") && !startsWith(a, b, "use \"") &&
           (startsWith(a, b, "use strict") || startsWith(a, b, "use warnings") || startsWith(a, b, "use utf8") ||
            startsWith(a, b, "use feature") || startsWith(a, b, "use List::") || startsWith(a, b, "use POSIX") ||
            startsWith(a, b, "use Data::") || startsWith(a, b, "use Scalar::") || startsWith(a, b, "use constant"));
}

/* `my $x`, `my @xs`, `my %h`, `my (...)` */
static bool isMy(const char *a, const char *b) {
    if (!startsWord(a, b, "my") && !startsWord(a, b, "our")) return false;
    const char *c = skipSp(wordEnd(a, b), b);
    return c < b && (*c == '$' || *c == '@' || *c == '%' || *c == '(');
}

static bool looksLikePerl(const char *src) {
    unsigned f = 0;
    int n = lineCount(src);
    for (int l = 1; l <= n; l++) {
        const char *ls = lineAt(src, l), *a, *b;
        if (ls && (strncmp(ls, "#!/usr/bin/perl", 15) == 0 || strncmp(ls, "#!/usr/bin/env perl", 19) == 0))
            f |= 1u << 0;
        if (!lineCode(src, l, &a, &b) || a >= b) continue;
        if (isPragma(a, b)) f |= 1u << 0;
        if (startsWord(a, b, "sub") && endsWith(a, b, "{")) f |= 1u << 1;
        if (isMy(a, b)) f |= 1u << 2;
        if ((startsWord(a, b, "foreach") || startsWord(a, b, "for")) && spanHas(a, b, "my $")) f |= 1u << 3;
        if (startsWord(a, b, "unless") || topWord(a, b, "unless")) f |= 1u << 9;
        for (const char *c = a; c < b; c++) {
            const char *le = litEnd(a, c, b);
            if (le) {
                c = le;
                continue;
            }
            bool ws = c == a || !wordCh(c[-1]);
            if (*c == '$' && c + 1 < b && (isalpha((unsigned char)c[1]) || c[1] == '_')) {
                const char *e = wordEnd(c + 1, b);
                if (e < b && *e == '{') f |= 1u << 4;
            }
            if (ws && (startsWith(c, b, "keys %") || startsWith(c, b, "values %") || startsWith(c, b, "keys(%")))
                f |= 1u << 5;
            if (startsWith(c, b, "<=>") || (ws && startsWith(c, b, "cmp "))) f |= 1u << 6;
            if (startsWith(c, b, "=~")) f |= 1u << 7;
            if (*c == '@' && ws && c + 1 < b && (isalpha((unsigned char)c[1]) || c[1] == '_')) f |= 1u << 8;
            if (ws && (startsWith(c, b, "scalar(") || startsWith(c, b, "scalar @"))) f |= 1u << 11;
            if (ws && (startsWith(c, b, "exists $") || startsWith(c, b, "defined $") || startsWith(c, b, "defined("))) f |= 1u << 13;
            if (startsWith(c, b, "@_")) f |= 1u << 14;
            if (ws && (startsWord(c, b, "eq") || startsWord(c, b, "ne")) && c > a && c[-1] == ' ') f |= 1u << 10;
        }
    }
    /* `<=>` is PHP's too, `=~`, `unless` and `@name` Ruby's, `@name`
     * Kotlin's: one of Perl's own forms besides */
    unsigned own = f & ((1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 11) | (1u << 13) |
                        (1u << 14));
    int bits = 0;
    for (unsigned x = f; x; x &= x - 1) bits++;
    return (f & 1u) || (own && bits >= 2);
}

/* ---- what the program says about its names ---- */

/* The line of `my ... NAME` (sigil `sg`) or 0, with its code. */
static int myLine(char sg, const char *w, size_t wl, const char **ca, const char **cb) {
    int n = lineCount(g_src);
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || a >= b || !isMy(a, b)) continue;
        const char *eq = memchr(a, '=', (size_t)(b - a));
        const char *lim = eq ? eq : b;
        for (const char *c = a; c + 1 + wl <= lim; c++)
            if (*c == sg && strncmp(c + 1, w, wl) == 0 && (c + 1 + wl == b || !wordCh(c[1 + wl]))) {
                if (ca) *ca = a;
                if (cb) *cb = b;
                return l;
            }
    }
    return 0;
}

/* Whether `$w` is tested as a whole number (`=~ /^\d+$/`) or a number with
 * a point, or neither: 'I', 'R' or 0. */
static bool reIs(const char *re, size_t rl, const char *w) { return rl == strlen(w) && strncmp(re, w, rl) == 0; }

static char regexKind(const char *re, size_t rl) {
    if (reIs(re, rl, "^\\d+$") || reIs(re, rl, "^-?\\d+$") || reIs(re, rl, "^[0-9]+$") || reIs(re, rl, "^-?[0-9]+$") ||
        reIs(re, rl, "^\\s*\\d+\\s*$"))
        return 'I';
    if (rl >= 8 && re[0] == '^' && re[rl - 1] == '$' && spanHas(re, re + rl, "\\d") &&
        (spanHas(re, re + rl, "\\.") || spanHas(re, re + rl, "[.]")))
        return 'R';
    return 0;
}

static const char *litType(const char *a, const char *b);

/* The type of `let NAME: T` in the program's lines, as written. */
static bool letType(const char *w, size_t wl, char *out, size_t n) {
    int nl = lineCount(g_src);
    for (int l = 1; l <= nl; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        for (const char *c = a; c + 4 + wl < b; c++) {
            if (strncmp(c, "let ", 4) != 0 || (c > a && wordCh(c[-1]))) continue;
            const char *nm = skipSp(c + 4, b);
            if ((size_t)(b - nm) <= wl || strncmp(nm, w, wl) != 0 || wordCh(nm[wl])) continue;
            const char *q = skipSp(nm + wl, b);
            if (q >= b || *q != ':') continue;
            q = skipSp(q + 1, b);
            const char *e = q;
            int d = 0;
            while (e < b && (d > 0 || (*e != '=' && *e != ';'))) {
                if (*e == '[') d++;
                else if (*e == ']') d--;
                e++;
            }
            while (e > q && e[-1] == ' ') e--;
            if (e == q || (size_t)(e - q) >= n) continue;
            snprintf(out, n, "%.*s", (int)(e - q), q);
            return true;
        }
    }
    return false;
}

/* A value a regex tests as a number on a line before `before`: `$score =~
 * /^\d+$/`, or once mended `let (scoreNum, scoreOk) = try_parse_int(score);`.
 * op is the value as Perl writes it less its `$`: `score`, `f[2]`. The kind,
 * 'I' or 'R', and in num the number's name: `scoreNum`, `f2Num`. */
static char numFor(const char *op, size_t ol, int before, char *num, size_t nn) {
    char base[64];
    size_t u = 0;
    for (size_t i = 0; i < ol && u + 1 < sizeof(base); i++)
        if (wordCh(op[i])) base[u++] = op[i];
    base[u] = '\0';
    int nlines = lineCount(g_src);
    for (int l = 1; l < before && l <= nlines; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        for (const char *c = a; c + ol + 2 < b; c++) {
            if (*c != '$' || strncmp(c + 1, op, ol) != 0 || wordCh(c[1 + ol]) || c[1 + ol] == '[' ||
                c[1 + ol] == '{')
                continue;
            const char *q = skipSp(c + 1 + ol, b);
            if (!startsWith(q, b, "=~")) continue;
            q = skipSp(q + 2, b);
            if (q >= b || *q != '/') continue;
            const char *e = skipQuote(q, b);
            char k = regexKind(q + 1, (size_t)(e - q - 1));
            if (k) {
                snprintf(num, nn, "%sNum", base);
                return k;
            }
        }
        /* `let (scoreNum, scoreOk) = try_parse_int(score);` */
        const char *tp = NULL;
        for (const char *c = a; c + 13 < b && !tp; c++)
            if (strncmp(c, "try_parse_int(", 14) == 0 || strncmp(c, "try_parse_real(", 15) == 0) tp = c;
        if (!tp || !startsWith(a, b, "let (")) continue;
        const char *arg = strchr(tp, '(') + 1, *cl = matchClose(a, arg - 1, b);
        if (!cl || (size_t)(cl - arg) != ol || strncmp(arg, op, ol) != 0) continue;
        const char *n0 = skipSp(a + 5, b), *n1 = wordEnd(n0, b);
        if (n1 == n0) continue;
        snprintf(num, nn, "%.*s", (int)(n1 - n0), n0);
        return tp[10] == 'i' ? 'I' : 'R';
    }
    return 0;
}

/* `my ($a, $b, $c) = @f;`: the list `f` and the place of `w` in it. */
static bool destructured(const char *w, size_t wl, const char **la, size_t *ll, int *at) {
    int nl = lineCount(g_src);
    for (int l = 1; l <= nl; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || a >= b || !isMy(a, b)) continue;
        const char *op = skipSp(wordEnd(a, b), b);
        if (op >= b || *op != '(') continue;
        const char *cl = matchClose(a, op, b);
        if (!cl) continue;
        const char *eq = skipSp(cl + 1, b);
        if (eq >= b || *eq != '=') continue;
        const char *r = skipSp(eq + 1, b);
        if (r >= b || *r != '@') continue;
        const char *re = wordEnd(r + 1, b);
        const char *pa[8], *pb[8];
        int n = splitAt(op + 1, cl, ',', pa, pb, 8);
        for (int i = 0; i < n; i++)
            if ((size_t)(pb[i] - pa[i]) == wl + 1 && *pa[i] == '$' && strncmp(pa[i] + 1, w, wl) == 0) {
                *la = r + 1;
                *ll = (size_t)(re - r - 1);
                *at = i;
                return true;
            }
    }
    return false;
}

/* The type of scalar `$w` as the program says it, or NULL. */
static const char *scalarTypeOf(const char *w, size_t wl) {
    char num[64], t[64];
    int all = lineCount(g_src) + 1;
    char k = numFor(w, wl, all, num, sizeof(num));
    if (k) return k == 'I' ? "Int" : "Real";
    if (letType(w, wl, t, sizeof(t))) {
        if (!strcmp(t, "Int")) return "Int";
        if (!strcmp(t, "Real")) return "Real";
        if (!strcmp(t, "Text")) return "Text";
    }
    const char *la;
    size_t ll;
    int at;
    if (destructured(w, wl, &la, &ll, &at)) {
        char op[96];
        snprintf(op, sizeof(op), "%.*s[%d]", (int)(ll < 60 ? ll : 60), la, at);
        k = numFor(op, strlen(op), all, num, sizeof(num));
        if (k) return k == 'I' ? "Int" : "Real";
    }
    return NULL;
}

/* The item type of list `@w`: from its `let w: T[]`, or its `my` line (a
 * literal list, a `split`, a hash's `keys`), or NULL. */
static const char *listItemType(const char *w, size_t wl) {
    static PSCAL_THREAD_LOCAL char it[64];
    char t[64];
    if (letType(w, wl, t, sizeof(t))) {
        size_t tl = strlen(t);
        if (tl > 2 && strcmp(t + tl - 2, "[]") == 0 && tl - 2 < sizeof(it)) {
            snprintf(it, sizeof(it), "%.*s", (int)(tl - 2), t);
            return it;
        }
    }
    const char *a, *b;
    if (!myLine('@', w, wl, &a, &b)) return NULL;
    if (spanHas(a, b, "split") || spanHas(a, b, "keys")) return "Text";
    const char *op = memchr(a, '(', (size_t)(b - a));
    const char *eq = memchr(a, '=', (size_t)(b - a));
    if (eq && op && op > eq) {
        const char *pa[2], *pb[2];
        const char *cl = matchClose(a, op, b);
        if (cl && splitAt(op + 1, cl, ',', pa, pb, 2) != 0) {
            const char *pa1[40], *pb1[40];
            int n = splitAt(op + 1, cl, ',', pa1, pb1, 40);
            if (n > 0) return litType(pa1[0], pb1[0]);
        }
    }
    return NULL;
}

/* The Aether name of hash `h`: its own, or `hMap` when a scalar `$h` is in
 * the program too: Perl keeps `%subj` and `$subj` apart by their sigils, and
 * Aether has the one name. */
static void hname(const char *h, size_t hl, char *out, size_t n) {
    char mp[80], t[64];
    snprintf(mp, sizeof(mp), "%.*sMap", (int)(hl < 60 ? hl : 60), h);
    bool clash = letType(mp, strlen(mp), t, sizeof(t));
    if (!clash && letType(h, hl, t, sizeof(t)) && strncmp(t, "Map[", 4) != 0) clash = true;
    int nl = lineCount(g_src);
    for (int l = 1; l <= nl && !clash; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        for (const char *c = a; c + hl < b && !clash; c++) {
            const char *le = litEnd(a, c, b);
            if (le && *c != '"') {
                c = le;
                continue;
            }
            if (*c == '$' && strncmp(c + 1, h, hl) == 0 && (c + 1 + hl == b || !wordCh(c[1 + hl])) &&
                (c + 1 + hl == b || (c[1 + hl] != '{' && c[1 + hl] != '[')))
                clash = true;
        }
    }
    snprintf(out, n, "%.*s%s", (int)(hl < 60 ? hl : 60), h, clash ? "Map" : "");
}

/* The type of a literal or a simple value at [a, b): "Int", "Real", "Text",
 * or NULL. */
static const char *litType(const char *a, const char *b) {
    trim(&a, &b);
    if (a >= b) return NULL;
    if (*a == '"' || *a == '\'') return skipQuote(a, b) == b - 1 ? "Text" : NULL;
    const char *c = a;
    if (*c == '-') c++;
    bool digits = false, point = false;
    for (; c < b; c++) {
        if (isdigit((unsigned char)*c)) digits = true;
        else if (*c == '.' && !point) point = true;
        else return NULL;
    }
    return digits ? (point ? "Real" : "Int") : NULL;
}

/* A hash's value type from its uses: `$h{k}++` and `+= 1` make it Int, a
 * division Real, a text Text, a tested number its kind; then its mended
 * `let h: Map[Text, T]`; NULL when the program does not say. */
static const char *hashValueType(const char *h, size_t hl) {
    static PSCAL_THREAD_LOCAL char mt[64];
    int n = lineCount(g_src);
    const char *t = NULL;
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        for (const char *c = a; c + hl + 2 < b; c++) {
            if (*c != '$' || strncmp(c + 1, h, hl) != 0 || c[1 + hl] != '{') continue;
            const char *cl = matchClose(a, c + 1 + hl, b);
            if (!cl) continue;
            const char *q = skipSp(cl + 1, b);
            if (startsWith(q, b, "++")) return "Int";
            const char *v = NULL;
            if (startsWith(q, b, "+=") || startsWith(q, b, "-=")) v = q + 2;
            else if (*q == '=' && q + 1 < b && q[1] != '=' && q[1] != '~') v = q + 1;
            if (!v) continue;
            const char *ve = b;
            if (ve > v && ve[-1] == ';') ve--;
            const char *va = v, *vb = ve;
            trim(&va, &vb);
            const char *lt = litType(va, vb);
            if (lt) return lt;
            for (const char *d = va; d < vb; d++)
                if (*d == '/') return "Real";
            if (*va == '$') {
                const char *we = wordEnd(va + 1, vb);
                if (we == vb) {
                    const char *st = scalarTypeOf(va + 1, (size_t)(we - va - 1));
                    if (st) t = st;
                }
            }
        }
    }
    if (t) return t;
    /* mended already: `let sum: Map[Text, Int] = {};` */
    char nm[80], lt[64];
    hname(h, hl, nm, sizeof(nm));
    if (letType(nm, strlen(nm), lt, sizeof(lt)) && strncmp(lt, "Map[", 4) == 0) {
        const char *cm = strchr(lt, ',');
        size_t ltl = strlen(lt);
        if (cm && lt[ltl - 1] == ']') {
            const char *v0 = cm + 1;
            while (*v0 == ' ') v0++;
            snprintf(mt, sizeof(mt), "%.*s", (int)(lt + ltl - 1 - v0), v0);
            return mt;
        }
    }
    return NULL;
}

/* ---- expressions ---- */

static bool xlExpr(PlBuf *o, const char *a, const char *b);

/* `split /\s+/, $s` or `split(",", $s)`: the separator as an Aether text. */
static bool splitSep(const char *a, const char *b, char *sep, size_t n) {
    trim(&a, &b);
    if (a >= b) return false;
    const char *e = b - 1;
    if (*a == '/' && *e == '/') {
        a++;
    } else if ((*a == '"' || *a == '\'') && *e == *a) {
        a++;
    } else
        return false;
    size_t l = (size_t)(e - a);
    const char *s = NULL;
    if ((l == 3 && strncmp(a, "\\s+", 3) == 0) || (l == 2 && strncmp(a, "\\s", 2) == 0) || (l == 1 && *a == ' ') ||
        (l == 2 && strncmp(a, " +", 2) == 0))
        s = " ";
    else if (l == 2 && strncmp(a, "\\t", 2) == 0)
        s = "\\t";
    else if (l == 2 && a[0] == '\\' && strchr("|.+*?", a[1]))
        snprintf(sep, n, "%c", a[1]);
    else if (l >= 1 && l < 8) {
        for (size_t i = 0; i < l; i++)
            if (strchr("\\^$.|?*+()[]{}", a[i])) return false;
        snprintf(sep, n, "%.*s", (int)l, a);
    } else
        return false;
    if (s) snprintf(sep, n, "%s", s);
    return true;
}

/* `$name{key}` at c (its `{` at k): `name[key]`. */
static bool xlIndex(PlBuf *o, const char *a, const char *k, const char *cl, const char *b) {
    (void)a;
    (void)b;
    const char *ka = k + 1, *kb = cl;
    trim(&ka, &kb);
    if (ka >= kb) return false;
    bput(o, "[");
    /* a bare word key is a text */
    if (wordEnd(ka, kb) == kb && (isalpha((unsigned char)*ka) || *ka == '_'))
        bfmt(o, "\"%.*s\"", (int)(kb - ka), ka);
    else if (!xlExpr(o, ka, kb))
        return false;
    bput(o, "]");
    return o->ok;
}

/* `@xs` read as a number: next to a comparison or arithmetic. */
static bool countContext(const char *a, const char *at, const char *after, const char *b) {
    const char *q = skipSp(after, b);
    if (q < b && strchr("=!<>+-*/", *q) && !(q + 1 < b && q[0] == '=' && q[1] == '>')) {
        if (*q == '=' && !(q + 1 < b && q[1] == '=')) return false;
        return true;
    }
    const char *p = at;
    while (p > a && (p[-1] == ' ' || p[-1] == '\t')) p--;
    if (p > a && strchr("<>+-*/", p[-1])) return true;
    if (p - a >= 2 && (strncmp(p - 2, "==", 2) == 0 || strncmp(p - 2, "!=", 2) == 0)) return true;
    return false;
}

static const struct {
    const char *perl, *aether;
} kWordOps[] = {
    { "eq", "==" }, { "ne", "!=" }, { "lt", "<" }, { "gt", ">" }, { "le", "<=" }, { "ge", ">=" },
    { "and", "&&" }, { "or", "||" }, { "not", "!" },
};

static const struct {
    const char *perl, *aether;
} kFuncs[] = {
    { "lc", "lower" }, { "uc", "upper" }, { "length", "length" }, { "int", "int" }, { "abs", "abs" },
    { "sqrt", "sqrt" }, { "ucfirst", NULL }, { "lcfirst", NULL }, { "substr", NULL }, { "index", NULL },
    { "sprintf", NULL }, { "join", NULL }, { "split", NULL }, { "sort", NULL }, { "reverse", NULL },
    { "map", NULL }, { "grep", NULL }, { "push", NULL }, { "pop", NULL }, { "shift", NULL }, { "unshift", NULL },
    { "splice", NULL }, { "wantarray", NULL }, { "ref", NULL }, { "bless", NULL }, { "die", NULL },
    { "local", NULL }, { "qw", NULL }, { "defined", NULL }, { "chomp", NULL }, { "chop", NULL },
    { "print", NULL }, { "printf", NULL }, { "say", NULL }, { "open", NULL }, { "close", NULL },
    { "each", NULL }, { "delete", NULL }, { "undef", NULL }, { "sub", NULL }, { "my", NULL }, { "our", NULL },
};

/* The arguments of a call written `f(x, y)` or `f x, y` at [c, b). */
static bool callArgs(const char *a, const char *c, const char *b, const char **aa, const char **ab, const char **next) {
    c = skipSp(c, b);
    if (c < b && *c == '(') {
        const char *cl = matchClose(a, c, b);
        if (!cl) return false;
        *aa = c + 1;
        *ab = cl;
        *next = cl + 1;
        return true;
    }
    *aa = c;
    *ab = b;
    *next = b;
    return true;
}

/* `sprintf("%.2f", $x)`: `format_float(x, 2)`; `"%d"` and `"%s"`: the value. */
static bool xlSprintf(PlBuf *o, const char *aa, const char *ab) {
    const char *pa[6], *pb[6];
    int np = splitAt(aa, ab, ',', pa, pb, 6);
    if (np != 2 || *pa[0] != '"' || skipQuote(pa[0], pb[0]) != pb[0] - 1) return false;
    const char *f = pa[0] + 1, *fe = pb[0] - 1;
    if (fe - f >= 4 && f[0] == '%' && f[1] == '.' && isdigit((unsigned char)f[2]) && f[3] == 'f' && fe - f == 4) {
        bput(o, "format_float(");
        if (!xlExpr(o, pa[1], pb[1])) return false;
        bfmt(o, ", %c)", f[2]);
        return o->ok;
    }
    if (fe - f == 2 && f[0] == '%' && (f[1] == 'd' || f[1] == 's')) {
        bput(o, f[1] == 'd' ? "int_to_text(" : "");
        if (!xlExpr(o, pa[1], pb[1])) return false;
        if (f[1] == 'd') bput(o, ")");
        return o->ok;
    }
    return false;
}

/* `keys %h` / `keys(%h)` / `values %h` at [c, b): the hash's name. */
static bool hashArg(const char *c, const char *b, const char **ha, const char **he, const char **next) {
    c = skipSp(c, b);
    bool paren = c < b && *c == '(';
    if (paren) c = skipSp(c + 1, b);
    if (c >= b || *c != '%') return false;
    const char *e = wordEnd(c + 1, b);
    if (e == c + 1) return false;
    *ha = c + 1;
    *he = e;
    if (paren) {
        e = skipSp(e, b);
        if (e >= b || *e != ')') return false;
        e++;
    }
    *next = e;
    return true;
}

static bool xlExpr(PlBuf *o, const char *a, const char *b) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    for (const char *c = a; c < b && o->ok;) {
        char ch = *c;
        if (ch == '"') {
            const char *e = skipQuote(c, b);
            for (const char *d = c + 1; d < e; d++) {
                if (*d == '\\') {
                    d++;
                    continue;
                }
                if (*d == '$' || *d == '@') return false;
            }
            bputn(o, c, (size_t)(e - c + 1));
            c = e + 1;
            continue;
        }
        if (ch == '\'') {
            const char *e = skipQuote(c, b);
            bput(o, "\"");
            for (const char *d = c + 1; d < e; d++) {
                if (*d == '\\' && d + 1 < e && (d[1] == '\'' || d[1] == '\\')) {
                    d++;
                    bputn(o, d, 1);
                } else if (*d == '"')
                    bput(o, "\\\"");
                else if (*d == '\\')
                    bput(o, "\\\\");
                else
                    bputn(o, d, 1);
            }
            bput(o, "\"");
            c = e + 1;
            continue;
        }
        if (ch == '$' && c + 1 < b && c[1] == '#') {
            const char *e = wordEnd(c + 2, b);
            if (e == c + 2) return false;
            bfmt(o, "(length(%.*s) - 1)", (int)(e - c - 2), c + 2);
            c = e;
            continue;
        }
        if (ch == '$' && c + 1 < b && c[1] == '{') return false;
        if (ch == '$') {
            const char *e = wordEnd(c + 1, b);
            if (e == c + 1 || spanIs(c + 1, e, "_")) return false;
            /* a value a regex tested as a number before this line: its
             * number, `scoreNum`, `f2Num` */
            const char *ve = e;
            if (e < b && *e == '[') {
                const char *cl = matchClose(a, e, b);
                const char *d = e + 1;
                while (cl && d < cl && isdigit((unsigned char)*d)) d++;
                if (cl && d == cl && d > e + 1) ve = cl + 1;
            }
            char num[64];
            if ((ve == e ? (e >= b || *e != '{') : true) &&
                numFor(c + 1, (size_t)(ve - c - 1), g_line, num, sizeof(num))) {
                bput(o, num);
                c = ve;
                continue;
            }
            if (e < b && *e == '{') {
                char hn[80];
                hname(c + 1, (size_t)(e - c - 1), hn, sizeof(hn));
                bput(o, hn);
            } else
                bputn(o, c + 1, (size_t)(e - c - 1));
            if (e < b && (*e == '{' || *e == '[')) {
                const char *cl = matchClose(a, e, b);
                if (!cl) return false;
                if (*e == '[') {
                    const char *ia = skipSp(e + 1, cl);
                    if (ia < cl && *ia == '-' && cl - ia == 2 && ia[1] == '1') {
                        bfmt(o, "[length(%.*s) - 1]", (int)(e - c - 1), c + 1);
                    } else {
                        bput(o, "[");
                        if (!xlExpr(o, e + 1, cl)) return false;
                        bput(o, "]");
                    }
                } else if (!xlIndex(o, a, e, cl, b))
                    return false;
                c = cl + 1;
                continue;
            }
            if (e < b && e + 1 < b && e[0] == '-' && e[1] == '>') return false;
            c = e;
            continue;
        }
        if (ch == '@') {
            const char *e = wordEnd(c + 1, b);
            if (e == c + 1 || spanIs(c + 1, e, "_")) return false;
            if (countContext(a, c, e, b))
                bfmt(o, "length(%.*s)", (int)(e - c - 1), c + 1);
            else
                bputn(o, c + 1, (size_t)(e - c - 1));
            c = e;
            continue;
        }
        if (ch == '%' && c + 1 < b && (isalpha((unsigned char)c[1]) || c[1] == '_')) {
            const char *p = c;
            while (p > a && p[-1] == ' ') p--;
            if (p == a || strchr("(,=", p[-1])) {
                const char *e = wordEnd(c + 1, b);
                char hn[80];
                hname(c + 1, (size_t)(e - c - 1), hn, sizeof(hn));
                bput(o, hn);
                c = e;
                continue;
            }
        }
        if (ch == '\\' || (ch == '-' && c + 1 < b && c[1] == '>') || (ch == '=' && c + 1 < b && c[1] == '~') ||
            (ch == '!' && c + 1 < b && c[1] == '~') || (ch == '<' && c + 2 < b && c[1] == '=' && c[2] == '>') ||
            (ch == '*' && c + 1 < b && c[1] == '*') || ch == '?' || (ch == '.' && c + 1 < b && c[1] == '.'))
            return false;
        if (ch == '.' && c > a && c[-1] == ' ' && c + 1 < b && c[1] == ' ') {
            bput(o, "+");
            c++;
            continue;
        }
        if (isalpha((unsigned char)ch) || ch == '_') {
            const char *e = wordEnd(c, b);
            if (c > a && (wordCh(c[-1]) || c[-1] == '.')) {
                bputn(o, c, (size_t)(e - c));
                c = e;
                continue;
            }
            bool done = false;
            for (size_t i = 0; i < sizeof(kWordOps) / sizeof(kWordOps[0]) && !done; i++)
                if (spanIs(c, e, kWordOps[i].perl)) {
                    bput(o, kWordOps[i].aether);
                    c = e;
                    done = true;
                }
            if (done) continue;
            if (spanIs(c, e, "scalar")) {
                const char *aa, *ab, *nx;
                if (!callArgs(a, e, b, &aa, &ab, &nx)) return false;
                const char *x = aa, *y = ab;
                trim(&x, &y);
                const char *ha, *he, *hn;
                if (startsWith(x, y, "keys") && hashArg(x + 4, y, &ha, &he, &hn) && hn == y) {
                    char hn[80];
                    hname(ha, (size_t)(he - ha), hn, sizeof(hn));
                    bfmt(o, "length(%s)", hn);
                } else if (x < y && *x == '@' && wordEnd(x + 1, y) == y) {
                    bfmt(o, "length(%.*s)", (int)(y - x - 1), x + 1);
                } else
                    return false;
                c = nx;
                continue;
            }
            if (spanIs(c, e, "keys") || spanIs(c, e, "values")) {
                const char *ha, *he, *nx;
                if (!hashArg(e, b, &ha, &he, &nx)) return false;
                char hn[80];
                hname(ha, (size_t)(he - ha), hn, sizeof(hn));
                bfmt(o, "%.*s(%s)", (int)(e - c), c, hn);
                c = nx;
                continue;
            }
            if (spanIs(c, e, "defined")) {
                /* `defined $best` after `my ($best) = sort ...;`: its "" */
                const char *q = skipSp(e, b);
                bool paren = q < b && *q == '(';
                if (paren) q = skipSp(q + 1, b);
                if (q >= b || *q != '$') return false;
                const char *ve = wordEnd(q + 1, b);
                const char *ia = NULL, *ib = NULL;
                char lt[64];
                if (ve == q + 1) return false;
                bool sortFirst = myLine('$', q + 1, (size_t)(ve - q - 1), &ia, &ib) && spanHas(ia, ib, "sort");
                /* mended already: `let best: Text = "";` */
                if (!sortFirst && !(letType(q + 1, (size_t)(ve - q - 1), lt, sizeof(lt)) && !strcmp(lt, "Text")))
                    return false;
                bfmt(o, "%.*s != \"\"", (int)(ve - q - 1), q + 1);
                c = ve;
                if (paren) {
                    c = skipSp(c, b);
                    if (c >= b || *c != ')') return false;
                    c++;
                }
                continue;
            }
            if (spanIs(c, e, "exists")) {
                const char *q = skipSp(e, b);
                bool paren = q < b && *q == '(';
                if (paren) q = skipSp(q + 1, b);
                if (q >= b || *q != '$') return false;
                const char *he = wordEnd(q + 1, b);
                if (he >= b || *he != '{') return false;
                const char *cl = matchClose(a, he, b);
                if (!cl) return false;
                char hn[80];
                hname(q + 1, (size_t)(he - q - 1), hn, sizeof(hn));
                bfmt(o, "has(%s, ", hn);
                const char *ka = he + 1, *kb = cl;
                trim(&ka, &kb);
                if (wordEnd(ka, kb) == kb && (isalpha((unsigned char)*ka) || *ka == '_'))
                    bfmt(o, "\"%.*s\"", (int)(kb - ka), ka);
                else if (!xlExpr(o, ka, kb))
                    return false;
                bput(o, ")");
                c = cl + 1;
                if (paren) {
                    c = skipSp(c, b);
                    if (c >= b || *c != ')') return false;
                    c++;
                }
                continue;
            }
            if (spanIs(c, e, "join")) {
                const char *aa, *ab, *nx;
                if (!callArgs(a, e, b, &aa, &ab, &nx)) return false;
                const char *pa[3], *pb[3];
                if (splitAt(aa, ab, ',', pa, pb, 3) != 2) return false;
                bput(o, "join(");
                if (!xlExpr(o, pa[1], pb[1])) return false;
                bput(o, ", ");
                if (!xlExpr(o, pa[0], pb[0])) return false;
                bput(o, ")");
                c = nx;
                continue;
            }
            if (spanIs(c, e, "split")) {
                const char *aa, *ab, *nx;
                if (!callArgs(a, e, b, &aa, &ab, &nx)) return false;
                const char *pa[3], *pb[3];
                char sep[16];
                if (splitAt(aa, ab, ',', pa, pb, 3) != 2 || !splitSep(pa[0], pb[0], sep, sizeof(sep))) return false;
                bput(o, "split(");
                if (!xlExpr(o, pa[1], pb[1])) return false;
                bfmt(o, ", \"%s\")", sep);
                c = nx;
                continue;
            }
            if (spanIs(c, e, "sprintf")) {
                const char *aa, *ab, *nx;
                if (!callArgs(a, e, b, &aa, &ab, &nx) || !xlSprintf(o, aa, ab)) return false;
                c = nx;
                continue;
            }
            for (size_t i = 0; i < sizeof(kFuncs) / sizeof(kFuncs[0]) && !done; i++)
                if (spanIs(c, e, kFuncs[i].perl)) {
                    if (!kFuncs[i].aether) return false;
                    const char *q = skipSp(e, b);
                    bput(o, kFuncs[i].aether);
                    if (q >= b || *q != '(') {
                        /* `lc $x`: the call's parentheses */
                        const char *x = q;
                        if (x >= b || (*x != '$' && *x != '@')) return false;
                        const char *xe = wordEnd(x + 1, b);
                        bput(o, "(");
                        if (!xlExpr(o, x, xe)) return false;
                        bput(o, ")");
                        c = xe;
                    } else
                        c = e;
                    done = true;
                }
            if (done) continue;
            bputn(o, c, (size_t)(e - c));
            c = e;
            continue;
        }
        bputn(o, c, 1);
        c++;
    }
    return o->ok;
}

/* ---- conditions with a regex test ---- */

/* A piece of a condition: a space kept on each side it had one. */
static bool xlSeg(PlBuf *o, const char *a, const char *b) {
    const char *x = a, *y = b;
    trim(&x, &y);
    if (x >= y) {
        if (a < b && o->u) bput(o, " ");
        return o->ok;
    }
    if (x > a && o->u) bput(o, " ");
    if (!xlExpr(o, x, y)) return false;
    if (y < b) bput(o, " ");
    return o->ok;
}

typedef struct {
    char pre[400]; /* the lines a test needs before it, `let (n, ok) = ...;` */
    char note[200];
} PlPre;

/* A condition at [a, b), its `$v =~ /^\d+$/` tests as `vOk` with the parse
 * on the line before, and `$v` as a number in it as `vNum`. */
static bool xlCond(PlBuf *o, const char *a, const char *b, PlPre *pre) {
    char cond[700];
    PlBuf cb;
    binit(&cb, cond, sizeof(cond));
    pre->pre[0] = pre->note[0] = '\0';
    /* the names a regex tests, to read them as numbers after it */
    char tested[2][48], testedAs[2][64];
    int nt = 0;
    const char *seg = a;
    for (const char *c = a; c < b; c++) {
        const char *le = litEnd(a, c, b);
        if (le && *c != '/') {
            c = le;
            continue;
        }
        bool neg = c + 1 < b && c[0] == '!' && c[1] == '~';
        if (!(c + 1 < b && ((c[0] == '=' && c[1] == '~') || neg))) continue;
        /* the operand before: `$v`, `$f[2]` */
        const char *ve = c;
        while (ve > seg && ve[-1] == ' ') ve--;
        const char *vs = ve;
        if (vs > seg && vs[-1] == ']') {
            int d = 0;
            do {
                vs--;
                if (*vs == ']') d++;
                else if (*vs == '[') d--;
            } while (vs > seg && d > 0);
        }
        while (vs > seg && wordCh(vs[-1])) vs--;
        if (vs <= seg || vs[-1] != '$') return false;
        vs--;
        const char *r = skipSp(c + 2, b);
        if (r >= b || *r != '/') return false;
        const char *re = skipQuote(r, b);
        if (re >= b) return false;
        const char *nx = re + 1;
        while (nx < b && isalpha((unsigned char)*nx)) nx++; /* flags */
        size_t rl = (size_t)(re - r - 1);
        const char *rx = r + 1;
        /* the condition so far, its spaces kept */
        if (!xlSeg(&cb, seg, vs)) return false;
        char k = regexKind(rx, rl);
        char vname[64];
        PlBuf vb;
        binit(&vb, vname, sizeof(vname));
        if (!xlExpr(&vb, vs, ve)) return false;
        /* the names it adds: `$score` gives `scoreNum`, `$f[2]` `f2Num` */
        char base[48];
        size_t bu = 0;
        for (const char *q = vs + 1; q < ve && bu + 1 < sizeof(base); q++)
            if (wordCh(*q)) base[bu++] = *q;
        base[bu] = '\0';
        if (k) {
            if (nt >= 2) return false;
            size_t pl = strlen(pre->pre);
            snprintf(pre->pre + pl, sizeof(pre->pre) - pl, "%slet (%sNum, %sOk) = %s(%s);", pl ? " " : "", base,
                     base, k == 'I' ? "try_parse_int" : "try_parse_real", vname);
            bfmt(&cb, "%s%sOk", neg ? "!" : "", base);
            snprintf(testedAs[nt], sizeof(testedAs[0]), "%.*s", (int)(ve - vs < 60 ? ve - vs : 60), vs);
            snprintf(tested[nt++], sizeof(tested[0]), "%s", base);
        } else if (rl == 4 && strncmp(rx, "^\\s*$", 5) == 0) {
            bfmt(&cb, "trim(%s) %s \"\"", vname, neg ? "!=" : "==");
        } else if (rl == 2 && strncmp(rx, "\\S", 2) == 0) {
            bfmt(&cb, "trim(%s) %s \"\"", vname, neg ? "==" : "!=");
        } else {
            bool plain = rl > 0;
            const char *ra = rx, *rb2 = rx + rl;
            bool head = ra < rb2 && *ra == '^';
            if (head) ra++;
            bool tail = rb2 > ra && rb2[-1] == '$';
            if (tail) rb2--;
            for (const char *q = ra; q < rb2; q++)
                if (strchr("\\^$.|?*+()[]{}", *q)) plain = false;
            if (!plain || ra >= rb2) return false;
            const char *fn = head && tail ? NULL : head ? "starts_with" : tail ? "ends_with" : "contains";
            if (fn)
                bfmt(&cb, "%s%s(%s, \"%.*s\")", neg ? "!" : "", fn, vname, (int)(rb2 - ra), ra);
            else
                bfmt(&cb, "%s %s \"%.*s\"", vname, neg ? "!=" : "==", (int)(rb2 - ra), ra);
        }
        seg = nx;
        c = nx - 1;
    }
    if (!xlSeg(&cb, seg, b)) return false;
    if (!cb.ok) return false;
    /* a tested name read as a number after its test: `vNum` */
    for (int t = 0; t < nt; t++) {
        char from[52], to[56];
        snprintf(from, sizeof(from), "%s", tested[t]);
        snprintf(to, sizeof(to), "%sNum", tested[t]);
        size_t fl = strlen(from);
        char out[760];
        size_t u = 0;
        bool seenOk = false;
        for (const char *c = cond; *c && u + 64 < sizeof(out);) {
            if (*c == '"') {
                const char *e = c + 1;
                while (*e && *e != '"') e += (*e == '\\' && e[1]) ? 2 : 1;
                if (*e) e++;
                memcpy(out + u, c, (size_t)(e - c));
                u += (size_t)(e - c);
                c = e;
                continue;
            }
            if (strncmp(c, from, fl) == 0 && (c == cond || !wordCh(c[-1])) && !wordCh(c[fl]) && c[fl] != '(' &&
                c[fl] != '[') {
                if (seenOk) {
                    memcpy(out + u, to, strlen(to));
                    u += strlen(to);
                } else {
                    memcpy(out + u, from, fl);
                    u += fl;
                }
                c += fl;
                continue;
            }
            if (strncmp(c, from, fl) == 0 && strncmp(c + fl, "Ok", 2) == 0 && (c == cond || !wordCh(c[-1])))
                seenOk = true;
            out[u++] = *c++;
        }
        out[u] = '\0';
        snprintf(cond, sizeof(cond), "%s", out);
        size_t nl = strlen(pre->note);
        snprintf(pre->note + nl, sizeof(pre->note) - nl, "%s`%s` as a number after it is `%sNum`", nl ? "; " : "",
                 testedAs[t], tested[t]);
    }
    bput(o, cond);
    return o->ok;
}

/* ---- prints ---- */

/* The parts of a "..." text with `$x` in it, as print arguments in o; *nl
 * says the text ended with `\n` (left out of the parts). */
static bool xlInterp(PlBuf *o, const char *q, const char *e, bool last, bool *nl, int *nparts) {
    const char *s = q + 1;
    const char *end = e;
    if (last && end - s >= 2 && end[-2] == '\\' && end[-1] == 'n') {
        end -= 2;
        *nl = true;
    }
    const char *lit = s;
    for (const char *c = s; c <= end; c++) {
        bool var = c < end && (*c == '$' || *c == '@') && c + 1 < end &&
                   (isalpha((unsigned char)c[1]) || c[1] == '_' || c[1] == '{');
        if (c < end && *c == '\\') {
            c++;
            continue;
        }
        if (c < end && !var) continue;
        if (c > lit) {
            if (*nparts) bput(o, ", ");
            bfmt(o, "\"%.*s\"", (int)(c - lit), lit);
            (*nparts)++;
        }
        if (c == end) break;
        const char *v0 = c, *v1;
        bool arr = *c == '@';
        if (c[1] == '{') {
            const char *cl = memchr(c + 2, '}', (size_t)(end - c - 2));
            if (!cl) return false;
            v1 = cl + 1;
            if (*nparts) bput(o, ", ");
            bfmt(o, "%.*s", (int)(cl - c - 2), c + 2);
            (*nparts)++;
            c = v1 - 1;
            lit = v1;
            continue;
        }
        v1 = wordEnd(c + 1, end);
        if (v1 < end && (*v1 == '{' || *v1 == '[')) {
            const char *cl = matchClose(s, v1, end);
            if (!cl) return false;
            v1 = cl + 1;
        }
        if (*nparts) bput(o, ", ");
        if (arr) {
            bfmt(o, "join(%.*s, \" \")", (int)(v1 - v0 - 1), v0 + 1);
        } else if (!xlExpr(o, v0, v1))
            return false;
        (*nparts)++;
        c = v1 - 1;
        lit = v1;
    }
    return o->ok;
}

/* `printf("%s: %.1f\n", $n, $avg{$n})` as println's arguments in o. */
static bool xlPrintfArgs(PlBuf *o, const char **pa, const char **pb, int np, bool *nl) {
    if (np < 1 || *pa[0] != '"' || skipQuote(pa[0], pb[0]) != pb[0] - 1) return false;
    const char *f = pa[0] + 1, *fe = pb[0] - 1;
    if (fe - f >= 2 && fe[-2] == '\\' && fe[-1] == 'n') {
        fe -= 2;
        *nl = true;
    }
    int ai = 1, parts = 0;
    const char *lit = f;
    for (const char *c = f; c <= fe; c++) {
        if (c < fe && *c == '\\') {
            c++;
            continue;
        }
        if (c < fe && *c != '%') continue;
        if (c < fe && c + 1 < fe && c[1] == '%') return false;
        if (c > lit) {
            if (parts++) bput(o, ", ");
            bfmt(o, "\"%.*s\"", (int)(c - lit), lit);
        }
        if (c == fe) break;
        const char *d = c + 1;
        int prec = -1;
        if (*d == '.' && d + 1 < fe && isdigit((unsigned char)d[1])) {
            prec = d[1] - '0';
            d += 2;
        }
        if (d >= fe || !strchr("sdif", *d) || (prec >= 0 && *d != 'f') || ai >= np) return false;
        if (parts++) bput(o, ", ");
        if (*d == 'f') {
            bput(o, "format_float(");
            if (!xlExpr(o, pa[ai], pb[ai])) return false;
            bfmt(o, ", %d)", prec >= 0 ? prec : 6);
        } else if (!xlExpr(o, pa[ai], pb[ai]))
            return false;
        ai++;
        c = d;
        lit = d + 1;
    }
    return ai == np && o->ok;
}

/* `print "..."`, `print(...)`, `printf(...)`, `say ...` at [a, b) (no `;`):
 * the Aether statement in o. */
static bool xlPrint(PlBuf *o, const char *a, const char *b) {
    const char *w = wordEnd(a, b);
    bool isPrintf = spanIs(a, w, "printf"), say = spanIs(a, w, "say");
    const char *aa, *ab, *nx;
    if (!callArgs(a, w, b, &aa, &ab, &nx) || skipSp(nx, b) != b) return false;
    const char *x = skipSp(aa, ab);
    if (x < ab && (startsWith(x, ab, "STDERR") || startsWith(x, ab, "STDOUT") || *x == '{' ||
                   (*x == '$' && strchr(x, ' ') && strchr(x, ' ') < ab && strchr(x, ',') == NULL)))
        return false;
    const char *pa[12], *pb[12];
    int np = splitAt(aa, ab, ',', pa, pb, 12);
    if (np < 1) return false;
    char args[900];
    PlBuf ab2;
    binit(&ab2, args, sizeof(args));
    bool nl = say;
    if (isPrintf) {
        if (!xlPrintfArgs(&ab2, pa, pb, np, &nl)) return false;
    } else {
        int parts = 0;
        for (int i = 0; i < np; i++) {
            const char *s = pa[i], *e = pb[i];
            if (*s == '"' && skipQuote(s, e) == e - 1) {
                if (!xlInterp(&ab2, s, e - 1, i == np - 1, &nl, &parts)) return false;
            } else {
                if (parts++) bput(&ab2, ", ");
                if (!xlExpr(&ab2, s, e)) return false;
            }
        }
        if (!parts) bput(&ab2, "\"\"");
    }
    if (!ab2.ok) return false;
    bfmt(o, "fx { %s(%s); }", nl ? "println" : "print", args);
    return o->ok;
}

/* ---- sorts ---- */

/* `sort { $h{$b} <=> $h{$a} || $a cmp $b } keys %h`: the hash, the sort's
 * order by value (1 down, -1 up, 0 none) and by key. */
typedef struct {
    const char *h, *he;
    int byValue, byKey; /* 1: down, -1: up, 0: not sorted by it */
    bool keyFirst;      /* by key before value */
    bool plain;         /* `sort keys %h`, `sort @xs`, `sort { $a <=> $b } @xs` */
    const char *xs, *xe; /* the list of a plain sort */
} PlSort;

static bool parseCmp(const char *a, const char *b, const char *h, size_t hl, int *field, int *dir) {
    trim(&a, &b);
    const char *op = NULL;
    for (const char *c = a; c + 2 < b; c++)
        if (strncmp(c, "<=>", 3) == 0 || (strncmp(c, "cmp", 3) == 0 && c > a && c[-1] == ' ')) {
            op = c;
            break;
        }
    if (!op) return false;
    const char *l0 = a, *l1 = op, *r0 = op + 3, *r1 = b;
    trim(&l0, &l1);
    trim(&r0, &r1);
    /* `$a` / `$b`, or `$h{$a}` / `$h{$b}` */
    char la = 0, ra = 0;
    int lf = -1, rf = -1;
    const char *sides[2][2] = { { l0, l1 }, { r0, r1 } };
    for (int s = 0; s < 2; s++) {
        const char *x = sides[s][0], *y = sides[s][1];
        char who = 0;
        int f = -1;
        if (y - x == 2 && x[0] == '$' && (x[1] == 'a' || x[1] == 'b')) {
            who = x[1];
            f = 0;
        } else if (h && x[0] == '$' && (size_t)(y - x) == hl + 5 && strncmp(x + 1, h, hl) == 0 && x[1 + hl] == '{' &&
                   x[2 + hl] == '$' && (x[3 + hl] == 'a' || x[3 + hl] == 'b') && x[4 + hl] == '}') {
            who = x[3 + hl];
            f = 1;
        } else
            return false;
        if (s == 0) {
            la = who;
            lf = f;
        } else {
            ra = who;
            rf = f;
        }
    }
    if (lf != rf || la == ra) return false;
    *field = lf;
    *dir = la == 'a' ? -1 : 1;
    return true;
}

static bool parseSort(const char *a, const char *b, PlSort *so) {
    memset(so, 0, sizeof(*so));
    trim(&a, &b);
    if (!startsWord(a, b, "sort")) return false;
    const char *c = skipSp(a + 4, b);
    const char *ba = NULL, *bb = NULL;
    if (c < b && *c == '{') {
        const char *cl = matchClose(a, c, b);
        if (!cl) return false;
        ba = c + 1;
        bb = cl;
        c = skipSp(cl + 1, b);
    }
    const char *ha = NULL, *he = NULL, *nx;
    if (startsWord(c, b, "keys") && hashArg(c + 4, b, &ha, &he, &nx) && skipSp(nx, b) == b) {
        so->h = ha;
        so->he = he;
    } else if (c < b && *c == '@' && wordEnd(c + 1, b) == b) {
        so->xs = c + 1;
        so->xe = b;
    } else
        return false;
    if (!ba) {
        so->plain = true;
        so->byKey = -1;
        return true;
    }
    const char *pa[3], *pb[3];
    int n = 0;
    /* the comparisons, joined by `||` or `or` */
    const char *s = ba;
    for (const char *q = ba; q <= bb && n < 3; q++) {
        bool cut = q == bb || (q + 1 < bb && q[0] == '|' && q[1] == '|') ||
                   (q + 3 < bb && q[0] == ' ' && q[1] == 'o' && q[2] == 'r' && q[3] == ' ');
        if (!cut) continue;
        pa[n] = s;
        pb[n] = q;
        n++;
        if (q == bb) break;
        s = q + (q[0] == '|' ? 2 : 3);
        q = s - 1;
    }
    if (n < 1 || n > 2) return false;
    size_t hl = so->h ? (size_t)(so->he - so->h) : 0;
    for (int i = 0; i < n; i++) {
        int field, dir;
        if (!parseCmp(pa[i], pb[i], so->h, hl, &field, &dir)) return false;
        if (field == 1) {
            if (so->byValue) return false;
            so->byValue = dir;
        } else {
            if (so->byKey) return false;
            so->byKey = dir;
            if (i == 0 && n == 2) so->keyFirst = true;
        }
    }
    if (!so->h) {
        if (so->byValue || n != 1) return false;
        so->plain = true;
    }
    return true;
}

/* The name of a record type the program has not used: `Entry`, or
 * `<Hash>Entry`. */
static void entryName(const char *h, size_t hl, char *out, size_t n) {
    if (!strstr(g_src, "type Entry ") && !strstr(g_src, "type Entry{")) {
        snprintf(out, n, "Entry");
        return;
    }
    char cap[48];
    snprintf(cap, sizeof(cap), "%.*s", (int)(hl < 40 ? hl : 40), h);
    /* `subj_cnt` is `SubjCnt` */
    size_t u = 0;
    bool up = true;
    char nm[48];
    for (const char *c = cap; *c && u + 1 < sizeof(nm); c++) {
        if (*c == '_') {
            up = true;
            continue;
        }
        nm[u++] = up ? (char)toupper((unsigned char)*c) : *c;
        up = false;
    }
    nm[u] = '\0';
    snprintf(out, n, "%sEntry", nm);
}

/* The camel-case form of a Perl name for the names a recipe adds:
 * `subj_cnt` is `subjCnt`. */
static void camel(const char *h, size_t hl, char *out, size_t n) {
    size_t u = 0;
    bool up = false;
    for (size_t i = 0; i < hl && u + 1 < n; i++) {
        if (h[i] == '_') {
            up = u > 0;
            continue;
        }
        out[u++] = up ? (char)toupper((unsigned char)h[i]) : h[i];
        up = false;
    }
    out[u] = '\0';
}

/* The sort expression in o, and the recipe's lines before it in pre. */
static bool xlSort(const PlSort *so, PlBuf *o, char *pre, size_t pn, char *rec, size_t rn) {
    pre[0] = '\0';
    if (rec) rec[0] = '\0';
    if (so->plain) {
        char hn[80];
        if (so->h) hname(so->h, (size_t)(so->he - so->h), hn, sizeof(hn));
        if (so->h)
            bfmt(o, "%s(keys(%s))", so->byKey == 1 ? "sorted_desc" : "sorted", hn);
        else
            bfmt(o, "%s(%.*s)", so->byKey == 1 ? "sorted_desc" : "sorted", (int)(so->xe - so->xs), so->xs);
        return o->ok;
    }
    size_t hl = (size_t)(so->he - so->h);
    const char *vt = hashValueType(so->h, hl);
    if (!vt) vt = "Type";
    char rn2[64], cm[56], hn[80];
    entryName(so->h, hl, rn2, sizeof(rn2));
    camel(so->h, hl, cm, sizeof(cm));
    hname(so->h, hl, hn, sizeof(hn));
    snprintf(pre, pn,
             "declare `type %s { key: Text; value: %s; }` at the top level, then fill `let %sEntries: %s[] = [];` "
             "with `loop k in %s { %sEntries = %sEntries + [new %s { key: k, value: %s[k] }]; }`",
             rn2, vt, cm, rn2, hn, cm, cm, rn2, hn);
    if (rec) snprintf(rec, rn, "%s", rn2);
    const char *vf = so->byValue == 1 ? "sorted_by_desc" : "sorted_by";
    const char *kf = so->byKey == 1 ? "sorted_by_desc" : "sorted_by";
    if (so->byValue && so->byKey && !so->keyFirst)
        bfmt(o, "%s(%s(%sEntries, \"key\"), \"value\")", vf, kf, cm);
    else if (so->byValue && so->byKey)
        bfmt(o, "%s(%s(%sEntries, \"value\"), \"key\")", kf, vf, cm);
    else if (so->byValue)
        bfmt(o, "%s(%sEntries, \"value\")", vf, cm);
    else
        bfmt(o, "%s(%sEntries, \"key\")", kf, cm);
    return o->ok;
}

/* ---- statements ---- */

static bool xlStmts(PlBuf *o, const char *a, const char *b, PlPre *pre);

/* One statement at [a, b), its `;` left out, in o with its `;`. */
static bool xlStmt(PlBuf *o, const char *a, const char *b, PlPre *pre) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (a >= b) return true;
    if (spanIs(a, b, "next")) {
        bput(o, "continue;");
        return o->ok;
    }
    if (spanIs(a, b, "last")) {
        bput(o, "break;");
        return o->ok;
    }
    /* `stmt if c` / `stmt unless c` */
    const char *mi = topWord(a, b, "if"), *mu = topWord(a, b, "unless");
    const char *mod = mi && mi > a ? mi : mu && mu > a ? mu : NULL;
    if (mod) {
        bool un = mod == mu;
        char cnd[760];
        PlBuf cb;
        binit(&cb, cnd, sizeof(cnd));
        PlPre p2;
        if (!xlCond(&cb, mod + (un ? 6 : 2), b, &p2)) return false;
        if (p2.pre[0]) bfmt(o, "%s ", p2.pre);
        if (pre && p2.note[0]) snprintf(pre->note, sizeof(pre->note), "%s", p2.note);
        const char *cs = cnd;
        /* `next unless (@f == 3)`: the condition's own parentheses */
        bfmt(o, un ? "if !(%s) { " : "if %s { ", cs);
        if (!xlStmt(o, a, mod, NULL)) return false;
        bput(o, " }");
        return o->ok;
    }
    if (startsWord(a, b, "return")) {
        const char *e = skipSp(a + 6, b);
        if (e == b) {
            bput(o, "ret;");
            return o->ok;
        }
        bput(o, "ret ");
        if (!xlExpr(o, e, b)) return false;
        bput(o, ";");
        return o->ok;
    }
    if (startsWord(a, b, "print") || startsWord(a, b, "printf") || startsWord(a, b, "say"))
        return xlPrint(o, a, b);
    if (startsWord(a, b, "push")) {
        const char *aa, *ab, *nx;
        if (!callArgs(a, a + 4, b, &aa, &ab, &nx) || skipSp(nx, b) != b) return false;
        const char *pa[4], *pb[4];
        if (splitAt(aa, ab, ',', pa, pb, 4) != 2 || *pa[0] != '@') return false;
        const char *xe = wordEnd(pa[0] + 1, pb[0]);
        if (xe != pb[0]) return false;
        int xl = (int)(xe - pa[0] - 1);
        bfmt(o, "%.*s = %.*s + [", xl, pa[0] + 1, xl, pa[0] + 1);
        if (!xlExpr(o, pa[1], pb[1])) return false;
        bput(o, "];");
        return o->ok;
    }
    if (startsWord(a, b, "chomp") || startsWord(a, b, "exit")) return true;
    if (*a == '$' || startsWith(a, b, "++$") || startsWith(a, b, "--$")) {
        const char *v = *a == '$' ? a : a + 2;
        const char *we = wordEnd(v + 1, b);
        if (we == v + 1) return false;
        const char *ie = we;
        bool hash = ie < b && *ie == '{';
        if (ie < b && (*ie == '{' || *ie == '[')) {
            const char *cl = matchClose(a, ie, b);
            if (!cl) return false;
            ie = cl + 1;
        }
        char lhs[200];
        PlBuf lb;
        binit(&lb, lhs, sizeof(lhs));
        if (!xlExpr(&lb, v, ie)) return false;
        const char *q = skipSp(ie, b);
        bool pre2 = v != a;
        bool inc = pre2 ? a[0] == '+' : startsWith(q, b, "++");
        bool dec = pre2 ? a[0] == '-' : startsWith(q, b, "--");
        if ((inc || dec) && (pre2 ? q == b : skipSp(q + 2, b) == b)) {
            if (hash) {
                /* `$h{k}++`: `h[k] = get(h, k, 0) + 1` */
                char hn[80];
                hname(v + 1, (size_t)(we - v - 1), hn, sizeof(hn));
                const char *ka = lhs + strlen(hn);
                bfmt(o, "%s = get(%s, %.*s, 0) %c 1;", lhs, hn, (int)(strlen(ka) - 2), ka + 1, inc ? '+' : '-');
            } else
                bfmt(o, "%s %c= 1;", lhs, inc ? '+' : '-');
            return o->ok;
        }
        if (q + 1 < b && strchr("+-*/.", q[0]) && q[1] == '=') {
            char rhs[400];
            PlBuf rb;
            binit(&rb, rhs, sizeof(rhs));
            if (!xlExpr(&rb, q + 2, b)) return false;
            if (hash) {
                char hn[80];
                hname(v + 1, (size_t)(we - v - 1), hn, sizeof(hn));
                const char *ka = lhs + strlen(hn);
                const char *vt = hashValueType(v + 1, (size_t)(we - v - 1));
                bfmt(o, "%s = get(%s, %.*s, %s) %c %s;", lhs, hn, (int)(strlen(ka) - 2), ka + 1,
                     q[0] == '.' ? "\"\"" : vt && !strcmp(vt, "Real") ? "0.0" : "0", q[0] == '.' ? '+' : q[0], rhs);
            } else
                bfmt(o, "%s %c= %s;", lhs, q[0] == '.' ? '+' : q[0], rhs);
            return o->ok;
        }
        if (q < b && *q == '=' && q + 1 < b && q[1] != '=' && q[1] != '~') {
            bfmt(o, "%s = ", lhs);
            if (!xlExpr(o, q + 1, b)) return false;
            bput(o, ";");
            return o->ok;
        }
        return false;
    }
    /* a call of the program's own */
    if (isalpha((unsigned char)*a)) {
        const char *e = wordEnd(a, b);
        if (e < b && *e == '(' && matchClose(a, e, b) == b - 1) {
            for (size_t i = 0; i < sizeof(kFuncs) / sizeof(kFuncs[0]); i++)
                if (spanIs(a, e, kFuncs[i].perl)) return false;
            if (!xlExpr(o, a, b)) return false;
            bput(o, ";");
            return o->ok;
        }
    }
    return false;
}

/* Statements at [a, b), split at `;`. */
static bool xlStmts(PlBuf *o, const char *a, const char *b, PlPre *pre) {
    const char *pa[12], *pb[12];
    int n = splitAt(a, b, ';', pa, pb, 12);
    if (n < 0) return false;
    bool first = true;
    for (int i = 0; i < n; i++) {
        if (pa[i] >= pb[i]) continue;
        size_t before = o->u;
        if (!first) bput(o, " ");
        size_t at = o->u;
        if (!xlStmt(o, pa[i], pb[i], pre)) return false;
        if (o->u == at) {
            o->u = before;
            o->s[o->u] = '\0';
        } else
            first = false;
    }
    return o->ok;
}

/* ---- the forms the other lines use, for the note ---- */

enum {
    PF_PRAGMA = 1u << 0,
    PF_SUB = 1u << 1,
    PF_MY = 1u << 2,
    PF_HASH = 1u << 3,
    PF_SIGIL = 1u << 4,
    PF_FOREACH = 1u << 5,
    PF_UNLESS = 1u << 6,
    PF_NEXT = 1u << 7,
    PF_PRINT = 1u << 8,
    PF_SORT = 1u << 9,
    PF_SPLIT = 1u << 10,
    PF_REGEX = 1u << 11,
    PF_INCR = 1u << 12,
    PF_STROP = 1u << 13,
};

static unsigned plFormsOf(const char *a, const char *b) {
    unsigned f = 0;
    if (isPragma(a, b)) return PF_PRAGMA;
    if (startsWord(a, b, "sub")) f |= PF_SUB;
    if (isMy(a, b)) f |= PF_MY;
    if (startsWord(a, b, "foreach") || (startsWord(a, b, "for") && spanHas(a, b, "my $"))) f |= PF_FOREACH;
    if (startsWord(a, b, "unless") || topWord(a, b, "unless") || topWord(a, b, "elsif")) f |= PF_UNLESS;
    if ((startsWord(a, b, "if") || startsWord(a, b, "while") || startsWith(a, b, "} elsif")) && strchr(a, '(') &&
        strchr(a, '(') < b && !(f & PF_FOREACH)) {
        /* Aether's `if` needs no parentheses, and takes them: Perl's only
         * with a sigil in the test */
    }
    if (topWord(a, b, "next") || topWord(a, b, "last")) f |= PF_NEXT;
    if (startsWord(a, b, "print") || startsWord(a, b, "printf") || startsWord(a, b, "say")) f |= PF_PRINT;
    if (topWord(a, b, "sort")) f |= PF_SORT;
    /* Perl's `split /\s+/, $s`, `split(/,/, $s)` or `split ' ', $s`; not
     * Aether's own `split(line, " ")`, which kept a mended line in the note's
     * count (a walk ahead of a model tester's round 851) */
    const char *sp = topWord(a, b, "split");
    if (sp) {
        const char *s = skipSp(sp + 5, b);
        if (s < b && *s == '(') s = skipSp(s + 1, b);
        if (s < b && (*s == '/' || *s == '\'' || *s == '"')) f |= PF_SPLIT;
    }
    for (const char *c = a; c < b; c++) {
        const char *le = litEnd(a, c, b);
        if (le) {
            if (*c == '/' && !(f & PF_SPLIT)) f |= PF_REGEX;
            if (*c == '"' && !(f & PF_PRINT))
                for (const char *d = c + 1; d < le; d++)
                    if (*d == '$' && d[-1] != '\\') f |= PF_SIGIL;
            c = le;
            continue;
        }
        bool ws = c == a || !wordCh(c[-1]);
        if (*c == '$' && c + 1 < b && (isalpha((unsigned char)c[1]) || c[1] == '_')) {
            const char *e = wordEnd(c + 1, b);
            if (e < b && *e == '{') f |= PF_HASH;
            else f |= PF_SIGIL;
            const char *q = e < b && (*e == '{' || *e == '[') ? matchClose(a, e, b) : e;
            if (q && q < b) {
                const char *r = skipSp(q + (q == e ? 0 : 1), b);
                if (startsWith(r, b, "++") || startsWith(r, b, "--")) f |= PF_INCR;
            }
        }
        if ((*c == '@' || *c == '%') && ws && c + 1 < b && (isalpha((unsigned char)c[1]) || c[1] == '_') &&
            (c == a || c[-1] != ' ' || *c == '@' || startsWith(c - 5 > a ? c - 5 : a, b, "keys ")))
            f |= PF_SIGIL;
        if (startsWith(c, b, "=~") || startsWith(c, b, "!~")) f |= PF_REGEX;
        if (ws && (startsWord(c, b, "eq") || startsWord(c, b, "ne")) && c > a && c[-1] == ' ') f |= PF_STROP;
        if (ws && startsWith(c, b, "scalar(")) f |= PF_SIGIL;
    }
    return f;
}

static int formItems(unsigned forms, const char **items) {
    static const struct {
        unsigned f;
        const char *text;
    } kItems[] = {
        { PF_PRAGMA, "`use strict;` and `use warnings;` go" },
        { PF_SUB, "a function is `fn name(x: Int) -> Int { ... }`, its parameters in that line and not in "
                  "`my (...) = @_;`, and `return` is `ret`" },
        { PF_MY, "a variable is a `let` with its type: `my @xs = (\"a\");` is `let xs: Text[] = [\"a\"];`, `my %h;` "
                 "is `let h: Map[Text, Int] = {};`, `my $n = 0;` is `let n: Int = 0;`" },
        { PF_SIGIL, "names have no `$`, `@` or `%`, and `scalar(@xs)` is `length(xs)`" },
        { PF_HASH, "`$h{$k}` is `h[k]`, `$h{$k} += $n;` is `h[k] = get(h, k, 0) + n;`, `exists $h{$k}` is "
                   "`has(h, k)`" },
        { PF_INCR, "`$n++` is `n += 1;`" },
        { PF_FOREACH, "`foreach my $x (@xs) {` is `loop x in xs {`, and `keys %h` in it is `h`" },
        { PF_UNLESS, "`unless (c) {` is `if !(c) {`, `s unless c;` is `if !(c) { s; }`" },
        { PF_NEXT, "`next` is `continue;` and `last` is `break;`" },
        { PF_SPLIT, "`split /\\s+/, $s` is `split(s, \" \")`" },
        { PF_REGEX, "no regular expressions: `$s =~ /^\\d+$/` is `let (n, ok) = try_parse_int(s);` before, then "
                    "`ok`" },
        { PF_STROP, "`eq` is `==` and `ne` is `!=`" },
        { PF_SORT, "`sort { $h{$b} <=> $h{$a} || $a cmp $b } keys %h` sorts a record per entry, minor key first: "
                   "`sorted_by_desc(sorted_by(es, \"key\"), \"value\")`" },
        { PF_PRINT, "`print \"$a: $b\\n\";` is `fx { println(a, \": \", b); }`, and `printf(\"%.1f\\n\", $x);` is "
                    "`fx { println(format_float(x, 1)); }`" },
    };
    int n = 0;
    for (size_t i = 0; i < sizeof(kItems) / sizeof(kItems[0]); i++)
        if (forms & kItems[i].f) items[n++] = kItems[i].text;
    return n;
}

static void restNote(int skipFrom, int skipTo, int skipAlso, char *note, size_t n) {
    unsigned forms = 0;
    int count = 0, first = 0, last = 0;
    int nl = lineCount(g_src);
    note[0] = '\0';
    for (int l = 1; l <= nl; l++) {
        const char *a, *b;
        if ((l >= skipFrom && l <= skipTo) || l == skipAlso) continue;
        if (!lineCode(g_src, l, &a, &b) || a >= b) continue;
        unsigned f = plFormsOf(a, b);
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
    PlBuf nb;
    binit(&nb, note, n);
    bfmt(&nb, " %d more lines, %d to %d, are still Perl, and the build tells them one at a time: in Aether, ", count,
         first, last);
    for (int i = 0; i < ni; i++) {
        size_t before = nb.u;
        bfmt(&nb, "%s%s", i ? "; " : "", items[i]);
        if (!nb.ok || nb.u > 1250) {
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

static const char *withRestAlso(char *hint, size_t hn, int skipFrom, int skipTo, int skipAlso) {
    char note[1400];
    unsigned long sum = srcSum(g_src);
    note[0] = '\0';
    if (g_noteSum != sum) restNote(skipFrom, skipTo, skipAlso, note, sizeof(note));
    if (note[0]) g_noteSum = sum;
    size_t l = strlen(hint);
    if (note[0] && l + strlen(note) + 1 < hn) snprintf(hint + l, hn - l, "%s", note);
    return hint;
}

static const char *withRest(char *hint, size_t hn, int line) { return withRestAlso(hint, hn, line, line, 0); }

/* ---- declarations ---- */

/* `my ...` at [a, b) (no `;`): the Aether line in o; *typed says each `let`
 * has its type (not `Type`). */
static bool xlMy(PlBuf *o, const char *a, const char *b, bool *typed, char *pre, size_t pn) {
    *typed = true;
    pre[0] = '\0';
    const char *c = skipSp(wordEnd(a, b), b);
    if (c >= b) return false;
    const char *eq = NULL;
    for (const char *q = c; q < b; q++) {
        const char *le = litEnd(a, q, b);
        if (le) {
            q = le;
            continue;
        }
        if (*q == '=' && (q + 1 == b || (q[1] != '=' && q[1] != '~' && q[1] != '>')) && q > c && !strchr("!<>=", q[-1])) {
            eq = q;
            break;
        }
    }
    const char *la = c, *lb = eq ? eq : b;
    trim(&la, &lb);
    const char *ra = eq ? eq + 1 : NULL, *rb = b;
    if (ra) trim(&ra, &rb);
    /* `my ($a, $b, $c) = @f;` / `my ($best) = sort ...;` */
    if (*la == '(') {
        const char *cl = matchClose(a, la, lb);
        if (!cl || !ra) return false;
        const char *pa[8], *pb[8];
        int n = splitAt(la + 1, cl, ',', pa, pb, 8);
        if (n < 1) return false;
        for (int i = 0; i < n; i++)
            if (*pa[i] != '$' || wordEnd(pa[i] + 1, pb[i]) != pb[i]) return false;
        if (*ra == '@' && wordEnd(ra + 1, rb) == rb) {
            if (spanIs(ra, rb, "@_")) return false;
            /* the list's item type, and an item a regex tested before this
             * line as its number: `let score: Int = f2Num;` */
            const char *it = listItemType(ra + 1, (size_t)(rb - ra - 1));
            for (int i = 0; i < n; i++) {
                char op[96], num[64];
                snprintf(op, sizeof(op), "%.*s[%d]", (int)(rb - ra - 1 < 60 ? rb - ra - 1 : 60), ra + 1, i);
                char k = numFor(op, strlen(op), g_line, num, sizeof(num));
                if (k)
                    bfmt(o, "%slet %.*s: %s = %s;", i ? " " : "", (int)(pb[i] - pa[i] - 1), pa[i] + 1,
                         k == 'I' ? "Int" : "Real", num);
                else {
                    if (!it) *typed = false;
                    bfmt(o, "%slet %.*s: %s = %.*s[%d];", i ? " " : "", (int)(pb[i] - pa[i] - 1), pa[i] + 1,
                         it ? it : "Type", (int)(rb - ra - 1), ra + 1, i);
                }
            }
            return o->ok;
        }
        if (startsWord(ra, rb, "split")) {
            const char *aa, *ab, *nx;
            const char *sa[3], *sb[3];
            char sep[16];
            if (!callArgs(ra, ra + 5, rb, &aa, &ab, &nx) || splitAt(aa, ab, ',', sa, sb, 3) != 2 ||
                !splitSep(sa[0], sb[0], sep, sizeof(sep)))
                return false;
            bput(o, "let parts: Text[] = split(");
            if (!xlExpr(o, sa[1], sb[1])) return false;
            bfmt(o, ", \"%s\");", sep);
            for (int i = 0; i < n; i++)
                bfmt(o, " let %.*s: Text = parts[%d];", (int)(pb[i] - pa[i] - 1), pa[i] + 1, i);
            return o->ok;
        }
        PlSort so;
        if (n == 1 && parseSort(ra, rb, &so) && !so.plain) {
            char sx[300], rec[64];
            PlBuf sbuf;
            binit(&sbuf, sx, sizeof(sx));
            if (!xlSort(&so, &sbuf, pre, pn, rec, sizeof(rec))) return false;
            char cm[56];
            camel(so.h, (size_t)(so.he - so.h), cm, sizeof(cm));
            int vl = (int)(pb[0] - pa[0] - 1);
            bfmt(o, "let %sSorted: %s[] = %s; let %.*s: Text = \"\"; if length(%sSorted) > 0 { %.*s = %sSorted[0].key; }",
                 cm, rec, sx, vl, pa[0] + 1, cm, vl, pa[0] + 1, cm);
            return o->ok;
        }
        return false;
    }
    if (*la == '%') {
        const char *he = wordEnd(la + 1, lb);
        if (he != lb || he == la + 1) return false;
        size_t hl = (size_t)(he - la - 1);
        if (ra && !spanIs(ra, rb, "()")) {
            /* `my %h = (a => 1, b => 2);` */
            if (*ra != '(' || matchClose(a, ra, rb) != rb - 1) return false;
            const char *pa[16], *pb[16];
            int n = splitAt(ra + 1, rb - 1, ',', pa, pb, 16);
            if (n < 1) return false;
            const char *vt = NULL;
            char items[600];
            PlBuf ib;
            binit(&ib, items, sizeof(items));
            for (int i = 0; i < n; i++) {
                const char *ar = NULL;
                for (const char *q = pa[i]; q + 1 < pb[i]; q++)
                    if (q[0] == '=' && q[1] == '>') ar = q;
                if (!ar) return false;
                const char *ka = pa[i], *kb = ar, *va = ar + 2, *vb = pb[i];
                trim(&ka, &kb);
                trim(&va, &vb);
                const char *t = litType(va, vb);
                if (!t || (vt && strcmp(vt, t) != 0)) return false;
                vt = t;
                if (i) bput(&ib, ", ");
                if (wordEnd(ka, kb) == kb) bfmt(&ib, "\"%.*s\": ", (int)(kb - ka), ka);
                else if (!xlExpr(&ib, ka, kb)) return false;
                else bput(&ib, ": ");
                if (!xlExpr(&ib, va, vb)) return false;
            }
            if (!ib.ok) return false;
            char hn[80];
            hname(la + 1, hl, hn, sizeof(hn));
            bfmt(o, "let %s: Map[Text, %s] = {%s};", hn, vt, items);
            return o->ok;
        }
        const char *vt = hashValueType(la + 1, hl);
        if (!vt) *typed = false;
        char hn[80];
        hname(la + 1, hl, hn, sizeof(hn));
        bfmt(o, "let %s: Map[Text, %s] = {};", hn, vt ? vt : "Type");
        return o->ok;
    }
    if (*la == '@') {
        const char *xe = wordEnd(la + 1, lb);
        if (xe != lb || xe == la + 1) return false;
        int xl = (int)(xe - la - 1);
        if (!ra || spanIs(ra, rb, "()")) {
            *typed = false;
            bfmt(o, "let %.*s: Type[] = [];", xl, la + 1);
            return o->ok;
        }
        if (*ra == '(' && matchClose(a, ra, rb) == rb - 1) {
            const char *pa[40], *pb[40];
            int n = splitAt(ra + 1, rb - 1, ',', pa, pb, 40);
            if (n < 1) return false;
            const char *it = litType(pa[0], pb[0]);
            if (!it) *typed = false;
            bfmt(o, "let %.*s: %s[] = [", xl, la + 1, it ? it : "Type");
            for (int i = 0; i < n; i++) {
                if (i) bput(o, ", ");
                if (!xlExpr(o, pa[i], pb[i])) return false;
            }
            bput(o, "];");
            return o->ok;
        }
        if (startsWord(ra, rb, "split")) {
            bfmt(o, "let %.*s: Text[] = ", xl, la + 1);
            if (!xlExpr(o, ra, rb)) return false;
            bput(o, ";");
            return o->ok;
        }
        PlSort so;
        if (parseSort(ra, rb, &so)) {
            char sx[300], rec[64];
            PlBuf sbuf;
            binit(&sbuf, sx, sizeof(sx));
            if (!xlSort(&so, &sbuf, pre, pn, rec, sizeof(rec))) return false;
            if (so.plain) {
                const char *it = so.h ? "Text" : listItemType(so.xs, (size_t)(so.xe - so.xs));
                bfmt(o, "let %.*s: %s[] = %s;", xl, la + 1, it ? it : "Type", sx);
                if (!it) *typed = false;
            } else
                /* the keys, in the order of their entries */
                bfmt(o, "let %.*s: Text[] = []; loop e in %s { %.*s = %.*s + [e.key]; }", xl, la + 1, sx, xl, la + 1,
                     xl, la + 1);
            return o->ok;
        }
        if (startsWord(ra, rb, "keys")) {
            bfmt(o, "let %.*s: Text[] = ", xl, la + 1);
            if (!xlExpr(o, ra, rb)) return false;
            bput(o, ";");
            return o->ok;
        }
        *typed = false;
        bfmt(o, "let %.*s: Type[] = ", xl, la + 1);
        if (!xlExpr(o, ra, rb)) return false;
        bput(o, ";");
        return o->ok;
    }
    if (*la == '$') {
        const char *ve = wordEnd(la + 1, lb);
        if (ve != lb || ve == la + 1) return false;
        int vl = (int)(ve - la - 1);
        if (!ra) {
            *typed = false;
            bfmt(o, "let %.*s: Type = ...;", vl, la + 1);
            return o->ok;
        }
        if (spanIs(ra, rb, "shift") || spanIs(ra, rb, "@_")) return false;
        const char *t = litType(ra, rb);
        if (!t && (startsWord(ra, rb, "scalar") || (*ra == '@' && wordEnd(ra + 1, rb) == rb) ||
                   startsWord(ra, rb, "length")))
            t = "Int";
        if (!t && *ra == '$') {
            const char *xe = wordEnd(ra + 1, rb);
            if (xe < rb && *xe == '[' && matchClose(a, xe, rb) == rb - 1)
                t = listItemType(ra + 1, (size_t)(xe - ra - 1));
            else if (xe == rb)
                t = scalarTypeOf(ra + 1, (size_t)(xe - ra - 1));
        }
        if (!t && (startsWord(ra, rb, "join") || startsWord(ra, rb, "lc") || startsWord(ra, rb, "uc") ||
                   startsWord(ra, rb, "sprintf")))
            t = "Text";
        if (!t) *typed = false;
        bfmt(o, "let %.*s: %s = ", vl, la + 1, t ? t : "Type");
        if (*ra == '@' && wordEnd(ra + 1, rb) == rb)
            bfmt(o, "length(%.*s)", (int)(rb - ra - 1), ra + 1);
        else if (!xlExpr(o, ra, rb))
            return false;
        bput(o, ";");
        return o->ok;
    }
    return false;
}

/* ---- lines ---- */

/* The line of the `}` that closes the `{` ending line `line`, or 0. */
static int braceEnd(int line) {
    int n = lineCount(g_src), d = 0;
    for (int l = line; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(g_src, l, &a, &b)) continue;
        for (const char *c = a; c < b; c++) {
            const char *le = litEnd(a, c, b);
            if (le) {
                c = le;
                continue;
            }
            if (*c == '{') d++;
            /* a hash subscript on the first line, `unless (exists $h{k}) {`,
             * closes before the block opens */
            else if (*c == '}' && --d == 0 && l > line) return l;
        }
    }
    return 0;
}

/* After a line that opens a block, `if (...) {` or `foreach ... {`: when the
 * block's lines up to its `}`, alone on its line, are at most four plain
 * statements, appends them to o in Aether's words with the `}` and returns
 * the `}`'s line; otherwise appends nothing and returns 0. */
static int joinBlock(PlBuf *o, int line) {
    int end = braceEnd(line);
    const char *ea, *eb;
    if (end <= line + 1 || end > line + 5 || !lineCode(g_src, end, &ea, &eb) || eb - ea != 1 || *ea != '}')
        return 0;
    char bs[600];
    PlBuf bb;
    binit(&bb, bs, sizeof(bs));
    for (int l = line + 1; l < end; l++) {
        const char *x, *y;
        if (!lineCode(g_src, l, &x, &y)) return 0;
        if (x >= y) continue;
        if (y[-1] != ';' && !startsWord(x, y, "next") && !startsWord(x, y, "last")) return 0;
        /* `my $best = $subs[0];` in the body, when its type is plain
         * (round 869) */
        if (isMy(x, y)) {
            bool typed;
            char pre[700];
            if (bb.u) bput(&bb, " ");
            if (!xlMy(&bb, x, y - 1, &typed, pre, sizeof(pre)) || !typed || pre[0]) return 0;
            continue;
        }
        size_t before = bb.u;
        if (bb.u) bput(&bb, " ");
        size_t at = bb.u;
        if (!xlStmts(&bb, x, y, NULL)) return 0;
        if (bb.u == at) {
            bb.u = before;
            bb.s[bb.u] = '\0';
        }
    }
    if (!bb.ok || !bb.u) return 0;
    bfmt(o, " %s }", bs);
    return o->ok ? end : 0;
}

static const char *plHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line <= 0 || !looksLikePerl(src)) return NULL;
    g_src = src;
    const char *a, *b;
    if (!lineCode(src, line, &a, &b) || a >= b) {
        const char *ls = lineAt(src, line);
        if (ls && strncmp(ls, "#!", 2) == 0) {
            snprintf(g_plHint, sizeof(g_plHint), "this is Perl: Aether runs no `#!` line, so leave it out.");
            return withRest(g_plHint, sizeof(g_plHint), line);
        }
        return NULL;
    }
    g_line = line;
    int lastLine = line;
    /* a `my` that goes on to the lines after it: the statement whole */
    if (isMy(a, b) && !(b > a && b[-1] == ';')) {
        size_t u = 0;
        int d = 0, n = lineCount(src);
        bool done = false;
        for (int l = line; l <= n && l < line + 30 && !done; l++) {
            const char *x, *y;
            if (!lineCode(src, l, &x, &y)) break;
            if (u + (size_t)(y - x) + 2 >= sizeof(g_join)) break;
            if (u && x < y) g_join[u++] = ' ';
            memcpy(g_join + u, x, (size_t)(y - x));
            u += (size_t)(y - x);
            for (const char *q = x; q < y; q++) {
                const char *le = litEnd(x, q, y);
                if (le) {
                    q = le;
                    continue;
                }
                if (*q == '(' || *q == '[' || *q == '{') d++;
                else if (*q == ')' || *q == ']' || *q == '}') d--;
            }
            if (d == 0 && y > x && y[-1] == ';') {
                done = true;
                lastLine = l;
            }
        }
        g_join[u] = '\0';
        if (done) {
            a = g_join;
            b = g_join + u;
        }
    }
    char *hint = g_plHint;
    size_t hn = sizeof(g_plHint);
    char out[1600];
    PlBuf o;
    binit(&o, out, sizeof(out));
    bool semi = b > a && b[-1] == ';';
    char where[48] = "the line is";
    if (lastLine > line) snprintf(where, sizeof(where), "lines %d to %d are", line, lastLine);
    const char *sb = semi ? b - 1 : b;

    /* `use strict;` */
    if (isPragma(a, b)) {
        snprintf(hint, hn, "this is Perl: Aether needs no `%.*s;`, so leave out the line.", (int)(sb - a), a);
        return withRest(hint, hn, line);
    }
    /* `sub main {` */
    if (startsWord(a, b, "sub") && endsWith(a, b, "{")) {
        const char *nm = skipSp(a + 3, b), *ne = wordEnd(nm, b);
        if (ne == nm) return NULL;
        int end = braceEnd(line);
        /* its parameters: `my ($x, $y) = @_;` or `my $x = shift;` lines */
        char params[300] = "";
        PlBuf pb;
        binit(&pb, params, sizeof(params));
        int plines[4], np = 0;
        int n = lineCount(src);
        for (int l = line + 1; l <= n && np < 4; l++) {
            const char *x, *y;
            if (!lineCode(src, l, &x, &y) || x >= y) continue;
            if (!startsWord(x, y, "my")) break;
            const char *ye = y > x && y[-1] == ';' ? y - 1 : y;
            const char *eq = memchr(x, '=', (size_t)(ye - x));
            if (!eq) break;
            const char *r0 = eq + 1, *r1 = ye;
            trim(&r0, &r1);
            const char *l0 = skipSp(x + 2, eq), *l1 = eq;
            trim(&l0, &l1);
            if (spanIs(r0, r1, "@_") && *l0 == '(') {
                const char *cl = matchClose(x, l0, l1);
                const char *pa[8], *pbb[8];
                int k = cl ? splitAt(l0 + 1, cl, ',', pa, pbb, 8) : -1;
                if (k < 1) break;
                for (int i = 0; i < k; i++)
                    bfmt(&pb, "%s%.*s: Type", pb.u ? ", " : "", (int)(pbb[i] - pa[i] - 1), pa[i] + 1);
                plines[np++] = l;
                break;
            }
            if (spanIs(r0, r1, "shift") && *l0 == '$') {
                bfmt(&pb, "%s%.*s: Type", pb.u ? ", " : "", (int)(l1 - l0 - 1), l0 + 1);
                plines[np++] = l;
                continue;
            }
            break;
        }
        bool returns = false;
        for (int l = line + 1; end && l < end && !returns; l++) {
            const char *x, *y;
            if (!lineCode(src, l, &x, &y) || x >= y) continue;
            const char *r = topWord(x, y, "return");
            if (r && skipSp(r + 6, y) < y && *skipSp(r + 6, y) != ';') returns = true;
        }
        char fnl[400];
        snprintf(fnl, sizeof(fnl), "fn %.*s(%s) -> %s {", (int)(ne - nm), nm, params, returns ? "Type" : "Void");
        char tail[300] = "";
        if (np == 1)
            snprintf(tail, sizeof(tail), ", and line %d, which takes its parameters, goes: they are in the `fn` line "
                     "with their types", plines[0]);
        else if (np > 1)
            snprintf(tail, sizeof(tail), ", and lines %d to %d, which take its parameters, go: they are in the `fn` "
                     "line with their types", plines[0], plines[np - 1]);
        bool typedAll = !np && !returns;
        snprintf(hint, hn, "this is Perl: a function is `%s`%s%s%s.", fnl,
                 typedAll ? "" : ", with each `Type` written", tail,
                 returns ? ", and `return` is `ret`" : "");
        return withRestAlso(hint, hn, line, line, np ? plines[0] : 0);
    }
    /* `my ($x, $y) = @_;` and `my $x = shift;` in a function */
    if (isMy(a, b) && (endsWith(a, sb, "@_") || endsWith(a, sb, "shift"))) {
        snprintf(hint, hn, "this is Perl: a function's parameters are in its `fn` line, `fn f(x: Int, y: Text) -> "
                 "Int {`, so this line goes.");
        return withRest(hint, hn, line);
    }
    /* `my ...` */
    if (isMy(a, b) && semi) {
        bool typed;
        char pre[700];
        if (!xlMy(&o, a, sb, &typed, pre, sizeof(pre)) || !o.ok) return NULL;
        if (pre[0])
            snprintf(hint, hn, "this is Perl: a hash's entries sort as records: %s; then %s `%s`.", pre, where, out);
        else if (typed)
            snprintf(hint, hn, "this is Perl: in Aether %s `%s`.", where, out);
        else
            snprintf(hint, hn, "this is Perl: in Aether %s `%s`, with its `Type` written.", where, out);
        return withRestAlso(hint, hn, line, lastLine, 0);
    }
    /* `foreach my $x (@xs) {`, `for my $i (0..$#xs) {`, `for (my $i = 0; $i < $n; $i++) {` */
    if ((startsWord(a, b, "foreach") || startsWord(a, b, "for")) && endsWith(a, b, "{")) {
        const char *c = skipSp(wordEnd(a, b), b);
        if (startsWord(c, b, "my")) c = skipSp(c + 2, b);
        const char *body = b - 1;
        while (body > c && body[-1] == ' ') body--;
        if (*c == '(') {
            /* C's three parts */
            const char *cl = matchClose(a, c, body);
            const char *pa[4], *pbb[4];
            if (!cl || splitAt(c + 1, cl, ';', pa, pbb, 4) != 3) return NULL;
            const char *i0 = pa[0], *i1 = pbb[0];
            if (startsWord(i0, i1, "my")) i0 = skipSp(i0 + 2, i1);
            const char *ie = *i0 == '$' ? wordEnd(i0 + 1, i1) : i0;
            const char *eq = skipSp(ie, i1);
            if (*i0 != '$' || eq >= i1 || *eq != '=') return NULL;
            int il = (int)(ie - i0 - 1);
            const char *t0 = pa[1], *t1 = pbb[1];
            if (*t0 != '$' || strncmp(t0 + 1, i0 + 1, (size_t)il) != 0) return NULL;
            const char *op = skipSp(t0 + 1 + il, t1);
            bool le = startsWith(op, t1, "<=");
            if (!le && !startsWith(op, t1, "<")) return NULL;
            char from[100], to[160];
            PlBuf fb, tb;
            binit(&fb, from, sizeof(from));
            binit(&tb, to, sizeof(to));
            if (!xlExpr(&fb, eq + 1, i1) || !xlExpr(&tb, op + (le ? 2 : 1), t1)) return NULL;
            bfmt(&o, "loop %.*s in %s..%s%s {", il, i0 + 1, from, to, le ? " + 1" : "");
        } else if (*c == '$') {
            const char *ve = wordEnd(c + 1, body);
            const char *lp = skipSp(ve, body);
            if (lp >= body || *lp != '(' || matchClose(a, lp, body) != body - 1) return NULL;
            const char *la = lp + 1, *lb = body - 1;
            trim(&la, &lb);
            int vl = (int)(ve - c - 1);
            const char *ha, *he, *nx;
            PlSort so;
            const char *dots = NULL;
            for (const char *q = la; q + 1 < lb; q++)
                if (q[0] == '.' && q[1] == '.') dots = q;
            if (startsWord(la, lb, "keys") && hashArg(la + 4, lb, &ha, &he, &nx) && nx == lb) {
                char hn[80];
                hname(ha, (size_t)(he - ha), hn, sizeof(hn));
                bfmt(&o, "loop %.*s in %s {", vl, c + 1, hn);
            } else if (parseSort(la, lb, &so)) {
                char sx[300], pre[700], rec[64];
                PlBuf sbuf;
                binit(&sbuf, sx, sizeof(sx));
                if (!xlSort(&so, &sbuf, pre, sizeof(pre), rec, sizeof(rec))) return NULL;
                if (so.plain) {
                    bfmt(&o, "loop %.*s in %s {", vl, c + 1, sx);
                } else {
                    /* the body whole, when short: `{ let n: Text = e.key;
                     * fx { println(...); } }` (round 866) */
                    char lp[900];
                    PlBuf lb2;
                    binit(&lb2, lp, sizeof(lp));
                    bfmt(&lb2, "loop e in %s { let %.*s: Text = e.key;", sx, vl, c + 1);
                    int blockEnd = lb2.ok ? joinBlock(&lb2, line) : 0;
                    if (!lb2.ok) return NULL;
                    if (blockEnd)
                        snprintf(hint, hn,
                                 "this is Perl: a hash's entries sort as records: %s; then lines %d to %d are `%s`, "
                                 "and `e.value` is the entry's value.",
                                 pre, line, blockEnd, lp);
                    else
                        snprintf(hint, hn,
                                 "this is Perl: a hash's entries sort as records: %s; then the line is `%s`, and "
                                 "`e.value` is the entry's value.",
                                 pre, lp);
                    return withRestAlso(hint, hn, line, blockEnd ? blockEnd : line, 0);
                }
            } else if (dots) {
                char from[100], to[160];
                PlBuf fb, tb;
                binit(&fb, from, sizeof(from));
                binit(&tb, to, sizeof(to));
                const char *ta = dots + 2, *tbb = lb;
                trim(&ta, &tbb);
                /* `0..$#xs` is `0..length(xs)` */
                if (startsWith(ta, tbb, "$#")) {
                    const char *xe = wordEnd(ta + 2, tbb);
                    if (xe != tbb) return NULL;
                    if (!xlExpr(&fb, la, dots)) return NULL;
                    bfmt(&o, "loop %.*s in %s..length(%.*s) {", vl, c + 1, from, (int)(xe - ta - 2), ta + 2);
                } else {
                    if (!xlExpr(&fb, la, dots) || !xlExpr(&tb, ta, tbb)) return NULL;
                    bfmt(&o, "loop %.*s in %s..%s + 1 {", vl, c + 1, from, to);
                }
            } else {
                char lst[300];
                PlBuf lsb;
                binit(&lsb, lst, sizeof(lst));
                if (!xlExpr(&lsb, la, lb)) return NULL;
                bfmt(&o, "loop %.*s in %s {", vl, c + 1, lst);
            }
        } else
            return NULL;
        if (!o.ok) return NULL;
        /* its body whole, when short (rounds 865 and 866) */
        int blockEnd = joinBlock(&o, line);
        if (!o.ok) return NULL;
        if (blockEnd)
            snprintf(hint, hn, "this is Perl: in Aether lines %d to %d are `%s`.", line, blockEnd, out);
        else
            snprintf(hint, hn, "this is Perl: in Aether the line is `%s`.", out);
        return withRestAlso(hint, hn, line, blockEnd ? blockEnd : line, 0);
    }
    /* `if (...) {`, `unless (...) {`, `} elsif (...) {`, `while (...) {`, and
     * their one-line bodies */
    {
        const char *c = a;
        bool closeFirst = false;
        if (startsWith(c, b, "} ")) {
            closeFirst = true;
            c = skipSp(c + 1, b);
        }
        const char *kw = NULL;
        if (startsWord(c, b, "if")) kw = "if";
        else if (startsWord(c, b, "unless")) kw = "unless";
        else if (startsWord(c, b, "elsif")) kw = "elsif";
        else if (startsWord(c, b, "while")) kw = "while";
        if (kw) {
            const char *p0 = skipSp(c + strlen(kw), b);
            if (p0 >= b || *p0 != '(') return NULL;
            const char *p1 = matchClose(a, p0, b);
            if (!p1) return NULL;
            const char *rest = skipSp(p1 + 1, b);
            if (rest >= b || *rest != '{') return NULL;
            char cnd[760];
            PlBuf cb;
            binit(&cb, cnd, sizeof(cnd));
            PlPre pre;
            if (!xlCond(&cb, p0 + 1, p1, &pre)) return NULL;
            const char *body = NULL, *bodyEnd = NULL;
            const char *rc = matchClose(a, rest, b);
            if (rc && rc == b - 1) {
                body = rest + 1;
                bodyEnd = rc;
            } else if (rest != b - 1)
                return NULL;
            if (closeFirst) bput(&o, "} ");
            if (!strcmp(kw, "unless")) bfmt(&o, "if !(%s) {", cnd);
            else if (!strcmp(kw, "elsif")) bfmt(&o, "else if %s {", cnd);
            else bfmt(&o, "%s %s {", kw, cnd);
            if (body) {
                char bs[700];
                PlBuf bb;
                binit(&bb, bs, sizeof(bs));
                if (!xlStmts(&bb, body, bodyEnd, NULL)) return NULL;
                bfmt(&o, " %s }", bs);
            }
            /* a short block on the lines after it, a plain statement on each:
             * the block whole, so that one round mends it (a model tester's
             * Perl series mended `if (...) {` and then each line of its body,
             * a round apiece, rounds 859 to 861) */
            int blockEnd = !body && !closeFirst && strcmp(kw, "elsif") != 0 ? joinBlock(&o, line) : 0;
            if (!o.ok) return NULL;
            /* nothing Perl's in it: not this file's line */
            if (!strcmp(kw, "if") || !strcmp(kw, "while")) {
                bool perl = false;
                for (const char *q = c; q < b && !perl; q++)
                    if (*q == '$' || *q == '@' || *q == '%' || startsWith(q, b, "=~") || startsWith(q, b, " eq ") ||
                        startsWith(q, b, " ne ") || startsWith(q, b, "next") || startsWith(q, b, "last") ||
                        startsWith(q, b, "print"))
                        perl = true;
                if (!perl) return NULL;
            }
            if (pre.pre[0] && !strcmp(kw, "elsif")) return NULL;
            char span[48] = "the line is";
            if (blockEnd) snprintf(span, sizeof(span), "lines %d to %d are", line, blockEnd);
            if (pre.pre[0])
                snprintf(hint, hn, "this is Perl, and Aether has no regular expressions: in Aether %s `%s` "
                         "with `%s` on the line before %s%s%s.",
                         span, out, pre.pre, blockEnd ? "them" : "it", pre.note[0] ? "; " : "", pre.note);
            else
                snprintf(hint, hn, "this is Perl: in Aether %s `%s`.", span, out);
            return withRestAlso(hint, hn, line, blockEnd ? blockEnd : line, 0);
        }
    }
    /* a statement, or a statement with `if` / `unless` after it */
    if (semi || startsWord(a, b, "next") || startsWord(a, b, "last")) {
        PlPre pre;
        pre.pre[0] = pre.note[0] = '\0';
        if (!xlStmts(&o, a, b, &pre) || !o.ok) return NULL;
        if (!out[0]) {
            snprintf(hint, hn, "this is Perl: Aether needs no `%.*s;`, so leave out the line.", (int)(sb - a), a);
            return withRest(hint, hn, line);
        }
        if (strlen(out) == (size_t)(b - a) && strncmp(out, a, (size_t)(b - a)) == 0) return NULL;
        snprintf(hint, hn, "this is Perl: in Aether the line is `%s`%s%s.", out, pre.note[0] ? "; " : "", pre.note);
        return withRest(hint, hn, line);
    }
    return NULL;
}

const char *aetherPerlLineHint(int line) {
    hintLinesReset();
    const char *src = aetherGetLastSource();
    unsigned long sum = src ? srcSum(src) : 0;
    /* a second error on the line: its own hint, not the same words again */
    if (sum && sum == g_lastSum && line == g_lastLine) return NULL;
    const char *h = plHint(line);
    g_src = NULL;
    if (h && !aetherStderrMuted()) {
        g_lastSum = sum;
        g_lastLine = line;
    }
    return h;
}
