/* Scala lines in Aether's words.
 *
 * A hurried model with Scala habits writes `import scala.collection.mutable`,
 * `case class`, `object Main { def main(args: Array[String]): Unit = ... }`,
 * `val` and `var` without types, `List(...)`, `mutable.Map[String,
 * List[Int]]()`, `for (x <- xs)`, `xs(i)`, `m(k) = m.getOrElse(k, Nil) :+ v`,
 * `xs.map { case (k, v) => ... }`, `sortBy(s => (-s._3, s._1))`, `maxBy` and
 * `println(s"... $x")` (a model tester's Scala series, round 772,
 * 2026-12-07). Each stopped the parser with a message about a token, or with a
 * hint that copied the Scala into a `let` (`let readings =
 * mutable.Map[String, List[Int]]();`), and the model mended a token or a line
 * a round. When the program is plainly Scala, an error on a Scala line is told
 * the line as Aether writes it, and, as for Lua (lua_hints.c), the hint ends
 * with the count of the other Scala lines and the Aether form of each Scala
 * form they use.
 *
 * aetherScalaLineHint(line) gives that hint, or NULL when the program is not
 * Scala or the line is not one this file knows. */

#include "aether/scala_hints.h"
#include "aether/hint_lines.h"
#include "aether/parser.h"
#include "core/globals.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char *s;
    size_t n, u;
    bool ok;
} ScBuf;

static void bputn(ScBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) { b->ok = false; return; }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(ScBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bfmt(ScBuf *b, const char *fmt, ...) {
    char tmp[800];
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= sizeof(tmp)) { b->ok = false; return; }
    bput(b, tmp);
}

static void binit(ScBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = true;
    s[0] = '\0';
}

static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }

static void trim(const char **a, const char **b) {
    while (*a < *b && (**a == ' ' || **a == '\t')) (*a)++;
    while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t' || (*b)[-1] == '\r' || (*b)[-1] == ';')) (*b)--;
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

static const char *skipSp(const char *c, const char *b) {
    while (c < b && (*c == ' ' || *c == '\t')) c++;
    return c;
}

static const char *wordEnd(const char *c, const char *b) {
    while (c < b && wordCh(*c)) c++;
    return c;
}

/* The start of 1-based line `line`, or NULL. */
static const char *lineAt(const char *src, int line) {
    return hintLineAt(src, line);
}

static const char *lineEnd(const char *ls) {
    const char *e = strchr(ls, '\n');
    return e ? e : ls + strlen(ls);
}

static int indentOf(const char *ls) {
    int n = 0;
    while (ls[n] == ' ' || ls[n] == '\t') n++;
    return n;
}

/* The closing quote of the string or char literal opening at `q`, or b. */
static const char *skipQuote(const char *q, const char *b) {
    char qc = *q;
    for (q++; q < b && *q != qc; q++) if (*q == '\\' && q + 1 < b) q++;
    return q < b ? q : b;
}

static const char *matchClose(const char *open, const char *b) {
    char o = *open, c = o == '(' ? ')' : o == '[' ? ']' : '}';
    int d = 0;
    for (const char *q = open; q < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            if (q >= b) return NULL;
            continue;
        }
        if (*q == o) d++;
        else if (*q == c && --d == 0) return q;
    }
    return NULL;
}

/* The top-level comma-separated pieces of [a, b). */
static int splitArgs(const char *a, const char *b, const char **pa, const char **pb, int max) {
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
        if (q < b && (*q == '(' || *q == '[' || *q == '{')) d++;
        else if (q < b && (*q == ')' || *q == ']' || *q == '}')) d--;
        else if (q == b || (*q == ',' && d == 0)) {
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

/* The code of [a, b) before a `//` comment. */
static const char *codeEnd(const char *a, const char *b) {
    for (const char *q = a; q + 1 < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            continue;
        }
        if (q[0] == '/' && q[1] == '/') return q;
    }
    return b;
}

/* Line `line`'s code, trimmed and without its comment. */
static bool lineCode(const char *src, int line, const char **a, const char **b) {
    const char *ls = lineAt(src, line);
    if (!ls) return false;
    *a = ls;
    *b = lineEnd(ls);
    *b = codeEnd(*a, *b);
    trim(a, b);
    return true;
}

static int lineCount(const char *src) {
    int n = 1;
    for (const char *c = src; *c; c++) if (*c == '\n' && c[1]) n++;
    return n;
}

/* The line of the `}` that closes the block opened on line `line` (indented
 * `ind`), or 0. */
static int blockClose(const char *src, int line, int ind) {
    int n = lineCount(src);
    for (int l = line + 1; l <= n; l++) {
        const char *ls = lineAt(src, l), *a, *b;
        if (!ls || !lineCode(src, l, &a, &b) || a >= b) continue;
        if (indentOf(ls) < ind) return 0;
        if (indentOf(ls) == ind) return *a == '}' ? l : 0;
    }
    return 0;
}

/* ---- telling Scala from the rest ---- */

enum {
    SK_DEF = 1 << 0, SK_OBJECT = 1 << 1, SK_CASECLASS = 1 << 2, SK_VAL = 1 << 3, SK_FORARROW = 1 << 4,
    SK_MATCH = 1 << 5, SK_LAMBDA = 1 << 6, SK_APPEND = 1 << 7, SK_GETORELSE = 1 << 8, SK_MUTABLE = 1 << 9,
    SK_INTERP = 1 << 10, SK_TUPLEFIELD = 1 << 11, SK_LIST = 1 << 12, SK_IMPORT = 1 << 13, SK_OTHER = 1 << 14,
    SK_ELIXIR = 1 << 15,
};
/* Scala's alone: `def f(x: Int): Int =`, `object Main`, `case class`, `for (x
 * <- xs)`, `import scala.`, `s"... $x"` */
#define SK_STRONG (SK_DEF | SK_OBJECT | SK_CASECLASS | SK_FORARROW | SK_IMPORT | SK_INTERP)
/* shared with C#, JavaScript, Rust or Kotlin: `val`/`var` and `=>` */
#define SK_WEAK (SK_VAL | SK_LAMBDA)

/* Scala's `s"...$x"` and `f"...$x%.1f"` opening at the quote `q`. */
static bool interpAt(const char *a, const char *q, const char *b) {
    if (q <= a || (q[-1] != 's' && q[-1] != 'f') || (q - 1 > a && wordCh(q[-2]))) return false;
    const char *e = skipQuote(q, b);
    for (const char *d = q + 1; d + 1 < e; d++)
        if (*d == '$' && (isalpha((unsigned char)d[1]) || d[1] == '_' || d[1] == '{')) return true;
    return false;
}

static unsigned lineKinds(const char *a, const char *b) {
    unsigned k = 0;
    if (startsWord(a, b, "val") || startsWord(a, b, "var") || startsWith(a, b, "lazy val ")) {
        const char *n = skipSp(a + (*a == 'l' ? 8 : 3), b);
        if (n < b && (isalpha((unsigned char)*n) || *n == '_' || *n == '(')) k |= SK_VAL;
    }
    if (startsWord(a, b, "def")) {
        /* Scala's `def f(x: Int): Int = ...`, not Python's `def f(x):` */
        const char *q = wordEnd(skipSp(a + 3, b), b);
        if (q < b && *q == '(') {
            const char *e = matchClose(q, b);
            q = e ? e + 1 : b;
        }
        q = skipSp(q, b);
        if (q < b && (*q == '=' || *q == '{' || (*q == ':' && b[-1] != ':'))) k |= SK_DEF;
    }
    if (startsWord(a, b, "object")) {
        const char *n = skipSp(a + 6, b);
        if (n < b && isupper((unsigned char)*n)) k |= SK_OBJECT;
    }
    if (startsWith(a, b, "case class ") || startsWith(a, b, "final case class ")) k |= SK_CASECLASS;
    if (startsWith(a, b, "import scala.")) k |= SK_IMPORT;
    /* Kotlin's, C#'s and Java's; Aether's own `fn` and `let` are mended
     * lines, and Rust's and JavaScript's `=>` alone is not enough */
    if (startsWord(a, b, "fun") || startsWith(a, b, "using System") || startsWith(a, b, "public ") ||
        startsWith(a, b, "static "))
        k |= SK_OTHER;
    /* Elixir's `def main do`, `defmodule`, `IO.puts(`, `Enum.` and `%{`: its
     * `for x <- xs do` is not Scala's (elixir_hints.c, a model tester's
     * round 822) */
    if (startsWord(a, b, "defmodule") ||
        ((startsWord(a, b, "def") || startsWord(a, b, "defp")) && endsWith(a, b, " do")))
        k |= SK_ELIXIR;
    bool isFor = startsWord(a, b, "for");
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            if (interpAt(a, c, b)) k |= SK_INTERP;
            c = skipQuote(c, b);
            continue;
        }
        bool ws = c == a || !(wordCh(c[-1]) || c[-1] == '.');
        if (isFor && c[0] == '<' && c + 1 < b && c[1] == '-') k |= SK_FORARROW;
        else if (c[0] == '=' && c + 1 < b && c[1] == '>') k |= SK_LAMBDA;
        else if (c[0] == ':' && c + 1 < b && c[1] == '+') k |= SK_APPEND;
        else if (startsWith(c, b, ".getOrElse(")) k |= SK_GETORELSE;
        else if (c[0] == '.' && c + 2 < b && c[1] == '_' && isdigit((unsigned char)c[2])) k |= SK_TUPLEFIELD;
        else if (ws && (startsWith(c, b, "mutable.") || startsWith(c, b, "ListBuffer"))) k |= SK_MUTABLE;
        else if (ws && (startsWith(c, b, "List(") || startsWith(c, b, "Seq(") || startsWith(c, b, "Vector(") ||
                        startsWord(c, b, "Nil")))
            k |= SK_LIST;
        else if (ws && (startsWith(c, b, "listOf(") || startsWith(c, b, "mutableListOf(") ||
                        startsWith(c, b, "mapOf(") || startsWith(c, b, "mutableMapOf(") ||
                        startsWith(c, b, "Console.")))
            k |= SK_OTHER;
        else if (ws && (startsWith(c, b, "IO.puts(") || startsWith(c, b, "Enum.") || startsWith(c, b, "%{")))
            k |= SK_ELIXIR;
    }
    /* `x match {`, not Rust's `match x {` or `let y = match x {` */
    if (endsWith(a, b, " match {") && !startsWord(a, b, "match")) {
        const char *m = b - 8;
        while (m > a && m[-1] == ' ') m--;
        if (m > a && m[-1] != '=') k |= SK_MATCH;
    }
    return k;
}

static bool looksLikeScala(const char *src) {
    unsigned k = 0;
    int n = lineCount(src);
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (lineCode(src, l, &a, &b) && a < b) k |= lineKinds(a, b);
    }
    if (k & SK_ELIXIR) return false;
    if (k & SK_STRONG) return true;
    if (k & SK_OTHER) return false;
    unsigned specific = k & ~(unsigned)SK_WEAK & ~(unsigned)SK_OTHER;
    int kinds = 0;
    for (unsigned x = k & ~(unsigned)SK_OTHER; x; x &= x - 1) kinds++;
    return specific && kinds >= 2;
}

/* ---- what the program declares ---- */

typedef enum { SC_D_NONE, SC_D_VAL, SC_D_FOR, SC_D_PARAM, SC_D_CASE } DeclKind;

typedef struct {
    DeclKind kind;
    const char *ia, *ib; /* the initializer, the loop's collection, or the mapped map */
    const char *ta, *tb; /* the type written */
    int line, slot;      /* SC_D_CASE: the slot in `case (k, v)` */
} Decl;

static bool nameAt(const char *c, const char *b, const char *w, size_t wl) {
    return (size_t)(b - c) >= wl && strncmp(c, w, wl) == 0 && (c + wl == b || !wordCh(c[wl]));
}

/* The end of the statement at a: the next `;` outside quotes and brackets,
 * or b. */
static const char *stmtEnd(const char *a, const char *b) {
    int depth = 0;
    for (const char *q = a; q < b; q++) {
        if (*q == '"') {
            q = skipQuote(q, b);
            if (q >= b) return b;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') depth++;
        else if (*q == ')' || *q == ']' || *q == '}') depth--;
        else if (*q == ';' && depth == 0) return q;
    }
    return b;
}

/* The first declaration of `w`: `val|var|let w[: T] = init` (any statement
 * of a line, `let a = 1; let w = 2;`), `for (w <- xs)`, a parameter `w: T`,
 * or a `{ case (k, w) =>` binding over `m.map`. */
static Decl declOf(const char *src, const char *w, size_t wl) {
    Decl d;
    memset(&d, 0, sizeof(d));
    int n = lineCount(src);
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(src, l, &a, &b) || a >= b) continue;
        for (const char *sa = a; sa < b;) {
            const char *sb = stmtEnd(sa, b), *next = sb < b ? sb + 1 : b;
            trim(&sa, &sb);
            const char *s = NULL;
            if (startsWord(sa, sb, "val") || startsWord(sa, sb, "var") || startsWord(sa, sb, "let"))
                s = skipSp(sa + 3, sb);
            else if (startsWith(sa, sb, "lazy val ")) s = skipSp(sa + 9, sb);
            if (s && startsWord(s, sb, "mut")) s = skipSp(s + 3, sb);
            if (s && nameAt(s, sb, w, wl)) {
                const char *q = skipSp(s + wl, sb);
                d.ta = d.tb = NULL;
                if (q < sb && *q == ':') {
                    d.ta = skipSp(q + 1, sb);
                    const char *e = d.ta;
                    int depth = 0;
                    while (e < sb && !(depth == 0 && *e == '=')) {
                        if (*e == '[' || *e == '(') depth++;
                        else if (*e == ']' || *e == ')') depth--;
                        e++;
                    }
                    d.tb = e;
                    trim(&d.ta, &d.tb);
                    q = e;
                }
                if (q < sb && *q == '=' && (q + 1 >= sb || q[1] != '=')) {
                    d.kind = SC_D_VAL;
                    d.ia = skipSp(q + 1, sb);
                    d.ib = sb;
                    d.line = l;
                    return d;
                }
            }
            sa = next;
        }
        /* `for (w <- xs)` and Aether's `loop w in xs` */
        if (startsWord(a, b, "for") || startsWord(a, b, "loop")) {
            const char *q = skipSp(a + (*a == 'f' ? 3 : 4), b);
            if (q < b && *q == '(') q = skipSp(q + 1, b);
            if (nameAt(q, b, w, wl)) {
                const char *r = skipSp(q + wl, b);
                if (startsWith(r, b, "<-") || startsWord(r, b, "in")) {
                    d.kind = SC_D_FOR;
                    d.ia = skipSp(r + 2, b);
                    d.ib = b;
                    while (d.ib > d.ia && (d.ib[-1] == '{' || d.ib[-1] == ' ' || d.ib[-1] == ')')) d.ib--;
                    d.line = l;
                    return d;
                }
            }
        }
        /* `xs.map { case (k, w) =>` */
        const char *cs = strstr(a, "{ case (");
        if (cs && cs < b) {
            const char *pa = cs + 7, *pe = matchClose(pa, b);
            const char *ma = a;
            if (pe) {
                const char *ps[6], *pz[6];
                int np = splitArgs(pa + 1, pe, ps, pz, 6);
                for (int i = 0; i < np; i++)
                    if ((size_t)(pz[i] - ps[i]) == wl && strncmp(ps[i], w, wl) == 0) {
                        /* the collection: what stands before `.map {` or `.foreach {` */
                        const char *dot = cs;
                        while (dot > a && dot[-1] == ' ') dot--;
                        const char *m0 = dot;
                        while (m0 > a && wordCh(m0[-1])) m0--;
                        if (m0 > a && m0[-1] == '.') {
                            const char *c0 = m0 - 1, *c1 = c0;
                            while (c0 > a && (wordCh(c0[-1]) || c0[-1] == '.')) c0--;
                            /* `val stats = readings.map`: the name after `=` */
                            ma = c0;
                            d.kind = SC_D_CASE;
                            d.ia = ma;
                            d.ib = c1;
                            d.slot = i;
                            d.line = l;
                            return d;
                        }
                    }
            }
        }
        /* a parameter of `def f(w: T)` or `fn f(w: T)` */
        if (startsWord(a, b, "def") || startsWord(a, b, "fn")) {
            const char *po = memchr(a, '(', (size_t)(b - a));
            const char *pe = po ? matchClose(po, b) : NULL;
            if (pe) {
                const char *ps[12], *pz[12];
                int np = splitArgs(po + 1, pe, ps, pz, 12);
                for (int i = 0; i < np; i++)
                    if (nameAt(ps[i], pz[i], w, wl)) {
                        const char *q = skipSp(ps[i] + wl, pz[i]);
                        if (q < pz[i] && *q == ':') {
                            d.kind = SC_D_PARAM;
                            d.ta = skipSp(q + 1, pz[i]);
                            d.tb = pz[i];
                            d.line = l;
                            return d;
                        }
                    }
            }
        }
    }
    return d;
}

typedef enum { SC_K_UNKNOWN, SC_K_TEXT, SC_K_INT, SC_K_REAL, SC_K_BOOL, SC_K_TEXTLIST, SC_K_LIST, SC_K_MAP } ValKind;

static ValKind kindOfExpr(const char *src, const char *a, const char *b, int depth);

static ValKind kindOfType(const char *a, const char *b) {
    trim(&a, &b);
    while (startsWith(a, b, "scala.") || startsWith(a, b, "collection.") || startsWith(a, b, "mutable.") ||
           startsWith(a, b, "immutable."))
        a = strchr(a, '.') + 1;
    if (spanIs(a, b, "String") || spanIs(a, b, "Text") || spanIs(a, b, "Char")) return SC_K_TEXT;
    if (spanIs(a, b, "Int") || spanIs(a, b, "Long")) return SC_K_INT;
    if (spanIs(a, b, "Double") || spanIs(a, b, "Real") || spanIs(a, b, "Float")) return SC_K_REAL;
    if (spanIs(a, b, "Boolean") || spanIs(a, b, "Bool")) return SC_K_BOOL;
    if (spanIs(a, b, "Text[]") || spanIs(a, b, "List[String]") || spanIs(a, b, "Array[String]") ||
        spanIs(a, b, "Seq[String]") || spanIs(a, b, "Vector[String]"))
        return SC_K_TEXTLIST;
    if (endsWith(a, b, "[]") || startsWith(a, b, "List[") || startsWith(a, b, "Array[") || startsWith(a, b, "Seq[") ||
        startsWith(a, b, "Vector[") || startsWith(a, b, "ListBuffer[") || startsWith(a, b, "ArrayBuffer["))
        return SC_K_LIST;
    if (startsWith(a, b, "Map[") || startsWith(a, b, "HashMap[")) return SC_K_MAP;
    return SC_K_UNKNOWN;
}

static ValKind kindOfName(const char *src, const char *w, size_t wl, int depth) {
    if (depth > 4) return SC_K_UNKNOWN;
    Decl d = declOf(src, w, wl);
    if (d.kind == SC_D_VAL || d.kind == SC_D_PARAM) {
        if (d.ta && d.tb > d.ta) return kindOfType(d.ta, d.tb);
        if (d.kind == SC_D_VAL) return kindOfExpr(src, d.ia, d.ib, depth + 1);
    }
    if (d.kind == SC_D_FOR) {
        const char *a = d.ia, *b = d.ib;
        for (const char *q = a; q + 6 < b; q++)
            if (strncmp(q, " until ", 7) == 0 || strncmp(q, " to ", 4) == 0 || strncmp(q, "..", 2) == 0)
                return SC_K_INT;
        if (kindOfExpr(src, a, b, depth + 1) == SC_K_TEXTLIST) return SC_K_TEXT;
    }
    if (d.kind == SC_D_CASE && d.slot == 0) {
        /* a map's key */
        const char *a = d.ia, *b = d.ib;
        if (kindOfExpr(src, a, b, depth + 1) == SC_K_MAP) return SC_K_TEXT;
    }
    return SC_K_UNKNOWN;
}

static ValKind kindOfExpr(const char *src, const char *a, const char *b, int depth) {
    if (pscalStackLow()) return SC_K_UNKNOWN;
    trim(&a, &b);
    if (a >= b || depth > 4) return SC_K_UNKNOWN;
    if (*a == '"' && skipQuote(a, b) == b - 1) return SC_K_TEXT;
    if ((*a == 's' || *a == 'f') && a + 1 < b && a[1] == '"') return SC_K_TEXT;
    const char *q = a;
    while (startsWith(q, b, "scala.") || startsWith(q, b, "collection.") || startsWith(q, b, "mutable."))
        q = strchr(q, '.') + 1;
    if (startsWith(q, b, "List(") || startsWith(q, b, "Seq(") || startsWith(q, b, "Array(") ||
        startsWith(q, b, "Vector(")) {
        const char *o = strchr(q, '(');
        return skipSp(o + 1, b) < b && *skipSp(o + 1, b) == '"' ? SC_K_TEXTLIST : SC_K_LIST;
    }
    if (startsWith(q, b, "[\"")) return SC_K_TEXTLIST;
    if (*q == '[' || startsWord(q, b, "Nil") || startsWith(q, b, "ListBuffer") || startsWith(q, b, "List[") ||
        startsWith(q, b, "ArrayBuffer"))
        return SC_K_LIST;
    if (startsWith(q, b, "Map") || startsWith(q, b, "HashMap") || *q == '{') return SC_K_MAP;
    if (startsWith(q, b, "split(")) return SC_K_TEXTLIST;
    if (spanIs(q, b, "true") || spanIs(q, b, "false")) return SC_K_BOOL;
    if (isdigit((unsigned char)*q) || (*q == '-' && q + 1 < b && isdigit((unsigned char)q[1]))) {
        for (const char *d = q; d < b; d++) if (*d == '.') return SC_K_REAL;
        return SC_K_INT;
    }
    /* a binary expression: `vs.sum.toDouble / vs.length` is a Real, not the
     * Int its last method gives */
    {
        int dd = 0;
        bool bin = false, cmp = false;
        for (const char *d = a; d < b; d++) {
            if (*d == '"') { d = skipQuote(d, b); continue; }
            if (*d == '(' || *d == '[') dd++;
            else if (*d == ')' || *d == ']') dd--;
            else if (dd == 0 && d > a && d[-1] == ' ' && d + 1 < b && strchr("+-*/%<>=!&|", *d)) {
                if (strchr("<>=!&|", *d)) cmp = true;
                else bin = true;
            }
        }
        if (cmp) return SC_K_BOOL;
        if (bin) {
            for (const char *d = a; d + 2 < b; d++) {
                if (*d == '"') return SC_K_TEXT;
                if (startsWith(d, b, "toDouble") || startsWith(d, b, "1.0") || startsWith(d, b, "parse_float"))
                    return SC_K_REAL;
            }
            return SC_K_UNKNOWN;
        }
    }
    /* the last method: `line.split(",")`, `parts(0).trim`, `xs.length` */
    const char *e = b;
    if (e[-1] == ')') {
        int dd = 0;
        while (e > a) {
            e--;
            if (*e == ')') dd++;
            else if (*e == '(' && --dd == 0) break;
        }
    }
    const char *m = e;
    while (m > a && wordCh(m[-1])) m--;
    if (m > a && m[-1] == '.') {
        if (spanIs(m, e, "split")) return SC_K_TEXTLIST;
        if (spanIs(m, e, "trim") || spanIs(m, e, "toLowerCase") || spanIs(m, e, "toUpperCase") ||
            spanIs(m, e, "mkString") || spanIs(m, e, "toString"))
            return SC_K_TEXT;
        if (spanIs(m, e, "length") || spanIs(m, e, "size") || spanIs(m, e, "toInt") || spanIs(m, e, "count"))
            return SC_K_INT;
        if (spanIs(m, e, "toDouble")) return SC_K_REAL;
        if (spanIs(m, e, "toList") || spanIs(m, e, "sorted") || spanIs(m, e, "reverse") || spanIs(m, e, "sortBy") ||
            spanIs(m, e, "filter") || spanIs(m, e, "map") || spanIs(m, e, "keys"))
            return SC_K_LIST;
    }
    /* `name`, `name(i)` and `name[i]` */
    const char *we = wordEnd(q, b);
    if (we > q && !isdigit((unsigned char)*q)) {
        ValKind k = kindOfName(src, q, (size_t)(we - q), depth + 1);
        if (we == b) return k;
        if ((*we == '(' || *we == '[') && matchClose(we, b) == b - 1) {
            if (k == SC_K_TEXTLIST || k == SC_K_TEXT) return SC_K_TEXT;
            if (k == SC_K_MAP) return SC_K_UNKNOWN;
        }
    }
    for (const char *d = a; d + 4 < b; d++)
        if (strncmp(d, "* 1.0", 5) == 0 || strncmp(d, ".toDouble", 9) == 0) return SC_K_REAL;
    return SC_K_UNKNOWN;
}

static bool isRecordName(const char *src, const char *w, size_t wl) {
    int n = lineCount(src);
    for (int l = 1; l <= n; l++) {
        const char *a, *b;
        if (!lineCode(src, l, &a, &b)) continue;
        const char *s = NULL;
        if (startsWith(a, b, "case class ")) s = a + 11;
        else if (startsWith(a, b, "final case class ")) s = a + 17;
        else if (startsWith(a, b, "type ")) s = a + 5;
        if (s && nameAt(skipSp(s, b), b, w, wl)) return true;
    }
    return false;
}

/* ---- Scala's types ---- */

static bool xlType(const char *src, ScBuf *o, const char *a, const char *b) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    while (startsWith(a, b, "scala.") || startsWith(a, b, "collection.") || startsWith(a, b, "mutable.") ||
           startsWith(a, b, "immutable."))
        a = strchr(a, '.') + 1;
    if (a >= b) return false;
    if (*a == '(') {
        const char *e = matchClose(a, b), *pa[6], *pb[6];
        int n = e == b - 1 ? splitArgs(a + 1, e, pa, pb, 6) : -1;
        if (n < 2) return false;
        bput(o, "(");
        for (int i = 0; i < n; i++) {
            if (i) bput(o, ", ");
            if (!xlType(src, o, pa[i], pb[i])) return false;
        }
        bput(o, ")");
        return o->ok;
    }
    const char *we = wordEnd(a, b);
    if (we == a) return false;
    if (we + 2 <= b && we[0] == '[' && we[1] == ']') {
        /* Aether's `Int[]` already */
        if (!xlType(src, o, a, we)) return false;
        bput(o, "[]");
        return we + 2 == b && o->ok;
    }
    if (we == b) {
        static const char *const kMap[][2] = {
            { "String", "Text" }, { "Char", "Text" }, { "Int", "Int" }, { "Long", "Int" }, { "Short", "Int" },
            { "Byte", "Int" }, { "Double", "Real" }, { "Float", "Real" }, { "BigDecimal", "Real" },
            { "Boolean", "Bool" }, { "Unit", "Void" }, { "Text", "Text" }, { "Real", "Real" }, { "Bool", "Bool" },
            { "Void", "Void" },
        };
        for (size_t i = 0; i < sizeof(kMap) / sizeof(kMap[0]); i++)
            if (spanIs(a, b, kMap[i][0])) { bput(o, kMap[i][1]); return o->ok; }
        if (isRecordName(src, a, (size_t)(b - a))) { bputn(o, a, (size_t)(b - a)); return o->ok; }
        return false;
    }
    if (*we != '[') return false;
    const char *e = matchClose(we, b), *pa[3], *pb[3];
    if (e != b - 1) return false;
    int n = splitArgs(we + 1, e, pa, pb, 3);
    static const char *const kLists[] = { "List", "Seq", "Array", "Vector", "IndexedSeq", "ListBuffer",
                                          "ArrayBuffer", "Iterable" };
    for (size_t i = 0; i < sizeof(kLists) / sizeof(kLists[0]); i++)
        if (spanIs(a, we, kLists[i]) && n == 1) {
            if (!xlType(src, o, pa[0], pb[0])) return false;
            bput(o, "[]");
            return o->ok;
        }
    if ((spanIs(a, we, "Map") || spanIs(a, we, "HashMap") || spanIs(a, we, "LinkedHashMap")) && n == 2) {
        char k[40];
        ScBuf kb;
        binit(&kb, k, sizeof(k));
        if (!xlType(src, &kb, pa[0], pb[0]) || strcmp(k, "Text") != 0) return false;
        bput(o, "Map[Text, ");
        if (!xlType(src, o, pa[1], pb[1])) return false;
        bput(o, "]");
        return o->ok;
    }
    return false;
}

/* ---- the tuple a `map { case ... => ... (a, b, c) }` builds: a record ---- */

typedef struct {
    bool found;
    char rec[32];       /* Stat */
    char list[40];      /* stats */
    char src[40];       /* readings */
    char key[24], val[24]; /* `case (k, vs)` */
    char valType[48];   /* the map's value type, Int[] */
    int nf;
    char field[6][24];  /* k, count, avg */
    char ftype[6][32];  /* Text, Int, Real */
    char fexpr[6][80];  /* k, length(vs), avg */
    int line0, line1;   /* the block */
} ScTuple;

static bool xlExpr(const char *src, ScBuf *o, const char *a, const char *b);

static void findTuple(const char *src, ScTuple *t) {
    memset(t, 0, sizeof(*t));
    int n = lineCount(src);
    for (int l = 1; l <= n && !t->found; l++) {
        const char *a, *b;
        if (!lineCode(src, l, &a, &b) || a >= b) continue;
        const char *s = NULL;
        if (startsWord(a, b, "val") || startsWord(a, b, "var") || startsWord(a, b, "let")) s = skipSp(a + 3, b);
        if (!s) continue;
        const char *ne = wordEnd(s, b);
        const char *eq = skipSp(ne, b);
        if (eq < b && *eq == ':') {
            while (eq < b && *eq != '=') eq++;
        }
        if (ne == s || eq >= b || *eq != '=') continue;
        const char *x = skipSp(eq + 1, b);
        const char *xe = wordEnd(x, b);
        if (xe == x || !startsWith(xe, b, ".map { case (") || !endsWith(a, b, "=>")) continue;
        const char *pa = strchr(xe, '('), *pe = matchClose(pa, b);
        const char *ps[3], *pz[3];
        if (!pe || splitArgs(pa + 1, pe, ps, pz, 3) != 2) continue;
        int close = blockClose(src, l, indentOf(lineAt(src, l)));
        if (close <= l + 1) continue;
        /* the tuple: the block's last line before its `}` */
        const char *ta, *tb;
        if (!lineCode(src, close - 1, &ta, &tb) || ta >= tb || *ta != '(' || matchClose(ta, tb) != tb - 1) continue;
        const char *ea[6], *eb[6];
        int nf = splitArgs(ta + 1, tb - 1, ea, eb, 6);
        if (nf < 2) continue;
        snprintf(t->list, sizeof(t->list), "%.*s", (int)(ne - s), s);
        snprintf(t->src, sizeof(t->src), "%.*s", (int)(xe - x), x);
        snprintf(t->key, sizeof(t->key), "%.*s", (int)(pz[0] - ps[0]), ps[0]);
        snprintf(t->val, sizeof(t->val), "%.*s", (int)(pz[1] - ps[1]), ps[1]);
        /* the map's value type from its declaration */
        Decl md = declOf(src, x, (size_t)(xe - x));
        ScBuf vb;
        binit(&vb, t->valType, sizeof(t->valType));
        if (md.kind == SC_D_VAL) {
            const char *ty = NULL, *tyEnd = NULL;
            if (md.ta && md.tb > md.ta) {
                ty = md.ta;
                tyEnd = md.tb;
            } else {
                const char *q = md.ia;
                while (startsWith(q, md.ib, "mutable.") || startsWith(q, md.ib, "collection.")) q = strchr(q, '.') + 1;
                if (startsWith(q, md.ib, "Map[") || startsWith(q, md.ib, "HashMap[")) {
                    ty = q;
                    const char *br = strchr(q, '[');
                    tyEnd = matchClose(br, md.ib);
                    if (tyEnd) tyEnd++;
                }
            }
            char mt[64];
            ScBuf mb;
            binit(&mb, mt, sizeof(mt));
            if (ty && tyEnd && xlType(src, &mb, ty, tyEnd) && strncmp(mt, "Map[Text, ", 10) == 0) {
                size_t ml = strlen(mt);
                bputn(&vb, mt + 10, ml - 11);
            }
        }
        if (!vb.ok) t->valType[0] = '\0';
        char base[40];
        snprintf(base, sizeof(base), "%s", t->list);
        size_t bl = strlen(base);
        if (bl > 1 && base[bl - 1] == 's') base[bl - 1] = '\0';
        base[0] = (char)toupper((unsigned char)base[0]);
        snprintf(t->rec, sizeof(t->rec), "%s", isRecordName(src, base, strlen(base)) ? "Row" : base);
        t->nf = nf;
        for (int i = 0; i < nf; i++) {
            const char *fa = ea[i], *fb = eb[i];
            const char *fe = wordEnd(fa, fb);
            char *fn = t->field[i], *ft = t->ftype[i];
            ScBuf xb;
            binit(&xb, t->fexpr[i], sizeof(t->fexpr[i]));
            if (!xlExpr(src, &xb, fa, fb)) snprintf(t->fexpr[i], sizeof(t->fexpr[i]), "...");
            if (fe == fb) {
                snprintf(fn, 24, "%.*s", (int)(fb - fa), fa);
                if (spanIs(fa, fb, t->key)) snprintf(ft, 32, "Text");
                else if (spanIs(fa, fb, t->val)) snprintf(ft, 32, "%s", t->valType[0] ? t->valType : "...");
                else {
                    /* a `val` in the block */
                    ft[0] = '\0';
                    for (int bl2 = l + 1; bl2 < close - 1 && !ft[0]; bl2++) {
                        const char *va, *vb2;
                        if (!lineCode(src, bl2, &va, &vb2) || !startsWord(va, vb2, "val")) continue;
                        const char *vn = skipSp(va + 3, vb2);
                        if (!nameAt(vn, vb2, fa, (size_t)(fb - fa))) continue;
                        const char *ve = strchr(vn, '=');
                        ValKind k = ve && ve < vb2 ? kindOfExpr(src, ve + 1, vb2, 0) : SC_K_UNKNOWN;
                        snprintf(ft, 32, "%s", k == SC_K_REAL ? "Real" : k == SC_K_INT ? "Int" : k == SC_K_TEXT ? "Text" : "");
                    }
                    if (!ft[0]) snprintf(ft, 32, "...");
                }
            } else if (endsWith(fa, fb, ".length") || endsWith(fa, fb, ".size")) {
                snprintf(fn, 24, "count");
                snprintf(ft, 32, "Int");
            } else if (endsWith(fa, fb, ".sum")) {
                snprintf(fn, 24, "total");
                snprintf(ft, 32, "Int");
            } else {
                snprintf(fn, 24, "f%d", i + 1);
                snprintf(ft, 32, "...");
            }
            for (int j = 0; j < i; j++)
                if (strcmp(t->field[j], fn) == 0) snprintf(fn, 24, "f%d", i + 1);
        }
        t->line0 = l;
        t->line1 = close;
        t->found = true;
    }
}

typedef struct {
    const char *src;
    ScTuple tup;
    char type[96]; /* the type the last collection constructor gave, or "" */
} ScCtx;

/* A record's fields, in order: for `s._3` and `sortBy(s => -s._3)`. */
typedef struct {
    int nf;
    char rec[32];
    char field[6][24];
    char ftype[6][32];
} ScFields;

/* The fields of the record `r`, declared `type r { a: T; ... }` (Aether's,
 * once a model has written the tuple's record) or `case class r(a: T)`. */
static bool recordFields(const char *src, const char *r, size_t rl, ScFields *f) {
    const char *end = src + strlen(src);
    for (const char *c = src; *c; c++) {
        if (c != src && c[-1] != '\n') continue;
        const char *a = c, *n = NULL, *open = NULL;
        while (*a == ' ' || *a == '\t') a++;
        char sep = ';';
        if (strncmp(a, "type ", 5) == 0) n = a + 5;
        else if (strncmp(a, "case class ", 11) == 0) {
            n = a + 11;
            sep = ',';
        }
        if (!n) continue;
        while (*n == ' ') n++;
        if (strncmp(n, r, rl) != 0 || wordCh(n[rl])) continue;
        open = n + rl;
        while (*open == ' ' || *open == '=') open++;
        if (*open != (sep == ';' ? '{' : '(')) return false;
        const char *close = matchClose(open, end);
        if (!close) return false;
        memset(f, 0, sizeof(*f));
        snprintf(f->rec, sizeof(f->rec), "%.*s", (int)rl, r);
        const char *s = open + 1;
        int depth = 0;
        for (const char *q = open + 1; q <= close; q++) {
            if (q < close && (*q == '[' || *q == '(')) depth++;
            else if (q < close && (*q == ']' || *q == ')')) depth--;
            else if (q == close || (depth == 0 && *q == sep)) {
                const char *x = s, *y = q;
                while (x < y && isspace((unsigned char)*x)) x++;
                while (y > x && isspace((unsigned char)y[-1])) y--;
                if (startsWord(x, y, "val") || startsWord(x, y, "var")) x = skipSp(x + 3, y);
                const char *xe = wordEnd(x, y), *co = skipSp(xe, y);
                if (xe > x && co < y && *co == ':' && f->nf < 6) {
                    snprintf(f->field[f->nf], sizeof(f->field[0]), "%.*s", (int)(xe - x), x);
                    ScBuf tb;
                    binit(&tb, f->ftype[f->nf], sizeof(f->ftype[0]));
                    if (!xlType(src, &tb, co + 1, y)) snprintf(f->ftype[f->nf], sizeof(f->ftype[0]), "...");
                    f->nf++;
                }
                s = q + 1;
            }
        }
        return f->nf > 0;
    }
    return false;
}

/* The fields of the records `w` holds: the tuple list a `map { case ... }`
 * builds, a list declared `R[]` of a record `R`, a list sorted from one of
 * those, one of its elements (`.head`, `maxBy`), or a loop over one. */
static bool fieldsOf(const ScCtx *cx, const char *w, size_t wl, ScFields *f, int depth) {
    if (depth > 4) return false;
    const ScTuple *t = &cx->tup;
    if (t->found && strlen(t->list) == wl && strncmp(t->list, w, wl) == 0) {
        memset(f, 0, sizeof(*f));
        f->nf = t->nf;
        snprintf(f->rec, sizeof(f->rec), "%s", t->rec);
        for (int i = 0; i < t->nf; i++) {
            snprintf(f->field[i], sizeof(f->field[i]), "%s", t->field[i]);
            snprintf(f->ftype[i], sizeof(f->ftype[i]), "%s", t->ftype[i]);
        }
        return true;
    }
    Decl d = declOf(cx->src, w, wl);
    if ((d.kind == SC_D_VAL || d.kind == SC_D_PARAM) && d.ta && d.tb > d.ta) {
        const char *ta = d.ta, *tb = d.tb;
        if (endsWith(ta, tb, "[]")) tb -= 2;
        else if ((startsWith(ta, tb, "List[") || startsWith(ta, tb, "Seq[") || startsWith(ta, tb, "Array[")) &&
                 tb[-1] == ']') {
            ta = strchr(ta, '[') + 1;
            tb--;
        }
        return wordEnd(ta, tb) == tb && tb > ta && isRecordName(cx->src, ta, (size_t)(tb - ta)) &&
               recordFields(cx->src, ta, (size_t)(tb - ta), f);
    }
    if (d.kind == SC_D_VAL || d.kind == SC_D_FOR) {
        const char *q = d.ia, *qe = wordEnd(q, d.ib);
        return qe > q && fieldsOf(cx, q, (size_t)(qe - q), f, depth + 1);
    }
    return false;
}

/* ---- Scala's expressions ---- */

static PSCAL_THREAD_LOCAL ScCtx *g_cx;

static const char *operandEnd(const char *c, const char *b) {
    const char *q = c;
    if (q >= b) return NULL;
    if (*q == '"') q = skipQuote(q, b) + 1;
    else if (q + 1 < b && (*q == 's' || *q == 'f') && q[1] == '"') q = skipQuote(q + 1, b) + 1;
    else if (*q == '\'') {
        if (q + 2 < b && q[2] == '\'') q += 3;
        else return NULL;
    } else if (*q == '(' || *q == '[') {
        const char *e = matchClose(q, b);
        if (!e) return NULL;
        q = e + 1;
    } else if (wordCh(*q)) {
        if (isdigit((unsigned char)*q)) {
            while (q < b && (isdigit((unsigned char)*q) || (*q == '.' && q + 1 < b && isdigit((unsigned char)q[1]))))
                q++;
        } else
            q = wordEnd(q, b);
    } else
        return NULL;
    for (;;) {
        if (q + 1 < b && *q == '.' && wordCh(q[1])) {
            q = wordEnd(q + 1, b);
            continue;
        }
        if (q < b && (*q == '(' || *q == '[')) {
            const char *e = matchClose(q, b);
            if (!e) return NULL;
            q = e + 1;
            continue;
        }
        break;
    }
    return q;
}

static bool xlArgs(const char *src, ScBuf *o, const char *a, const char *b, const char *sep) {
    const char *pa[12], *pb[12];
    int n = splitArgs(a, b, pa, pb, 12);
    if (n < 0) return false;
    for (int i = 0; i < n; i++) {
        if (i) bput(o, sep);
        if (!xlExpr(src, o, pa[i], pb[i])) return false;
    }
    return o->ok;
}

static ValKind literalsKind(const char *a, const char *b) {
    const char *pa[64], *pb[64];
    int n = splitArgs(a, b, pa, pb, 64);
    if (n <= 0) return SC_K_UNKNOWN;
    ValKind k = SC_K_UNKNOWN;
    for (int i = 0; i < n; i++) {
        ValKind ki = *pa[i] == '"' ? SC_K_TEXT : isdigit((unsigned char)*pa[i]) || *pa[i] == '-' ? SC_K_INT : SC_K_UNKNOWN;
        if (ki == SC_K_INT)
            for (const char *d = pa[i]; d < pb[i]; d++) if (*d == '.') ki = SC_K_REAL;
        if (ki == SC_K_UNKNOWN || (i && ki != k)) return SC_K_UNKNOWN;
        k = ki;
    }
    return k;
}

static bool xlOperand(const char *src, ScBuf *o, const char *a, const char *b, bool first) {
    char t[700], u[700];
    ScBuf tb;
    binit(&tb, t, sizeof(t));
    const char *c = a;
    ScCtx *cx = g_cx;
    if (*c == '"') {
        const char *e = skipQuote(c, b);
        bputn(&tb, c, (size_t)(e + 1 - c));
        c = e + 1;
    } else if (*c == '\'') {
        if (c + 2 >= b || c[2] != '\'' || c[1] == '"') return false;
        bfmt(&tb, "\"%c\"", c[1]);
        c += 3;
    } else if (*c == '(') {
        const char *e = matchClose(c, b);
        if (!e) return false;
        bput(&tb, "(");
        if (!xlArgs(src, &tb, c + 1, e, ", ")) return false;
        bput(&tb, ")");
        c = e + 1;
    } else if (isdigit((unsigned char)*c)) {
        const char *e = c;
        while (e < b && (isdigit((unsigned char)*e) || (*e == '.' && e + 1 < b && isdigit((unsigned char)e[1])))) e++;
        if (e < b && isalpha((unsigned char)*e)) return false; /* `5L`, `2.5f` */
        bputn(&tb, c, (size_t)(e - c));
        c = e;
    } else if (wordCh(*c)) {
        const char *w = c, *we = wordEnd(c, b);
        while ((spanIs(w, we, "scala") || spanIs(w, we, "collection") || spanIs(w, we, "mutable") ||
                spanIs(w, we, "immutable")) &&
               we < b && *we == '.') {
            w = we + 1;
            we = wordEnd(w, b);
        }
        static const char *const kLists[] = { "List", "Seq", "Vector", "Array", "ListBuffer", "ArrayBuffer",
                                              "IndexedSeq" };
        bool isList = false, isMap = spanIs(w, we, "Map") || spanIs(w, we, "HashMap") ||
                                     spanIs(w, we, "LinkedHashMap");
        for (size_t i = 0; i < sizeof(kLists) / sizeof(kLists[0]); i++)
            if (spanIs(w, we, kLists[i])) isList = true;
        if (spanIs(w, we, "Nil")) {
            bput(&tb, "[]");
            c = we;
        } else if (isList || isMap) {
            const char *q = we;
            char ty[96] = "";
            if (q < b && *q == '[') {
                const char *e = matchClose(q, b);
                if (!e) return false;
                ScBuf yb;
                binit(&yb, ty, sizeof(ty));
                if (isList) {
                    if (!xlType(src, &yb, q + 1, e)) return false;
                    bput(&yb, "[]");
                } else {
                    char whole[120];
                    snprintf(whole, sizeof(whole), "Map[%.*s]", (int)(e - q - 1), q + 1);
                    if (!xlType(src, &yb, whole, whole + strlen(whole))) return false;
                }
                if (!yb.ok) return false;
                q = e + 1;
            }
            if (startsWith(q, b, ".empty")) {
                bput(&tb, isList ? "[]" : "{}");
                c = q + 6;
                if (c + 1 < b && c[0] == '(' && c[1] == ')') c += 2;
            } else if (q < b && *q == '(') {
                const char *e = matchClose(q, b);
                if (!e) return false;
                const char *x = q + 1, *y = e;
                trim(&x, &y);
                if (x == y) bput(&tb, isList ? "[]" : "{}");
                else if (isList) {
                    bput(&tb, "[");
                    if (!xlArgs(src, &tb, q + 1, e, ", ")) return false;
                    bput(&tb, "]");
                    if (!ty[0]) {
                        ValKind k = literalsKind(q + 1, e);
                        snprintf(ty, sizeof(ty), "%s", k == SC_K_TEXT ? "Text[]" : k == SC_K_INT ? "Int[]" : k == SC_K_REAL ? "Real[]" : "");
                    }
                } else {
                    /* `Map("a" -> 1)` */
                    const char *pa[16], *pb[16];
                    int n = splitArgs(q + 1, e, pa, pb, 16);
                    if (n <= 0) return false;
                    bput(&tb, "{");
                    for (int i = 0; i < n; i++) {
                        const char *ar = strstr(pa[i], "->");
                        if (!ar || ar >= pb[i]) return false;
                        if (i) bput(&tb, ", ");
                        if (!xlExpr(src, &tb, pa[i], ar)) return false;
                        bput(&tb, ": ");
                        if (!xlExpr(src, &tb, ar + 2, pb[i])) return false;
                    }
                    bput(&tb, "}");
                }
                c = e + 1;
            } else
                return false;
            if (cx && ty[0]) snprintf(cx->type, sizeof(cx->type), "%s", ty);
        } else if (spanIs(w, we, "true") || spanIs(w, we, "false")) {
            bputn(&tb, w, (size_t)(we - w));
            c = we;
        } else if (spanIs(w, we, "if") || spanIs(w, we, "new") || spanIs(w, we, "match") || spanIs(w, we, "println") ||
                   spanIs(w, we, "print") || spanIs(w, we, "return") || spanIs(w, we, "yield") ||
                   spanIs(w, we, "_") || spanIs(w, we, "None") || spanIs(w, we, "Some")) {
            return false;
        } else if (we < b && *we == '(') {
            const char *e = matchClose(we, b);
            if (!e) return false;
            ValKind k = kindOfName(src, w, (size_t)(we - w), 0);
            const char *pa[12], *pb[12];
            int n = splitArgs(we + 1, e, pa, pb, 12);
            bputn(&tb, w, (size_t)(we - w));
            if ((k == SC_K_TEXTLIST || k == SC_K_LIST || k == SC_K_MAP || k == SC_K_TEXT) && n == 1) {
                bput(&tb, "[");
                if (!xlExpr(src, &tb, pa[0], pb[0])) return false;
                bput(&tb, "]");
            } else if (isRecordName(src, w, (size_t)(we - w))) {
                return false; /* `Reading(a, b)`: told on its own line */
            } else {
                bput(&tb, "(");
                if (!xlArgs(src, &tb, we + 1, e, ", ")) return false;
                bput(&tb, ")");
            }
            c = e + 1;
        } else {
            bputn(&tb, w, (size_t)(we - w));
            c = we;
        }
    } else
        return false;
    /* the postfixes */
    while (c < b) {
        /* Aether's own tuple slot, `v.0` */
        if (*c == '.' && c + 1 < b && isdigit((unsigned char)c[1])) {
            const char *e = c + 1;
            while (e < b && isdigit((unsigned char)*e)) e++;
            bputn(&tb, c, (size_t)(e - c));
            c = e;
            continue;
        }
        if (*c == '.' && c + 2 < b && c[1] == '_' && isdigit((unsigned char)c[2])) {
            int idx = c[2] - '0';
            const char *e = c + 3;
            const char *base = a, *baseEnd = wordEnd(a, b);
            ScFields fl;
            if (cx && baseEnd == c && fieldsOf(cx, base, (size_t)(baseEnd - base), &fl, 0) && idx >= 1 && idx <= fl.nf)
                bfmt(&tb, ".%s", fl.field[idx - 1]);
            else
                return false;
            c = e;
            continue;
        }
        if (*c == '.' && c + 1 < b && wordCh(c[1])) {
            const char *m = c + 1, *me = wordEnd(m, b), *aa = NULL, *ab = NULL, *after = me;
            if (me < b && *me == '(') {
                const char *e = matchClose(me, b);
                if (!e) return false;
                aa = me + 1;
                ab = e;
                after = e + 1;
            }
            const char *pa[4], *pb[4];
            int n = aa ? splitArgs(aa, ab, pa, pb, 4) : 0;
            ValKind k = kindOfExpr(src, a, c, 0);
            ScBuf ub;
            binit(&ub, u, sizeof(u));
            if ((spanIs(m, me, "length") || spanIs(m, me, "size")) && n == 0) bfmt(&ub, "length(%s)", t);
            else if (spanIs(m, me, "sum") && n == 0) bfmt(&ub, "sum(%s)", t);
            else if (spanIs(m, me, "max") && n == 0) bfmt(&ub, "max_of(%s)", t);
            else if (spanIs(m, me, "min") && n == 0) bfmt(&ub, "min_of(%s)", t);
            else if ((spanIs(m, me, "toDouble") || spanIs(m, me, "toFloat")) && n == 0) {
                if (k == SC_K_TEXT) bfmt(&ub, "parse_float(%s)", t);
                else if (first) bfmt(&ub, "%s * 1.0", t);
                else bfmt(&ub, "(%s * 1.0)", t);
            } else if ((spanIs(m, me, "toInt") || spanIs(m, me, "toLong")) && n == 0) {
                if (k == SC_K_REAL) bfmt(&ub, "int(%s)", t);
                else if (k == SC_K_TEXT) bfmt(&ub, "parse_int(%s)", t);
                else return false;
            } else if (spanIs(m, me, "getOrElse") && n == 2) {
                bfmt(&ub, "get(%s, ", t);
                if (!xlExpr(src, &ub, pa[0], pb[0])) return false;
                bput(&ub, ", ");
                if (!xlExpr(src, &ub, pa[1], pb[1])) return false;
                bput(&ub, ")");
            } else if (spanIs(m, me, "split") && n == 1) {
                bfmt(&ub, "split(%s, ", t);
                if (!xlExpr(src, &ub, pa[0], pb[0])) return false;
                bput(&ub, ")");
            } else if (spanIs(m, me, "contains") && n == 1) {
                bfmt(&ub, "%s(%s, ", k == SC_K_MAP ? "has" : "contains", t);
                if (!xlExpr(src, &ub, pa[0], pb[0])) return false;
                bput(&ub, ")");
            } else if (spanIs(m, me, "mkString") && n == 1) {
                bfmt(&ub, "join(%s, ", t);
                if (!xlExpr(src, &ub, pa[0], pb[0])) return false;
                bput(&ub, ")");
            } else if (spanIs(m, me, "trim") && n == 0) bfmt(&ub, "trim(%s)", t);
            else if (spanIs(m, me, "toLowerCase") && n == 0) bfmt(&ub, "lower(%s)", t);
            else if (spanIs(m, me, "toUpperCase") && n == 0) bfmt(&ub, "upper(%s)", t);
            else if ((spanIs(m, me, "keys") || spanIs(m, me, "keySet")) && n == 0) bfmt(&ub, "keys(%s)", t);
            else if (spanIs(m, me, "values") && n == 0) bfmt(&ub, "values(%s)", t);
            else if (spanIs(m, me, "sorted") && n == 0) bfmt(&ub, "sorted(%s)", t);
            else if (spanIs(m, me, "reverse") && n == 0) {
                if (strncmp(t, "sorted(", 7) == 0) bfmt(&ub, "sorted_desc(%s", t + 7);
                else bfmt(&ub, "reversed(%s)", t);
            } else if ((spanIs(m, me, "head") || spanIs(m, me, "last")) && n == 0 && wordEnd(t, t + strlen(t)) == t + strlen(t)) {
                if (spanIs(m, me, "head")) bfmt(&ub, "%s[0]", t);
                else bfmt(&ub, "%s[length(%s) - 1]", t, t);
            } else if ((spanIs(m, me, "toList") || spanIs(m, me, "toSeq") || spanIs(m, me, "toVector") ||
                        spanIs(m, me, "toArray") || spanIs(m, me, "toIndexedSeq")) &&
                       n == 0)
                bput(&ub, t);
            else
                return false;
            if (!ub.ok) return false;
            binit(&tb, t, sizeof(t));
            bput(&tb, u);
            c = after;
            continue;
        }
        if (*c == '(') {
            /* `m(k)(0)`, an index of an index */
            const char *e = matchClose(c, b);
            if (!e) return false;
            bput(&tb, "[");
            if (!xlExpr(src, &tb, c + 1, e)) return false;
            bput(&tb, "]");
            c = e + 1;
            continue;
        }
        return false;
    }
    if (!tb.ok) return false;
    bput(o, t);
    return o->ok;
}

/* `expr` as Aether writes it, or false. */
static bool xlExpr(const char *src, ScBuf *o, const char *a, const char *b) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    bool first = true;
    const char *c = a;
    while (c < b) {
        if (*c == ' ' || *c == '\t') {
            bputn(o, c, 1);
            c++;
            continue;
        }
        if (c[0] == ':' && c + 1 < b && c[1] == '+') {
            /* `xs :+ v` is `xs + [v]` */
            const char *v = skipSp(c + 2, b), *e = operandEnd(v, b);
            if (!e) return false;
            bput(o, "+ [");
            if (!xlOperand(src, o, v, e, false)) return false;
            bput(o, "]");
            c = e;
            first = false;
            continue;
        }
        if (c[0] == '=' && c + 1 < b && c[1] == '>') return false;
        if (strchr("+-*/%<>=!&|", *c)) {
            bputn(o, c, 1);
            c++;
            continue;
        }
        const char *e = operandEnd(c, b);
        if (!e) return false;
        if (!xlOperand(src, o, c, e, first)) return false;
        first = false;
        c = e;
    }
    return o->ok;
}

/* ---- the note on the other Scala lines ---- */

enum {
    SR_VAL = 1 << 0, SR_TYPE = 1 << 1, SR_LIST = 1 << 2, SR_MAP = 1 << 3, SR_INDEX = 1 << 4, SR_FOR = 1 << 5,
    SR_GETORELSE = 1 << 6, SR_APPEND = 1 << 7, SR_MATCH = 1 << 8, SR_LAMBDA = 1 << 9, SR_TUPLE = 1 << 10,
    SR_SORT = 1 << 11, SR_METHOD = 1 << 12, SR_INTERP = 1 << 13, SR_PRINT = 1 << 14, SR_DEF = 1 << 15,
    SR_CASECLASS = 1 << 16, SR_OBJECT = 1 << 17, SR_IMPORT = 1 << 18, SR_UNTIL = 1 << 19, SR_FORMAT = 1 << 20,
    SR_MAIN = 1 << 21, SR_OPTION = 1 << 22,
};

static unsigned scFormsOf(const char *src, const char *a, const char *b) {
    unsigned f = 0;
    if (startsWord(a, b, "val") || startsWord(a, b, "var") || startsWith(a, b, "lazy val ")) f |= SR_VAL;
    if (startsWith(a, b, "def main(")) f |= SR_MAIN;
    else if (startsWord(a, b, "def")) f |= SR_DEF;
    if (startsWith(a, b, "case class ") || startsWith(a, b, "final case class ")) f |= SR_CASECLASS;
    else if (startsWord(a, b, "case") && strstr(a, "=>") && strstr(a, "=>") < b) f |= SR_MATCH;
    if (startsWord(a, b, "object")) f |= SR_OBJECT;
    if (startsWord(a, b, "import")) f |= SR_IMPORT;
    if (endsWith(a, b, " match {")) f |= SR_MATCH;
    bool inFx = strstr(a, "fx {") && strstr(a, "fx {") < b;
    if (!inFx && (startsWith(a, b, "println(") || startsWith(a, b, "print("))) f |= SR_PRINT;
    bool isFor = startsWord(a, b, "for");
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            if (interpAt(a, c, b)) {
                f |= SR_INTERP;
                if (c[-1] == 'f') f |= SR_FORMAT;
            }
            c = skipQuote(c, b);
            continue;
        }
        bool ws = c == a || !(wordCh(c[-1]) || c[-1] == '.');
        if (isFor && c[0] == '<' && c + 1 < b && c[1] == '-') f |= SR_FOR;
        else if (isFor && (startsWord(c, b, "until") || startsWord(c, b, "to")) && ws) f |= SR_UNTIL;
        else if (c[0] == '=' && c + 1 < b && c[1] == '>') {
            if (!(f & SR_MATCH) || strstr(a, "{ case")) f |= SR_LAMBDA;
        } else if (c[0] == ':' && c + 1 < b && c[1] == '+') f |= SR_APPEND;
        else if (startsWith(c, b, ".getOrElse(")) f |= SR_GETORELSE;
        else if (startsWord(c, b, ".toIntOption") || startsWord(c, b, ".toDoubleOption")) f |= SR_OPTION;
        else if (c[0] == '.' && c + 2 < b && c[1] == '_' && isdigit((unsigned char)c[2])) f |= SR_TUPLE;
        else if (startsWith(c, b, ".sortBy(") || startsWith(c, b, ".sortWith(") || startsWith(c, b, ".maxBy(") ||
                 startsWith(c, b, ".minBy("))
            f |= SR_SORT;
        else if (c[0] == '.' && (startsWord(c + 1, b, "sum") || startsWord(c + 1, b, "size") ||
                                 startsWord(c + 1, b, "toDouble") || startsWord(c + 1, b, "toInt") ||
                                 startsWord(c + 1, b, "head") ||
                                 startsWord(c + 1, b, "isEmpty") || startsWord(c + 1, b, "nonEmpty") ||
                                 startsWord(c + 1, b, "mkString") || startsWord(c + 1, b, "toList") ||
                                 startsWord(c + 1, b, "last") || startsWord(c + 1, b, "max") ||
                                 startsWord(c + 1, b, "min") || startsWord(c + 1, b, "reverse") ||
                                 startsWord(c + 1, b, "sorted")))
            f |= SR_METHOD;
        else if (ws && (startsWith(c, b, "List(") || startsWith(c, b, "Seq(") || startsWith(c, b, "Vector(") ||
                        startsWith(c, b, "Array(") || startsWord(c, b, "Nil") || startsWith(c, b, "ListBuffer")))
            f |= SR_LIST;
        else if (ws && (startsWith(c, b, "mutable.Map") || startsWith(c, b, "Map(") || startsWith(c, b, "HashMap") ||
                        (startsWith(c, b, "Map[") && strstr(c, "()") && strstr(c, "()") < b)))
            f |= SR_MAP;
        else if (ws && (startsWord(c, b, "String") || startsWord(c, b, "Double") || startsWord(c, b, "Boolean") ||
                        startsWord(c, b, "Unit") || startsWith(c, b, "List[") || startsWith(c, b, "Array[") ||
                        startsWith(c, b, "Seq[")))
            f |= SR_TYPE;
        else if (ws && wordCh(*c) && !isdigit((unsigned char)*c)) {
            const char *we = wordEnd(c, b);
            if (we < b && *we == '(') {
                ValKind k = kindOfName(src, c, (size_t)(we - c), 0);
                if (k == SC_K_TEXTLIST || k == SC_K_LIST || k == SC_K_MAP) f |= SR_INDEX;
            }
            c = we - 1;
        }
    }
    return f;
}

/* The Aether form of each Scala form in `forms`, the short and common first. */
static int formItems(unsigned forms, const char **items) {
    int ni = 0;
    if (forms & SR_IMPORT) items[ni++] = "`import` lines go";
    if (forms & SR_OBJECT) items[ni++] = "`object Main {` goes, with its `}`";
    if (forms & SR_MAIN) items[ni++] = "`def main(args: Array[String]): Unit = {` is `fn main() -> Void {`";
    if (forms & SR_CASECLASS) items[ni++] = "`case class R(a: String)` is `type R { a: Text; }`, made with `new R { a: x }`";
    if (forms & SR_DEF) items[ni++] = "`def f(a: String): Int = {` is `fn f(a: Text) -> Int {`, with `ret` for its value";
    if (forms & SR_VAL) items[ni++] = "`val` and `var` are `let`, with the type for a list or a map";
    if (forms & SR_TYPE) items[ni++] = "`String` is `Text`, `Double` is `Real`, `List[Int]` is `Int[]`";
    if (forms & SR_LIST) items[ni++] = "`List(a, b)` is `[a, b]`, and `Nil` is `[]`";
    if (forms & SR_MAP) items[ni++] = "`mutable.Map[String, Int]()` is `{}`, typed `Map[Text, Int]`";
    if (forms & SR_INDEX) items[ni++] = "`xs(i)` is `xs[i]`";
    if (forms & SR_FOR) items[ni++] = forms & SR_UNTIL ? "`for (x <- xs) {` is `loop x in xs {`, and `0 until n` is `0..n`"
                                                       : "`for (x <- xs) {` is `loop x in xs {`";
    if (forms & SR_GETORELSE) items[ni++] = "`m.getOrElse(k, d)` is `get(m, k, d)`";
    if (forms & SR_APPEND) items[ni++] = "`xs :+ v` is `xs + [v]`";
    if (forms & SR_METHOD) items[ni++] = "`xs.sum` is `sum(xs)`, `xs.size` is `length(xs)`, `n.toDouble` is `n * 1.0`, `xs.head` is `xs[0]`";
    if ((forms & SR_PRINT) && (forms & SR_INTERP))
        items[ni++] = forms & SR_FORMAT ? "`println(s\"a $x\")` is `fx { println(\"a \", x); }`, and `$x%.1f` is `format_float(x, 1)`"
                                        : "`println(s\"a $x\")` is `fx { println(\"a \", x); }`";
    else if (forms & SR_PRINT) items[ni++] = "`println(a)` is `fx { println(a); }`";
    if (forms & SR_OPTION)
        items[ni++] = "`s.toIntOption` is `let (v, ok) = try_parse_int(s);`, and its `match` an `if ok { ... } else { ... }`";
    else if (forms & SR_MATCH) items[ni++] = "`match` is an `if ... else if ... else` chain";
    if (forms & SR_TUPLE) items[ni++] = "a tuple in a list is a record: `s.name` for `s._1`";
    if (forms & SR_LAMBDA) items[ni++] = "no closures: `xs.foreach { x => ... }` is `loop x in xs { ... }`, and a `map` is a loop adding to a new list";
    if (forms & SR_SORT) items[ni++] = "`sortBy` on records is `sorted_by(rs, \"field\")`, `sorted_by_desc` for highest first, the minor key first; `maxBy` is a loop";
    return ni;
}

static void restNote(const char *src, int skipFrom, int skipTo, char *note, size_t n) {
    unsigned forms = 0;
    int count = 0, first = 0, last = 0;
    int nl = lineCount(src);
    for (int l = 1; l <= nl; l++) {
        const char *a, *b;
        if (l >= skipFrom && l <= skipTo) continue;
        if (!lineCode(src, l, &a, &b) || a >= b) continue;
        unsigned f = scFormsOf(src, a, b);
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
    char body[760];
    size_t bu = (size_t)snprintf(body, sizeof(body),
                                 " %d more lines, %d to %d, are still Scala, and the build tells them one at a time: in "
                                 "Aether, ",
                                 count, first, last);
    int shown = 0;
    for (int i = 0; i < ni; i++) {
        size_t il = strlen(items[i]);
        if (bu + 2 + il + 24 > 700 && shown > 0) break;
        bu += (size_t)snprintf(body + bu, sizeof(body) - bu, "%s%s", shown == 0 ? "" : "; ", items[i]);
        shown++;
    }
    if (shown < ni) snprintf(body + bu, sizeof(body) - bu, "; the rest line by line.");
    else snprintf(body + bu, sizeof(body) - bu, ".");
    size_t hl = strlen(note);
    if (hl < n) snprintf(note + hl, n - hl, "%s", body);
}

static const char *withRest(char *hint, size_t n, const char *src, int skipFrom, int skipTo) {
    restNote(src, skipFrom, skipTo, hint, n);
    return hint;
}

/* ---- the line's own hint ---- */

/* `s"a $x (${m._1})"` and `f"$n%d, $avg%.1f"` as println's arguments. */
static bool xlInterp(const char *src, ScBuf *o, const char *q, const char *b) {
    bool fmt = q[-1] == 'f';
    const char *e = skipQuote(q, b);
    if (e >= b) return false;
    const char *seg = q + 1;
    int args = 0;
    for (const char *d = q + 1; d <= e; d++) {
        bool at = d < e && *d == '$' && d + 1 < e && (isalpha((unsigned char)d[1]) || d[1] == '_' || d[1] == '{');
        if (d < e && !at) continue;
        if (d > seg) {
            if (args++) bput(o, ", ");
            bput(o, "\"");
            bputn(o, seg, (size_t)(d - seg));
            bput(o, "\"");
        }
        if (d == e) break;
        const char *xa, *xb;
        if (d[1] == '{') {
            const char *cl = matchClose(d + 1, e);
            if (!cl) return false;
            xa = d + 2;
            xb = cl;
            seg = cl + 1;
        } else {
            xa = d + 1;
            xb = wordEnd(xa, e);
            seg = xb;
        }
        /* `$avg%.1f`, `$n%d`, `$name%s` */
        int prec = -1;
        if (fmt && seg < e && *seg == '%') {
            const char *p = seg + 1;
            if (p < e && *p == '.' && p + 2 < e && isdigit((unsigned char)p[1]) && p[2] == 'f') {
                prec = p[1] - '0';
                seg = p + 3;
            } else if (p < e && (*p == 'd' || *p == 's')) {
                seg = p + 1;
            } else if (p < e && *p == 'f') {
                prec = 6;
                seg = p + 1;
            } else
                return false; /* a width: `%5d` */
        }
        if (args++) bput(o, ", ");
        if (prec >= 0) bput(o, "format_float(");
        if (!xlExpr(src, o, xa, xb)) return false;
        if (prec >= 0) bfmt(o, ", %d)", prec);
        d = seg - 1;
    }
    if (!args) bput(o, "\"\"");
    return o->ok;
}

/* println's argument: an interpolation, `"a" + x + "b"` as separate
 * arguments, or a plain value. */
static bool xlPrintArg(const char *src, ScBuf *o, const char *a, const char *b) {
    trim(&a, &b);
    if (a + 1 < b && (*a == 's' || *a == 'f') && a[1] == '"' && skipQuote(a + 1, b) == b - 1)
        return xlInterp(src, o, a + 1, b);
    /* `"a: " + x`: separate arguments, since Aether's `+` needs two texts */
    const char *pieces[16], *ends[16];
    int np = 0, d = 0;
    bool hasStr = false;
    const char *s = a;
    for (const char *q = a; q <= b; q++) {
        if (q < b && *q == '"') {
            q = skipQuote(q, b);
            continue;
        }
        if (q < b && (*q == '(' || *q == '[')) d++;
        else if (q < b && (*q == ')' || *q == ']')) d--;
        else if (q == b || (d == 0 && *q == '+' && q + 1 < b && q[1] == ' ' && q > a && q[-1] == ' ')) {
            if (np >= 16) return false;
            const char *x = s, *y = q;
            trim(&x, &y);
            if (x < y && *x == '"') hasStr = true;
            pieces[np] = x;
            ends[np] = y;
            np++;
            s = q + 1;
        }
    }
    if (np > 1 && hasStr) {
        for (int i = 0; i < np; i++) {
            if (i) bput(o, ", ");
            if (!xlExpr(src, o, pieces[i], ends[i])) return false;
        }
        return o->ok;
    }
    return xlExpr(src, o, a, b);
}

/* `-s._3`, `s.avg`, `_.name`: one sort key, its field and direction. */
static bool sortKey(const ScFields *fl, const char *a, const char *b, const char *param, size_t pl,
                    char *field, size_t fn, bool *desc) {
    trim(&a, &b);
    *desc = false;
    if (a < b && *a == '-') {
        *desc = true;
        a = skipSp(a + 1, b);
    }
    if (!((size_t)(b - a) > pl && strncmp(a, param, pl) == 0 && a[pl] == '.')) return false;
    const char *f = a + pl + 1;
    if (f < b && *f == '_' && f + 2 == b && isdigit((unsigned char)f[1])) {
        int i = f[1] - '0';
        if (!fl || i < 1 || i > fl->nf) return false;
        snprintf(field, fn, "%s", fl->field[i - 1]);
        return true;
    }
    if (wordEnd(f, b) != b || f == b) return false;
    snprintf(field, fn, "%.*s", (int)(b - f), f);
    return true;
}

/* `xs.sortBy(s => (-s._3, s._1))[.reverse]` as `sorted_by_desc(sorted_by(xs,
 * "k"), "avg")`. */
static bool xlSortBy(const ScFields *fl, ScBuf *o, const char *x, const char *xe, const char *la, const char *lb,
                     bool rev) {
    const char *arrow = NULL;
    for (const char *q = la; q + 1 < lb; q++) if (q[0] == '=' && q[1] == '>') { arrow = q; break; }
    char param[24];
    const char *body, *bodyEnd = lb;
    if (arrow) {
        const char *pa = la, *pb = arrow;
        trim(&pa, &pb);
        if (wordEnd(pa, pb) != pb || pa == pb) return false;
        snprintf(param, sizeof(param), "%.*s", (int)(pb - pa), pa);
        body = arrow + 2;
    } else {
        snprintf(param, sizeof(param), "_");
        body = la;
    }
    trim(&body, &bodyEnd);
    const char *ka[4], *kb[4];
    int nk;
    if (*body == '(' && matchClose(body, bodyEnd) == bodyEnd - 1) nk = splitArgs(body + 1, bodyEnd - 1, ka, kb, 4);
    else {
        ka[0] = body;
        kb[0] = bodyEnd;
        nk = 1;
    }
    if (nk < 1) return false;
    char fields[4][24];
    bool desc[4];
    for (int i = 0; i < nk; i++) {
        if (!sortKey(fl, ka[i], kb[i], param, strlen(param), fields[i], sizeof(fields[i]), &desc[i]))
            return false;
        if (rev) desc[i] = !desc[i];
    }
    /* the minor key first: the sort is stable */
    char expr[300];
    snprintf(expr, sizeof(expr), "%.*s", (int)(xe - x), x);
    for (int i = nk - 1; i >= 0; i--) {
        char next[300];
        snprintf(next, sizeof(next), "sorted_by%s(%s, \"%s\")", desc[i] ? "_desc" : "", expr, fields[i]);
        snprintf(expr, sizeof(expr), "%s", next);
    }
    bput(o, expr);
    return o->ok;
}

/* The `case Some(v) =>` and `case None =>` of the `match` opened on `line`. */
static bool optionCases(const char *src, int line, int close, char *v, size_t vn, int *someLine, int *noneLine) {
    *someLine = *noneLine = 0;
    v[0] = '\0';
    for (int l = line + 1; l < close; l++) {
        const char *a, *b;
        if (!lineCode(src, l, &a, &b)) continue;
        if (startsWith(a, b, "case Some(")) {
            const char *n0 = a + 10, *n1 = wordEnd(n0, b);
            if (n1 == n0 || n1 >= b || *n1 != ')') return false;
            snprintf(v, vn, "%.*s", (int)(n1 - n0), n0);
            *someLine = l;
        } else if (startsWith(a, b, "case None")) *noneLine = l;
    }
    return *someLine && *noneLine;
}

static PSCAL_THREAD_LOCAL char g_scHint[2000];

static const char *scalaHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line <= 0 || !looksLikeScala(src)) return NULL;
    const char *ls = lineAt(src, line), *a, *b;
    if (!ls || !lineCode(src, line, &a, &b) || a >= b) return NULL;
    int ind = indentOf(ls);
    ScCtx cx;
    memset(&cx, 0, sizeof(cx));
    cx.src = src;
    findTuple(src, &cx.tup);
    g_cx = &cx;
    char *hint = g_scHint;
    size_t hn = sizeof(g_scHint);
    char out[900];
    ScBuf o;
    binit(&o, out, sizeof(out));

    /* `import scala.collection.mutable` */
    if (startsWord(a, b, "import")) {
        int last = line;
        for (int l = line + 1;; l++) {
            const char *x, *y;
            if (!lineCode(src, l, &x, &y)) break;
            if (x == y) continue;
            if (!startsWord(x, y, "import")) break;
            last = l;
        }
        if (last > line)
            snprintf(hint, hn, "this is Scala: Aether has its lists, maps and text built in, with no import, so leave "
                     "out lines %d to %d.", line, last);
        else
            snprintf(hint, hn, "this is Scala: Aether has its lists, maps and text built in, with no import, so leave "
                     "out this line.");
        return withRest(hint, hn, src, line, last);
    }
    /* `object Main {` and `object Main extends App {` */
    if (startsWord(a, b, "object") && endsWith(a, b, "{")) {
        int close = blockClose(src, line, ind);
        int mainLine = 0;
        for (int l = line + 1; close && l < close && !mainLine; l++) {
            const char *x, *y;
            if (lineCode(src, l, &x, &y) && startsWith(x, y, "def main(")) mainLine = l;
        }
        bool app = strstr(a, " extends App") && strstr(a, " extends App") < b;
        if (app && close)
            snprintf(hint, hn, "this is Scala: Aether has no `object`, and the program runs `fn main() -> Void { ... }`, "
                     "so this line is `fn main() -> Void {`, and its `}`, line %d, stays.", close);
        else if (mainLine && close)
            snprintf(hint, hn, "this is Scala: Aether has no `object`, so leave out this line and its `}`, line %d; "
                     "line %d's `def main(args: Array[String]): Unit = {` is `fn main() -> Void {`.", close, mainLine);
        else if (close)
            snprintf(hint, hn, "this is Scala: Aether has no `object`, so leave out this line and its `}`, line %d; "
                     "each `def` in it is a function, `fn`.", close);
        else
            goto generic;
        return withRest(hint, hn, src, line, mainLine ? mainLine : line);
    }
    /* `case class Reading(sensor: String, value: Int)` */
    if (startsWith(a, b, "case class ") || startsWith(a, b, "final case class ")) {
        const char *n0 = skipSp(a + (*a == 'f' ? 17 : 11), b), *n1 = wordEnd(n0, b);
        const char *po = skipSp(n1, b), *pe = po < b && *po == '(' ? matchClose(po, b) : NULL;
        if (n1 == n0 || !pe) goto generic;
        const char *pa[12], *pb[12];
        int np = splitArgs(po + 1, pe, pa, pb, 12);
        bfmt(&o, "type %.*s { ", (int)(n1 - n0), n0);
        char make[300];
        ScBuf mb;
        binit(&mb, make, sizeof(make));
        bfmt(&mb, "new %.*s { ", (int)(n1 - n0), n0);
        for (int i = 0; i < np; i++) {
            const char *pn = pa[i];
            if (startsWord(pn, pb[i], "val") || startsWord(pn, pb[i], "var")) pn = skipSp(pn + 3, pb[i]);
            const char *pnE = wordEnd(pn, pb[i]), *co = skipSp(pnE, pb[i]);
            if (pnE == pn || co >= pb[i] || *co != ':') goto generic;
            bfmt(&o, "%.*s: ", (int)(pnE - pn), pn);
            if (!xlType(src, &o, co + 1, pb[i])) goto generic;
            bput(&o, "; ");
            bfmt(&mb, "%s%.*s: ...", i ? ", " : "", (int)(pnE - pn), pn);
        }
        bput(&o, "}");
        bput(&mb, " }");
        if (!o.ok || !mb.ok) goto generic;
        snprintf(hint, hn, "this is Scala: a `case class` is a record, `%s`, and one is made with `%s`, not `%.*s(...)`.",
                 out, make, (int)(n1 - n0), n0);
        return withRest(hint, hn, src, line, line);
    }
    /* `def main(args: Array[String]): Unit = {`, `def avg(xs: List[Int]): Double = {` */
    if (startsWord(a, b, "def")) {
        const char *n0 = skipSp(a + 3, b), *n1 = wordEnd(n0, b);
        if (n1 == n0) goto generic;
        const char *po = n1, *pe = po < b && *po == '(' ? matchClose(po, b) : NULL;
        const char *q = pe ? skipSp(pe + 1, b) : skipSp(n1, b);
        char ret[96] = "";
        ScBuf rb;
        binit(&rb, ret, sizeof(ret));
        if (q < b && *q == ':') {
            const char *ta = q + 1, *te = ta;
            int depth = 0;
            while (te < b && !(depth == 0 && (*te == '=' || *te == '{'))) {
                if (*te == '[' || *te == '(') depth++;
                else if (*te == ']' || *te == ')') depth--;
                te++;
            }
            if (!xlType(src, &rb, ta, te)) goto generic;
            q = te;
        } else
            bput(&rb, "Void");
        bool isMain = spanIs(n0, n1, "main");
        if (q < b && *q == '=') q = skipSp(q + 1, b);
        bool block = q < b && *q == '{' && skipSp(q + 1, b) == b;
        bfmt(&o, "fn %.*s(", (int)(n1 - n0), n0);
        if (pe && !isMain) {
            const char *pa[12], *pb[12];
            int np = splitArgs(po + 1, pe, pa, pb, 12);
            for (int i = 0; i < np; i++) {
                const char *pnE = wordEnd(pa[i], pb[i]), *co = skipSp(pnE, pb[i]);
                if (pnE == pa[i] || co >= pb[i] || *co != ':') goto generic;
                bfmt(&o, "%s%.*s: ", i ? ", " : "", (int)(pnE - pa[i]), pa[i]);
                if (!xlType(src, &o, co + 1, pb[i])) goto generic;
            }
        }
        if (isMain) {
            binit(&rb, ret, sizeof(ret));
            bput(&rb, "Void");
        }
        bfmt(&o, ") -> %s {", ret);
        if (block) {
            if (!o.ok) goto generic;
            if (strcmp(ret, "Void") == 0)
                snprintf(hint, hn, "this is Scala: in Aether the line is `%s`.", out);
            else
                snprintf(hint, hn, "this is Scala: in Aether the line is `%s`, and the function returns its value with "
                         "`ret value;`, not as its last expression.", out);
        } else if (q < b) {
            bput(&o, " ret ");
            if (!xlExpr(src, &o, q, b)) goto generic;
            bput(&o, "; }");
            if (!o.ok) goto generic;
            snprintf(hint, hn, "this is Scala: in Aether the line is `%s`.", out);
        } else
            goto generic;
        return withRest(hint, hn, src, line, line);
    }
    /* `for (line <- lines) {`, `for (i <- 0 until n) {`, `for ((k, v) <- m) {` */
    if (startsWord(a, b, "for") && endsWith(a, b, "{")) {
        const char *po = skipSp(a + 3, b), *pe = po < b && *po == '(' ? matchClose(po, b) : NULL;
        if (!pe) goto generic;
        const char *ar = strstr(po, "<-");
        if (!ar || ar > pe) goto generic;
        const char *va = po + 1, *vb = ar, *xa = ar + 2, *xb = pe;
        trim(&va, &vb);
        trim(&xa, &xb);
        if (strstr(xa, " if ") && strstr(xa, " if ") < xb) goto generic;
        const char *un = NULL;
        bool to = false;
        for (const char *q = xa; q < xb; q++) {
            if (*q == '"') { q = skipQuote(q, xb); continue; }
            if (startsWith(q, xb, " until ")) { un = q; break; }
            if (startsWith(q, xb, " to ")) { un = q; to = true; break; }
        }
        if (*va == '(') {
            /* `for ((k, v) <- m)` */
            const char *ka[3], *kb[3];
            const char *vc = matchClose(va, vb);
            if (!vc || splitArgs(va + 1, vc, ka, kb, 3) != 2) goto generic;
            char m[200];
            ScBuf mb;
            binit(&mb, m, sizeof(m));
            if (!xlExpr(src, &mb, xa, xb)) goto generic;
            bfmt(&o, "loop %.*s in %s { let %.*s = %s[%.*s];", (int)(kb[0] - ka[0]), ka[0], m, (int)(kb[1] - ka[1]),
                 ka[1], m, (int)(kb[0] - ka[0]), ka[0]);
        } else if (wordEnd(va, vb) == vb && va < vb) {
            bfmt(&o, "loop %.*s in ", (int)(vb - va), va);
            if (un) {
                if (!xlExpr(src, &o, xa, un)) goto generic;
                bput(&o, "..");
                if (!xlExpr(src, &o, un + (to ? 4 : 7), xb)) goto generic;
                if (to) bput(&o, " + 1");
            } else if (!xlExpr(src, &o, xa, xb))
                goto generic;
            bput(&o, " {");
        } else
            goto generic;
        if (!o.ok) goto generic;
        snprintf(hint, hn, "this is Scala: in Aether the line is `%s`%s", out,
                 un && to ? ", the range's end left out, so `to n` is `..n + 1`." : ".");
        return withRest(hint, hn, src, line, line);
    }
    /* `println(s"skipped $skipped")` and `print(...)` */
    if ((startsWith(a, b, "println(") || startsWith(a, b, "print(")) && b[-1] == ')') {
        const char *po = strchr(a, '(');
        if (matchClose(po, b) != b - 1) goto generic;
        bfmt(&o, "fx { %.*s(", (int)(po - a), a);
        if (!xlPrintArg(src, &o, po + 1, b - 1)) goto generic;
        bput(&o, "); }");
        if (!o.ok) goto generic;
        bool interp = (po[1] == 's' || po[1] == 'f') && po[2] == '"';
        char why[160] = ".";
        if (interp)
            snprintf(why, sizeof(why), ": Aether has no `%c\"...\"` interpolation, so the values are separate "
                     "arguments, and `println` puts nothing between them.", po[1]);
        snprintf(hint, hn, "this is Scala: in Aether the line is `%s`%s", out, why);
        return withRest(hint, hn, src, line, line);
    }
    /* `X.foreach { v =>` and `X.foreach { case (a, b, c) =>` */
    const char *fe = strstr(a, ".foreach");
    if (fe && fe < b && endsWith(a, b, "=>")) {
        const char *br = skipSp(fe + 8, b);
        if (br >= b || (*br != '{' && *br != '(')) goto generic;
        char x[200];
        ScBuf xb;
        binit(&xb, x, sizeof(x));
        if (!xlExpr(src, &xb, a, fe)) goto generic;
        const char *pa = skipSp(br + 1, b), *pb = b - 2;
        trim(&pa, &pb);
        int close = blockClose(src, line, ind);
        char closeNote[80] = "";
        if (close) snprintf(closeNote, sizeof(closeNote), ", and its `}`, line %d, stays", close);
        if (startsWith(pa, pb, "case (")) {
            const char *tp = pa + 5, *tc = matchClose(tp, pb);
            const char *na[6], *nb[6];
            int nn = tc ? splitArgs(tp + 1, tc, na, nb, 6) : -1;
            if (nn < 2) goto generic;
            const char *xw = a, *xwe = wordEnd(a, fe);
            ScFields fl;
            bool tl = xwe == fe && fieldsOf(&cx, xw, (size_t)(xwe - xw), &fl, 0) && nn == fl.nf;
            bfmt(&o, "loop s in %s {", x);
            char lets[400];
            ScBuf lb;
            binit(&lb, lets, sizeof(lets));
            for (int i = 0; i < nn; i++) {
                if (tl)
                    bfmt(&lb, "%slet %.*s: %s = s.%s;", i ? " " : "", (int)(nb[i] - na[i]), na[i],
                         strcmp(fl.ftype[i], "...") ? fl.ftype[i] : "Type", fl.field[i]);
                else
                    bfmt(&lb, "%slet %.*s = s.field%d;", i ? " " : "", (int)(nb[i] - na[i]), na[i], i + 1);
            }
            if (!o.ok || !lb.ok) goto generic;
            if (tl)
                snprintf(hint, hn, "this is Scala: Aether has no closures, so the line is `%s`%s; its first lines name "
                         "the record's fields: `%s`.", out, closeNote, lets);
            else
                snprintf(hint, hn, "this is Scala: Aether has no closures, so the line is `%s`%s, and a tuple in a list "
                         "is a record: `%s` with its fields' names.", out, closeNote, lets);
        } else {
            const char *ve = wordEnd(pa, pb);
            if (ve != pb || pa == pb) goto generic;
            bfmt(&o, "loop %.*s in %s {", (int)(pb - pa), pa, x);
            if (!o.ok) goto generic;
            snprintf(hint, hn, "this is Scala: Aether has no closures, so the line is `%s`%s.", out, closeNote);
        }
        return withRest(hint, hn, src, line, line);
    }
    /* `X match {` alone */
    if (endsWith(a, b, " match {") && !startsWord(a, b, "val") && !startsWord(a, b, "var")) {
        const char *xe = b - 8;
        int close = blockClose(src, line, ind);
        char v[40];
        int someL, noneL;
        if (close && (endsWith(a, xe, ".toIntOption") || endsWith(a, xe, ".toDoubleOption")) &&
            optionCases(src, line, close, v, sizeof(v), &someL, &noneL)) {
            bool dbl = endsWith(a, xe, ".toDoubleOption");
            const char *xa = a, *xz = xe - (dbl ? 15 : 12);
            char x[200];
            ScBuf xb;
            binit(&xb, x, sizeof(x));
            if (!xlExpr(src, &xb, xa, xz)) goto generic;
            snprintf(hint, hn, "this is Scala: Aether has no `match` or `Option`; in Aether the line is `let (%s, ok) = "
                     "%s(%s);`, then `if ok {` for line %d's `case Some(%s) =>`, `} else {` for line %d's `case None =>`, "
                     "and line %d's `}` stays.", v, dbl ? "try_parse_real" : "try_parse_int", x, someL, v, noneL, close);
            return withRest(hint, hn, src, line, close);
        }
        if (!close) goto generic;
        snprintf(hint, hn, "this is Scala: Aether has no `match`; write an `if ... else if ... else` chain, one branch "
                 "for each `case`, lines %d to %d.", line + 1, close - 1);
        return withRest(hint, hn, src, line, close);
    }
    /* `val x = ...`, `var x = ...` */
    if (startsWord(a, b, "val") || startsWord(a, b, "var") || startsWith(a, b, "lazy val ")) {
        const char *n0 = skipSp(a + (*a == 'l' ? 8 : 3), b);
        const char *n1;
        bool tuple = n0 < b && *n0 == '(';
        if (tuple) {
            const char *c = matchClose(n0, b);
            if (!c) goto generic;
            n1 = c + 1;
        } else
            n1 = wordEnd(n0, b);
        if (n1 == n0) goto generic;
        const char *q = skipSp(n1, b), *ta = NULL, *te = NULL;
        if (q < b && *q == ':') {
            ta = q + 1;
            te = ta;
            int depth = 0;
            while (te < b && !(depth == 0 && *te == '=')) {
                if (*te == '[' || *te == '(') depth++;
                else if (*te == ']' || *te == ')') depth--;
                te++;
            }
            q = te;
        }
        if (q >= b || *q != '=') goto generic;
        const char *ia = skipSp(q + 1, b), *ib = b;
        int nl = (int)(n1 - n0);
        char ty[96] = "";
        ScBuf yb;
        binit(&yb, ty, sizeof(ty));
        if (ta && !xlType(src, &yb, ta, te)) goto generic;
        /* `val v = parts(1).toIntOption` */
        if (endsWith(ia, ib, ".toIntOption") || endsWith(ia, ib, ".toDoubleOption")) {
            bool dbl = endsWith(ia, ib, ".toDoubleOption");
            char x[200];
            ScBuf xb;
            binit(&xb, x, sizeof(x));
            if (tuple || !xlExpr(src, &xb, ia, ib - (dbl ? 15 : 12))) goto generic;
            snprintf(hint, hn, "this is Scala: Aether has no `Option`; in Aether the line is `let (%.*s, ok) = %s(%s);`, "
                     "and `ok` is false when the text is not a number.", nl, n0, dbl ? "try_parse_real" : "try_parse_int", x);
            return withRest(hint, hn, src, line, line);
        }
        /* `val stats = readings.map { case (k, vs) =>`: the tuple record */
        if (cx.tup.found && cx.tup.line0 == line) {
            const ScTuple *t = &cx.tup;
            char decl[300], make[400];
            ScBuf db, mb;
            binit(&db, decl, sizeof(decl));
            binit(&mb, make, sizeof(make));
            bfmt(&db, "type %s { ", t->rec);
            bfmt(&mb, "new %s { ", t->rec);
            for (int i = 0; i < t->nf; i++) {
                bfmt(&db, "%s: %s; ", t->field[i], t->ftype[i]);
                bfmt(&mb, "%s%s: %s", i ? ", " : "", t->field[i], t->fexpr[i]);
            }
            bput(&db, "}");
            bput(&mb, " }");
            if (!db.ok || !mb.ok) goto generic;
            snprintf(hint, hn, "this is Scala: Aether has no closures, and a tuple in a list is a record. Declare one "
                     "before `fn main`, `%s`, and build the list in a loop, lines %d to %d: `let %s: %s[] = []; loop %s in "
                     "%s { let %s: %s = %s[%s]; ... %s = %s + [%s]; }`, the lines between as they are.",
                     decl, t->line0, t->line1, t->list, t->rec, t->key, t->src, t->val,
                     t->valType[0] ? t->valType : "Type", t->src, t->key, t->list, t->list, make);
            return withRest(hint, hn, src, t->line0, t->line1);
        }
        /* `xs.map { x =>`, `xs.filter(x => ...)`: a loop */
        const char *lam = NULL;
        for (const char *c = ia; c + 1 < ib; c++) {
            if (*c == '"') { c = skipQuote(c, ib); continue; }
            if (c[0] == '=' && c[1] == '>') { lam = c; break; }
        }
        /* `xs.sortBy(s => (-s._3, s._1))`, `.reverse`, `.head` */
        const char *sb = strstr(ia, ".sortBy(");
        if (sb && sb < ib && !tuple) {
            const char *xw = ia, *xwe = wordEnd(ia, ib);
            if (xwe != sb) goto generic;
            const char *lo = sb + 7, *lc = matchClose(lo, ib);
            if (!lc) goto generic;
            const char *tail = lc + 1;
            bool rev = false, head = false;
            if (startsWith(tail, ib, ".reverse")) { rev = true; tail += 8; }
            if (startsWith(tail, ib, ".head")) { head = true; tail += 5; }
            if (tail != ib) goto generic;
            ScFields fl;
            bool tl = fieldsOf(&cx, xw, (size_t)(xwe - xw), &fl, 0);
            char sorted[400];
            ScBuf sbuf;
            binit(&sbuf, sorted, sizeof(sorted));
            if (!xlSortBy(tl ? &fl : NULL, &sbuf, xw, xwe, lo + 1, lc, rev)) {
                snprintf(hint, hn, "this is Scala: `sortBy` takes no function in Aether; on a list of records, "
                         "`sorted_by(rs, \"field\")` sorts by a field (`sorted_by_desc` for highest first), and for "
                         "two keys sort by the minor key first, then the major.");
                return withRest(hint, hn, src, line, line);
            }
            const char *rec = tl ? fl.rec : "Row";
            if (head)
                snprintf(hint, hn, "this is Scala: `sortBy` takes no function in Aether; sort the records by their "
                         "fields, the minor key first, and take the first: `let %.*sSorted: %s[] = %s; let %.*s: %s = "
                         "%.*sSorted[0];`.", nl, n0, rec, sorted, nl, n0, rec, nl, n0);
            else
                snprintf(hint, hn, "this is Scala: `sortBy` takes no function in Aether; sort the records by their "
                         "fields, the minor key first: in Aether the line is `let %.*s: %s[] = %s;`.", nl, n0, rec, sorted);
            return withRest(hint, hn, src, line, line);
        }
        /* `xs.maxBy(s => s.n)` */
        const char *mx = strstr(ia, ".maxBy(");
        if (!mx) mx = strstr(ia, ".minBy(");
        if (mx && mx < ib && !tuple) {
            const char *xw = ia, *xwe = wordEnd(ia, ib);
            if (xwe != mx) goto generic;
            ScFields fl;
            bool tl = fieldsOf(&cx, xw, (size_t)(xwe - xw), &fl, 0);
            bool isMax = mx[2] == 'a';
            const char *lo = mx + 6, *lc = matchClose(lo, ib);
            /* the test that keeps `s` over the best so far: one key, or two,
             * the second for ties (`maxBy(s => (s._2, -s._1))`) */
            char cond[300] = "";
            const char *arrow = lc ? strstr(lo, "=>") : NULL;
            if (arrow && arrow < lc) {
                const char *pa = lo + 1, *pb = arrow, *k0 = arrow + 2, *k1 = lc;
                trim(&pa, &pb);
                trim(&k0, &k1);
                const char *ka[3], *kz[3];
                int nk = 1;
                if (k0 < k1 && *k0 == '(' && matchClose(k0, k1) == k1 - 1) nk = splitArgs(k0 + 1, k1 - 1, ka, kz, 3);
                else {
                    ka[0] = k0;
                    kz[0] = k1;
                }
                char f[2][24];
                bool dsc[2], ok = nk >= 1 && nk <= 2;
                for (int i = 0; ok && i < nk; i++)
                    ok = sortKey(tl ? &fl : NULL, ka[i], kz[i], pa, (size_t)(pb - pa), f[i], sizeof(f[i]), &dsc[i]);
                if (ok && nk == 1)
                    snprintf(cond, sizeof(cond), "s.%s %s %.*s.%s", f[0], (isMax != dsc[0]) ? ">" : "<", nl, n0, f[0]);
                else if (ok)
                    snprintf(cond, sizeof(cond), "s.%s %s %.*s.%s || (s.%s == %.*s.%s && s.%s %s %.*s.%s)", f[0],
                             (isMax != dsc[0]) ? ">" : "<", nl, n0, f[0], f[0], nl, n0, f[0], f[1],
                             (isMax != dsc[1]) ? ">" : "<", nl, n0, f[1]);
            }
            const char *rec = tl ? fl.rec : "Row";
            if (cond[0])
                snprintf(hint, hn, "this is Scala: `%s` takes no function in Aether; find it in a loop: `let %.*s: %s = "
                         "%.*s[0]; loop s in %.*s { if %s { %.*s = s; } }`.", isMax ? "maxBy" : "minBy", nl, n0, rec,
                         (int)(xwe - xw), xw, (int)(xwe - xw), xw, cond, nl, n0);
            else
                snprintf(hint, hn, "this is Scala: `%s` takes no function in Aether; find it in a loop that keeps the "
                         "best so far: `let %.*s: %s = %.*s[0]; loop s in %.*s { if ... { %.*s = s; } }`.",
                         isMax ? "maxBy" : "minBy", nl, n0, rec, (int)(xwe - xw), xw, (int)(xwe - xw), xw, nl, n0);
            return withRest(hint, hn, src, line, line);
        }
        if (lam) {
            const char *mp = strstr(ia, ".map");
            const char *fl = strstr(ia, ".filter");
            const char *xw = ia, *xwe = wordEnd(ia, ib);
            if (xwe == xw) goto generic;
            int close = endsWith(ia, ib, "=>") ? blockClose(src, line, ind) : line;
            char range[60] = "";
            if (close > line) snprintf(range, sizeof(range), ", lines %d to %d", line, close);
            if (mp == xwe || fl == xwe)
                snprintf(hint, hn, "this is Scala: Aether has no closures; build `%.*s` in a loop%s: `let %.*s: Type[] = "
                         "[]; loop x in %.*s { %s%.*s = %.*s + [%s]; %s}`.", nl, n0, range, nl, n0, (int)(xwe - xw), xw,
                         fl == xwe ? "if ... { " : "", nl, n0, nl, n0, fl == xwe ? "x" : "...", fl == xwe ? "} " : "");
            else
                snprintf(hint, hn, "this is Scala: Aether has no closures; write the work as a `loop` over the list%s.",
                         range);
            return withRest(hint, hn, src, line, close > line ? close : line);
        }
        if (tuple) {
            if (!xlExpr(src, &o, ia, ib)) goto generic;
            char init[700];
            snprintf(init, sizeof(init), "%s", out);
            binit(&o, out, sizeof(out));
            bfmt(&o, "let %.*s = %s;", nl, n0, init);
        } else {
            cx.type[0] = '\0';
            char init[700];
            ScBuf ib2;
            binit(&ib2, init, sizeof(init));
            if (!xlExpr(src, &ib2, ia, ib)) goto generic;
            if (!ty[0] && cx.type[0]) snprintf(ty, sizeof(ty), "%s", cx.type);
            if (!ty[0]) {
                ValKind k = kindOfExpr(src, ia, ib, 0);
                snprintf(ty, sizeof(ty), "%s", k == SC_K_TEXTLIST ? "Text[]" : k == SC_K_INT ? "Int" : k == SC_K_REAL ? "Real"
                         : k == SC_K_BOOL ? "Bool" : k == SC_K_TEXT ? "Text" : "");
            }
            /* `[]` and `{}` need their type */
            if (!ty[0] && (strcmp(init, "[]") == 0 || strcmp(init, "{}") == 0)) goto generic;
            if (ty[0]) bfmt(&o, "let %.*s: %s = %s;", nl, n0, ty, init);
            else bfmt(&o, "let %.*s = %s;", nl, n0, init);
        }
        if (!o.ok) goto generic;
        snprintf(hint, hn, "this is Scala: in Aether the line is `%s`%s", out,
                 startsWord(a, b, "val") ? "; a `let` can be changed later." : ".");
        return withRest(hint, hn, src, line, line);
    }
    /* `readings(key) = readings.getOrElse(key, Nil) :+ v` and `m(k) += 1`,
     * and `readings[key] = ...` when only the right side is still Scala */
    {
        const char *w = a, *we = wordEnd(a, b), *bb = b;
        if (bb > a && bb[-1] == ';') bb--;
        if (we > w && we < bb && (*we == '(' || *we == '[')) {
            const char *e = matchClose(we, bb);
            const char *op = e ? skipSp(e + 1, bb) : NULL;
            ValKind k = kindOfName(src, w, (size_t)(we - w), 0);
            if (op && (k == SC_K_MAP || k == SC_K_LIST || k == SC_K_TEXTLIST) && op < bb &&
                ((op[0] == '=' && (op + 1 >= bb || op[1] != '=')) ||
                 (op + 1 < bb && strchr("+-*/", op[0]) && op[1] == '=')) &&
                (*we == '(' || scFormsOf(src, op + (op[0] == '=' ? 1 : 2), bb))) {
                b = bb;
                char key[200];
                ScBuf kb;
                binit(&kb, key, sizeof(key));
                if (!xlExpr(src, &kb, we + 1, e)) goto generic;
                bfmt(&o, "%.*s[%s] = ", (int)(we - w), w, key);
                if (op[0] != '=') bfmt(&o, "%.*s[%s] %c ", (int)(we - w), w, key, op[0]);
                if (!xlExpr(src, &o, op + (op[0] == '=' ? 1 : 2), b)) goto generic;
                bput(&o, ";");
                if (!o.ok) goto generic;
                snprintf(hint, hn, "this is Scala: in Aether the line is `%s`.", out);
                return withRest(hint, hn, src, line, line);
            }
        }
    }
    /* any other Scala line: the line itself, when it is an expression this
     * file writes */
    {
        unsigned f = scFormsOf(src, a, b);
        if (f && !(f & (SR_LAMBDA | SR_MATCH | SR_SORT | SR_DEF | SR_MAIN | SR_OBJECT | SR_CASECLASS | SR_IMPORT |
                        SR_FOR | SR_VAL))) {
            ScBuf eb;
            binit(&eb, out, sizeof(out));
            if (xlExpr(src, &eb, a, b) && out[0]) {
                snprintf(hint, hn, "this is Scala: in Aether the line is `%s;`.", out);
                return withRest(hint, hn, src, line, line);
            }
        }
    }
generic:
    /* a Scala line this file cannot write: its own forms, then the rest */
    {
        unsigned f = scFormsOf(src, a, b);
        if (!f) return NULL;
        const char *items[24];
        int ni = formItems(f, items);
        ScBuf hb;
        binit(&hb, hint, hn);
        bput(&hb, "this is Scala: in Aether, ");
        for (int i = 0; i < ni; i++) bfmt(&hb, "%s%s", i ? "; " : "", items[i]);
        bput(&hb, ".");
        if (!hb.ok) return NULL;
        return withRest(hint, hn, src, line, line);
    }
}

const char *aetherScalaLineHint(int line) {
    hintLinesReset();
    const char *h = scalaHint(line);
    g_cx = NULL;
    return h;
}
