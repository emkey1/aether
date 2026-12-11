/* C# lines in Aether's words.
 *
 * A hurried model with C# habits (a model tester's C# series, round 1367,
 * 2026-12-10) writes `using System;` and `using System.Linq;`, a `class
 * Account` of `public string Name { get; set; }` properties, `class Program {
 * static void Main(string[] args) { ... } }` around the program, braces on
 * lines of their own, `var lines = new List<string> { ... };`, `var accounts =
 * new Dictionary<string, Account>();`, `int skipped = 0, refused = 0;`,
 * `foreach (var line in lines)`, `line.Split(',').Select(p => p.Trim())
 * .ToArray()`, `string.IsNullOrEmpty(s)`, `decimal.TryParse(s, out var
 * amount)`, `accounts.TryGetValue(name, out var acc)`, `new Account { Name =
 * name }`, a `switch` of `case "deposit": ... break;`, `x++`,
 * `accounts.Values.OrderByDescending(a => a.Balance).ThenBy(a => a.Name)
 * .Select(a => a.Name)`, `string.Join(", ", xs)` and `Console.WriteLine($"{a}:
 * {b:F2}")`. The build said only that `using` is not Aether. When the program
 * is plainly C#, the error line, up to eight more of its C# lines from the top
 * and the lines Aether does without are told in Aether, as the Swift module
 * tells Swift: the class and `Main` around the program go, a `TryParse` is
 * `try_parse_real` and the `Bool` it gives, a lambda is the loop it stands for,
 * a LINQ sort is a sort by fields (the last key first), and a `switch` is an
 * `if` chain.
 *
 *
 * The series' second task (round 1370) brought `record Entry(string Student,
 * ...)`, `static string Grade(double avg) => avg switch { >= 90 => "A", ...,
 * _ => "F" };`, `entries.GroupBy(e => e.Student).OrderBy(g => g.Key)` with
 * `g.Average(e => e.Score)`, `g.Count()` and `g.OrderByDescending(...)
 * .First()`, and `.Where(g => ...)` over groups: a switch expression is an
 * `if` chain, and a grouping a map of lists and a list of `type EntryGroup {
 * Key: Text; Items: Entry[]; }`, whose items are what a group's LINQ runs on.
 *
 * Java reads the same (a model tester's Java series, round 1372): `import
 * java.util.*;`, `public class Main {` holding `static class Order { String
 * customer, item; int qty; ... Order(...) { this.qty = qty; } double total()
 * { return qty * price; } }`, `public static void main(String[] args)`, `for
 * (String line : lines)`, `try { int qty = Integer.parseInt(...); ... }
 * catch (NumberFormatException e) { ... }`, `new TreeMap<>()` with
 * `counts.merge(k, 1, Integer::sum)`, `String top = null;`, `a.compareTo(b) <
 * 0`, `orders.stream().filter(o -> ...).map(o -> ...).distinct().sorted()
 * .collect(Collectors.toList())` and `System.out.printf("%s: %.2f%n", ...)`.
 * The same reader tells them, with Java's names: the parses a `try` opens
 * with are `try_parse_int`, the `catch` the `else` of their `Bool`s; a
 * record's method is a function of it (`orderTotal`); a `TreeMap`'s keys are
 * sorted; and a `printf` format is `println`'s pieces. When a line that
 * reads a `TreeMap`'s `keySet()` is left untold, the forms say first that it
 * is `sorted(keys(m))`: round 1373 wrote such a loop itself as `keys(counts)`,
 * which runs and prints the customers in the order they came.
 *
 * The series' second task (round 1375) adds a `record Reading(String city,
 * ...) {}` inside `class Main`, `Set.of(...)` with `contains`, `return switch
 * (day) { case "sat", "sun" -> true; default -> false; };`, `double temp; try
 * { temp = Double.parseDouble(...); } catch ...`, `Collectors.groupingBy(
 * Reading::city, TreeMap::new, Collectors.toList())`, `for (Map.Entry<String,
 * List<Reading>> e : byCity.entrySet())`, `DoubleSummaryStatistics st = ...
 * mapToDouble(Reading::temp).summaryStatistics()`, `.average().orElse(0)` and
 * `warm.sort(Comparator.comparing((String c) -> -avgs.get(c)).thenComparing(c
 * -> c))`. A method reference is the member it names; a record's `r.city()`
 * its field; an entry loop a loop over the keys with `e.getValue()` the map's
 * value; summary statistics the list of numbers; an `OptionalDouble` a value
 * and the test that the list has items; and a comparator its keys, sorted the
 * last first, through a row type when a key is not a field. Java's `%.1f`
 * rounds a half up, so its `printf` is `format_float(round_to(x, 1), 1)`: an
 * average of 30.25 is 30.3, where `format_float` alone gives 30.2.
 *
 * Ruby (a model tester's Ruby series, round 1410) has a reader of its own,
 * near the end of the file: it lexes the Ruby, learns over the whole program
 * the types its names hold, and tells each line in the told tables that the
 * C++ rewrite fills, over blank lines; a line it cannot tell is left as Ruby.
 *
 * aetherCsLineHint(line) gives that hint, or NULL when the program is not C#,
 * Java, one of the languages read through them, or Ruby, or the line is not
 * one this file can tell. AETHER_CS_DEBUG=1 prints the
 * module's reading of each line to stderr, for its tests. */

#include "aether/cs_hints.h"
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

/* ---- text ---- */

typedef struct {
    char *s;
    size_t n, u;
    bool ok;
} SBuf;

static void binit(SBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = n > 0;
    if (n) s[0] = '\0';
}

static void bputn(SBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(SBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bputf(SBuf *b, const char *fmt, ...) {
    char tmp[3000];
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (r < 0 || (size_t)r >= sizeof(tmp)) {
        b->ok = false;
        return;
    }
    bputn(b, tmp, (size_t)r);
}

static bool wordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }
static bool identStart(char c) { return isalpha((unsigned char)c) || c == '_'; }

static void trim(const char **a, const char **b) {
    while (*a < *b && isspace((unsigned char)**a)) (*a)++;
    while (*b > *a && isspace((unsigned char)(*b)[-1])) (*b)--;
}

static bool startsWith(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return (size_t)(b - a) >= n && !memcmp(a, w, n);
}

static bool startsWord(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return startsWith(a, b, w) && (a + n == b || !wordCh(a[n]));
}

static bool spanIs(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return (size_t)(b - a) == n && !memcmp(a, w, n);
}

static bool hasWord(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    for (const char *c = a; c + n <= b; c++)
        if (!memcmp(c, w, n) && (c == a || !wordCh(c[-1])) && (c + n == b || !wordCh(c[n]))) return true;
    return false;
}

static bool hasText(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    for (const char *c = a; c + n <= b; c++)
        if (!memcmp(c, w, n)) return true;
    return false;
}


/* a C# literal at c: `"..."`, `$"...{x}..."`, `@"..."`, `'c'`; past its end, or NULL */
static const char *litEnd(const char *c, const char *b) {
    bool interp = false, verb = false;
    const char *q = c;
    while (q < b && (*q == '$' || *q == '@') && q - c < 2) {
        if (*q == '$') interp = true;
        else verb = true;
        q++;
    }
    if (q >= b) return NULL;
    if (*q == '\'' && q == c) {
        for (const char *e = q + 1; e < b && e - q < 8; e++) {
            if (*e == '\\') {
                e++;
                continue;
            }
            if (*e == '\'') return e + 1;
        }
        return NULL;
    }
    if (*q != '"') return NULL;
    if (q + 2 < b && q[1] == '"' && q[2] == '"' && !verb) return NULL;
    for (const char *e = q + 1; e < b; e++) {
        if (*e == '\n' && !verb) return NULL;
        if (verb && *e == '"') {
            if (e + 1 < b && e[1] == '"') {
                e++;
                continue;
            }
            return e + 1;
        }
        if (!verb && *e == '\\') {
            e++;
            continue;
        }
        if (interp && *e == '{') {
            if (e + 1 < b && e[1] == '{') {
                e++;
                continue;
            }
            int d = 0;
            for (; e < b; e++) {
                if (*e == '"' || *e == '\'') {
                    const char *se = litEnd(e, b);
                    if (!se) return NULL;
                    e = se - 1;
                    continue;
                }
                if (*e == '{') d++;
                else if (*e == '}' && --d == 0) break;
            }
            if (e >= b) return NULL;
            continue;
        }
        if (*e == '"') return e + 1;
    }
    return NULL;
}

/* whether a literal starts at c */
static bool litAt(const char *c, const char *b) {
    if (*c == '"' || *c == '\'') return true;
    if ((*c == '$' || *c == '@') && c + 1 < b) {
        if (c[1] == '"') return true;
        if ((c[1] == '$' || c[1] == '@') && c[1] != *c && c + 2 < b && c[2] == '"') return true;
    }
    return false;
}

/* ---- tokens ---- */

enum { CS_K_ID, CS_K_NUM, CS_K_STR, CS_K_OP, CS_K_END };

typedef struct {
    int k;
    const char *a, *b; /* the text; for a string, its contents */
    bool real;
    bool nl;     /* the first token on its line */
    bool interp; /* `$"..."` */
    bool verb;   /* `@"..."` */
    bool chr;    /* `'c'` */
} STok;

#define SMAXT 1500
static PSCAL_THREAD_LOCAL STok g_t[SMAXT + 1];
static PSCAL_THREAD_LOCAL int g_nt, g_p, g_lim, g_end;
/* the program is Java, not C# (a model tester's Java series, round 1372): the same reading, Java's names */
static PSCAL_THREAD_LOCAL bool g_java;
/* the program is Rust (a model tester's Rust series, round 1377): the same reading, Rust's words */
static PSCAL_THREAD_LOCAL bool g_rust;
/* the program is Go (the Go series, round 1382): read as Rust, after a rewrite of its lines into Rust's words */
static PSCAL_THREAD_LOCAL bool g_go;
static PSCAL_THREAD_LOCAL bool g_ts; /* TypeScript, read as Go is: after a rewrite into Rust's words */
static PSCAL_THREAD_LOCAL bool g_jsOn; /* JavaScript, read as TypeScript once its types are written in */
static PSCAL_THREAD_LOCAL const char *g_goOrig;
/* a draft's Aether lines (1-based), which the Go hint never tells */
static PSCAL_THREAD_LOCAL unsigned char *g_goAeth;
static PSCAL_THREAD_LOCAL int g_goAethN;
static PSCAL_THREAD_LOCAL bool g_cpp; /* C++, read as Java after a rewrite into Java's words */
static PSCAL_THREAD_LOCAL bool g_rb;  /* Ruby, told line for line by its own reader */
#define LANG (g_rb ? "Ruby" : g_ts ? (g_jsOn ? "JavaScript" : "TypeScript") : g_go ? "Go" : g_rust ? "Rust" : g_cpp ? "C++" : g_java ? "Java" : "C#")

/* tokens of a..b after those there are */
static bool lexCore(const char *a, const char *b) {
    const char *c = a;
    bool nl = true;
    while (c < b) {
        if (*c == '\n') {
            nl = true;
            c++;
            continue;
        }
        if (isspace((unsigned char)*c)) {
            c++;
            continue;
        }
        if (c + 1 < b && c[0] == '/' && c[1] == '/') {
            while (c < b && *c != '\n') c++;
            continue;
        }
        if (c + 1 < b && c[0] == '/' && c[1] == '*') {
            const char *e = c + 2;
            while (e + 1 < b && !(e[0] == '*' && e[1] == '/')) e++;
            if (e + 1 >= b) return false;
            c = e + 2;
            continue;
        }
        if (*c == '#') {
            /* `#region`, `#nullable enable` */
            while (c < b && *c != '\n') c++;
            continue;
        }
        if (g_rust && *c == '\'' && c + 1 < b && (isalpha((unsigned char)c[1]) || c[1] == '_') && !litEnd(c, b)) {
            /* Rust's lifetime, `&'static str`, `<'a>`: no value of its own (a model tester's Rust series, round 1428) */
            c++;
            while (c < b && (isalnum((unsigned char)*c) || *c == '_')) c++;
            continue;
        }
        if (g_nt >= SMAXT) return false;
        STok *t = &g_t[g_nt];
        memset(t, 0, sizeof(*t));
        t->nl = nl;
        nl = false;
        if (litAt(c, b)) {
            const char *e = litEnd(c, b);
            if (!e) return false;
            const char *q = c;
            while (*q == '$' || *q == '@') {
                if (*q == '$') t->interp = true;
                else t->verb = true;
                q++;
            }
            t->k = CS_K_STR;
            t->chr = *q == '\'';
            t->a = q + 1;
            t->b = e - 1;
            c = e;
            g_nt++;
            continue;
        }
        if (identStart(*c) || (*c == '@' && c + 1 < b && identStart(c[1]))) {
            const char *s = *c == '@' ? ++c : c;
            c++;
            while (c < b && wordCh(*c)) c++;
            t->k = CS_K_ID;
            t->a = s;
            t->b = c;
            g_nt++;
            continue;
        }
        if (g_rust && *c == '.' && c + 1 < b && isdigit((unsigned char)c[1]) && g_nt > 0 && !nl &&
            (g_t[g_nt - 1].k == CS_K_ID || (g_t[g_nt - 1].k == CS_K_OP && g_t[g_nt - 1].b - g_t[g_nt - 1].a == 1 &&
                                         strchr(")]", *g_t[g_nt - 1].a)))) {
            /* Rust's `pair.0`: a field, not the number `.0` */
            t->k = CS_K_OP;
            t->a = c;
            t->b = c + 1;
            c++;
            g_nt++;
            continue;
        }
        if (isdigit((unsigned char)*c) || (*c == '.' && c + 1 < b && isdigit((unsigned char)c[1]))) {
            const char *s = c;
            while (c < b && (isdigit((unsigned char)*c) || *c == '_')) c++;
            if (c + 1 < b && *c == '.' && isdigit((unsigned char)c[1])) {
                t->real = true;
                c++;
                while (c < b && (isdigit((unsigned char)*c) || *c == '_')) c++;
            }
            if (c + 1 < b && (*c == 'e' || *c == 'E') &&
                (isdigit((unsigned char)c[1]) || ((c[1] == '-' || c[1] == '+') && c + 2 < b && isdigit((unsigned char)c[2])))) {
                t->real = true;
                c += 2;
                while (c < b && isdigit((unsigned char)*c)) c++;
            }
            t->k = CS_K_NUM;
            t->a = s;
            t->b = c;
            if (g_rust && c < b && (*c == '_' || *c == 'i' || *c == 'u' || *c == 'f')) {
                /* Rust's `1u32`, `0.0f64`, `10_i64`, `3usize` */
                const char *q = c;
                if (*q == '_') q++;
                char kind = q < b ? *q : 0;
                if (kind == 'i' || kind == 'u' || kind == 'f') {
                    const char *r = q + 1;
                    if (r + 4 <= b && !strncmp(r, "size", 4) && kind != 'f') r += 4;
                    else
                        while (r < b && isdigit((unsigned char)*r)) r++;
                    if (r > q + 1 && !(r < b && wordCh(*r))) {
                        if (kind == 'f') t->real = true;
                        c = r;
                        g_nt++;
                        continue;
                    }
                }
            }
            /* `50.00m`, `2.5d`, `1f`: a real; `10L`, `3u`: a whole number */
            if (c < b && strchr("mMdDfF", *c) && !(c + 1 < b && wordCh(c[1]))) {
                t->real = true;
                c++;
            } else
                while (c < b && strchr("lLuU", *c)) c++;
            g_nt++;
            continue;
        }
        static const char *const ops[] = { "..=", "=>", "==", "!=", "<=", ">=", "&&", "||", "?\?=", "??", "?.", "++", "--",
                                           "+=", "-=", "*=", "/=", "%=", "::", "..", "->", NULL };
        int len = 1;
        for (int i = 0; ops[i]; i++)
            if (startsWith(c, b, ops[i])) {
                len = (int)strlen(ops[i]);
                break;
            }
        t->k = CS_K_OP;
        t->a = c;
        t->b = c + len;
        c += len;
        g_nt++;
    }
    g_t[g_nt].k = CS_K_END;
    g_t[g_nt].a = g_t[g_nt].b = b;
    return true;
}

static bool lexRange(const char *a, const char *b) {
    g_nt = 0;
    bool ok = lexCore(a, b);
    g_p = 0;
    g_lim = g_end = g_nt;
    return ok;
}

static bool tIs(int i, const char *w) {
    return i >= 0 && i < g_end && (g_t[i].k == CS_K_ID || g_t[i].k == CS_K_OP) && spanIs(g_t[i].a, g_t[i].b, w);
}
static bool at(const char *w) { return g_p < g_lim && tIs(g_p, w); }
static bool atEnd(void) { return g_p >= g_lim; }
static void tokText(int i, char *o, size_t n) { snprintf(o, n, "%.*s", (int)(g_t[i].b - g_t[i].a), g_t[i].a); }

static bool isOpen(int k) { return g_t[k].k == CS_K_OP && g_t[k].b - g_t[k].a == 1 && strchr("([{", *g_t[k].a); }
static bool isClose(int k) { return g_t[k].k == CS_K_OP && g_t[k].b - g_t[k].a == 1 && strchr(")]}", *g_t[k].a); }

/* the token that closes the bracket at i, or -1 */
static int closeOf(int i) {
    int d = 0;
    for (int k = i; k < g_end; k++) {
        if (isOpen(k)) d++;
        else if (isClose(k)) {
            if (--d == 0) return k;
            if (d < 0) return -1;
        }
    }
    return -1;
}

/* the first token from i to e at bracket depth 0 that is w, or -1 */
static int findTop(int i, int e, const char *w) {
    int d = 0;
    for (int k = i; k < e; k++) {
        if (d == 0 && tIs(k, w)) return k;
        if (isOpen(k)) d++;
        else if (isClose(k)) d--;
    }
    return -1;
}

static const char *const kKeywords[] = { "var", "if", "else", "for", "foreach", "in", "while", "do", "return",
                                         "switch", "case", "default", "class", "struct", "record", "enum", "using",
                                         "namespace", "true", "false", "null", "break", "continue", "new", "public",
                                         "private", "protected", "internal", "static", "readonly", "const", "void",
                                         "out", "ref", "this", "is", "as", "throw", "try", "catch", "finally",
                                         "int", "long", "short", "byte", "double", "float", "decimal", "string",
                                         "char", "bool", "object", "typeof", "when", "where", "select", "from",
                                         "let", "func", "fn", "loop", "ret", "type", NULL };

static bool isKeyword(int i) {
    if (i < 0 || i >= g_end || g_t[i].k != CS_K_ID) return false;
    /* Rust's own words, and Aether's: C#'s `from`, `select` or `string` are names in Rust */
    static const char *const rk[] = { "as", "break", "const", "continue", "crate", "else", "enum", "extern", "fn", "for",
                                      "if", "impl", "in", "let", "loop", "match", "mod", "move", "mut", "pub", "ref",
                                      "return", "self", "Self", "static", "struct", "super", "trait", "type",
                                      "unsafe", "use", "where", "while", "dyn", "Some", "None", "Ok", "Err", "ret",
                                      "fx", "func", NULL };
    const char *const *kw = g_rust ? rk : kKeywords;
    /* C#'s `out` and `ref` are names in Java and C++, and in Aether (`Order &out`, a model tester's round 1408) */
    if (g_java && (spanIs(g_t[i].a, g_t[i].b, "out") || spanIs(g_t[i].a, g_t[i].b, "ref"))) return false;
    /* Rust's `move` only before a closure's `|`: JavaScript's `const move = parseMove(line);` names a value (a model
       tester's JavaScript series, walked ahead of round 1448) */
    if (g_rust && spanIs(g_t[i].a, g_t[i].b, "move") && !tIs(i + 1, "|") && !tIs(i + 1, "||")) return false;
    for (int k = 0; kw[k]; k++)
        if (spanIs(g_t[i].a, g_t[i].b, kw[k])) return true;
    return false;
}

/* ---- the program's plan ---- */

#define SMAXL 800
#define SXL 1500

enum { CS_L_BLANK, CS_L_CMT, CS_L_CODE };
enum { CS_R_SAME, CS_R_OK, CS_R_DEL, CS_R_FAIL };

enum {
    CS_F_IMPORT = 1u << 0, CS_F_BLOCK = 1u << 1, CS_F_DECL = 1u << 2, CS_F_TYPE = 1u << 3, CS_F_MAP = 1u << 4,
    CS_F_LIST = 1u << 5, CS_F_OPT = 1u << 6, CS_F_PRINT = 1u << 7, CS_F_SWITCH = 1u << 8, CS_F_PARSE = 1u << 9,
    CS_F_FUN = 1u << 10, CS_F_METHOD = 1u << 11, CS_F_SORT = 1u << 12, CS_F_SORTKEY = 1u << 13, CS_F_FMT = 1u << 14,
    CS_F_CONV = 1u << 15, CS_F_GUARD = 1u << 16, CS_F_CLOSURE = 1u << 17, CS_F_PROP = 1u << 18, CS_F_RANGE = 1u << 19,
    CS_F_STMT = 1u << 20, CS_F_ENUM = 1u << 21, CS_F_GROUP = 1u << 22, CS_F_WRAP = 1u << 23, CS_F_INC = 1u << 24,
    CS_F_TRY = 1u << 25, CS_F_LINQ = 1u << 26, CS_F_NEW = 1u << 27, CS_F_ORDER = 1u << 28
};

typedef struct {
    char name[48];
    char ty[64];
    int line, end;
    char has[48];   /* an optional: the `Bool` that says it is there */
    char alias[48]; /* a lambda's parameter: the loop's name for it */
    char kvKey[48], kvVal[48]; /* a map's `KeyValuePair`: `kv.Key` and `kv.Value` */
    bool tree; /* a map kept in key order: Java's `TreeMap`, C#'s `SortedDictionary` */
    bool ins;  /* a map kept in the order its keys came: Java's `LinkedHashMap` */
} SVar;

typedef struct {
    char name[48];
    int nf;
    char fn[16][32];
    char ft[16][64];
    char fd[16][48]; /* a default that is not zero */
    int nc; /* computed properties, told as functions */
    char cn[6][32];
    char ct[6][64];
    char cf[6][32]; /* the function's name */
    int nctor;        /* a constructor's parameters, */
    int ctorField[8]; /* each one's field */
    bool tup;         /* Rust: a tuple's row, fields a, b, ...: `.0` is `.a` */
} STy;

typedef struct {
    char name[48];
    int np;
    char pn[8][32];
    char pt[8][64];
    char ret[64];
    bool opt; /* it gives `T?`: in Aether a pair, `(T, Bool)` */
    char outName[32]; /* `bool TryParse(string s, out T x)`: a pair too, `(T, Bool)`, x a local (round 1420) */
    /* Rust: a method of `impl owner`, `meth` in Rust's words; self says its first parameter is the owner */
    char owner[48], meth[32];
    bool self;
    int line, end;
} SFn;

typedef struct {
    const char *ls, *le; /* the line */
    const char *a, *b;   /* its code, trimmed, without a comment */
    const char *oa, *ob; /* Go: the line's code as written, before its rewrite */
    int ind, kind, res;
    int spanEnd;  /* the last line of the statement it starts */
    int inSpan;   /* the line whose statement holds it */
    bool opener;  /* it opens a block */
    int blockEnd; /* an opener's `}` line */
    int parent;   /* the opener whose block holds it */
    bool aeth;
    bool allman; /* a block's head whose `{` is the next line */
    int wrap;    /* a class, `Main` or namespace around the program: 1 its head, 2 its `}` */
    unsigned forms;
    char xl[SXL];
    char why[200];
} SLine;

/* an enum: its cases are texts, its static functions top-level functions */
typedef struct {
    char name[48];
    int nc;
    char cn[24][32];
    char cr[24][48]; /* the case's text, quoted */
    int nfn;
    char fs[6][32]; /* the C# name */
    char fa[6][48]; /* the Aether function */
    int line;
} SEnum;

typedef struct {
    const char *src;
    int n;
    SLine *L;
    SVar v[600];
    int nv;
    STy ty[24];
    int nty;
    SFn f[32];
    int nf;
    SEnum en[8];
    int nen;
    int line, curFn;
    char pre[1500];     /* statements that go before the line's own */
    char tpre[600];     /* the row types its closures make, `new { A = a }`: before everything (round 1418) */
    char anon[48];      /* the name the line declares, for such a row type's: `byProject` gives `ByProjectRow` */
    char declName[48];  /* a declaration's name, for the loop that builds its value */
    char declTy[64];    /* its type, for a target-typed `new()` */
    char tail[120]; /* a comment the line's Aether ends with: a `LinkedHashMap`'s order */
    char top[48][32];   /* the names `Main` declares: top-level in Aether, so no parameter may reuse one */
    int ntop;
    char built[48];     /* the list the last closure step built */
    char selfTy[48];    /* a computed property's type and its parameter */
    char selfVar[48];
    unsigned forms;
} SCx;

static PSCAL_THREAD_LOCAL SCx g_scx;
static PSCAL_THREAD_LOCAL char g_csHint[12000];
static PSCAL_THREAD_LOCAL const char *g_csLastSrc;
static PSCAL_THREAD_LOCAL size_t g_csLastLen;
static PSCAL_THREAD_LOCAL int g_csLastLine;

/* ---- names and types ---- */

static bool isList(const char *t) {
    size_t n = strlen(t);
    return n > 2 && !strcmp(t + n - 2, "[]");
}

static void elemOf(const char *t, char *o, size_t n) {
    size_t k = strlen(t);
    snprintf(o, n, "%.*s", (int)(k >= 2 ? k - 2 : 0), t);
}

static bool isMap(const char *t) { return !strncmp(t, "Map[Text, ", 10); }

static void valOf(const char *t, char *o, size_t n) {
    size_t k = strlen(t);
    if (!isMap(t) || k < 11) {
        o[0] = '\0';
        return;
    }
    snprintf(o, n, "%.*s", (int)(k - 11), t + 10);
}

static bool isNum(const char *t) { return !strcmp(t, "Int") || !strcmp(t, "Real"); }

static STy *findTy(SCx *cx, const char *nm) {
    for (int i = 0; i < cx->nty; i++)
        if (!strcmp(cx->ty[i].name, nm)) return &cx->ty[i];
    return NULL;
}

static const char *fieldTy(STy *t, const char *f) {
    for (int i = 0; i < t->nf; i++)
        if (!strcmp(t->fn[i], f)) return t->ft[i];
    return NULL;
}

static SFn *findFn(SCx *cx, const char *nm) {
    for (int i = 0; i < cx->nf; i++)
        if (!strcmp(cx->f[i].name, nm)) return &cx->f[i];
    return NULL;
}

static SEnum *findEnum(SCx *cx, const char *nm) {
    for (int i = 0; i < cx->nen; i++)
        if (!strcmp(cx->en[i].name, nm)) return &cx->en[i];
    return NULL;
}

/* a C# type in Aether's words: `string` is `Text`, `List<int>` and `int[]` are
 * `Int[]`, `Dictionary<string, T>` is `Map[Text, T]` */
/* the last type swType read was a Java `Set` */
static PSCAL_THREAD_LOCAL bool g_swSet;

static bool swType(SCx *cx, const char *a, const char *b, char *o, size_t n) {
    trim(&a, &b);
    if (a >= b) return false;
    if (g_rust) {
        /* `&str`, `&mut Vec<T>`, `&[f64]`: the reference is the value in Aether */
        while (a < b && *a == '&') {
            a++;
            trim(&a, &b);
            if (a < b && *a == '\'') {
                /* a lifetime, `&'static str` (round 1428) */
                a++;
                while (a < b && (isalnum((unsigned char)*a) || *a == '_')) a++;
                trim(&a, &b);
            }
            if (startsWord(a, b, "mut")) {
                a += 3;
                trim(&a, &b);
            }
        }
        if (a >= b) return false;
        static const struct {
            const char *f, *t;
        } rb[] = { { "i8", "Int" },    { "i16", "Int" },   { "i32", "Int" },   { "i64", "Int" },  { "i128", "Int" },
                   { "isize", "Int" }, { "u8", "Int" },    { "u16", "Int" },   { "u32", "Int" },  { "u64", "Int" },
                   { "u128", "Int" },  { "usize", "Int" }, { "f32", "Real" },  { "f64", "Real" }, { "str", "Text" },
                   { "String", "Text" }, { "char", "Text" }, { "bool", "Bool" }, { "Int", "Int" }, { "Real", "Real" },
                   { "Text", "Text" }, { "Bool", "Bool" } };
        for (size_t i = 0; i < sizeof(rb) / sizeof(rb[0]); i++)
            if (spanIs(a, b, rb[i].f)) {
                snprintf(o, n, "%s", rb[i].t);
                return true;
            }
        char e[64];
        if (*a == '[' && b[-1] == ']') {
            /* a slice, `[f64]`, or an array, `[&str; 3]` */
            const char *ib = b - 1;
            const char *sc = memchr(a, ';', (size_t)(ib - a));
            if (sc) ib = sc;
            if (!swType(cx, a + 1, ib, e, sizeof(e)) || isMap(e)) return false;
            snprintf(o, n, "%s[]", e);
            return true;
        }
        const char *lt = memchr(a, '<', (size_t)(b - a));
        if (lt && b[-1] == '>') {
            const char *ga = a, *gb = lt;
            trim(&ga, &gb);
            if (spanIs(ga, gb, "Vec") || spanIs(ga, gb, "VecDeque")) {
                if (!swType(cx, lt + 1, b - 1, e, sizeof(e)) || isMap(e)) return false;
                snprintf(o, n, "%s[]", e);
                return true;
            }
            if (spanIs(ga, gb, "HashSet") || spanIs(ga, gb, "BTreeSet")) {
                /* a set is a `Map[Text, Bool]`: `s.insert(x)` is `s[x] = true;` */
                if (!swType(cx, lt + 1, b - 1, e, sizeof(e)) || strcmp(e, "Text")) return false;
                snprintf(o, n, "Map[Text, Bool]");
                g_swSet = true;
                return true;
            }
            if (spanIs(ga, gb, "HashMap") || spanIs(ga, gb, "BTreeMap")) {
                const char *cm = NULL;
                int d = 0;
                for (const char *c = lt + 1; c < b - 1 && !cm; c++) {
                    if (*c == '<' || *c == '(' || *c == '[') d++;
                    else if (*c == '>' || *c == ')' || *c == ']') d--;
                    else if (*c == ',' && d == 0) cm = c;
                }
                char v[64];
                if (!cm || !swType(cx, lt + 1, cm, e, sizeof(e)) || strcmp(e, "Text") || !swType(cx, cm + 1, b - 1, v, sizeof(v)))
                    return false;
                snprintf(o, n, "Map[Text, %s]", v);
                return true;
            }
            return false;
        }
        char nm[64];
        if (b - a >= (long)sizeof(nm)) return false;
        snprintf(nm, sizeof(nm), "%.*s", (int)(b - a), a);
        if (!strcmp(nm, "Self") && cx->selfTy[0]) snprintf(nm, sizeof(nm), "%s", cx->selfTy); /* an `impl`'s own type */
        if (findTy(cx, nm)) {
            snprintf(o, n, "%s", nm);
            return true;
        }
        if (findEnum(cx, nm)) {
            /* an enum's value is its case's text (round 1428) */
            snprintf(o, n, "Text");
            return true;
        }
        return false;
    }
    if (g_java && (spanIs(a, b, "DoubleSummaryStatistics") || spanIs(a, b, "IntSummaryStatistics") ||
                   spanIs(a, b, "LongSummaryStatistics"))) {
        /* the numbers it sums up: `st.getMin()` is `min_of(st)` (round 1375) */
        snprintf(o, n, "%s", *a == 'D' ? "Real[]" : "Int[]");
        return true;
    }
    static const struct {
        const char *f, *t;
    } base[] = { { "int", "Int" },       { "long", "Int" },      { "short", "Int" },     { "byte", "Int" },
                 { "uint", "Int" },      { "ulong", "Int" },     { "Int32", "Int" },     { "Int64", "Int" },
                 { "double", "Real" },   { "float", "Real" },    { "decimal", "Real" },  { "Double", "Real" },
                 { "Decimal", "Real" },  { "Single", "Real" },   { "string", "Text" },   { "String", "Text" },
                 { "char", "Text" },     { "Char", "Text" },     { "bool", "Bool" },     { "Boolean", "Bool" },
                 { "Int", "Int" },       { "Real", "Real" },     { "Text", "Text" },     { "Bool", "Bool" },
                 /* Java's */
                 { "Integer", "Int" },   { "Long", "Int" },      { "Short", "Int" },     { "boolean", "Bool" },
                 { "Float", "Real" },    { "Character", "Text" },
                 /* a `StringBuilder` is a text added to (round 1424) */
                 { "StringBuilder", "Text" } };
    for (size_t i = 0; i < sizeof(base) / sizeof(base[0]); i++)
        if (spanIs(a, b, base[i].f)) {
            snprintf(o, n, "%s", base[i].t);
            return true;
        }
    char e[64], v[64];
    if (b - a > 2 && b[-1] == ']' && b[-2] == '[') {
        if (!swType(cx, a, b - 2, e, sizeof(e)) || isMap(e)) return false;
        snprintf(o, n, "%s[]", e);
        return true;
    }
    const char *lt = memchr(a, '<', (size_t)(b - a));
    if (lt && b[-1] == '>') {
        const char *ia = lt + 1, *ib = b - 1;
        const char *ga = a, *gb = lt;
        trim(&ga, &gb);
        if (spanIs(ga, gb, "List") || spanIs(ga, gb, "IList") || spanIs(ga, gb, "IEnumerable") ||
            spanIs(ga, gb, "ICollection") || spanIs(ga, gb, "IReadOnlyList") || spanIs(ga, gb, "IReadOnlyCollection") ||
            spanIs(ga, gb, "ArrayList") || spanIs(ga, gb, "LinkedList") || spanIs(ga, gb, "Collection") ||
            spanIs(ga, gb, "Iterable")) {
            if (!swType(cx, ia, ib, e, sizeof(e)) || isMap(e)) return false;
            snprintf(o, n, "%s[]", e);
            return true;
        }
        if (g_java && (spanIs(ga, gb, "Set") || spanIs(ga, gb, "HashSet") || spanIs(ga, gb, "LinkedHashSet") ||
                       spanIs(ga, gb, "TreeSet") || spanIs(ga, gb, "SortedSet"))) {
            /* `Set.of(...)` is a list; a set `new` makes is a `Map[Text, Bool]` (xNew) */
            if (!swType(cx, ia, ib, e, sizeof(e)) || isMap(e) || isList(e)) return false;
            snprintf(o, n, "%s[]", e);
            g_swSet = true;
            return true;
        }
        if (spanIs(ga, gb, "Dictionary") || spanIs(ga, gb, "IDictionary") || spanIs(ga, gb, "SortedDictionary") ||
            spanIs(ga, gb, "IReadOnlyDictionary") || spanIs(ga, gb, "Map") || spanIs(ga, gb, "HashMap") ||
            spanIs(ga, gb, "TreeMap") || spanIs(ga, gb, "LinkedHashMap") || spanIs(ga, gb, "SortedMap")) {
            /* the comma between the two, not one inside the second */
            const char *cm = NULL;
            int d = 0;
            for (const char *c = ia; c < ib && !cm; c++) {
                if (*c == '<' || *c == '(' || *c == '[') d++;
                else if (*c == '>' || *c == ')' || *c == ']') d--;
                else if (*c == ',' && d == 0) cm = c;
            }
            if (!cm || !swType(cx, ia, cm, e, sizeof(e)) || strcmp(e, "Text") || !swType(cx, cm + 1, ib, v, sizeof(v)))
                return false;
            snprintf(o, n, "Map[Text, %s]", v);
            return true;
        }
        return false;
    }
    char nm[64];
    if (b - a >= (long)sizeof(nm)) return false;
    snprintf(nm, sizeof(nm), "%.*s", (int)(b - a), a);
    if (findTy(cx, nm)) {
        snprintf(o, n, "%s", nm);
        return true;
    }
    if (findEnum(cx, nm)) {
        snprintf(o, n, "Text");
        return true;
    }
    return false;
}

/* a C# type's tokens from i: a name, `<...>`, `[]`, `?`; the token after it, or -1 */
static int typeEnd(int i, int lim) {
    if (i >= lim || g_t[i].k != CS_K_ID) return -1;
    int k = i + 1;
    if (k < lim && tIs(k, "<")) {
        int d = 0;
        for (; k < lim; k++) {
            if (tIs(k, "<")) d++;
            else if (tIs(k, ">")) {
                if (--d == 0) break;
            } else if (!(g_t[k].k == CS_K_ID || tIs(k, ",") || tIs(k, "[") || tIs(k, "]") || tIs(k, "?")))
                return -1;
        }
        if (k >= lim) return -1;
        k++;
    }
    while (k + 1 < lim && tIs(k, "[") && tIs(k + 1, "]")) k += 2;
    if (k < lim && tIs(k, "?")) k++;
    return k;
}

/* a declaration's type at i (`var`, `int`, `List<string>`, `Account`) followed by a name: the name's token, or -1 */
static int declAt(SCx *cx, int i, int lim, char *ty, size_t tn, bool *nullable) {
    g_swSet = false;
    *nullable = false;
    ty[0] = '\0';
    if (tIs(i, "const") || tIs(i, "readonly")) i++;
    if (tIs(i, "var")) return i + 1 < lim && g_t[i + 1].k == CS_K_ID && !isKeyword(i + 1) ? i + 1 : -1;
    int te = typeEnd(i, lim);
    if (te < 0 || te >= lim || g_t[te].k != CS_K_ID || isKeyword(te)) return -1;
    if (!(te + 1 >= lim || tIs(te + 1, "=") || tIs(te + 1, ";") || tIs(te + 1, ","))) return -1;
    int last = te - 1;
    if (tIs(last, "?")) {
        *nullable = true;
        last--;
    }
    if (g_java && tIs(i, "Optional") && tIs(i + 1, "<") && tIs(last, ">") && last > i + 2) {
        /* `Optional<Loan> l = parse(line);`: a value and a `Bool` that says it is there (round 1422) */
        *nullable = true;
        if (!swType(cx, g_t[i + 2].a, g_t[last - 1].b, ty, tn) || !strcmp(ty, "Text")) return -2;
        return te;
    }
    if (!swType(cx, g_t[i].a, g_t[last].b, ty, tn)) return -2;
    return te;
}

static void zeroOf(const char *t, char *o, size_t n) {
    if (!strcmp(t, "Int")) snprintf(o, n, "0");
    else if (!strcmp(t, "Real")) snprintf(o, n, "0.0");
    else if (!strcmp(t, "Text")) snprintf(o, n, "\"\"");
    else if (!strcmp(t, "Bool")) snprintf(o, n, "false");
    else if (isList(t)) snprintf(o, n, "[]");
    else if (isMap(t)) snprintf(o, n, "{}");
    else snprintf(o, n, "new %s { }", t);
}

/* the end of the block that holds line l */
static int scopeEnd(SCx *cx, int l) {
    int p = cx->L[l].parent;
    return p && cx->L[p].blockEnd ? cx->L[p].blockEnd : cx->n;
}

static SVar *findV(SCx *cx, const char *a, const char *b) {
    SVar *best = NULL;
    for (int i = 0; i < cx->nv; i++) {
        SVar *v = &cx->v[i];
        if (!spanIs(a, b, v->name) || v->line > cx->line || v->end < cx->line) continue;
        best = v;
    }
    return best;
}

static SVar *findVs(SCx *cx, const char *s) { return findV(cx, s, s + strlen(s)); }

static SVar *addVs(SCx *cx, const char *s, const char *ty, int end) {
    size_t len = strlen(s);
    if (!len || len >= 48) return NULL;
    for (int i = cx->nv - 1; i >= 0; i--)
        if (cx->v[i].line == cx->line && !strcmp(s, cx->v[i].name)) {
            snprintf(cx->v[i].ty, sizeof(cx->v[i].ty), "%s", ty);
            cx->v[i].end = end > 0 ? end : cx->n;
            cx->v[i].has[0] = cx->v[i].alias[0] = '\0';
            /* TypeScript: a `Map` keeps its keys in the order they came in */
            if (g_ts && !strncmp(ty, "Map[Text, ", 10)) cx->v[i].ins = true;
            return &cx->v[i];
        }
    if (cx->nv >= 600) return NULL;
    SVar *v = &cx->v[cx->nv++];
    memset(v, 0, sizeof(*v));
    snprintf(v->name, sizeof(v->name), "%s", s);
    snprintf(v->ty, sizeof(v->ty), "%s", ty);
    v->line = cx->line;
    v->end = end > 0 ? end : cx->n;
    if (g_ts && !strncmp(ty, "Map[Text, ", 10)) v->ins = true;
    return v;
}

static bool wordOnly(const char *s) {
    if (!*s) return false;
    for (; *s; s++)
        if (!wordCh(*s)) return false;
    return true;
}

/* a name no variable has here: `base`, else `base2`, `base3` */
static void freshName(SCx *cx, const char *base, char *o, size_t n) {
    snprintf(o, n, "%s", base);
    for (int k = 2; k < 9 && (findVs(cx, o) || findFn(cx, o) || findTy(cx, o)); k++) snprintf(o, n, "%s%d", base, k);
}

/* the name for one of a list's items: `parts` gives `part` */
static void singular(SCx *cx, const char *plural, char *o, size_t n) {
    size_t k = strlen(plural);
    char base[48];
    if (k > 2 && k < 40 && plural[k - 1] == 's' && wordOnly(plural)) {
        /* `entries` is `entry`, `matches` is `match` */
        if (k > 4 && !strcmp(plural + k - 3, "ies")) snprintf(base, sizeof(base), "%.*sy", (int)(k - 3), plural);
        else if (k > 4 && (!strcmp(plural + k - 4, "ches") || !strcmp(plural + k - 4, "shes") ||
                           !strcmp(plural + k - 4, "sses") || !strcmp(plural + k - 3, "xes")))
            snprintf(base, sizeof(base), "%.*s", (int)(k - 2), plural);
        else snprintf(base, sizeof(base), "%.*s", (int)(k - 1), plural);
    } else snprintf(base, sizeof(base), "x");
    if (!strcmp(base, plural)) snprintf(base, sizeof(base), "x");
    freshName(cx, base, o, n);
}

static void capFirst(const char *s, char *o, size_t n) {
    snprintf(o, n, "%s", s);
    if (o[0]) o[0] = (char)toupper((unsigned char)o[0]);
}

static void lowFirst(const char *s, char *o, size_t n) {
    snprintf(o, n, "%s", s);
    if (o[0]) o[0] = (char)tolower((unsigned char)o[0]);
}

static bool preAdd(SCx *cx, const char *fmt, ...) {
    char tmp[1500];
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    size_t u = strlen(cx->pre);
    if (r < 0 || u + (size_t)r + 2 >= sizeof(cx->pre)) return false;
    snprintf(cx->pre + u, sizeof(cx->pre) - u, "%s ", tmp);
    return true;
}

/* ---- expressions ---- */

enum { CS_P_LOW = 0, CS_P_TERN = 1, CS_P_OR = 2, CS_P_AND = 3, CS_P_CMP = 4, CS_P_ADD = 5, CS_P_MUL = 6, CS_P_UN = 7, CS_P_ATOM = 8 };

typedef struct {
    char s[1300];
    char t[64];
    int pr;
    /* a closure, `{ a, b in ... }` or `{ $0.name }`: its body's tokens and its parameters */
    bool clo;
    int cloFrom, cloTo, ncp;
    char cp[2][32];
    /* an optional: s is the value, has the test that it is there */
    bool opt;
    char has[300];
    bool nil;
    /* a tuple, `(a, b)`: its tokens */
    bool tup;
    int tupFrom, tupTo;
    /* a range, `a..b`: lo and hi, hi excluded */
    bool rng;
    char lo[160], hi[160], hiIn[160];
    /* a list built by a loop: `loop ev in src { body }` where body holds `@@` for
     * the step that keeps cur */
    bool pipe;
    char src[300], ev[32], body[700], cur[300];
    /* `.whitespaces`, `>` as an argument */
    bool sym;
    /* `m[k, default: d]`: has makes the entry, src is the entry */
    bool dfl;
    /* a LINQ sort: its source and its keys, the first key first */
    bool srt;
    char srtSrc[300];
    int nsk;
    char skf[4][32];
    bool skd[4];
    /* Java: a map kept in key order; `a.compareTo(b)`, told only against 0 */
    bool tree, ins, cmp;
    char cmpL[300], cmpR[300];
    /* Java: a method reference, `Reading::city` (mrT, mrM), a closure of its own */
    bool mref;
    char mrT[48], mrM[48];
    /* Java: a comparator's keys, the first first, `Comparator.comparing(f).thenComparing(g)` */
    bool cmpr;
    int nck;
    struct {
        int from, to, ncp;
        char cp[32];
        bool mref, desc;
        char mrT[48], mrM[48];
    } ck[3];
    /* the statements before the line declare the name it declares: nothing more to put */
    bool done;
    /* Rust: a map's `m.get(k)`, an `Option` (gm, gk); a `s.parse()`, a `Result` of the text gk (pk) */
    bool mget, pk;
    char gm[200], gk[200];
    /* Rust: a closure's tuple pattern, `|(n, _)|`: its names */
    int ntp;
    char tp[4][32];
} XV;

static bool xset(XV *v, const char *t, int pr, const char *fmt, ...) {
    char tmp[1300];
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (r < 0 || (size_t)r >= sizeof(v->s)) return false;
    memcpy(v->s, tmp, (size_t)r + 1);
    snprintf(v->t, sizeof(v->t), "%s", t);
    v->pr = pr;
    v->clo = v->opt = v->nil = v->tup = v->rng = v->pipe = v->sym = v->dfl = v->srt = v->tree = v->ins = v->cmp = false;
    v->mref = v->cmpr = v->done = v->mget = v->pk = false;
    v->nsk = v->nck = v->ntp = 0;
    v->has[0] = '\0';
    return true;
}

static void paren(XV *v, int need) {
    if (v->pr >= need) return;
    char tmp[1300];
    snprintf(tmp, sizeof(tmp), "(%s)", v->s);
    snprintf(v->s, sizeof(v->s), "%s", tmp);
    v->pr = CS_P_ATOM;
}

static bool isIntLit(const char *s) {
    if (*s == '-') s++;
    if (!*s) return false;
    for (; *s; s++)
        if (!isdigit((unsigned char)*s)) return false;
    return true;
}

/* s is one pair of parentheses round the whole, `(a + b)` (not `(a) + (b)`) */
static bool wholeParen(const char *s) {
    size_t n = strlen(s);
    if (n < 2 || s[0] != '(' || s[n - 1] != ')') return false;
    int d = 0;
    char q = 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (q) {
            if (c == '\\' && i + 1 < n) i++;
            else if (c == q) q = 0;
            continue;
        }
        if (c == '"' || c == '\'') q = c;
        else if (c == '(') d++;
        else if (c == ')' && --d == 0 && i != n - 1) return false;
    }
    return d == 0;
}

static void asReal(XV *v) {
    if (strcmp(v->t, "Int")) return;
    if (isIntLit(v->s)) {
        size_t n = strlen(v->s);
        if (n + 3 < sizeof(v->s)) memcpy(v->s + n, ".0", 3);
    } else {
        char tmp[1300];
        /* `(a + b) as f64` is `real(a + b)` */
        if (wholeParen(v->s)) snprintf(tmp, sizeof(tmp), "real%s", v->s);
        else snprintf(tmp, sizeof(tmp), "real(%s)", v->s);
        snprintf(v->s, sizeof(v->s), "%s", tmp);
        v->pr = CS_P_ATOM;
    }
    snprintf(v->t, sizeof(v->t), "Real");
}

static bool asText(XV *v) {
    char tmp[1300];
    if (!strcmp(v->t, "Text")) return true;
    if (!strcmp(v->t, "Int")) snprintf(tmp, sizeof(tmp), "int_to_text(%s)", v->s);
    else if (!strcmp(v->t, "Real")) snprintf(tmp, sizeof(tmp), "real_to_text(%s)", v->s);
    else if (!strcmp(v->t, "Bool")) snprintf(tmp, sizeof(tmp), "(if %s { \"true\" } else { \"false\" })", v->s);
    else return false;
    snprintf(v->s, sizeof(v->s), "%s", tmp);
    snprintf(v->t, sizeof(v->t), "Text");
    v->pr = CS_P_ATOM;
    return true;
}

/* an optional's value where C# says it is there (`x!`) */
static void unwrap(XV *v) {
    v->opt = false;
    v->has[0] = '\0';
}

static bool xE(SCx *cx, XV *v);
static bool xTern(SCx *cx, XV *v);

/* the expression from token `from` to `to`, exactly */
/* where the expression xSub reads starts: Rust's `Some(x)` is told only as a whole value */
static PSCAL_THREAD_LOCAL int g_subFrom = -1;

static bool xSub(SCx *cx, int from, int to, XV *v) {
    int sp = g_p, sl = g_lim, sf = g_subFrom;
    g_p = from;
    g_lim = to;
    g_subFrom = from;
    bool ok = from < to && xE(cx, v) && g_p == to;
    g_p = sp;
    g_lim = sl;
    g_subFrom = sf;
    return ok;
}

/* an expression in source text a..b (a string's `\(...)`) */
static bool xText(SCx *cx, const char *a, const char *b, XV *v) {
    int snt = g_nt, sp = g_p, sl = g_lim, se = g_end;
    bool ok = lexCore(a, b);
    int to = g_nt;
    if (ok) {
        g_end = to;
        ok = xSub(cx, snt, to, v);
    }
    g_nt = snt;
    g_t[g_nt].k = CS_K_END;
    g_p = sp;
    g_lim = sl;
    g_end = se;
    return ok;
}

/* a temporary name for a closure's parameter: `$0` or `a` reads as `alias` */
static int bindAlias(SCx *cx, const char *name, const char *ty, const char *alias) {
    int mark = cx->nv;
    /* a new entry always: an inner closure's `$0` must not take over the outer one's */
    if (cx->nv >= 600 || strlen(name) >= 48) return mark;
    SVar *v = &cx->v[cx->nv++];
    memset(v, 0, sizeof(*v));
    snprintf(v->name, sizeof(v->name), "%s", name);
    snprintf(v->ty, sizeof(v->ty), "%s", ty);
    v->line = v->end = cx->line;
    snprintf(v->alias, sizeof(v->alias), "%s", alias);
    return mark;
}

static void dropAliases(SCx *cx, int mark) {
    if (mark >= 0 && mark <= cx->nv) cx->nv = mark;
}

static bool mrefApply(SCx *cx, const XV *f, const char *ty, const char *a1, XV *out);
static bool cmp2(const XV *f, XV *c);
static bool cmpNames(int from, int to, const char *p);
static bool cmpSameBut(int xa, int ya, int n, const char *pa, const char *pb);
static bool rustBestBy(SCx *cx, XV *l, const char *m, XV *f, XV *v);
static bool rustOptVal(SCx *cx, int from, int to, SFn *F, char *out, size_t n);
static PSCAL_THREAD_LOCAL bool g_rsIfLet; /* an `if let Some(x) = ...` reads its value: the value may be named x */
static bool linqSort(SCx *cx, XV *r, const char *m, XV *f, XV *v);

/* a closure's body as one expression, its parameters read as a1 (and a2) */
static bool xCloBody(SCx *cx, const XV *f, const char *ty1, const char *a1, const char *ty2, const char *a2, XV *out) {
    if (f->mref) return !a2 && mrefApply(cx, f, ty1, a1, out);
    int mark = cx->nv;
    if (f->ntp > 0) {
        /* Rust's `|(n, _)|` on a tuple's row: each name its field; on a map's entry, its key and value (round 1428) */
        STy *R = findTy(cx, ty1);
        bool ent = R && R->nf == 2 && !strcmp(R->fn[0], "Key") && !strcmp(R->fn[1], "Value") && f->ntp == 2;
        if (!R || !(R->tup || ent) || a2 || f->ntp > R->nf) return false;
        for (int i = 0; i < f->ntp; i++) {
            if (!strcmp(f->tp[i], "_")) continue;
            char fa[96];
            if (snprintf(fa, sizeof(fa), "%s.%s", a1, R->fn[i]) >= (int)sizeof(fa)) return false;
            bindAlias(cx, f->tp[i], R->ft[i], fa);
        }
        bool ok = xSub(cx, f->cloFrom, f->cloTo, out);
        dropAliases(cx, mark);
        return ok;
    }
    STy *E = findTy(cx, ty1);
    if (f->ncp == 2 && !a2 && E && E->nf == 2 && !strcmp(E->fn[0], "Key") && !strcmp(E->fn[1], "Value")) {
        /* `{ (k, v) in ... }` on a map's entry: its key and its value */
        char ka[64], va[64];
        snprintf(ka, sizeof(ka), "%s.Key", a1);
        snprintf(va, sizeof(va), "%s.Value", a1);
        bindAlias(cx, f->cp[0], "Text", ka);
        bindAlias(cx, f->cp[1], E->ft[1], va);
        int from = f->cloFrom, to = f->cloTo;
        if (tIs(from, "return")) from++;
        bool ok = xSub(cx, from, to, out);
        dropAliases(cx, mark);
        return ok;
    }
    if (f->ncp >= 1) bindAlias(cx, f->cp[0], ty1, a1);
    else bindAlias(cx, "$0", ty1, a1);
    if (f->ncp >= 2) bindAlias(cx, f->cp[1], ty2 ? ty2 : ty1, a2 ? a2 : a1);
    else if (a2) bindAlias(cx, "$1", ty2 ? ty2 : ty1, a2);
    int from = f->cloFrom, to = f->cloTo;
    if (tIs(from, "return")) from++;
    bool ok = xSub(cx, from, to, out);
    dropAliases(cx, mark);
    return ok;
}

/* the list a pipe builds, into the variable `name` (declared when decl) */
static bool pipeInto(SCx *cx, XV *v, const char *name, bool decl, char *o, size_t n) {
    char keep[600], body[1300];
    snprintf(keep, sizeof(keep), "%s = %s + [%s];", name, name, v->cur);
    const char *at = strstr(v->body, "@@");
    if (!at) return false;
    snprintf(body, sizeof(body), "%.*s%s%s", (int)(at - v->body), v->body, keep, at + 2);
    (void)cx;
    int r = decl ? snprintf(o, n, "let %s: %s[] = []; loop %s in %s { %s }", name, v->t, v->ev, v->src, body)
                 : snprintf(o, n, "%s = []; loop %s in %s { %s }", name, v->ev, v->src, body);
    return r > 0 && (size_t)r < n;
}

/* a pipe made a plain list: built into a new variable before the statement */
static bool settle(SCx *cx, XV *v, const char *hint) {
    if (!v->pipe) return true;
    char nm[48], st[1500], hb[48];
    snprintf(hb, sizeof(hb), "%s", hint && *hint ? hint : "items");
    /* not the name the statement declares: `let honors = sorted(honors)` would read itself */
    if (cx->declName[0] && !strcmp(hb, cx->declName)) snprintf(hb, sizeof(hb), "%sList", cx->declName);
    freshName(cx, hb, nm, sizeof(nm));
    if (!pipeInto(cx, v, nm, true, st, sizeof(st)) || !preAdd(cx, "%s", st)) return false;
    char t[64];
    snprintf(t, sizeof(t), "%s[]", v->t);
    addVs(cx, nm, t, scopeEnd(cx, cx->line));
    return xset(v, t, CS_P_ATOM, "%s", nm);
}

/* a list as a pipe's source: `loop ev in xs` */
static bool toPipe(SCx *cx, XV *v, const char *evHint) {
    if (v->pipe) return true;
    if (!isList(v->t)) return false;
    char et[64], ev[48];
    elemOf(v->t, et, sizeof(et));
    size_t sl = strlen(v->s);
    if (evHint && *evHint) freshName(cx, evHint, ev, sizeof(ev));
    else if (wordOnly(v->s) && sl > 2 && v->s[sl - 1] == 's') singular(cx, v->s, ev, sizeof(ev));
    else if (findTy(cx, et)) {
        char b[48];
        lowFirst(et, b, sizeof(b));
        freshName(cx, b, ev, sizeof(ev));
    } else if (cx->declName[0]) singular(cx, cx->declName, ev, sizeof(ev));
    else freshName(cx, "x", ev, sizeof(ev));
    char src[300];
    snprintf(src, sizeof(src), "%s", v->s);
    SVar *iv = addVs(cx, ev, et, cx->line);
    if (iv) iv->line = cx->line;
    xset(v, et, CS_P_ATOM, "%s", ev);
    v->pipe = true;
    snprintf(v->src, sizeof(v->src), "%s", src);
    snprintf(v->ev, sizeof(v->ev), "%s", ev);
    snprintf(v->body, sizeof(v->body), "@@");
    snprintf(v->cur, sizeof(v->cur), "%s", ev);
    return true;
}

/* put `step` where the pipe keeps its item: `@@` becomes step, which holds its own `@@` */
static bool pipeWrap(XV *v, const char *step) {
    char nb[700];
    const char *at = strstr(v->body, "@@");
    if (!at) return false;
    int r = snprintf(nb, sizeof(nb), "%.*s%s%s", (int)(at - v->body), v->body, step, at + 2);
    if (r < 0 || (size_t)r >= sizeof(nb)) return false;
    memcpy(v->body, nb, (size_t)r + 1);
    return true;
}

/* the pipe's item as a closure's parameter: a word, or bound to one first */
static bool pipeItem(SCx *cx, XV *v, char *o, size_t n) {
    if (wordOnly(v->cur)) {
        snprintf(o, n, "%s", v->cur);
        return true;
    }
    char nm[48], st[400];
    freshName(cx, "item", nm, sizeof(nm));
    snprintf(st, sizeof(st), "let %s: %s = %s; @@", nm, v->t, v->cur);
    if (!pipeWrap(v, st)) return false;
    snprintf(v->cur, sizeof(v->cur), "%s", nm);
    snprintf(o, n, "%s", nm);
    return true;
}

/* `.map { f }`, `.filter { f }`, `.compactMap { f }` on a pipe */
static bool pipeStep(SCx *cx, XV *v, const char *m, XV *f) {
    char item[48];
    if (!pipeItem(cx, v, item, sizeof(item))) return false;
    char sp[1500], dn[48];
    snprintf(sp, sizeof(sp), "%s", cx->pre);
    snprintf(dn, sizeof(dn), "%s", cx->declName);
    if (dn[0] && !cx->anon[0]) snprintf(cx->anon, sizeof(cx->anon), "%s", dn);
    cx->pre[0] = '\0';
    cx->declName[0] = '\0';
    XV b;
    bool ok = xCloBody(cx, f, v->t, item, NULL, NULL, &b);
    snprintf(cx->declName, sizeof(cx->declName), "%s", dn);
    char inner[1500];
    snprintf(inner, sizeof(inner), "%s", cx->pre);
    snprintf(cx->pre, sizeof(cx->pre), "%s", sp);
    if (!ok || b.pipe || b.clo) return false;
    char st[700];
    if (!strcmp(m, "filter")) {
        if (strcmp(b.t, "Bool")) return false;
        snprintf(st, sizeof(st), "%sif %s { @@ }", inner, b.s);
        return pipeWrap(v, st);
    }
    if (!strcmp(m, "compactMap")) {
        if (!b.opt) return false;
        snprintf(st, sizeof(st), "%sif %s { @@ }", inner, b.has);
        if (!pipeWrap(v, st)) return false;
        snprintf(v->cur, sizeof(v->cur), "%s", b.s);
        snprintf(v->t, sizeof(v->t), "%s", b.t);
        return true;
    }
    if (b.opt) return false;
    if (*inner) {
        /* the statements the step needs go before the item is kept */
        snprintf(st, sizeof(st), "%s@@", inner);
        if (!pipeWrap(v, st)) return false;
    }
    snprintf(v->cur, sizeof(v->cur), "%s", b.s);
    snprintf(v->t, sizeof(v->t), "%s", b.t);
    return true;
}

typedef struct {
    char lab[32];
    XV v;
    /* `out var n`, `out int n` (outNew, outTy) or `out n` */
    bool out, outNew;
    char outName[48], outTy[64];
} XArg;

static int xArgs(SCx *cx, int open, XArg *a, int max);

/* Rust's (part_r.c): its atoms, its methods, its closures; the type a turbofish names, `parse::<f64>()` */
static bool rustAtom(SCx *cx, int i, XV *v, bool *handled);
static int rustMember(SCx *cx, XV *r, const char *m, XArg *a, int na, bool call, XV *v, char *mo, size_t mn, bool *callo);
static bool rustLambda(int s, int e, XV *v);
static PSCAL_THREAD_LOCAL char g_turbo[64];

static const struct {
    const char *name, *ret;
} kBuiltins[] = { { "length", "Int" },        { "has", "Bool" },          { "keys", "Text[]" },
                  { "lower", "Text" },        { "upper", "Text" },        { "trim", "Text" },
                  { "split", "Text[]" },      { "join", "Text" },         { "contains", "Bool" },
                  { "int_to_text", "Text" },  { "real_to_text", "Text" }, { "format_float", "Text" },
                  { "real", "Real" },         { "int", "Int" },           { "starts_with", "Bool" },
                  { "ends_with", "Bool" },    { "parse_int", "Int" },     { "parse_float", "Real" },
                  { "replace", "Text" },      { "round", "Int" },         { "floor", "Int" },
                  { "ceil", "Int" },          { "trunc", "Int" },         { "sqrt", "Real" },
                  /* a character's class, which the C++ rewrite gives for `isalpha(c)` and the like (a model tester's
                     C++ series, walked ahead of round 1456) */
                  { "is_alpha", "Bool" },     { "is_digit", "Bool" },     { "is_space", "Bool" },
                  { "is_alnum", "Bool" },     { "is_upper", "Bool" },     { "is_lower", "Bool" },
                  { NULL, NULL } };

/* an Aether builtin left as it is: `length(xs)`, `sorted(keys(m))` */
static bool xBuiltin(SCx *cx, const char *nm, XArg *a, int na, XV *v) {
    char args[1300];
    SBuf b;
    binit(&b, args, sizeof(args));
    for (int i = 0; i < na; i++) {
        if (a[i].v.pipe && !settle(cx, &a[i].v, cx->declName)) return false;
        bputf(&b, "%s%s", i ? ", " : "", a[i].v.s);
    }
    if (!b.ok) return false;
    if (!strcmp(nm, "get") && na == 3 && isMap(a[0].v.t)) {
        /* a draft's `get(m, k, 0)` */
        char vt[64];
        valOf(a[0].v.t, vt, sizeof(vt));
        return xset(v, vt, CS_P_ATOM, "get(%s)", args);
    }
    if (!strcmp(nm, "sorted") || !strcmp(nm, "sorted_desc") || !strcmp(nm, "reversed") || !strcmp(nm, "values") ||
        !strcmp(nm, "sorted_by") || !strcmp(nm, "sorted_by_desc") || !strcmp(nm, "unique")) {
        if (na < 1) return false;
        char t[64];
        if (!strcmp(nm, "values")) {
            char vt[64];
            valOf(a[0].v.t, vt, sizeof(vt));
            if (!vt[0]) return false;
            snprintf(t, sizeof(t), "%s[]", vt);
        } else snprintf(t, sizeof(t), "%s", a[0].v.t);
        if (!strcmp(nm, "sorted") && na == 1 && !strncmp(args, "sorted(", 7)) {
            /* `sorted(sorted(keys(m)))` is `sorted(keys(m))` (round 1400) */
            int d = 0;
            bool str = false, whole = true;
            for (const char *p = args + 6; *p; p++) {
                if (str) {
                    if (*p == '\\' && p[1]) p++;
                    else if (*p == '"') str = false;
                } else if (*p == '"') str = true;
                else if (*p == '(') d++;
                else if (*p == ')' && --d == 0 && p[1]) whole = false;
            }
            if (whole) return xset(v, t, CS_P_ATOM, "%s", args);
        }
        return xset(v, t, CS_P_ATOM, "%s(%s)", nm, args);
    }
    if (!strcmp(nm, "abs") || !strcmp(nm, "sum") || !strcmp(nm, "min_of") || !strcmp(nm, "max_of")) {
        if (na < 1) return false;
        char t[64];
        if (isList(a[0].v.t)) elemOf(a[0].v.t, t, sizeof(t));
        else snprintf(t, sizeof(t), "%s", a[0].v.t);
        return xset(v, t, CS_P_ATOM, "%s(%s)", nm, args);
    }
    if (!strcmp(nm, "try_parse_int") || !strcmp(nm, "try_parse_real")) return false;
    for (int i = 0; kBuiltins[i].name; i++)
        if (!strcmp(nm, kBuiltins[i].name)) return xset(v, kBuiltins[i].ret, CS_P_ATOM, "%s(%s)", nm, args);
    return false;
}

/* a .NET format, `F2`, `0.00`, `D`: x as text in it */
static bool fmtSpec(XV *x, const char *sp, size_t sn, XV *v) {
    char s[16];
    while (sn && isspace((unsigned char)*sp)) {
        sp++;
        sn--;
    }
    while (sn && isspace((unsigned char)sp[sn - 1])) sn--;
    if (!sn || sn >= sizeof(s)) return false;
    snprintf(s, sizeof(s), "%.*s", (int)sn, sp);
    int prec = -1;
    if ((s[0] == 'F' || s[0] == 'f') && (!s[1] || (isdigit((unsigned char)s[1]) && !s[2]))) prec = s[1] ? s[1] - '0' : 2;
    else if (!strcmp(s, "0")) prec = 0;
    else if (!strncmp(s, "0.", 2)) {
        int k = 2;
        while (s[k] == '0') k++;
        if (s[k] || k == 2) return false;
        prec = k - 2;
    } else if ((s[0] == 'D' || s[0] == 'd') && !s[1] && !strcmp(x->t, "Int"))
        return xset(v, "Text", CS_P_ATOM, "int_to_text(%s)", x->s);
    if (prec < 0) return false;
    XV y = *x;
    asReal(&y);
    if (strcmp(y.t, "Real")) return false;
    return xset(v, "Text", CS_P_ATOM, "format_float(%s, %d)", y.s, prec);
}

/* a call of a function: `Score(a, b)` */
static bool xCall(SCx *cx, const char *nm, XArg *a, int na, XV *v) {
    SFn *F = findFn(cx, nm);
    if (F && F->outName[0]) {
        /* `TryParseMove(line, out var m)`: the pair before the line, and the `Bool` it gives (round 1420) */
        if (na != F->np + 1 || !a[na - 1].out) return false;
        char args[1300];
        SBuf b;
        binit(&b, args, sizeof(args));
        for (int i = 0; i < F->np; i++) {
            if (a[i].v.pipe || a[i].v.opt || a[i].out) return false;
            XV x = a[i].v;
            if (!strcmp(F->pt[i], "Real")) asReal(&x);
            bputf(&b, "%s%s", i ? ", " : "", x.s);
        }
        if (!b.ok) return false;
        XArg *oa = &a[na - 1];
        char ok[48], okb[64];
        snprintf(okb, sizeof(okb), "%sOk", oa->outName);
        freshName(cx, okb, ok, sizeof(ok));
        if (oa->outNew) {
            if (oa->outTy[0] && strcmp(oa->outTy, F->ret)) return false;
            if (!preAdd(cx, "let (%s, %s) = %s(%s);", oa->outName, ok, nm, args)) return false;
            addVs(cx, oa->outName, F->ret, scopeEnd(cx, cx->line));
        } else {
            SVar *ov = findVs(cx, oa->outName);
            char tn[48], tb[64];
            if (!ov || strcmp(ov->ty, F->ret)) return false;
            snprintf(tb, sizeof(tb), "%sTry", oa->outName);
            freshName(cx, tb, tn, sizeof(tn));
            if (!preAdd(cx, "let (%s, %s) = %s(%s); %s = %s;", tn, ok, nm, args, oa->outName, tn)) return false;
        }
        addVs(cx, ok, "Bool", scopeEnd(cx, cx->line));
        cx->forms |= CS_F_OPT;
        return xset(v, "Bool", CS_P_ATOM, "%s", ok);
    }
    if (F && F->opt) {
        char args[1300];
        SBuf b;
        binit(&b, args, sizeof(args));
        if (na != F->np) return false;
        for (int i = 0; i < na; i++) {
            if (a[i].v.pipe || a[i].v.opt || a[i].out) return false;
            XV x = a[i].v;
            if (!strcmp(F->pt[i], "Real")) asReal(&x);
            bputf(&b, "%s%s", i ? ", " : "", x.s);
        }
        if (!b.ok) return false;
        char nv[48], ok[48], okb[64];
        freshName(cx, cx->declName[0] ? cx->declName : "value", nv, sizeof(nv));
        snprintf(okb, sizeof(okb), "%sOk", nv);
        freshName(cx, okb, ok, sizeof(ok));
        if (!preAdd(cx, "let (%s, %s) = %s(%s);", nv, ok, nm, args)) return false;
        /* both names are taken: a second call in the scope takes others */
        if (g_rust) addVs(cx, nv, F->ret, scopeEnd(cx, cx->line));
        addVs(cx, ok, "Bool", scopeEnd(cx, cx->line));
        xset(v, F->ret, CS_P_ATOM, "%s", nv);
        v->opt = true;
        snprintf(v->has, sizeof(v->has), "%s", ok);
        cx->forms |= CS_F_OPT;
        return true;
    }
    if (F) {
        char args[1300];
        SBuf b;
        binit(&b, args, sizeof(args));
        if (na != F->np) return false;
        for (int i = 0; i < na; i++) {
            if (a[i].out) return false;
            if (a[i].v.pipe && !settle(cx, &a[i].v, F->pn[i])) return false;
            XV x = a[i].v;
            if (!strcmp(F->pt[i], "Real")) asReal(&x);
            bputf(&b, "%s%s", i ? ", " : "", x.s);
        }
        if (!b.ok) return false;
        return xset(v, F->ret[0] ? F->ret : "Void", CS_P_ATOM, "%s(%s)", nm, args);
    }
    for (int i = 0; i < na; i++)
        if (a[i].out || a[i].v.clo) return false;
    return xBuiltin(cx, nm, a, na, v);
}

/* `int.TryParse(s, out var n)`: the parse before the line, and the `Bool` it gives */
static bool xTryParse(SCx *cx, bool whole, XArg *a, int na, XV *v) {
    if (na != 2 || a[0].out || !a[1].out || strcmp(a[0].v.t, "Text")) return false;
    const char *fn = whole ? "try_parse_int" : "try_parse_real";
    const char *ty = whole ? "Int" : "Real";
    char ok[48], okb[64];
    snprintf(okb, sizeof(okb), "%sOk", a[1].outName);
    freshName(cx, okb, ok, sizeof(ok));
    if (a[1].outNew) {
        if (a[1].outTy[0] && strcmp(a[1].outTy, ty)) return false;
        if (!preAdd(cx, "let (%s, %s) = %s(%s);", a[1].outName, ok, fn, a[0].v.s)) return false;
        addVs(cx, a[1].outName, ty, scopeEnd(cx, cx->line));
    } else {
        SVar *ov = findVs(cx, a[1].outName);
        char tn[48], tb[64];
        if (!ov || strcmp(ov->ty, ty)) return false;
        snprintf(tb, sizeof(tb), "%sTry", a[1].outName);
        freshName(cx, tb, tn, sizeof(tn));
        if (!preAdd(cx, "let (%s, %s) = %s(%s); %s = %s;", tn, ok, fn, a[0].v.s, a[1].outName, tn)) return false;
    }
    addVs(cx, ok, "Bool", scopeEnd(cx, cx->line));
    cx->forms |= CS_F_TRY;
    return xset(v, "Bool", CS_P_ATOM, "%s", ok);
}

/* a list's items as text, for `string.Join` */
static bool textItems(SCx *cx, XV *l, const char *hint) {
    if (l->pipe) {
        if (strcmp(l->t, "Text")) {
            if (!strcmp(l->t, "Int")) snprintf(l->cur, sizeof(l->cur), "int_to_text(%s)", l->cur);
            else if (!strcmp(l->t, "Real")) snprintf(l->cur, sizeof(l->cur), "real_to_text(%s)", l->cur);
            else return false;
            snprintf(l->t, sizeof(l->t), "Text");
        }
        return settle(cx, l, hint);
    }
    if (!strcmp(l->t, "Text[]")) return true;
    if (strcmp(l->t, "Int[]") && strcmp(l->t, "Real[]")) return false;
    bool in = !strcmp(l->t, "Int[]");
    if (!toPipe(cx, l, NULL)) return false;
    snprintf(l->cur, sizeof(l->cur), "%s(%s)", in ? "int_to_text" : "real_to_text", l->ev);
    snprintf(l->t, sizeof(l->t), "Text");
    return settle(cx, l, hint);
}

/* a class name's static member at i: `string.Join(...)`, `int.TryParse(...)`, `Math.Max(...)` */
static bool isStaticClass(const char *c) {
    static const char *const k[] = { "string", "String", "int", "Int32", "long", "Int64", "double", "Double", "decimal",
                                     "Decimal", "float", "Single", "Math", "Convert", "Enumerable", "Console", NULL };
    for (int i = 0; k[i]; i++)
        if (!strcmp(c, k[i])) return true;
    static const char *const j[] = { "Integer", "Long", "Float", "Boolean", "Character", "Collectors", "Arrays",
                                     "Collections", "List", "Set", "Comparator", NULL };
    for (int i = 0; g_java && j[i]; i++)
        if (!strcmp(c, j[i])) return true;
    return false;
}

/* Java's `printf` and `String.format`: the format's pieces, from its literal (Aether's quotes) and its arguments.
 * pieces: `println`'s arguments; else one Text, `"a: " + x`. nl: the format ends with `%n` or `\n`. */
static bool fmtPieces(const char *lit, XArg *a, int na, bool pieces, char *out, size_t n, bool *nl) {
    size_t ll = strlen(lit);
    if (ll < 2 || lit[0] != '"' || lit[ll - 1] != '"') return false;
    const char *c = lit + 1, *e = lit + ll - 1;
    *nl = false;
    if (e - c >= 2 && e[-2] == '%' && e[-1] == 'n') {
        *nl = true;
        e -= 2;
    } else if (e - c >= 2 && e[-2] == '\\' && e[-1] == 'n') {
        *nl = true;
        e -= 2;
    }
    SBuf o;
    binit(&o, out, n);
    int ai = 0, np = 0;
    const char *seg = c;
    while (c <= e) {
        if (c < e && *c != '%') {
            c++;
            continue;
        }
        if (c > seg) {
            bputf(&o, "%s\"%.*s\"", np++ ? (pieces ? ", " : " + ") : "", (int)(c - seg), seg);
        }
        if (c == e) break;
        c++;
        if (*c == '%') {
            bputf(&o, "%s\"%%\"", np++ ? (pieces ? ", " : " + ") : "");
            seg = ++c;
            continue;
        }
        int prec = -1, width = -1;
        bool left = false, zero = false;
        /* `%02d`, `%-10s`, `%6.1f`: a width, filled with `0` or spaces (a model tester's Java series, round 1424) */
        while (*c == '-' || *c == '0') {
            if (*c == '-') left = true;
            else zero = true;
            c++;
        }
        if (isdigit((unsigned char)*c)) {
            width = 0;
            while (isdigit((unsigned char)*c)) width = width * 10 + (*c++ - '0');
            if (width > 80) return false;
        } else if (left || zero)
            return false;
        if (*c == '.') {
            c++;
            if (!isdigit((unsigned char)*c)) return false;
            prec = 0;
            while (isdigit((unsigned char)*c)) prec = prec * 10 + (*c++ - '0');
        }
        char k = *c++;
        if (ai >= na || a[ai].v.opt || a[ai].v.pipe || a[ai].v.clo) return false;
        XV x = a[ai++].v;
        if (width > 0) {
            char pc[700];
            if (k == 'f') {
                if (!isNum(x.t)) return false;
                bool half = g_java && !g_cpp && !strcmp(x.t, "Real");
                asReal(&x);
                if (half) snprintf(pc, sizeof(pc), "format_float(round_to(%s, %d), %d)", x.s, prec < 0 ? 6 : prec, prec < 0 ? 6 : prec);
                else snprintf(pc, sizeof(pc), "format_float(%s, %d)", x.s, prec < 0 ? 6 : prec);
            } else if ((k == 'd' && prec < 0 && !strcmp(x.t, "Int")) || (k == 's' && prec < 0 && x.t[0])) {
                if (!asText(&x)) return false;
                snprintf(pc, sizeof(pc), "%s", x.s);
            } else return false;
            if (zero && (left || k == 's')) return false;
            const char *fill = zero ? "\"0\"" : "\" \"";
            if (left) bputf(&o, "%s%s + repeat(%s, %d - length(%s))", np++ ? (pieces ? ", " : " + ") : "", pc, fill, width, pc);
            else bputf(&o, "%srepeat(%s, %d - length(%s)) + %s", np++ ? (pieces ? ", " : " + ") : "", fill, width, pc, pc);
            seg = c;
            continue;
        }
        if (k == 'f') {
            if (!isNum(x.t)) return false;
            bool half = g_java && !g_cpp && !strcmp(x.t, "Real");
            asReal(&x);
            /* Java rounds a half up, `format_float` the stored value to even (round 1375) */
            if (half) bputf(&o, "%sformat_float(round_to(%s, %d), %d)", np++ ? (pieces ? ", " : " + ") : "", x.s,
                            prec < 0 ? 6 : prec, prec < 0 ? 6 : prec);
            else bputf(&o, "%sformat_float(%s, %d)", np++ ? (pieces ? ", " : " + ") : "", x.s, prec < 0 ? 6 : prec);
        } else if ((k == 'd' && prec < 0 && !strcmp(x.t, "Int")) || (k == 's' && prec < 0 && x.t[0])) {
            if (!pieces && !asText(&x)) return false;
            if (!pieces) paren(&x, CS_P_ADD + 1);
            bputf(&o, "%s%s", np++ ? (pieces ? ", " : " + ") : "", x.s);
        } else return false;
        seg = c;
    }
    if (ai != na) return false;
    if (!np) bput(&o, "\"\"");
    return o.ok;
}

/* a comparator's next key, from the closure f */
static bool ckAdd(XV *v, const XV *f, bool desc) {
    if (!v->cmpr || v->nck >= 3 || !f->clo) return false;
    int k = v->nck++;
    v->ck[k].from = f->cloFrom;
    v->ck[k].to = f->cloTo;
    v->ck[k].ncp = f->ncp;
    snprintf(v->ck[k].cp, sizeof(v->ck[k].cp), "%s", f->ncp ? f->cp[0] : "");
    v->ck[k].mref = f->mref;
    v->ck[k].desc = desc;
    snprintf(v->ck[k].mrT, sizeof(v->ck[k].mrT), "%s", f->mrT);
    snprintf(v->ck[k].mrM, sizeof(v->ck[k].mrM), "%s", f->mrM);
    return true;
}

/* a comparator's key k as a closure */
static void ckClo(const XV *c, int k, XV *f) {
    memset(f, 0, sizeof(*f));
    f->clo = true;
    f->cloFrom = c->ck[k].from;
    f->cloTo = c->ck[k].to;
    f->ncp = c->ck[k].ncp;
    snprintf(f->cp[0], sizeof(f->cp[0]), "%s", c->ck[k].cp);
    f->mref = c->ck[k].mref;
    snprintf(f->mrT, sizeof(f->mrT), "%s", c->ck[k].mrT);
    snprintf(f->mrM, sizeof(f->mrM), "%s", c->ck[k].mrM);
}

static bool xStatic(SCx *cx, int i, XV *v) {
    char cl[32], m[32];
    tokText(i, cl, sizeof(cl));
    tokText(i + 2, m, sizeof(m));
    g_p = i + 3;
    /* `List.of(...)` may hold a task's whole input */
    XArg *a = (XArg *)calloc(40, sizeof(XArg));
    if (!a) return false;
    int na = 0;
    bool call = false;
    if (at("(")) {
        call = true;
        na = xArgs(cx, g_p, a, 40);
    }
    bool ok = false;
    bool isStr = !strcmp(cl, "string") || !strcmp(cl, "String");
    bool isInt = !strcmp(cl, "int") || !strcmp(cl, "Int32") || !strcmp(cl, "long") || !strcmp(cl, "Int64") ||
                 (g_java && (!strcmp(cl, "Integer") || !strcmp(cl, "Long")));
    bool isReal = !strcmp(cl, "double") || !strcmp(cl, "Double") || !strcmp(cl, "decimal") || !strcmp(cl, "Decimal") ||
                  !strcmp(cl, "float") || !strcmp(cl, "Single") || (g_java && !strcmp(cl, "Float"));
    if (na < 0) goto done;
    if (isStr && call && g_java && !strcmp(m, "valueOf") && na == 1 && !a[0].v.opt && !a[0].v.pipe) {
        *v = a[0].v;
        ok = asText(v);
    } else if (isStr && call && g_java && !strcmp(m, "format") && na >= 1 && a[0].v.s[0] == '"' && !strcmp(a[0].v.t, "Text")) {
        char s[1300];
        bool nl;
        cx->forms |= CS_F_FMT;
        ok = fmtPieces(a[0].v.s, a + 1, na - 1, false, s, sizeof(s), &nl) && !nl && xset(v, "Text", CS_P_ADD, "%s", s);
    } else if (isStr && call) {
        if ((!strcmp(m, "Join") || (g_java && !strcmp(m, "join"))) && na == 2 && !strcmp(a[0].v.t, "Text")) {
            XV l = a[1].v;
            char hint[48];
            snprintf(hint, sizeof(hint), "%s", cx->declName[0] ? cx->declName : "parts");
            if (cx->declName[0]) snprintf(hint, sizeof(hint), "%sParts", cx->declName);
            if (!textItems(cx, &l, hint)) goto done;
            cx->forms |= CS_F_METHOD;
            ok = xset(v, "Text", CS_P_ATOM, "join(%s, %s)", l.s, a[0].v.s);
        } else if ((!strcmp(m, "IsNullOrEmpty") || !strcmp(m, "IsNullOrWhiteSpace")) && na == 1 &&
                   !strcmp(a[0].v.t, "Text")) {
            cx->forms |= CS_F_METHOD;
            if (m[8] == 'E') {
                XV x = a[0].v;
                paren(&x, CS_P_ADD);
                ok = xset(v, "Bool", CS_P_CMP, "%s == \"\"", x.s);
            } else ok = xset(v, "Bool", CS_P_CMP, "trim(%s) == \"\"", a[0].v.s);
        } else if (!strcmp(m, "Concat") && na >= 1) {
            char s[1300];
            SBuf b;
            binit(&b, s, sizeof(s));
            for (int k = 0; k < na; k++) {
                XV x = a[k].v;
                if (x.pipe || x.opt || !asText(&x)) goto done;
                paren(&x, CS_P_ADD + 1);
                bputf(&b, "%s%s", k ? " + " : "", x.s);
            }
            ok = b.ok && xset(v, "Text", na > 1 ? CS_P_ADD : CS_P_ATOM, "%s", s);
        }
    } else if (isStr && !call && !strcmp(m, "Empty")) ok = xset(v, "Text", CS_P_ATOM, "\"\"");
    else if ((isInt || isReal) && call) {
        if ((!strcmp(m, "Parse") || (g_java && (!strcmp(m, "parseInt") || !strcmp(m, "parseLong") ||
                                                !strcmp(m, "parseDouble") || !strcmp(m, "parseFloat") ||
                                                !strcmp(m, "valueOf")))) &&
            na == 1 && !strcmp(a[0].v.t, "Text")) {
            cx->forms |= CS_F_CONV;
            ok = xset(v, isInt ? "Int" : "Real", CS_P_ATOM, "%s(%s)", isInt ? "parse_int" : "parse_float", a[0].v.s);
        } else if (!strcmp(m, "TryParse")) ok = xTryParse(cx, isInt, a, na, v);
    } else if (g_java && !strcmp(cl, "Collectors") && call &&
               (!strcmp(m, "toList") || !strcmp(m, "toUnmodifiableList") || !strcmp(m, "joining"))) {
        /* what `collect(...)` makes: a list as it is, or one text */
        if ((!strcmp(m, "toList") || !strcmp(m, "toUnmodifiableList")) && !na) {
            ok = xset(v, "", CS_P_ATOM, "toList");
            v->sym = true;
        } else if (!strcmp(m, "joining") && na <= 1 && (!na || !strcmp(a[0].v.t, "Text"))) {
            ok = xset(v, "", CS_P_ATOM, "joining");
            v->sym = true;
            snprintf(v->src, sizeof(v->src), "%s", na ? a[0].v.s : "\"\"");
        }
    } else if (g_java && !strcmp(cl, "Collectors") && call && !strcmp(m, "counting") && !na) {
        ok = xset(v, "", CS_P_ATOM, "counting");
        v->sym = true;
    } else if (g_java && !strcmp(cl, "Collectors") && call && na == 1 && a[0].v.clo &&
               (!strcmp(m, "summingInt") || !strcmp(m, "summingLong") || !strcmp(m, "summingDouble"))) {
        /* `groupingBy(f, summingInt(g))`: a map of sums; g kept as a key (a model tester's Java series, round 1424) */
        ok = xset(v, "", CS_P_ATOM, "%s", m);
        v->sym = true;
        v->cmpr = false;
        v->nck = 0;
        v->cmpr = true;
        ok = ok && ckAdd(v, &a[0].v, false);
        v->cmpr = false;
    } else if (g_java && !strcmp(cl, "Collectors") && call && !strcmp(m, "groupingBy") && na >= 1 && na <= 3 &&
               a[0].v.clo) {
        /* `groupingBy(f)`, `groupingBy(f, toList())`, `groupingBy(f, TreeMap::new, counting())`: what `collect`
         * builds, the key's closure kept (a model tester's Java series, round 1375) */
        const char *down = "toList";
        bool good = true, tree = false, ins = false;
        if (na >= 2) {
            XV *d = &a[na - 1].v;
            if (!d->sym || (strcmp(d->s, "toList") && strcmp(d->s, "counting") && strncmp(d->s, "summing", 7)))
                good = false;
            else down = d->s;
        }
        if (na == 3) {
            XV *mk = &a[1].v;
            if (!mk->sym || strcmp(mk->mrM, "new")) good = false;
            else if (!strcmp(mk->mrT, "TreeMap")) tree = true;
            else if (!strcmp(mk->mrT, "LinkedHashMap")) ins = true;
            else if (strcmp(mk->mrT, "HashMap")) good = false;
        }
        if (good) {
            char dn[16];
            snprintf(dn, sizeof(dn), "%s", down);
            *v = a[0].v;
            snprintf(v->s, sizeof(v->s), "groupingBy");
            v->t[0] = '\0';
            v->sym = true;
            v->tree = tree;
            v->ins = ins;
            snprintf(v->src, sizeof(v->src), "%s", dn);
            if (!strncmp(dn, "summing", 7)) {
                /* the sum's closure rides in the first key slot */
                v->nck = 1;
                v->ck[0] = a[na - 1].v.ck[0];
            }
            ok = true;
        }
    } else if (g_java && !strcmp(cl, "Collections") && call && (!strcmp(m, "max") || !strcmp(m, "min")) &&
               (na == 1 || na == 2) && !a[0].v.opt && !a[0].v.clo && !a[0].v.pipe && isList(a[0].v.t)) {
        /* `Collections.max(xs, Comparator.comparingInt(s -> s.minutes))`: the first item with the most, so a sort
           that keeps ties in order and its first item (a model tester's Java series, round 1424) */
        bool mx = m[1] == 'a';
        char et[64];
        elemOf(a[0].v.t, et, sizeof(et));
        if (na == 1) {
            if (isNum(et)) ok = xset(v, et, CS_P_ATOM, "%s(%s)", mx ? "max_of" : "min_of", a[0].v.s);
        } else {
            XV c = a[1].v;
            bool good = true;
            if (c.clo && c.ncp == 2) {
                XV cc;
                good = cmp2(&c, &cc);
                c = cc;
            }
            if (good && c.cmpr && c.nck > 0) {
                XV l = a[0].v;
                for (int k = 0; good && k < c.nck; k++) {
                    XV f, nv;
                    ckClo(&c, k, &f);
                    bool d = c.ck[k].desc != mx;
                    const char *mm = k ? (d ? "ThenByDescending" : "ThenBy") : (d ? "OrderByDescending" : "OrderBy");
                    good = linqSort(cx, &l, mm, &f, &nv);
                    l = nv;
                }
                if (good) ok = xset(v, et, CS_P_ATOM, "%s[0]", l.s);
                cx->forms |= CS_F_SORT;
            }
        }
    } else if (g_java && !strcmp(cl, "Comparator") && call) {
        /* `Comparator.comparing(f)`, `comparing(f, Comparator.reverseOrder())`, `reverseOrder()` */
        if ((!strcmp(m, "comparing") || !strcmp(m, "comparingInt") || !strcmp(m, "comparingDouble") ||
             !strcmp(m, "comparingLong")) &&
            a[0].v.clo && (na == 1 || (na == 2 && a[1].v.sym && !strcmp(a[1].v.s, "reverseOrder")))) {
            xset(v, "", CS_P_ATOM, "comparator");
            v->cmpr = true;
            ok = ckAdd(v, &a[0].v, na == 2);
        } else if ((!strcmp(m, "reverseOrder") || !strcmp(m, "naturalOrder")) && !na) {
            ok = xset(v, "", CS_P_ATOM, "%s", m);
            v->sym = true;
        }
    } else if (g_java && (!strcmp(cl, "List") || !strcmp(cl, "Arrays") || !strcmp(cl, "Set")) && call &&
               (!strcmp(m, "of") || !strcmp(m, "asList")) && na >= 1) {
        char s[1300], et[64];
        SBuf b;
        binit(&b, s, sizeof(s));
        snprintf(et, sizeof(et), "%s", a[0].v.t);
        bool good = et[0] != '\0';
        for (int k = 0; good && k < na; k++) {
            XV x = a[k].v;
            if (x.opt || x.pipe || x.clo) good = false;
            else if (!strcmp(et, "Real")) asReal(&x);
            if (good && !strcmp(x.t, "Real") && !strcmp(et, "Int")) good = false;
            if (good && strcmp(x.t, et)) good = false;
            if (good) bputf(&b, "%s%s", k ? ", " : "", x.s);
        }
        char lt[64];
        snprintf(lt, sizeof(lt), "%s[]", et);
        ok = good && b.ok && xset(v, lt, CS_P_ATOM, "[%s]", s);
    } else if (g_java && !strcmp(cl, "Math") && call && na == 1 && !strcmp(m, "round") && isNum(a[0].v.t)) {
        asReal(&a[0].v);
        ok = xset(v, "Int", CS_P_ATOM, "round(%s)", a[0].v.s);
    } else if (!strcmp(cl, "Math") && call) {
        if (g_java && m[0] && islower((unsigned char)m[0])) m[0] = (char)toupper((unsigned char)m[0]);
        if ((!strcmp(m, "Max") || !strcmp(m, "Min")) && na == 2 && isNum(a[0].v.t) && isNum(a[1].v.t)) {
            if (strcmp(a[0].v.t, a[1].v.t)) {
                asReal(&a[0].v);
                asReal(&a[1].v);
            }
            ok = xset(v, a[0].v.t, CS_P_ATOM, "%s_of([%s, %s])", m[1] == 'a' ? "max" : "min", a[0].v.s, a[1].v.s);
        } else if (!strcmp(m, "Abs") && na == 1 && isNum(a[0].v.t)) ok = xset(v, a[0].v.t, CS_P_ATOM, "abs(%s)", a[0].v.s);
        else if (!strcmp(m, "Sqrt") && na == 1 && isNum(a[0].v.t)) {
            asReal(&a[0].v);
            ok = xset(v, "Real", CS_P_ATOM, "sqrt(%s)", a[0].v.s);
        }
    } else if (!strcmp(cl, "Convert") && call && na == 1) {
        if (!strcmp(m, "ToInt32") && !strcmp(a[0].v.t, "Text")) ok = xset(v, "Int", CS_P_ATOM, "parse_int(%s)", a[0].v.s);
        else if ((!strcmp(m, "ToDouble") || !strcmp(m, "ToDecimal")) && !strcmp(a[0].v.t, "Text"))
            ok = xset(v, "Real", CS_P_ATOM, "parse_float(%s)", a[0].v.s);
        else if ((!strcmp(m, "ToDouble") || !strcmp(m, "ToDecimal")) && isNum(a[0].v.t)) {
            *v = a[0].v;
            asReal(v);
            ok = true;
        } else if (!strcmp(m, "ToString")) {
            *v = a[0].v;
            ok = asText(v);
        }
        if (ok) cx->forms |= CS_F_CONV;
    } else if (!strcmp(cl, "Enumerable") && call && !strcmp(m, "Range") && na == 2 && !strcmp(a[0].v.t, "Int") &&
               !strcmp(a[1].v.t, "Int")) {
        char lo[160], hi[160];
        snprintf(lo, sizeof(lo), "%s", a[0].v.s);
        if (!strcmp(lo, "0")) snprintf(hi, sizeof(hi), "%s", a[1].v.s);
        else {
            paren(&a[1].v, CS_P_ADD + 1);
            snprintf(hi, sizeof(hi), "%s + %s", lo, a[1].v.s);
        }
        ok = xset(v, "Int", CS_P_ATOM, "%s..%s", lo, hi);
        v->rng = true;
        snprintf(v->lo, sizeof(v->lo), "%s", lo);
        snprintf(v->hi, sizeof(v->hi), "%s", hi);
        v->hiIn[0] = '\0';
    }
done:
    free(a);
    return ok;
}

static bool initList(SCx *cx, int init, const char *ty, XV *v);

/* `new T { F = e }`, `new T(a, b)`, `new List<T> { a, b }`, `new Dictionary<string, T>()`, `new[] { a, b }` at i (`new`) */
static bool xNew(SCx *cx, int i, XV *v) {
    int k = i + 1, te;
    char ty[64] = "";
    if (tIs(k, "StringBuilder") && tIs(k + 1, "(")) {
        /* `new StringBuilder()` is `""`, `new StringBuilder(s)` is s (round 1424) */
        int cp = closeOf(k + 1);
        if (cp < 0 || cp >= g_lim) return false;
        if (cp == k + 2) {
            g_p = cp + 1;
            return xset(v, "Text", CS_P_ATOM, "\"\"");
        }
        int sl = g_lim;
        g_lim = cp;
        bool ok = xSub(cx, k + 2, cp, v) && !v->opt && !v->pipe && !v->clo && !strcmp(v->t, "Text");
        g_lim = sl;
        if (!ok) return false;
        g_p = cp + 1;
        return true;
    }
    if (tIs(k, "{") && !g_java && !g_go) {
        /* `new { Project = g.Key, Total = g.Sum(...) }`: a row type named for the name the line declares,
           `ByProjectRow`, declared before the line (round 1418) */
        int cb = closeOf(k);
        if (cb < 0 || cb >= g_lim || !cx->anon[0]) return false;
        char tn[48], cap[40], decl[600];
        capFirst(cx->anon, cap, sizeof(cap));
        snprintf(tn, sizeof(tn), "%sRow", cap);
        STy R;
        memset(&R, 0, sizeof(R));
        snprintf(R.name, sizeof(R.name), "%s", tn);
        char lit[1300];
        SBuf b, d;
        binit(&b, lit, sizeof(lit));
        binit(&d, decl, sizeof(decl));
        bputf(&b, "new %s { ", tn);
        bputf(&d, "type %s {", tn);
        for (int q = k + 1; q < cb;) {
            int e = findTop(q, cb, ",");
            if (e < 0) e = cb;
            if (g_t[q].k != CS_K_ID || !tIs(q + 1, "=") || e <= q + 2 || R.nf >= 16) return false;
            tokText(q, R.fn[R.nf], sizeof(R.fn[0]));
            XV x;
            if (!xSub(cx, q + 2, e, &x) || x.opt || x.clo || x.tup || !x.t[0]) return false;
            if (x.pipe && !settle(cx, &x, R.fn[R.nf])) return false;
            snprintf(R.ft[R.nf], sizeof(R.ft[0]), "%s", x.t);
            bputf(&b, "%s%s: %s", R.nf ? ", " : "", R.fn[R.nf], x.s);
            bputf(&d, " %s: %s;", R.fn[R.nf], x.t);
            R.nf++;
            q = e + 1;
        }
        bput(&b, " }");
        bput(&d, " }");
        if (!R.nf || !b.ok || !d.ok) return false;
        STy *T = findTy(cx, tn);
        if (T) {
            /* a second row of the same name has the same fields */
            if (T->nf != R.nf) return false;
            for (int z = 0; z < R.nf; z++)
                if (strcmp(T->fn[z], R.fn[z]) || strcmp(T->ft[z], R.ft[z])) return false;
        } else {
            size_t u = strlen(cx->tpre);
            if (cx->nty >= 24 || u + strlen(decl) + 2 >= sizeof(cx->tpre)) return false;
            snprintf(cx->tpre + u, sizeof(cx->tpre) - u, "%s ", decl);
            cx->ty[cx->nty++] = R;
        }
        g_p = cb + 1;
        cx->forms |= CS_F_NEW | CS_F_TYPE;
        return xset(v, tn, CS_P_ATOM, "%s", lit);
    }
    if (tIs(k, "[") && tIs(k + 1, "]")) te = k + 2;
    else if (tIs(k, "(")) {
        /* `new()`: the declaration's type */
        if (!cx->declTy[0]) return false;
        snprintf(ty, sizeof(ty), "%s", cx->declTy);
        te = k;
    } else if (g_t[k].k == CS_K_ID && tIs(k + 1, "<") && tIs(k + 2, ">")) {
        /* Java's `new ArrayList<>()`: the declaration's type */
        char gn[32];
        tokText(k, gn, sizeof(gn));
        bool lst = !strcmp(gn, "ArrayList") || !strcmp(gn, "LinkedList") || !strcmp(gn, "List");
        bool mp = !strcmp(gn, "HashMap") || !strcmp(gn, "TreeMap") || !strcmp(gn, "LinkedHashMap") ||
                  !strcmp(gn, "Dictionary") || !strcmp(gn, "SortedDictionary");
        bool set = g_java && (!strcmp(gn, "HashSet") || !strcmp(gn, "LinkedHashSet") || !strcmp(gn, "TreeSet"));
        if (set) {
            /* a `Set<String>` is a map of the items it holds, so `s.add(x)` is `s[x] = true;` in every draft (round
             * 1375) */
            if (strcmp(cx->declTy, "Text[]")) return false;
            snprintf(ty, sizeof(ty), "Map[Text, Bool]");
            cx->forms |= CS_F_MAP;
        } else {
            if (!cx->declTy[0] || !((lst && isList(cx->declTy)) || (mp && isMap(cx->declTy)))) return false;
            snprintf(ty, sizeof(ty), "%s", cx->declTy);
        }
        te = k + 3;
    } else {
        te = typeEnd(k, g_lim);
        if (te < 0 || !swType(cx, g_t[k].a, g_t[te - 1].b, ty, sizeof(ty))) return false;
    }
    bool tree = tIs(k, "TreeMap") || tIs(k, "SortedDictionary") || tIs(k, "TreeSet");
    bool ins = tIs(k, "LinkedHashMap") || tIs(k, "LinkedHashSet");
    int args = -1, init = -1;
    if (te < g_lim && tIs(te, "(")) {
        args = te;
        te = closeOf(te);
        if (te < 0 || te >= g_lim) return false;
        te++;
    }
    if (te < g_lim && tIs(te, "{")) {
        init = te;
        te = closeOf(te);
        if (te < 0 || te >= g_lim) return false;
        te++;
    }
    if (g_java && args >= 0 && init < 0 && closeOf(args) > args + 1 && tIs(k + 1, "<") && tIs(k + 2, ">") &&
        (tIs(k, "ArrayList") || tIs(k, "LinkedList")) && isList(ty)) {
        /* `new ArrayList<>(m.keySet())`: a copy, the list itself (a model tester's Java series, round 1424) */
        int sl = g_lim, ca = closeOf(args);
        g_lim = ca;
        XV x;
        bool ok = xSub(cx, args + 1, ca, &x) && !x.opt && !x.clo;
        g_lim = sl;
        if (!ok || (x.pipe && !settle(cx, &x, cx->declName[0] ? cx->declName : "items")) || strcmp(x.t, ty)) return false;
        *v = x;
        g_p = te;
        return true;
    }
    int after = te;
    cx->forms |= CS_F_NEW;
    STy *T = ty[0] ? findTy(cx, ty) : NULL;
    if (T) {
        char lit[1300];
        SBuf b;
        binit(&b, lit, sizeof(lit));
        bputf(&b, "new %s { ", ty);
        int put = 0;
        bool given[16] = { false };
        if (args >= 0 && closeOf(args) > args + 1) {
            /* a constructor's arguments, in its fields' order */
            XArg *aa = (XArg *)calloc(8, sizeof(XArg));
            if (!aa) return false;
            int na = xArgs(cx, args, aa, 8);
            bool good = na > 0 && (na <= T->nctor || (!T->nctor && na == T->nf && na <= 8));
            for (int q = 0; good && q < na; q++) {
                int f = T->nctor ? T->ctorField[q] : q;
                XV x = aa[q].v;
                if (aa[q].out || x.opt || x.clo || (x.pipe && !settle(cx, &x, T->fn[f]))) good = false;
                else {
                    if (!strcmp(T->ft[f], "Real")) asReal(&x);
                    if (strcmp(x.t, T->ft[f]) && !(x.s[0] == '[' && isList(T->ft[f])) && strcmp(x.s, "{}")) {
                        good = false;
                        break;
                    }
                    bputf(&b, "%s%s: %s", put++ ? ", " : "", T->fn[f], x.s);
                    given[f] = true;
                }
            }
            free(aa);
            if (!good) return false;
        }
        if (init >= 0) {
            int ci = closeOf(init);
            int q = init + 1;
            while (q < ci) {
                int e = findTop(q, ci, ",");
                if (e < 0) e = ci;
                if (e == q) break;
                if (g_t[q].k != CS_K_ID || !(tIs(q + 1, "=") || tIs(q + 1, ":"))) return false;
                char f[32];
                tokText(q, f, sizeof(f));
                int fi = -1;
                for (int z = 0; z < T->nf; z++)
                    if (!strcmp(T->fn[z], f)) fi = z;
                if (fi < 0) return false;
                XV x;
                if (!xSub(cx, q + 2, e, &x) || x.opt || x.clo) return false;
                if (x.pipe && !settle(cx, &x, f)) return false;
                if (!strcmp(T->ft[fi], "Real")) asReal(&x);
                bputf(&b, "%s%s: %s", put++ ? ", " : "", f, x.s);
                given[fi] = true;
                q = e + 1;
            }
        }
        /* a field whose default is not zero */
        for (int f = 0; f < T->nf; f++)
            if (T->fd[f][0] && !given[f]) bputf(&b, "%s%s: %s", put++ ? ", " : "", T->fn[f], T->fd[f]);
        bput(&b, put ? " }" : "}");
        g_p = after;
        return b.ok && xset(v, ty, CS_P_ATOM, "%s", lit);
    }
    if (args >= 0 && closeOf(args) != args + 1) return false;
    if (isMap(ty)) {
        g_p = after;
        if (init < 0) {
            xset(v, ty, CS_P_ATOM, "{}");
            v->tree = tree;
            v->ins = ins;
            return true;
        }
        char vt[64], out[1300];
        valOf(ty, vt, sizeof(vt));
        SBuf o;
        binit(&o, out, sizeof(out));
        bput(&o, "{");
        int ci = closeOf(init), q = init + 1, n = 0;
        while (q < ci) {
            int e = findTop(q, ci, ",");
            if (e < 0) e = ci;
            if (e == q) break;
            XV kx, vx;
            if (tIs(q, "[") && tIs(closeOf(q) + 1, "=")) {
                /* `["a"] = 1` */
                int cq = closeOf(q);
                if (!xSub(cx, q + 1, cq, &kx) || !xSub(cx, cq + 2, e, &vx)) return false;
            } else if (tIs(q, "{") && closeOf(q) == e - 1) {
                /* `{ "a", 1 }` */
                int cm = findTop(q + 1, e - 1, ",");
                if (cm < 0 || !xSub(cx, q + 1, cm, &kx) || !xSub(cx, cm + 1, e - 1, &vx)) return false;
            } else return false;
            if (strcmp(kx.t, "Text") || vx.opt || vx.pipe) return false;
            if (!strcmp(vt, "Real")) asReal(&vx);
            if (strcmp(vx.t, vt)) return false;
            bputf(&o, "%s%s: %s", n++ ? ", " : "", kx.s, vx.s);
            q = e + 1;
        }
        bput(&o, "}");
        return o.ok && xset(v, ty, CS_P_ATOM, "%s", out);
    }
    if (ty[0] && !isList(ty)) return false;
    g_p = after;
    if (init < 0) return ty[0] && xset(v, ty, CS_P_ATOM, "[]");
    return initList(cx, init, ty, v);
}

/* `{ a, b }` at init: a list, of ty when it is given */
static bool initList(SCx *cx, int init, const char *ty, XV *v) {
    char et[64] = "", out[1300];
    if (ty[0]) elemOf(ty, et, sizeof(et));
    SBuf o;
    binit(&o, out, sizeof(out));
    bput(&o, "[");
    int ci = closeOf(init), q = init + 1, n = 0;
    while (q < ci) {
        int e = findTop(q, ci, ",");
        if (e < 0) e = ci;
        if (e == q) break; /* a trailing comma */
        XV x;
        if (!xSub(cx, q, e, &x) || x.opt || x.pipe || x.clo) return false;
        if (!et[0] || (!strcmp(et, "Int") && !strcmp(x.t, "Real"))) snprintf(et, sizeof(et), "%s", x.t);
        if (!strcmp(et, "Real")) asReal(&x);
        if (strcmp(x.t, et)) return false;
        bputf(&o, "%s%s", n++ ? ", " : "", x.s);
        q = e + 1;
    }
    bput(&o, "]");
    if (!o.ok || !et[0]) return false;
    char lt[64];
    snprintf(lt, sizeof(lt), "%s[]", et);
    cx->forms |= CS_F_LIST;
    return xset(v, lt, CS_P_ATOM, "%s", out);
}

/* a map's entries as a list of `<M>Entry { Key; Value }` records, made before the line */
static bool mapEntries(SCx *cx, XV *r, XV *l, bool srt) {
    if (!wordOnly(r->s)) return false;
    char vt[64];
    valOf(r->t, vt, sizeof(vt));
    char et[48], eb[48], ev[48], lst[48], lb[64];
    capFirst(r->s, eb, sizeof(eb));
    /* `by_student` makes `ByStudentEntry` (round 1428) */
    for (char *u = strchr(eb, '_'); u && u[1]; u = strchr(u, '_')) {
        memmove(u, u + 1, strlen(u));
        *u = (char)toupper((unsigned char)*u);
    }
    size_t el = strlen(eb);
    snprintf(eb + el, sizeof(eb) - el, "Entry");
    snprintf(et, sizeof(et), "%s", eb);
    STy *E = findTy(cx, et);
    if (!E) {
        if (cx->nty >= 24) return false;
        E = &cx->ty[cx->nty++];
        memset(E, 0, sizeof(*E));
        snprintf(E->name, sizeof(E->name), "%s", et);
        E->nf = 2;
        snprintf(E->fn[0], sizeof(E->fn[0]), "Key");
        snprintf(E->ft[0], sizeof(E->ft[0]), "Text");
        snprintf(E->fn[1], sizeof(E->fn[1]), "Value");
        snprintf(E->ft[1], sizeof(E->ft[1]), "%s", vt);
        if (!preAdd(cx, "type %s { Key: Text; Value: %s; }", et, vt)) return false;
    }
    snprintf(lb, sizeof(lb), "%sEntries", r->s);
    freshName(cx, lb, lst, sizeof(lst));
    freshName(cx, "key", ev, sizeof(ev));
    if (!preAdd(cx, "let %s: %s[] = []; loop %s in %s(%s)%s { %s = %s + [new %s { Key: %s, Value: %s[%s] }]; }", lst, et,
                ev, srt ? "sorted(keys" : "keys", r->s, srt ? ")" : "", lst, lst, et, ev, r->s, ev))
        return false;
    char lt[64];
    snprintf(lt, sizeof(lt), "%s[]", et);
    addVs(cx, lst, lt, scopeEnd(cx, cx->line));
    xset(l, lt, CS_P_ATOM, "%s", lst);
    cx->forms |= CS_F_MAP;
    return true;
}

static bool isEntryTy(SCx *cx, const char *t) {
    STy *E = findTy(cx, t);
    return E && E->nf == 2 && !strcmp(E->fn[0], "Key") && !strcmp(E->fn[1], "Value");
}

/* the sorts of a LINQ chain, the last key innermost: the sorts are stable */
static bool sortText(XV *v) {
    char cur[1300];
    SBuf c;
    binit(&c, cur, sizeof(cur));
    for (int i = 0; i < v->nsk; i++) bput(&c, v->skd[i] ? "sorted_by_desc(" : "sorted_by(");
    bput(&c, v->srtSrc);
    for (int i = v->nsk - 1; i >= 0; i--) bputf(&c, ", \"%s\")", v->skf[i]);
    if (!c.ok) return false;
    snprintf(v->s, sizeof(v->s), "%s", cur);
    v->pr = CS_P_ATOM;
    return true;
}

/* `.OrderBy(x => x.F)`, `.OrderByDescending(...)`, `.ThenBy(...)`: a sort by fields, kept open for the next key */
static bool linqSort(SCx *cx, XV *r, const char *m, XV *f, XV *v) {
    bool then = !strncmp(m, "Then", 4);
    bool desc = strstr(m, "Descending") != NULL;
    if (then && !r->srt) return false;
    if (!then && isMap(r->t)) {
        XV l;
        if (!mapEntries(cx, r, &l, false)) return false;
        *r = l;
    }
    if (!then && r->pipe && !settle(cx, r, cx->declName[0] ? cx->declName : "items")) return false;
    if (!isList(r->t)) return false;
    char et[64];
    elemOf(r->t, et, sizeof(et));
    XV k;
    if (!xCloBody(cx, f, et, "zzK", NULL, NULL, &k) || k.opt || k.pipe) return false;
    char field[32] = "";
    if (!strcmp(k.s, "zzK")) {
        /* a list of numbers or texts by itself */
        if (then || findTy(cx, et)) return false;
        cx->forms |= CS_F_SORT | CS_F_LINQ;
        return xset(v, r->t, CS_P_ATOM, "%s(%s)", desc ? "sorted_desc" : "sorted", r->s);
    }
    if (strncmp(k.s, "zzK.", 4) || !wordOnly(k.s + 4) || !findTy(cx, et)) return false;
    snprintf(field, sizeof(field), "%s", k.s + 4);
    char t[64];
    snprintf(t, sizeof(t), "%s", r->t);
    if (then) {
        *v = *r;
        if (v->nsk >= 4) return false;
    } else {
        char src[300];
        snprintf(src, sizeof(src), "%s", r->s);
        xset(v, t, CS_P_ATOM, "%s", src);
        snprintf(v->srtSrc, sizeof(v->srtSrc), "%s", src);
        v->srt = true;
        v->nsk = 0;
    }
    snprintf(v->skf[v->nsk], sizeof(v->skf[0]), "%s", field);
    v->skd[v->nsk] = desc;
    v->nsk++;
    cx->forms |= CS_F_SORT | CS_F_LINQ;
    return sortText(v);
}

/* `xs.Sum()`, `xs.Max(x => x.N)`, `xs.Count(x => c)`, `xs.Any()`, `xs.First()` */
static bool linqAgg(SCx *cx, XV *r, const char *m, XV *f, XV *v) {
    XV l = *r;
    l.srt = false;
    bool test = !strcmp(m, "Count") || !strcmp(m, "Any") || !strcmp(m, "All") || !strcmp(m, "First") ||
                !strcmp(m, "Last") || !strcmp(m, "FirstOrDefault");
    char hint[48];
    snprintf(hint, sizeof(hint), "%sItems", cx->declName[0] ? cx->declName : "");
    if (!cx->declName[0]) snprintf(hint, sizeof(hint), "items");
    if (f) {
        if (!toPipe(cx, &l, NULL)) return false;
        if (!strcmp(m, "All")) {
            /* the items the test fails */
            char item[48];
            if (!pipeItem(cx, &l, item, sizeof(item))) return false;
            XV c;
            if (!xCloBody(cx, f, l.t, item, NULL, NULL, &c) || strcmp(c.t, "Bool") || c.pipe || c.opt) return false;
            paren(&c, CS_P_UN);
            char st[700];
            /* `!x` fails when x holds, `!(a == b)` when a == b: no `!!` */
            const char *pos = c.pr == CS_P_UN && c.s[0] == '!' ? c.s + 1 : NULL;
            size_t pn = pos ? strlen(pos) : 0;
            if (pos && pos[0] == '(' && pos[pn - 1] == ')') {
                int d = 0;
                size_t k = 0;
                for (; k < pn; k++) {
                    if (pos[k] == '(') d++;
                    else if (pos[k] == ')' && --d == 0) break;
                    else if (pos[k] == '"') {
                        for (k++; k < pn && pos[k] != '"'; k++)
                            if (pos[k] == '\\') k++;
                    }
                }
                if (k == pn - 1) snprintf(st, sizeof(st), "if %.*s { @@ }", (int)(pn - 2), pos + 1);
                else snprintf(st, sizeof(st), "if %s { @@ }", pos);
            } else if (pos)
                snprintf(st, sizeof(st), "if %s { @@ }", pos);
            else
                snprintf(st, sizeof(st), "if !%s { @@ }", c.s);
            if (!pipeWrap(&l, st)) return false;
            snprintf(hint, sizeof(hint), "%s", "failing");
        } else {
            if (!pipeStep(cx, &l, test ? "filter" : "map", f)) return false;
            const char *dot = strrchr(l.cur, '.');
            if (!test && dot && wordOnly(dot + 1)) {
                char lf[40];
                lowFirst(dot + 1, lf, sizeof(lf));
                size_t ll = strlen(lf);
                /* `Hours` gives `hoursList`, not `hourss` (round 1418) */
                snprintf(hint, sizeof(hint), ll && lf[ll - 1] == 's' ? "%sList" : "%ss", lf);
            }
        }
    }
    if (l.pipe && !settle(cx, &l, hint)) return false;
    if (!isList(l.t)) return false;
    char et[64];
    elemOf(l.t, et, sizeof(et));
    cx->forms |= CS_F_LINQ;
    if (!strcmp(m, "Sum")) return isNum(et) && xset(v, et, CS_P_ATOM, "sum(%s)", l.s);
    if (!strcmp(m, "Average")) {
        if (!isNum(et)) return false;
        if (!strcmp(et, "Real")) return xset(v, "Real", CS_P_MUL, "sum(%s) / real(length(%s))", l.s, l.s);
        return xset(v, "Real", CS_P_MUL, "real(sum(%s)) / real(length(%s))", l.s, l.s);
    }
    if (!strcmp(m, "Max") || !strcmp(m, "Min")) return isNum(et) && xset(v, et, CS_P_ATOM, "%s_of(%s)", m[1] == 'a' ? "max" : "min", l.s);
    if (!strcmp(m, "Count")) return xset(v, "Int", CS_P_ATOM, "length(%s)", l.s);
    if (!strcmp(m, "Any")) return xset(v, "Bool", CS_P_CMP, "length(%s) > 0", l.s);
    if (!strcmp(m, "All")) return xset(v, "Bool", CS_P_CMP, "length(%s) == 0", l.s);
    if (!strcmp(m, "First") || !strcmp(m, "FirstOrDefault")) return xset(v, et, CS_P_ATOM, "%s[0]", l.s);
    if (!strcmp(m, "Last")) return xset(v, et, CS_P_ATOM, "%s[length(%s) - 1]", l.s, l.s);
    return false;
}

/* `xs.GroupBy(x => x.K)`: a map of lists by the key, then a list of `type XGroup { Key: Text; Items: X[]; }`
 * (a model tester's C# series, round 1370) */
static bool isGroupTy(STy *G) {
    return G && G->nf == 2 && !strcmp(G->fn[0], "Key") && !strcmp(G->fn[1], "Items");
}

static bool linqGroup(SCx *cx, XV *r, XV *f, XV *v) {
    if (r->pipe && !settle(cx, r, "items")) return false;
    if (isMap(r->t) || !isList(r->t)) return false;
    char et[64];
    elemOf(r->t, et, sizeof(et));
    if (!findTy(cx, et) || strlen(et) > 40) return false;
    char ev[48], lb[48];
    lowFirst(et, lb, sizeof(lb));
    freshName(cx, lb, ev, sizeof(ev));
    XV k;
    if (!xCloBody(cx, f, et, ev, NULL, NULL, &k) || k.opt || k.pipe || k.clo || strcmp(k.t, "Text")) return false;
    char base[40] = "key";
    size_t el = strlen(ev);
    bool plain = !strncmp(k.s, ev, el) && k.s[el] == '.' && wordOnly(k.s + el + 1);
    if (plain) snprintf(base, sizeof(base), "%s", k.s + el + 1);
    char gt[64];
    snprintf(gt, sizeof(gt), "%sGroup", et);
    STy *G = findTy(cx, gt);
    if (G && !isGroupTy(G)) return false;
    if (!G) {
        if (cx->nty >= 24) return false;
        G = &cx->ty[cx->nty++];
        memset(G, 0, sizeof(*G));
        snprintf(G->name, sizeof(G->name), "%s", gt);
        G->nf = 2;
        snprintf(G->fn[0], sizeof(G->fn[0]), "Key");
        snprintf(G->ft[0], sizeof(G->ft[0]), "Text");
        snprintf(G->fn[1], sizeof(G->fn[1]), "Items");
        snprintf(G->ft[1], sizeof(G->ft[1]), "%s[]", et);
        if (!preAdd(cx, "type %s { Key: Text; Items: %s[]; }", gt, et)) return false;
    }
    char cap[40], low[40], nb[48], mapNm[48], lst[48], key[48];
    capFirst(base, cap, sizeof(cap));
    snprintf(nb, sizeof(nb), "by%s", cap);
    /* not the name the line declares, `var byProject = entries.GroupBy(...).Select(...)` (round 1418) */
    if ((cx->declName[0] && !strcmp(nb, cx->declName)) || (cx->anon[0] && !strcmp(nb, cx->anon)))
        snprintf(nb, sizeof(nb), "by%sMap", cap);
    freshName(cx, nb, mapNm, sizeof(mapNm));
    lowFirst(base, low, sizeof(low));
    snprintf(nb, sizeof(nb), "%sGroups", low);
    freshName(cx, nb, lst, sizeof(lst));
    freshName(cx, "key", key, sizeof(key));
    char kx[400];
    if (plain) snprintf(kx, sizeof(kx), "%s", k.s);
    else snprintf(kx, sizeof(kx), "%s", key);
    char src[300];
    snprintf(src, sizeof(src), "%s", r->s);
    char bind[500] = "";
    if (!plain) snprintf(bind, sizeof(bind), "let %s: Text = %s; ", key, k.s);
    if (!preAdd(cx, "let %s: Map[Text, %s[]] = {}; loop %s in %s { %sif !has(%s, %s) { %s[%s] = []; } %s[%s] = %s[%s] + [%s]; }",
                mapNm, et, ev, src, bind, mapNm, kx, mapNm, kx, mapNm, kx, mapNm, kx, ev))
        return false;
    if (!preAdd(cx, "let %s: %s[] = []; loop %s in keys(%s) { %s = %s + [new %s { Key: %s, Items: %s[%s] }]; }", lst, gt, key,
                mapNm, lst, lst, gt, key, mapNm, key))
        return false;
    char mt[96], lt[64];
    snprintf(mt, sizeof(mt), "Map[Text, %s[]]", et);
    snprintf(lt, sizeof(lt), "%s[]", gt);
    addVs(cx, mapNm, mt, scopeEnd(cx, cx->line));
    addVs(cx, lst, lt, scopeEnd(cx, cx->line));
    cx->forms |= CS_F_MAP | CS_F_LINQ | CS_F_CLOSURE | CS_F_GROUP;
    return xset(v, lt, CS_P_ATOM, "%s", lst);
}

static bool isAgg(const char *m) {
    static const char *const k[] = { "Sum", "Average", "Max", "Min", "Count", "Any", "All", "First", "FirstOrDefault",
                                     "Last", NULL };
    for (int i = 0; k[i]; i++)
        if (!strcmp(m, k[i])) return true;
    return false;
}

/* a name for the numbers a stream keeps: `weekendTemps` for `double weekend = ...map(r -> r.temp)...` */
static void javaItemsHint(SCx *cx, const XV *l, char *h, size_t n) {
    const char *dot = l->pipe ? strrchr(l->cur, '.') : NULL;
    char f[40] = "Items";
    if (dot && wordOnly(dot + 1) && strlen(dot + 1) < 30) {
        capFirst(dot + 1, f, sizeof(f));
        size_t fl = strlen(f);
        /* `minutes` makes `minutesList`, not `minutess` (round 1424) */
        snprintf(f + fl, sizeof(f) - fl, "%s", fl && f[fl - 1] == 's' ? "List" : "s");
    }
    /* `avgAge` keeps `ages`, not `avgAgeAges` */
    size_t ln = strlen(f) - 1;
    bool named = dot && cx->declName[0] && strlen(cx->declName) >= ln && !strncmp(cx->declName + strlen(cx->declName) - ln, f, ln);
    if (cx->declName[0] && !named) snprintf(h, n, "%s%s", cx->declName, f);
    else lowFirst(f, h, n);
}

/* `xs.stream().collect(Collectors.groupingBy(x -> x.k, ...))`: a map filled by a loop, under the name the line
 * declares when its type is the map's (a model tester's Java series, round 1375) */
static bool javaGroup(SCx *cx, XV *r, XV *g, XV *v) {
    XV l = *r;
    l.srt = false;
    if (l.pipe && !settle(cx, &l, "items")) return false;
    if (!isList(l.t)) return false;
    char et[64], ev[48], b[48];
    elemOf(l.t, et, sizeof(et));
    size_t sl = strlen(l.s);
    if (findTy(cx, et)) {
        lowFirst(et, b, sizeof(b));
        freshName(cx, b, ev, sizeof(ev));
    } else if (wordOnly(l.s) && sl > 2 && l.s[sl - 1] == 's') singular(cx, l.s, ev, sizeof(ev));
    else freshName(cx, "item", ev, sizeof(ev));
    /* the key's statements would go before the loop: none */
    char sp[1500];
    snprintf(sp, sizeof(sp), "%s", cx->pre);
    cx->pre[0] = '\0';
    XV k;
    int mark = cx->nv;
    addVs(cx, ev, et, cx->line);
    bool ok = xCloBody(cx, g, et, ev, NULL, NULL, &k);
    dropAliases(cx, mark);
    bool extra = cx->pre[0] != '\0';
    snprintf(cx->pre, sizeof(cx->pre), "%s", sp);
    if (!ok || extra || k.opt || k.pipe || k.clo || strcmp(k.t, "Text")) return false;
    bool cnt = !strcmp(g->src, "counting");
    bool sum = !strncmp(g->src, "summing", 7);
    const char *st = !strcmp(g->src, "summingDouble") ? "Real" : "Int";
    char sx[400] = "";
    if (sum) {
        /* the number each item adds (round 1424) */
        if (g->nck != 1) return false;
        XV f, n;
        ckClo(g, 0, &f);
        char sp2[1500];
        snprintf(sp2, sizeof(sp2), "%s", cx->pre);
        cx->pre[0] = '\0';
        int mk2 = cx->nv;
        addVs(cx, ev, et, cx->line);
        bool ok2 = xCloBody(cx, &f, et, ev, NULL, NULL, &n);
        dropAliases(cx, mk2);
        bool extra2 = cx->pre[0] != '\0';
        snprintf(cx->pre, sizeof(cx->pre), "%s", sp2);
        if (!ok2 || extra2 || n.opt || n.pipe || n.clo || !isNum(n.t)) return false;
        if (!strcmp(st, "Real")) asReal(&n);
        else if (strcmp(n.t, "Int")) return false;
        paren(&n, CS_P_ADD + 1);
        snprintf(sx, sizeof(sx), "%s", n.s);
    }
    char mt[96];
    if (cnt) snprintf(mt, sizeof(mt), "Map[Text, Int]");
    else if (sum) snprintf(mt, sizeof(mt), "Map[Text, %s]", st);
    else snprintf(mt, sizeof(mt), "Map[Text, %s[]]", et);
    char kx[400], bind[500] = "", nm[48];
    size_t el = strlen(ev);
    bool plain = !strncmp(k.s, ev, el) && k.s[el] == '.' && wordOnly(k.s + el + 1);
    if (plain || wordOnly(k.s)) snprintf(kx, sizeof(kx), "%s", k.s);
    else {
        char kn[48];
        freshName(cx, "key", kn, sizeof(kn));
        snprintf(kx, sizeof(kx), "%s", kn);
        snprintf(bind, sizeof(bind), "let %s: Text = %s; ", kn, k.s);
    }
    bool own = cx->declName[0] && !strcmp(cx->declTy, mt) && !findVs(cx, cx->declName);
    if (own) snprintf(nm, sizeof(nm), "%s", cx->declName);
    else {
        char nb[48], cap[40];
        if (plain) {
            capFirst(k.s + el + 1, cap, sizeof(cap));
            snprintf(nb, sizeof(nb), "by%s", cap);
        } else snprintf(nb, sizeof(nb), "%s", cnt ? "counts" : sum ? "totals" : "groups");
        freshName(cx, nb, nm, sizeof(nm));
    }
    if (cnt) ok = preAdd(cx, "let %s: %s = {}; loop %s in %s { %s%s[%s] = get(%s, %s, 0) + 1; }", nm, mt, ev, l.s, bind, nm,
                         kx, nm, kx);
    else if (sum)
        ok = preAdd(cx, "let %s: %s = {}; loop %s in %s { %s%s[%s] = get(%s, %s, %s) + %s; }", nm, mt, ev, l.s, bind, nm, kx,
                    nm, kx, strcmp(st, "Real") ? "0" : "0.0", sx);
    else
        ok = preAdd(cx, "let %s: %s = {}; loop %s in %s { %sif !has(%s, %s) { %s[%s] = []; } %s[%s] = %s[%s] + [%s]; }", nm,
                    mt, ev, l.s, bind, nm, kx, nm, kx, nm, kx, nm, kx, ev);
    if (!ok) return false;
    if (!own) addVs(cx, nm, mt, scopeEnd(cx, cx->line));
    cx->forms |= CS_F_MAP | CS_F_GROUP | CS_F_LINQ | CS_F_CLOSURE;
    if (!xset(v, mt, CS_P_ATOM, "%s", nm)) return false;
    v->tree = g->tree;
    v->ins = g->ins;
    v->done = own;
    return true;
}

/* Java's `split` pattern, a text in Aether's quotes, as the one text it cuts at, in Aether's quotes: `"\\|"` is
   `"|"`; false for a pattern that matches more than one text */
static bool javaSplitText(const char *q, char *o, size_t n) {
    char raw[96];
    size_t r = 0, w = 0;
    size_t L = strlen(q);
    if (L < 3 || q[0] != '"' || q[L - 1] != '"') return false;
    for (size_t i = 1; i + 1 < L; i++) {
        char c = q[i];
        if (c == '\\') {
            char d = q[++i];
            c = d == '\\' ? '\\' : d == '"' ? '"' : d == 't' ? '\t' : d == 'n' ? '\n' : 0;
            if (!c || i + 1 >= L) return false;
        }
        if (r + 1 >= sizeof(raw)) return false;
        raw[r++] = c;
    }
    char lit[96];
    size_t m = 0;
    for (size_t i = 0; i < r; i++) {
        char c = raw[i];
        if (c == '\\') {
            if (i + 1 >= r || isalnum((unsigned char)raw[i + 1])) return false;
            c = raw[++i];
        } else if (strchr(".[]{}()*+?^$|", c))
            return false;
        if (m + 1 >= sizeof(lit)) return false;
        lit[m++] = c;
    }
    if (!m || n < 4) return false;
    o[w++] = '"';
    for (size_t i = 0; i < m; i++) {
        const char *e = lit[i] == '\\' ? "\\\\" : lit[i] == '"' ? "\\\"" : lit[i] == '\t' ? "\\t" : lit[i] == '\n' ? "\\n" : NULL;
        size_t k = e ? strlen(e) : 1;
        if (w + k + 2 > n) return false;
        if (e) memcpy(o + w, e, k);
        else o[w] = lit[i];
        w += k;
    }
    o[w++] = '"';
    o[w] = '\0';
    return true;
}

/* Java's members: 1 told into v, -1 not to be told, 0 go on as C# with the name in mo (and the call in *callo) */
static int javaMember(SCx *cx, XV *r, const char *m, XArg *a, int na, bool call, XV *v, char *mo, size_t mn, bool *callo) {
    snprintf(mo, mn, "%s", m);
    *callo = call;
    const char *t = r->t;
    bool text = !strcmp(t, "Text") && !r->pipe && !r->opt;
    bool list = (isList(t) && !r->opt) || r->pipe;
    bool map = isMap(t) && !r->pipe && !r->opt;
    if (r->cmpr) {
        /* `.thenComparing(g)`, `.thenComparing(g, Comparator.reverseOrder())`, `.reversed()` */
        if (call && !na && !strcmp(m, "reversed")) {
            *v = *r;
            for (int k = 0; k < v->nck; k++) v->ck[k].desc = !v->ck[k].desc;
            return 1;
        }
        if (call && !strcmp(m, "thenComparing") && na == 1 && a[0].v.cmpr) {
            /* `.thenComparing(Map.Entry.comparingByKey())`: the other comparator's keys after these (round 1422) */
            *v = *r;
            for (int k = 0; k < a[0].v.nck; k++) {
                XV f;
                ckClo(&a[0].v, k, &f);
                if (!ckAdd(v, &f, a[0].v.ck[k].desc)) return -1;
            }
            return 1;
        }
        if (call && !strncmp(m, "thenComparing", 13) && na >= 1 && a[0].v.clo &&
            (na == 1 || (na == 2 && a[1].v.sym && !strcmp(a[1].v.s, "reverseOrder")))) {
            *v = *r;
            return ckAdd(v, &a[0].v, na == 2) ? 1 : -1;
        }
        return -1;
    }
    if (r->opt && call && na == 1 && !strcmp(m, "map") && a[0].v.clo && r->has[0]) {
        /* `findFirst().map(Map.Entry::getKey)`: the value's key, there when the value is (round 1422) */
        XV val = *r, out;
        unwrap(&val);
        if (!xCloBody(cx, &a[0].v, val.t, val.s, NULL, NULL, &out) || out.opt || out.pipe || out.clo || !out.t[0])
            return -1;
        char has[sizeof(r->has)];
        snprintf(has, sizeof(has), "%s", r->has);
        *v = out;
        v->opt = true;
        snprintf(v->has, sizeof(v->has), "%s", has);
        return 1;
    }
    if (r->opt && call && na == 1 && !strcmp(m, "orElse")) {
        /* `average().orElse(0)`: the value when it is there, else the default */
        XV d = a[0].v;
        if (d.opt || d.pipe || d.clo || !t[0]) return -1;
        if (!strcmp(t, "Real")) asReal(&d);
        if (strcmp(d.t, t)) return -1;
        return xset(v, t, CS_P_TERN, "if %s { %s } else { %s }", r->has, r->s, d.s) ? 1 : -1;
    }
    if (r->opt && call && !na && (!strcmp(m, "isPresent") || !strcmp(m, "isEmpty"))) {
        /* an `Optional`'s flag (round 1422) */
        if (!r->has[0]) return -1;
        if (m[2] == 'P') return xset(v, "Bool", wordOnly(r->has) ? CS_P_ATOM : CS_P_CMP, "%s", r->has) ? 1 : -1;
        return xset(v, "Bool", CS_P_UN, wordOnly(r->has) ? "!%s" : "!(%s)", r->has) ? 1 : -1;
    }
    if (r->opt && call && !na &&
        (!strcmp(m, "getAsDouble") || !strcmp(m, "getAsInt") || !strcmp(m, "orElseThrow") || !strcmp(m, "get"))) {
        *v = *r;
        unwrap(v);
        return 1;
    }
    if (call && na == 1 && (!strcmp(m, "equals") || !strcmp(m, "compareTo"))) {
        XV x = a[0].v;
        if (x.opt || x.pipe || x.clo || r->pipe || r->opt || !t[0]) return -1;
        if (strcmp(x.t, t) && !(isNum(x.t) && isNum(t))) return -1;
        if (isNum(x.t) && strcmp(x.t, t)) {
            asReal(r);
            asReal(&x);
        }
        paren(r, CS_P_CMP + 1);
        paren(&x, CS_P_CMP + 1);
        if (m[0] == 'e') return xset(v, "Bool", CS_P_CMP, "%s == %s", r->s, x.s) ? 1 : -1;
        xset(v, "Int", CS_P_ATOM, "compareTo");
        v->cmp = true;
        snprintf(v->cmpL, sizeof(v->cmpL), "%s", r->s);
        snprintf(v->cmpR, sizeof(v->cmpR), "%s", x.s);
        return 1;
    }
    static const struct {
        const char *j, *c;
        bool call;
    } ren[] = { { "trim", "Trim", true },         { "strip", "Trim", true },        { "toLowerCase", "ToLower", true },
                { "toUpperCase", "ToUpper", true }, { "contains", "Contains", true }, { "startsWith", "StartsWith", true },
                { "endsWith", "EndsWith", true },  { "replace", "Replace", true },    { "split", "Split", true },
                { "toString", "ToString", true },  { NULL, NULL, false } };
    if (text) {
        if (call && !na && !strcmp(m, "length")) return xset(v, "Int", CS_P_ATOM, "length(%s)", r->s) ? 1 : -1;
        if (call && !na && !strcmp(m, "name") && cx->nen) {
            /* an enum's case is its text: `d.name()` is `d` (round 1424) */
            *v = *r;
            return 1;
        }
        if (call && !na && (!strcmp(m, "isEmpty") || !strcmp(m, "isBlank"))) {
            if (m[2] == 'B') return xset(v, "Bool", CS_P_CMP, "trim(%s) == \"\"", r->s) ? 1 : -1;
            paren(r, CS_P_CMP + 1);
            return xset(v, "Bool", CS_P_CMP, "%s == \"\"", r->s) ? 1 : -1;
        }
        if (call && na == 1 && !strcmp(m, "charAt") && !strcmp(a[0].v.t, "Int")) {
            paren(r, CS_P_ATOM);
            return xset(v, "Text", CS_P_ATOM, "%s[%s]", r->s, a[0].v.s) ? 1 : -1;
        }
        if (call && na == 1 && !strcmp(m, "indexOf") && !strcmp(a[0].v.t, "Text")) {
            /* the first place it is, or -1 (C++'s `find`, a model tester's C++ series, 2026-12-10) */
            return xset(v, "Int", CS_P_ATOM, "index_of(%s, %s)", r->s, a[0].v.s) ? 1 : -1;
        }
        if (call && (na == 1 || na == 2) && !strcmp(m, "substring")) {
            /* Java's second number is where it stops, not a length */
            if (strcmp(a[0].v.t, "Int") || (na == 2 && strcmp(a[1].v.t, "Int"))) return -1;
            paren(r, CS_P_ATOM);
            if (na == 1) return xset(v, "Text", CS_P_ATOM, "%s[%s..length(%s)]", r->s, a[0].v.s, r->s) ? 1 : -1;
            return xset(v, "Text", CS_P_ATOM, "%s[%s..%s]", r->s, a[0].v.s, a[1].v.s) ? 1 : -1;
        }
        if (call && na == 1 && !strcmp(m, "split") && !strcmp(a[0].v.t, "Text") && a[0].v.s[0] == '"') {
            /* Java's `split` reads a pattern: `"\\|"` cuts at a `|`; one with a class or a repeat (`"\\s+"`,
               `"[,;]"`) is no one text Aether's `split` cuts at (a model tester's C++ series, round 1408) */
            char lit[96];
            if (!javaSplitText(a[0].v.s, lit, sizeof(lit))) return -1;
            return xset(v, "Text[]", CS_P_ATOM, "split(%s, %s)", r->s, lit) ? 1 : -1;
        }
        for (int i = 0; ren[i].j; i++)
            if (!strcmp(m, ren[i].j) && call == ren[i].call) {
                snprintf(mo, mn, "%s", ren[i].c);
                return 0;
            }
        return 0;
    }
    if (list) {
        if (call && !na && (!strcmp(m, "stream") || !strcmp(m, "boxed") || !strcmp(m, "parallelStream"))) {
            *v = *r;
            return 1;
        }
        if (call && na == 1 && !strcmp(m, "collect") && a[0].v.sym && !strcmp(a[0].v.s, "groupingBy"))
            return javaGroup(cx, r, &a[0].v, v) ? 1 : -1;
        if (call && na == 1 && !strcmp(m, "sorted") && a[0].v.clo && a[0].v.ncp == 2) {
            XV cc;
            if (!cmp2(&a[0].v, &cc)) return -1;
            a[0].v = cc;
        }
        if (call && na == 1 && !strcmp(m, "sorted") && a[0].v.cmpr && a[0].v.nck > 0) {
            /* `.sorted(cmp)` of a stream: a sort by each key, as `OrderBy(...).ThenBy(...)` (round 1422) */
            XV l = *r;
            for (int k = 0; k < a[0].v.nck; k++) {
                XV f, nv;
                ckClo(&a[0].v, k, &f);
                bool d = a[0].v.ck[k].desc;
                const char *mm = k ? (d ? "ThenByDescending" : "ThenBy") : (d ? "OrderByDescending" : "OrderBy");
                if (!linqSort(cx, &l, mm, &f, &nv)) return -1;
                l = nv;
            }
            *v = l;
            return 1;
        }
        if (call && !na && (!strcmp(m, "findFirst") || !strcmp(m, "findAny"))) {
            /* the first item, there when the list has one, as a name of its own (round 1422) */
            XV l = *r;
            l.srt = false;
            char hint[48], et[64], nm[48];
            javaItemsHint(cx, &l, hint, sizeof(hint));
            if (l.pipe && !settle(cx, &l, hint)) return -1;
            if (!isList(l.t)) return -1;
            elemOf(l.t, et, sizeof(et));
            if (wordOnly(l.s)) snprintf(nm, sizeof(nm), "%s", l.s);
            else {
                freshName(cx, hint, nm, sizeof(nm));
                if (!preAdd(cx, "let %s: %s = %s;", nm, l.t, l.s)) return -1;
                addVs(cx, nm, l.t, scopeEnd(cx, cx->line));
            }
            if (!xset(v, et, CS_P_ATOM, "%s[0]", nm)) return -1;
            v->opt = true;
            snprintf(v->has, sizeof(v->has), "length(%s) > 0", nm);
            cx->forms |= CS_F_LINQ;
            return 1;
        }
        if (call && !na && !strcmp(m, "summaryStatistics")) {
            /* the numbers themselves: `st.getMin()` is `min_of(st)` */
            char et[64];
            if (r->pipe) snprintf(et, sizeof(et), "%s", t);
            else elemOf(t, et, sizeof(et));
            if (!isNum(et)) return -1;
            *v = *r;
            v->srt = false;
            cx->forms |= CS_F_LINQ;
            return 1;
        }
        if (call && !na &&
            (!strcmp(m, "average") || !strcmp(m, "getCount") || !strcmp(m, "getMin") || !strcmp(m, "getMax") ||
             !strcmp(m, "getAverage") || !strcmp(m, "getSum"))) {
            XV l = *r;
            l.srt = false;
            char hint[48], et[64];
            javaItemsHint(cx, &l, hint, sizeof(hint));
            if (l.pipe && !settle(cx, &l, hint)) return -1;
            if (!isList(l.t)) return -1;
            elemOf(l.t, et, sizeof(et));
            if (!isNum(et)) return -1;
            cx->forms |= CS_F_LINQ;
            if (!strcmp(m, "average")) {
                /* an `OptionalDouble`: the mean, there when the list has items */
                if (!linqAgg(cx, &l, "Average", NULL, v)) return -1;
                v->opt = true;
                snprintf(v->has, sizeof(v->has), "length(%s) > 0", l.s);
                return 1;
            }
            if (m[3] == 'C') return xset(v, "Int", CS_P_ATOM, "length(%s)", l.s) ? 1 : -1;
            if (m[3] == 'S') return xset(v, et, CS_P_ATOM, "sum(%s)", l.s) ? 1 : -1;
            if (m[3] == 'A') return linqAgg(cx, &l, "Average", NULL, v) ? 1 : -1;
            return xset(v, et, CS_P_ATOM, "%s_of(%s)", m[4] == 'a' ? "max" : "min", l.s) ? 1 : -1;
        }
        if (call && na == 1 && !strcmp(m, "collect") && a[0].v.sym) {
            if (!strcmp(a[0].v.s, "toList")) {
                *v = *r;
                return 1;
            }
            if (!strcmp(a[0].v.s, "joining")) {
                XV l = *r;
                char hint[48];
                snprintf(hint, sizeof(hint), "%s", cx->declName[0] ? cx->declName : "parts");
                if (cx->declName[0]) snprintf(hint, sizeof(hint), "%sParts", cx->declName);
                if (!textItems(cx, &l, hint)) return -1;
                return xset(v, "Text", CS_P_ATOM, "join(%s, %s)", l.s, a[0].v.src) ? 1 : -1;
            }
            return -1;
        }
        if (call && !na && (!strcmp(m, "distinct") || !strcmp(m, "sorted"))) {
            XV l = *r;
            l.srt = false;
            char hint[48];
            snprintf(hint, sizeof(hint), "%s", cx->declName[0] ? cx->declName : "items");
            if (l.pipe && !settle(cx, &l, hint)) return -1;
            if (!isList(l.t)) return -1;
            char et[64];
            elemOf(l.t, et, sizeof(et));
            if (findTy(cx, et) || isList(et) || isMap(et)) return -1;
            cx->forms |= CS_F_LINQ | (m[0] == 's' ? CS_F_SORT : 0);
            return xset(v, l.t, CS_P_ATOM, "%s(%s)", m[0] == 's' ? "sorted" : "unique", l.s) ? 1 : -1;
        }
        if (!r->pipe && !call && !strcmp(m, "length")) return xset(v, "Int", CS_P_ATOM, "length(%s)", r->s) ? 1 : -1;
        if (!r->pipe && call && !na && !strcmp(m, "size")) return xset(v, "Int", CS_P_ATOM, "length(%s)", r->s) ? 1 : -1;
        if (!r->pipe && call && !na && !strcmp(m, "isEmpty")) return xset(v, "Bool", CS_P_CMP, "length(%s) == 0", r->s) ? 1 : -1;
        if (!r->pipe && call && na == 1 && !strcmp(m, "get") && !strcmp(a[0].v.t, "Int")) {
            char et[64];
            elemOf(t, et, sizeof(et));
            paren(r, CS_P_ATOM);
            return xset(v, et, CS_P_ATOM, "%s[%s]", r->s, a[0].v.s) ? 1 : -1;
        }
        static const struct {
            const char *j, *c;
        } lr[] = { { "filter", "Where" }, { "map", "Select" },   { "mapToInt", "Select" }, { "mapToDouble", "Select" },
                   { "mapToObj", "Select" }, { "mapToLong", "Select" }, { "anyMatch", "Any" },  { "allMatch", "All" },
                   { "count", "Count" },  { "sum", "Sum" },     { "toList", "ToList" },   { "contains", "Contains" },
                   { NULL, NULL } };
        for (int i = 0; lr[i].j; i++)
            if (!strcmp(m, lr[i].j) && call) {
                snprintf(mo, mn, "%s", lr[i].c);
                return 0;
            }
        return 0;
    }
    if (map) {
        char vt[64];
        valOf(t, vt, sizeof(vt));
        if (!strcmp(vt, "Bool") && call && na == 1 && !strcmp(m, "contains") && !strcmp(a[0].v.t, "Text") &&
            !a[0].v.opt && !a[0].v.pipe) {
            /* a `Set<String>`, a `Map[Text, Bool]`: `s.contains(x)` */
            cx->forms |= CS_F_MAP;
            return xset(v, "Bool", CS_P_ATOM, "has(%s, %s)", r->s, a[0].v.s) ? 1 : -1;
        }
        if (!strcmp(vt, "Bool") && call && !na && !strcmp(m, "stream")) {
            cx->forms |= CS_F_MAP | (r->tree ? CS_F_ORDER : 0);
            return xset(v, "Text[]", CS_P_ATOM, r->ins ? "keys(%s)" : "sorted(keys(%s))", r->s) ? 1 : -1;
        }
        if (call && na == 1 && !strcmp(m, "get") && !strcmp(a[0].v.t, "Text") && !a[0].v.opt && !a[0].v.pipe) {
            paren(r, CS_P_ATOM);
            return xset(v, vt, CS_P_ATOM, "%s[%s]", r->s, a[0].v.s) ? 1 : -1;
        }
        if (call && !na && !strcmp(m, "keySet")) {
            cx->forms |= CS_F_MAP | (r->tree ? CS_F_ORDER : 0);
            /* Aether's keys come in the order they were put; a `HashMap`'s order is none in particular */
            return xset(v, "Text[]", CS_P_ATOM, r->ins ? "keys(%s)" : "sorted(keys(%s))", r->s) ? 1 : -1;
        }
        if (call && !na && !strcmp(m, "size")) return xset(v, "Int", CS_P_ATOM, "length(keys(%s))", r->s) ? 1 : -1;
        if (call && !na && !strcmp(m, "isEmpty")) return xset(v, "Bool", CS_P_CMP, "length(keys(%s)) == 0", r->s) ? 1 : -1;
        if (call && !na && !strcmp(m, "values")) {
            if (r->tree) return -1;
            snprintf(mo, mn, "Values");
            *callo = false;
            return 0;
        }
        if (call && !na && !strcmp(m, "entrySet")) {
            XV l;
            cx->forms |= CS_F_MAP | (r->tree ? CS_F_ORDER : 0);
            if (!mapEntries(cx, r, &l, !r->ins)) return -1;
            *v = l;
            return 1;
        }
        if (!strcmp(m, "getOrDefault")) snprintf(mo, mn, "GetValueOrDefault");
        else if (!strcmp(m, "containsKey")) snprintf(mo, mn, "ContainsKey");
        return 0;
    }
    if (call && !na && isEntryTy(cx, t) && (!strcmp(m, "getKey") || !strcmp(m, "getValue"))) {
        snprintf(mo, mn, "%s", m[3] == 'K' ? "Key" : "Value");
        *callo = false;
        return 0;
    }
    return 0;
}

/* `.Member` or `.Member(args)` on r */
static bool xMember(SCx *cx, XV *r, const char *m, XArg *a, int na, bool call, XV *v) {
    char jm[48];
    if (g_rust) {
        bool rc;
        int rr = rustMember(cx, r, m, a, na, call, v, jm, sizeof(jm), &rc);
        if (rr) return rr > 0;
        m = jm;
        call = rc;
    } else if (g_java) {
        bool jc;
        int jr = javaMember(cx, r, m, a, na, call, v, jm, sizeof(jm), &jc);
        if (jr) return jr > 0;
        m = jm;
        call = jc;
    }
    for (int i = 0; i < na; i++)
        if (a[i].out && !(!strcmp(m, "TryGetValue") && i == 1)) return false;
    if (r->opt) {
        /* a nullable: `n.Value`, `n.HasValue` */
        if (!call && !strcmp(m, "Value")) {
            *v = *r;
            unwrap(v);
            return true;
        }
        if (!call && !strcmp(m, "HasValue")) return xset(v, "Bool", CS_P_ATOM, "%s", r->has);
        return false;
    }
    if (call && !na && (!strcmp(m, "ToList") || !strcmp(m, "ToArray") || !strcmp(m, "AsEnumerable"))) {
        *v = *r;
        return true;
    }
    if (!r->pipe && strcmp(m, "Key") && isGroupTy(findTy(cx, r->t))) {
        /* a group's `Count()`, `Average(...)`, `OrderBy(...)` are its items' */
        char s2[1300], t2[64];
        paren(r, CS_P_ATOM);
        snprintf(s2, sizeof(s2), "%s.Items", r->s);
        snprintf(t2, sizeof(t2), "%s", findTy(cx, r->t)->ft[1]);
        xset(r, t2, CS_P_ATOM, "%s", s2);
    }
    if (call && na == 1 && a[0].v.clo && !strcmp(m, "GroupBy")) return linqGroup(cx, r, &a[0].v, v);
    if (call && na == 1 && a[0].v.clo && (!strncmp(m, "OrderBy", 7) || !strncmp(m, "ThenBy", 6)))
        return linqSort(cx, r, m, &a[0].v, v);
    if (isAgg(m) && (call || !strcmp(m, "Count")) && (isList(r->t) || r->pipe) && na <= 1 && (!na || a[0].v.clo)) {
        if (!strcmp(m, "Count") && !call && r->pipe) return false;
        return linqAgg(cx, r, m, na ? &a[0].v : NULL, v);
    }
    r->srt = false;
    /* a pipe goes on, or becomes a list */
    if (r->pipe) {
        if (call && na == 1 && a[0].v.clo && (!strcmp(m, "Select") || !strcmp(m, "Where"))) {
            *v = *r;
            cx->forms |= CS_F_LINQ | CS_F_CLOSURE;
            return pipeStep(cx, v, m[0] == 'S' ? "map" : "filter", &a[0].v);
        }
        char hint[48];
        snprintf(hint, sizeof(hint), "%s", cx->declName[0] ? cx->declName : "items");
        if (cx->declName[0]) snprintf(hint, sizeof(hint), "%sList", cx->declName);
        if (!settle(cx, r, hint)) return false;
    }
    const char *t = r->t;
    STy *T = findTy(cx, t);
    if (T && call && !na && g_java && fieldTy(T, m)) {
        /* a record's `r.city()` is its field */
        const char *ft = fieldTy(T, m);
        paren(r, CS_P_ATOM);
        cx->forms |= CS_F_TYPE;
        return xset(v, ft, CS_P_ATOM, "%s.%s", r->s, m);
    }
    if (T && call && !na && g_java) {
        /* Java's `o.total()`: a method of the record, told as a function, `orderTotal(o)` */
        char jn[64];
        lowFirst(T->name, jn, sizeof(jn));
        size_t jl = strlen(jn);
        snprintf(jn + jl, sizeof(jn) - jl, "%c%s", toupper((unsigned char)m[0]), m + 1);
        for (int i = 0; i < T->nc; i++)
            if (!strcmp(T->cn[i], m) || !strcmp(T->cf[i], jn)) return xset(v, T->ct[i], CS_P_ATOM, "%s(%s)", T->cf[i], r->s);
    }
    if (T && !call) {
        const char *ft = fieldTy(T, m);
        if (ft) {
            paren(r, CS_P_ATOM);
            return xset(v, ft, CS_P_ATOM, "%s.%s", r->s, m);
        }
        for (int i = 0; i < T->nc; i++)
            if (!strcmp(T->cn[i], m)) return xset(v, T->ct[i], CS_P_ATOM, "%s(%s)", T->cf[i], r->s);
        return false;
    }
    if (isMap(t)) {
        char vt[64];
        valOf(t, vt, sizeof(vt));
        if (!strcmp(m, "Keys") && !call) return xset(v, "Text[]", CS_P_ATOM, "keys(%s)", r->s);
        if (!strcmp(m, "Values") && !call) {
            char lt[64];
            snprintf(lt, sizeof(lt), "%s[]", vt);
            return xset(v, lt, CS_P_ATOM, "values(%s)", r->s);
        }
        if (!strcmp(m, "Count") && (!call || !na)) return xset(v, "Int", CS_P_ATOM, "length(keys(%s))", r->s);
        if (!strcmp(m, "ContainsKey") && call && na == 1 && !strcmp(a[0].v.t, "Text"))
            return xset(v, "Bool", CS_P_ATOM, "has(%s, %s)", r->s, a[0].v.s);
        if (!strcmp(m, "TryGetValue") && call && na == 2 && a[1].out && !strcmp(a[0].v.t, "Text")) {
            /* the value, or a zero one, before the line; the test is `has` */
            char zero[64];
            zeroOf(vt, zero, sizeof(zero));
            if (a[1].outNew) {
                if (a[1].outTy[0] && strcmp(a[1].outTy, vt)) return false;
                if (!preAdd(cx, "let %s: %s = get(%s, %s, %s);", a[1].outName, vt, r->s, a[0].v.s, zero)) return false;
                addVs(cx, a[1].outName, vt, scopeEnd(cx, cx->line));
            } else if (!preAdd(cx, "%s = get(%s, %s, %s);", a[1].outName, r->s, a[0].v.s, zero))
                return false;
            cx->forms |= CS_F_MAP | CS_F_TRY;
            return xset(v, "Bool", CS_P_ATOM, "has(%s, %s)", r->s, a[0].v.s);
        }
        if (!strcmp(m, "GetValueOrDefault") && call && (na == 1 || na == 2) && !strcmp(a[0].v.t, "Text")) {
            char zero[64];
            if (na == 2) {
                if (!strcmp(vt, "Real")) asReal(&a[1].v);
                if (strcmp(a[1].v.t, vt)) return false;
                snprintf(zero, sizeof(zero), "%s", a[1].v.s);
            } else zeroOf(vt, zero, sizeof(zero));
            cx->forms |= CS_F_MAP;
            return xset(v, vt, CS_P_ATOM, "get(%s, %s, %s)", r->s, a[0].v.s, zero);
        }
        if (call && na == 1 && a[0].v.clo && (!strcmp(m, "Where") || !strcmp(m, "Select"))) {
            XV l;
            if (!mapEntries(cx, r, &l, false)) return false;
            *v = l;
            if (!toPipe(cx, v, "entry")) return false;
            cx->forms |= CS_F_LINQ | CS_F_CLOSURE;
            return pipeStep(cx, v, m[0] == 'S' ? "map" : "filter", &a[0].v);
        }
        if (!strcmp(m, "Any") && call && !na) return xset(v, "Bool", CS_P_CMP, "length(keys(%s)) > 0", r->s);
        return false;
    }
    if (!strcmp(t, "Text")) {
        if (!strcmp(m, "Length") && !call) return xset(v, "Int", CS_P_ATOM, "length(%s)", r->s);
        cx->forms |= CS_F_METHOD;
        if (call && !na) {
            if (!strcmp(m, "Trim")) return xset(v, "Text", CS_P_ATOM, "trim(%s)", r->s);
            if (!strcmp(m, "ToLower") || !strcmp(m, "ToLowerInvariant")) return xset(v, "Text", CS_P_ATOM, "lower(%s)", r->s);
            if (!strcmp(m, "ToUpper") || !strcmp(m, "ToUpperInvariant")) return xset(v, "Text", CS_P_ATOM, "upper(%s)", r->s);
            if (!strcmp(m, "ToString")) {
                *v = *r;
                return true;
            }
        }
        if (!strcmp(m, "Split") && call && na >= 1 && !strcmp(a[0].v.t, "Text")) {
            bool drop = false;
            for (int i = 1; i < na; i++) {
                if (strstr(a[i].v.s, "RemoveEmptyEntries")) drop = true;
                else if (!strstr(a[i].v.s, "None")) return false;
            }
            if (!xset(v, "Text[]", CS_P_ATOM, "split(%s, %s)", r->s, a[0].v.s)) return false;
            if (!drop) return true;
            if (!toPipe(cx, v, NULL)) return false;
            char st[200];
            snprintf(st, sizeof(st), "if %s != \"\" { @@ }", v->ev);
            return pipeWrap(v, st);
        }
        if (call && na == 1 && !strcmp(a[0].v.t, "Text")) {
            if (!strcmp(m, "Contains")) return xset(v, "Bool", CS_P_ATOM, "contains(%s, %s)", r->s, a[0].v.s);
            if (!strcmp(m, "StartsWith")) return xset(v, "Bool", CS_P_ATOM, "starts_with(%s, %s)", r->s, a[0].v.s);
            if (!strcmp(m, "EndsWith")) return xset(v, "Bool", CS_P_ATOM, "ends_with(%s, %s)", r->s, a[0].v.s);
            if (!strcmp(m, "Equals")) {
                paren(r, CS_P_CMP + 1);
                paren(&a[0].v, CS_P_CMP + 1);
                return xset(v, "Bool", CS_P_CMP, "%s == %s", r->s, a[0].v.s);
            }
        }
        if (!strcmp(m, "Replace") && call && na == 2) return xset(v, "Text", CS_P_ATOM, "replace(%s, %s, %s)", r->s, a[0].v.s, a[1].v.s);
        if (!strcmp(m, "Substring") && call && na >= 1 && na <= 2 && !strcmp(a[0].v.t, "Int")) {
            paren(r, CS_P_ATOM);
            if (na == 1) return xset(v, "Text", CS_P_ATOM, "%s[%s..length(%s)]", r->s, a[0].v.s, r->s);
            if (!strcmp(a[0].v.s, "0")) return xset(v, "Text", CS_P_ATOM, "%s[0..%s]", r->s, a[1].v.s);
            paren(&a[0].v, CS_P_ADD);
            paren(&a[1].v, CS_P_ADD + 1);
            return xset(v, "Text", CS_P_ATOM, "%s[%s..%s + %s]", r->s, a[0].v.s, a[0].v.s, a[1].v.s);
        }
        return false;
    }
    if (isNum(t) && !strcmp(m, "ToString") && call && na <= 1) {
        if (!na) {
            *v = *r;
            return asText(v);
        }
        if (a[0].v.s[0] != '"') return false;
        const char *s = a[0].v.s + 1;
        size_t sl = strlen(s);
        if (!sl || s[sl - 1] != '"') return false;
        cx->forms |= CS_F_FMT;
        return fmtSpec(r, s, sl - 1, v);
    }
    if (isList(t)) {
        char et[64];
        elemOf(t, et, sizeof(et));
        if ((!strcmp(m, "Count") || !strcmp(m, "Length")) && !call) return xset(v, "Int", CS_P_ATOM, "length(%s)", r->s);
        if (!strcmp(m, "Contains") && call && na == 1 && !a[0].v.clo)
            return xset(v, "Bool", CS_P_ATOM, "contains(%s, %s)", r->s, a[0].v.s);
        if (!strcmp(m, "Reverse") && call && !na) return xset(v, t, CS_P_ATOM, "reversed(%s)", r->s);
        if (!strcmp(m, "Take") && call && na == 1 && !strcmp(a[0].v.t, "Int"))
            return xset(v, t, CS_P_ATOM, "%s[0..min_of([%s, length(%s)])]", r->s, a[0].v.s, r->s);
        if (!strcmp(m, "Skip") && call && na == 1 && !strcmp(a[0].v.t, "Int"))
            return xset(v, t, CS_P_ATOM, "%s[min_of([%s, length(%s)])..length(%s)]", r->s, a[0].v.s, r->s, r->s);
        if (call && na == 1 && a[0].v.clo && (!strcmp(m, "Select") || !strcmp(m, "Where"))) {
            *v = *r;
            if (!toPipe(cx, v, NULL)) return false;
            cx->forms |= CS_F_LINQ | CS_F_CLOSURE;
            return pipeStep(cx, v, m[0] == 'S' ? "map" : "filter", &a[0].v);
        }
        return false;
    }
    return false;
}

/* a method reference on the item a1 of type ty: `Reading::city`, `String::toLowerCase`, `Integer::parseInt` */
static bool mrefApply(SCx *cx, const XV *f, const char *ty, const char *a1, XV *out) {
    const char *T = f->mrT, *M = f->mrM;
    XV r;
    if (!xset(&r, ty, CS_P_ATOM, "%s", a1)) return false;
    if (!strcmp(T, "Integer") || !strcmp(T, "Long") || !strcmp(T, "Double")) {
        bool whole = T[0] != 'D';
        if (!strcmp(ty, "Text") && (!strcmp(M, "parseInt") || !strcmp(M, "parseLong") || !strcmp(M, "parseDouble") ||
                                    !strcmp(M, "valueOf")))
            return xset(out, whole ? "Int" : "Real", CS_P_ATOM, "%s(%s)", whole ? "parse_int" : "parse_float", a1);
        if (isNum(ty) && (!strcmp(M, "intValue") || !strcmp(M, "longValue") || !strcmp(M, "doubleValue"))) {
            *out = r;
            if (M[0] == 'd') asReal(out);
            else if (strcmp(ty, "Int")) return false;
            return true;
        }
        return false;
    }
    if (g_rust && (!strcmp(T, "str") || !strcmp(T, "String"))) {
        /* `.map(str::trim)`, `.map(String::from)` */
        if (strcmp(ty, "Text")) return false;
        if (!strcmp(M, "from") || !strcmp(M, "to_string") || !strcmp(M, "to_owned")) {
            *out = r;
            return true;
        }
        return xMember(cx, &r, M, NULL, 0, true, out);
    }
    if (!strcmp(T, "String")) {
        if (!strcmp(M, "valueOf")) {
            *out = r;
            return asText(out);
        }
        if (strcmp(ty, "Text")) return false;
    } else if (g_java && !strcmp(T, "Entry") && isEntryTy(cx, ty)) {
        /* `Map.Entry::getKey` of a map's entry row (round 1422) */
        STy *E = findTy(cx, ty);
        bool key = !strcmp(M, "getKey");
        return xset(out, key ? "Text" : E->ft[1], CS_P_ATOM, "%s.%s", a1, key ? "Key" : "Value");
    } else if (g_java && !findTy(cx, T)) {
        /* `Main::fee`, a function of the program's own class: a call of the function (round 1422) */
        SFn *F = findFn(cx, M);
        if (!F || F->np != 1 || F->opt || !F->ret[0] || strcmp(F->pt[0], ty)) return false;
        return xset(out, F->ret, CS_P_ATOM, "%s(%s)", F->name, a1);
    } else if (!findTy(cx, T) || strcmp(T, ty))
        return false;
    return xMember(cx, &r, M, NULL, 0, true, out);
}

/* ---- a comparator of two, `(a, b) -> K(b) - K(a)` (a model tester's Java series, round 1424) ---- */

/* whether the tokens from..to name p */
static bool cmpNames(int from, int to, const char *p) {
    for (int i = from; i < to; i++)
        if (g_t[i].k == CS_K_ID && tIs(i, p) && !(i > from && tIs(i - 1, "."))) return true;
    return false;
}

/* whether x (from xa) and y (from ya), n tokens each, are the same but for pa in x and pb in y */
static bool cmpSameBut(int xa, int ya, int n, const char *pa, const char *pb) {
    for (int k = 0; k < n; k++) {
        bool px = g_t[xa + k].k == CS_K_ID && tIs(xa + k, pa) && !(k && tIs(xa + k - 1, "."));
        bool py = g_t[ya + k].k == CS_K_ID && tIs(ya + k, pb) && !(k && tIs(ya + k - 1, "."));
        if (px != py) return false;
        long lx = (long)(g_t[xa + k].b - g_t[xa + k].a), ly = (long)(g_t[ya + k].b - g_t[ya + k].a);
        if (!px && (lx != ly || memcmp(g_t[xa + k].a, g_t[ya + k].a, (size_t)lx))) return false;
    }
    return true;
}

/* `xs.iter().max_by(|a, b| K(a).partial_cmp(&K(b)).unwrap())`, `max_by_key(|x| K(x))`, `min_by`, `min_by_key`: the
   item a loop keeps, there when the list has one; `max_by` keeps the last of equals, `min_by` the first (a model
   tester's Rust series, round 1426) */
static bool rustBestBy(SCx *cx, XV *l, const char *m, XV *f, XV *v) {
    bool mx = m[1] == 'a', key = strstr(m, "_key") != NULL, desc = false;
    XV k;
    memset(&k, 0, sizeof(k));
    if (key) {
        if (f->ncp != 1) return false;
        k = *f;
    } else {
        if (f->ncp != 2) return false;
        int s = f->cloFrom, e = f->cloTo;
        if (e - 4 > s && tIs(e - 4, ".") && tIs(e - 3, "unwrap") && tIs(e - 2, "(") && tIs(e - 1, ")")) e -= 4;
        int d = -1;
        for (int q = s; q < e && d < 0; q++) {
            if (tIs(q, "(") || tIs(q, "[")) {
                int c = closeOf(q);
                if (c < 0 || c >= e) return false;
                q = c;
                continue;
            }
            if (tIs(q, ".") && (tIs(q + 1, "partial_cmp") || tIs(q + 1, "cmp")) && tIs(q + 2, "(") && closeOf(q + 2) == e - 1)
                d = q;
        }
        if (d < 0) return false;
        int xa = s, xb = d, ya = d + 3, yb = e - 1;
        while (tIs(xa, "*")) xa++;
        while (tIs(ya, "&") || tIs(ya, "*")) ya++;
        const char *pa = f->cp[0], *pb = f->cp[1];
        bool xA = cmpNames(xa, xb, pa), xB = cmpNames(xa, xb, pb), yA = cmpNames(ya, yb, pa), yB = cmpNames(ya, yb, pb);
        if (xA == xB || yA == yB || xA == yA || xb - xa != yb - ya || xb <= xa) return false;
        if (!cmpSameBut(xa, ya, xb - xa, xA ? pa : pb, xA ? pb : pa)) return false;
        k.clo = true;
        k.cloFrom = xa;
        k.cloTo = xb;
        k.ncp = 1;
        snprintf(k.cp[0], sizeof(k.cp[0]), "%s", xA ? pa : pb);
        desc = !xA;
    }
    char et[64], ev[48], b[48], bn[48], okn[48], hb[64];
    elemOf(l->t, et, sizeof(et));
    size_t sl = strlen(l->s);
    if (findTy(cx, et)) {
        lowFirst(et, b, sizeof(b));
        freshName(cx, b, ev, sizeof(ev));
    } else if (wordOnly(l->s) && sl > 2 && l->s[sl - 1] == 's') singular(cx, l->s, ev, sizeof(ev));
    else freshName(cx, "item", ev, sizeof(ev));
    freshName(cx, g_rsIfLet && cx->declName[0] ? cx->declName : mx ? "best" : "least", bn, sizeof(bn));
    snprintf(hb, sizeof(hb), "%sOk", bn);
    freshName(cx, hb, okn, sizeof(okn));
    /* the key of the item and of the one kept */
    XV kx, kb;
    char sp[1500];
    snprintf(sp, sizeof(sp), "%s", cx->pre);
    cx->pre[0] = '\0';
    int mark = cx->nv;
    addVs(cx, ev, et, cx->line);
    addVs(cx, bn, et, cx->line);
    bool ok = xCloBody(cx, &k, et, ev, NULL, NULL, &kx) && xCloBody(cx, &k, et, bn, NULL, NULL, &kb);
    dropAliases(cx, mark);
    bool extra = cx->pre[0] != '\0';
    snprintf(cx->pre, sizeof(cx->pre), "%s", sp);
    if (!ok || extra || kx.opt || kx.pipe || kx.clo || kb.opt || kb.pipe || kb.clo) return false;
    if (!isNum(kx.t) && strcmp(kx.t, "Text")) return false;
    paren(&kx, CS_P_CMP + 1);
    paren(&kb, CS_P_CMP + 1);
    bool big = mx != desc;
    const char *op = mx ? (big ? ">=" : "<=") : (big ? ">" : "<");
    char zero[80];
    zeroOf(et, zero, sizeof(zero));
    if (!preAdd(cx, "let %s: %s = %s; let %s: Bool = false; loop %s in %s { if !%s || %s %s %s { %s = %s; %s = true; } }", bn, et,
                zero, okn, ev, l->s, okn, kx.s, op, kb.s, bn, ev, okn))
        return false;
    addVs(cx, bn, et, scopeEnd(cx, cx->line));
    addVs(cx, okn, "Bool", scopeEnd(cx, cx->line));
    cx->forms |= CS_F_LINQ | CS_F_OPT;
    if (!xset(v, et, CS_P_ATOM, "%s", bn)) return false;
    v->opt = true;
    snprintf(v->has, sizeof(v->has), "%s", okn);
    return true;
}

/* one comparison from s to e: `X - Y`, `X.compareTo(Y)`, `Integer.compare(X, Y)`; its key added to c */
static bool cmpOne(const XV *f, int s, int e, XV *c) {
    while (tIs(s, "(") && closeOf(s) == e - 1) {
        s++;
        e--;
    }
    int xa, xb, ya, yb;
    if ((tIs(s, "Integer") || tIs(s, "Double") || tIs(s, "Long") || tIs(s, "Float")) && tIs(s + 1, ".") &&
        tIs(s + 2, "compare") && tIs(s + 3, "(") && closeOf(s + 3) == e - 1) {
        int cm = findTop(s + 4, e - 1, ",");
        if (cm < 0) return false;
        xa = s + 4, xb = cm, ya = cm + 1, yb = e - 1;
    } else if (tIs(e - 1, ")") && e - 1 > s) {
        int o = -1;
        for (int q = e - 2; q > s && o < 0; q--)
            if (tIs(q, "(") && closeOf(q) == e - 1) o = q;
        if (o < s + 3 || !(tIs(o - 1, "compareTo") || tIs(o - 1, "CompareTo")) || !tIs(o - 2, ".")) {
            int m = findTop(s + 1, e, "-");
            if (m < 0) return false;
            xa = s, xb = m, ya = m + 1, yb = e;
        } else
            xa = s, xb = o - 2, ya = o + 1, yb = e - 1;
    } else {
        int m = findTop(s + 1, e, "-");
        if (m < 0) return false;
        xa = s, xb = m, ya = m + 1, yb = e;
    }
    const char *pa = f->cp[0], *pb = f->cp[1];
    bool xA = cmpNames(xa, xb, pa), xB = cmpNames(xa, xb, pb), yA = cmpNames(ya, yb, pa), yB = cmpNames(ya, yb, pb);
    if (xA == xB || yA == yB || xA == yA || xb - xa != yb - ya || xb <= xa) return false;
    if (!cmpSameBut(xa, ya, xb - xa, xA ? pa : pb, xA ? pb : pa)) return false;
    XV k;
    memset(&k, 0, sizeof(k));
    k.clo = true;
    k.cloFrom = xa;
    k.cloTo = xb;
    k.ncp = 1;
    snprintf(k.cp[0], sizeof(k.cp[0]), "%s", xA ? pa : pb);
    return ckAdd(c, &k, !xA);
}

/* the keys of a comparator of two from s to e: one comparison, or `X == Y ? tie : first` (`X.equals(Y)`, `!=`) */
static bool cmpKeys(const XV *f, int s, int e, XV *c, int depth) {
    while (tIs(s, "(") && closeOf(s) == e - 1) {
        s++;
        e--;
    }
    int q = findTop(s, e, "?");
    if (q < 0) return cmpOne(f, s, e, c);
    int cl = findTop(q + 1, e, ":");
    if (cl < 0 || depth > 1) return false;
    bool eq;
    int ne = findTop(s, q, "!="), ee = findTop(s, q, "==");
    if (ee > s) eq = true;
    else if (ne > s) eq = false;
    else {
        /* `X.equals(Y)`, `!X.equals(Y)` */
        bool neg = tIs(s, "!");
        int cs = neg ? s + 1 : s;
        if (!tIs(q - 1, ")")) return false;
        int o = -1;
        for (int k = q - 2; k > cs && o < 0; k--)
            if (tIs(k, "(") && closeOf(k) == q - 1) o = k;
        if (o < cs + 2 || !(tIs(o - 1, "equals") || tIs(o - 1, "Equals")) || !tIs(o - 2, ".")) return false;
        eq = !neg;
    }
    int ta = q + 1, tb = cl, fa = cl + 1, fb = e;
    /* the keys that differ come first, the tie's after */
    return eq ? cmpKeys(f, fa, fb, c, depth + 1) && cmpKeys(f, ta, tb, c, depth + 1)
              : cmpKeys(f, ta, tb, c, depth + 1) && cmpKeys(f, fa, fb, c, depth + 1);
}

static bool cmp2(const XV *f, XV *c) {
    if (!f->clo || f->mref || f->ncp != 2) return false;
    xset(c, "", CS_P_ATOM, "comparator");
    c->cmpr = true;
    int s = f->cloFrom, e = f->cloTo;
    if (tIs(s, "return")) s++;
    return cmpKeys(f, s, e, c, 0) && c->nck > 0;
}

/* `xs.sort(c)` with a comparator's keys: the list sorted by each key, the last key first (the sorts keep ties in
 * order). Fields of a record sort as they are; other keys go in a row type first (a model tester's Java series,
 * round 1375). */
static bool sortStmt(SCx *cx, const char *xs, const char *lt, const XV *c, SBuf *o) {
    if (!c->cmpr || c->nck < 1 || !isList(lt) || !wordOnly(xs)) return false;
    char et[64];
    elemOf(lt, et, sizeof(et));
    STy *T = findTy(cx, et);
    char kx[3][400], kt[3][64];
    char ev[48];
    const char *pb = c->ck[0].ncp && c->ck[0].cp[0] ? c->ck[0].cp : "item";
    freshName(cx, pb, ev, sizeof(ev));
    bool plain = T != NULL;
    char sp[1500];
    snprintf(sp, sizeof(sp), "%s", cx->pre);
    cx->pre[0] = '\0';
    bool ok = true;
    int mark = cx->nv;
    addVs(cx, ev, et, cx->line);
    size_t el = strlen(ev);
    for (int k = 0; ok && k < c->nck; k++) {
        XV f, x;
        ckClo(c, k, &f);
        if (!xCloBody(cx, &f, et, ev, NULL, NULL, &x) || x.opt || x.pipe || x.clo || !x.t[0] || isList(x.t) || isMap(x.t))
            ok = false;
        else {
            snprintf(kx[k], sizeof(kx[k]), "%s", x.s);
            snprintf(kt[k], sizeof(kt[k]), "%s", x.t);
            if (!(T && !strncmp(x.s, ev, el) && x.s[el] == '.' && wordOnly(x.s + el + 1))) plain = false;
        }
    }
    dropAliases(cx, mark);
    if (cx->pre[0]) ok = false;
    snprintf(cx->pre, sizeof(cx->pre), "%s", sp);
    if (!ok) return false;
    cx->forms |= CS_F_SORT | CS_F_CLOSURE;
    char cur[1300];
    SBuf b;
    binit(&b, cur, sizeof(cur));
    if (plain) {
        for (int k = 0; k < c->nck; k++) bput(&b, c->ck[k].desc ? "sorted_by_desc(" : "sorted_by(");
        bput(&b, xs);
        for (int k = c->nck - 1; k >= 0; k--) bputf(&b, ", \"%s\")", kx[k] + el + 1);
        if (!b.ok) return false;
        bputf(o, "%s = %s;", xs, cur);
        return o->ok;
    }
    /* `type WarmRow { item: Text; k1: Real; k2: Text; }`, its rows, then the items back in their order */
    char rt[48], cap[40], rows[48], rw[48];
    capFirst(xs, cap, sizeof(cap));
    snprintf(rt, sizeof(rt), "%sRow", cap);
    STy *R = findTy(cx, rt);
    if (R) return false;
    if (cx->nty >= 24) return false;
    R = &cx->ty[cx->nty++];
    memset(R, 0, sizeof(*R));
    snprintf(R->name, sizeof(R->name), "%s", rt);
    snprintf(R->fn[0], sizeof(R->fn[0]), "item");
    snprintf(R->ft[0], sizeof(R->ft[0]), "%s", et);
    R->nf = 1;
    for (int k = 0; k < c->nck; k++) {
        snprintf(R->fn[R->nf], sizeof(R->fn[0]), "k%d", k + 1);
        snprintf(R->ft[R->nf], sizeof(R->ft[0]), "%s", kt[k]);
        R->nf++;
    }
    char nb[48];
    snprintf(nb, sizeof(nb), "%sRows", xs);
    freshName(cx, nb, rows, sizeof(rows));
    freshName(cx, "row", rw, sizeof(rw));
    bputf(o, "type %s { item: %s;", rt, et);
    for (int k = 0; k < c->nck; k++) bputf(o, " k%d: %s;", k + 1, kt[k]);
    bputf(o, " } let %s: %s[] = []; loop %s in %s { %s = %s + [new %s { item: %s", rows, rt, ev, xs, rows, rows, rt, ev);
    for (int k = 0; k < c->nck; k++) bputf(o, ", k%d: %s", k + 1, kx[k]);
    bputf(o, " }]; } %s = []; loop %s in ", xs, rw);
    for (int k = 0; k < c->nck; k++) bput(o, c->ck[k].desc ? "sorted_by_desc(" : "sorted_by(");
    bput(o, rows);
    for (int k = c->nck - 1; k >= 0; k--) bputf(o, ", \"k%d\")", k + 1);
    bputf(o, " { %s = %s + [%s.item]; }", xs, xs, rw);
    cx->forms |= CS_F_SORTKEY;
    return o->ok;
}

/* a lambda, `x => e`, `(a, b) => e` or `x => { return e; }`, from s to e */
static bool xLambda(int s, int e, XV *v) {
    int arrow = findTop(s, e, "=>");
    if (arrow < 0 && g_java) arrow = findTop(s, e, "->");
    if (arrow < 0) return false;
    xset(v, "", CS_P_ATOM, "lambda");
    v->clo = true;
    v->ncp = 0;
    if (arrow == s + 1 && g_t[s].k == CS_K_ID) {
        tokText(s, v->cp[0], sizeof(v->cp[0]));
        v->ncp = 1;
    } else if (tIs(s, "(") && closeOf(s) == arrow - 1) {
        int k = s + 1;
        while (k < arrow - 1) {
            int pe = findTop(k, arrow - 1, ",");
            if (pe < 0) pe = arrow - 1;
            if (pe == k || g_t[pe - 1].k != CS_K_ID || v->ncp >= 2) return false;
            tokText(pe - 1, v->cp[v->ncp], sizeof(v->cp[0]));
            v->ncp++;
            k = pe + 1;
        }
    } else return false;
    int from = arrow + 1, to = e;
    if (tIs(from, "{") && closeOf(from) == e - 1) {
        from++;
        to = e - 1;
        if (tIs(from, "return")) from++;
        while (to > from && tIs(to - 1, ";")) to--;
        if (findTop(from, to, ";") >= 0) return false;
    }
    if (from >= to) return false;
    v->cloFrom = from;
    v->cloTo = to;
    return true;
}

/* arguments from the `(` at open: a value, a lambda, `out var n`, `name: value` */
static int xArgs(SCx *cx, int open, XArg *a, int max) {
    int close = closeOf(open);
    if (close < 0 || close > g_lim) return -1;
    int n = 0, i = open + 1;
    while (i < close) {
        int e = findTop(i, close, ",");
        int bar = -1;
        if (g_rust && (tIs(i, "|") || (tIs(i, "move") && tIs(i + 1, "|")))) {
            /* a Rust closure's `|a, b|`: its commas are its own */
            for (int q = tIs(i, "move") ? i + 2 : i + 1; q < close && bar < 0; q++)
                if (tIs(q, "|")) bar = q;
            if (bar < 0) return -1;
            e = findTop(bar + 1, close, ",");
        }
        if (g_java) {
            /* a type witness, `Map.Entry.<String, Integer>comparingByValue()`: its comma is its own (round 1422) */
            for (int q = i; q + 1 < close && e > 0; q++)
                if (tIs(q, ".") && tIs(q + 1, "<")) {
                    int gt = q + 2;
                    while (gt < close && !tIs(gt, ">")) gt++;
                    if (gt < close && q < e && e < gt) e = findTop(gt + 1, close, ",");
                    q = gt;
                }
        }
        if (e < 0) e = close;
        if (n >= max) return -1;
        a[n].lab[0] = '\0';
        a[n].out = a[n].outNew = false;
        a[n].outName[0] = a[n].outTy[0] = '\0';
        int s = i;
        if (!g_rust && g_t[s].k == CS_K_ID && tIs(s + 1, ":") && s + 2 < e) {
            tokText(s, a[n].lab, sizeof(a[n].lab));
            s += 2;
        }
        if (g_rust && (bar > 0 || tIs(s, "||") || (tIs(s, "move") && tIs(s + 1, "||")))) {
            if (!rustLambda(s, e, &a[n].v)) return -1;
        } else if (!g_rust && !g_java && (tIs(s, "out") || tIs(s, "ref"))) {
            /* `out var n`, `out int n`, `out n` */
            int q = s + 1;
            if (e == q + 2 && g_t[q + 1].k == CS_K_ID) {
                a[n].outNew = true;
                tokText(q + 1, a[n].outName, sizeof(a[n].outName));
                if (!tIs(q, "var") && !swType(cx, g_t[q].a, g_t[q].b, a[n].outTy, sizeof(a[n].outTy))) return -1;
            } else if (e == q + 1 && g_t[q].k == CS_K_ID) tokText(q, a[n].outName, sizeof(a[n].outName));
            else return -1;
            a[n].out = true;
            xset(&a[n].v, "", CS_P_ATOM, "out");
        } else if (findTop(s, e, "=>") > s || (g_java && findTop(s, e, "->") > s)) {
            if (!xLambda(s, e, &a[n].v)) return -1;
        } else if ((g_java || (g_rust && (tIs(s, "str") || tIs(s, "String")))) && e == s + 3 && g_t[s].k == CS_K_ID &&
                   tIs(s + 1, "::")) {
            /* `Reading::city` is `r -> r.city()`; `TreeMap::new` names the map `groupingBy` makes */
            XV *w = &a[n].v;
            if (!xset(w, "", CS_P_ATOM, "%.*s", (int)(g_t[s + 2].b - g_t[s].a), g_t[s].a)) return -1;
            tokText(s, w->mrT, sizeof(w->mrT));
            tokText(s + 2, w->mrM, sizeof(w->mrM));
            if (tIs(s + 2, "new")) w->sym = true;
            else if (g_t[s + 2].k == CS_K_ID) w->clo = w->mref = true;
            else return -1;
        } else if (g_java && e == s + 5 && tIs(s, "Map") && tIs(s + 1, ".") && tIs(s + 2, "Entry") && tIs(s + 3, "::") &&
                   (tIs(s + 4, "getKey") || tIs(s + 4, "getValue"))) {
            /* `Map.Entry::getKey`: an entry's key (a model tester's Java series, round 1422) */
            XV *w = &a[n].v;
            if (!xset(w, "", CS_P_ATOM, "%.*s", (int)(g_t[s + 4].b - g_t[s].a), g_t[s].a)) return -1;
            snprintf(w->mrT, sizeof(w->mrT), "Entry");
            tokText(s + 4, w->mrM, sizeof(w->mrM));
            w->clo = w->mref = true;
        } else if (!xSub(cx, s, e, &a[n].v)) return -1;
        n++;
        i = e + 1;
    }
    g_p = close + 1;
    return n;
}

/* a C# literal's text in Aether's quotes: `@"a\b"` is `"a\\b"`, `'c'` is `"c"`; in an interpolation, `{{` is `{` */
static bool litPut(SBuf *o, const char *a, const char *b, bool verb, bool interp) {
    for (const char *c = a; c < b; c++) {
        if (verb && *c == '"' && c + 1 < b && c[1] == '"') {
            bput(o, "\\\"");
            c++;
        } else if (verb && *c == '\\') bput(o, "\\\\");
        else if (interp && (*c == '{' || *c == '}') && c + 1 < b && c[1] == *c) {
            bputn(o, c, 1);
            c++;
        } else if (!verb && *c == '\\' && c + 1 < b) {
            if (c[1] == '\'') bput(o, "'");
            else bputn(o, c, 2);
            c++;
        } else if (*c == '"') bput(o, "\\\"");
        else bputn(o, c, 1);
    }
    return o->ok;
}

/* `$"...{x}...{y:F2}..."`: println's pieces (pieces), or one text joined by `+` */
static bool xInterp(SCx *cx, int i, XV *v, bool pieces) {
    const char *a = g_t[i].a, *b = g_t[i].b;
    bool verb = g_t[i].verb;
    char out[1300];
    SBuf o;
    binit(&o, out, sizeof(out));
    const char *lit = a;
    int parts = 0;
    for (const char *c = a; c < b; c++) {
        if ((*c == '{' || *c == '}') && c + 1 < b && c[1] == *c) {
            c++;
            continue;
        }
        if (*c != '{') continue;
        /* the hole's end, and its format after a `:` outside brackets */
        const char *e = c + 1, *colon = NULL;
        int d = 0;
        for (; e < b; e++) {
            if (litAt(e, b)) {
                const char *se = litEnd(e, b);
                if (!se) return false;
                e = se - 1;
                continue;
            }
            if (*e == '(' || *e == '[' || *e == '{') d++;
            else if (*e == ')' || *e == ']') d--;
            else if (*e == '}') {
                if (d == 0) break;
                d--;
            } else if (*e == ':' && d == 0 && !colon) colon = e;
            else if (*e == ',' && d == 0 && !colon) return false; /* an alignment */
        }
        if (e >= b) return false;
        if (c > lit) {
            bput(&o, parts++ ? (pieces ? ", " : " + ") : "");
            bput(&o, "\"");
            litPut(&o, lit, c, verb, true);
            bput(&o, "\"");
        }
        XV x;
        if (!xText(cx, c + 1, colon ? colon : e, &x) || x.opt || x.pipe || x.clo) return false;
        if (colon) {
            XV y;
            if (!fmtSpec(&x, colon + 1, (size_t)(e - colon - 1), &y)) return false;
            x = y;
            cx->forms |= CS_F_FMT;
        }
        if (strcmp(x.t, "Text") && strcmp(x.t, "Int") && strcmp(x.t, "Real") && strcmp(x.t, "Bool")) return false;
        if (!pieces) {
            if (!asText(&x)) return false;
            paren(&x, CS_P_MUL);
        } else if (x.pr == CS_P_TERN) paren(&x, CS_P_ATOM);
        bputf(&o, "%s%s", parts++ ? (pieces ? ", " : " + ") : "", x.s);
        lit = e + 1;
        c = e;
    }
    if (b > lit || !parts) {
        bput(&o, parts++ ? (pieces ? ", " : " + ") : "");
        bput(&o, "\"");
        litPut(&o, lit, b, verb, true);
        bput(&o, "\"");
    }
    if (!o.ok) return false;
    xset(v, "Text", pieces || parts == 1 ? CS_P_ATOM : CS_P_ADD, "%s", out);
    if (pieces) v->sym = true;
    return true;
}

/* a plain literal: `"a"`, `@"a"`, `'c'` */
static bool litValue(int i, XV *v) {
    char out[1300];
    SBuf o;
    binit(&o, out, sizeof(out));
    bput(&o, "\"");
    if (g_t[i].chr && g_t[i].b - g_t[i].a == 1 && *g_t[i].a == '"') bput(&o, "\\\"");
    else litPut(&o, g_t[i].a, g_t[i].b, g_t[i].verb, false);
    bput(&o, "\"");
    return o.ok && xset(v, "Text", CS_P_ATOM, "%s", out);
}

/* `"{0}: {1:F2}"` with its arguments, as println's pieces */
static bool composite(SCx *cx, int i, XArg *a, int na, char *o, size_t n) {
    (void)cx;
    const char *s = g_t[i].a, *b = g_t[i].b;
    SBuf ob;
    binit(&ob, o, n);
    const char *lit = s;
    int parts = 0;
    for (const char *c = s; c < b; c++) {
        if ((*c == '{' || *c == '}') && c + 1 < b && c[1] == *c) {
            c++;
            continue;
        }
        if (*c != '{') continue;
        const char *e = c + 1;
        int k = 0;
        while (e < b && isdigit((unsigned char)*e)) k = k * 10 + (*e++ - '0');
        const char *fs = NULL, *fe = NULL;
        if (e < b && *e == ':') {
            fs = e + 1;
            while (e < b && *e != '}') e++;
            fe = e;
        }
        if (e >= b || *e != '}' || e == c + 1 || k >= na) return false;
        if (c > lit) {
            bputf(&ob, "%s\"", parts++ ? ", " : "");
            litPut(&ob, lit, c, g_t[i].verb, true);
            bput(&ob, "\"");
        }
        XV x = a[k].v;
        if (x.opt || x.pipe || x.clo || a[k].out) return false;
        if (fs) {
            XV y;
            if (!fmtSpec(&x, fs, (size_t)(fe - fs), &y)) return false;
            x = y;
        }
        if (x.pr == CS_P_TERN) paren(&x, CS_P_ATOM);
        bputf(&ob, "%s%s", parts++ ? ", " : "", x.s);
        lit = e + 1;
        c = e;
    }
    if (b > lit || !parts) {
        bputf(&ob, "%s\"", parts++ ? ", " : "");
        litPut(&ob, lit, b, g_t[i].verb, true);
        bput(&ob, "\"");
    }
    return ob.ok;
}

static bool xPost(SCx *cx, XV *v);
static bool xUn(SCx *cx, XV *v);

static bool xAtom(SCx *cx, XV *v) {
    if (atEnd()) return false;
    int i = g_p;
    STok *t = &g_t[i];
    if (t->k == CS_K_NUM) {
        g_p++;
        char s[64];
        int n = 0;
        for (const char *c = t->a; c < t->b && n < 60; c++)
            if (*c != '_') s[n++] = *c;
        s[n] = '\0';
        if (t->real && !strpbrk(s, ".eE") && n < 60) snprintf(s + n, sizeof(s) - (size_t)n, ".0");
        if (s[0] == '.') {
            char tmp[64];
            snprintf(tmp, sizeof(tmp), "0%s", s);
            snprintf(s, sizeof(s), "%s", tmp);
        }
        return xset(v, t->real ? "Real" : "Int", CS_P_ATOM, "%s", s);
    }
    if (t->k == CS_K_STR) {
        g_p++;
        if (t->interp) return xInterp(cx, i, v, false);
        return litValue(i, v);
    }
    if (t->k == CS_K_ID && cx->nen && i + 2 < g_lim && tIs(i + 1, ".") && g_t[i + 2].k == CS_K_ID) {
        /* an enum's case, `Kind.In`, is its text (round 1420) */
        char en[48], cn[32];
        tokText(i, en, sizeof(en));
        SEnum *E = findEnum(cx, en);
        if (E && !findV(cx, t->a, t->b) && g_java && tIs(i + 2, "values") && tIs(i + 3, "(") && tIs(i + 4, ")")) {
            /* `Device.values()`: the cases' texts, in order (a model tester's Java series, round 1424) */
            char lit[600];
            SBuf b;
            binit(&b, lit, sizeof(lit));
            for (int c = 0; c < E->nc; c++) bputf(&b, "%s%s", c ? ", " : "", E->cr[c]);
            if (!b.ok) return false;
            g_p = i + 5;
            cx->forms |= CS_F_TYPE;
            return xset(v, "Text[]", CS_P_ATOM, "[%s]", lit);
        }
        if (E && !findV(cx, t->a, t->b)) {
            tokText(i + 2, cn, sizeof(cn));
            for (int c = 0; c < E->nc; c++)
                if (!strcmp(E->cn[c], cn)) {
                    g_p = i + 3;
                    cx->forms |= CS_F_TYPE;
                    return xset(v, "Text", CS_P_ATOM, "%s", E->cr[c]);
                }
            return false;
        }
    }
    if (tIs(i, "[")) {
        /* a list, `[a, b]`: Aether's own, in a line already mended (round 1375: such a line read as C# had been
         * called "still Java") */
        int c = closeOf(i);
        if (c < 0 || c > g_lim) return false;
        char s[1300], et[64] = "";
        SBuf b;
        binit(&b, s, sizeof(s));
        int n = 0;
        for (int q = i + 1; q < c;) {
            int e = findTop(q, c, ",");
            if (e < 0) e = c;
            XV x;
            int sl = g_lim;
            g_lim = e;
            bool ok = e > q && xSub(cx, q, e, &x);
            g_lim = sl;
            if (!ok || x.opt || x.pipe || x.clo || !x.t[0]) return false;
            if (!et[0]) snprintf(et, sizeof(et), "%s", x.t);
            else if (!strcmp(et, "Real")) asReal(&x);
            if (strcmp(x.t, et)) return false;
            bputf(&b, "%s%s", n++ ? ", " : "", x.s);
            q = e + 1;
        }
        if (!b.ok) return false;
        g_p = c + 1;
        if (!n) return xset(v, "", CS_P_ATOM, "[]");
        char lt[80];
        snprintf(lt, sizeof(lt), "%s[]", et);
        return xset(v, lt, CS_P_ATOM, "[%s]", s);
    }
    if (tIs(i, "(")) {
        int c = closeOf(i);
        if (c < 0 || c > g_lim) return false;
        /* a cast: `(double)x`, `(int)x` */
        char ct[64];
        if (c == i + 2 && g_t[i + 1].k == CS_K_ID && c + 1 < g_lim && swType(cx, g_t[i + 1].a, g_t[i + 1].b, ct, sizeof(ct)) &&
            isNum(ct) && (g_t[c + 1].k != CS_K_OP || tIs(c + 1, "(") || tIs(c + 1, "-"))) {
            g_p = c + 1;
            XV x;
            if (!xUn(cx, &x) || !isNum(x.t) || x.opt || x.pipe) return false;
            cx->forms |= CS_F_CONV;
            if (!strcmp(ct, "Real")) {
                asReal(&x);
                *v = x;
                return true;
            }
            if (!strcmp(x.t, "Int")) {
                *v = x;
                return true;
            }
            return xset(v, "Int", CS_P_ATOM, "trunc(%s)", x.s);
        }
        if (findTop(i + 1, c, ",") > 0) {
            xset(v, "", CS_P_ATOM, "tuple");
            v->tup = true;
            v->tupFrom = i + 1;
            v->tupTo = c;
            g_p = c + 1;
            return true;
        }
        XV in;
        if (!xSub(cx, i + 1, c, &in)) return false;
        g_p = c + 1;
        *v = in;
        if (v->rng || v->opt || v->pipe || v->srt) return true;
        paren(v, CS_P_ATOM);
        return true;
    }
    if (g_rust) {
        bool handled;
        bool ok = rustAtom(cx, i, v, &handled);
        if (handled) return ok;
    }
    if (!g_rust && tIs(i, "new")) return xNew(cx, i, v);
    if (t->k != CS_K_ID) return false;
    char nm[64];
    tokText(i, nm, sizeof(nm));
    if (!strcmp(nm, "true") || !strcmp(nm, "false")) {
        g_p++;
        return xset(v, "Bool", CS_P_ATOM, "%s", nm);
    }
    if (!strcmp(nm, "null")) {
        g_p++;
        xset(v, "", CS_P_ATOM, "nil");
        v->nil = true;
        return true;
    }
    if (g_java && !strcmp(nm, "Map") && tIs(i + 1, ".") && tIs(i + 2, "Entry") && tIs(i + 3, ".") && !findVs(cx, nm)) {
        /* `Map.Entry.comparingByValue()`, `Map.Entry.<String, Integer>comparingByKey()`: a comparator of entries
           (a model tester's Java series, round 1422) */
        int k = i + 4;
        if (tIs(k, "<")) {
            while (k < g_lim && !tIs(k, ">")) k++;
            k++;
        }
        if (k + 2 >= g_lim || !(tIs(k, "comparingByValue") || tIs(k, "comparingByKey")) || !tIs(k + 1, "(") ||
            !tIs(k + 2, ")"))
            return false;
        XV f;
        memset(&f, 0, sizeof(f));
        f.clo = f.mref = true;
        snprintf(f.mrT, sizeof(f.mrT), "Entry");
        snprintf(f.mrM, sizeof(f.mrM), "%s", tIs(k, "comparingByKey") ? "getKey" : "getValue");
        g_p = k + 3;
        xset(v, "", CS_P_ATOM, "comparator");
        v->cmpr = true;
        return ckAdd(v, &f, false);
    }
    if (g_java && !strcmp(nm, "Optional") && tIs(i + 1, ".") && tIs(i + 3, "(") && !findVs(cx, nm)) {
        /* `Optional.empty()` is none; `Optional.of(x)` is x, there (a model tester's Java series, round 1422) */
        int cp = closeOf(i + 3);
        if (cp < 0 || cp >= g_lim) return false;
        if (tIs(i + 2, "empty") && cp == i + 4) {
            g_p = cp + 1;
            xset(v, "", CS_P_ATOM, "nil");
            v->nil = true;
            return true;
        }
        if ((tIs(i + 2, "of") || tIs(i + 2, "ofNullable")) && cp > i + 4) {
            int sl = g_lim;
            g_lim = cp;
            bool ok = xSub(cx, i + 4, cp, v) && !v->opt && !v->nil && !v->pipe && !v->clo;
            g_lim = sl;
            if (!ok) return false;
            g_p = cp + 1;
            return true;
        }
        return false;
    }
    if (i + 2 < g_lim && tIs(i + 1, ".") && g_t[i + 2].k == CS_K_ID && isStaticClass(nm) && !findVs(cx, nm))
        return xStatic(cx, i, v);
    if (isKeyword(i) && !tIs(i, "this") && !(g_rust && tIs(i, "self"))) return false;
    g_p++;
    if (at("(")) {
        XArg *a = (XArg *)calloc(8, sizeof(XArg));
        if (!a) return false;
        int na = xArgs(cx, g_p, a, 8);
        bool ok = na >= 0 && xCall(cx, nm, a, na, v);
        free(a);
        return ok;
    }
    SVar *var = findVs(cx, nm);
    if (var) {
        if (var->kvKey[0]) {
            /* a map's pair: `kv.Key`, `kv.Value` */
            if (!at(".") || g_p + 1 >= g_lim) return false;
            if (g_rust && g_t[g_p + 1].k == CS_K_NUM && g_t[g_p + 1].b == g_t[g_p + 1].a + 1 && strchr("01", *g_t[g_p + 1].a)) {
                /* Rust's pair, `(k, v)`: `kv.0`, `kv.1` */
                bool key = *g_t[g_p + 1].a == '0';
                g_p += 2;
                if (key) return xset(v, "Text", CS_P_ATOM, "%s", var->kvKey);
                xset(v, var->ty, CS_P_ATOM, "%s", var->kvVal);
                return true;
            }
            if (tIs(g_p + 1, "Key")) {
                g_p += 2;
                return xset(v, "Text", CS_P_ATOM, "%s", var->kvKey);
            }
            if (tIs(g_p + 1, "Value")) {
                g_p += 2;
                xset(v, var->ty, CS_P_ATOM, "%s", var->kvVal);
                return true;
            }
            /* Java's `e.getKey()`, `e.getValue()` */
            if (g_java && (tIs(g_p + 1, "getKey") || tIs(g_p + 1, "getValue")) && tIs(g_p + 2, "(") && tIs(g_p + 3, ")")) {
                bool key = tIs(g_p + 1, "getKey");
                g_p += 4;
                if (key) return xset(v, "Text", CS_P_ATOM, "%s", var->kvKey);
                xset(v, var->ty, CS_P_ATOM, "%s", var->kvVal);
                return true;
            }
            return false;
        }
        if (var->alias[0]) {
            xset(v, var->ty, strchr(var->alias, ' ') ? CS_P_ADD : CS_P_ATOM, "%s", var->alias);
            paren(v, CS_P_ATOM);
            return true;
        }
        xset(v, var->ty, CS_P_ATOM, "%s", nm);
        v->tree = var->tree;
        v->ins = var->ins;
        if (var->has[0] &&
            !(g_java && !((at("==") || at("!=")) && tIs(g_p + 1, "null")) &&
              /* an `Optional`'s `l.isPresent()`, `l.get()` (round 1422) */
              !(at(".") && tIs(g_p + 2, "(") &&
                (tIs(g_p + 1, "isPresent") || tIs(g_p + 1, "isEmpty") || tIs(g_p + 1, "get") || tIs(g_p + 1, "orElse"))))) {
            v->opt = true;
            snprintf(v->has, sizeof(v->has), "%s", var->has);
        }
        return true;
    }
    return false;
}

/* postfix: `.M`, `.M(args)`, `[i]`, `!`, `?.` */
static bool xPost(SCx *cx, XV *v) {
    if (!xAtom(cx, v)) return false;
    for (;;) {
        if (!g_rust && at("!") && !(g_p + 1 < g_lim && tIs(g_p + 1, "="))) {
            /* `x!`, the null-forgiving one */
            g_p++;
            unwrap(v);
            continue;
        }
        if (g_rust && at(".") && g_p + 1 < g_lim && g_t[g_p + 1].k == CS_K_NUM) {
            /* `pair.1` on a tuple's row: its field */
            STy *R = v->opt || v->pipe ? NULL : findTy(cx, v->t);
            int ix = *g_t[g_p + 1].a - '0';
            if (!R || !R->tup || g_t[g_p + 1].b != g_t[g_p + 1].a + 1 || ix < 0 || ix >= R->nf) return false;
            paren(v, CS_P_ATOM);
            char s[400];
            if (snprintf(s, sizeof(s), "%s.%s", v->s, R->fn[ix]) >= (int)sizeof(s)) return false;
            char ft[64];
            snprintf(ft, sizeof(ft), "%s", R->ft[ix]);
            if (!xset(v, ft, CS_P_ATOM, "%s", s)) return false;
            g_p += 2;
            continue;
        }
        if ((at(".") || at("?.")) && g_p + 1 < g_lim && g_t[g_p + 1].k == CS_K_ID) {
            if (at("?.")) unwrap(v);
            char m[48];
            tokText(g_p + 1, m, sizeof(m));
            g_p += 2;
            g_turbo[0] = '\0';
            if (g_rust && at("::") && g_p + 1 < g_lim && tIs(g_p + 1, "<")) {
                /* a turbofish, `parse::<f64>()`, `collect::<Vec<_>>()`: the type it names */
                int d = 0, q = g_p + 1;
                for (; q < g_lim; q++) {
                    if (tIs(q, "<")) d++;
                    else if (tIs(q, ">")) d--;
                    else if (tIs(q, ">>")) d -= 2;
                    if (d <= 0) break;
                }
                if (d != 0 || q >= g_lim || q == g_p + 2) return false;
                if (g_t[q - 1].b - g_t[g_p + 2].a >= (long)sizeof(g_turbo) - 2) return false;
                snprintf(g_turbo, sizeof(g_turbo), "%.*s%s", (int)(g_t[q - 1].b - g_t[g_p + 2].a), g_t[g_p + 2].a,
                         tIs(q, ">>") ? ">" : "");
                g_p = q + 1;
            }
            XArg *a = (XArg *)calloc(8, sizeof(XArg));
            if (!a) return false;
            int na = 0;
            bool call = false;
            if (at("(")) {
                call = true;
                na = xArgs(cx, g_p, a, 8);
            }
            XV r = *v;
            bool ok = na >= 0 && xMember(cx, &r, m, a, na, call, v);
            free(a);
            g_turbo[0] = '\0';
            if (!ok) return false;
            continue;
        }
        if (at("[")) {
            int c = closeOf(g_p);
            if (c < 0 || c > g_lim) return false;
            if (g_rust && c > g_p + 2 && (tIs(c - 1, "..") || tIs(g_p + 1, "..")) && (isList(v->t) || !strcmp(v->t, "Text"))) {
                /* `&xs[1..]`, `&s[..n]`: Aether's slice the same (a model tester's Go series, walked ahead of round 1432) */
                bool lo = !tIs(g_p + 1, ".."), hi = !tIs(c - 1, "..");
                if (lo == hi) return false;
                XV k;
                if (!xSub(cx, lo ? g_p + 1 : g_p + 2, lo ? c - 1 : c, &k) || strcmp(k.t, "Int") || k.opt || k.pipe) return false;
                g_p = c + 1;
                if (v->pipe && !settle(cx, v, cx->declName)) return false;
                v->srt = false;
                paren(v, CS_P_ATOM);
                char m[1300], lt[64];
                snprintf(m, sizeof(m), "%s", v->s);
                snprintf(lt, sizeof(lt), "%s", v->t);
                xset(v, lt, CS_P_ATOM, lo ? "%s[%s..]" : "%s[..%s]", m, k.s);
                continue;
            }
            XV k;
            if (!xSub(cx, g_p + 1, c, &k)) return false;
            g_p = c + 1;
            if (v->pipe && !settle(cx, v, cx->declName)) return false;
            v->srt = false;
            if (isMap(v->t)) {
                char vt[64];
                valOf(v->t, vt, sizeof(vt));
                if (strcmp(k.t, "Text")) return false;
                char m[300];
                snprintf(m, sizeof(m), "%s", v->s);
                xset(v, vt, CS_P_ATOM, "%s[%s]", m, k.s);
                continue;
            }
            if (isList(v->t) || !strcmp(v->t, "Text")) {
                char et[64];
                if (isList(v->t)) elemOf(v->t, et, sizeof(et));
                else snprintf(et, sizeof(et), "Text");
                if (strcmp(k.t, "Int")) return false;
                paren(v, CS_P_ATOM);
                char m[1300], lt[64];
                snprintf(m, sizeof(m), "%s", v->s);
                snprintf(lt, sizeof(lt), "%s", v->t);
                xset(v, k.rng ? lt : et, CS_P_ATOM, "%s[%s]", m, k.s);
                continue;
            }
            return false;
        }
        break;
    }
    return true;
}

/* Rust's `x as f64`, `n as usize` */
static bool rustCast(SCx *cx, XV *v) {
    while (at("as") && g_p + 1 < g_lim && g_t[g_p + 1].k == CS_K_ID) {
        char ct[64];
        if (!swType(cx, g_t[g_p + 1].a, g_t[g_p + 1].b, ct, sizeof(ct)) || !isNum(ct) || !isNum(v->t) || v->opt || v->pipe)
            return false;
        g_p += 2;
        cx->forms |= CS_F_CONV;
        if (!strcmp(ct, "Real")) asReal(v);
        else if (!strcmp(v->t, "Real")) {
            /* `as i32` drops the fraction, as `int` does */
            char tmp[1300];
            snprintf(tmp, sizeof(tmp), "int(%s)", v->s);
            xset(v, "Int", CS_P_ATOM, "%s", tmp);
        }
    }
    return true;
}

static bool xUn(SCx *cx, XV *v) {
    if (g_rust && (at("&") || at("*"))) {
        /* a reference, `&xs`, `&mut m`, and a dereference, `*v`, are the value in Aether */
        g_p++;
        if (at("mut")) g_p++;
        return xUn(cx, v);
    }
    if (at("!")) {
        g_p++;
        if (!xUn(cx, v) || strcmp(v->t, "Bool")) return false;
        paren(v, CS_P_UN);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "!%s", v->s);
        return xset(v, "Bool", CS_P_UN, "%s", tmp);
    }
    if (at("-")) {
        g_p++;
        if (!xUn(cx, v) || !isNum(v->t)) return false;
        paren(v, CS_P_UN);
        char tmp[1300], t[16];
        snprintf(tmp, sizeof(tmp), "-%s", v->s);
        snprintf(t, sizeof(t), "%s", v->t);
        return xset(v, t, CS_P_UN, "%s", tmp);
    }
    if (!xPost(cx, v)) return false;
    return !g_rust || rustCast(cx, v);
}

static bool xMul(SCx *cx, XV *v) {
    if (!xUn(cx, v)) return false;
    while (at("*") || at("/") || at("%")) {
        char op = *g_t[g_p].a;
        g_p++;
        XV r;
        if (!xUn(cx, &r) || !isNum(v->t) || !isNum(r.t) || v->opt || r.opt) return false;
        const char *o = op == '*' ? "*" : op == '%' ? "%" : "/";
        char t[16];
        if (!strcmp(v->t, "Real") || !strcmp(r.t, "Real")) {
            if (op == '%') return false;
            asReal(v);
            asReal(&r);
            snprintf(t, sizeof(t), "Real");
        } else {
            snprintf(t, sizeof(t), "Int");
            /* C# divides Ints whole; Aether's `/` gives a Real */
            if (op == '/') o = "div";
        }
        paren(v, CS_P_MUL);
        paren(&r, CS_P_MUL + 1);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s %s %s", v->s, o, r.s);
        if (!xset(v, t, CS_P_MUL, "%s", tmp)) return false;
    }
    return true;
}

static bool xAdd(SCx *cx, XV *v) {
    if (!xMul(cx, v)) return false;
    while (at("+") || at("-")) {
        char op = *g_t[g_p].a;
        g_p++;
        XV r;
        if (!xMul(cx, &r) || v->opt || r.opt || v->pipe || r.pipe) return false;
        char t[64];
        if (op == '+' && (!strcmp(v->t, "Text") || !strcmp(r.t, "Text"))) {
            /* C# makes the other side a text */
            if (!asText(v) || !asText(&r)) return false;
        }
        if (!strcmp(v->t, "Text") && !strcmp(r.t, "Text") && op == '+') snprintf(t, sizeof(t), "Text");
        else if (isList(v->t) && !strcmp(v->t, r.t) && op == '+') snprintf(t, sizeof(t), "%s", v->t);
        else if (isNum(v->t) && isNum(r.t)) {
            if (!strcmp(v->t, "Real") || !strcmp(r.t, "Real")) {
                asReal(v);
                asReal(&r);
            }
            snprintf(t, sizeof(t), "%s", v->t);
        } else return false;
        paren(v, CS_P_ADD);
        paren(&r, CS_P_ADD + 1);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s %c %s", v->s, op, r.s);
        if (!xset(v, t, CS_P_ADD, "%s", tmp)) return false;
    }
    return true;
}

static bool xRange(SCx *cx, XV *v) {
    if (!xAdd(cx, v)) return false;
    if (at("..") || (g_rust && at("..="))) {
        /* Aether's own `a..b`, in a line already mended; Rust's `a..=b` takes b too (hiIn) */
        bool incl = at("..=");
        g_p++;
        XV r;
        if (!xAdd(cx, &r) || strcmp(v->t, "Int") || strcmp(r.t, "Int")) return false;
        char lo[160], hi[160], hin[160] = "";
        snprintf(lo, sizeof(lo), "%s", v->s);
        if (incl) {
            snprintf(hin, sizeof(hin), "%s", r.s);
            paren(&r, CS_P_ADD);
            snprintf(hi, sizeof(hi), "%s + 1", r.s);
        } else
            snprintf(hi, sizeof(hi), "%s", r.s);
        xset(v, "Int", CS_P_ATOM, "%s..%s", lo, hi);
        v->rng = true;
        snprintf(v->lo, sizeof(v->lo), "%s", lo);
        snprintf(v->hi, sizeof(v->hi), "%s", hi);
        snprintf(v->hiIn, sizeof(v->hiIn), "%s", hin);
    }
    return true;
}

static bool xCoal(SCx *cx, XV *v) {
    if (!xRange(cx, v)) return false;
    if (at("??")) {
        g_p++;
        XV d;
        if (!xCoal(cx, &d) || !v->opt || d.opt || d.pipe) return false;
        char tmp[1300], t[64];
        snprintf(t, sizeof(t), "%s", v->t);
        snprintf(tmp, sizeof(tmp), "if %s { %s } else { %s }", v->has, v->s, d.s);
        return xset(v, t, CS_P_TERN, "%s", tmp);
    }
    return true;
}

static bool xCmp(SCx *cx, XV *v) {
    if (!xCoal(cx, v)) return false;
    static const char *const ops[] = { "==", "!=", "<=", ">=", "<", ">", NULL };
    for (int i = 0; ops[i]; i++) {
        if (!at(ops[i])) continue;
        g_p++;
        XV r;
        if (!xCoal(cx, &r)) return false;
        bool eq = !strcmp(ops[i], "=="), ne = !strcmp(ops[i], "!=");
        if (v->cmp || r.cmp) {
            /* `a.compareTo(b) < 0` is `a < b` */
            if (!v->cmp || r.cmp || strcmp(r.s, "0")) return false;
            char tmp[700];
            snprintf(tmp, sizeof(tmp), "%s %s %s", v->cmpL, ops[i], v->cmpR);
            v->cmp = false;
            return xset(v, "Bool", CS_P_CMP, "%s", tmp);
        }
        /* `x == nil` */
        if ((eq || ne) && (r.nil || v->nil)) {
            XV *o = r.nil ? v : &r;
            if (!o->opt) return false;
            char h[300];
            snprintf(h, sizeof(h), "%s", o->has);
            bool simple = wordOnly(h) || (strchr(h, '(') && h[strlen(h) - 1] == ')' && !strchr(h, ' '));
            if (eq) return xset(v, "Bool", CS_P_UN, simple ? "!%s" : "!(%s)", h);
            return xset(v, "Bool", wordOnly(h) ? CS_P_ATOM : CS_P_CMP, "%s", h);
        }
        if (v->opt || r.opt || v->pipe || r.pipe) return false;
        if (isNum(v->t) && isNum(r.t) && strcmp(v->t, r.t)) {
            asReal(v);
            asReal(&r);
        } else if (strcmp(v->t, r.t)) return false;
        paren(v, CS_P_CMP + 1);
        paren(&r, CS_P_CMP + 1);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s %s %s", v->s, ops[i], r.s);
        return xset(v, "Bool", CS_P_CMP, "%s", tmp);
    }
    return true;
}

static bool xAnd(SCx *cx, XV *v) {
    if (!xCmp(cx, v)) return false;
    while (at("&&")) {
        g_p++;
        XV r;
        if (!xCmp(cx, &r) || strcmp(v->t, "Bool") || strcmp(r.t, "Bool")) return false;
        paren(v, CS_P_AND);
        paren(&r, CS_P_AND + 1);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s && %s", v->s, r.s);
        if (!xset(v, "Bool", CS_P_AND, "%s", tmp)) return false;
    }
    return true;
}

static bool xOr(SCx *cx, XV *v) {
    if (!xAnd(cx, v)) return false;
    while (at("||")) {
        g_p++;
        XV r;
        if (!xAnd(cx, &r) || strcmp(v->t, "Bool") || strcmp(r.t, "Bool")) return false;
        paren(v, CS_P_OR);
        paren(&r, CS_P_OR + 1);
        char tmp[1300];
        snprintf(tmp, sizeof(tmp), "%s || %s", v->s, r.s);
        if (!xset(v, "Bool", CS_P_OR, "%s", tmp)) return false;
    }
    return true;
}

/* `c ? a : b` */
static bool xTern(SCx *cx, XV *v) {
    if (!xOr(cx, v)) return false;
    if (at("?")) {
        g_p++;
        int colon = findTop(g_p, g_lim, ":");
        if (colon < 0 || strcmp(v->t, "Bool")) return false;
        XV a, b;
        if (!xSub(cx, g_p, colon, &a)) return false;
        g_p = colon + 1;
        if (!xTern(cx, &b) || a.opt || b.opt) return false;
        if (isNum(a.t) && isNum(b.t) && strcmp(a.t, b.t)) {
            asReal(&a);
            asReal(&b);
        }
        if (strcmp(a.t, b.t) && !(a.s[0] == '[' && !a.t[0]) && !(b.s[0] == '[' && !b.t[0])) return false;
        char tmp[1300], t[64];
        snprintf(t, sizeof(t), "%s", a.t[0] ? a.t : b.t);
        snprintf(tmp, sizeof(tmp), "if %s { %s } else { %s }", v->s, a.s, b.s);
        return xset(v, t, CS_P_TERN, "%s", tmp);
    }
    return true;
}

static bool xE(SCx *cx, XV *v) { return xTern(cx, v); }

/* ---- Rust (a model tester's Rust series, round 1377) ----
 *
 * Rust reads as C# and Java do, in Rust's words: `use` lines and `#[derive]` go, `fn main() {` is `fn main() ->
 * Void {`, a `struct` is a `type`, `let mut x: f64` is `let x: Real`, `vec![...]` a list, `println!("{}: {:.2}",
 * a, x)` println's pieces, an iterator chain the loop it stands for, `*m.entry(k).or_insert(0.0) += x` a `get`,
 * `match s.parse::<f64>() { Ok(v) => v, _ => { ...; continue; } }` a `try_parse_real` and its test, and a
 * map's `iter().max_by(...)` a loop over its keys. */

static bool xStmts(SCx *cx, int from, int to, SBuf *o);
static bool xBody(SCx *cx, int k, int e, const char *binds, SBuf *o);
static bool xBlock(SCx *cx, int open, const char *binds, SBuf *o);
static bool xCond(SCx *cx, int from, int to, char *cond, size_t cn);
static bool xStmt(SCx *cx, int from, int to, SBuf *o);
static bool declOne(SCx *cx, int nmTok, int eq, int to, const char *declTy, bool optional, SBuf *o);
static int nextCode(SCx *cx, int l);
static const char *afterMods(const char *a, const char *b);
static bool rustTupRow(SCx *cx, const char *var, int op, int cp, char *decl, size_t dn, char *ty, size_t tn);

/* a function's last expression, `t` or `match s { ... }` before its `}`: its value */
static bool rustTail(SCx *cx, int to) {
    if (to != g_nt || cx->curFn < 0 || cx->curFn >= cx->nf) return false;
    SFn *F = &cx->f[cx->curFn];
    if (!F->ret[0]) return false;
    SLine *L = &cx->L[cx->line];
    int e = L->spanEnd > cx->line ? L->spanEnd : cx->line;
    if (nextCode(cx, e) == F->end) return true;
    /* the last value of a branch of an `if` chain that is the function's last statement, `Grade::A` on its line in
       `if avg >= 90.0 {` (a model tester's Rust series, round 1428) */
    int p = L->parent;
    for (int depth = 0; depth < 4; depth++) {
        if (p <= 0 || p == F->line || p > cx->n) return false;
        SLine *P = &cx->L[p];
        if (!(startsWord(P->a, P->b, "if") || startsWith(P->a, P->b, "}") || startsWord(P->a, P->b, "else"))) return false;
        int q = P->blockEnd;
        if (q <= e || nextCode(cx, e) != q) return false;
        while (q > 0 && q <= cx->n && startsWith(cx->L[q].a, cx->L[q].b, "}") && cx->L[q].b > cx->L[q].a &&
               cx->L[q].b[-1] == '{' && cx->L[q].blockEnd > q)
            q = cx->L[q].blockEnd;
        if (q <= 0 || q > cx->n || !spanIs(cx->L[q].a, cx->L[q].b, "}")) return false;
        int pp = P->parent;
        if (pp == F->line) return nextCode(cx, q) == F->end;
        e = q;
        p = pp;
    }
    return false;
}

/* whether the program is Rust: its own words on two lines, or on one in a draft that is otherwise Aether */
static bool aetherLooksLikeRust(const char *src) {
    if (!src) return false;
    int strong = 0, aeth = 0;
    for (const char *ls = src; *ls;) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *a = ls, *b = le;
        trim(&a, &b);
        ls = *le ? le + 1 : le;
        if (a >= b || startsWith(a, b, "//")) continue;
        if (startsWith(a, b, "fx {") || startsWord(a, b, "type") || startsWord(a, b, "ret") ||
            (startsWord(a, b, "loop") && hasWord(a, b, "in"))) {
            aeth++;
            continue;
        }
        /* other languages': Zig, Go, C#, Java, Kotlin, Swift, Scala, F#, C++, JavaScript, Python */
        if (hasText(a, b, "@import") || hasText(a, b, "std.debug") || hasText(a, b, ":=") || startsWord(a, b, "func") ||
            hasText(a, b, "Console.") || hasText(a, b, "System.out") || startsWord(a, b, "fun") || startsWord(a, b, "val") ||
            startsWord(a, b, "def") || hasText(a, b, "printfn") || startsWith(a, b, "#include") ||
            hasText(a, b, "console.log") || startsWord(a, b, "function") || startsWord(a, b, "import"))
            return false;
        static const char *const sm[] = { "println!(", "print!(", "format!(", "vec![", "let mut ", "use std::", "fn main() {",
                                          "String::new()", "String::from(", "Vec::new()", "HashMap::new()",
                                          "BTreeMap::new()", "HashSet::new()", ".to_string()", ".unwrap()", ".unwrap_or(",
                                          ".iter()", "&str", "Vec<", "HashMap<", "BTreeMap<", "#[derive", ".collect()",
                                          ".collect::<", ".to_lowercase()", ".is_empty()", ".entry(",
                                          ".or_insert(", "parse::<", "-> f64", "-> i32", "-> i64", "-> usize", "-> bool",
                                          ": f64", ": i32", ": i64", ": usize", ": u32", "&self", "impl ", NULL };
        /* not `String` (Aether's alias of `Text`) nor `.len()` (Aether's `len`): both are Aether as written */
        for (int i = 0; sm[i]; i++)
            if (hasText(a, b, sm[i])) {
                strong++;
                break;
            }
    }
    /* a draft that is Aether but for a Rust line or two is still Rust's */
    return strong >= 2 || (strong >= 1 && aeth >= 3);
}

/* a Rust format string at token i, its arguments a[0..na): println's pieces (pieces), or one text as a sum */
static bool rustFmt(SCx *cx, int i, XArg *a, int na, bool pieces, char *out, size_t n) {
    const char *s = g_t[i].a, *b = g_t[i].b;
    SBuf ob;
    binit(&ob, out, n);
    const char *lit = s;
    int parts = 0, next = 0;
    for (const char *c = s; c < b; c++) {
        if (*c == '\\' && c + 1 < b) {
            c++;
            continue;
        }
        if ((*c == '{' || *c == '}') && c + 1 < b && c[1] == *c) {
            c++;
            continue;
        }
        if (*c != '{') continue;
        const char *e = c + 1;
        while (e < b && *e != '}') e++;
        if (e >= b) return false;
        const char *colon = memchr(c + 1, ':', (size_t)(e - (c + 1)));
        const char *na0 = c + 1, *nb0 = colon ? colon : e;
        while (na0 < nb0 && isspace((unsigned char)*na0)) na0++;
        XV x;
        if (na0 == nb0) {
            if (next >= na) return false;
            x = a[next++].v;
        } else if (isdigit((unsigned char)*na0)) {
            int k = 0;
            for (const char *q = na0; q < nb0; q++) {
                if (!isdigit((unsigned char)*q)) return false;
                k = k * 10 + (*q - '0');
            }
            if (k >= na) return false;
            x = a[k].v;
        } else if (!xText(cx, na0, nb0, &x))
            /* `{name}`: the variable itself */
            return false;
        if (x.opt || x.pipe || x.clo || x.tup || x.rng || !x.t[0]) return false;
        if (colon) {
            const char *fs = colon + 1;
            /* `{:.2}` is `format_float(x, 2)`; a width, `{:<6}` or `{:>9.2}`, is `repeat(" ", 6 - length(x))` beside
               the text, a number's on its left (a model tester's round 1392); `{:?}` is not told */
            char align = 0;
            int width = 0, prec = -1;
            if (fs < e && (*fs == '<' || *fs == '>')) align = *fs++;
            /* `{:+.2}`: the sign of a number that is not below 0; `{:05}`: zeros on its left (round 1430) */
            bool plus = fs < e && *fs == '+', zero = false;
            if (plus) fs++;
            if (fs + 1 < e && *fs == '0' && isdigit((unsigned char)fs[1])) {
                zero = true;
                fs++;
            }
            while (fs < e && isdigit((unsigned char)*fs) && width < 200) width = width * 10 + (*fs++ - '0');
            if (fs < e && *fs == '.') {
                fs++;
                if (fs >= e || !isdigit((unsigned char)*fs)) return false;
                prec = 0;
                while (fs < e && isdigit((unsigned char)*fs) && prec < 20) prec = prec * 10 + (*fs++ - '0');
            }
            if (fs != e || (!width && prec < 0 && !plus) || (zero && (plus || align == '<'))) return false;
            bool text = !strcmp(x.t, "Text"), isInt = !strcmp(x.t, "Int");
            if ((plus || zero) && !isNum(x.t)) return false;
            char vx[1300];
            if (prec >= 0) {
                if (!isNum(x.t)) return false;
                asReal(&x);
                snprintf(vx, sizeof(vx), "format_float(%s, %d)", x.s, prec);
            } else if (text || isInt) {
                paren(&x, CS_P_ATOM);
                snprintf(vx, sizeof(vx), isInt ? "int_to_text(%s)" : "%s", x.s);
            } else
                return false;
            if (plus) {
                char sg[1300];
                XV xc = x;
                paren(&xc, CS_P_CMP + 1);
                if (snprintf(sg, sizeof(sg), "(if %s >= %s { \"+\" } else { \"\" }) + %s", xc.s, !strcmp(x.t, "Real") ? "0.0" : "0",
                             vx) >= (int)sizeof(sg))
                    return false;
                snprintf(vx, sizeof(vx), "%s", sg);
                if (!width) {
                    if (pieces) snprintf(sg, sizeof(sg), "%s", vx);
                    else snprintf(sg, sizeof(sg), "(%s)", vx);
                    snprintf(vx, sizeof(vx), "%s", sg);
                }
            }
            cx->forms |= CS_F_FMT;
            if (!width)
                xset(&x, "Text", CS_P_ATOM, "%s", vx);
            else {
                if (!align) align = text ? '<' : '>';
                /* in println's pieces an Int prints as it is */
                const char *shown = pieces && isInt && prec < 0 && !plus ? x.s : vx;
                const char *pad = zero ? "0" : " ";
                char tmp[2900], lv[1310];
                snprintf(lv, sizeof(lv), plus ? "(%s)" : "%s", vx);
                if (align == '<')
                    snprintf(tmp, sizeof(tmp), pieces ? "%s, repeat(\"%s\", %d - length(%s))" : "%s + repeat(\"%s\", %d - length(%s))",
                             shown, pad, width, lv);
                else
                    snprintf(tmp, sizeof(tmp), pieces ? "repeat(\"%s\", %d - length(%s)), %s" : "repeat(\"%s\", %d - length(%s)) + %s",
                             pad, width, lv, shown);
                if (strlen(tmp) >= sizeof(x.s)) return false;
                xset(&x, "Text", pieces ? CS_P_ATOM : CS_P_ADD, "%s", tmp);
            }
        } else if (!strcmp(x.t, "Real"))
            /* Rust's `{}` of a float, `2` for 2.0, is not Aether's */
            return false;
        else if (strcmp(x.t, "Int") && strcmp(x.t, "Text") && strcmp(x.t, "Bool"))
            return false;
        if (c > lit) {
            bputf(&ob, "%s\"", parts++ ? (pieces ? ", " : " + ") : "");
            litPut(&ob, lit, c, false, true);
            bput(&ob, "\"");
        }
        if (!pieces && !asText(&x)) return false;
        if (x.pr == CS_P_TERN) paren(&x, CS_P_ATOM);
        if (!pieces) paren(&x, CS_P_ADD + 1);
        bputf(&ob, "%s%s", parts++ ? (pieces ? ", " : " + ") : "", x.s);
        lit = e + 1;
        c = e;
    }
    if (b > lit || !parts) {
        bputf(&ob, "%s\"", parts++ ? (pieces ? ", " : " + ") : "");
        litPut(&ob, lit, b, false, true);
        bput(&ob, "\"");
    }
    return ob.ok;
}

/* `(fmt, args...)` at open, a macro's: the pieces or the text */
static bool rustFmtCall(SCx *cx, int open, int close, bool pieces, char *out, size_t n) {
    if (g_t[open + 1].k != CS_K_STR || g_t[open + 1].chr || !(open + 2 == close || tIs(open + 2, ","))) return false;
    XArg *a = (XArg *)calloc(16, sizeof(XArg));
    if (!a) return false;
    int na = 0, i = open + 3;
    bool good = true;
    while (good && i < close) {
        int e = findTop(i, close, ",");
        if (e < 0) e = close;
        if (e == i) break; /* a trailing comma */
        if (na >= 16 || !xSub(cx, i, e, &a[na].v)) good = false;
        else if (a[na].v.pipe && !settle(cx, &a[na].v, "items")) good = false;
        na++;
        i = e + 1;
    }
    good = good && rustFmt(cx, open + 1, a, na, pieces, out, n);
    free(a);
    return good;
}

/* `vec![a, b]` and `format!(...)` at i */
static bool rustMacro(SCx *cx, int i, XV *v) {
    int open = i + 2, c = closeOf(open);
    if (c < 0 || c > g_lim) return false;
    if (tIs(i, "vec")) {
        char s[1300], et[64] = "";
        SBuf b;
        binit(&b, s, sizeof(s));
        int n = 0;
        if (findTop(open + 1, c, ";") > 0) return false; /* `vec![0; n]` */
        for (int q = open + 1; q < c;) {
            int e = findTop(q, c, ",");
            if (e < 0) e = c;
            if (e == q) break;
            XV x;
            if (!xSub(cx, q, e, &x) || x.opt || x.pipe || x.clo || !x.t[0]) return false;
            if (!et[0]) snprintf(et, sizeof(et), "%s", x.t);
            else if (!strcmp(et, "Real")) asReal(&x);
            else if (!strcmp(et, "Int") && !strcmp(x.t, "Real")) return false;
            if (strcmp(x.t, et)) return false;
            bputf(&b, "%s%s", n++ ? ", " : "", x.s);
            q = e + 1;
        }
        if (!b.ok) return false;
        g_p = c + 1;
        cx->forms |= CS_F_LIST;
        if (!n) return xset(v, "", CS_P_ATOM, "[]");
        char lt[80];
        snprintf(lt, sizeof(lt), "%s[]", et);
        return xset(v, lt, CS_P_ATOM, "[%s]", s);
    }
    if (tIs(i, "format") && tIs(open, "(")) {
        char s[1300];
        if (!rustFmtCall(cx, open, c, false, s, sizeof(s))) return false;
        g_p = c + 1;
        cx->forms |= CS_F_FMT;
        return xset(v, "Text", strchr(s, '+') ? CS_P_ADD : CS_P_ATOM, "%s", s);
    }
    return false;
}

/* `String::new()`, `String::from(s)`, `Vec::new()`, `HashMap::new()`, `BTreeMap::new()` at i */
static SFn *rustMethodOf(SCx *cx, const char *ty, const char *m) {
    for (int i = 0; i < cx->nf; i++)
        if (!strcmp(cx->f[i].owner, ty) && !strcmp(cx->f[i].meth, m)) return &cx->f[i];
    return NULL;
}

static void rustMethodName(const char *owner, const char *m, char *o, size_t n);

/* T's method m: an `impl`'s, or the function a draft already made of it (`newItem`, `itemTotal(item: Item)`) */
static SFn *rustMethodFind(SCx *cx, const char *ty, const char *m, bool self) {
    SFn *F = rustMethodOf(cx, ty, m);
    if (F) return F->self == self ? F : NULL;
    char an[48];
    rustMethodName(ty, m, an, sizeof(an));
    F = findFn(cx, an);
    if (!F || F->owner[0]) return NULL;
    if (self && !(F->np >= 1 && !strcmp(F->pt[0], ty))) return NULL;
    return F;
}

/* a call of a function F: its arguments a[0..na) after the first `skip` of its parameters */
static bool rustCallOf(SFn *F, const char *first, XArg *a, int na, XV *v) {
    int skip = first ? 1 : 0;
    if (na != F->np - skip) return false;
    char s[1300];
    SBuf b;
    binit(&b, s, sizeof(s));
    bputf(&b, "%s(", F->name);
    if (first) bput(&b, first);
    for (int k = 0; k < na; k++) {
        XV x = a[k].v;
        if (x.opt || x.pipe || x.clo || x.nil || a[k].out) return false;
        if (!strcmp(F->pt[k + skip], "Real")) asReal(&x);
        if (strcmp(x.t, F->pt[k + skip])) return false;
        bputf(&b, "%s%s", k + skip ? ", " : "", x.s);
    }
    bput(&b, ")");
    if (!b.ok) return false;
    return xset(v, F->ret, CS_P_ATOM, "%s", s);
}

static bool rustPath(SCx *cx, int i, XV *v) {
    if (g_t[i + 2].k != CS_K_ID) return false;
    if (tIs(i, "std") && tIs(i + 2, "cmp") && tIs(i + 3, "::") && (tIs(i + 4, "max") || tIs(i + 4, "min")))
        return rustPath(cx, i + 2, v);
    int k = i + 3;
    bool call = tIs(k, "(");
    int c = call ? closeOf(k) : -1;
    if (call && (c < 0 || c > g_lim)) return false;
    bool empty = call && c == k + 1;
    char tn[48], mn[32];
    tokText(i, tn, sizeof(tn));
    if (!strcmp(tn, "Self")) snprintf(tn, sizeof(tn), "%s", cx->selfTy);
    tokText(i + 2, mn, sizeof(mn));
    SEnum *E = tn[0] ? findEnum(cx, tn) : NULL;
    if (E && !call) {
        /* `Grade::A` is its text, `"A"` (round 1428) */
        for (int c = 0; c < E->nc; c++)
            if (!strcmp(E->cn[c], mn)) {
                g_p = i + 3;
                cx->forms |= CS_F_TYPE;
                return xset(v, "Text", CS_P_ATOM, "%s", E->cr[c]);
            }
        return false;
    }
    if (call && tn[0] && (findTy(cx, tn) || E)) {
        /* `Item::new(a, b)` is `newItem(a, b)` */
        SFn *F = rustMethodFind(cx, tn, mn, false);
        if (!F) return false;
        XArg *a = (XArg *)calloc(8, sizeof(XArg));
        if (!a) return false;
        int na = xArgs(cx, k, a, 8);
        bool ok = na >= 0 && rustCallOf(F, NULL, a, na, v);
        free(a);
        if (ok) cx->forms |= CS_F_PROP;
        return ok;
    }
    if (tIs(i, "String") && tIs(i + 2, "new") && empty) {
        g_p = c + 1;
        return xset(v, "Text", CS_P_ATOM, "\"\"");
    }
    if (tIs(i, "String") && tIs(i + 2, "from") && call) {
        XV x;
        if (!xSub(cx, k + 1, c, &x) || strcmp(x.t, "Text") || x.opt || x.pipe) return false;
        g_p = c + 1;
        *v = x;
        return true;
    }
    if (call && (tIs(i + 2, "max") || tIs(i + 2, "min")) &&
        (tIs(i, "f64") || tIs(i, "i64") || tIs(i, "i32") || tIs(i, "usize") || tIs(i, "cmp"))) {
        /* `f64::max(a, b)`, `cmp::max(a, b)`: `max_of([a, b])` (a model tester's JavaScript series, walked ahead of round
           1446) */
        XArg *a = (XArg *)calloc(8, sizeof(XArg));
        if (!a) return false;
        int na = xArgs(cx, k, a, 8);
        bool ok = na == 2 && isNum(a[0].v.t) && isNum(a[1].v.t) && !a[0].v.opt && !a[1].v.opt && !a[0].v.pipe &&
                  !a[1].v.pipe;
        if (ok) {
            if (strcmp(a[0].v.t, a[1].v.t) || tIs(i, "f64")) {
                asReal(&a[0].v);
                asReal(&a[1].v);
            }
            g_p = c + 1;
            ok = xset(v, a[0].v.t, CS_P_ATOM, "%s_of([%s, %s])", mn, a[0].v.s, a[1].v.s);
        }
        free(a);
        return ok;
    }
    if ((tIs(i, "Vec") || tIs(i, "VecDeque")) && ((tIs(i + 2, "new") && empty) || (tIs(i + 2, "with_capacity") && call))) {
        g_p = c + 1;
        cx->forms |= CS_F_LIST;
        return xset(v, "", CS_P_ATOM, "[]");
    }
    if ((tIs(i, "HashMap") || tIs(i, "BTreeMap") || tIs(i, "HashSet") || tIs(i, "BTreeSet")) && tIs(i + 2, "new") && empty) {
        g_p = c + 1;
        cx->forms |= CS_F_MAP;
        xset(v, "", CS_P_ATOM, "{}");
        v->tree = *g_t[i].a == 'B';
        return true;
    }
    return false;
}

/* `Transfer { from, to, amount: x }` at i: `new Transfer { from: from, to: to, amount: x }` */
static bool rustStructLit(SCx *cx, int i, XV *v) {
    char nm[48];
    tokText(i, nm, sizeof(nm));
    if (!strcmp(nm, "Self")) snprintf(nm, sizeof(nm), "%s", cx->selfTy);
    STy *T = findTy(cx, nm);
    int ob = i + 1, cb = closeOf(ob);
    if (!T || cb < 0 || cb > g_lim) return false;
    char s[1300];
    SBuf b;
    binit(&b, s, sizeof(s));
    bputf(&b, "new %s {", nm);
    int n = 0;
    for (int q = ob + 1; q < cb;) {
        int e = findTop(q, cb, ",");
        if (e < 0) e = cb;
        if (e == q) break;
        if (g_t[q].k != CS_K_ID) return false;
        char fn[48];
        tokText(q, fn, sizeof(fn));
        const char *ft = fieldTy(T, fn);
        if (!ft) return false;
        XV x;
        if (e == q + 1) {
            /* the shorthand: the variable of that name */
            if (!xSub(cx, q, e, &x)) return false;
        } else if (!tIs(q + 1, ":") || !xSub(cx, q + 2, e, &x))
            return false;
        if (x.opt || x.pipe || x.clo) return false;
        if (!strcmp(ft, "Real")) asReal(&x);
        if (strcmp(x.t, ft)) return false;
        bputf(&b, "%s %s: %s", n++ ? "," : "", fn, x.s);
        q = e + 1;
    }
    bput(&b, " }");
    if (!b.ok) return false;
    g_p = cb + 1;
    cx->forms |= CS_F_TYPE;
    return xset(v, nm, CS_P_ATOM, "%s", s);
}

/* `if c { a } else { b }` as a value, at i */
static bool rustIfExpr(SCx *cx, int i, XV *v) {
    int ob = findTop(i + 1, g_lim, "{");
    if (ob <= i + 1) return false;
    int cb = closeOf(ob);
    if (cb < 0 || cb + 2 >= g_lim || !tIs(cb + 1, "else")) return false;
    XV c, x, y;
    int sl = g_lim;
    if (!xSub(cx, i + 1, ob, &c) || strcmp(c.t, "Bool") || c.opt || c.pipe) return false;
    if (findTop(ob + 1, cb, ";") >= 0 || !xSub(cx, ob + 1, cb, &x)) return false;
    int end;
    if (tIs(cb + 2, "if")) {
        int sp = g_p;
        g_p = cb + 2;
        bool ok = rustIfExpr(cx, cb + 2, &y);
        end = g_p;
        g_p = sp;
        if (!ok) return false;
    } else {
        int ob2 = cb + 2, cb2 = tIs(ob2, "{") ? closeOf(ob2) : -1;
        if (cb2 < 0 || cb2 > sl || findTop(ob2 + 1, cb2, ";") >= 0 || !xSub(cx, ob2 + 1, cb2, &y)) return false;
        end = cb2 + 1;
    }
    if (x.opt || y.opt || x.pipe || y.pipe || x.clo || y.clo) return false;
    if (isNum(x.t) && isNum(y.t) && strcmp(x.t, y.t)) {
        asReal(&x);
        asReal(&y);
    }
    if (strcmp(x.t, y.t) || !x.t[0]) return false;
    g_p = end;
    char t[64];
    snprintf(t, sizeof(t), "%s", x.t);
    return xset(v, t, CS_P_TERN, "if %s { %s } else { %s }", c.s, x.s, y.s);
}

/* the atoms Rust has and C# has not; handled says the token was Rust's */
static bool rustAtom(SCx *cx, int i, XV *v, bool *handled) {
    *handled = true;
    if (g_t[i].k == CS_K_ID && tIs(i + 1, "!") && (tIs(i + 2, "(") || tIs(i + 2, "["))) return rustMacro(cx, i, v);
    if (g_t[i].k == CS_K_ID && tIs(i + 1, "::")) return rustPath(cx, i, v);
    if (tIs(i, "if")) return rustIfExpr(cx, i, v);
    if (g_t[i].k == CS_K_ID && tIs(i + 1, "{")) {
        char nm[48];
        tokText(i, nm, sizeof(nm));
        if (findTy(cx, nm) || (!strcmp(nm, "Self") && cx->selfTy[0])) return rustStructLit(cx, i, v);
    }
    if (tIs(i, "None")) {
        g_p = i + 1;
        xset(v, "", CS_P_ATOM, "nil");
        v->nil = true;
        return true;
    }
    if (tIs(i, "Some") && tIs(i + 1, "(")) {
        /* `best = Some(x);`: the value, and the optional's `Bool` set (only the whole value is told) */
        int c = closeOf(i + 1);
        if (c < 0 || i != g_subFrom || c + 1 != g_lim) return false;
        XV x;
        if (!xSub(cx, i + 2, c, &x) || x.opt || x.pipe || x.clo || x.nil) return false;
        g_p = c + 1;
        *v = x;
        return true;
    }
    if (tIs(i, "self") && !findVs(cx, "self")) return false;
    *handled = false;
    return false;
}

/* a closure, `|x| e`, `|a, b| e`, `|&x| e`, `|| e`, `move |x| { e }` from s to e */
static bool rustLambda(int s, int e, XV *v) {
    if (tIs(s, "move")) s++;
    xset(v, "", CS_P_ATOM, "lambda");
    v->clo = true;
    v->ncp = 0;
    int from;
    if (tIs(s, "||")) from = s + 1;
    else if (tIs(s, "|")) {
        int bar = -1;
        for (int q = s + 1, d = 0; q < e; q++) {
            if (isOpen(q)) d++;
            else if (isClose(q)) d--;
            else if (d == 0 && tIs(q, "|")) {
                bar = q;
                break;
            }
        }
        if (bar < 0) return false;
        for (int k = s + 1; k < bar;) {
            int pe = findTop(k, bar, ",");
            if (pe < 0) pe = bar;
            int p = k;
            while (p < pe && (tIs(p, "&") || tIs(p, "mut"))) p++;
            if (p < pe && tIs(p, "(") && closeOf(p) == pe - 1 && !v->ncp && pe == bar) {
                /* `|(n, _)|`, `|&(n, r)|`: a tuple's parts by name */
                for (int q = p + 1; q < pe - 1;) {
                    int qe = findTop(q, pe - 1, ",");
                    if (qe < 0) qe = pe - 1;
                    if (qe != q + 1 || g_t[q].k != CS_K_ID || v->ntp >= 4) return false;
                    tokText(q, v->tp[v->ntp], sizeof(v->tp[0]));
                    v->ntp++;
                    q = qe + 1;
                }
                if (v->ntp < 2) return false;
                snprintf(v->cp[0], sizeof(v->cp[0]), "_tuple");
                v->ncp = 1;
                k = pe + 1;
                continue;
            }
            if (p >= pe || g_t[p].k != CS_K_ID || v->ncp >= 2) return false;
            /* `x: &T` names its type: the item's own is the same */
            if (!(p + 1 == pe || tIs(p + 1, ":"))) return false;
            tokText(p, v->cp[v->ncp], sizeof(v->cp[0]));
            v->ncp++;
            k = pe + 1;
        }
        from = bar + 1;
    } else
        return false;
    int to = e;
    if (tIs(from, "{") && closeOf(from) == e - 1) {
        from++;
        to = e - 1;
        if (findTop(from, to, ";") >= 0) return false;
    }
    if (from >= to) return false;
    v->cloFrom = from;
    v->cloTo = to;
    return true;
}

/* the type a parse gives: the turbofish's, else the declaration's */
static const char *parseTy(SCx *cx) {
    static PSCAL_THREAD_LOCAL char t[64];
    t[0] = '\0';
    if (g_turbo[0] && !swType(cx, g_turbo, g_turbo + strlen(g_turbo), t, sizeof(t))) t[0] = '\0';
    if (!t[0] && isNum(cx->declTy)) snprintf(t, sizeof(t), "%s", cx->declTy);
    return isNum(t) ? t : NULL;
}

/* the test of an optional, negated */
static void notOf(const char *has, char *o, size_t n) {
    if (wordOnly(has)) snprintf(o, n, "!%s", has);
    else snprintf(o, n, "!(%s)", has);
}

/* Rust's methods: 1 told into v, -1 not told, 0 the C# reading goes on with mo */
static int rustMember(SCx *cx, XV *r, const char *m, XArg *a, int na, bool call, XV *v, char *mo, size_t mn, bool *callo) {
    snprintf(mo, mn, "%s", m);
    *callo = call;
    const char *t = r->t;
    bool opt = r->opt;
    bool text = !strcmp(t, "Text") && !r->pipe && !opt;
    bool list = (isList(t) && !opt) || r->pipe;
    bool map = isMap(t) && !r->pipe && !opt;
    for (int i = 0; i < na; i++)
        if (a[i].out) return -1;
    if (r->rng && call && na == 1 && !strcmp(m, "contains")) {
        /* `(100..=599).contains(&s)` is `s >= 100 && s <= 599` */
        XV x = a[0].v;
        if (strcmp(x.t, "Int") || x.opt || x.pipe) return -1;
        paren(&x, CS_P_CMP + 1);
        if (r->hiIn[0]) return xset(v, "Bool", CS_P_AND, "%s >= %s && %s <= %s", x.s, r->lo, x.s, r->hiIn) ? 1 : -1;
        return xset(v, "Bool", CS_P_AND, "%s >= %s && %s < %s", x.s, r->lo, x.s, r->hi) ? 1 : -1;
    }
    if (call && !na &&
        (!strcmp(m, "clone") || !strcmp(m, "to_owned") || !strcmp(m, "as_str") || !strcmp(m, "into") || !strcmp(m, "copied") ||
         !strcmp(m, "cloned") || !strcmp(m, "as_ref") || !strcmp(m, "by_ref"))) {
        /* a copy or a reference is the value in Aether */
        if (map && strcmp(m, "clone")) return -1;
        *v = *r;
        return 1;
    }
    if (call && na == 1 && (!strcmp(m, "max") || !strcmp(m, "min")) && isNum(t) && !opt && !r->pipe && isNum(a[0].v.t) &&
        !a[0].v.opt && !a[0].v.pipe) {
        /* `x.max(0.0)`: `max_of([x, 0.0])` (a model tester's JavaScript series, walked ahead of round 1446) */
        XV x = *r, y = a[0].v;
        if (strcmp(x.t, y.t)) {
            asReal(&x);
            asReal(&y);
        }
        return xset(v, x.t, CS_P_ATOM, "%s_of([%s, %s])", m, x.s, y.s) ? 1 : -1;
    }
    if (call && !na && !strcmp(m, "to_string")) {
        if (opt || r->pipe || !strcmp(t, "Real")) return -1;
        *v = *r;
        return asText(v) ? 1 : -1;
    }
    if (opt) {
        if ((call && !na && !strcmp(m, "unwrap")) || (call && na == 1 && !strcmp(m, "expect"))) {
            if (r->mget) return xset(v, t, CS_P_ATOM, "%s[%s]", r->gm, r->gk) ? 1 : -1;
            if (r->pk) return xset(v, t, CS_P_ATOM, "%s(%s)", !strcmp(t, "Int") ? "parse_int" : "parse_float", r->gk) ? 1 : -1;
            *v = *r;
            unwrap(v);
            return 1;
        }
        if ((call && na == 1 && !strcmp(m, "unwrap_or")) || (call && !na && !strcmp(m, "unwrap_or_default"))) {
            XV d;
            char zero[64];
            if (na) {
                d = a[0].v;
                if (d.opt || d.pipe || d.clo) return -1;
            } else {
                zeroOf(t, zero, sizeof(zero));
                xset(&d, t, CS_P_ATOM, "%s", zero);
            }
            if (!strcmp(t, "Real")) asReal(&d);
            if (strcmp(d.t, t)) return -1;
            cx->forms |= CS_F_OPT;
            if (r->mget) {
                cx->forms |= CS_F_MAP;
                return xset(v, t, CS_P_ATOM, "get(%s, %s, %s)", r->gm, r->gk, d.s) ? 1 : -1;
            }
            if (r->pk) {
                /* `s.parse::<f64>().unwrap_or(0.0)`: the parse before the line */
                char base[48], vn[48], okn[48], hb[64];
                snprintf(base, sizeof(base), "%s", cx->declName[0] ? cx->declName : "parsed");
                snprintf(hb, sizeof(hb), "%sValue", base);
                freshName(cx, hb, vn, sizeof(vn));
                snprintf(hb, sizeof(hb), "%sOk", base);
                freshName(cx, hb, okn, sizeof(okn));
                if (!preAdd(cx, "let (%s, %s) = try_parse_%s(%s);", vn, okn, !strcmp(t, "Int") ? "int" : "real", r->gk))
                    return -1;
                addVs(cx, vn, t, scopeEnd(cx, cx->line));
                addVs(cx, okn, "Bool", scopeEnd(cx, cx->line));
                cx->forms |= CS_F_TRY;
                return xset(v, t, CS_P_TERN, "if %s { %s } else { %s }", okn, vn, d.s) ? 1 : -1;
            }
            return xset(v, t, CS_P_TERN, "if %s { %s } else { %s }", r->has, r->s, d.s) ? 1 : -1;
        }
        if (call && !na && (!strcmp(m, "is_some") || !strcmp(m, "is_ok") || !strcmp(m, "is_none") || !strcmp(m, "is_err"))) {
            if (r->pk) return -1;
            char h[320];
            if (m[3] == 's' || m[3] == 'o') snprintf(h, sizeof(h), "%s", r->has);
            else notOf(r->has, h, sizeof(h));
            return xset(v, "Bool", wordOnly(h) || h[0] == '!' ? CS_P_UN : CS_P_CMP, "%s", h) ? 1 : -1;
        }
        return -1;
    }
    if (text) {
        cx->forms |= CS_F_METHOD;
        for (int e = 0; call && e < cx->nen; e++) {
            /* `g.letter()` of an enum's value: the enum's method, `gradeLetter(g)` (round 1428) */
            SFn *F = rustMethodFind(cx, cx->en[e].name, m, true);
            if (F) {
                paren(r, CS_P_ATOM);
                cx->forms |= CS_F_PROP;
                return rustCallOf(F, r->s, a, na, v) ? 1 : -1;
            }
        }
        if (call && !na && !strcmp(m, "len")) return xset(v, "Int", CS_P_ATOM, "length(%s)", r->s) ? 1 : -1;
        if (call && !na && !strcmp(m, "is_empty")) {
            paren(r, CS_P_CMP + 1);
            return xset(v, "Bool", CS_P_CMP, "%s == \"\"", r->s) ? 1 : -1;
        }
        if (call && !na && (!strcmp(m, "to_lowercase") || !strcmp(m, "to_ascii_lowercase")))
            return xset(v, "Text", CS_P_ATOM, "lower(%s)", r->s) ? 1 : -1;
        if (call && !na && (!strcmp(m, "to_uppercase") || !strcmp(m, "to_ascii_uppercase")))
            return xset(v, "Text", CS_P_ATOM, "upper(%s)", r->s) ? 1 : -1;
        if (call && !na && !strcmp(m, "trim")) return xset(v, "Text", CS_P_ATOM, "trim(%s)", r->s) ? 1 : -1;
        if (call && !na && !strcmp(m, "split_whitespace")) {
            /* the words between runs of blanks: `split(s, " ")` without the empty pieces (a model tester's Go series,
               walked ahead of round 1432) */
            if (!xset(v, "Text[]", CS_P_ATOM, "split(%s, \" \")", r->s) || !toPipe(cx, v, NULL)) return -1;
            char st[200];
            snprintf(st, sizeof(st), "if %s != \"\" { @@ }", v->ev);
            return pipeWrap(v, st) ? 1 : -1;
        }
        if (call && na == 1 && !strcmp(a[0].v.t, "Text") && !a[0].v.opt && !a[0].v.pipe) {
            if (!strcmp(m, "contains")) return xset(v, "Bool", CS_P_ATOM, "contains(%s, %s)", r->s, a[0].v.s) ? 1 : -1;
            if (!strcmp(m, "starts_with")) return xset(v, "Bool", CS_P_ATOM, "starts_with(%s, %s)", r->s, a[0].v.s) ? 1 : -1;
            if (!strcmp(m, "ends_with")) return xset(v, "Bool", CS_P_ATOM, "ends_with(%s, %s)", r->s, a[0].v.s) ? 1 : -1;
            if (!strcmp(m, "split")) return xset(v, "Text[]", CS_P_ATOM, "split(%s, %s)", r->s, a[0].v.s) ? 1 : -1;
        }
        if (call && na == 2 && !strcmp(m, "replace") && !strcmp(a[0].v.t, "Text") && !strcmp(a[1].v.t, "Text"))
            return xset(v, "Text", CS_P_ATOM, "replace(%s, %s, %s)", r->s, a[0].v.s, a[1].v.s) ? 1 : -1;
        if (call && !na && !strcmp(m, "parse")) {
            /* a `Result`: `unwrap()` is `parse_float(s)`, `unwrap_or(d)` a `try_parse_real` before the line; the
             * value itself is nothing Aether has */
            const char *pt = parseTy(cx);
            if (!pt || strlen(r->s) >= sizeof(v->gk)) return -1;
            char src[300];
            snprintf(src, sizeof(src), "%s", r->s);
            xset(v, pt, CS_P_ATOM, "@parse");
            v->opt = v->pk = true;
            snprintf(v->gk, sizeof(v->gk), "%s", src);
            snprintf(v->has, sizeof(v->has), "true");
            cx->forms |= CS_F_CONV;
            return 1;
        }
        return -1;
    }
    if (list) {
        if (call && !na && (!strcmp(m, "iter") || !strcmp(m, "into_iter"))) {
            *v = *r;
            cx->forms |= CS_F_LINQ;
            return 1;
        }
        if (call && !na && !strcmp(m, "collect")) {
            if (g_turbo[0] && !startsWith(g_turbo, g_turbo + strlen(g_turbo), "Vec")) return -1;
            *v = *r;
            return 1;
        }
        if (call && !na && (!strcmp(m, "len") || !strcmp(m, "is_empty")) && !r->pipe) {
            if (m[0] == 'l') return xset(v, "Int", CS_P_ATOM, "length(%s)", r->s) ? 1 : -1;
            return xset(v, "Bool", CS_P_CMP, "length(%s) == 0", r->s) ? 1 : -1;
        }
        XV l = *r;
        l.srt = false;
        char hint[48], et[64];
        snprintf(hint, sizeof(hint), "%s", cx->declName[0] ? cx->declName : "items");
        if (cx->declName[0]) snprintf(hint, sizeof(hint), "%sList", cx->declName);
        if (call && !na && (!strcmp(m, "max") || !strcmp(m, "min") || !strcmp(m, "first") || !strcmp(m, "last") ||
                            !strcmp(m, "rev"))) {
            if (l.pipe && !settle(cx, &l, hint)) return -1;
            if (!isList(l.t)) return -1;
            elemOf(l.t, et, sizeof(et));
            cx->forms |= CS_F_LINQ;
            if (!strcmp(m, "rev")) return xset(v, l.t, CS_P_ATOM, "reversed(%s)", l.s) ? 1 : -1;
            if (m[1] == 'a' || m[1] == 'i') {
                if (!isNum(et) && strcmp(et, "Text")) return -1;
                if (!xset(v, et, CS_P_ATOM, "%s_of(%s)", m[1] == 'a' ? "max" : "min", l.s)) return -1;
            } else if (m[0] == 'f') {
                paren(&l, CS_P_ATOM);
                if (!xset(v, et, CS_P_ATOM, "%s[0]", l.s)) return -1;
            } else {
                paren(&l, CS_P_ATOM);
                if (!xset(v, et, CS_P_ATOM, "%s[length(%s) - 1]", l.s, l.s)) return -1;
            }
            v->opt = true;
            snprintf(v->has, sizeof(v->has), "length(%s) > 0", l.s);
            return 1;
        }
        if (call && na == 1 && !strcmp(m, "join") && !a[0].v.opt && !strcmp(a[0].v.t, "Text")) {
            if (l.pipe && !settle(cx, &l, hint)) return -1;
            if (strcmp(l.t, "Text[]")) return -1;
            cx->forms |= CS_F_METHOD;
            return xset(v, "Text", CS_P_ATOM, "join(%s, %s)", l.s, a[0].v.s) ? 1 : -1;
        }
        if (call && !na && !strcmp(m, "sorted")) {
            /* itertools' `xs.iter().sorted()`: a sorted copy (a model tester's TypeScript series, walked ahead of round
               1438) */
            if (l.pipe && !settle(cx, &l, hint)) return -1;
            if (!isList(l.t)) return -1;
            elemOf(l.t, et, sizeof(et));
            if (!isNum(et) && strcmp(et, "Text")) return -1;
            cx->forms |= CS_F_LINQ | CS_F_SORT;
            return xset(v, l.t, CS_P_ATOM, "sorted(%s)", l.s) ? 1 : -1;
        }
        if (call && na == 1 && !strcmp(m, "chain")) {
            XV o2 = a[0].v;
            if (l.pipe && !settle(cx, &l, hint)) return -1;
            if (o2.pipe && !settle(cx, &o2, hint)) return -1;
            if (!isList(l.t) || strcmp(l.t, o2.t)) return -1;
            paren(&l, CS_P_ADD);
            paren(&o2, CS_P_ADD + 1);
            return xset(v, l.t, CS_P_ADD, "%s + %s", l.s, o2.s) ? 1 : -1;
        }
        if (call && na == 1 && !strcmp(m, "contains") && !r->pipe) {
            snprintf(mo, mn, "Contains");
            return 0;
        }
        if (call && na == 1 && a[0].v.clo &&
            (!strcmp(m, "max_by") || !strcmp(m, "min_by") || !strcmp(m, "max_by_key") || !strcmp(m, "min_by_key"))) {
            if (l.pipe && !settle(cx, &l, hint)) return -1;
            if (!isList(l.t)) return -1;
            XV f = a[0].v;
            return rustBestBy(cx, &l, m, &f, v) ? 1 : -1;
        }
        static const struct {
            const char *rm, *c;
            int na;
        } lr[] = { { "filter", "Where", 1 }, { "map", "Select", 1 }, { "count", "Count", 0 }, { "sum", "Sum", 0 },
                   { "any", "Any", 1 },      { "all", "All", 1 },     { NULL, NULL, 0 } };
        for (int i = 0; lr[i].rm; i++)
            if (!strcmp(m, lr[i].rm) && call && na == lr[i].na) {
                if (lr[i].na && !a[0].v.clo) return -1;
                snprintf(mo, mn, "%s", lr[i].c);
                cx->forms |= CS_F_LINQ;
                return 0;
            }
        return -1;
    }
    if (map) {
        char vt[64];
        valOf(t, vt, sizeof(vt));
        cx->forms |= CS_F_MAP;
        if (call && !na && !strcmp(m, "keys")) {
            if (r->tree) cx->forms |= CS_F_ORDER;
            /* a `BTreeMap`'s keys come sorted; a `HashMap`'s in no order in particular; TypeScript's in the order they came */
            return xset(v, "Text[]", CS_P_ATOM, r->ins ? "keys(%s)" : "sorted(keys(%s))", r->s) ? 1 : -1;
        }
        if (call && !na && (!strcmp(m, "iter") || !strcmp(m, "into_iter"))) {
            /* `for (k, v) in m.iter()` */
            *v = *r;
            return 1;
        }
        if (call && na == 1 && a[0].v.clo && a[0].v.ntp == 2 &&
            (!strcmp(m, "filter") || !strcmp(m, "map") || !strcmp(m, "any") || !strcmp(m, "all") || !strcmp(m, "count"))) {
            /* `m.iter().filter(|(_, v)| ...)`: the map's entries by key, `Key` and `Value` (round 1428) */
            XV l;
            if (!mapEntries(cx, r, &l, true)) return -1;
            *r = l; /* the caller goes on with the entries */
            return rustMember(cx, r, m, a, na, call, v, mo, mn, callo);
        }
        if (call && !na && !strcmp(m, "values") && !r->tree) {
            char lt[64];
            snprintf(lt, sizeof(lt), "%s[]", vt);
            return xset(v, lt, CS_P_ATOM, "values(%s)", r->s) ? 1 : -1;
        }
        if (call && !na && !strcmp(m, "len")) return xset(v, "Int", CS_P_ATOM, "length(keys(%s))", r->s) ? 1 : -1;
        if (call && !na && !strcmp(m, "is_empty")) return xset(v, "Bool", CS_P_CMP, "length(keys(%s)) == 0", r->s) ? 1 : -1;
        if (call && na == 1 && !strcmp(a[0].v.t, "Text") && !a[0].v.opt && !a[0].v.pipe) {
            if (!strcmp(m, "contains_key") || (!strcmp(m, "contains") && !strcmp(vt, "Bool")))
                return xset(v, "Bool", CS_P_ATOM, "has(%s, %s)", r->s, a[0].v.s) ? 1 : -1;
            if (!strcmp(m, "get")) {
                /* an `Option`: `.copied().unwrap_or(d)` is `get(m, k, d)` */
                char ms[300], ks[300];
                paren(r, CS_P_ATOM);
                if (strlen(r->s) >= sizeof(v->gm) || strlen(a[0].v.s) >= sizeof(v->gk)) return -1;
                snprintf(ms, sizeof(ms), "%s", r->s);
                snprintf(ks, sizeof(ks), "%s", a[0].v.s);
                if (!xset(v, vt, CS_P_ATOM, "%s[%s]", ms, ks)) return -1;
                v->opt = v->mget = true;
                snprintf(v->has, sizeof(v->has), "has(%s, %s)", ms, ks);
                snprintf(v->gm, sizeof(v->gm), "%s", ms);
                snprintf(v->gk, sizeof(v->gk), "%s", ks);
                return 1;
            }
        }
        return -1;
    }
    if (findTy(cx, t) && !r->pipe) {
        if (!call) return 0;
        /* `o.total()` is `itemTotal(o)` */
        SFn *F = rustMethodFind(cx, t, m, true);
        if (!F) return -1;
        paren(r, CS_P_ATOM);
        cx->forms |= CS_F_PROP;
        return rustCallOf(F, r->s, a, na, v) ? 1 : -1;
    }
    return -1;
}

/* ---- Rust's statements ---- */

/* the end of the Rust statement at k: an `if`, `for`, `while`, `loop` or `match` is its blocks; -2 for the rest */
static int rustStmtEnd(int k, int to) {
    if (tIs(k, "if") || tIs(k, "for") || tIs(k, "while") || tIs(k, "loop") || tIs(k, "match")) {
        int ob = tIs(k, "loop") ? k + 1 : findTop(k + 1, to, "{");
        if (ob < 0 || !tIs(ob, "{")) return -1;
        int c = closeOf(ob);
        if (c < 0 || c >= to) return -1;
        int e = c + 1;
        if (tIs(k, "if") && e < to && tIs(e, "else")) {
            if (tIs(e + 1, "if")) return rustStmtEnd(e + 1, to);
            if (!tIs(e + 1, "{")) return -1;
            int c2 = closeOf(e + 1);
            if (c2 < 0 || c2 >= to) return -1;
            e = c2 + 1;
        }
        if (e < to && tIs(e, ";")) e++;
        return e;
    }
    return -2;
}

/* a `match` arm's pattern from k to e against the scrutinee s: its test, or false; `_` is "true" */
static bool rustPat(SCx *cx, const XV *s, int k, int e, char *o, size_t n) {
    SBuf b;
    binit(&b, o, n);
    if (e == k + 1 && tIs(k, "_")) {
        bput(&b, "true");
        return b.ok;
    }
    int alts = 0;
    for (int q = k; q < e;) {
        int pe = findTop(q, e, "|");
        if (pe < 0) pe = e;
        int dd = findTop(q, pe, "..=");
        XV x, y;
        XV sv = *s;
        paren(&sv, CS_P_CMP + 1);
        if (dd > q) {
            /* `1..=9` */
            if (!xSub(cx, q, dd, &x) || !xSub(cx, dd + 1, pe, &y) || !isNum(x.t) || strcmp(x.t, y.t) || !isNum(s->t))
                return false;
            bputf(&b, "%s%s >= %s && %s <= %s", alts ? " || " : "", sv.s, x.s, sv.s, y.s);
            if (alts || findTop(pe, e, "|") >= 0) return false;
        } else {
            /* a literal, or an enum's case, `Grade::A` (round 1428) */
            char en[48] = "";
            if (g_t[q].k == CS_K_ID && tIs(q + 1, "::")) tokText(q, en, sizeof(en));
            if (!xSub(cx, q, pe, &x) ||
                (g_t[q].k != CS_K_STR && g_t[q].k != CS_K_NUM && !tIs(q, "-") && !(en[0] && findEnum(cx, en) && pe == q + 3)))
                return false;
            if (isNum(x.t) && isNum(s->t) && strcmp(x.t, s->t)) asReal(&x);
            if (strcmp(x.t, s->t)) return false;
            bputf(&b, "%s%s == %s", alts ? " || " : "", sv.s, x.s);
        }
        alts++;
        q = pe + 1;
    }
    return alts && b.ok;
}

/* `match s { p => body, ... }` from ms (the `match`) to me: an `if` chain; put is the value's assignment, or NULL */
static bool rustMatchIn(SCx *cx, int ms, int me, const char *put, const char *want, char *ty, size_t tn, SBuf *o) {
    int ob = findTop(ms + 1, me, "{");
    if (ob <= ms + 1) return false;
    int cb = closeOf(ob);
    if (cb < 0 || cb > me) return false;
    XV s;
    if (!xSub(cx, ms + 1, ob, &s) || s.pk || s.pipe || s.clo || s.tup) return false;
    /* an `Option`: `Some(b) => ...` is its test, b its value; `None => ...` the test's negation */
    if (s.opt && (!s.has[0] || strlen(s.s) >= sizeof(((SVar *)0)->alias))) return false;
    if (!s.opt && strcmp(s.t, "Text") && !isNum(s.t)) return false;
    char vt[64] = "";
    if (want) snprintf(vt, sizeof(vt), "%s", want);
    int n = 0, nEnum = 0;
    bool open = false;
    SEnum *En = NULL;
    for (int q = ob + 1; q < cb;) {
        int arrow = findTop(q, cb, "=>");
        if (arrow <= q) return false;
        int guard = findTop(q, arrow, "if");
        int pe = guard > q ? guard : arrow;
        /* an arm of one case of an enum: when the arms name every case, the last is the `else` (round 1428) */
        bool enumArm = false;
        if (!s.opt && guard < q && pe == q + 3 && g_t[q].k == CS_K_ID && tIs(q + 1, "::")) {
            char en[48];
            tokText(q, en, sizeof(en));
            SEnum *E = findEnum(cx, en);
            if (E && (!En || En == E)) {
                En = E;
                enumArm = true;
                nEnum++;
            }
        }
        char test[600];
        if (s.opt) {
            if (tIs(q, "Some") && tIs(q + 1, "(") && g_t[q + 2].k == CS_K_ID && tIs(q + 3, ")") && q + 4 == pe) {
                char bn[48];
                tokText(q + 2, bn, sizeof(bn));
                snprintf(test, sizeof(test), "%s", s.has);
                bindAlias(cx, bn, s.t, s.s);
            } else if (tIs(q, "None") && q + 1 == pe)
                notOf(s.has, test, sizeof(test));
            else if (tIs(q, "_") && q + 1 == pe)
                snprintf(test, sizeof(test), "true");
            else
                return false;
            cx->forms |= CS_F_OPT;
        } else if (!rustPat(cx, &s, q, pe, test, sizeof(test)))
            return false;
        if (guard > q) {
            char g[600];
            int sl = g_lim;
            g_lim = arrow;
            bool ok = xCond(cx, guard + 1, arrow, g, sizeof(g));
            g_lim = sl;
            if (!ok) return false;
            if (!strcmp(test, "true")) snprintf(test, sizeof(test), "%s", g);
            else {
                char t2[600];
                snprintf(t2, sizeof(t2), "(%s) && %s", test, g);
                snprintf(test, sizeof(test), "%s", t2);
            }
        }
        int bs = arrow + 1, be;
        if (tIs(bs, "{")) be = closeOf(bs) + 1;
        else {
            be = findTop(bs, cb, ",");
            if (be < 0) be = cb;
        }
        if (be <= bs || be > cb) return false;
        char body[1300];
        SBuf bb;
        binit(&bb, body, sizeof(body));
        if (put) {
            XV x;
            int xs = bs, xe = be;
            if (tIs(bs, "{")) {
                xs++;
                xe--;
                if (findTop(xs, xe, ";") >= 0) return false;
            }
            if (!xSub(cx, xs, xe, &x) || x.opt || x.pipe || x.clo || !x.t[0]) return false;
            if (!vt[0]) snprintf(vt, sizeof(vt), "%s", x.t);
            if (!strcmp(vt, "Real")) asReal(&x);
            if (strcmp(x.t, vt)) return false;
            bputf(&bb, put, x.s);
        } else if (tIs(bs, "{")) {
            if (!xStmts(cx, bs + 1, be - 1, &bb)) return false;
        } else if (!xStmt(cx, bs, be, &bb))
            return false;
        bool last = !strcmp(test, "true");
        {
            int nq = be;
            if (nq < cb && tIs(nq, ",")) nq++;
            if (enumArm && nq >= cb && n > 0 && En && nEnum == n + 1 && nEnum == En->nc) last = true;
        }
        if (last && n == 0) return false;
        if (n == 0) bputf(o, "if %s { %s }", test, body);
        else if (last) {
            if (body[0]) bputf(o, " else { %s }", body);
        } else
            bputf(o, " else if %s { %s }", test, body);
        if (last) open = true;
        n++;
        q = be;
        if (q < cb && tIs(q, ",")) q++;
        if (last && q < cb) return false;
    }
    (void)open;
    if (ty) snprintf(ty, tn, "%s", vt);
    cx->forms |= CS_F_SWITCH;
    return n > 0 && o->ok;
}

/* the same, with no name its arms bind left behind */
static bool rustMatch(SCx *cx, int ms, int me, const char *put, const char *want, char *ty, size_t tn, SBuf *o) {
    int mark = cx->nv;
    bool ok = rustMatchIn(cx, ms, me, put, want, ty, tn, o);
    dropAliases(cx, mark);
    return ok;
}

/* `let x: T = match s.parse::<f64>() { Ok(v) if c => v, _ => { ...; continue; } };` from ms to me, into nm */
static int rustMatchParse(SCx *cx, const char *nm, const char *dty, int ms, int me, SBuf *o) {
    int ob = findTop(ms + 1, me, "{");
    if (ob <= ms + 1 || closeOf(ob) != me - 1) return 0;
    int cb = me - 1;
    /* the scrutinee ends with `.parse()` or `.parse::<T>()` */
    int pc = ob - 1;
    if (!tIs(pc, ")") || !tIs(pc - 1, "(")) return 0;
    int k = pc - 2;
    char turbo[64] = "";
    if (tIs(k, ">")) {
        int lt = k;
        while (lt > ms && !tIs(lt, "<")) lt--;
        if (!tIs(lt - 1, "::")) return 0;
        snprintf(turbo, sizeof(turbo), "%.*s", (int)(g_t[k - 1].b - g_t[lt + 1].a), g_t[lt + 1].a);
        k = lt - 2;
    }
    if (!tIs(k, "parse") || !tIs(k - 1, ".")) return 0;
    char pt[64] = "";
    if (turbo[0] && !swType(cx, turbo, turbo + strlen(turbo), pt, sizeof(pt))) return -1;
    if (!pt[0]) snprintf(pt, sizeof(pt), "%s", dty);
    if (!isNum(pt) || (dty[0] && strcmp(dty, pt))) return -1;
    XV src;
    if (!xSub(cx, ms + 1, k - 1, &src) || strcmp(src.t, "Text") || src.opt || src.pipe) return -1;
    /* the arms: `Ok(v) [if g] => e`, and `Err(_)` or `_` */
    int okFrom = -1, okTo = -1, gFrom = -1, gTo = -1, elFrom = -1, elTo = -1;
    char bn[48] = "";
    for (int q = ob + 1; q < cb;) {
        int arrow = findTop(q, cb, "=>");
        if (arrow <= q) return -1;
        int bs = arrow + 1, be;
        if (tIs(bs, "{")) be = closeOf(bs) + 1;
        else {
            be = findTop(bs, cb, ",");
            if (be < 0) be = cb;
        }
        if (be <= bs || be > cb) return -1;
        if (tIs(q, "Ok") && tIs(q + 1, "(") && g_t[q + 2].k == CS_K_ID && tIs(q + 3, ")")) {
            tokText(q + 2, bn, sizeof(bn));
            if (tIs(q + 4, "if")) {
                gFrom = q + 5;
                gTo = arrow;
            } else if (q + 4 != arrow)
                return -1;
            okFrom = bs;
            okTo = be;
        } else if ((tIs(q, "_") && q + 1 == arrow) || (tIs(q, "Err") && tIs(q + 1, "(") && tIs(q + 3, ")") && q + 4 == arrow)) {
            elFrom = bs;
            elTo = be;
        } else
            return -1;
        q = be;
        if (q < cb && tIs(q, ",")) q++;
    }
    if (okFrom < 0 || elFrom < 0 || !bn[0]) return -1;
    /* the `Ok` arm gives its binding itself: the binding takes the declared name */
    bool same = okTo == okFrom + 1 && tIs(okFrom, bn);
    char vn[48], okn[48], hb[64];
    if (same) snprintf(vn, sizeof(vn), "%s", nm);
    else freshName(cx, bn, vn, sizeof(vn));
    snprintf(hb, sizeof(hb), "%sOk", vn);
    freshName(cx, hb, okn, sizeof(okn));
    int mark = cx->nv;
    bindAlias(cx, bn, pt, vn);
    char guard[600] = "";
    if (gFrom > 0) {
        int sl = g_lim;
        g_lim = gTo;
        char g0[560];
        bool ok = xCond(cx, gFrom, gTo, g0, sizeof(g0));
        g_lim = sl;
        if (!ok) {
            dropAliases(cx, mark);
            return -1;
        }
        /* `a || b` beside the parse's test keeps its own parentheses */
        snprintf(guard, sizeof(guard), strstr(g0, "||") ? "(%s)" : "%s", g0);
    }
    /* `let ms: u32 = match p.parse()`: an unsigned type takes no `-5`, which `try_parse_int` reads */
    char lower[64];
    snprintf(lower, sizeof(lower), "%s >", vn);
    /* (or `.parse::<u32>()`'s, round 1428) */
    bool unsig = (tIs(ms - 1, "=") && tIs(ms - 3, ":") && g_t[ms - 2].k == CS_K_ID && *g_t[ms - 2].a == 'u') || turbo[0] == 'u';
    if (unsig && !strcmp(pt, "Int") && !(strstr(guard, lower) && !strchr(guard, '|'))) {
        /* (a guard's own lower bound, `s >= 100`, is enough) */
        size_t gl = strlen(guard);
        if (snprintf(guard + gl, sizeof(guard) - gl, "%s%s >= 0", gl ? " && " : "", vn) >= (int)(sizeof(guard) - gl)) {
            dropAliases(cx, mark);
            return -1;
        }
    }
    XV okv;
    bool okGood = same || (xSub(cx, okFrom, okTo, &okv) && !okv.opt && !okv.pipe && !okv.clo);
    dropAliases(cx, mark);
    if (!okGood) return -1;
    char test[700];
    if (guard[0]) snprintf(test, sizeof(test), "%s && %s", okn, guard);
    else snprintf(test, sizeof(test), "%s", okn);
    bputf(o, "let (%s, %s) = try_parse_%s(%s);", vn, okn, !strcmp(pt, "Int") ? "int" : "real", src.s);
    SVar *pv = addVs(cx, vn, pt, scopeEnd(cx, cx->line));
    addVs(cx, okn, "Bool", scopeEnd(cx, cx->line));
    (void)pv;
    /* the other arm: a block that leaves (`continue`, `break`, `return`), or a value */
    /* `_ => continue,` leaves as its block does */
    bool bare = elTo == elFrom + 1 && (tIs(elFrom, "continue") || tIs(elFrom, "break"));
    /* `_ => return None,`: the function's value (a model tester's Rust series, round 1426) */
    bool rtn = tIs(elFrom, "return") && cx->curFn >= 0 && cx->curFn < cx->nf;
    bool leaves = bare || rtn || (tIs(elFrom, "{") && (tIs(elTo - 2, "continue") || tIs(elTo - 2, "break") || tIs(elTo - 3, "continue") ||
                                                tIs(elTo - 3, "break") || findTop(elFrom + 1, elTo - 1, "return") >= 0));
    char body[1300];
    SBuf bb;
    binit(&bb, body, sizeof(body));
    if (leaves) {
        if (bare) bputf(&bb, "%.*s;", (int)(g_t[elFrom].b - g_t[elFrom].a), g_t[elFrom].a);
        else if (rtn) {
            SFn *F = &cx->f[cx->curFn];
            char rv[900];
            if (elTo == elFrom + 1) {
                if (F->ret[0] && strcmp(F->ret, "Void")) return -1;
                bput(&bb, "ret;");
            } else if (F->opt) {
                if (!rustOptVal(cx, elFrom + 1, elTo, F, rv, sizeof(rv))) return -1;
                bputf(&bb, "ret %s;", rv);
            } else {
                XV rx;
                if (!xSub(cx, elFrom + 1, elTo, &rx) || rx.opt || rx.pipe || rx.clo) return -1;
                if (!strcmp(F->ret, "Real")) asReal(&rx);
                if (strcmp(rx.t, F->ret)) return -1;
                bputf(&bb, "ret %s;", rx.s);
            }
        } else if (!xStmts(cx, elFrom + 1, elTo - 1, &bb)) return -1;
        bputf(o, guard[0] ? " if !(%s) { %s }" : " if !%s { %s }", test, body);
        if (!same) {
            if (!strcmp(pt, "Real")) asReal(&okv);
            if (strcmp(okv.t, pt)) return -1;
            bputf(o, " let %s: %s = %s;", nm, pt, okv.s);
            addVs(cx, nm, pt, scopeEnd(cx, cx->line));
        }
    } else {
        XV el;
        int xs = elFrom, xe = elTo;
        if (tIs(xs, "{")) {
            xs++;
            xe--;
        }
        if (!xSub(cx, xs, xe, &el) || el.opt || el.pipe || el.clo) return -1;
        if (!strcmp(pt, "Real")) asReal(&el);
        if (strcmp(el.t, pt)) return -1;
        char okS[300];
        snprintf(okS, sizeof(okS), "%s", same ? vn : okv.s);
        if (same) return -1; /* the declared name is the parse's own: no value form */
        bputf(o, " let %s: %s = if %s { %s } else { %s };", nm, pt, test, okS, el.s);
        addVs(cx, nm, pt, scopeEnd(cx, cx->line));
    }
    cx->forms |= CS_F_TRY | CS_F_DECL;
    return o->ok ? 1 : -1;
}

/* a closure's comparison of its two parameters: which of them comes first and the field it compares */
static bool rustCmpOf(int k, int e, const char *pa, const char *pb, bool *desc, char *field, size_t fn, int *after) {
    while (k < e && (tIs(k, "*") || tIs(k, "&"))) k++;
    if (g_t[k].k != CS_K_ID) return false;
    bool a1 = tIs(k, pa), b1 = tIs(k, pb);
    if (!a1 && !b1) return false;
    int q = k + 1;
    field[0] = '\0';
    if (tIs(q, ".") && (g_t[q + 1].k == CS_K_ID || g_t[q + 1].k == CS_K_NUM) && !tIs(q + 2, "(")) {
        snprintf(field, fn, "%.*s", (int)(g_t[q + 1].b - g_t[q + 1].a), g_t[q + 1].a);
        q += 2;
    }
    if (!tIs(q, ".") || !(tIs(q + 1, "cmp") || tIs(q + 1, "partial_cmp")) || !tIs(q + 2, "(")) return false;
    int c = closeOf(q + 2);
    if (c < 0 || c >= e) return false;
    int r = q + 3;
    while (r < c && (tIs(r, "*") || tIs(r, "&"))) r++;
    if (!(tIs(r, a1 ? pb : pa))) return false;
    int r2 = r + 1;
    if (field[0]) {
        if (!tIs(r2, ".") || !spanIs(g_t[r2 + 1].a, g_t[r2 + 1].b, field)) return false;
        r2 += 2;
    }
    if (r2 != c) return false;
    q = c + 1;
    if (tIs(q, ".") && tIs(q + 1, "unwrap") && tIs(q + 2, "(") && tIs(q + 3, ")")) q += 4;
    bool rev = false;
    if (tIs(q, ".") && tIs(q + 1, "reverse") && tIs(q + 2, "(") && tIs(q + 3, ")")) {
        q += 4;
        rev = true;
    }
    *desc = b1 != rev;
    *after = q;
    return true;
}

/* `xs.sort_by(|a, b| b.n.cmp(&a.n).then(a.s.cmp(&b.s)))` from the closure's tokens: a sort by each key */
static bool rustSortBy(SCx *cx, const char *xs, const char *lt, int s, int e, SBuf *o) {
    XV f;
    if (!rustLambda(s, e, &f) || f.ncp != 2) return false;
    char et[64];
    elemOf(lt, et, sizeof(et));
    STy *T = findTy(cx, et);
    char keys[4][48];
    bool desc[4];
    int nk = 0, k = f.cloFrom;
    for (;;) {
        int after;
        if (nk >= 4 || !rustCmpOf(k, f.cloTo, f.cp[0], f.cp[1], &desc[nk], keys[nk], sizeof(keys[0]), &after)) return false;
        nk++;
        if (after == f.cloTo) break;
        /* `.then(cmp)` or `.then_with(|| cmp)` */
        if (!tIs(after, ".") || !(tIs(after + 1, "then") || tIs(after + 1, "then_with")) || !tIs(after + 2, "(")) return false;
        int c = closeOf(after + 2);
        if (c != f.cloTo - 1) return false;
        k = after + 3;
        if (tIs(after + 1, "then_with")) {
            if (!tIs(k, "||")) return false;
            k++;
        }
        /* the inner comparison runs to the `)` of the `then` */
        int sl = f.cloTo;
        f.cloTo = c;
        int a2;
        if (nk >= 4 || !rustCmpOf(k, c, f.cp[0], f.cp[1], &desc[nk], keys[nk], sizeof(keys[0]), &a2) || a2 != c) return false;
        nk++;
        f.cloTo = sl;
        break;
    }
    if (T && T->tup)
        for (int i = 0; i < nk; i++)
            if (isdigit((unsigned char)keys[i][0])) {
                /* `b.1.partial_cmp(&a.1)` on a tuple's row: its field */
                int ix = atoi(keys[i]);
                if (ix < 0 || ix >= T->nf) return false;
                snprintf(keys[i], sizeof(keys[i]), "%s", T->fn[ix]);
            }
    char acc[1300];
    snprintf(acc, sizeof(acc), "%s", xs);
    for (int i = nk - 1; i >= 0; i--) {
        char tmp[1300];
        if (keys[i][0]) {
            if (!T || !fieldTy(T, keys[i])) return false;
            const char *ft = fieldTy(T, keys[i]);
            if (!isNum(ft) && strcmp(ft, "Text")) return false;
            snprintf(tmp, sizeof(tmp), "%s(%s, \"%s\")", desc[i] ? "sorted_by_desc" : "sorted_by", acc, keys[i]);
        } else {
            if (nk != 1 || (!isNum(et) && strcmp(et, "Text"))) return false;
            snprintf(tmp, sizeof(tmp), "%s(%s)", desc[i] ? "sorted_desc" : "sorted", acc);
        }
        snprintf(acc, sizeof(acc), "%s", tmp);
    }
    bputf(o, "%s = %s;", xs, acc);
    cx->forms |= CS_F_SORT;
    return o->ok;
}

/* `let top = m.iter().max_by(|a, b| a.1.partial_cmp(b.1).unwrap().then_with(|| b.0.cmp(a.0))).unwrap();` */
static int rustMaxBy(SCx *cx, int nmFrom, int nmTo, int e0, int to, SBuf *o) {
    /* m . iter ( ) . max_by ( clo ) . unwrap ( ) */
    if (g_t[e0].k != CS_K_ID || !tIs(e0 + 1, ".") || !tIs(e0 + 2, "iter") || !tIs(e0 + 3, "(") || !tIs(e0 + 4, ")") ||
        !tIs(e0 + 5, ".") || !tIs(e0 + 7, "("))
        return 0;
    bool mx = tIs(e0 + 6, "max_by") || tIs(e0 + 6, "max_by_key");
    bool key = tIs(e0 + 6, "max_by_key") || tIs(e0 + 6, "min_by_key");
    if (!mx && !tIs(e0 + 6, "min_by") && !tIs(e0 + 6, "min_by_key")) return 0;
    int cc = closeOf(e0 + 7);
    if (cc < 0 || !tIs(cc + 1, ".") || !tIs(cc + 2, "unwrap") || !tIs(cc + 3, "(") || !tIs(cc + 4, ")") || cc + 5 != to)
        return 0;
    char ms[48];
    tokText(e0, ms, sizeof(ms));
    SVar *M = findVs(cx, ms);
    if (M && isList(M->ty)) return 0; /* a list's: `rustBestBy` */
    if (!M || !isMap(M->ty)) return -1;
    char vt[64];
    valOf(M->ty, vt, sizeof(vt));
    if (!isNum(vt)) return -1;
    /* the order: by value up or down, ties by key up, down, or the iteration's */
    bool up = true;
    int tie = 0; /* 0: none, 1: the smaller key wins, 2: the larger */
    if (key) {
        /* `|(_, v)| *v`, `|&(_, v)| v` */
        int s = e0 + 8;
        if (tIs(s, "|")) s++;
        if (tIs(s, "&")) s++;
        if (!tIs(s, "(") || !tIs(s + 1, "_") || !tIs(s + 2, ",") || g_t[s + 3].k != CS_K_ID || !tIs(s + 4, ")") || !tIs(s + 5, "|"))
            return -1;
        int b = s + 6;
        while (tIs(b, "*")) b++;
        char vn[48];
        tokText(s + 3, vn, sizeof(vn));
        if (b + 1 != cc || !tIs(b, vn)) return -1;
    } else {
        XV f;
        if (!rustLambda(e0 + 8, cc, &f) || f.ncp != 2) return -1;
        bool desc;
        char fld[48];
        int after;
        if (!rustCmpOf(f.cloFrom, f.cloTo, f.cp[0], f.cp[1], &desc, fld, sizeof(fld), &after) || strcmp(fld, "1")) return -1;
        up = !desc;
        if (after != f.cloTo) {
            if (!tIs(after, ".") || !(tIs(after + 1, "then") || tIs(after + 1, "then_with")) || !tIs(after + 2, "(")) return -1;
            int c = closeOf(after + 2);
            if (c != f.cloTo - 1) return -1;
            int k = after + 3;
            if (tIs(after + 1, "then_with")) {
                if (!tIs(k, "||")) return -1;
                k++;
            }
            bool kd;
            int a2;
            if (!rustCmpOf(k, c, f.cp[0], f.cp[1], &kd, fld, sizeof(fld), &a2) || a2 != c || strcmp(fld, "0")) return -1;
            /* the greatest under (value, key): a key compared down makes the smaller key the greater */
            tie = mx ? (kd ? 1 : 2) : (kd ? 2 : 1);
        }
    }
    if (!tie) tie = mx ? 2 : 1; /* max_by keeps the last of equals, min_by the first, in key order */
    bool wantBig = mx == up;
    const char *op = wantBig ? (tie == 1 ? ">" : ">=") : (tie == 1 ? "<" : "<=");
    char top[48], val[48] = "";
    if (nmTo == nmFrom + 1) tokText(nmFrom, top, sizeof(top));
    else if (tIs(nmFrom, "(") && g_t[nmFrom + 1].k == CS_K_ID && tIs(nmFrom + 2, ",") && g_t[nmFrom + 3].k == CS_K_ID &&
             tIs(nmFrom + 4, ")") && nmTo == nmFrom + 5) {
        tokText(nmFrom + 1, top, sizeof(top));
        tokText(nmFrom + 3, val, sizeof(val));
    } else
        return -1;
    char kn[48];
    freshName(cx, "k", kn, sizeof(kn));
    bputf(o, "let %s: Text = sorted(keys(%s))[0]; loop %s in sorted(keys(%s)) { if %s[%s] %s %s[%s] { %s = %s; } }", top, ms,
          kn, ms, ms, kn, op, ms, top, top, kn);
    char kvv[80];
    snprintf(kvv, sizeof(kvv), "%s[%s]", ms, top);
    if (strlen(kvv) >= sizeof(((SVar *)0)->kvVal)) return -1;
    SVar *tv = addVs(cx, top, val[0] ? "Text" : vt, scopeEnd(cx, cx->line));
    if (tv && !val[0]) {
        snprintf(tv->kvKey, sizeof(tv->kvKey), "%s", top);
        snprintf(tv->kvVal, sizeof(tv->kvVal), "%s", kvv);
    }
    if (val[0]) {
        SVar *vv = addVs(cx, val, vt, scopeEnd(cx, cx->line));
        if (vv) snprintf(vv->alias, sizeof(vv->alias), "%s", kvv);
    }
    cx->forms |= CS_F_SORT | CS_F_MAP;
    return o->ok ? 1 : -1;
}

/* `let [mut] x[: T] [= e];` */
/* a pair type's parts, `(Int, Real)`: their count, or 0 */
static int tupParts(const char *t, char p[][64], int max) {
    size_t l = strlen(t);
    if (l < 4 || t[0] != '(' || t[l - 1] != ')') return 0;
    int n = 0, d = 0;
    const char *s = t + 1, *end = t + l - 1;
    for (const char *c = t + 1; c <= end; c++) {
        if (c < end && (*c == '[' || *c == '(')) d++;
        else if (c < end && (*c == ']' || *c == ')')) d--;
        else if (c == end || (*c == ',' && d == 0)) {
            const char *a = s, *b = c;
            while (a < b && *a == ' ') a++;
            while (b > a && b[-1] == ' ') b--;
            if (n >= max || a == b || b - a >= 64) return 0;
            snprintf(p[n++], 64, "%.*s", (int)(b - a), a);
            s = c + 1;
        }
    }
    return n;
}

/* `let (lo, hi) = min_max(&xs);` of a function that gives a pair, and `let (mut lo, mut hi) = (xs[0], xs[0]);`, a
   declaration each (a model tester's Go series, walked ahead of round 1432) */
static bool rustLetPair(SCx *cx, int from, int to, SBuf *o) {
    int cp = closeOf(from + 1);
    if (cp < 0 || !tIs(cp + 1, "=") || cp + 2 >= to) return false;
    char nm[4][48];
    int n = 0;
    for (int i = from + 2; i < cp; n++) {
        int e = findTop(i, cp, ",");
        if (e < 0) e = cp;
        int p = i;
        if (tIs(p, "mut")) p++;
        if (n >= 4 || p + 1 != e || g_t[p].k != CS_K_ID || tIs(p, "_") || isKeyword(p)) return false;
        tokText(p, nm[n], sizeof(nm[0]));
        if (findVs(cx, nm[n])) return false;
        i = e + 1;
    }
    if (n < 2) return false;
    int ea = cp + 2, end = scopeEnd(cx, cx->line);
    if (tIs(ea, "(") && closeOf(ea) == to - 1) {
        /* values one by one, when none reads a name the pattern declares */
        for (int i = ea + 1; i < to - 1; i++)
            for (int q = 0; q < n; q++)
                if (g_t[i].k == CS_K_ID && tIs(i, nm[q])) return false;
        int k = 0;
        for (int i = ea + 1; i < to - 1; k++) {
            int e = findTop(i, to - 1, ",");
            if (e < 0) e = to - 1;
            XV x;
            if (e == i || k >= n || !xSub(cx, i, e, &x) || x.opt || x.pipe || x.clo || x.tup || x.rng || !x.t[0])
                return false;
            bputf(o, "%slet %s: %s = %s;", k ? " " : "", nm[k], x.t, x.s);
            addVs(cx, nm[k], x.t, end);
            i = e + 1;
        }
        if (k != n) return false;
        cx->forms |= CS_F_DECL;
        return o->ok;
    }
    XV x;
    char pt[4][64];
    if (!xSub(cx, ea, to, &x) || x.opt || x.pipe || x.clo || x.tup || tupParts(x.t, pt, 4) != n) return false;
    bput(o, "let (");
    for (int q = 0; q < n; q++) bputf(o, "%s%s", q ? ", " : "", nm[q]);
    bputf(o, ") = %s;", x.s);
    for (int q = 0; q < n; q++) addVs(cx, nm[q], pt[q], end);
    cx->forms |= CS_F_DECL;
    return o->ok;
}

static bool rustLet(SCx *cx, int from, int to, SBuf *o) {
    if (tIs(from + 1, "(")) return rustLetPair(cx, from, to, o);
    int k = from + 1;
    if (tIs(k, "mut")) k++;
    int eq = findTop(k, to, "=");
    int pe = eq > 0 ? eq : to;
    int colon = findTop(k, pe, ":");
    int nmTo = colon > 0 ? colon : pe;
    char ty[64] = "";
    bool tree = false;
    g_swSet = false;
    bool optional = false;
    char row[400] = "";
    if (colon > 0 && tIs(colon + 1, "Option") && tIs(colon + 2, "<") && tIs(pe - 1, ">") && pe - 1 > colon + 3) {
        /* `let mut best: Option<i32> = None;` is a value and a `Bool` that says it is there */
        if (!swType(cx, g_t[colon + 3].a, g_t[pe - 2].b, ty, sizeof(ty))) return false;
        optional = true;
    } else if (colon > 0 && tIs(colon + 1, "Vec") && tIs(colon + 2, "<") && tIs(colon + 3, "(") && tIs(pe - 1, ">") &&
               closeOf(colon + 3) == pe - 2) {
        /* `let mut alerts: Vec<(String, f64)> = Vec::new();`: a list of a row type, `type AlertRow { a: Text; b: Real; }` */
        if (nmTo != k + 1 || g_t[k].k != CS_K_ID) return false;
        char vn[48];
        tokText(k, vn, sizeof(vn));
        if (!rustTupRow(cx, vn, colon + 3, pe - 2, row, sizeof(row), ty, sizeof(ty))) return false;
    } else if (colon > 0 && (tIs(colon + 1, "HashMap") || tIs(colon + 1, "BTreeMap")) && tIs(colon + 2, "<") &&
               tIs(colon + 4, ",") && tIs(colon + 5, "Vec") && tIs(colon + 6, "<") && tIs(colon + 7, "(") &&
               ((tIs(pe - 1, ">>") && closeOf(colon + 7) == pe - 2) ||
                (tIs(pe - 1, ">") && tIs(pe - 2, ">") && closeOf(colon + 7) == pe - 3))) {
        /* `let mut by_subject: HashMap<String, Vec<(String, u32)>>`: a map of lists of a row type (round 1428) */
        if (nmTo != k + 1 || g_t[k].k != CS_K_ID) return false;
        char vn[48], kt[64], lt[64];
        tokText(k, vn, sizeof(vn));
        if (!swType(cx, g_t[colon + 3].a, g_t[colon + 3].b, kt, sizeof(kt)) || strcmp(kt, "Text")) return false;
        if (!rustTupRow(cx, vn, colon + 7, closeOf(colon + 7), row, sizeof(row), lt, sizeof(lt))) return false;
        snprintf(ty, sizeof(ty), "Map[Text, %s]", lt);
        tree = tIs(colon + 1, "BTreeMap");
    } else if (colon > 0) {
        if (colon + 1 >= pe || !swType(cx, g_t[colon + 1].a, g_t[pe - 1].b, ty, sizeof(ty))) return false;
        tree = hasText(g_t[colon + 1].a, g_t[pe - 1].b, "BTree");
    }
    if (eq > 0 && tIs(eq + 1, "match")) {
        if (nmTo != k + 1 || g_t[k].k != CS_K_ID) return false;
        char nm[48];
        tokText(k, nm, sizeof(nm));
        snprintf(cx->declName, sizeof(cx->declName), "%s", nm);
        snprintf(cx->declTy, sizeof(cx->declTy), "%s", ty);
        int r = rustMatchParse(cx, nm, ty, eq + 1, to, o);
        if (r) return r > 0;
        /* a `match` on a value: a zero value, then the chain sets it */
        char put[80], chain[1300], st[64];
        snprintf(put, sizeof(put), "%s = %%s;", nm);
        SBuf c;
        binit(&c, chain, sizeof(chain));
        if (!rustMatch(cx, eq + 1, to, put, ty[0] ? ty : NULL, st, sizeof(st), &c) || !c.ok) return false;
        if (!ty[0]) snprintf(ty, sizeof(ty), "%s", st);
        char zero[64];
        zeroOf(ty, zero, sizeof(zero));
        bputf(o, "let %s: %s = %s; %s", nm, ty, zero, chain);
        addVs(cx, nm, ty, scopeEnd(cx, cx->line));
        cx->forms |= CS_F_DECL;
        return o->ok;
    }
    if (eq > 0 && tIs(to - 1, "?") && cx->curFn >= 0 && cx->curFn < cx->nf && cx->f[cx->curFn].opt && nmTo == k + 1 &&
        g_t[k].k == CS_K_ID) {
        /* `let km: f64 = s.parse().ok()?;` in an `Option` function: the parse, and the function's `None` when it fails
           (a model tester's Rust series, round 1426) */
        int e = to - 1;
        if (!(tIs(e - 4, ".") && tIs(e - 3, "ok") && tIs(e - 2, "(") && tIs(e - 1, ")"))) return false;
        e -= 4;
        if (!tIs(e - 1, ")") || !tIs(e - 2, "(")) return false;
        int q = e - 3;
        char turbo[64] = "", pt[64] = "";
        if (tIs(q, ">")) {
            int lt = q;
            while (lt > eq && !tIs(lt, "<")) lt--;
            if (!tIs(lt - 1, "::")) return false;
            snprintf(turbo, sizeof(turbo), "%.*s", (int)(g_t[q - 1].b - g_t[lt + 1].a), g_t[lt + 1].a);
            q = lt - 2;
        }
        if (!tIs(q, "parse") || !tIs(q - 1, ".") || q - 1 <= eq + 1) return false;
        if (turbo[0] && !swType(cx, turbo, turbo + strlen(turbo), pt, sizeof(pt))) return false;
        if (!pt[0]) snprintf(pt, sizeof(pt), "%s", ty);
        if (!isNum(pt) || (ty[0] && strcmp(ty, pt))) return false;
        XV src;
        if (!xSub(cx, eq + 1, q - 1, &src) || strcmp(src.t, "Text") || src.opt || src.pipe) return false;
        char nm[48], okn[48], hb[64], zero[80];
        tokText(k, nm, sizeof(nm));
        snprintf(hb, sizeof(hb), "%sOk", nm);
        freshName(cx, hb, okn, sizeof(okn));
        SFn *F = &cx->f[cx->curFn];
        zeroOf(F->ret, zero, sizeof(zero));
        /* an unsigned type takes no `-5`, which `try_parse_int` reads */
        bool uns = colon > 0 && *g_t[colon + 1].a == 'u' && !strcmp(pt, "Int");
        bputf(o, "let (%s, %s) = try_parse_%s(%s); if !%s", nm, okn, !strcmp(pt, "Int") ? "int" : "real", src.s, okn);
        if (uns) bputf(o, " || %s < 0", nm);
        bputf(o, " { ret (%s, false); }", zero);
        addVs(cx, nm, pt, scopeEnd(cx, cx->line));
        addVs(cx, okn, "Bool", scopeEnd(cx, cx->line));
        cx->forms |= CS_F_TRY | CS_F_DECL | CS_F_OPT;
        return o->ok;
    }
    if (eq > 0) {
        int r = rustMaxBy(cx, k, nmTo, eq + 1, to, o);
        if (r) return r > 0;
    }
    if (nmTo != k + 1 || g_t[k].k != CS_K_ID) return false;
    bool isSet = g_swSet;
    if (row[0]) bput(o, row);
    if (!declOne(cx, k, eq, to, ty, optional, o)) return false;
    char nm[48];
    tokText(k, nm, sizeof(nm));
    SVar *dv = findVs(cx, nm);
    if (dv && tree) dv->tree = true;
    (void)isSet;
    return true;
}

/* a tuple `(a, b)` from op to its `)` cp as a new row of R: `new R { a: a, b: b }` (round 1428) */
static bool rustRowLit(SCx *cx, STy *R, int op, int cp, char *out, size_t on) {
    SBuf rb;
    binit(&rb, out, on);
    bputf(&rb, "new %s {", R->name);
    int n = 0;
    for (int i = op + 1; i < cp; n++) {
        int e = findTop(i, cp, ",");
        if (e < 0) e = cp;
        if (e == i || n >= R->nf) return false;
        XV x;
        if (!xSub(cx, i, e, &x) || x.opt || x.pipe || x.clo || x.tup) return false;
        if (!strcmp(R->ft[n], "Real")) asReal(&x);
        if (strcmp(x.t, R->ft[n])) return false;
        bputf(&rb, "%s %s: %s", n ? "," : "", R->fn[n], x.s);
        i = e + 1;
    }
    bput(&rb, " }");
    return n == R->nf && rb.ok;
}

/* a tuple type's row from op to cp, `(String, f64)`, named for the list var: its declaration and the list's type */
static bool rustTupRow(SCx *cx, const char *var, int op, int cp, char *decl, size_t dn, char *ty, size_t tn) {
    STy R;
    memset(&R, 0, sizeof(R));
    for (int i = op + 1; i < cp;) {
        int e = findTop(i, cp, ",");
        if (e < 0) e = cp;
        if (e == i || R.nf >= 4) return false;
        snprintf(R.fn[R.nf], sizeof(R.fn[0]), "%c", 'a' + R.nf);
        if (!swType(cx, g_t[i].a, g_t[e - 1].b, R.ft[R.nf], sizeof(R.ft[0])) || isList(R.ft[R.nf]) || isMap(R.ft[R.nf]))
            return false;
        R.nf++;
        i = e + 1;
    }
    if (R.nf < 2) return false;
    /* `alerts` is `AlertRow`, `by_name` `ByNameRow` */
    char base[48];
    snprintf(base, sizeof(base), "%s", var);
    size_t bl = strlen(base);
    if (bl > 1 && base[bl - 1] == 's') base[--bl] = '\0';
    char nm[48];
    SBuf b;
    binit(&b, nm, sizeof(nm));
    bool up = true;
    for (const char *c = base; *c; c++) {
        if (*c == '_') {
            up = true;
            continue;
        }
        char ch = up ? (char)toupper((unsigned char)*c) : *c;
        bputn(&b, &ch, 1);
        up = false;
    }
    bput(&b, "Row");
    if (!b.ok) return false;
    snprintf(R.name, sizeof(R.name), "%s", nm);
    R.tup = true;
    STy *T = findTy(cx, nm);
    if (T) {
        if (!T->tup || T->nf != R.nf) return false;
        for (int i = 0; i < R.nf; i++)
            if (strcmp(T->ft[i], R.ft[i])) return false;
    } else {
        if (cx->nty >= 24) return false;
        cx->ty[cx->nty++] = R;
    }
    SBuf d;
    binit(&d, decl, dn);
    bputf(&d, "type %s {", nm);
    for (int i = 0; i < R.nf; i++) bputf(&d, " %s: %s;", R.fn[i], R.ft[i]);
    bput(&d, " } ");
    snprintf(ty, tn, "%s[]", nm);
    cx->forms |= CS_F_TYPE;
    return d.ok;
}

/* `println!(...)`, `print!(...)` from from to to */
static bool rustPrint(SCx *cx, int from, int to, SBuf *o) {
    bool nl = tIs(from, "println");
    int open = from + 2;
    if (!tIs(open, "(") || closeOf(open) != to - 1) return false;
    char s[1300];
    if (open + 1 == to - 1) {
        if (!nl) return false;
        snprintf(s, sizeof(s), "\"\"");
    } else if (!rustFmtCall(cx, open, to - 1, true, s, sizeof(s)))
        return false;
    bputf(o, "fx { %s(%s); }", nl ? "println" : "print", s);
    cx->forms |= CS_F_PRINT;
    return o->ok;
}

/* the head of a Rust `for`: `for x in &xs`, `for i in 0..n`, `for (k, v) in &m`, `for (i, x) in xs.iter().enumerate()`;
 * s is the `for`, ob its `{` */
static bool rustForHead(SCx *cx, int s, int ob, int scope, SBuf *h) {
    int in = findTop(s + 1, ob, "in");
    if (in <= s + 1) return false;
    int p = s + 1, pe = in;
    while (p < pe && tIs(p, "&")) p++;
    int x = in + 1;
    while (x < ob && tIs(x, "&")) x++;
    if (tIs(x, "mut")) return false;
    int sl = g_lim;
    g_lim = ob;
    bool ok = false;
    int dd = findTop(x, ob, "..=");
    if (dd < 0) dd = findTop(x, ob, "..");
    if (dd > x && pe == p + 1 && g_t[p].k == CS_K_ID) {
        /* `0..n`, `1..=n` */
        XV lo, hi;
        if (xSub(cx, x, dd, &lo) && xSub(cx, dd + 1, ob, &hi) && !strcmp(lo.t, "Int") && !strcmp(hi.t, "Int")) {
            char nm[48];
            tokText(p, nm, sizeof(nm));
            if (tIs(dd, "..=")) {
                paren(&hi, CS_P_ADD);
                bputf(h, "loop %s in %s..%s + 1 {", nm, lo.s, hi.s);
            } else
                bputf(h, "loop %s in %s..%s {", nm, lo.s, hi.s);
            addVs(cx, nm, "Int", scope);
            ok = true;
        }
        g_lim = sl;
        cx->forms |= CS_F_BLOCK | CS_F_RANGE;
        return ok && h->ok;
    }
    /* `.iter().enumerate()` */
    bool en = ob - x > 4 && tIs(ob - 1, ")") && tIs(ob - 2, "(") && tIs(ob - 3, "enumerate") && tIs(ob - 4, ".");
    int xe = en ? ob - 4 : ob;
    XV c;
    if (!xSub(cx, x, xe, &c) || c.opt || c.clo || c.tup) {
        g_lim = sl;
        return false;
    }
    g_lim = sl;
    if (c.pipe && !settle(cx, &c, "items")) return false;
    bool pair = tIs(p, "(") && closeOf(p) == pe - 1;
    char n1[48] = "", n2[48] = "";
    if (pair) {
        int q = p + 1;
        while (tIs(q, "&")) q++;
        if (g_t[q].k != CS_K_ID || !tIs(q + 1, ",")) return false;
        tokText(q, n1, sizeof(n1));
        q += 2;
        while (tIs(q, "&")) q++;
        if (g_t[q].k != CS_K_ID || q + 1 != pe - 1) return false;
        tokText(q, n2, sizeof(n2));
    } else if (pe == p + 1 && g_t[p].k == CS_K_ID)
        tokText(p, n1, sizeof(n1));
    else
        return false;
    cx->forms |= CS_F_BLOCK;
    if (en) {
        /* `for (i, x) in xs.iter().enumerate()`: the index, and the item at it */
        if (!pair || !isList(c.t)) return false;
        char et[64], al[400];
        elemOf(c.t, et, sizeof(et));
        paren(&c, CS_P_ATOM);
        snprintf(al, sizeof(al), "%s[%s]", c.s, n1);
        if (strlen(al) >= sizeof(((SVar *)0)->alias)) return false;
        if (g_go && strcmp(n2, "_")) {
            /* Go: the item declared in the loop, for a body a draft already wrote in Aether */
            bputf(h, "loop %s in 0..length(%s) { let %s: %s = %s;", n1, c.s, n2, et, al);
            addVs(cx, n1, "Int", scope);
            addVs(cx, n2, et, scope);
            return h->ok;
        }
        bputf(h, "loop %s in 0..length(%s) {", n1, c.s);
        addVs(cx, n1, "Int", scope);
        if (strcmp(n2, "_")) {
            SVar *v = addVs(cx, n2, et, scope);
            if (v) snprintf(v->alias, sizeof(v->alias), "%s", al);
        }
        return h->ok;
    }
    if (isMap(c.t)) {
        char vt[64];
        valOf(c.t, vt, sizeof(vt));
        paren(&c, CS_P_ATOM);
        if (c.tree) cx->forms |= CS_F_ORDER;
        if (!pair) {
            /* a set's items */
            if (strcmp(vt, "Bool")) return false;
            bputf(h, c.ins ? "loop %s in keys(%s) {" : "loop %s in sorted(keys(%s)) {", n1, c.s);
            addVs(cx, n1, "Text", scope);
            return h->ok;
        }
        /* `(k, v)`: the key, and the map's value for it */
        char al[400];
        snprintf(al, sizeof(al), "%s[%s]", c.s, n1);
        if (strlen(al) >= sizeof(((SVar *)0)->alias)) return false;
        if (g_go && strcmp(n2, "_")) {
            bputf(h, c.ins ? "loop %s in keys(%s) { let %s: %s = %s;" : "loop %s in sorted(keys(%s)) { let %s: %s = %s;", n1,
                  c.s, n2, vt, al);
            addVs(cx, n1, "Text", scope);
            addVs(cx, n2, vt, scope);
            cx->forms |= CS_F_MAP;
            return h->ok;
        }
        bputf(h, c.ins ? "loop %s in keys(%s) {" : "loop %s in sorted(keys(%s)) {", n1, c.s);
        addVs(cx, n1, "Text", scope);
        if (strcmp(n2, "_")) {
            SVar *v = addVs(cx, n2, vt, scope);
            if (v) snprintf(v->alias, sizeof(v->alias), "%s", al);
        }
        cx->forms |= CS_F_MAP;
        return h->ok;
    }
    if (!isList(c.t) || pair) return false;
    /* `loop w in ["a", "b"]` is TYPE-001: Aether does not infer a list literal's type there */
    if (c.s[0] == '[') return false;
    char et[64];
    elemOf(c.t, et, sizeof(et));
    bputf(h, "loop %s in %s {", n1, c.s);
    addVs(cx, n1, et, scope);
    return h->ok;
}

/* the line before l that holds code */
static int prevCode(SCx *cx, int l) {
    for (int m = l - 1; m >= 1; m--)
        if (cx->L[m].kind == CS_L_CODE) return cx->L[m].inSpan ? cx->L[m].inSpan : m;
    return 0;
}

/* `xs.push(x)`, `xs.sort()`, `xs.sort_by(...)`, `xs.dedup()`, `m.insert(k, v)`, `m.entry(k).or_default().push(x)` */
static int rustCallStmt(SCx *cx, int from, int to, SBuf *o) {
    if (g_t[from].k == CS_K_ID && tIs(from + 1, ".") && g_t[from + 2].k == CS_K_ID && tIs(from + 3, ".") && tIs(from + 4, "push") &&
        tIs(from + 5, "(") && closeOf(from + 5) == to - 1 - tIs(to - 1, ";")) {
        /* `self.tags.push(x);`, a field's list: `self.tags = self.tags + [x];` (a model tester's round 1392) */
        XV f, x;
        int c = closeOf(from + 5);
        if (!xSub(cx, from, from + 3, &f) || !isList(f.t) || f.opt || f.pipe) return -1;
        char et[64];
        elemOf(f.t, et, sizeof(et));
        if (!xSub(cx, from + 6, c, &x) || x.opt || x.pipe || x.clo) return -1;
        if (!strcmp(et, "Real")) asReal(&x);
        if (strcmp(x.t, et)) return -1;
        bputf(o, "%s = %s + [%s];", f.s, f.s, x.s);
        cx->forms |= CS_F_LIST;
        return o->ok ? 1 : -1;
    }
    if (g_t[from].k == CS_K_ID && tIs(from + 1, ".") && g_t[from + 2].k == CS_K_ID && tIs(from + 3, ".") &&
        (tIs(from + 4, "insert") || tIs(from + 4, "remove")) && tIs(from + 5, "(") &&
        closeOf(from + 5) == to - 1 - tIs(to - 1, ";")) {
        /* `self.held.insert(x);`, `self.held.remove(&x);` of a field's set or map (JavaScript's `this.held.add(x)`, round
           1400) */
        XV f, k, v;
        int c = closeOf(from + 5), cm = findTop(from + 6, c, ",");
        if (!xSub(cx, from, from + 3, &f) || !isMap(f.t) || f.opt || f.pipe) return -1;
        char vt[64];
        valOf(f.t, vt, sizeof(vt));
        int ka = tIs(from + 6, "&") ? from + 7 : from + 6;
        if (!xSub(cx, ka, cm > 0 ? cm : c, &k) || strcmp(k.t, "Text") || k.opt || k.pipe) return -1;
        cx->forms |= CS_F_MAP;
        if (tIs(from + 4, "remove")) {
            if (cm > 0) return -1;
            bputf(o, "remove(%s, %s);", f.s, k.s);
            return o->ok ? 1 : -1;
        }
        if (cm < 0) {
            if (strcmp(vt, "Bool")) return -1;
            bputf(o, "%s[%s] = true;", f.s, k.s);
            return o->ok ? 1 : -1;
        }
        if (!xSub(cx, cm + 1, c, &v) || v.opt || v.pipe || v.clo) return -1;
        if (!strcmp(vt, "Real")) asReal(&v);
        if (strcmp(v.t, vt)) return -1;
        bputf(o, "%s[%s] = %s;", f.s, k.s, v.s);
        return o->ok ? 1 : -1;
    }
    if (g_t[from].k != CS_K_ID || !tIs(from + 1, ".") || g_t[from + 2].k != CS_K_ID || !tIs(from + 3, "(")) return 0;
    int c = closeOf(from + 3);
    if (c < 0 || c >= to) return -1;
    char xs[48], m[48];
    tokText(from, xs, sizeof(xs));
    tokText(from + 2, m, sizeof(m));
    SVar *X = findVs(cx, xs);
    if (!X || X->alias[0] || X->kvKey[0]) return -1;
    const char *t = X->ty;
    bool one = c + 1 == to;
    if (findTy(cx, t)) {
        /* `acc.show();`: a method that gives nothing */
        XV x;
        if (!xSub(cx, from, to, &x) || x.t[0] || x.opt || x.pipe) return -1;
        bputf(o, "%s;", x.s);
        return o->ok ? 1 : -1;
    }
    /* a closure's `|a, b|` is one argument */
    bool clo = tIs(from + 4, "|") || tIs(from + 4, "||") || tIs(from + 4, "move");
    int na = c == from + 4 ? 0 : clo ? 1 : 1 + (findTop(from + 4, c, ",") > 0);
    if (isList(t) && one) {
        char et[64];
        elemOf(t, et, sizeof(et));
        STy *R = findTy(cx, et);
        if (!strcmp(m, "push") && R && R->tup && tIs(from + 4, "(") && closeOf(from + 4) == c - 1) {
            /* `alerts.push((name.clone(), rate));` is a new row */
            char row[1300];
            SBuf rb;
            binit(&rb, row, sizeof(row));
            bputf(&rb, "new %s {", R->name);
            int n = 0;
            for (int i = from + 5; i < c - 1; n++) {
                int e = findTop(i, c - 1, ",");
                if (e < 0) e = c - 1;
                if (e == i || n >= R->nf) return -1;
                XV x;
                if (!xSub(cx, i, e, &x) || x.opt || x.pipe || x.clo || x.tup) return -1;
                if (!strcmp(R->ft[n], "Real")) asReal(&x);
                if (strcmp(x.t, R->ft[n])) return -1;
                bputf(&rb, "%s %s: %s", n ? "," : "", R->fn[n], x.s);
                i = e + 1;
            }
            if (n != R->nf || !rb.ok) return -1;
            bputf(o, "%s = %s + [%s }];", xs, xs, row);
            cx->forms |= CS_F_LIST;
            return o->ok ? 1 : -1;
        }
        if (!strcmp(m, "push") && na == 1) {
            XV x;
            if (!xSub(cx, from + 4, c, &x) || x.opt || x.pipe || x.clo) return -1;
            if (!strcmp(et, "Real")) asReal(&x);
            if (strcmp(x.t, et)) return -1;
            bputf(o, "%s = %s + [%s];", xs, xs, x.s);
            cx->forms |= CS_F_LIST;
            return o->ok ? 1 : -1;
        }
        if ((!strcmp(m, "sort") || !strcmp(m, "sort_unstable")) && !na) {
            if (!isNum(et) && strcmp(et, "Text")) return -1;
            bputf(o, "%s = sorted(%s);", xs, xs);
            cx->forms |= CS_F_SORT;
            return o->ok ? 1 : -1;
        }
        if ((!strcmp(m, "sort_by") || !strcmp(m, "sort_unstable_by")) && na == 1)
            return rustSortBy(cx, xs, t, from + 4, c, o) ? 1 : -1;
        if ((!strcmp(m, "sort_by_key") || !strcmp(m, "sort_unstable_by_key")) && na == 1) {
            XV f;
            if (!rustLambda(from + 4, c, &f) || f.ncp != 1) return -1;
            STy *T = findTy(cx, et);
            /* `|x| x.f`, `|x| std::cmp::Reverse(x.f)` */
            int b = f.cloFrom, e = f.cloTo;
            bool desc = false;
            if (tIs(b, "Reverse") || (tIs(b, "std") && tIs(b + 4, "Reverse"))) {
                b = tIs(b, "Reverse") ? b + 1 : b + 5;
                if (!tIs(b, "(") || closeOf(b) != e - 1) return -1;
                b++;
                e--;
                desc = true;
            }
            if (!T || e != b + 3 || !tIs(b, f.cp[0]) || !tIs(b + 1, ".")) return -1;
            char fld[48];
            tokText(b + 2, fld, sizeof(fld));
            const char *ft = fieldTy(T, fld);
            if (!ft || (!isNum(ft) && strcmp(ft, "Text"))) return -1;
            bputf(o, "%s = %s(%s, \"%s\");", xs, desc ? "sorted_by_desc" : "sorted_by", xs, fld);
            cx->forms |= CS_F_SORT;
            return o->ok ? 1 : -1;
        }
        if (!strcmp(m, "dedup") && !na) {
            /* only after a sort is it `unique`: `dedup` drops repeats next to each other */
            int pl = prevCode(cx, cx->line);
            if (!pl || !startsWith(cx->L[pl].a, cx->L[pl].b, xs)) return -1;
            const char *pa = cx->L[pl].a + strlen(xs);
            if (!startsWith(pa, cx->L[pl].b, ".sort")) return -1;
            bputf(o, "%s = unique(%s);", xs, xs);
            cx->forms |= CS_F_SORT;
            return o->ok ? 1 : -1;
        }
        if (!strcmp(m, "reverse") && !na) {
            bputf(o, "%s = reversed(%s);", xs, xs);
            return o->ok ? 1 : -1;
        }
        if (!strcmp(m, "clear") && !na) {
            bputf(o, "%s = [];", xs);
            return o->ok ? 1 : -1;
        }
        return -1;
    }
    if (!strcmp(t, "Text") && one && !strcmp(m, "push_str") && na == 1) {
        XV x;
        if (!xSub(cx, from + 4, c, &x) || strcmp(x.t, "Text") || x.opt || x.pipe) return -1;
        bputf(o, "%s = %s + %s;", xs, xs, x.s);
        return o->ok ? 1 : -1;
    }
    if (isMap(t)) {
        char vt[64];
        valOf(t, vt, sizeof(vt));
        cx->forms |= CS_F_MAP;
        if (one && !strcmp(m, "insert") && (na == 2 || (na == 1 && !strcmp(vt, "Bool")))) {
            int cm = na == 2 ? findTop(from + 4, c, ",") : c;
            XV k, v;
            if (!xSub(cx, from + 4, cm, &k) || strcmp(k.t, "Text") || k.opt || k.pipe) return -1;
            if (na == 1) {
                bputf(o, "%s[%s] = true;", xs, k.s);
                return o->ok ? 1 : -1;
            }
            if (!xSub(cx, cm + 1, c, &v) || v.opt || v.pipe || v.clo) return -1;
            if (!strcmp(vt, "Real")) asReal(&v);
            /* `m.insert(k, Vec::new());` */
            if (strcmp(v.t, vt) && !((isList(vt) && !strcmp(v.s, "[]")) || (isMap(vt) && !strcmp(v.s, "{}")))) return -1;
            bputf(o, "%s[%s] = %s;", xs, k.s, v.s);
            return o->ok ? 1 : -1;
        }
        if (one && !strcmp(m, "remove") && na == 1) {
            /* `m.remove(&k);` (JavaScript's `m.delete(k)`, round 1400) */
            XV k;
            int ka = tIs(from + 4, "&") ? from + 5 : from + 4;
            if (!xSub(cx, ka, c, &k) || strcmp(k.t, "Text") || k.opt || k.pipe) return -1;
            bputf(o, "remove(%s, %s);", xs, k.s);
            return o->ok ? 1 : -1;
        }
        if (!strcmp(m, "get_mut") && na == 1 && isMap(vt)) {
            /* `m.get_mut(&k).unwrap().insert(x);` of a map of sets (JavaScript's `m.get(k).add(x);`, round 1398) */
            char vv[64];
            valOf(vt, vv, sizeof(vv));
            XV k, x;
            int ka = tIs(from + 4, "&") ? from + 5 : from + 4;
            int q = c + 1;
            if (strcmp(vv, "Bool") || !xSub(cx, ka, c, &k) || strcmp(k.t, "Text") || k.opt || k.pipe) return -1;
            if (!tIs(q, ".") || !tIs(q + 1, "unwrap") || !tIs(q + 2, "(") || !tIs(q + 3, ")") || !tIs(q + 4, ".") ||
                !tIs(q + 5, "insert") || !tIs(q + 6, "(") || closeOf(q + 6) != to - 1)
                return -1;
            if (!xSub(cx, q + 7, to - 1, &x) || strcmp(x.t, "Text") || x.opt || x.pipe || x.clo) return -1;
            bputf(o, "%s[%s][%s] = true;", xs, k.s, x.s);
            return o->ok ? 1 : -1;
        }
        if (!strcmp(m, "get_mut") && na == 1 && isList(vt)) {
            /* `m.get_mut(&k).unwrap().push(x);` (TypeScript's `m.get(k)!.push(x);`) */
            XV k, x;
            int ka = tIs(from + 4, "&") ? from + 5 : from + 4;
            if (!xSub(cx, ka, c, &k) || strcmp(k.t, "Text") || k.opt || k.pipe) return -1;
            int q = c + 1;
            if (!tIs(q, ".") || !tIs(q + 1, "unwrap") || !tIs(q + 2, "(") || !tIs(q + 3, ")") || !tIs(q + 4, ".") ||
                !tIs(q + 5, "push") || !tIs(q + 6, "(") || closeOf(q + 6) != to - 1)
                return -1;
            char et[64];
            elemOf(vt, et, sizeof(et));
            if (!xSub(cx, q + 7, to - 1, &x) || x.opt || x.pipe || x.clo) return -1;
            if (!strcmp(et, "Real")) asReal(&x);
            if (strcmp(x.t, et)) return -1;
            bputf(o, "%s[%s] = %s[%s] + [%s];", xs, k.s, xs, k.s, x.s);
            cx->forms |= CS_F_GROUP;
            return o->ok ? 1 : -1;
        }
        if (!strcmp(m, "entry") && na == 1) {
            /* `m.entry(k).or_default().push(x)`, `.or_insert_with(Vec::new).push(x)`, `.or_insert(d);` */
            XV k;
            if (!xSub(cx, from + 4, c, &k) || strcmp(k.t, "Text") || k.opt || k.pipe) return -1;
            int q = c + 1;
            if (!tIs(q, ".") || !tIs(q + 2, "(")) return -1;
            int c2 = closeOf(q + 2);
            if (c2 < 0 || c2 >= to) return -1;
            bool dflt = tIs(q + 1, "or_default") && c2 == q + 3;
            bool with = tIs(q + 1, "or_insert_with");
            bool ins = tIs(q + 1, "or_insert");
            if (!dflt && !with && !ins) return -1;
            if (isList(vt) && tIs(c2 + 1, ".") && tIs(c2 + 2, "push") && tIs(c2 + 3, "(") && closeOf(c2 + 3) == to - 1) {
                XV x;
                char et[64];
                elemOf(vt, et, sizeof(et));
                STy *R = findTy(cx, et);
                if (R && R->tup && tIs(c2 + 4, "(") && closeOf(c2 + 4) == to - 2) {
                    /* `.push((student, score))` into a list of rows (round 1428) */
                    char row[1300];
                    if (!rustRowLit(cx, R, c2 + 4, to - 2, row, sizeof(row)) || !xset(&x, et, CS_P_ATOM, "%s", row)) return -1;
                } else if (!xSub(cx, c2 + 4, to - 1, &x) || x.opt || x.pipe || x.clo)
                    return -1;
                if (!strcmp(et, "Real")) asReal(&x);
                if (strcmp(x.t, et)) return -1;
                bputf(o, "if !has(%s, %s) { %s[%s] = []; } %s[%s] = %s[%s] + [%s];", xs, k.s, xs, k.s, xs, k.s, xs, k.s, x.s);
                cx->forms |= CS_F_GROUP;
                return o->ok ? 1 : -1;
            }
            if (ins && c2 + 1 == to) {
                XV d;
                if (!xSub(cx, q + 3, c2, &d) || d.opt || d.pipe) return -1;
                if (!strcmp(vt, "Real")) asReal(&d);
                if (strcmp(d.t, vt) && strcmp(d.s, "[]") && strcmp(d.s, "{}")) return -1;
                bputf(o, "if !has(%s, %s) { %s[%s] = %s; }", xs, k.s, xs, k.s, d.s);
                return o->ok ? 1 : -1;
            }
            return -1;
        }
        return -1;
    }
    return -1;
}

/* `*m.entry(k).or_insert(0.0) += x;` */
static int rustDerefAssign(SCx *cx, int from, int to, SBuf *o) {
    if (!tIs(from, "*")) return 0;
    int op = -1;
    static const char *const aops[] = { "+=", "-=", "*=", "=", NULL };
    for (int i = 0; aops[i] && op < 0; i++) op = findTop(from, to, aops[i]);
    if (op < 0) return -1;
    int k = from + 1;
    if (g_t[k].k != CS_K_ID || !tIs(k + 1, ".") || !tIs(k + 2, "entry") || !tIs(k + 3, "(")) return -1;
    int c = closeOf(k + 3);
    if (c < 0 || !tIs(c + 1, ".") || !tIs(c + 3, "(")) return -1;
    int c2 = closeOf(c + 3);
    if (c2 + 1 != op) return -1;
    char ms[48];
    tokText(k, ms, sizeof(ms));
    SVar *M = findVs(cx, ms);
    if (!M || !isMap(M->ty)) return -1;
    char vt[64];
    valOf(M->ty, vt, sizeof(vt));
    XV key, d, r;
    if (!xSub(cx, k + 4, c, &key) || strcmp(key.t, "Text") || key.opt || key.pipe) return -1;
    char zero[64];
    zeroOf(vt, zero, sizeof(zero));
    if (tIs(c + 2, "or_insert")) {
        if (!xSub(cx, c + 4, c2, &d) || d.opt || d.pipe) return -1;
        if (!strcmp(vt, "Real")) asReal(&d);
        if (strcmp(d.t, vt)) return -1;
        snprintf(zero, sizeof(zero), "%s", d.s);
    } else if (!(tIs(c + 2, "or_default") && c2 == c + 4))
        return -1;
    if (!xSub(cx, op + 1, to, &r) || r.opt || r.pipe || r.clo) return -1;
    if (!strcmp(vt, "Real")) asReal(&r);
    if (strcmp(r.t, vt) || !isNum(vt)) return -1;
    paren(&r, CS_P_MUL + 1);
    char ops[4];
    tokText(op, ops, sizeof(ops));
    if (!strcmp(ops, "=")) bputf(o, "%s[%s] = %s;", ms, key.s, r.s);
    else bputf(o, "%s[%s] = get(%s, %s, %s) %c %s;", ms, key.s, ms, key.s, zero, ops[0], r.s);
    cx->forms |= CS_F_MAP;
    return o->ok ? 1 : -1;
}

/* `Some(e)` or `None` as an `Option` function's value: its pair, `(e, true)` or `(0.0, false)` */
static bool rustOptVal(SCx *cx, int from, int to, SFn *F, char *out, size_t n) {
    char zero[64];
    zeroOf(F->ret, zero, sizeof(zero));
    if (tIs(from, "None") && to == from + 1) return snprintf(out, n, "(%s, false)", zero) < (int)n;
    if (!tIs(from, "Some") || !tIs(from + 1, "(") || closeOf(from + 1) != to - 1) return false;
    XV x;
    int sl = g_lim;
    g_lim = to;
    bool ok = xSub(cx, from, to, &x);
    g_lim = sl;
    if (!ok || x.opt || x.pipe || x.clo || x.nil) return false;
    if (!strcmp(F->ret, "Real")) asReal(&x);
    if (strcmp(x.t, F->ret)) return false;
    return snprintf(out, n, "(%s, true)", x.s) < (int)n;
}

/* an `Option` function's last expression: `Some(x)`, `None`, or an `if` whose branches are, as `ret`s */
static bool rustOptTail(SCx *cx, int from, int to, SFn *F, SBuf *o) {
    char v[900];
    cx->forms |= CS_F_OPT | CS_F_FUN;
    if (!tIs(from, "if")) {
        if (!rustOptVal(cx, from, to, F, v, sizeof(v))) return false;
        bputf(o, "ret %s;", v);
        return o->ok;
    }
    for (int k = from;;) {
        int ob = findTop(k + 1, to, "{");
        if (ob <= k + 1) return false;
        int cb = closeOf(ob);
        if (cb < 0 || cb + 2 >= to || !tIs(cb + 1, "else")) return false;
        char cond[900];
        int sl = g_lim;
        g_lim = ob;
        bool ok = xCond(cx, k + 1, ob, cond, sizeof(cond));
        g_lim = sl;
        if (!ok || !rustOptVal(cx, ob + 1, cb, F, v, sizeof(v))) return false;
        bputf(o, "if %s { ret %s; } else ", cond, v);
        if (tIs(cb + 2, "if")) {
            k = cb + 2;
            continue;
        }
        if (!tIs(cb + 2, "{") || closeOf(cb + 2) != to - 1 || !rustOptVal(cx, cb + 3, to - 1, F, v, sizeof(v))) return false;
        bputf(o, "{ ret %s; }", v);
        return o->ok;
    }
}

/* a Rust statement from from to to: 1 told, -1 not, 0 not Rust's own */
/* `if let Some(x) = e {`: the test, and x read as e's value until scopeEnd (or bound for the block: mark) */
static bool rustIfLet(SCx *cx, int s, int ob, int scope, int *mark, char *test, size_t tn) {
    if (!(tIs(s, "if") && tIs(s + 1, "let") && tIs(s + 2, "Some") && tIs(s + 3, "(") && g_t[s + 4].k == CS_K_ID &&
          tIs(s + 5, ")") && tIs(s + 6, "=") && ob > s + 7))
        return false;
    XV x;
    char nm[48];
    tokText(s + 4, nm, sizeof(nm));
    /* `if let Some(m) = median(&mut all)`: the call's pair is `(m, mOk)` */
    char sd[sizeof(cx->declName)];
    snprintf(sd, sizeof(sd), "%s", cx->declName);
    snprintf(cx->declName, sizeof(cx->declName), "%s", nm);
    int sl = g_lim;
    g_lim = ob;
    g_rsIfLet = true;
    bool ok = xSub(cx, s + 7, ob, &x);
    g_rsIfLet = false;
    g_lim = sl;
    snprintf(cx->declName, sizeof(cx->declName), "%s", sd);
    if (!ok || !x.opt || x.pk || !x.has[0] || x.pipe || x.clo || strlen(x.s) >= sizeof(((SVar *)0)->alias)) return false;
    snprintf(test, tn, "%s", x.has);
    if (mark) *mark = bindAlias(cx, nm, x.t, x.s);
    else {
        SVar *v = addVs(cx, nm, x.t, scope);
        if (!v) return false;
        snprintf(v->alias, sizeof(v->alias), "%s", x.s);
    }
    cx->forms |= CS_F_OPT;
    return true;
}

static bool tupTell(SCx *cx, int from, int to, const char *want, char *out, size_t on);

static int rustStmt(SCx *cx, int from, int to, SBuf *o) {
    if (tIs(from, "const") || tIs(from, "static")) return rustLet(cx, from, to, o) ? 1 : -1;
    if (tIs(from, "if") && tIs(from + 1, "let")) {
        int ob = findTop(from + 1, to, "{");
        int cb = ob > 0 ? closeOf(ob) : -1;
        if (cb < 0 || cb >= to) return -1;
        char test[400];
        int mark;
        if (!rustIfLet(cx, from, ob, 0, &mark, test, sizeof(test))) return -1;
        bputf(o, "if %s ", test);
        bool ok = xBlock(cx, ob, NULL, o);
        dropAliases(cx, mark);
        if (!ok) return -1;
        int k = cb + 1;
        if (k < to && tIs(k, "else")) {
            if (!tIs(k + 1, "{") || closeOf(k + 1) != to - 1) return -1;
            bput(o, " else ");
            if (!xBlock(cx, k + 1, NULL, o)) return -1;
        } else if (k != to)
            return -1;
        cx->forms |= CS_F_BLOCK;
        return o->ok ? 1 : -1;
    }
    if (!tIs(to, ";") && rustTail(cx, to)) {
        /* `t` and `match s { ... }` as the function's value are `ret t;` and a chain of `ret`s */
        const char *rt = cx->f[cx->curFn].ret;
        if (cx->f[cx->curFn].opt) return rustOptTail(cx, from, to, &cx->f[cx->curFn], o) ? 1 : -1;
        if (tIs(from, "match")) return rustMatch(cx, from, to, "ret %s;", rt, NULL, 0, o) ? 1 : -1;
        if (tIs(from, "for") || tIs(from, "while") || tIs(from, "loop") || tIs(from, "let") || tIs(from, "return"))
            return -1;
        XV x;
        if (!xSub(cx, from, to, &x) || x.opt || x.clo || x.rng) return -1;
        if (x.tup) {
            /* `(lo, hi)` as the value of a function that gives a pair */
            char tv[700];
            if (!tupTell(cx, x.tupFrom, x.tupTo, rt, tv, sizeof(tv))) return -1;
            bputf(o, "ret %s;", tv);
            cx->forms |= CS_F_FUN;
            return o->ok ? 1 : -1;
        }
        if (x.pipe && !settle(cx, &x, "items")) return -1;
        if (!strcmp(rt, "Real")) asReal(&x);
        if (strcmp(x.t, rt)) return -1;
        bputf(o, "ret %s;", x.s);
        cx->forms |= CS_F_FUN;
        return o->ok ? 1 : -1;
    }
    if (tIs(from, "let")) return rustLet(cx, from, to, o) ? 1 : -1;
    /* a macro, `println!(...)`; `if !c {` is not one */
    if (g_t[from].k == CS_K_ID && tIs(from + 1, "!") && !tIs(from, "if") && !tIs(from, "while") && !tIs(from, "return")) {
        if (tIs(from, "println") || tIs(from, "print")) return rustPrint(cx, from, to, o) ? 1 : -1;
        return -1;
    }
    if (tIs(from, "*")) return rustDerefAssign(cx, from, to, o);
    if (tIs(from, "if")) {
        if (tIs(from + 1, "let")) return -1;
        int ob = findTop(from + 1, to, "{");
        if (ob <= from + 1) return -1;
        int cb = closeOf(ob);
        if (cb < 0 || cb >= to) return -1;
        char cond[900];
        int sl = g_lim;
        g_lim = ob;
        bool ok = xCond(cx, from + 1, ob, cond, sizeof(cond));
        g_lim = sl;
        if (!ok) return -1;
        bputf(o, "if %s ", cond);
        if (!xBlock(cx, ob, NULL, o)) return -1;
        int k = cb + 1;
        if (k < to && tIs(k, "else")) {
            bput(o, " else ");
            if (tIs(k + 1, "if")) return rustStmt(cx, k + 1, to, o);
            if (!tIs(k + 1, "{") || closeOf(k + 1) != to - 1) return -1;
            if (!xBlock(cx, k + 1, NULL, o)) return -1;
        } else if (k != to)
            return -1;
        cx->forms |= CS_F_BLOCK;
        return o->ok ? 1 : -1;
    }
    if (tIs(from, "for") || tIs(from, "while") || tIs(from, "loop")) {
        int ob = tIs(from, "loop") ? from + 1 : findTop(from + 1, to, "{");
        if (ob < 0 || !tIs(ob, "{") || closeOf(ob) != to - 1) return -1;
        char head[1500];
        SBuf h;
        binit(&h, head, sizeof(head));
        if (tIs(from, "for")) {
            if (!rustForHead(cx, from, ob, cx->line, &h)) return -1;
        } else if (tIs(from, "loop"))
            bput(&h, "while true {");
        else {
            char cond[900];
            int sl = g_lim;
            g_lim = ob;
            bool ok = xCond(cx, from + 1, ob, cond, sizeof(cond));
            g_lim = sl;
            if (!ok) return -1;
            bputf(&h, "while %s {", cond);
        }
        if (!h.ok) return -1;
        h.u--;
        h.s[h.u] = '\0';
        bput(o, head);
        cx->forms |= CS_F_BLOCK;
        return xBlock(cx, ob, NULL, o) ? 1 : -1;
    }
    if (tIs(from, "match")) {
        int e = to;
        return rustMatch(cx, from, e, NULL, NULL, NULL, 0, o) ? 1 : -1;
    }
    int r = rustCallStmt(cx, from, to, o);
    if (r) return r;
    return 0;
}

/* a line already in Aether's words, in a Rust draft: Aether's first word and nothing of Rust's */
static bool rustAethLine(SLine *L) {
    static const char *const kw[] = { "let", "loop", "fn", "fx", "ret", "type", "if", "while", "}", NULL };
    bool first = false;
    for (int i = 0; kw[i] && !first; i++)
        if (startsWord(L->a, L->b, kw[i]) || (kw[i][0] == '}' && *L->a == '}')) first = true;
    /* or a whole assignment on its line, `reqs = reqs + [new Request { ... }];` */
    bool asg = !first && L->b > L->a && L->b[-1] == ';' && isalpha((unsigned char)*L->a);
    if (!first && !asg) return false;
    if (!lexRange(L->a, L->b) || !g_nt) return false;
    if (asg && !(g_t[0].k == CS_K_ID && (tIs(1, "=") || tIs(1, "+=") || tIs(1, "-=") || tIs(1, "*=")))) return false;
    if (tIs(0, "loop") && tIs(1, "{")) return false;
    if (tIs(0, "fn") && findTop(0, g_nt, "->") < 0) return false;
    if (tIs(0, "let") && g_t[1].k == CS_K_ID && !tIs(2, ":")) return false;
    static const char *const ids[] = { "mut", "match", "impl", "struct", "use", "pub", "Some", "None", "Ok", "Err",
                                       "self", "Self", "as", "for", "move", "f64", "f32", "i32", "i64", "u32", "u64",
                                       "usize", "isize", "u8", "String", "str", "bool", "char", "Vec", "HashMap",
                                       "BTreeMap", "HashSet", "Option", "return", NULL };
    /* `return` too: `if c { return false; }` is Rust's still (a model tester's round 1392) */
    for (int i = 0; i < g_nt; i++) {
        if (g_t[i].k == CS_K_ID)
            for (int k = 0; ids[k]; k++)
                if (tIs(i, ids[k]) && !(!strcmp(ids[k], "move") && !tIs(i + 1, "|") && !tIs(i + 1, "||"))) return false;
        if (g_t[i].k == CS_K_STR && g_t[i].chr) return false;
        if (tIs(i, "::") || tIs(i, "&") || tIs(i, "|") || tIs(i, "=>") || tIs(i, "?") || tIs(i, "..=")) return false;
        if (tIs(i, "!") && i > 0 && g_t[i - 1].k == CS_K_ID && !tIs(i - 1, "if") && !tIs(i - 1, "while") &&
            !tIs(i - 1, "ret") && !tIs(i - 1, "return"))
            return false;
        /* a struct literal, `= T { a: 1 }` */
        if (g_t[i].k == CS_K_ID && isupper((unsigned char)*g_t[i].a) && tIs(i + 1, "{") && i > 0 &&
            (tIs(i - 1, "=") || tIs(i - 1, "(") || tIs(i - 1, ",") || tIs(i - 1, "[")))
            return false;
        if (tIs(i, ".") && i + 2 < g_nt && (g_t[i + 1].k == CS_K_NUM || (g_t[i + 1].k == CS_K_ID && tIs(i + 2, "("))))
            return false;
        if (tIs(i, "*") && (i == 0 || tIs(i - 1, "{") || tIs(i - 1, ";"))) return false;
    }
    return true;
}

/* a Rust line of its own: `use`, `#[derive(...)]`; CS_R_DEL, or -1 */
static int rustLine(SCx *cx, int l, char *why, size_t wn) {
    SLine *L = &cx->L[l];
    if (g_go && (startsWord(L->a, L->b, "package") || startsWord(L->a, L->b, "import"))) {
        bool imp = startsWord(L->a, L->b, "import");
        snprintf(why, wn, "%s", imp ? "Aether's builtins need no `import`" : "a program is one file, with no `package` line");
        cx->forms |= imp ? CS_F_IMPORT : CS_F_WRAP;
        return CS_R_DEL;
    }
    if (startsWord(L->a, L->b, "use") && L->b[-1] == ';' && !hasText(L->a, L->b, "\"")) {
        snprintf(why, wn, "Aether's builtins need no `use` (`use \"name\";` is for a module file of your own)");
        cx->forms |= CS_F_IMPORT;
        return CS_R_DEL;
    }
    if (startsWith(L->a, L->b, "#[") || startsWith(L->a, L->b, "#![")) {
        snprintf(why, wn, "Aether's types need no `#[derive(...)]`");
        cx->forms |= CS_F_TYPE;
        return CS_R_DEL;
    }
    return -1;
}

/* `struct T { a: String, n: i32 }` from k (the `struct`): its type */
static int rustReadStruct(SCx *cx, int k, int to, STy **out) {
    *out = NULL;
    int q = k + 1;
    if (!tIs(k, "struct") || q >= to || g_t[q].k != CS_K_ID || !tIs(q + 1, "{")) return 0;
    int cb = closeOf(q + 1);
    if (cb < 0 || cb > to) return 0;
    char nm[48];
    tokText(q, nm, sizeof(nm));
    STy tmp;
    memset(&tmp, 0, sizeof(tmp));
    snprintf(tmp.name, sizeof(tmp.name), "%s", nm);
    STy *prev = findTy(cx, nm);
    if (!prev && cx->nty < 24) {
        /* named first, so that a field may be of the type itself */
        prev = &cx->ty[cx->nty++];
        *prev = tmp;
    }
    if (!prev) return 0;
    for (int i = q + 2; i < cb;) {
        int e = findTop(i, cb, ",");
        if (e < 0) e = cb;
        if (e == i) break;
        int f = i;
        if (tIs(f, "pub")) f++;
        if (g_t[f].k != CS_K_ID || !tIs(f + 1, ":") || f + 2 >= e || tmp.nf >= 16) return 0;
        tokText(f, tmp.fn[tmp.nf], sizeof(tmp.fn[0]));
        if (!swType(cx, g_t[f + 2].a, g_t[e - 1].b, tmp.ft[tmp.nf], sizeof(tmp.ft[0]))) return 0;
        tmp.nf++;
        i = e + 1;
    }
    if (!tmp.nf) return 0;
    *prev = tmp;
    *out = prev;
    return 1;
}

/* a Rust function's head from k: `fn name(a: &str, b: f64) -> bool {`; its name's token and `)` */
static bool rustFnHead(int k, int *nmTok, int *cp) {
    if (!tIs(k, "fn") || g_t[k + 1].k != CS_K_ID || !tIs(k + 2, "(")) return false;
    int c = closeOf(k + 2);
    if (c < 0) return false;
    int q = c + 1;
    if (tIs(q, "->"))
        while (q < g_nt && !tIs(q, "{")) q++;
    /* the head ends its line, or the body closes it: `fn f(x: i32) -> i32 { x * 2 }` (xMethod tells it whole) */
    if (!tIs(q, "{") || (q != g_nt - 1 && closeOf(q) != g_nt - 1)) return false;
    *nmTok = k + 1;
    *cp = c;
    return true;
}

/* its parameters and its type into F */
static bool rustReadFn(SCx *cx, SFn *F, int nt, int cp) {
    int i0 = nt + 2;
    if (tIs(i0, "&") && tIs(i0 + 1, "mut")) return false; /* a method that changes its owner is not told */
    if (tIs(i0, "mut") && tIs(i0 + 1, "self")) return false;
    if ((tIs(i0, "&") && tIs(i0 + 1, "self")) || tIs(i0, "self")) {
        /* `&self` is the owner, the function's first parameter */
        if (!F->owner[0]) return false;
        i0 += tIs(i0, "&") ? 2 : 1;
        if (i0 < cp && !tIs(i0, ",")) return false;
        if (i0 < cp) i0++;
        F->self = true;
        lowFirst(F->owner, F->pn[0], sizeof(F->pn[0]));
        /* an enum's value is its case's text */
        snprintf(F->pt[0], sizeof(F->pt[0]), "%s", findEnum(cx, F->owner) ? "Text" : F->owner);
        F->np = 1;
    }
    for (int i = i0; i < cp;) {
        int e = findTop(i, cp, ",");
        if (e < 0) e = cp;
        if (e == i) break;
        int p = i;
        if (tIs(p, "mut")) p++;
        if (g_t[p].k != CS_K_ID || !tIs(p + 1, ":") || p + 2 >= e || F->np >= 8 || isKeyword(p)) return false;
        tokText(p, F->pn[F->np], sizeof(F->pn[0]));
        if (!swType(cx, g_t[p + 2].a, g_t[e - 1].b, F->pt[F->np], sizeof(F->pt[0]))) return false;
        F->np++;
        i = e + 1;
    }
    int q = cp + 1;
    F->ret[0] = '\0';
    if (tIs(q, "->")) {
        int ob = q + 1;
        while (ob < g_nt && !tIs(ob, "{")) ob++;
        if (tIs(q + 1, "Option") && tIs(q + 2, "<") && tIs(ob - 1, ">") && ob - 1 > q + 3) {
            /* `-> Option<f64>` gives a pair, `(Real, Bool)`: the value and a `Bool` that says it is there */
            if (!swType(cx, g_t[q + 3].a, g_t[ob - 2].b, F->ret, sizeof(F->ret))) return false;
            F->opt = true;
        } else if (tIs(q + 1, "(") && closeOf(q + 1) == ob - 1) {
            /* `-> (i64, i64)`: Aether's pair, `(Int, Int)` (a model tester's Go series, walked ahead of round 1432) */
            SBuf rb;
            binit(&rb, F->ret, sizeof(F->ret));
            bput(&rb, "(");
            int n = 0;
            for (int i = q + 2; i < ob - 1; n++) {
                int e = findTop(i, ob - 1, ",");
                if (e < 0) e = ob - 1;
                char pt[64];
                if (e == i || n >= 4 || !swType(cx, g_t[i].a, g_t[e - 1].b, pt, sizeof(pt)) || isMap(pt)) return false;
                bputf(&rb, "%s%s", n ? ", " : "", pt);
                i = e + 1;
            }
            bput(&rb, ")");
            if (n < 2 || !rb.ok) return false;
        } else if (ob == q + 1 || !swType(cx, g_t[q + 1].a, g_t[ob - 1].b, F->ret, sizeof(F->ret)))
            return false;
    }
    if (F->self)
        for (int p = 1; p < F->np; p++)
            if (!strcmp(F->pn[p], F->pn[0])) snprintf(F->pn[0] + strlen(F->pn[0]), sizeof(F->pn[0]) - strlen(F->pn[0]), "Self");
    return true;
}

/* an `impl T {` line's T, or "" */
static void rustImplOf(SLine *L, char *o, size_t n) {
    o[0] = '\0';
    const char *a = afterMods(L->a, L->b);
    if (!startsWord(a, L->b, "impl") || !lexRange(a, L->b)) return;
    if (g_nt == 3 && g_t[1].k == CS_K_ID && tIs(2, "{")) tokText(1, o, n);
}

/* `fn total(&self) -> f64 {` in `impl Item`: `itemTotal`; `fn new(...)` is `newItem` */
static void rustMethodName(const char *owner, const char *m, char *o, size_t n) {
    if (!strcmp(m, "new")) {
        snprintf(o, n, "new%s", owner);
        return;
    }
    char lo[48];
    lowFirst(owner, lo, sizeof(lo));
    SBuf b;
    binit(&b, o, n);
    bput(&b, lo);
    bool up = true;
    for (const char *c = m; *c; c++) {
        if (*c == '_') {
            up = true;
            continue;
        }
        char ch = up ? (char)toupper((unsigned char)*c) : *c;
        bputn(&b, &ch, 1);
        up = false;
    }
}
/* ---- statements ---- */

static bool xStmt(SCx *cx, int from, int to, SBuf *o);
static bool xSwitchExpr(SCx *cx, int from, int to, const char *put, const char *want, char *ty, size_t tn, SBuf *o);

/* the end of the C# statement at k (past its `;`, its block, or its `if`'s `else`), or -1 */
static int csStmtEnd(int k, int to) {
    if (k >= to) return -1;
    if (g_rust) {
        int re = rustStmtEnd(k, to);
        if (re != -2) return re;
    }
    if (tIs(k, "{") || (tIs(k, "fx") && tIs(k + 1, "{"))) {
        /* a block, or Aether's `fx { ... }` */
        int c = closeOf(tIs(k, "fx") ? k + 1 : k);
        return c < 0 || c >= to ? -1 : c + 1;
    }
    if (tIs(k, "if") || tIs(k, "foreach") || tIs(k, "for") || tIs(k, "while") || tIs(k, "switch")) {
        if (!tIs(k + 1, "(")) return -1;
        int cp = closeOf(k + 1);
        if (cp < 0 || cp >= to) return -1;
        if (tIs(k, "switch")) {
            if (!tIs(cp + 1, "{")) return -1;
            int c = closeOf(cp + 1);
            return c < 0 || c >= to ? -1 : c + 1;
        }
        int e = csStmtEnd(cp + 1, to);
        if (e < 0) return -1;
        if (tIs(k, "if") && e < to && tIs(e, "else")) return csStmtEnd(e + 1, to);
        return e;
    }
    int d = 0;
    for (int q = k; q < to; q++) {
        if (isOpen(q)) d++;
        else if (isClose(q)) d--;
        if (d < 0) return -1;
        if (d == 0 && tIs(q, ";")) return q + 1;
    }
    return to;
}

/* statements from `from` to `to` */
static bool xStmts(SCx *cx, int from, int to, SBuf *o) {
    int i = from, n = 0;
    while (i < to) {
        if (tIs(i, ";")) {
            i++;
            continue;
        }
        int e = csStmtEnd(i, to);
        if (e <= i) return false;
        if (n++) bput(o, " ");
        if (!xStmt(cx, i, e, o)) return false;
        i = e;
    }
    return o->ok;
}

/* `{ ... }` at open: its statements, in braces */
static bool xBlock(SCx *cx, int open, const char *binds, SBuf *o) {
    int close = closeOf(open);
    if (close < 0) return false;
    char in[1500];
    SBuf b;
    binit(&b, in, sizeof(in));
    if (!xStmts(cx, open + 1, close, &b)) return false;
    if (in[0] || (binds && *binds)) bputf(o, "{ %s%s%s }", binds ? binds : "", binds && *binds && in[0] ? " " : "", in);
    else bput(o, "{ }");
    return o->ok;
}

/* a body from k to e: a block, or one statement in braces */
static bool xBody(SCx *cx, int k, int e, const char *binds, SBuf *o) {
    if (tIs(k, "{") && closeOf(k) == e - 1) return xBlock(cx, k, binds, o);
    char in[1500];
    SBuf b;
    binit(&b, in, sizeof(in));
    if (!xStmts(cx, k, e, &b)) return false;
    bputf(o, "{ %s%s%s }", binds ? binds : "", binds && *binds ? " " : "", in);
    return o->ok;
}

/* A part of a condition added statements before the line (a `TryParse`), but C# reaches that part only
 * when the parts before it let it: those statements run in an `if` on what the parts before give. */
static bool orderPre(SCx *cx, size_t pl, SBuf *c, bool orJoin) {
    char added[1000];
    snprintf(added, sizeof(added), "%s", cx->pre + pl);
    char hoist[1000] = "", inner[1000] = "";
    SBuf hb, ib;
    binit(&hb, hoist, sizeof(hoist));
    binit(&ib, inner, sizeof(inner));
    /* each statement: a `let (A, B) = e;`, a `let A: T = e;`, or another kept as it is */
    const char *p = added;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        const char *e = p;
        int d = 0;
        bool str = false;
        for (; *e; e++) {
            if (*e == '"' && (e == p || e[-1] != '\\')) str = !str;
            if (str) continue;
            if (*e == '{') d++;
            else if (*e == '}') {
                if (--d == 0 && (e[1] == ' ' || !e[1]) && strncmp(p, "let ", 4)) {
                    e++;
                    break;
                }
            } else if (*e == ';' && d == 0) {
                e++;
                break;
            }
        }
        char st[700];
        snprintf(st, sizeof(st), "%.*s", (int)(e - p), p);
        p = e;
        if (!strncmp(st, "let (", 5)) {
            char A[48], B[48], ty[64], zero[64], rest[600];
            const char *cm = strchr(st + 5, ',');
            const char *cp = cm ? strchr(cm, ')') : NULL;
            if (!cm || !cp || strncmp(cp, ") = ", 4)) return false;
            snprintf(A, sizeof(A), "%.*s", (int)(cm - (st + 5)), st + 5);
            const char *bs = cm + 1;
            while (*bs == ' ') bs++;
            snprintf(B, sizeof(B), "%.*s", (int)(cp - bs), bs);
            snprintf(rest, sizeof(rest), "%s", cp + 4);
            size_t rl = strlen(rest);
            if (rl && rest[rl - 1] == ';') rest[--rl] = '\0';
            if (!strncmp(rest, "try_parse_int(", 14)) snprintf(ty, sizeof(ty), "Int");
            else if (!strncmp(rest, "try_parse_real(", 15)) snprintf(ty, sizeof(ty), "Real");
            else {
                const char *lp = strchr(rest, '(');
                char fnm[48];
                if (!lp || lp - rest >= (long)sizeof(fnm)) return false;
                snprintf(fnm, sizeof(fnm), "%.*s", (int)(lp - rest), rest);
                SFn *F = findFn(cx, fnm);
                if (!F || !F->opt) return false;
                snprintf(ty, sizeof(ty), "%s", F->ret);
            }
            char a2[48], b2[48], t[64];
            snprintf(t, sizeof(t), "%sTry", A);
            freshName(cx, t, a2, sizeof(a2));
            snprintf(t, sizeof(t), "%sTryOk", A);
            freshName(cx, t, b2, sizeof(b2));
            zeroOf(ty, zero, sizeof(zero));
            bputf(&hb, "let %s: %s = %s; let %s: Bool = false; ", A, ty, zero, B);
            bputf(&ib, "let (%s, %s) = %s; %s = %s; %s = %s; ", a2, b2, rest, A, a2, B, b2);
        } else if (!strncmp(st, "let ", 4) && strchr(st, ':') && strstr(st, " = ")) {
            const char *col = strchr(st, ':'), *eq = strstr(st, " = ");
            if (eq < col) return false;
            char nm[48], ty[64], zero[64];
            snprintf(nm, sizeof(nm), "%.*s", (int)(col - (st + 4)), st + 4);
            const char *ta = col + 1;
            while (*ta == ' ') ta++;
            snprintf(ty, sizeof(ty), "%.*s", (int)(eq - ta), ta);
            zeroOf(ty, zero, sizeof(zero));
            bputf(&hb, "let %s: %s = %s; ", nm, ty, zero);
            bputf(&ib, "%s = %s ", nm, eq + 3);
        } else if (!strncmp(st, "type ", 5)) bputf(&hb, "%s ", st);
        else bputf(&ib, "%s ", st);
    }
    if (!hb.ok || !ib.ok) return false;
    char ok[48];
    freshName(cx, "earlier", ok, sizeof(ok));
    size_t il = strlen(inner);
    while (il && inner[il - 1] == ' ') inner[--il] = '\0';
    cx->pre[pl] = '\0';
    if (!preAdd(cx, "let %s: Bool = %s; %sif %s%s { %s }", ok, c->s, hoist, orJoin ? "!" : "", ok, inner)) return false;
    addVs(cx, ok, "Bool", scopeEnd(cx, cx->line));
    c->u = 0;
    c->s[0] = '\0';
    bput(c, ok);
    return c->ok;
}

/* a condition from..to (inside its parentheses): its parts joined by `||` or `&&` */
static bool xCond(SCx *cx, int from, int to, char *cond, size_t cn) {
    SBuf c;
    binit(&c, cond, cn);
    const char *join = findTop(from, to, "||") >= 0 ? "||" : findTop(from, to, "&&") >= 0 ? "&&" : NULL;
    if (!join) {
        XV x;
        if (!xSub(cx, from, to, &x) || strcmp(x.t, "Bool") || x.opt || x.pipe) return false;
        bput(&c, x.s);
        return c.ok;
    }
    int i = from, n = 0;
    while (i < to) {
        int e = findTop(i, to, join);
        if (e < 0) e = to;
        size_t pl = strlen(cx->pre);
        XV x;
        if (!xSub(cx, i, e, &x) || strcmp(x.t, "Bool") || x.opt || x.pipe) return false;
        if (n && strlen(cx->pre) > pl && !orderPre(cx, pl, &c, join[0] == '|')) return false;
        if (n++) bputf(&c, " %s ", join);
        paren(&x, join[0] == '|' ? CS_P_OR + 1 : CS_P_AND + 1);
        bput(&c, x.s);
        i = e + 1;
    }
    return c.ok;
}

/* `if (c) stmt` or `if (c) { ... } else ...` */
/* the body from k to e leaves the block: its last statement is `continue`, `break` or `return` */
static bool csLeaves(int k, int e) {
    if (tIs(k, "{")) {
        if (closeOf(k) != e - 1) return false;
        k++;
        e--;
    }
    if (e <= k || !tIs(e - 1, ";")) return false;
    int s = k;
    for (int i = k; i < e - 1; i++) {
        if (isOpen(i)) {
            int c = closeOf(i);
            if (c < 0 || c >= e) return false;
            i = c;
        } else if (tIs(i, ";")) s = i + 1;
    }
    return tIs(s, "continue") || tIs(s, "break") || tIs(s, "return");
}

static bool xIf(SCx *cx, int from, int to, SBuf *o) {
    if (!tIs(from + 1, "(")) return false;
    int cp = closeOf(from + 1);
    if (cp < 0 || cp + 1 >= to) return false;
    char cond[900];
    int sl = g_lim;
    g_lim = cp;
    bool ok = xCond(cx, from + 2, cp, cond, sizeof(cond));
    g_lim = sl;
    if (!ok) return false;
    bputf(o, "if %s ", cond);
    int k = cp + 1;
    /* the body: a block, or one statement (an inner `if` keeps its own `else`) */
    int bodyEnd = csStmtEnd(k, to);
    if (bodyEnd < 0) return false;
    if (!xBody(cx, k, bodyEnd, NULL, o)) return false;
    k = bodyEnd;
    if (k < to && tIs(k, "else")) {
        bput(o, " else ");
        if (tIs(k + 1, "if")) return xIf(cx, k + 1, to, o);
        if (!xBody(cx, k + 1, to, NULL, o)) return false;
        k = to;
    } else if (k == to && !g_rust && !g_go && !g_ts && cp == from + 5 && g_t[from + 2].k == CS_K_ID &&
               tIs(from + 3, "==") && tIs(from + 4, "null") && csLeaves(cp + 1, bodyEnd)) {
        /* `if (e == null) { skipped++; continue; }`: after it `e` is there, as C# sees it (round 1418) */
        char nm[48];
        tokText(from + 2, nm, sizeof(nm));
        SVar *nv = findVs(cx, nm);
        if (nv && nv->has[0] && !nv->alias[0]) nv->has[0] = '\0';
    }
    cx->forms |= CS_F_BLOCK;
    return k == to && o->ok;
}

/* `Console.WriteLine(a)`, `Console.Write($"...{x:F2}")`, `Console.WriteLine("{0}: {1}", a, b)` */
static bool xPrintAt(SCx *cx, int open, int to, bool nl, SBuf *o);

static bool xPrint(SCx *cx, int from, int to, SBuf *o) { return xPrintAt(cx, from + 3, to, tIs(from + 2, "WriteLine"), o); }

/* Java's `System.out.println(x)`, `print(x)`, `printf("%s: %.2f%n", a, b)` from from */
static bool xJavaPrint(SCx *cx, int from, int to, SBuf *o) {
    int open = from + 5;
    if (!tIs(open, "(") || closeOf(open) != to - 1) return false;
    if (tIs(from + 4, "println") || tIs(from + 4, "print")) {
        if (tIs(from + 4, "print") && open + 1 == to - 1) return false;
        return xPrintAt(cx, open, to, tIs(from + 4, "println"), o);
    }
    if (!tIs(from + 4, "printf") && !tIs(from + 4, "format")) return false;
    XArg *a = (XArg *)calloc(8, sizeof(XArg));
    if (!a) return false;
    int na = xArgs(cx, open, a, 8);
    bool ok = false, nl = false;
    char s[1300];
    if (na >= 1 && a[0].v.s[0] == '"' && !strcmp(a[0].v.t, "Text") && fmtPieces(a[0].v.s, a + 1, na - 1, true, s, sizeof(s), &nl)) {
        bputf(o, "fx { %s(%s); }", nl ? "println" : "print", s);
        cx->forms |= CS_F_PRINT | CS_F_FMT;
        ok = o->ok;
    }
    free(a);
    return ok;
}

static bool xPrintAt(SCx *cx, int open, int to, bool nl, SBuf *o) {
    if (!tIs(open, "(") || closeOf(open) != to - 1) return false;
    int close = to - 1;
    char args[1300];
    SBuf b;
    binit(&b, args, sizeof(args));
    if (open + 1 == close) bput(&b, "\"\"");
    else if (findTop(open + 1, close, ",") > 0) {
        /* a composite format */
        if (g_t[open + 1].k != CS_K_STR || g_t[open + 1].interp || !tIs(open + 2, ",")) return false;
        XArg *a = (XArg *)calloc(8, sizeof(XArg));
        if (!a) return false;
        int na = 0, i = open + 3;
        bool good = true;
        while (good && i < close) {
            int e = findTop(i, close, ",");
            if (e < 0) e = close;
            if (na >= 8 || !xSub(cx, i, e, &a[na].v)) good = false;
            else if (a[na].v.pipe && !settle(cx, &a[na].v, "items")) good = false;
            na++;
            i = e + 1;
        }
        good = good && composite(cx, open + 1, a, na, args, sizeof(args));
        free(a);
        if (!good) return false;
        cx->forms |= CS_F_FMT;
    } else if (open + 2 == close && g_t[open + 1].k == CS_K_STR && g_t[open + 1].interp) {
        XV x;
        if (!xInterp(cx, open + 1, &x, true)) return false;
        bput(&b, x.s);
    } else {
        /* `"a: " + n + ...`: println's pieces, when the first is a text */
        int plus = findTop(open + 1, close, "+");
        bool done = false;
        if (plus > 0) {
            XV f;
            size_t pl = strlen(cx->pre);
            int nv0 = cx->nv;
            if (xSub(cx, open + 1, plus, &f) && !strcmp(f.t, "Text") && !f.pipe && !f.opt) {
                SBuf pb;
                char pieces[1300];
                binit(&pb, pieces, sizeof(pieces));
                int i = open + 1, n = 0;
                bool good = true;
                while (good && i < close) {
                    int e = findTop(i, close, "+");
                    if (e < 0) e = close;
                    XV x;
                    if (!xSub(cx, i, e, &x) || x.opt || x.clo || (x.pipe && !settle(cx, &x, "items"))) good = false;
                    else {
                        if (x.pr == CS_P_TERN) paren(&x, CS_P_ATOM);
                        bputf(&pb, "%s%s", n++ ? ", " : "", x.s);
                    }
                    i = e + 1;
                }
                if (good && pb.ok) {
                    bput(&b, pieces);
                    done = true;
                }
            }
            if (!done) {
                cx->pre[pl] = '\0';
                cx->nv = nv0;
            }
        }
        if (!done) {
            XV x;
            if (!xSub(cx, open + 1, close, &x) || x.opt || x.clo || x.tup || x.rng) return false;
            if (x.pipe && !settle(cx, &x, "items")) return false;
            if (x.pr == CS_P_TERN) paren(&x, CS_P_ATOM);
            bput(&b, x.s);
        }
    }
    if (!b.ok) return false;
    bputf(o, "fx { %s(%s); }", nl ? "println" : "print", args);
    cx->forms |= CS_F_PRINT;
    return o->ok;
}

/* one declared name: `name` at nm, its value from eq + 1 to to (eq < 0: none); ty may be empty (`var`) */
static bool declOne(SCx *cx, int nmTok, int eq, int to, const char *declTy, bool optional, SBuf *o) {
    char nm[48], ty[64];
    tokText(nmTok, nm, sizeof(nm));
    snprintf(ty, sizeof(ty), "%s", declTy);
    snprintf(cx->declName, sizeof(cx->declName), "%s", nm);
    snprintf(cx->declTy, sizeof(cx->declTy), "%s", ty);
    XV x;
    bool have = false;
    bool isSet = g_swSet;
    if (eq > 0 && !optional && (findTop(eq + 1, to, "switch") > eq + 1 || (g_java && tIs(eq + 1, "switch")))) {
        /* `var g = avg switch { ... };`: a zero value, then the chain sets it */
        char put[80], chain[1300], st[64];
        snprintf(put, sizeof(put), "%s = %%s;", nm);
        SBuf c;
        binit(&c, chain, sizeof(chain));
        if (!xSwitchExpr(cx, eq + 1, to, put, ty[0] ? ty : NULL, st, sizeof(st), &c) || !c.ok) return false;
        if (!ty[0]) snprintf(ty, sizeof(ty), "%s", st);
        char zero[64];
        zeroOf(ty, zero, sizeof(zero));
        bputf(o, "let %s: %s = %s; %s", nm, ty, zero, chain);
        addVs(cx, nm, ty, scopeEnd(cx, cx->line));
        cx->forms |= CS_F_DECL;
        return o->ok;
    }
    if (eq > 0 && tIs(eq + 1, "{") && closeOf(eq + 1) == to - 1 && isList(ty)) {
        /* `string[] xs = { "a", "b" };` */
        if (!initList(cx, eq + 1, ty, &x)) return false;
        have = true;
    } else if (eq > 0) {
        if (!xSub(cx, eq + 1, to, &x)) return false;
        have = true;
        /* a Rust `Result` of a `parse()` is nothing Aether has: only its `unwrap` and `unwrap_or` are told */
        if (x.clo || x.pk) return false;
    }
    cx->forms |= CS_F_DECL;
    if (have && x.ins && isMap(x.t))
        /* the order a later draft cannot see in `Map[Text, T]` (round 1375) */
        snprintf(cx->tail, sizeof(cx->tail), "// a %s: keys(%s) keeps the order they came in",
                 isSet && !strcmp(x.t, "Map[Text, Bool]") ? "LinkedHashSet" : "LinkedHashMap", nm);
    if (have && x.done) {
        /* the statements before it declare the name */
        if (strcmp(ty, x.t)) return false;
        SVar *dv = addVs(cx, nm, ty, scopeEnd(cx, cx->line));
        if (dv) {
            dv->tree = x.tree;
            dv->ins = x.ins || (g_ts && isMap(dv->ty));
        }
        return o->ok;
    }
    if (have && !x.nil && !x.opt && !x.pipe && !x.t[0]) {
        if (!ty[0]) return false;
        if (!strcmp(x.s, "{}") && !isMap(ty)) return false;
        if (!strcmp(x.s, "[]") && !isList(ty)) return false;
    }
    char xt[64];
    if (have && x.pipe) snprintf(xt, sizeof(xt), "%s[]", x.t);
    else snprintf(xt, sizeof(xt), "%s", have ? x.t : "");
    if (xt[0] && !ty[0]) snprintf(ty, sizeof(ty), "%s", xt);
    if (have && (x.opt || x.nil) && !optional) optional = true;
    if (!ty[0] || !strcmp(ty, "Void")) return false;
    if (isSet && !strcmp(ty, "Text[]") && !strcmp(xt, "Map[Text, Bool]")) snprintf(ty, sizeof(ty), "%s", xt);
    if (xt[0] && strcmp(ty, xt)) {
        if (!strcmp(ty, "Real") && !strcmp(x.t, "Int")) asReal(&x);
        else return false;
    }
    if (isMap(ty) || (isList(ty) && x.s[0] == '[')) cx->forms |= isMap(ty) ? CS_F_MAP : CS_F_LIST;
    char zero[64];
    zeroOf(ty, zero, sizeof(zero));
    if (optional && have && x.opt && !strcmp(x.s, nm) && !strcmp(x.t, ty) && wordOnly(x.has)) {
        /* `var e = Parse(line);`: the pair before the line names it already, `let (e, eOk) = Parse(line);`; it
           was told a second `let e` after it (round 1418) */
        SVar *v = addVs(cx, nm, ty, scopeEnd(cx, cx->line));
        if (v) snprintf(v->has, sizeof(v->has), "%s", x.has);
        cx->forms |= CS_F_OPT;
        return o->ok;
    }
    if (optional) {
        char hn[48], hb[64];
        snprintf(hb, sizeof(hb), "has%c%s", toupper((unsigned char)nm[0]), nm + 1);
        freshName(cx, hb, hn, sizeof(hn));
        cx->forms |= CS_F_OPT;
        if (!have || x.nil) bputf(o, "let %s: %s = %s; let %s: Bool = false;", nm, ty, zero, hn);
        else if (x.opt) bputf(o, "let %s: Bool = %s; let %s: %s = %s; if %s { %s = %s; }", hn, x.has, nm, ty, zero, hn, nm, x.s);
        else bputf(o, "let %s: %s = %s; let %s: Bool = true;", nm, ty, x.s, hn);
        SVar *v = addVs(cx, nm, ty, scopeEnd(cx, cx->line));
        addVs(cx, hn, "Bool", scopeEnd(cx, cx->line));
        if (v) snprintf(v->has, sizeof(v->has), "%s", hn);
        return o->ok;
    }
    if (!have) bputf(o, "let %s: %s = %s;", nm, ty, zero);
    else if (x.pipe) {
        char st[1500];
        if (!pipeInto(cx, &x, nm, true, st, sizeof(st))) return false;
        bput(o, st);
        cx->forms |= CS_F_CLOSURE;
    } else bputf(o, "let %s: %s = %s;", nm, ty, x.s);
    SVar *dv = addVs(cx, nm, ty, scopeEnd(cx, cx->line));
    if (dv && have) {
        dv->tree = x.tree;
        dv->ins = x.ins || (g_ts && isMap(dv->ty));
    }
    return o->ok;
}

/* `var x = e;`, `int a = 0, b = 0;`, `List<string> xs = new();`, `const int N = 3;` */
static bool xDecl(SCx *cx, int from, int to, SBuf *o) {
    char ty[64];
    bool nullable;
    int nm = declAt(cx, from, to, ty, sizeof(ty), &nullable);
    if (nm < 0) return false;
    int i = nm, n = 0;
    while (i < to) {
        /* the next declarator: a comma before `name =`, `name ,` or `name` at the end */
        int e = to, d = 0;
        for (int q = i; q < to; q++) {
            if (isOpen(q)) d++;
            else if (isClose(q)) d--;
            if (d == 0 && tIs(q, ",") && g_t[q + 1].k == CS_K_ID && (q + 2 >= to || tIs(q + 2, "=") || tIs(q + 2, ","))) {
                e = q;
                break;
            }
        }
        if (g_t[i].k != CS_K_ID) return false;
        int eq = tIs(i + 1, "=") ? i + 1 : -1;
        if (eq < 0 && e != i + 1) return false;
        if (n++) bput(o, " ");
        if (!declOne(cx, i, eq, e, ty, nullable, o)) return false;
        i = e + 1;
    }
    return n > 0 && o->ok;
}

/* `x = e`, `x += e`, `acc.Balance -= amount` */
static bool xAssign(SCx *cx, int from, int to, int op, SBuf *o) {
    char ops[4];
    tokText(op, ops, sizeof(ops));
    XV l, r;
    if (!xSub(cx, from, op, &l)) return false;
    snprintf(cx->declTy, sizeof(cx->declTy), "%s", l.t);
    if (!xSub(cx, op + 1, to, &r)) return false;
    char target[300];
    snprintf(target, sizeof(target), "%s", l.s);
    SVar *ov = NULL;
    if ((l.opt || g_java) && wordOnly(l.s)) {
        ov = findVs(cx, l.s);
        if (ov && !ov->has[0]) ov = NULL;
        /* in Rust only `x = Some(v);` sets it: `best = o;` is a draft's Aether, its flag set beside it */
        if (ov && g_rust && !tIs(op + 1, "Some")) ov = NULL;
    }
    if (r.nil) {
        if (!ov || strcmp(ops, "=")) return false;
        bputf(o, "%s = false;", ov->has);
        return o->ok;
    }
    if (r.clo) return false;
    if (r.pipe) {
        if (strcmp(ops, "=")) {
            if (!settle(cx, &r, "items")) return false;
        } else {
            char st[1500];
            if (!pipeInto(cx, &r, target, false, st, sizeof(st))) return false;
            bput(o, st);
            return o->ok;
        }
    }
    if (r.opt) return false;
    if (!strcmp(ops, "+=") && !strcmp(l.t, "Text") && strcmp(r.t, "Text") && !asText(&r)) return false;
    if (isNum(l.t) && isNum(r.t) && strcmp(l.t, r.t)) {
        if (!strcmp(l.t, "Real")) asReal(&r);
        else return false;
    } else if (r.t[0] && strcmp(l.t, r.t)) return false;
    if (!strcmp(ops, "/=") && !strcmp(l.t, "Int")) {
        paren(&r, CS_P_MUL + 1);
        bputf(o, "%s = %s div %s;", target, target, r.s);
    } else if (!strcmp(ops, "+=") && isList(l.t)) bputf(o, "%s = %s + %s;", target, target, r.s);
    else bputf(o, "%s %s %s;", target, ops, r.s);
    if (ov) bputf(o, " %s = true;", ov->has);
    return o->ok;
}

/* `xs.Add(x)`, `xs.Sort()`, `m.Add(k, v)`, `F(a)`, `n++` */
static bool xCallStmt(SCx *cx, int from, int to, SBuf *o) {
    /* `n++`, `n--`, `++n` */
    if ((tIs(to - 1, "++") || tIs(to - 1, "--")) || (tIs(from, "++") || tIs(from, "--"))) {
        bool post = tIs(to - 1, "++") || tIs(to - 1, "--");
        int a = post ? from : from + 1, b = post ? to - 1 : to;
        XV x;
        if (!xSub(cx, a, b, &x) || !isNum(x.t) || x.opt) return false;
        bputf(o, "%s %s 1;", x.s, tIs(post ? to - 1 : from, "++") ? "+=" : "-=");
        cx->forms |= CS_F_INC;
        return o->ok;
    }
    if (tIs(to - 1, ")")) {
        int open = -1;
        for (int k = to - 1, d = 0; k >= from; k--) {
            if (isClose(k)) d++;
            else if (isOpen(k) && --d == 0) {
                open = k;
                break;
            }
        }
        if (open > from + 1 && tIs(open - 2, ".") && g_t[open - 1].k == CS_K_ID) {
            char m[32];
            tokText(open - 1, m, sizeof(m));
            if (g_java && !strcmp(m, "merge")) {
                /* `m.merge(k, v, Integer::sum);` is `m[k] = get(m, k, 0) + v;` */
                int c1 = findTop(open + 1, to - 1, ","), c2 = c1 > 0 ? findTop(c1 + 1, to - 1, ",") : -1;
                if (c2 < 0) return false;
                char fn[48] = "";
                for (int q = c2 + 1; q < to - 1; q++) {
                    size_t fl = strlen(fn);
                    snprintf(fn + fl, sizeof(fn) - fl, "%.*s", (int)(g_t[q].b - g_t[q].a), g_t[q].a);
                }
                if (strcmp(fn, "Integer::sum") && strcmp(fn, "Double::sum") && strcmp(fn, "Long::sum")) return false;
                XV r, k, v;
                if (!xSub(cx, from, open - 2, &r) || !isMap(r.t) || !wordOnly(r.s)) return false;
                if (!xSub(cx, open + 1, c1, &k) || !xSub(cx, c1 + 1, c2, &v) || strcmp(k.t, "Text") || k.opt || k.pipe)
                    return false;
                char vt[64], zero[64];
                valOf(r.t, vt, sizeof(vt));
                if (!isNum(vt) || !isNum(v.t) || v.opt || v.pipe) return false;
                if (!strcmp(vt, "Real")) asReal(&v);
                else if (strcmp(v.t, vt)) return false;
                zeroOf(vt, zero, sizeof(zero));
                paren(&v, CS_P_ADD + 1);
                bputf(o, "%s[%s] = get(%s, %s, %s) + %s;", r.s, k.s, r.s, k.s, zero, v.s);
                cx->forms |= CS_F_MAP;
                return o->ok;
            }
            if ((g_java && !strcmp(m, "append")) || (!g_java && !g_rust && !g_go && !strcmp(m, "Append"))) {
                /* `sb.append(a).append(b);` of a `StringBuilder`: `sb = sb + a + b;` (round 1424) */
                if (g_t[from].k != CS_K_ID) return false;
                char sn[48];
                tokText(from, sn, sizeof(sn));
                SVar *sv = findVs(cx, sn);
                if (!sv || strcmp(sv->ty, "Text") || sv->has[0] || sv->alias[0]) return false;
                char add[1200];
                SBuf ab;
                binit(&ab, add, sizeof(add));
                int q = from;
                while (q + 3 < to && tIs(q + 1, ".") && (tIs(q + 2, "append") || tIs(q + 2, "Append")) && tIs(q + 3, "(")) {
                    int c = closeOf(q + 3);
                    if (c < 0 || c >= to || c == q + 4) return false;
                    XV x;
                    int sl = g_lim;
                    g_lim = c;
                    bool ok = xSub(cx, q + 4, c, &x) && !x.opt && !x.pipe && !x.clo && asText(&x);
                    g_lim = sl;
                    if (!ok) return false;
                    paren(&x, CS_P_ADD + 1);
                    bputf(&ab, " + %s", x.s);
                    q = c;
                }
                if (q != to - 1 || !ab.ok) return false;
                bputf(o, "%s = %s%s;", sn, sn, add);
                return o->ok;
            }
            if (g_java && !strcmp(m, "add") && open - 3 > from && tIs(open - 2, ".") && tIs(open - 3, ")")) {
                /* `m.computeIfAbsent(k, x -> new ArrayList<>()).add(v);`: the list made first, then added to (a model
                   tester's Java series, round 1422) */
                int co = -1;
                for (int q = open - 4; q > from && co < 0; q--)
                    if (tIs(q, "(") && closeOf(q) == open - 3) co = q;
                if (co > from + 1 && tIs(co - 1, "computeIfAbsent") && tIs(co - 2, ".")) {
                    int cm = findTop(co + 1, open - 3, ",");
                    if (cm < 0 || findTop(cm + 1, open - 3, "->") < 0 || findTop(cm + 1, open - 3, "new") < 0) return false;
                    int nw = findTop(cm + 1, open - 3, "new");
                    /* a `HashSet` holds an item once: it is added when it is not there (round 1424) */
                    bool set = tIs(nw + 1, "HashSet") || tIs(nw + 1, "TreeSet") || tIs(nw + 1, "LinkedHashSet");
                    XV r, k, x;
                    if (!xSub(cx, from, co - 2, &r) || !isMap(r.t) || r.pipe || r.opt || !wordOnly(r.s)) return false;
                    if (!xSub(cx, co + 1, cm, &k) || strcmp(k.t, "Text") || k.opt || k.pipe) return false;
                    if (!xSub(cx, open + 1, to - 1, &x) || x.opt || x.pipe || x.clo) return false;
                    char vt[64], et[64];
                    valOf(r.t, vt, sizeof(vt));
                    if (!isList(vt)) return false;
                    elemOf(vt, et, sizeof(et));
                    if (!strcmp(et, "Real")) asReal(&x);
                    if (strcmp(x.t, et)) return false;
                    if (set)
                        bputf(o, "if !has(%s, %s) { %s[%s] = []; } if !contains(%s[%s], %s) { %s[%s] = %s[%s] + [%s]; }", r.s,
                              k.s, r.s, k.s, r.s, k.s, x.s, r.s, k.s, r.s, k.s, x.s);
                    else
                        bputf(o, "if !has(%s, %s) { %s[%s] = []; } %s[%s] = %s[%s] + [%s];", r.s, k.s, r.s, k.s, r.s, k.s,
                              r.s, k.s, x.s);
                    cx->forms |= CS_F_MAP;
                    return o->ok;
                }
            }
            if (g_java && !strcmp(m, "sort")) {
                /* `xs.sort(c)`, `xs.sort(null)`, `Collections.sort(xs)`, `Collections.sort(xs, c)` (round 1375) */
                bool coll = tIs(from, "Collections") && open == from + 3;
                int ae = to - 1, cm = coll ? findTop(open + 1, ae, ",") : -1;
                XV r, c;
                if (coll ? !xSub(cx, open + 1, cm > 0 ? cm : ae, &r) : !xSub(cx, from, open - 2, &r)) return false;
                if (!isList(r.t) || r.pipe || r.opt || !wordOnly(r.s)) return false;
                char et[64];
                elemOf(r.t, et, sizeof(et));
                int cs = coll ? (cm > 0 ? cm + 1 : -1) : open + 1;
                const char *by = NULL;
                if (cs < 0 || cs == ae || (cs + 1 == ae && tIs(cs, "null"))) by = "sorted";
                else {
                    if (findTop(cs, ae, "->") > cs) {
                        /* `xs.sort((a, b) -> ...)`: a comparator of two (round 1424) */
                        if (!xLambda(cs, ae, &c)) return false;
                    } else if (!xSub(cx, cs, ae, &c)) return false;
                    if (c.sym && !strcmp(c.s, "naturalOrder")) by = "sorted";
                    else if (c.sym && !strcmp(c.s, "reverseOrder")) by = "sorted_desc";
                    else if (c.clo && c.ncp == 2) {
                        XV cc;
                        if (!cmp2(&c, &cc)) return false;
                        c = cc;
                    } else if (!c.cmpr) return false;
                }
                if (!by) return sortStmt(cx, r.s, r.t, &c, o);
                if (findTy(cx, et) || isList(et) || isMap(et)) return false;
                bputf(o, "%s = %s(%s);", r.s, by, r.s);
                cx->forms |= CS_F_SORT;
                return o->ok;
            }
            static const struct {
                const char *j, *c;
            } jm[] = { { "add", "Add" }, { "addAll", "AddRange" }, { "clear", "Clear" }, { "put", "Add" }, { NULL, NULL } };
            for (int q = 0; g_java && jm[q].j; q++)
                if (!strcmp(m, jm[q].j)) snprintf(m, sizeof(m), "%s", jm[q].c);
            static const char *const lm[] = { "Add", "AddRange", "Sort", "Clear", "Reverse", "Insert", NULL };
            bool listM = false;
            for (int q = 0; lm[q]; q++)
                if (!strcmp(m, lm[q])) listM = true;
            if (listM) {
                XV r;
                if (!xSub(cx, from, open - 2, &r)) return false;
                bool empty = open + 1 == to - 1;
                if (isMap(r.t)) {
                    char svt[64];
                    valOf(r.t, svt, sizeof(svt));
                    if (g_java && !strcmp(m, "Add") && !strcmp(svt, "Bool") && !empty && findTop(open + 1, to - 1, ",") < 0) {
                        /* a `Set<String>`'s `s.add(x);` */
                        XV x;
                        if (!xSub(cx, open + 1, to - 1, &x) || x.opt || x.pipe || x.clo || strcmp(x.t, "Text")) return false;
                        bputf(o, "%s[%s] = true;", r.s, x.s);
                        cx->forms |= CS_F_MAP;
                        return o->ok;
                    }
                    if (!strcmp(m, "Clear") && empty) bputf(o, "%s = {};", r.s);
                    else if (!strcmp(m, "Add")) {
                        int cm = findTop(open + 1, to - 1, ",");
                        XV k, v;
                        char vt[64];
                        valOf(r.t, vt, sizeof(vt));
                        if (cm < 0 || !xSub(cx, open + 1, cm, &k) || !xSub(cx, cm + 1, to - 1, &v) || strcmp(k.t, "Text"))
                            return false;
                        if (!strcmp(vt, "Real")) asReal(&v);
                        if (v.pipe || v.opt || strcmp(v.t, vt)) return false;
                        bputf(o, "%s[%s] = %s;", r.s, k.s, v.s);
                    } else return false;
                    cx->forms |= CS_F_MAP;
                    return o->ok;
                }
                if (!isList(r.t)) return false;
                cx->forms |= CS_F_LIST;
                if (!strcmp(m, "Clear") && empty) bputf(o, "%s = [];", r.s);
                else if (!strcmp(m, "Sort") && empty) bputf(o, "%s = sorted(%s);", r.s, r.s);
                else if (!strcmp(m, "Reverse") && empty) bputf(o, "%s = reversed(%s);", r.s, r.s);
                else if (!strcmp(m, "Add") || !strcmp(m, "AddRange")) {
                    XV x;
                    if (!xSub(cx, open + 1, to - 1, &x) || x.opt || x.clo) return false;
                    if (x.pipe && !settle(cx, &x, "items")) return false;
                    char et[64];
                    elemOf(r.t, et, sizeof(et));
                    bool many = m[3] == 'R';
                    if (!many && !strcmp(et, "Real")) asReal(&x);
                    if (many ? strcmp(x.t, r.t) : strcmp(x.t, et)) return false;
                    bputf(o, many ? "%s = %s + %s;" : "%s = %s + [%s];", r.s, r.s, x.s);
                } else if (!strcmp(m, "Insert")) {
                    int cm = findTop(open + 1, to - 1, ",");
                    XV x;
                    if (cm != open + 2 || g_t[open + 1].k != CS_K_NUM || !spanIs(g_t[open + 1].a, g_t[open + 1].b, "0") || !xSub(cx, cm + 1, to - 1, &x) || x.opt || x.pipe) return false;
                    bputf(o, "%s = [%s] + %s;", r.s, x.s, r.s);
                } else return false;
                return o->ok;
            }
        }
    }
    XV v;
    if (!xSub(cx, from, to, &v) || v.opt || v.pipe || v.clo) return false;
    bputf(o, "%s;", v.s);
    return o->ok;
}

/* an arm of a `switch`, from..to: its statements up to `break;`; an `if (c) { ...; break; }`
 * with more after it is an `if` whose `else` holds the rest */
static bool armBody(SCx *cx, int from, int to, SBuf *o) {
    int i = from, n = 0;
    if (tIs(i, "{") && closeOf(i) == to - 1) {
        i++;
        to--;
    }
    while (i < to) {
        if (tIs(i, ";")) {
            i++;
            continue;
        }
        if (tIs(i, "break") && tIs(i + 1, ";")) break;
        int e = csStmtEnd(i, to);
        if (e <= i) return false;
        if (tIs(i, "if") && tIs(i + 1, "(")) {
            int cp = closeOf(i + 1);
            int bc = cp > 0 && tIs(cp + 1, "{") ? closeOf(cp + 1) : -1;
            if (bc == e - 1 && tIs(bc - 2, "break") && tIs(bc - 1, ";")) {
                char cond[900];
                int sl = g_lim;
                g_lim = cp;
                bool ok = xCond(cx, i + 2, cp, cond, sizeof(cond));
                g_lim = sl;
                if (!ok) return false;
                char thn[1300], els[1300];
                SBuf tb, eb;
                binit(&tb, thn, sizeof(thn));
                binit(&eb, els, sizeof(els));
                if (!xStmts(cx, cp + 2, bc - 2, &tb) || !armBody(cx, e, to, &eb)) return false;
                if (n++) bput(o, " ");
                if (els[0]) bputf(o, "if %s { %s } else { %s }", cond, thn, els);
                else bputf(o, "if %s { %s }", cond, thn);
                return o->ok;
            }
        }
        if (n++) bput(o, " ");
        if (!xStmt(cx, i, e, o)) return false;
        i = e;
    }
    return o->ok;
}

/* `switch (s) { case "a": ... break; case "b": case "c": ... break; default: ... break; }` as an if chain */
static bool xSwitch(SCx *cx, int from, int to, SBuf *o) {
    if (!tIs(from + 1, "(")) return false;
    int cp = closeOf(from + 1);
    if (cp < 0 || !tIs(cp + 1, "{")) return false;
    int ob = cp + 1, cb = closeOf(ob);
    if (cb < 0 || cb != to - 1) return false;
    XV subj;
    if (!xSub(cx, from + 2, cp, &subj) || subj.opt || subj.pipe) return false;
    paren(&subj, CS_P_CMP + 1);
    int i = ob + 1, arms = 0;
    bool dflt = false;
    while (i < cb) {
        char cond[900] = "";
        SBuf c;
        binit(&c, cond, sizeof(cond));
        bool isDef = false;
        int labels = 0;
        while (i < cb && (tIs(i, "case") || tIs(i, "default"))) {
            if (tIs(i, "default")) {
                if (!tIs(i + 1, ":")) return false;
                isDef = true;
                i += 2;
                continue;
            }
            int colon = findTop(i + 1, cb, ":");
            if (colon < 0) return false;
            const char *rel = NULL;
            int k = i + 1;
            if (tIs(k, ">") || tIs(k, ">=") || tIs(k, "<") || tIs(k, "<=")) {
                /* `case >= 90:` */
                rel = g_t[k].b - g_t[k].a == 2 ? (*g_t[k].a == '>' ? ">=" : "<=") : (*g_t[k].a == '>' ? ">" : "<");
                k++;
            }
            XV pv;
            if (!xSub(cx, k, colon, &pv)) return false;
            if (isNum(pv.t) && isNum(subj.t) && strcmp(pv.t, subj.t)) {
                if (strcmp(subj.t, "Real")) return false;
                asReal(&pv);
            }
            if (strcmp(pv.t, subj.t)) return false;
            bputf(&c, "%s%s %s %s", labels++ ? " || " : "", subj.s, rel ? rel : "==", pv.s);
            i = colon + 1;
        }
        if (!labels && !isDef) return false;
        int e = i;
        for (int d = 0; e < cb; e++) {
            if (d == 0 && (tIs(e, "case") || tIs(e, "default"))) break;
            if (isOpen(e)) d++;
            else if (isClose(e)) d--;
        }
        char body[1300];
        SBuf bb;
        binit(&bb, body, sizeof(body));
        if (!armBody(cx, i, e, &bb)) return false;
        if (isDef) {
            if (dflt) return false;
            if (arms) bputf(o, " else { %s }", body);
            else bput(o, body);
            dflt = true;
        } else {
            if (dflt) return false;
            bputf(o, "%sif %s { %s }", arms ? " else " : "", cond, body);
        }
        arms++;
        i = e;
    }
    cx->forms |= CS_F_SWITCH;
    return arms > 0 && o->ok;
}

/* `return e;` in the function the line is in */
/* one pattern of a switch expression, k..e, on the subject s: `>= 90`, `"a"`, `> 0 and < 10` */
static bool armCond(SCx *cx, XV *s, int k, int e, char *cond, size_t cn) {
    SBuf c;
    binit(&c, cond, cn);
    while (k < e) {
        int pe = e, j = -1;
        for (int q = k; q < e; q++)
            if ((tIs(q, "and") || tIs(q, "or")) && (j < 0 || q < j)) {
                j = q;
                break;
            }
        if (j >= 0) pe = j;
        const char *op = "==";
        int vs = k;
        if (tIs(k, ">=") || tIs(k, "<=") || tIs(k, ">") || tIs(k, "<")) {
            op = tIs(k, ">=") ? ">=" : tIs(k, "<=") ? "<=" : tIs(k, ">") ? ">" : "<";
            vs = k + 1;
        } else if (tIs(k, "not")) return false;
        XV x;
        if (vs >= pe || !xSub(cx, vs, pe, &x) || x.opt || x.pipe || x.clo) return false;
        if (!strcmp(s->t, "Real")) asReal(&x);
        if (strcmp(x.t, s->t)) return false;
        paren(&x, CS_P_CMP + 1);
        bputf(&c, "%s %s %s", s->s, op, x.s);
        if (j < 0) break;
        bput(&c, tIs(j, "and") ? " && " : " || ");
        k = j + 1;
    }
    return c.ok && cond[0];
}

/* `x switch { >= 90 => "A", ..., _ => "F" }` from..to as an `if` chain, each arm's value put with `put`
 * (`ret %s;` or `g = %s;`); ty gets the arms' type (a model tester's C# series, round 1370) */
/* Java's `switch (s) { case "a", "b" -> x; default -> y; }` from..to, as xSwitchExpr (round 1375) */
static bool javaSwitchExpr(SCx *cx, int from, int to, const char *put, const char *want, char *ty, size_t tn, SBuf *o) {
    int cp = closeOf(from + 1);
    if (cp < 0 || cp >= to || !tIs(cp + 1, "{") || closeOf(cp + 1) != to - 1) return false;
    XV s;
    if (!xSub(cx, from + 2, cp, &s) || s.opt || s.pipe || s.clo || !s.t[0]) return false;
    paren(&s, CS_P_CMP + 1);
    int k = cp + 2, end = to - 1, n = 0;
    bool dflt = false;
    ty[0] = '\0';
    while (k < end) {
        int ae = findTop(k, end, ";");
        if (ae < 0 || dflt) return false;
        int arr = findTop(k, ae, "->");
        if (arr <= k) return false;
        XV val;
        if (!xSub(cx, arr + 1, ae, &val) || val.opt || val.pipe || val.clo) return false;
        if (want && !strcmp(want, "Real")) asReal(&val);
        if (!ty[0]) snprintf(ty, tn, "%s", val.t);
        else if (strcmp(ty, val.t)) return false;
        char body[1400];
        snprintf(body, sizeof(body), put, val.s);
        if (arr == k + 1 && tIs(k, "default")) {
            dflt = true;
            if (n) bputf(o, " else { %s }", body);
            else bput(o, body);
        } else {
            if (!tIs(k, "case")) return false;
            char cond[600];
            SBuf c;
            binit(&c, cond, sizeof(cond));
            for (int q = k + 1; q < arr;) {
                int ce = findTop(q, arr, ",");
                if (ce < 0) ce = arr;
                XV x;
                if (ce <= q || !xSub(cx, q, ce, &x) || x.opt || x.pipe || x.clo) return false;
                if (!strcmp(s.t, "Real")) asReal(&x);
                if (strcmp(x.t, s.t)) return false;
                paren(&x, CS_P_CMP + 1);
                bputf(&c, "%s%s == %s", q > k + 1 ? " || " : "", s.s, x.s);
                q = ce + 1;
            }
            if (!c.ok || !cond[0]) return false;
            bputf(o, "%sif %s { %s }", n ? " else " : "", cond, body);
        }
        n++;
        k = ae + 1;
    }
    if (!dflt || !ty[0]) return false;
    if (want && want[0] && strcmp(want, ty)) return false;
    cx->forms |= CS_F_SWITCH;
    return o->ok;
}

static bool xSwitchExpr(SCx *cx, int from, int to, const char *put, const char *want, char *ty, size_t tn, SBuf *o) {
    if (g_java && tIs(from, "switch") && tIs(from + 1, "(")) return javaSwitchExpr(cx, from, to, put, want, ty, tn, o);
    int sw = findTop(from, to, "switch");
    if (sw <= from || !tIs(sw + 1, "{") || closeOf(sw + 1) != to - 1) return false;
    XV s;
    if (!xSub(cx, from, sw, &s) || s.opt || s.pipe || s.clo || !s.t[0]) return false;
    paren(&s, CS_P_CMP + 1);
    int k = sw + 2, end = to - 1, n = 0;
    bool dflt = false;
    ty[0] = '\0';
    while (k < end) {
        int ae = findTop(k, end, ",");
        if (ae < 0) ae = end;
        int arr = findTop(k, ae, "=>");
        if (arr <= k || dflt) return false;
        XV val;
        if (!xSub(cx, arr + 1, ae, &val) || val.opt || val.pipe || val.clo) return false;
        if (want && !strcmp(want, "Real")) asReal(&val);
        if (!ty[0]) snprintf(ty, tn, "%s", val.t);
        else if (strcmp(ty, val.t)) return false;
        char body[1400];
        snprintf(body, sizeof(body), put, val.s);
        if (arr == k + 1 && tIs(k, "_")) {
            dflt = true;
            if (n) bputf(o, " else { %s }", body);
            else bput(o, body);
        } else {
            char cond[600];
            if (!armCond(cx, &s, k, arr, cond, sizeof(cond))) return false;
            bputf(o, "%sif %s { %s }", n ? " else " : "", cond, body);
        }
        n++;
        k = ae + 1;
    }
    if (!dflt || !ty[0]) return false;
    if (want && want[0] && strcmp(want, ty)) return false;
    cx->forms |= CS_F_SWITCH;
    return o->ok;
}

/* a tuple's parts, tokens from..to inside its parentheses, as Aether's pair of type want, `(Int, Int)`: `(a, b)` (a
   model tester's Go series, walked ahead of round 1432) */
static bool tupTell(SCx *cx, int from, int to, const char *want, char *out, size_t on) {
    char pt[4][64];
    int n = tupParts(want, pt, 4), k = 0;
    if (n < 2) return false;
    SBuf b;
    binit(&b, out, on);
    bput(&b, "(");
    for (int i = from; i < to; k++) {
        int e = findTop(i, to, ",");
        if (e < 0) e = to;
        if (e == i || k >= n) return false;
        XV x;
        if (!xSub(cx, i, e, &x) || x.opt || x.pipe || x.clo || x.tup || x.rng) return false;
        if (!strcmp(pt[k], "Real")) asReal(&x);
        if (strcmp(x.t, pt[k])) return false;
        bputf(&b, "%s%s", k ? ", " : "", x.s);
        i = e + 1;
    }
    bput(&b, ")");
    return k == n && b.ok;
}

static bool xReturn(SCx *cx, int from, int to, SBuf *o) {
    if (from + 1 == to) {
        bput(o, "ret;");
        return o->ok;
    }
    SFn *F = cx->curFn >= 0 ? &cx->f[cx->curFn] : NULL;
    if (F && !F->opt && (findTop(from + 1, to, "switch") > from + 1 || (g_java && tIs(from + 1, "switch")))) {
        char ty[64];
        cx->forms |= CS_F_FUN;
        return xSwitchExpr(cx, from + 1, to, "ret %s;", F->ret, ty, sizeof(ty), o);
    }
    XV x;
    if (!xSub(cx, from + 1, to, &x)) return false;
    if (x.tup) {
        /* `return (lo, hi);` of a function that gives a pair; another tuple is nothing Aether has */
        char tv[700];
        if (!F || F->opt || F->outName[0] || !tupTell(cx, x.tupFrom, x.tupTo, F->ret, tv, sizeof(tv))) return false;
        bputf(o, "ret %s;", tv);
        cx->forms |= CS_F_FUN;
        return o->ok;
    }
    if (F && F->outName[0]) {
        /* `return ok;` of a method with an `out` parameter: the pair (round 1420) */
        if (x.opt || x.nil || x.pipe || x.clo || strcmp(x.t, "Bool")) return false;
        bputf(o, "ret (%s, %s);", F->outName, x.s);
        cx->forms |= CS_F_OPT | CS_F_FUN;
        return o->ok;
    }
    if (F && F->opt) {
        /* a function that gives `T?` gives a pair */
        char zero[64];
        zeroOf(F->ret, zero, sizeof(zero));
        cx->forms |= CS_F_OPT | CS_F_FUN;
        if (x.nil) bputf(o, "ret (%s, false);", zero);
        else if (x.opt) bputf(o, "ret (if %s { %s } else { %s }, %s);", x.has, x.s, zero, x.has);
        else {
            if (x.pipe && !settle(cx, &x, "items")) return false;
            if (!strcmp(F->ret, "Real")) asReal(&x);
            bputf(o, "ret (%s, true);", x.s);
        }
        return o->ok;
    }
    if (x.opt || x.nil || x.clo) return false;
    if (x.pipe && !settle(cx, &x, "items")) return false;
    if (F && !strcmp(F->ret, "Real")) asReal(&x);
    bputf(o, "ret %s;", x.s);
    cx->forms |= CS_F_FUN;
    return o->ok;
}

/* Java's `for (String x : xs)` at from, its `)` at cp */
static bool javaEach(int from, int cp) {
    return g_java && tIs(from, "for") && findTop(from + 2, cp, ";") < 0 && findTop(from + 2, cp, ":") > from + 2;
}

/* `foreach (var x in xs)` at from, its `)` at cp: `loop x in xs {` and the names the body starts with */
static bool xForeachHead(SCx *cx, int from, int cp, int scope, SBuf *o, char *binds, size_t bn) {
    binds[0] = '\0';
    int in = findTop(from + 2, cp, "in");
    if (in < 0 && g_java) in = findTop(from + 2, cp, ":");
    if (in < 0) return false;
    char p1[48] = "", p2[48] = "";
    bool pair = false;
    if (in == from + 4 && g_t[from + 3].k == CS_K_ID) tokText(from + 3, p1, sizeof(p1));
    else if (tIs(from + 2, "var") && tIs(from + 3, "(") && in == from + 8 && tIs(from + 5, ",") && tIs(from + 7, ")")) {
        tokText(from + 4, p1, sizeof(p1));
        tokText(from + 6, p2, sizeof(p2));
        pair = true;
    } else if (typeEnd(from + 2, in) == in - 1 && g_t[in - 1].k == CS_K_ID) tokText(in - 1, p1, sizeof(p1));
    else if (g_java && in - 1 > from + 2 && g_t[in - 1].k == CS_K_ID) tokText(in - 1, p1, sizeof(p1));
    else return false;
    if (g_java && !pair && cp == in + 6 && tIs(in + 2, ".") && tIs(in + 3, "entrySet") && tIs(in + 4, "(") &&
        tIs(in + 5, ")")) {
        /* `for (Map.Entry<String, T> e : m.entrySet())` is a loop over the keys, by key unless the map keeps the
         * order they came in; `e.getKey()` is the key, `e.getValue()` the map's value for it (round 1375) */
        XV m;
        int sl0 = g_lim;
        g_lim = in + 2;
        bool mok = xSub(cx, in + 1, in + 2, &m);
        g_lim = sl0;
        if (!mok || !isMap(m.t) || !wordOnly(m.s)) return false;
        char vt[64], kb[48], kn[48];
        valOf(m.t, vt, sizeof(vt));
        if (!strncmp(m.s, "by", 2) && isupper((unsigned char)m.s[2])) lowFirst(m.s + 2, kb, sizeof(kb));
        else snprintf(kb, sizeof(kb), "key");
        freshName(cx, kb, kn, sizeof(kn));
        bputf(o, "loop %s in %s(%s)%s {", kn, m.ins ? "keys" : "sorted(keys", m.s, m.ins ? "" : ")");
        addVs(cx, kn, "Text", scope);
        SVar *v = addVs(cx, p1, vt, scope);
        if (v) {
            snprintf(v->kvKey, sizeof(v->kvKey), "%s", kn);
            snprintf(v->kvVal, sizeof(v->kvVal), "%s[%s]", m.s, kn);
        }
        cx->forms |= CS_F_BLOCK | CS_F_MAP | (m.tree ? CS_F_ORDER : 0);
        return o->ok;
    }
    int sl = g_lim;
    g_lim = cp;
    XV s;
    bool ok = xSub(cx, in + 1, cp, &s);
    g_lim = sl;
    if (!ok || s.opt) return false;
    char lh[64];
    snprintf(lh, sizeof(lh), "%ss", p1);
    if (s.pipe && !settle(cx, &s, lh)) return false;
    cx->forms |= CS_F_BLOCK;
    if (s.rng) {
        if (pair) return false;
        bputf(o, "loop %s in %s {", p1, s.s);
        addVs(cx, p1, "Int", scope);
        return o->ok;
    }
    if (isMap(s.t)) {
        char vt[64];
        valOf(s.t, vt, sizeof(vt));
        if (!wordOnly(s.s)) return false;
        cx->forms |= CS_F_MAP;
        if (pair) {
            bputf(o, "loop %s in keys(%s) {", p1, s.s);
            snprintf(binds, bn, "let %s: %s = %s[%s];", p2, vt, s.s, p1);
            addVs(cx, p1, "Text", scope);
            addVs(cx, p2, vt, scope);
            return o->ok;
        }
        if (g_java && !strcmp(vt, "Bool")) {
            /* a `Set<String>`: its items are the map's keys */
            bputf(o, "loop %s in %s(%s)%s {", p1, s.ins ? "keys" : "sorted(keys", s.s, s.ins ? "" : ")");
            addVs(cx, p1, "Text", scope);
            cx->forms |= s.tree ? CS_F_ORDER : 0;
            return o->ok;
        }
        /* a `KeyValuePair`: `kv.Key` is the key, `kv.Value` the map's value for it */
        bputf(o, "loop %s in keys(%s) {", p1, s.s);
        SVar *v = addVs(cx, p1, vt, scope);
        if (v) {
            snprintf(v->kvKey, sizeof(v->kvKey), "%s", p1);
            snprintf(v->kvVal, sizeof(v->kvVal), "%s[%s]", s.s, p1);
        }
        return o->ok;
    }
    if (g_cpp && !pair && !strcmp(s.t, "Text") && wordOnly(s.s)) {
        /* `for (char c : w)` in C++: each character, a one-character Text (a model tester's C++ series, walked ahead
           of round 1456) */
        bputf(o, "loop %s in %s {", p1, s.s);
        addVs(cx, p1, "Text", scope);
        return o->ok;
    }
    if (!isList(s.t)) return false;
    char et[64];
    elemOf(s.t, et, sizeof(et));
    if (s.s[0] == '[') {
        /* Aether types a list literal from its `let` */
        char ln[48];
        freshName(cx, strlen(p1) > 2 ? lh : "items", ln, sizeof(ln));
        if (!preAdd(cx, "let %s: %s = %s;", ln, s.t, s.s)) return false;
        addVs(cx, ln, s.t, scopeEnd(cx, cx->line));
        char lt[64];
        snprintf(lt, sizeof(lt), "%s", s.t);
        xset(&s, lt, CS_P_ATOM, "%s", ln);
    }
    if (pair) {
        if (!isEntryTy(cx, et)) return false;
        STy *E = findTy(cx, et);
        char ev[48];
        freshName(cx, "entry", ev, sizeof(ev));
        bputf(o, "loop %s in %s {", ev, s.s);
        snprintf(binds, bn, "let %s: Text = %s.Key; let %s: %s = %s.Value;", p1, ev, p2, E->ft[1], ev);
        addVs(cx, ev, et, scope);
        addVs(cx, p1, "Text", scope);
        addVs(cx, p2, E->ft[1], scope);
        return o->ok;
    }
    bputf(o, "loop %s in %s {", p1, s.s);
    addVs(cx, p1, et, scope);
    return o->ok;
}

/* `for (int i = a; i < b; i++)` at from, its `)` at cp: `loop i in a..b {` */
static bool xForHead(SCx *cx, int from, int cp, int scope, SBuf *o) {
    int s1 = findTop(from + 2, cp, ";");
    int s2 = s1 > 0 ? findTop(s1 + 1, cp, ";") : -1;
    if (s2 < 0) return false;
    int k = from + 2;
    if (tIs(k, "int") || tIs(k, "var") || tIs(k, "long")) k++;
    if (g_t[k].k != CS_K_ID || !tIs(k + 1, "=")) return false;
    char iv[48];
    tokText(k, iv, sizeof(iv));
    int sl = g_lim;
    g_lim = cp;
    XV lo, hi;
    bool ok = xSub(cx, k + 2, s1, &lo) && !strcmp(lo.t, "Int");
    int c = s1 + 1;
    bool le = false;
    if (ok && tIs(c, iv) && (tIs(c + 1, "<") || tIs(c + 1, "<="))) {
        le = tIs(c + 1, "<=");
        ok = xSub(cx, c + 2, s2, &hi) && !strcmp(hi.t, "Int");
    } else ok = false;
    /* the step: `i++`, `++i`, `i += 1` */
    int st = s2 + 1;
    if (ok)
        ok = (cp == st + 2 && tIs(st, iv) && tIs(st + 1, "++")) || (cp == st + 2 && tIs(st, "++") && tIs(st + 1, iv)) ||
             (cp == st + 3 && tIs(st, iv) && tIs(st + 1, "+=") && g_t[st + 2].k == CS_K_NUM && spanIs(g_t[st + 2].a, g_t[st + 2].b, "1"));
    g_lim = sl;
    if (!ok) return false;
    if (le) {
        if (isIntLit(hi.s)) snprintf(hi.s, sizeof(hi.s), "%lld", atoll(hi.s) + 1);
        else {
            paren(&hi, CS_P_ADD);
            size_t hl = strlen(hi.s);
            snprintf(hi.s + hl, sizeof(hi.s) - hl, " + 1");
        }
    }
    bputf(o, "loop %s in %s..%s {", iv, lo.s, hi.s);
    addVs(cx, iv, "Int", scope);
    cx->forms |= CS_F_BLOCK;
    return o->ok;
}

/* Java's `try { int q = Integer.parseInt(s); ...; } catch (NumberFormatException e) { ... }`: the parses
 * that open the block are checked ones, `let (q, qOk) = try_parse_int(s);`, and the rest of the block runs when
 * they all are numbers, the `catch` block when one is not (a model tester's Java series, round 1372) */
static bool xTry(SCx *cx, int from, int to, SBuf *o) {
    int tc = closeOf(from + 1);
    if (tc < 0 || tc >= to || !tIs(tc + 1, "catch") || !tIs(tc + 2, "(")) return false;
    int cp = closeOf(tc + 2);
    if (cp < 0 || !tIs(cp + 1, "{") || closeOf(cp + 1) != to - 1) return false;
    /* only a number's exception */
    if (!(tIs(tc + 3, "NumberFormatException") || tIs(tc + 3, "Exception")) || cp != tc + 5) return false;
    char oks[400] = "", asgs[400] = "";
    SBuf ok, ag;
    binit(&ok, oks, sizeof(oks));
    binit(&ag, asgs, sizeof(asgs));
    int i = from + 2, nparse = 0;
    while (i < tc) {
        int e = csStmtEnd(i, tc);
        if (e <= i) return false;
        int te = typeEnd(i, e);
        int eq = te > i && g_t[te].k == CS_K_ID && tIs(te + 1, "=") ? te + 1 : -1;
        /* `temp = Double.parseDouble(s);` to a name declared before the `try` (round 1375) */
        bool asg = eq < 0 && g_t[i].k == CS_K_ID && tIs(i + 1, "=");
        if (asg) eq = i + 1;
        /* `out.qty = Integer.parseInt(s);`, a number field of a record made before the `try` (a model tester's
           C++ series, round 1408) */
        int fe = i;
        if (eq < 0 && g_t[i].k == CS_K_ID) {
            while (tIs(fe + 1, ".") && g_t[fe + 2].k == CS_K_ID) fe += 2;
            if (fe > i && tIs(fe + 1, "=")) eq = fe + 1;
            else fe = i;
        }
        bool fld = fe > i;
        int cl = eq + 1;
        /* `vs.add(Double.parseDouble(tok));`: the number added to a list made before the `try` (a model tester's
           C++ series, walked ahead of round 1454) */
        bool add = eq < 0 && !fld && g_t[i].k == CS_K_ID && tIs(i + 1, ".") && tIs(i + 2, "add") && tIs(i + 3, "(") &&
                   closeOf(i + 3) == e - 2;
        if (add) cl = i + 4;
        int pend = add ? e - 3 : e - 2;
        bool parse = (eq > 0 || add) && g_t[cl].k == CS_K_ID && tIs(cl + 1, ".") && tIs(cl + 3, "(") &&
                     (tIs(cl + 2, "parseInt") || tIs(cl + 2, "parseLong") || tIs(cl + 2, "parseDouble") ||
                      tIs(cl + 2, "parseFloat")) &&
                     closeOf(cl + 3) == pend && tIs(e - 1, ";");
        if (!parse) break;
        char nm[48], okn[64], ty[64], tgt[200];
        tokText(add ? (cl + 5 == pend && g_t[cl + 4].k == CS_K_ID ? cl + 4 : i) : fld ? fe : asg ? i : te, nm, sizeof(nm));
        snprintf(tgt, sizeof(tgt), "%s", nm);
        if (add) {
            XV lv;
            if (!xSub(cx, i, i + 1, &lv) || !isList(lv.t) || lv.opt || lv.pipe || !wordOnly(lv.s)) return false;
            elemOf(lv.t, ty, sizeof(ty));
            if (!isNum(ty)) return false;
            snprintf(tgt, sizeof(tgt), "%s", lv.s);
        } else if (fld) {
            XV tv;
            if (!xSub(cx, i, fe + 1, &tv) || !isNum(tv.t) || tv.opt || tv.pipe) return false;
            snprintf(ty, sizeof(ty), "%s", tv.t);
            snprintf(tgt, sizeof(tgt), "%s", tv.s);
        } else if (asg) {
            SVar *sv = findVs(cx, nm);
            if (!sv || sv->has[0] || sv->alias[0] || !isNum(sv->ty)) return false;
            snprintf(ty, sizeof(ty), "%s", sv->ty);
        } else if (!swType(cx, g_t[i].a, g_t[te - 1].b, ty, sizeof(ty)) || !isNum(ty))
            return false;
        bool whole = tIs(cl + 2, "parseInt") || tIs(cl + 2, "parseLong");
        if (whole != !strcmp(ty, "Int")) return false;
        XV s;
        if (!xSub(cx, cl + 4, pend, &s) || strcmp(s.t, "Text") || s.opt || s.pipe) return false;
        char ob[64], pv[64];
        snprintf(ob, sizeof(ob), "%sOk", nm);
        freshName(cx, ob, okn, sizeof(okn));
        snprintf(pv, sizeof(pv), "%s", nm);
        if (asg || fld || add) {
            snprintf(ob, sizeof(ob), "%sValue", nm);
            freshName(cx, ob, pv, sizeof(pv));
            if (add) bputf(&ag, "%s%s = %s + [%s];", asgs[0] ? " " : "", tgt, tgt, pv);
            else bputf(&ag, "%s%s = %s;", asgs[0] ? " " : "", tgt, pv);
        }
        bputf(o, "%slet (%s, %s) = %s(%s);", nparse ? " " : "", pv, okn, whole ? "try_parse_int" : "try_parse_real", s.s);
        bputf(&ok, "%s%s", nparse ? " && " : "", okn);
        addVs(cx, pv, ty, scopeEnd(cx, cx->line));
        addVs(cx, okn, "Bool", scopeEnd(cx, cx->line));
        nparse++;
        i = e;
    }
    if (!nparse || !ok.ok || !ag.ok) return false;
    char thn[1500], els[1500];
    SBuf tb, eb;
    binit(&tb, thn, sizeof(thn));
    binit(&eb, els, sizeof(els));
    if (!xStmts(cx, i, tc, &tb) || !xStmts(cx, cp + 2, to - 1, &eb) || !tb.ok || !eb.ok) return false;
    cx->forms |= CS_F_TRY;
    if (asgs[0]) {
        /* the name keeps its value when the text is not a number */
        if (thn[0]) {
            char both[1500];
            snprintf(both, sizeof(both), "%s %s", asgs, thn);
            snprintf(thn, sizeof(thn), "%s", both);
        } else snprintf(thn, sizeof(thn), "%s", asgs);
    }
    if (thn[0] && els[0]) bputf(o, " if %s { %s } else { %s }", oks, thn, els);
    else if (thn[0]) bputf(o, " if %s { %s }", oks, thn);
    else if (els[0]) bputf(o, nparse > 1 ? " if !(%s) { %s }" : " if !%s { %s }", oks, els);
    return o->ok;
}

static bool xStmt(SCx *cx, int from, int to, SBuf *o) {
    char sp[1500];
    snprintf(sp, sizeof(sp), "%s", cx->pre);
    cx->pre[0] = '\0';
    char dn[48];
    snprintf(dn, sizeof(dn), "%s", cx->declName);
    cx->declName[0] = '\0';
    char out[2000];
    SBuf b;
    binit(&b, out, sizeof(out));
    int sl = g_lim;
    g_lim = to;
    bool ok = false;
    while (to > from && tIs(to - 1, ";")) to--;
    char ty[64];
    bool nullable;
    int rr = 0;
    if (to <= from) ok = true;
    else if (g_rust && (rr = rustStmt(cx, from, to, &b)) != 0) ok = rr > 0;
    else if (tIs(from, "Console") && tIs(from + 1, ".") && (tIs(from + 2, "WriteLine") || tIs(from + 2, "Write")))
        ok = xPrint(cx, from, to, &b);
    else if (g_java && tIs(from, "System") && tIs(from + 1, ".") && tIs(from + 2, "out") && tIs(from + 3, "."))
        ok = xJavaPrint(cx, from, to, &b);
    else if (g_java && tIs(from, "try") && tIs(from + 1, "{")) ok = xTry(cx, from, to, &b);
    else if (tIs(from, "fx") && tIs(from + 1, "{") && closeOf(from + 1) == to - 1) {
        /* a statement already in Aether's words */
        bputf(&b, "%.*s", (int)(g_t[to - 1].b - g_t[from].a), g_t[from].a);
        ok = true;
    }
    else if (tIs(from, "return")) ok = xReturn(cx, from, to, &b);
    else if ((tIs(from, "break") || tIs(from, "continue")) && to == from + 1) {
        bputf(&b, "%.*s;", (int)(g_t[from].b - g_t[from].a), g_t[from].a);
        ok = true;
    } else if (tIs(from, "if")) ok = xIf(cx, from, to, &b);
    else if (tIs(from, "switch")) ok = xSwitch(cx, from, to, &b);
    else if ((tIs(from, "foreach") || tIs(from, "for") || tIs(from, "while")) && tIs(from + 1, "(")) {
        int cp = closeOf(from + 1);
        int be = cp > 0 ? csStmtEnd(cp + 1, to) : -1;
        ok = be == to;
        char head[1500], binds[400] = "";
        SBuf h;
        binit(&h, head, sizeof(head));
        if (ok && (tIs(from, "foreach") || javaEach(from, cp)))
            ok = xForeachHead(cx, from, cp, cx->line, &h, binds, sizeof(binds));
        else if (ok && tIs(from, "for")) ok = xForHead(cx, from, cp, cx->line, &h);
        else if (ok) {
            int sl2 = g_lim;
            g_lim = cp;
            char cond[900];
            ok = xCond(cx, from + 2, cp, cond, sizeof(cond));
            g_lim = sl2;
            if (ok) bputf(&h, "while %s {", cond);
        }
        if (ok) {
            /* the head ends with `{`: the body's statements follow */
            h.u--;
            h.s[h.u] = '\0';
            bput(&b, head);
            ok = xBody(cx, cp + 1, to, binds, &b);
        }
    } else if (declAt(cx, from, to, ty, sizeof(ty), &nullable) > 0) ok = xDecl(cx, from, to, &b);
    else {
        int op = -1;
        static const char *const aops[] = { "=", "+=", "-=", "*=", "/=", "%=", NULL };
        for (int i = 0; aops[i] && op < 0; i++) op = findTop(from, to, aops[i]);
        if (op > from) ok = xAssign(cx, from, to, op, &b);
        else ok = xCallStmt(cx, from, to, &b);
    }
    g_lim = sl;
    snprintf(cx->declName, sizeof(cx->declName), "%s", dn);
    if (ok && b.ok) {
        if (cx->pre[0]) bputf(o, "%s", cx->pre);
        bput(o, out);
    }
    snprintf(cx->pre, sizeof(cx->pre), "%s", sp);
    return ok && b.ok && o->ok;
}

/* ---- lines ---- */

/* the code of a line without its comment */
static void codeOf(const char *a, const char *b, const char **ca, const char **cb) {
    const char *c = a;
    while (c < b) {
        if (litAt(c, b)) {
            const char *e = litEnd(c, b);
            c = e ? e : b;
            continue;
        }
        if (c + 1 < b && c[0] == '/' && c[1] == '/') break;
        c++;
    }
    *ca = a;
    *cb = c;
    trim(ca, cb);
}

/* bracket depth change over a..b, literals and comments left out */
static int netBrackets(const char *a, const char *b, int *braces) {
    int n = 0;
    if (braces) *braces = 0;
    for (const char *c = a; c < b; c++) {
        if (litAt(c, b)) {
            const char *e = litEnd(c, b);
            if (!e) break;
            c = e - 1;
            continue;
        }
        if (c + 1 < b && c[0] == '/' && c[1] == '/') break;
        if (*c == '(' || *c == '[' || *c == '{') n++;
        else if (*c == ')' || *c == ']' || *c == '}') n--;
        if (braces && *c == '{') (*braces)++;
        else if (braces && *c == '}') (*braces)--;
    }
    return n;
}

static bool firstWord(SLine *L, const char *w) { return startsWord(L->a, L->b, w); }

/* the line after its `}` and `else`: `} else if (c) {` gives `if (c) {` */
static const char *headWord(SLine *L) {
    const char *p = L->a;
    if (p < L->b && *p == '}') {
        p++;
        while (p < L->b && isspace((unsigned char)*p)) p++;
    }
    if (startsWord(p, L->b, "else")) {
        p += 4;
        while (p < L->b && isspace((unsigned char)*p)) p++;
    }
    return p;
}

/* a block's head: `if (c)`, `foreach (...)`, `else`, a method's head */
static bool isHeadLine(SCx *cx, SLine *L) {
    (void)cx;
    const char *p = headWord(L);
    static const char *const kw[] = { "if", "for", "foreach", "while", "do", "try", "catch", "finally", NULL };
    if (p == L->b) return startsWord(L->a, L->b, "else") || (*L->a == '}' && hasWord(L->a, L->b, "else"));
    if (g_rust && (startsWord(p, L->b, "loop") || startsWord(p, L->b, "match"))) return true;
    for (int i = 0; kw[i]; i++)
        if (startsWord(p, L->b, kw[i])) return true;
    return false;
}

/* a line already in Aether's words */
static bool aethLine(SLine *L) {
    if (L->b <= L->a) return false;
    static const char *const kw[] = { "let", "loop", "fn", "fx", "ret", "type", NULL };
    for (int i = 0; kw[i]; i++)
        if (firstWord(L, kw[i])) return true;
    /* `if c {`, `} else if c {`, `while c {`: no parentheses of C#'s */
    const char *p = headWord(L);
    if (startsWord(p, L->b, "if") || startsWord(p, L->b, "while")) {
        p += startsWord(p, L->b, "if") ? 2 : 5;
        while (p < L->b && isspace((unsigned char)*p)) p++;
        return p < L->b && *p != '(';
    }
    return false;
}

/* an Aether type: `Int`, `Text[]`, `Map[Text, T]`, a record */
static bool aethType(SCx *cx, const char *a, const char *b, char *o, size_t n) {
    trim(&a, &b);
    if (a >= b) return false;
    if (b - a > 2 && b[-1] == ']' && b[-2] == '[') {
        char e[64];
        if (!aethType(cx, a, b - 2, e, sizeof(e))) return false;
        snprintf(o, n, "%s[]", e);
        return true;
    }
    if (startsWith(a, b, "Map[") && b[-1] == ']') {
        const char *cm = memchr(a, ',', (size_t)(b - a));
        char k[64], v[64];
        if (!cm || !aethType(cx, a + 4, cm, k, sizeof(k)) || strcmp(k, "Text") || !aethType(cx, cm + 1, b - 1, v, sizeof(v)))
            return false;
        snprintf(o, n, "Map[Text, %s]", v);
        return true;
    }
    if (spanIs(a, b, "Int") || spanIs(a, b, "Real") || spanIs(a, b, "Text") || spanIs(a, b, "Bool")) {
        snprintf(o, n, "%.*s", (int)(b - a), a);
        return true;
    }
    char nm[64];
    if (b - a >= (long)sizeof(nm)) return false;
    snprintf(nm, sizeof(nm), "%.*s", (int)(b - a), a);
    if (!findTy(cx, nm)) return false;
    snprintf(o, n, "%s", nm);
    return true;
}

static void learnAeth(SCx *cx, int l) {
    SLine *L = &cx->L[l];
    if (!lexRange(L->a, L->spanEnd > l ? cx->L[L->spanEnd].b : L->b)) return;
    int braces = 0;
    netBrackets(L->a, L->b, &braces);
    int d = 0;
    for (int i = 0; i < g_nt; i++) {
        if (tIs(i, "{")) d++;
        else if (tIs(i, "}")) d--;
        /* a name's scope: the block this line opens, or the line's own */
        int scope = d == 0 ? scopeEnd(cx, l) : (braces > 0 && L->blockEnd ? L->blockEnd : l);
        if (tIs(i, "type") && g_t[i + 1].k == CS_K_ID && tIs(i + 2, "{") && cx->nty < 24) {
            int c = closeOf(i + 2);
            if (c < 0) continue;
            char nm[48];
            tokText(i + 1, nm, sizeof(nm));
            STy *T = findTy(cx, nm);
            if (!T) {
                T = &cx->ty[cx->nty++];
                memset(T, 0, sizeof(*T));
                snprintf(T->name, sizeof(T->name), "%s", nm);
            }
            T->nf = 0;
            for (int k = i + 3; k < c && T->nf < 16;) {
                int e = findTop(k, c, ";");
                if (e < 0) e = c;
                if (g_t[k].k == CS_K_ID && tIs(k + 1, ":") && e > k + 2) {
                    tokText(k, T->fn[T->nf], sizeof(T->fn[0]));
                    if (aethType(cx, g_t[k + 2].a, g_t[e - 1].b, T->ft[T->nf], sizeof(T->ft[0]))) {
                        T->fd[T->nf][0] = '\0';
                        T->nf++;
                    }
                }
                k = e + 1;
            }
            /* a row a tuple became, fields a, b, ...: `.0` stays `.a` in the next draft */
            T->tup = g_rust && T->nf >= 2;
            for (int f = 0; f < T->nf && T->tup; f++)
                if (T->fn[f][0] != 'a' + f || T->fn[f][1]) T->tup = false;
            i = c;
            continue;
        }
        if (tIs(i, "fn") && g_t[i + 1].k == CS_K_ID && tIs(i + 2, "(") && cx->nf < 32) {
            int c = closeOf(i + 2);
            if (c < 0) continue;
            char nm[48];
            tokText(i + 1, nm, sizeof(nm));
            SFn *F = findFn(cx, nm);
            if (!F) F = &cx->f[cx->nf++];
            memset(F, 0, sizeof(*F));
            snprintf(F->name, sizeof(F->name), "%s", nm);
            F->line = l;
            int ob = findTop(c + 1, g_nt, "{");
            F->end = ob > 0 && closeOf(ob) > 0 ? l : (L->blockEnd ? L->blockEnd : l);
            for (int k = i + 3; k < c && F->np < 8;) {
                int e = findTop(k, c, ",");
                if (e < 0) e = c;
                if (g_t[k].k == CS_K_ID && tIs(k + 1, ":")) {
                    tokText(k, F->pn[F->np], sizeof(F->pn[0]));
                    if (aethType(cx, g_t[k + 2].a, g_t[e - 1].b, F->pt[F->np], sizeof(F->pt[0]))) F->np++;
                }
                k = e + 1;
            }
            if (tIs(c + 1, "->") && ob > c + 2 && tIs(c + 2, "(") && closeOf(c + 2) == ob - 1 && tIs(ob - 2, "Bool") &&
                tIs(ob - 3, ",")) {
                /* `-> (T, Bool)`: C#'s `T?` */
                if (aethType(cx, g_t[c + 3].a, g_t[ob - 4].b, F->ret, sizeof(F->ret))) F->opt = true;
            } else if (tIs(c + 1, "->") && ob > c + 2 && !tIs(c + 2, "Void"))
                aethType(cx, g_t[c + 2].a, g_t[ob - 1].b, F->ret, sizeof(F->ret));
            for (int p = 0; p < F->np; p++) {
                SVar *v = addVs(cx, F->pn[p], F->pt[p], F->end);
                if (v) v->line = l;
            }
            /* a function of one record is its computed property */
            STy *T = F->np == 1 ? findTy(cx, F->pt[0]) : NULL;
            if (T && F->ret[0] && T->nc < 6 && !fieldTy(T, nm)) {
                bool have = false;
                for (int q = 0; q < T->nc; q++)
                    if (!strcmp(T->cn[q], nm)) have = true;
                if (!have) {
                    snprintf(T->cn[T->nc], sizeof(T->cn[0]), "%s", nm);
                    snprintf(T->ct[T->nc], sizeof(T->ct[0]), "%s", F->ret);
                    snprintf(T->cf[T->nc], sizeof(T->cf[0]), "%s", nm);
                    T->nc++;
                }
            }
            continue;
        }
        if (tIs(i, "let") && tIs(i + 1, "(") && g_t[i + 2].k == CS_K_ID && tIs(i + 3, ",") && g_t[i + 4].k == CS_K_ID &&
            tIs(i + 5, ")") && tIs(i + 6, "=")) {
            char a[48], b[48];
            tokText(i + 2, a, sizeof(a));
            tokText(i + 4, b, sizeof(b));
            bool real = tIs(i + 7, "try_parse_real");
            char fn[48];
            tokText(i + 7, fn, sizeof(fn));
            SFn *F = findFn(cx, fn);
            char pt[4][64];
            if (F && !F->opt && tupParts(F->ret, pt, 4) == 2) {
                /* `let (lo, hi) = minMax(xs);`, a function that gives a pair */
                addVs(cx, a, pt[0], scope);
                addVs(cx, b, pt[1], scope);
                continue;
            }
            addVs(cx, a, F && F->opt ? F->ret : real ? "Real" : "Int", scope);
            addVs(cx, b, "Bool", scope);
            continue;
        }
        if (tIs(i, "let") && g_t[i + 1].k == CS_K_ID && tIs(i + 2, ":")) {
            int eq = findTop(i + 3, g_nt, "=");
            int se = findTop(i + 3, g_nt, ";");
            int e = eq > 0 && (se < 0 || eq < se) ? eq : se;
            if (e < 0) continue;
            char nm[48], ty[64];
            tokText(i + 1, nm, sizeof(nm));
            if (!aethType(cx, g_t[i + 3].a, g_t[e - 1].b, ty, sizeof(ty))) continue;
            SVar *v = addVs(cx, nm, ty, scope);
            /* `// a LinkedHashMap: ...` after it: its keys keep the order they came in */
            if (v && isMap(ty) && hasText(L->b, L->le, "LinkedHash")) v->ins = true;
            /* `let hasBest: Bool` makes best an optional again */
            if (v && !strcmp(ty, "Bool") && !strncmp(nm, "has", 3) && isupper((unsigned char)nm[3])) {
                char base[48];
                lowFirst(nm + 3, base, sizeof(base));
                SVar *o = findVs(cx, base);
                if (o) snprintf(o->has, sizeof(o->has), "%s", nm);
            }
            continue;
        }
        if (tIs(i, "loop") && g_t[i + 1].k == CS_K_ID && tIs(i + 2, "in")) {
            int ob = findTop(i + 3, g_nt, "{");
            if (ob < 0) continue;
            char nm[48];
            tokText(i + 1, nm, sizeof(nm));
            XV s;
            int sl = g_lim;
            g_lim = ob;
            bool ok = xSub(cx, i + 3, ob, &s);
            g_lim = sl;
            int lscope = closeOf(ob) > 0 ? l : (L->blockEnd ? L->blockEnd : l);
            if (ok && s.rng) addVs(cx, nm, "Int", lscope);
            else if (ok && isList(s.t)) {
                char et[64];
                elemOf(s.t, et, sizeof(et));
                addVs(cx, nm, et, lscope);
            }
            continue;
        }
    }
}

/* ---- classes and methods ---- */

static const char *const kWrapWhy = "Aether runs a program's statements from the top, with no class, `Main` or namespace "
                                    "around them";

static bool isMod(int k) {
    if (g_rust) return tIs(k, "pub");
    static const char *const m[] = { "public",  "private", "protected", "internal", "static",  "readonly", "sealed",
                                     "abstract", "partial", "async",     "override", "virtual", "unsafe",   "required",
                                     "extern",  "final",   NULL };
    for (int i = 0; m[i]; i++)
        if (tIs(k, m[i])) return true;
    return false;
}

static int skipMods(int k) {
    while (k < g_nt && isMod(k)) k++;
    return k;
}

/* the line's code after its modifiers */
static const char *afterMods(const char *a, const char *b) {
    static const char *const m[] = { "public",  "private", "protected", "internal", "static",  "readonly", "sealed",
                                     "abstract", "partial", "async",     "override", "virtual", "unsafe",   "final", NULL };
    for (;;) {
        bool hit = false;
        for (int i = 0; m[i]; i++)
            if (startsWord(a, b, m[i])) {
                a += strlen(m[i]);
                while (a < b && isspace((unsigned char)*a)) a++;
                hit = true;
                break;
            }
        if (!hit && g_rust && startsWord(a, b, "pub")) {
            a += 3;
            while (a < b && isspace((unsigned char)*a)) a++;
            hit = true;
        }
        if (!hit) return a;
    }
}

/* `enum Kind { In, Out }`: its cases are texts, `Kind.In` is `"In"` (round 1420) */
static void readCsEnum(SCx *cx, int l) {
    SLine *L = &cx->L[l];
    int be = L->blockEnd ? L->blockEnd : l;
    /* Rust's `enum Grade { A, B }` too, over its lines (a model tester's Rust series, round 1428) */
    if (g_go || g_ts || cx->nen >= 8 || !lexRange(L->a, cx->L[be].b)) return;
    int k = skipMods(0);
    if (!tIs(k, "enum") || g_t[k + 1].k != CS_K_ID || !tIs(k + 2, "{")) return;
    int cb = closeOf(k + 2);
    if (cb < 0 || !(cb == g_nt - 1 || (cb == g_nt - 2 && tIs(g_nt - 1, ";")))) return;
    SEnum E;
    memset(&E, 0, sizeof(E));
    tokText(k + 1, E.name, sizeof(E.name));
    if (findEnum(cx, E.name) || findTy(cx, E.name)) return;
    for (int i = k + 3; i < cb; i += 2) {
        if (g_t[i].k != CS_K_ID || E.nc >= 24 || !(i + 1 == cb || tIs(i + 1, ","))) return;
        tokText(i, E.cn[E.nc], sizeof(E.cn[0]));
        snprintf(E.cr[E.nc], sizeof(E.cr[0]), "\"%s\"", E.cn[E.nc]);
        E.nc++;
    }
    if (!E.nc) return;
    E.line = l;
    cx->en[cx->nen++] = E;
}

static bool isClassLine(SLine *L) {
    const char *p = afterMods(L->a, L->b);
    return startsWord(p, L->b, "class") || startsWord(p, L->b, "struct") || startsWord(p, L->b, "record") ||
           startsWord(p, L->b, "interface") || startsWord(p, L->b, "enum");
}

/* the end of a class member at i: past its `;`, or past its block's `}` (and a property's `= x;`) */
static int memberEnd(int i, int cb) {
    int d = 0;
    for (int q = i; q < cb; q++) {
        if (isOpen(q)) d++;
        else if (isClose(q)) {
            d--;
            if (d < 0) return -1;
            if (d == 0 && tIs(q, "}")) {
                if (q + 1 < cb && tIs(q + 1, "=")) continue;
                if (q + 1 < cb && tIs(q + 1, ";")) return q + 2;
                if (q + 1 < cb && (tIs(q + 1, ")") || tIs(q + 1, ","))) continue;
                return q + 1;
            }
        } else if (d == 0 && tIs(q, ";")) return q + 1;
    }
    return cb;
}

/* a field's default from d to e: its type (dt, empty for `new()`) and its Aether text (empty when zero) */
static bool litDefault(int d, int e, char *dv, size_t dn, char *dt, size_t tn) {
    dv[0] = dt[0] = '\0';
    bool neg = tIs(d, "-");
    if (neg) d++;
    if (e == d + 1 && g_t[d].k == CS_K_NUM) {
        snprintf(dt, tn, "%s", g_t[d].real ? "Real" : "Int");
        char s[40];
        snprintf(s, sizeof(s), "%.*s", (int)(g_t[d].b - g_t[d].a), g_t[d].a);
        bool zero = true;
        for (const char *c = s; *c; c++)
            if (*c != '0' && *c != '.') zero = false;
        if (!zero) snprintf(dv, dn, "%s%s%s", neg ? "-" : "", s, g_t[d].real && !strpbrk(s, ".eE") ? ".0" : "");
        return true;
    }
    if (neg) return false;
    if (e == d + 1 && g_t[d].k == CS_K_STR && !g_t[d].interp) {
        snprintf(dt, tn, "Text");
        if (g_t[d].b > g_t[d].a) {
            XV x;
            if (!litValue(d, &x) || strlen(x.s) >= dn) return false;
            snprintf(dv, dn, "%s", x.s);
        }
        return true;
    }
    if (e == d + 1 && (tIs(d, "true") || tIs(d, "false"))) {
        snprintf(dt, tn, "Bool");
        if (tIs(d, "true")) snprintf(dv, dn, "true");
        return true;
    }
    if (tIs(d, "new")) {
        int q = d + 1;
        if (!tIs(q, "(")) q = typeEnd(q, e);
        return q > 0 && tIs(q, "(") && closeOf(q) == q + 1 && q + 2 == e;
    }
    if (tIs(d, "[") && e == d + 2 && tIs(d + 1, "]")) return true;
    if (e == d + 3 && tIs(d, "string") && tIs(d + 1, ".") && tIs(d + 2, "Empty")) {
        snprintf(dt, tn, "Text");
        return true;
    }
    return false;
}

/* `public Account(string name) { Name = name; }`: each parameter's field */
static bool readCtor(SCx *cx, STy *T, int open, int e) {
    int cp = closeOf(open);
    if (cp < 0 || cp >= e) return false;
    char pn[8][32];
    int np = 0;
    for (int i = open + 1; i < cp;) {
        int pe = findTop(i, cp, ",");
        if (pe < 0) pe = cp;
        int te = typeEnd(i, pe);
        if (te < 0 || te != pe - 1 || g_t[te].k != CS_K_ID || np >= 8) return false;
        tokText(te, pn[np++], sizeof(pn[0]));
        i = pe + 1;
    }
    int bs, be;
    if (tIs(cp + 1, "{")) {
        bs = cp + 2;
        be = closeOf(cp + 1);
    } else if (tIs(cp + 1, "=>")) {
        bs = cp + 2;
        be = e;
    } else return false;
    if (be < 0) return false;
    int map[8];
    for (int p = 0; p < 8; p++) map[p] = -1;
    for (int i = bs; i < be;) {
        if (tIs(i, ";")) {
            i++;
            continue;
        }
        int s = i;
        if (tIs(s, "this") && tIs(s + 1, ".")) s += 2;
        if (g_t[s].k != CS_K_ID || !tIs(s + 1, "=") || g_t[s + 2].k != CS_K_ID || !(s + 3 >= be || tIs(s + 3, ";")))
            return false;
        char f[32], a[32];
        tokText(s, f, sizeof(f));
        tokText(s + 2, a, sizeof(a));
        int fi = -1, pi = -1;
        for (int z = 0; z < T->nf; z++)
            if (!strcmp(T->fn[z], f)) fi = z;
        for (int z = 0; z < np; z++)
            if (!strcmp(pn[z], a)) pi = z;
        if (fi < 0 || pi < 0) return false;
        map[pi] = fi;
        i = s + 3;
    }
    for (int p = 0; p < np; p++)
        if (map[p] < 0) return false;
    if (T->nctor) return false;
    T->nctor = np;
    for (int p = 0; p < np; p++) T->ctorField[p] = map[p];
    (void)cx;
    return true;
}

/* A class at k (`class`, `struct`, `record`): 1 a class of data (its type in T), 2 the program's wrapper
 * (`class Program` with `static` methods), 0 neither. */
static int readClass(SCx *cx, int k, int to, STy **out) {
    *out = NULL;
    if (g_rust) return rustReadStruct(cx, k, to, out);
    bool rec = tIs(k, "record");
    int q = k + 1;
    if (rec && (tIs(q, "class") || tIs(q, "struct"))) q++;
    if (q >= to || g_t[q].k != CS_K_ID) return 0;
    char nm[48];
    tokText(q, nm, sizeof(nm));
    q++;
    int pp = -1;
    if (tIs(q, "(")) {
        if (!rec) return 0;
        pp = q;
        q = closeOf(q);
        if (q < 0) return 0;
        q++;
    }
    if (tIs(q, ":") || tIs(q, "<") || tIs(q, "where")) return 0;
    int ob = -1, cb = -1;
    if (q < to && tIs(q, "{")) {
        ob = q;
        cb = closeOf(ob);
        if (cb < 0 || cb >= to) return 0;
    } else if (!(pp >= 0 && tIs(q, ";"))) return 0;
    if (ob >= 0) {
        bool any = false;
        for (int i = ob + 1; i < cb;) {
            int e = memberEnd(i, cb);
            if (e <= i) return 0;
            int m = i;
            bool st = false;
            while (isMod(m)) {
                if (tIs(m, "static")) st = true;
                m++;
            }
            if (tIs(m, "class") || tIs(m, "struct") || tIs(m, "record") || tIs(m, "enum") || tIs(m, "interface")) {
                /* Java keeps its records inside `class Main` (a `record` since round 1375, an `enum` since 1424) */
                if (!g_java || !(tIs(m, "class") || tIs(m, "record") || tIs(m, "enum"))) return 0;
                i = e;
                continue;
            }
            int te = tIs(m, "void") ? m + 1 : typeEnd(m, e);
            bool meth = te > m && te < e && g_t[te].k == CS_K_ID && tIs(te + 1, "(");
            if (meth && (st || tIs(te, "Main"))) any = true;
            i = e;
        }
        if (any || !strcmp(nm, "Program")) return 2;
    }
    STy *T = findTy(cx, nm);
    if (!T) {
        if (cx->nty >= 24) return 0;
        T = &cx->ty[cx->nty++];
        memset(T, 0, sizeof(*T));
        snprintf(T->name, sizeof(T->name), "%s", nm);
    }
    T->nf = T->nc = T->nctor = 0;
    *out = T;
    if (pp >= 0) {
        int cp = closeOf(pp);
        for (int i = pp + 1; i < cp;) {
            int e = findTop(i, cp, ",");
            if (e < 0) e = cp;
            int te = typeEnd(i, e);
            if (te < 0 || te != e - 1 || g_t[te].k != CS_K_ID || T->nf >= 16 || T->nctor >= 8) return 0;
            tokText(te, T->fn[T->nf], sizeof(T->fn[0]));
            if (!swType(cx, g_t[i].a, g_t[te - 1].b, T->ft[T->nf], sizeof(T->ft[0]))) return 0;
            T->fd[T->nf][0] = '\0';
            T->ctorField[T->nctor++] = T->nf;
            T->nf++;
            i = e + 1;
        }
    }
    if (ob < 0) return 1;
    /* the fields first, then a constructor that sets them */
    for (int pass = 0; pass < 2; pass++)
        for (int i = ob + 1; i < cb;) {
            int e = memberEnd(i, cb);
            int m = skipMods(i);
            if (tIs(m, nm) && tIs(m + 1, "(")) {
                if (pass == 1 && !readCtor(cx, T, m + 1, e)) return 0;
                i = e;
                continue;
            }
            if (pass == 1) {
                i = e;
                continue;
            }
            int te = typeEnd(m, e);
            if (te < 0 || te >= e || g_t[te].k != CS_K_ID) return 0;
            char ft[64];
            int tl = te - 1;
            bool q2 = tIs(tl, "?");
            if (q2) tl--;
            if (!swType(cx, g_t[m].a, g_t[tl].b, ft, sizeof(ft))) return 0;
            if (q2 && strcmp(ft, "Text")) return 0;
            char f[32];
            tokText(te, f, sizeof(f));
            int n = te + 1;
            if (g_java && tIs(n, "(") && tIs(n + 1, ")") && tIs(n + 2, "{") && tIs(n + 3, "return") &&
                closeOf(n + 2) == e - 1) {
                /* Java's `double total() { return qty * price; }`: a function of the record, `orderTotal` */
                if (T->nc >= 6) return 0;
                char pn[48];
                lowFirst(nm, pn, sizeof(pn));
                snprintf(T->cn[T->nc], sizeof(T->cn[0]), "%s", f);
                snprintf(T->ct[T->nc], sizeof(T->ct[0]), "%s", ft);
                snprintf(T->cf[T->nc], sizeof(T->cf[0]), "%s%c%s", pn, toupper((unsigned char)f[0]), f + 1);
                T->nc++;
                i = e;
                continue;
            }
            if (tIs(n, "(")) return 0;
            if (g_java && tIs(n, ",")) {
                /* Java's `String customer, item;` */
                for (int q = te;;) {
                    if (T->nf >= 16 || g_t[q].k != CS_K_ID) return 0;
                    tokText(q, T->fn[T->nf], sizeof(T->fn[0]));
                    snprintf(T->ft[T->nf], sizeof(T->ft[0]), "%s", ft);
                    T->fd[T->nf][0] = '\0';
                    T->nf++;
                    if (tIs(q + 1, ",")) q += 2;
                    else if (tIs(q + 1, ";") && q + 2 == e) break;
                    else return 0;
                }
                i = e;
                continue;
            }
            if (tIs(n, "=>") || (tIs(n, "{") && tIs(n + 1, "get") && (tIs(n + 2, "{") || tIs(n + 2, "=>")))) {
                if (T->nc >= 6) return 0;
                snprintf(T->cn[T->nc], sizeof(T->cn[0]), "%s", f);
                snprintf(T->ct[T->nc], sizeof(T->ct[0]), "%s", ft);
                snprintf(T->cf[T->nc], sizeof(T->cf[0]), "%s", f);
                T->nc++;
                i = e;
                continue;
            }
            if (T->nf >= 16) return 0;
            snprintf(T->fn[T->nf], sizeof(T->fn[0]), "%s", f);
            snprintf(T->ft[T->nf], sizeof(T->ft[0]), "%s", ft);
            T->fd[T->nf][0] = '\0';
            int eq = -1;
            if (tIs(n, "{")) {
                int c = closeOf(n);
                if (c < 0) return 0;
                for (int a = n + 1; a < c; a++)
                    if (!(tIs(a, "get") || tIs(a, "set") || tIs(a, "init") || tIs(a, ";") || isMod(a))) return 0;
                if (c + 1 < e && tIs(c + 1, "=")) eq = c + 1;
            } else if (tIs(n, "=")) eq = n;
            else if (!tIs(n, ";")) return 0;
            if (eq > 0) {
                int de = tIs(e - 1, ";") ? e - 1 : e;
                char dv[48], dt[16];
                if (!litDefault(eq + 1, de, dv, sizeof(dv), dt, sizeof(dt))) return 0;
                if (dt[0] && strcmp(dt, ft) && !(!strcmp(dt, "Int") && !strcmp(ft, "Real"))) return 0;
                if (dv[0] && !strcmp(ft, "Real") && !strcmp(dt, "Int")) {
                    size_t dl = strlen(dv);
                    snprintf(dv + dl, sizeof(dv) - dl, ".0");
                }
                snprintf(T->fd[T->nf], sizeof(T->fd[0]), "%s", dv);
            }
            T->nf++;
            i = e;
        }
    return 1;
}

/* a class of data in Aether: its type, and a function for each computed property */
static bool xClass(SCx *cx, int k, int to, SBuf *o) {
    STy *T = NULL;
    if (readClass(cx, k, to, &T) != 1 || !T) return false;
    bputf(o, "type %s {", T->name);
    for (int f = 0; f < T->nf; f++) bputf(o, " %s: %s;", T->fn[f], T->ft[f]);
    bput(o, " }");
    cx->forms |= CS_F_TYPE;
    if (!T->nc || g_rust) return o->ok;
    char pn[48];
    lowFirst(T->name, pn, sizeof(pn));
    int ob = findTop(k, to, "{");
    int cb = ob > 0 ? closeOf(ob) : -1;
    if (cb < 0) return false;
    int ci = 0;
    for (int i = ob + 1; i < cb;) {
        int e = memberEnd(i, cb);
        int m = skipMods(i);
        int te = typeEnd(m, e);
        int n = te > 0 ? te + 1 : -1;
        int xs = -1, xe = -1;
        if (n > 0 && tIs(n, "=>")) {
            xs = n + 1;
            xe = tIs(e - 1, ";") ? e - 1 : e;
        } else if (n > 0 && tIs(n, "{") && tIs(n + 1, "get") && tIs(n + 2, "=>")) {
            xs = n + 3;
            xe = findTop(xs, closeOf(n), ";");
        } else if (n > 0 && tIs(n, "{") && tIs(n + 1, "get") && tIs(n + 2, "{")) {
            xs = n + 3;
            if (tIs(xs, "return")) xs++;
            xe = findTop(xs, closeOf(n + 2), ";");
        } else if (g_java && n > 0 && tIs(n, "(") && tIs(n + 1, ")") && tIs(n + 2, "{") && tIs(n + 3, "return")) {
            xs = n + 4;
            xe = findTop(xs, closeOf(n + 2), ";");
        }
        if (xs > 0) {
            if (xe <= xs || ci >= T->nc) return false;
            int mark = cx->nv;
            char al[80];
            for (int f = 0; f < T->nf; f++) {
                snprintf(al, sizeof(al), "%s.%s", pn, T->fn[f]);
                bindAlias(cx, T->fn[f], T->ft[f], al);
            }
            for (int c = 0; c < T->nc; c++) {
                snprintf(al, sizeof(al), "%s(%s)", T->cf[c], pn);
                bindAlias(cx, T->cn[c], T->ct[c], al);
            }
            bindAlias(cx, "this", T->name, pn);
            XV x;
            int sl = g_lim;
            g_lim = xe;
            bool ok = xSub(cx, xs, xe, &x);
            g_lim = sl;
            dropAliases(cx, mark);
            if (!ok || x.opt || x.pipe || x.clo) return false;
            if (!strcmp(T->ct[ci], "Real")) asReal(&x);
            if (strcmp(x.t, T->ct[ci])) return false;
            bputf(o, " fn %s(%s: %s) -> %s { ret %s; }", T->cf[ci], pn, T->name, T->ct[ci], x.s);
            ci++;
            cx->forms |= CS_F_PROP;
        }
        i = e;
    }
    return o->ok;
}

/* a method's head from token k: `static int Score(string s) {`, `void Show() =>`; its name's token and `)` */
static bool methodHead(int k, int *nmTok, int *cp) {
    if (tIs(k, "return") || tIs(k, "await") || tIs(k, "throw") || tIs(k, "yield") || tIs(k, "new") || tIs(k, "else") ||
        tIs(k, "var") || tIs(k, "using") || tIs(k, "case"))
        return false;
    int te = tIs(k, "void") ? k + 1 : typeEnd(k, g_nt);
    if (te < 0 || te >= g_nt || g_t[te].k != CS_K_ID || isKeyword(te) || !tIs(te + 1, "(")) return false;
    int c = closeOf(te + 1);
    if (c < 0) return false;
    if (!(c == g_nt - 1 || tIs(c + 1, "{") || tIs(c + 1, "=>"))) return false;
    if (tIs(c + 1, "{") && c + 2 != g_nt) return false;
    *nmTok = te;
    *cp = c;
    return true;
}

/* the methods' heads, before the lines are read */
static void readMethod(SCx *cx, int l) {
    SLine *L = &cx->L[l];
    if (!lexRange(L->a, cx->L[L->spanEnd].b)) return;
    int k = skipMods(0), nt, cp;
    if (g_rust) {
        /* `fn f(a: &str) -> f64 {`, `fn main() {`: a function of Aether's, `main` kept; an `impl T`'s takes the T */
        char owner[48] = "";
        int p = L->parent;
        if (p) {
            rustImplOf(&cx->L[p], owner, sizeof(owner));
            if (!owner[0] && startsWord(afterMods(cx->L[p].a, cx->L[p].b), cx->L[p].b, "impl")) return;
            if (!lexRange(L->a, cx->L[L->spanEnd].b)) return;
            k = skipMods(0);
        }
        if (!rustFnHead(k, &nt, &cp)) return;
        char rn[48], an[48];
        tokText(nt, rn, sizeof(rn));
        if (owner[0]) rustMethodName(owner, rn, an, sizeof(an));
        else snprintf(an, sizeof(an), "%s", rn);
        if (findFn(cx, an) || cx->nf >= 32 || (owner[0] && !findTy(cx, owner) && !findEnum(cx, owner))) return;
        SFn *F = &cx->f[cx->nf];
        memset(F, 0, sizeof(*F));
        snprintf(F->name, sizeof(F->name), "%s", an);
        snprintf(F->owner, sizeof(F->owner), "%s", owner);
        snprintf(F->meth, sizeof(F->meth), "%s", rn);
        F->line = l;
        F->end = L->blockEnd ? L->blockEnd : l;
        snprintf(cx->selfTy, sizeof(cx->selfTy), "%s", owner);
        bool ok = rustReadFn(cx, F, nt, cp);
        cx->selfTy[0] = '\0';
        if (!ok) return;
        if (!strcmp(rn, "main") && (owner[0] || F->np || F->ret[0])) return;
        cx->nf++;
        return;
    }
    if (!methodHead(k, &nt, &cp)) return;
    char nm[48];
    tokText(nt, nm, sizeof(nm));
    if (!strcmp(nm, "Main") || (g_java && !strcmp(nm, "main"))) {
        /* the program's own: its head and its `}` go */
        L->wrap = 1;
        int be = L->blockEnd;
        if (be > l && cx->L[be].a + 1 == cx->L[be].b && *cx->L[be].a == '}') cx->L[be].wrap = 2;
        return;
    }
    if (findFn(cx, nm) || cx->nf >= 32) return;
    SFn *F = &cx->f[cx->nf];
    memset(F, 0, sizeof(*F));
    snprintf(F->name, sizeof(F->name), "%s", nm);
    F->line = l;
    F->end = tIs(cp + 1, "=>") ? l : (L->blockEnd ? L->blockEnd : l);
    for (int i = nt + 2; i < cp;) {
        int e = findTop(i, cp, ",");
        if (e < 0) e = cp;
        int de = findTop(i, e, "=");
        int pe = de > 0 ? de : e;
        if (tIs(i, "out") && !g_java && e == cp && de < 0 && tIs(k, "bool")) {
            /* the last parameter `out T x` of a `bool` method: the method gives `(T, Bool)` (round 1420) */
            int ote = typeEnd(i + 1, pe);
            if (ote != pe - 1 || g_t[ote].k != CS_K_ID ||
                !swType(cx, g_t[i + 1].a, g_t[ote - 1].b, F->ret, sizeof(F->ret)) || !strcmp(F->ret, "Text"))
                return;
            tokText(ote, F->outName, sizeof(F->outName));
            break;
        }
        int te = typeEnd(i, pe);
        if (tIs(i, "out") || tIs(i, "ref") || tIs(i, "params") || tIs(i, "this") || te < 0 || te != pe - 1 ||
            g_t[te].k != CS_K_ID || F->np >= 8)
            return;
        tokText(te, F->pn[F->np], sizeof(F->pn[0]));
        if (!swType(cx, g_t[i].a, g_t[te - 1].b, F->pt[F->np], sizeof(F->pt[0]))) return;
        F->np++;
        i = e + 1;
    }
    if (F->outName[0]) {
        if (nt != k + 1) return;
        F->opt = true;
    } else if (g_java && tIs(k, "Optional") && tIs(k + 1, "<") && tIs(nt - 1, ">") && nt - 1 > k + 2) {
        /* `static Optional<Loan> parse(String line)`: a function that gives `(Loan, Bool)` (round 1422) */
        if (!swType(cx, g_t[k + 2].a, g_t[nt - 2].b, F->ret, sizeof(F->ret)) || !strcmp(F->ret, "Text")) return;
        F->opt = true;
    } else if (!tIs(k, "void")) {
        int re = nt - 1;
        if (tIs(re, "?")) {
            F->opt = true;
            re--;
        }
        if (re < k || !swType(cx, g_t[k].a, g_t[re].b, F->ret, sizeof(F->ret))) return;
        if (F->opt && !strcmp(F->ret, "Text")) F->opt = false;
        if (g_java && !F->opt && strcmp(F->ret, "Int") && strcmp(F->ret, "Real") && strcmp(F->ret, "Bool"))
            /* a Java method that gives `null` on a line of its own body gives a pair (round 1424) */
            for (int q = l; q <= F->end && !F->opt; q++)
                if (hasText(cx->L[q].a, cx->L[q].b, "return null;")) F->opt = true;
    }
    cx->nf++;
}

/* a method's head in Aether: `fn Score(s: Text) -> Int {`; an expression-bodied one whole */
static int xMethod(SCx *cx, int l, int nt, int cp, SBuf *o) {
    char nm[48];
    tokText(nt, nm, sizeof(nm));
    SFn *F = findFn(cx, nm);
    if (g_rust) {
        /* an `impl`'s method has another name in Aether */
        F = NULL;
        for (int i = 0; i < cx->nf && !F; i++)
            if (cx->f[i].line == l) F = &cx->f[i];
    }
    if (!F || F->line != l) return CS_R_FAIL;
    bputf(o, "fn %s(", F->name);
    char ren[8][48];
    for (int p = 0; p < F->np; p++) {
        /* a parameter named as one of `Main`'s variables takes another name */
        ren[p][0] = '\0';
        for (int t = 0; t < cx->ntop; t++)
            if (g_rust ? !strcasecmp(cx->top[t], F->pn[p]) : !strcmp(cx->top[t], F->pn[p]))
                /* in Rust a `const LIMIT` and a parameter `limit`: Aether's names may not differ only by case */
                snprintf(ren[p], sizeof(ren[p]), "%sArg", F->pn[p]);
        bputf(o, "%s%s: %s", p ? ", " : "", ren[p][0] ? ren[p] : F->pn[p], F->pt[p]);
    }
    if (F->opt) bputf(o, ") -> (%s, Bool) {", F->ret);
    else bputf(o, ") -> %s {", F->ret[0] ? F->ret : "Void");
    if (F->outName[0]) {
        /* the `out` parameter is the pair's value, a local from the top */
        char zero[64];
        zeroOf(F->ret, zero, sizeof(zero));
        bputf(o, " let %s: %s = %s;", F->outName, F->ret, zero);
        SVar *ov = addVs(cx, F->outName, F->ret, F->end);
        if (ov) ov->line = l;
        cx->forms |= CS_F_OPT;
    }
    for (int p = 0; p < F->np; p++) {
        SVar *v = addVs(cx, F->pn[p], F->pt[p], F->end);
        if (v) {
            v->line = l;
            if (ren[p][0]) snprintf(v->alias, sizeof(v->alias), "%s", ren[p]);
        }
    }
    if (g_rust && F->self) {
        /* `self` is the first parameter */
        SVar *v = addVs(cx, "self", findEnum(cx, F->owner) ? "Text" : F->owner, F->end);
        if (v) {
            v->line = l;
            snprintf(v->alias, sizeof(v->alias), "%s", F->pn[0]);
        }
        cx->forms |= CS_F_PROP;
    }
    cx->forms |= CS_F_FUN;
    if (g_rust) {
        int ob = cp + 1;
        while (ob < g_nt && !tIs(ob, "{")) ob++;
        if (ob < g_nt - 1) {
            /* `fn is_error(&self) -> bool { self.status >= 500 }`: the body on its line, its value the `ret`; or
               `{ return E; }` (a model tester's TypeScript series, walked ahead of round 1440) */
            int e = g_nt - 1;
            if (!tIs(e, "}") || closeOf(ob) != e) return CS_R_FAIL;
            int bs = ob + 1, be = e;
            if (tIs(bs, "return") && tIs(e - 1, ";") && findTop(bs, e - 1, ";") < 0 && bs + 1 < e - 1) {
                bs++;
                be = e - 1;
            }
            if (findTop(bs, be, ";") >= 0 || !F->ret[0]) return CS_R_FAIL;
            cx->curFn = (int)(F - cx->f);
            char body[1300];
            SBuf b;
            binit(&b, body, sizeof(body));
            bool ok;
            if (F->opt) ok = rustOptTail(cx, bs, be, F, &b);
            else {
                XV x;
                int sl = g_lim;
                g_lim = be;
                ok = xSub(cx, bs, be, &x) && !x.opt && !x.clo && !x.pipe && !x.nil;
                g_lim = sl;
                if (ok && !strcmp(F->ret, "Real")) asReal(&x);
                if (ok && strcmp(x.t, F->ret)) ok = false;
                if (ok) bputf(&b, "ret %s;", x.s);
            }
            if (!ok || !b.ok) return CS_R_FAIL;
            if (cx->pre[0]) {
                bputf(o, " %s", cx->pre);
                cx->pre[0] = '\0';
            }
            bputf(o, " %s }", body);
            return o->ok ? CS_R_OK : CS_R_FAIL;
        }
    }
    if (tIs(cp + 1, "=>")) {
        int e = g_nt;
        while (e > cp + 2 && tIs(e - 1, ";")) e--;
        cx->curFn = (int)(F - cx->f);
        char body[1300];
        SBuf b;
        binit(&b, body, sizeof(body));
        bool ok;
        char swTy[64];
        if (F->ret[0] && !F->opt && findTop(cp + 2, e, "switch") > cp + 2)
            ok = xSwitchExpr(cx, cp + 2, e, "ret %s;", F->ret, swTy, sizeof(swTy), &b);
        else if (F->ret[0]) {
            XV x;
            ok = xSub(cx, cp + 2, e, &x) && !x.opt && !x.clo;
            if (ok && x.pipe) ok = settle(cx, &x, "items");
            if (ok && !strcmp(F->ret, "Real")) asReal(&x);
            if (ok) bputf(&b, "ret %s;", x.s);
        } else ok = xStmt(cx, cp + 2, e, &b);
        if (!ok || !b.ok) return CS_R_FAIL;
        if (cx->pre[0]) {
            /* what the value needs goes inside the function */
            bputf(o, " %s", cx->pre);
            cx->pre[0] = '\0';
        }
        bputf(o, " %s }", body);
    }
    return o->ok ? CS_R_OK : CS_R_FAIL;
}

static int curFnOf(SCx *cx, int l) {
    int best = -1;
    for (int i = 0; i < cx->nf; i++)
        if (cx->f[i].line < l && cx->f[i].end >= l && (best < 0 || cx->f[i].line > cx->f[best].line)) best = i;
    return best;
}

/* one line, or the statement that starts on it, in Aether */
static int xLine(SCx *cx, int l, SBuf *o, char *why, size_t wn) {
    SLine *L = &cx->L[l];
    cx->line = l;
    cx->curFn = curFnOf(cx, l);
    cx->pre[0] = '\0';
    cx->tpre[0] = '\0';
    cx->anon[0] = '\0';
    cx->declName[0] = '\0';
    cx->declTy[0] = '\0';
    if (g_rust) snprintf(cx->selfTy, sizeof(cx->selfTy), "%s", cx->curFn >= 0 ? cx->f[cx->curFn].owner : "");
    if (g_rust && L->wrap) {
        snprintf(why, wn, "Aether's functions stand alone: `impl T {` and its `}` go, and each method is a function "
                          "that takes the `T`");
        cx->forms |= CS_F_PROP;
        return CS_R_DEL;
    }
    if (L->wrap) {
        snprintf(why, wn, "%s", kWrapWhy);
        cx->forms |= CS_F_WRAP;
        return CS_R_DEL;
    }
    if (g_rust) {
        int rl = rustLine(cx, l, why, wn);
        if (rl >= 0) return rl;
    }
    if (startsWord(L->a, L->b, "using") && L->b > L->a && L->b[-1] == ';' && !hasText(L->a, L->b, "(") &&
        !hasWord(L->a, L->b, "var")) {
        snprintf(why, wn, "Aether's builtins need no `using`");
        cx->forms |= CS_F_IMPORT;
        return CS_R_DEL;
    }
    if (g_java && (startsWord(L->a, L->b, "import") || startsWord(L->a, L->b, "package")) && L->b[-1] == ';') {
        bool imp = startsWord(L->a, L->b, "import");
        snprintf(why, wn, "%s", imp ? "Aether's builtins need no `import`" : kWrapWhy);
        cx->forms |= imp ? CS_F_IMPORT : CS_F_WRAP;
        return CS_R_DEL;
    }
    if (startsWord(L->a, L->b, "namespace") && L->b[-1] == ';') {
        snprintf(why, wn, "%s", kWrapWhy);
        cx->forms |= CS_F_WRAP;
        return CS_R_DEL;
    }
    if (cx->curFn >= 0 && cx->f[cx->curFn].outName[0] && L->b - L->a < 120) {
        /* `move = null!;` of an `out` parameter: the function's head sets it (round 1420) */
        SFn *F = &cx->f[cx->curFn];
        char flat[128], want[160];
        int n = 0;
        for (const char *c = L->a; c < L->b; c++)
            if (*c != ' ' && *c != '\t') flat[n++] = *c;
        flat[n] = '\0';
        static const char *const nil[] = { "null!;", "null;", "default;", "default!;" };
        for (size_t i = 0; i < sizeof(nil) / sizeof(nil[0]); i++) {
            snprintf(want, sizeof(want), "%s=%s", F->outName, nil[i]);
            if (!strcmp(flat, want)) {
                char zero[64];
                zeroOf(F->ret, zero, sizeof(zero));
                snprintf(why, wn, "the `out` value is a variable the function sets at its head, `let %s: %s = %s;`",
                         F->outName, F->ret, zero);
                cx->forms |= CS_F_OPT;
                return CS_R_DEL;
            }
        }
    }
    if (startsWord(L->a, L->b, "type") && L->spanEnd > l && !L->aeth && !L->allman) {
        /* a C# class under Aether's word */
        if (!lexRange(L->a, cx->L[L->spanEnd].b)) return CS_R_FAIL;
        return xClass(cx, 0, g_nt, o) ? CS_R_OK : CS_R_FAIL;
    }
    if (g_rust ? rustAethLine(L) : aethLine(L)) {
        learnAeth(cx, l);
        return CS_R_SAME;
    }
    const char *end = L->spanEnd > l ? cx->L[L->spanEnd].b : L->b;
    if (!lexRange(L->a, end)) return CS_R_FAIL;
    if (!g_nt) return CS_R_SAME;
    if (g_go && tIs(0, "switch") && tIs(1, "{") && closeOf(1) == g_nt - 1) {
        /* Go's `switch`, its arms rewritten as an `if` chain: the chain */
        cx->forms |= CS_F_SWITCH;
        return xStmts(cx, 2, g_nt - 1, o) && o->ok ? CS_R_OK : CS_R_FAIL;
    }
    if (tIs(0, "}") && g_nt == 1) return CS_R_SAME;
    if (tIs(0, "}") && g_nt == 3 && tIs(1, "else") && tIs(2, "{")) return CS_R_SAME;
    if (tIs(0, "else") && g_nt == 2 && tIs(1, "{")) {
        bput(o, "else {");
        return CS_R_OK;
    }
    if (tIs(0, "else") && !L->opener) {
        /* `else if (c) x;` under the `if (c) y;` it goes with */
        bput(o, "else ");
        bool ok = tIs(1, "if") ? xIf(cx, 1, g_nt, o) : xBody(cx, 1, g_nt, NULL, o);
        if (ok && cx->pre[0]) ok = false;
        return ok && o->ok ? CS_R_OK : CS_R_FAIL;
    }
    int k = skipMods(0);
    if (tIs(k, "class") || tIs(k, "struct") || tIs(k, "record")) return xClass(cx, k, g_nt, o) ? CS_R_OK : CS_R_FAIL;
    if (tIs(k, "enum") && g_t[k + 1].k == CS_K_ID) {
        char en[48];
        tokText(k + 1, en, sizeof(en));
        SEnum *E = findEnum(cx, en);
        if (E && E->line == l) {
            snprintf(why, wn, "Aether has no `enum`: its cases are texts, `%s%s%s` is `%s`", E->name, g_rust ? "::" : ".",
                     E->cn[0], E->cr[0]);
            cx->forms |= CS_F_TYPE;
            return CS_R_DEL;
        }
    }
    if (tIs(k, "enum") || tIs(k, "interface")) return CS_R_FAIL;
    int nt, cp;
    if (g_rust ? rustFnHead(k, &nt, &cp) : methodHead(k, &nt, &cp)) return xMethod(cx, l, nt, cp, o);
    if (g_rust && L->opener) {
        /* `if c {`, `} else if c {`, `for x in &xs {`, `while c {`, `loop {` */
        int ob = g_nt - 1;
        if (!tIs(ob, "{")) return CS_R_FAIL;
        int s = 0;
        const char *lead = "";
        if (tIs(s, "}") && tIs(s + 1, "else")) {
            lead = "} else ";
            s += 2;
        } else if (tIs(s, "else")) {
            lead = "else ";
            s++;
        }
        int scope = L->blockEnd ? L->blockEnd : l;
        char head[1500];
        SBuf h;
        binit(&h, head, sizeof(head));
        bool ok = false;
        int sl = g_lim;
        if (tIs(s, "if") && !tIs(s + 1, "let") && ob > s + 1) {
            char cond[900];
            g_lim = ob;
            ok = xCond(cx, s + 1, ob, cond, sizeof(cond));
            if (ok) bputf(&h, "%sif %s {", lead, cond);
        } else if (tIs(s, "if") && tIs(s + 1, "let")) {
            char test[400];
            ok = rustIfLet(cx, s, ob, scope, NULL, test, sizeof(test));
            if (ok) bputf(&h, "%sif %s {", lead, test);
        } else if (!lead[0] && tIs(s, "for")) ok = rustForHead(cx, s, ob, scope, &h);
        else if (!lead[0] && tIs(s, "while") && !tIs(s + 1, "let") && ob > s + 1) {
            char cond[900];
            g_lim = ob;
            ok = xCond(cx, s + 1, ob, cond, sizeof(cond));
            if (ok) bputf(&h, "while %s {", cond);
        } else if (!lead[0] && tIs(s, "loop") && ob == s + 1) {
            bput(&h, "while true {");
            ok = true;
        }
        g_lim = sl;
        if (!ok || !h.ok) return CS_R_FAIL;
        if (lead[0] && cx->pre[0]) return CS_R_FAIL;
        bput(o, head);
        cx->forms |= CS_F_BLOCK;
        return o->ok ? CS_R_OK : CS_R_FAIL;
    }
    if (L->opener) {
        /* a block's head: `if (c) {`, `} else if (c) {`, `foreach (var x in xs) {`, `while (c) {` */
        int ob = g_nt - 1;
        if (!tIs(ob, "{")) return CS_R_FAIL;
        int s = 0;
        const char *lead = "";
        if (tIs(s, "}") && tIs(s + 1, "else")) {
            lead = "} else ";
            s += 2;
        } else if (tIs(s, "else")) {
            lead = "else ";
            s++;
        }
        if (!tIs(s + 1, "(") || closeOf(s + 1) != ob - 1) return CS_R_FAIL;
        int cpar = ob - 1;
        int scope = L->blockEnd ? L->blockEnd : l;
        char binds[600] = "", head[1500];
        SBuf h;
        binit(&h, head, sizeof(head));
        bool ok = false;
        int sl = g_lim;
        if (tIs(s, "if")) {
            char cond[900];
            g_lim = cpar;
            ok = xCond(cx, s + 2, cpar, cond, sizeof(cond));
            if (ok) bputf(&h, "%sif %s {", lead, cond);
        } else if (!lead[0] && (tIs(s, "foreach") || javaEach(s, cpar)))
            ok = xForeachHead(cx, s, cpar, scope, &h, binds, sizeof(binds));
        else if (!lead[0] && tIs(s, "for")) ok = xForHead(cx, s, cpar, scope, &h);
        else if (!lead[0] && tIs(s, "while")) {
            char cond[900];
            g_lim = cpar;
            ok = xCond(cx, s + 2, cpar, cond, sizeof(cond));
            if (ok) bputf(&h, "while %s {", cond);
        }
        g_lim = sl;
        if (!ok || !h.ok) return CS_R_FAIL;
        if (lead[0] && cx->pre[0]) return CS_R_FAIL;
        bput(o, head);
        if (binds[0]) bputf(o, " %s", binds);
        cx->forms |= CS_F_BLOCK;
        return o->ok ? CS_R_OK : CS_R_FAIL;
    }
    if (!xStmts(cx, k, g_nt, o)) return CS_R_FAIL;
    return o->ok ? CS_R_OK : CS_R_FAIL;
}

static bool endsWith(SLine *L, char c) { return L->b > L->a && L->b[-1] == c; }

/* the last line of a braceless head's statement: `foreach (...)` and the line under it, or -1 */
static int bracelessEnd(SCx *cx, int l) {
    int last = l + 40 > cx->n ? cx->n : l + 40;
    if (!lexRange(cx->L[l].a, cx->L[last].b)) return -1;
    int e = csStmtEnd(0, g_nt);
    if (e <= 0 || e > g_nt || !(tIs(e - 1, ";") || tIs(e - 1, "}"))) return -1;
    const char *p = g_t[e - 1].a;
    for (int m = l; m <= last; m++)
        if (p >= cx->L[m].a && p < cx->L[m].b) return m;
    return -1;
}

static int nextCode(SCx *cx, int l) {
    for (int m = l + 1; m <= cx->n; m++)
        if (cx->L[m].kind == CS_L_CODE) return m;
    return 0;
}

static SCx *planFor(const char *src) {
    SCx *cx = &g_scx;
    free(cx->L);
    memset(cx, 0, sizeof(*cx));
    cx->src = src;
    int n = 1;
    for (const char *c = src; *c; c++)
        if (*c == '\n') n++;
    if (n > SMAXL) return NULL;
    cx->L = (SLine *)calloc((size_t)n + 2, sizeof(SLine));
    if (!cx->L) return NULL;
    cx->n = n;
    const char *c = src, *oc = g_go || g_ts || g_cpp ? g_goOrig : NULL;
    bool inCmt = false;
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        L->ls = c;
        while (*c && *c != '\n') c++;
        L->le = c;
        if (*c) c++;
        codeOf(L->ls, L->le, &L->a, &L->b);
        L->oa = L->a;
        L->ob = L->b;
        if (oc) {
            /* Go: the line as written */
            const char *os = oc;
            while (*oc && *oc != '\n') oc++;
            codeOf(os, oc, &L->oa, &L->ob);
            if (*oc) oc++;
        }
        L->ind = 0;
        for (const char *p = L->ls; p < L->le && (*p == ' ' || *p == '\t'); p++) L->ind += *p == '\t' ? 4 : 1;
        /* a block comment over lines */
        if (inCmt) {
            L->kind = CS_L_CMT;
            if (hasText(L->ls, L->le, "*/")) inCmt = false;
            continue;
        }
        if (startsWith(L->a, L->b, "/*") && !hasText(L->a, L->b, "*/")) {
            inCmt = true;
            L->kind = CS_L_CMT;
            continue;
        }
        if (startsWith(L->a, L->b, "/*") && L->b - L->a >= 4 && L->b[-1] == '/' && L->b[-2] == '*') {
            L->kind = CS_L_CMT;
            continue;
        }
        if (L->a < L->b) L->kind = CS_L_CODE;
        else {
            const char *p = L->ls;
            while (p < L->le && isspace((unsigned char)*p)) p++;
            L->kind = p < L->le ? CS_L_CMT : CS_L_BLANK;
        }
    }
    /* blocks: each `{` line's `}` line, and the block that holds each line */
    int stack[256], sp = 0;
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        if (L->kind != CS_L_CODE) {
            L->parent = sp ? stack[sp - 1] : 0;
            continue;
        }
        const char *p = L->a;
        bool lead = true;
        L->parent = 0;
        for (; p < L->b; p++) {
            if (litAt(p, L->b)) {
                const char *e = litEnd(p, L->b);
                if (!e && *p == '\'' && p + 1 < L->b && (isalpha((unsigned char)p[1]) || p[1] == '_')) {
                    /* Rust's lifetime, `&'static str {` (round 1428) */
                    while (p + 1 < L->b && (isalnum((unsigned char)p[1]) || p[1] == '_')) p++;
                    continue;
                }
                if (!e) break;
                if (lead) {
                    L->parent = sp ? stack[sp - 1] : 0;
                    lead = false;
                }
                p = e - 1;
                continue;
            }
            if (*p == '}') {
                if (sp > 0) cx->L[stack[--sp]].blockEnd = l;
                if (lead) continue;
            } else if (!isspace((unsigned char)*p)) {
                if (lead) {
                    L->parent = sp ? stack[sp - 1] : 0;
                    lead = false;
                }
                if (*p == '{' && sp < 256) stack[sp++] = l;
            }
        }
        if (lead) L->parent = sp ? stack[sp - 1] : 0;
    }
    /* Allman: a head whose `{` is alone on the next line holds it */
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        if (L->kind != CS_L_CODE || endsWith(L, ';') || endsWith(L, '{') || endsWith(L, '}') || endsWith(L, ',')) continue;
        int m = nextCode(cx, l);
        if (!m || !spanIs(cx->L[m].a, cx->L[m].b, "{")) continue;
        bool head = isHeadLine(cx, L) || isClassLine(L) || startsWord(L->a, L->b, "namespace") || startsWord(L->a, L->b, "type") ||
                    startsWord(headWord(L), L->b, "switch");
        if (!head && lexRange(L->a, L->b)) {
            int nt, cp;
            head = methodHead(skipMods(0), &nt, &cp);
        }
        if (!head) continue;
        L->allman = true;
        L->spanEnd = m;
        L->blockEnd = cx->L[m].blockEnd;
        for (int k = l + 1; k <= m; k++) cx->L[k].inSpan = l;
    }
    /* the classes and methods first; for TypeScript the classes before the functions, since its rewrite puts the
       records it makes after the program (round 1398) */
    for (int pass = g_ts ? 0 : 1; pass < 2; pass++)
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        if (L->kind != CS_L_CODE || L->inSpan) continue;
        if (g_ts && (pass == 0) != (isClassLine(L) && !startsWord(L->a, L->b, "type") &&
                                    !startsWord(L->a, L->b, "namespace")))
            continue;
        if (!L->spanEnd) L->spanEnd = l;
        if (g_rust) {
            char owner[48];
            rustImplOf(L, owner, sizeof(owner));
            if (owner[0] && L->blockEnd > l && spanIs(cx->L[L->blockEnd].a, cx->L[L->blockEnd].b, "}")) {
                /* `impl T {`: its methods stand alone */
                L->wrap = 1;
                cx->L[L->blockEnd].wrap = 2;
                continue;
            }
        }
        if (startsWord(L->a, L->b, "namespace") && !endsWith(L, ';')) {
            L->wrap = 1;
            if (L->blockEnd > l && spanIs(cx->L[L->blockEnd].a, cx->L[L->blockEnd].b, "}")) cx->L[L->blockEnd].wrap = 2;
            continue;
        }
        if (startsWord(L->a, L->b, "type") && !hasText(L->a, L->b, "}")) {
            /* Aether's own `type T {` over lines, or a C# class under Aether's word */
            int be = L->blockEnd ? L->blockEnd : l;
            if (be <= l || !lexRange(L->a, cx->L[be].b)) continue;
            int ob = findTop(0, g_nt, "{"), cb = ob > 0 ? closeOf(ob) : -1;
            bool aeth = cb > 0;
            for (int k = ob + 1; aeth && k < cb;) {
                int e = findTop(k, cb, ";");
                if (e < 0) e = cb;
                if (g_t[k].k != CS_K_ID || !tIs(k + 1, ":")) aeth = false;
                k = e + 1;
            }
            STy *T;
            if (!aeth && readClass(cx, 0, g_nt, &T) == 2) {
                L->wrap = 1;
                if (spanIs(cx->L[be].a, cx->L[be].b, "}")) cx->L[be].wrap = 2;
                continue;
            }
            L->spanEnd = be;
            for (int k2 = l + 1; k2 <= be; k2++) cx->L[k2].inSpan = l;
            if (aeth) {
                L->aeth = true;
                learnAeth(cx, l);
            }
            continue;
        }
        if (isClassLine(L)) {
            int be = L->blockEnd ? L->blockEnd : l;
            if (startsWord(afterMods(L->a, L->b), L->b, "enum")) readCsEnum(cx, l);
            if (!lexRange(L->a, cx->L[be].b)) continue;
            STy *T;
            int k = skipMods(0);
            int r = (tIs(k, "class") || tIs(k, "struct") || tIs(k, "record")) ? readClass(cx, k, g_nt, &T) : 0;
            if (r == 2) {
                L->wrap = 1;
                if (be > l && spanIs(cx->L[be].a, cx->L[be].b, "}")) cx->L[be].wrap = 2;
            } else if (r == 1 || be > l) {
                /* a class of data is one statement; another class is still read as one */
                L->spanEnd = be;
                for (int k2 = l + 1; k2 <= be; k2++) cx->L[k2].inSpan = l;
            }
            continue;
        }
        readMethod(cx, l);
    }
    /* statements over several lines */
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        if (L->kind != CS_L_CODE || L->inSpan || L->wrap) continue;
        if (!L->spanEnd) L->spanEnd = l;
        if (L->spanEnd > l && !L->allman) continue;
        if (g_go && startsWord(L->a, L->b, "import") && endsWith(L, '(')) {
            /* Go's `import (` to its `)` */
            int m = l + 1;
            while (m <= n && !spanIs(cx->L[m].a, cx->L[m].b, ")") && m < l + 40) m++;
            if (m <= n && spanIs(cx->L[m].a, cx->L[m].b, ")")) {
                L->spanEnd = m;
                for (int k = l + 1; k <= m; k++) cx->L[k].inSpan = l;
            }
            continue;
        }
        if (g_rust ? rustAethLine(L) : aethLine(L)) continue;
        if (g_rust && (startsWith(L->a, L->b, "#[") || startsWith(L->a, L->b, "#!["))) continue;
        bool head = isHeadLine(cx, L);
        bool sw = startsWord(headWord(L), L->b, "switch") || (g_rust && startsWord(L->a, L->b, "match"));
        if (sw) {
            /* a `switch` is one statement */
            int be = L->blockEnd;
            if (be > l) {
                L->spanEnd = be;
                L->allman = false;
                for (int k = l + 1; k <= be; k++) cx->L[k].inSpan = l;
            }
            continue;
        }
        if (g_java && startsWord(headWord(L), L->b, "try") && endsWith(L, '{') && L->blockEnd > l) {
            /* Java's `try { ... } catch (E e) { ... }` is one statement */
            int m = L->blockEnd;
            bool closed = false;
            while (m < n && *cx->L[m].a == '}' && (hasWord(cx->L[m].a, cx->L[m].b, "catch") ||
                                                   hasWord(cx->L[m].a, cx->L[m].b, "finally"))) {
                if (endsWith(&cx->L[m], '{') && cx->L[m].blockEnd > m) m = cx->L[m].blockEnd;
                else {
                    /* `} catch (E e) { }` on one line */
                    closed = endsWith(&cx->L[m], '}');
                    break;
                }
            }
            if (m > L->blockEnd || closed) {
                L->spanEnd = m;
                L->allman = false;
                for (int k = l + 1; k <= m; k++) cx->L[k].inSpan = l;
                continue;
            }
        }
        if (L->allman) {
            L->opener = true;
            continue;
        }
        if (endsWith(L, '{') && (head || *L->a == '}')) {
            L->opener = true;
            continue;
        }
        if (g_rust && endsWith(L, '{') && !startsWord(L->a, L->b, "let") && !startsWord(L->a, L->b, "return") &&
            !hasText(L->a, L->b, " = ")) {
            /* Rust's heads: `fn f() {`, `impl T {`; a `let x = match s {` is one statement to its `};` */
            L->opener = true;
            continue;
        }
        if (endsWith(L, '{') && lexRange(L->a, L->b)) {
            int nt, cp;
            /* `static string Grade(double avg) => avg switch {` is one statement to its `};` */
            if (methodHead(skipMods(0), &nt, &cp) && !tIs(cp + 1, "=>")) {
                L->opener = true;
                continue;
            }
        }
        int net = netBrackets(L->a, L->b, NULL);
        if (head && net == 0 && (endsWith(L, ';') || endsWith(L, '}'))) continue;
        if (head && !endsWith(L, '{')) {
            int m = bracelessEnd(cx, l);
            if (m > l) {
                L->spanEnd = m;
                for (int k = l + 1; k <= m; k++) cx->L[k].inSpan = l;
            }
            continue;
        }
        if (*L->a == '}' || (net == 0 && (endsWith(L, ';') || endsWith(L, '}')))) continue;
        /* a statement goes on to the line that ends it with `;` */
        int d = net, m = l;
        while (m < n && m < l + 60) {
            if (d == 0 && endsWith(&cx->L[m], ';')) break;
            m++;
            if (cx->L[m].kind != CS_L_CODE) continue;
            d += netBrackets(cx->L[m].a, cx->L[m].b, NULL);
            if (d < 0) break;
        }
        if (d != 0 || !endsWith(&cx->L[m], ';') || m == l) continue;
        L->spanEnd = m;
        for (int k = l + 1; k <= m; k++) cx->L[k].inSpan = l;
    }
    /* the names `Main` (or the program's top) declares */
    for (int l = 1; l <= n && cx->ntop < 48; l++) {
        SLine *L = &cx->L[l];
        if (L->kind != CS_L_CODE || L->inSpan || L->wrap) continue;
        int p = L->parent;
        if (p && cx->L[p].inSpan) p = cx->L[p].inSpan;
        if (p && !cx->L[p].wrap) continue;
        if (!lexRange(L->a, cx->L[L->spanEnd > l ? L->spanEnd : l].b)) continue;
        int k = skipMods(0);
        char ty[64];
        bool nb;
        int nm = declAt(cx, k, g_nt, ty, sizeof(ty), &nb);
        if (nm == -1 && tIs(k, "let") && g_t[k + 1].k == CS_K_ID) nm = k + 1;
        if (nm == -1 && g_rust && (tIs(k, "const") || tIs(k, "static")) && g_t[k + 1].k == CS_K_ID) nm = k + 1;
        if (nm == -1 && tIs(k, "let") && tIs(k + 1, "(") && g_t[k + 2].k == CS_K_ID) nm = k + 2;
        if (nm < 0) continue;
        tokText(nm, cx->top[cx->ntop++], sizeof(cx->top[0]));
        /* `int a = 0, b = 0;` */
        for (int q = nm + 1, d = 0; q < g_nt && cx->ntop < 48; q++) {
            if (isOpen(q)) d++;
            else if (isClose(q)) d--;
            else if (d == 0 && tIs(q, ",") && g_t[q + 1].k == CS_K_ID && (tIs(q + 2, "=") || tIs(q + 2, ",") || tIs(q + 2, ";")))
                tokText(q + 1, cx->top[cx->ntop++], sizeof(cx->top[0]));
        }
    }
    for (int l = 1; l <= n; l++) {
        SLine *L = &cx->L[l];
        if (L->kind != CS_L_CODE || L->inSpan) {
            L->res = CS_R_SAME;
            continue;
        }
        SBuf o;
        binit(&o, L->xl, sizeof(L->xl));
        cx->forms = 0;
        cx->tail[0] = '\0';
        L->res = xLine(cx, l, &o, L->why, sizeof(L->why));
        if (L->res == CS_R_OK && !o.ok) L->res = CS_R_FAIL;
        if (L->res == CS_R_OK && (cx->pre[0] || cx->tpre[0])) {
            /* statements that go first */
            char tmp[SXL];
            snprintf(tmp, sizeof(tmp), "%s", L->xl);
            int r = snprintf(L->xl, sizeof(L->xl), "%s%s%s", cx->tpre, cx->pre, tmp);
            if (r < 0 || (size_t)r >= sizeof(L->xl)) L->res = CS_R_FAIL;
        }
        size_t xn = strlen(L->xl);
        while (xn && L->xl[xn - 1] == ' ') L->xl[--xn] = '\0';
        if (L->res == CS_R_OK && xn && cx->tail[0]) {
            size_t tl = strlen(cx->tail);
            if (xn + 1 + tl < sizeof(L->xl)) {
                L->xl[xn++] = ' ';
                memcpy(L->xl + xn, cx->tail, tl + 1);
                xn += tl;
            } else L->res = CS_R_FAIL;
        }
        if ((g_go || g_ts || g_cpp) && L->res == CS_R_SAME && L->spanEnd == l && !spanIs(L->oa, L->ob, "") && !spanIs(L->oa, L->ob, "}") &&
            !spanIs(L->a, L->b, "}")) {
            /* Go: a line its rewrite made Aether, `if length(xs) == 0 {`, is told as the rewrite */
            snprintf(L->xl, sizeof(L->xl), "%.*s", (int)(L->b - L->a), L->a);
            xn = strlen(L->xl);
            L->res = CS_R_OK;
        }
        /* a line that reads the same in both */
        if (L->res == CS_R_OK && L->spanEnd == l && spanIs(L->oa, L->ob, L->xl)) L->res = CS_R_SAME;
        if ((g_go || g_ts) && L->res == CS_R_OK && L->spanEnd == l && L->b - L->a == L->ob - L->oa && !memcmp(L->a, L->oa, (size_t)(L->b - L->a)) &&
            (startsWord(L->a, L->b, "let") || startsWord(L->a, L->b, "loop") || startsWord(L->a, L->b, "fx") ||
             startsWord(L->a, L->b, "ret")) &&
            (L->b[-1] == ';' || L->b[-1] == '{' || L->b[-1] == '}'))
            /* Go: a draft's own Aether line, `let total = 0;`, is Aether as it is */
            L->res = CS_R_SAME;
        if ((g_go || g_ts) && g_goAeth && l < g_goAethN && g_goAeth[l] && L->spanEnd == l && !L->inSpan)
            /* Go: a draft's own Aether line, which the rewrite gave the reader in Rust's words */
            L->res = CS_R_SAME;
        if (L->res == CS_R_OK && !xn) L->res = CS_R_FAIL;
        L->forms = cx->forms;
    }
    return cx;
}
/* ---- Go (a model tester's Go series, round 1382) ----
 *
 * Go is read as Rust is, after a rewrite of each line into Rust's words, line for line, so that each line keeps its
 * number: `x := e` is `let mut x = e;`, `type T struct {` is `struct T {`, `func f(a int) float64 {` is `fn f(a:
 * i64) -> f64 {`, `for _, x := range xs {` is `for x in &xs {`, `fmt.Printf` is `print!`, `xs = append(xs, x)` is
 * `xs.push(x);`, and a map's `m[k] += v` is the `entry` it stands for. A map's read `m[k]` is `get(m, k, 0)`, since
 * Go gives a missing key's zero value and Aether stops. A statement gets the `;` Go leaves out. `package` and
 * `import` stay as they are, and the hint deletes them. The hint tells the Aether of a rewritten line against the
 * Go line, so a line the rewrite changed is told even when its rewrite reads as Aether. */

typedef struct {
    char name[32];
    char vt[48];   /* its value's type, in Rust's words */
    char zero[16]; /* and that type's zero value */
} GoMapV;

typedef struct {
    GoMapV m[32];
    int nm;
    char ev[8][32], ok[8][40]; /* `err` of `n, err := strconv.Atoi(s)`, and the Bool that stands for it */
    int ne;
    char st[16][48]; /* the struct types */
    int ns;
    char sf[16][12][32]; /* each one's fields, in order */
    int nsf[16];
    char optFn[16][48]; /* the functions that give `(T, bool)`, or `(T, error)` */
    int nopt;
    char errFn[16][48]; /* those of them that give `(T, error)` (round 1430) */
    int nerr;
    bool inErr; /* the function being read gives `(T, error)` */
    char tupFn[16][48]; /* the functions that give two other values, `(int, int)` (walked ahead of round 1432) */
    int ntup;
    bool inTup; /* the function being read is one of them */
    char sbv[4][32]; /* the `strings.Builder`s */
    int nsb;
    char stk[128]; /* the braces open at a line's end: B a block, L a list literal, S another literal, T a struct */
    int sp;
    bool inImport, inOpt;
    bool openList; /* goX left a `[]T{` open at the line's end */
    char listTy[32]; /* that list's struct type, whose items may be `{...}` without it (round 1430) */
    char swTag[8][300]; /* a `switch`'s value, rewritten ("" for `switch {`), its arms so far, and its `default` */
    int swArm[8];
    bool swDef[8];
    int nsw;
} GoSt;

static PSCAL_THREAD_LOCAL GoSt g_gs;
static PSCAL_THREAD_LOCAL char *g_goText;

/* whether the program is Go: `package main`, `func main() {`, `fmt.Println`, `:=` */
static bool aetherLooksLikeGo(const char *src) {
    if (!src) return false;
    int strong = 0, weak = 0, aeth = 0;
    bool fmt = false; /* `fmt.Println`, Go's alone */
    for (const char *ls = src; *ls;) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *a = ls, *b = le;
        trim(&a, &b);
        ls = *le ? le + 1 : le;
        if (a >= b || startsWith(a, b, "//")) continue;
        if (startsWith(a, b, "fx {") || startsWord(a, b, "ret") || (startsWord(a, b, "loop") && hasWord(a, b, "in")) ||
            (startsWord(a, b, "let") && hasText(a, b, ": "))) {
            aeth++;
            continue;
        }
        /* other languages': Rust, C#, Java, Kotlin, Swift, Python, JavaScript, C++ */
        if (hasText(a, b, "println!") || hasText(a, b, "let mut ") || hasText(a, b, "Console.") ||
            hasText(a, b, "System.out") || startsWord(a, b, "def") || startsWord(a, b, "function") ||
            startsWith(a, b, "#include") || hasText(a, b, "console.log") || startsWord(a, b, "fun") ||
            startsWord(a, b, "using") || hasText(a, b, "std::"))
            return false;
        if (startsWord(a, b, "package") || startsWord(a, b, "func") || hasText(a, b, "fmt.Print") ||
            hasText(a, b, "fmt.Sprint") || startsWith(a, b, "import (") || startsWith(a, b, "import \"") ||
            hasText(a, b, ":= range") || hasText(a, b, "strconv.") || hasText(a, b, "strings.")) {
            if (hasText(a, b, "fmt.Print") || hasText(a, b, "fmt.Sprint")) fmt = true;
            strong++;
            continue;
        }
        if (hasText(a, b, ":=") || hasText(a, b, "[]string") || hasText(a, b, "map[string]") || hasText(a, b, "append(") ||
            hasWord(a, b, "nil"))
            weak++;
    }
    /* a draft with one Go line left, `fmt.Println(a.Label(), a.Total)` (a model tester's round 1384) */
    return strong >= 2 || (strong >= 1 && (weak >= 1 || aeth >= 3)) || (fmt && aeth >= 2);
}

/* a Go type in Rust's words: `[]string` is `Vec<String>`, `map[string]int` `HashMap<String, i64>` */
static bool goType(const char *a, const char *b, char *o, size_t n) {
    trim(&a, &b);
    while (a < b && *a == '*') a++;
    if (a >= b) return false;
    char e[64], v[64];
    if (b - a > 2 && a[0] == '[' && a[1] == ']') {
        if (!goType(a + 2, b, e, sizeof(e))) return false;
        snprintf(o, n, "Vec<%s>", e);
        return true;
    }
    if (startsWith(a, b, "map[")) {
        const char *c = a + 4;
        int d = 1;
        for (; c < b && d; c++) {
            if (*c == '[') d++;
            else if (*c == ']') d--;
        }
        if (d || !goType(a + 4, c - 1, e, sizeof(e)) || !goType(c, b, v, sizeof(v))) return false;
        snprintf(o, n, "HashMap<%s, %s>", e, v);
        return true;
    }
    static const struct {
        const char *g, *r;
    } t[] = { { "string", "String" }, { "int", "i64" },   { "int64", "i64" },   { "int32", "i64" },  { "int16", "i64" },
              { "int8", "i64" },      { "uint", "u64" },  { "uint64", "u64" },  { "uint32", "u64" }, { "float64", "f64" },
              { "float32", "f64" },   { "bool", "bool" } };
    for (size_t i = 0; i < sizeof(t) / sizeof(t[0]); i++)
        if (spanIs(a, b, t[i].g)) {
            snprintf(o, n, "%s", t[i].r);
            return true;
        }
    for (const char *c = a; c < b; c++)
        if (!wordCh(*c)) return false;
    if (!isupper((unsigned char)*a) || b - a >= (long)n) return false;
    snprintf(o, n, "%.*s", (int)(b - a), a);
    return true;
}

/* a Rust type's zero value, as Go gives it; "" for none */
static void goZero(const char *rt, char *o, size_t n) {
    if (!strcmp(rt, "i64") || !strcmp(rt, "u64")) snprintf(o, n, "0");
    else if (!strcmp(rt, "f64")) snprintf(o, n, "0.0");
    else if (!strcmp(rt, "String")) snprintf(o, n, "\"\"");
    else if (!strcmp(rt, "bool")) snprintf(o, n, "false");
    else o[0] = '\0';
}

static GoMapV *goMap(GoSt *g, const char *a, const char *b) {
    for (int i = 0; i < g->nm; i++)
        if (spanIs(a, b, g->m[i].name)) return &g->m[i];
    return NULL;
}

static void goAddMap(GoSt *g, const char *a, const char *b, const char *rt) {
    /* rt: `HashMap<K, V>` */
    if (g->nm >= 32 || b - a >= 32 || strncmp(rt, "HashMap<", 8)) return;
    GoMapV *m = goMap(g, a, b);
    if (!m) m = &g->m[g->nm++];
    snprintf(m->name, sizeof(m->name), "%.*s", (int)(b - a), a);
    const char *c = strchr(rt, ',');
    if (!c) return;
    c++;
    while (*c == ' ') c++;
    snprintf(m->vt, sizeof(m->vt), "%.*s", (int)(strlen(c) - 1), c);
    goZero(m->vt, m->zero, sizeof(m->zero));
    /* a map of lists: a missing key's list is empty (walked ahead of round 1432) */
    if (!m->zero[0] && !strncmp(m->vt, "Vec<", 4)) snprintf(m->zero, sizeof(m->zero), "Vec::new()");
}

static bool goIsStruct(GoSt *g, const char *a, const char *b) {
    for (int i = 0; i < g->ns; i++)
        if (spanIs(a, b, g->st[i])) return true;
    return false;
}

static int goStructIdx(GoSt *g, const char *a, const char *b) {
    for (int i = 0; i < g->ns; i++)
        if (spanIs(a, b, g->st[i])) return i;
    return -1;
}

/* struct si's fields from a line of them: `Min, Max float64` in Go, `A: T; B: T;` in a draft's Aether */
static void goAddFields(GoSt *g, int si, const char *a, const char *b, bool aeth) {
    if (si < 0) return;
    trim(&a, &b);
    for (const char *p = a; p + 1 < b; p++)
        if (p[0] == '/' && p[1] == '/') {
            b = p;
            trim(&a, &b);
            break;
        }
    if (aeth) {
        for (const char *p = a; p < b;) {
            while (p < b && (*p == ' ' || *p == ';')) p++;
            if (p >= b) return;
            const char *na = p;
            while (p < b && wordCh(*p)) p++;
            const char *nb = p;
            while (p < b && *p == ' ') p++;
            if (na == nb || p >= b || *p != ':') return;
            if (g->nsf[si] < 12) snprintf(g->sf[si][g->nsf[si]++], sizeof(g->sf[0][0]), "%.*s", (int)(nb - na), na);
            while (p < b && *p != ';') p++;
        }
        return;
    }
    const char *na[12], *nb[12];
    int n = 0;
    const char *p = a;
    for (;;) {
        while (p < b && (*p == ' ' || *p == '\t')) p++;
        const char *s = p;
        while (p < b && wordCh(*p)) p++;
        if (p == s) return;
        if (n < 12) {
            na[n] = s;
            nb[n] = p;
            n++;
        }
        while (p < b && (*p == ' ' || *p == '\t')) p++;
        if (p < b && *p == ',') {
            p++;
            continue;
        }
        break;
    }
    if (p >= b) return; /* an embedded type */
    for (int i = 0; i < n && g->nsf[si] < 12; i++)
        snprintf(g->sf[si][g->nsf[si]++], sizeof(g->sf[0][0]), "%.*s", (int)(nb[i] - na[i]), na[i]);
}

static bool goIsOptFn(GoSt *g, const char *a, const char *b) {
    for (int i = 0; i < g->nopt; i++)
        if (spanIs(a, b, g->optFn[i])) return true;
    return false;
}

static bool goIsErrFn(GoSt *g, const char *a, const char *b) {
    for (int i = 0; i < g->nerr; i++)
        if (spanIs(a, b, g->errFn[i])) return true;
    return false;
}

/* a function of a..b that gives `(T, bool)` (err false) or `(T, error)` */
static void goAddOptFn(GoSt *g, const char *a, const char *b, bool err) {
    if (g->nopt < 16 && !goIsOptFn(g, a, b)) snprintf(g->optFn[g->nopt++], sizeof(g->optFn[0]), "%.*s", (int)(b - a), a);
    if (err && g->nerr < 16 && !goIsErrFn(g, a, b)) snprintf(g->errFn[g->nerr++], sizeof(g->errFn[0]), "%.*s", (int)(b - a), a);
}

static bool goIsTupFn(GoSt *g, const char *a, const char *b) {
    for (int i = 0; i < g->ntup; i++)
        if (spanIs(a, b, g->tupFn[i])) return true;
    return false;
}

static void goAddTupFn(GoSt *g, const char *a, const char *b) {
    if (g->ntup < 16 && b - a < 48 && !goIsTupFn(g, a, b)) snprintf(g->tupFn[g->ntup++], sizeof(g->tupFn[0]), "%.*s", (int)(b - a), a);
}

static bool goIsSb(GoSt *g, const char *a, const char *b) {
    for (int i = 0; i < g->nsb; i++)
        if (spanIs(a, b, g->sbv[i])) return true;
    return false;
}

/* `err` of a line that gives it stands for the Bool ok: `err != nil` is `!ok` */
static void goBindErr(GoSt *g, const char *ea, const char *eb, const char *ok) {
    int slot = g->ne;
    for (int i = 0; i < g->ne; i++)
        if (spanIs(ea, eb, g->ev[i])) slot = i;
    if (slot >= 8) return;
    snprintf(g->ev[slot], sizeof(g->ev[0]), "%.*s", (int)(eb - ea), ea);
    snprintf(g->ok[slot], sizeof(g->ok[0]), "%s", ok);
    if (slot == g->ne) g->ne++;
}

/* the bracket that closes the one at c, within the line; NULL if none */
static const char *goClose(const char *c, const char *b) {
    char open = *c, close = open == '(' ? ')' : open == '[' ? ']' : '}';
    int d = 0;
    for (const char *p = c; p < b; p++) {
        if (*p == '"' || *p == '\'' || *p == '`') {
            const char *e = p + 1;
            while (e < b && *e != *p) e += *e == '\\' && *p != '`' ? 2 : 1;
            if (e >= b) return NULL;
            p = e;
            continue;
        }
        if (*p == open) d++;
        else if (*p == close && --d == 0) return p;
    }
    return NULL;
}

/* the top-level commas of a..b: the pieces' bounds */
static int goSplit(const char *a, const char *b, const char **pa, const char **pb, int max) {
    int n = 0, d = 0;
    const char *s = a;
    for (const char *p = a; p <= b; p++) {
        if (p < b && (*p == '"' || *p == '\'' || *p == '`')) {
            const char *e = p + 1;
            while (e < b && *e != *p) e += *e == '\\' && *p != '`' ? 2 : 1;
            p = e < b ? e : b - 1;
            continue;
        }
        if (p < b && (*p == '(' || *p == '[' || *p == '{')) d++;
        else if (p < b && (*p == ')' || *p == ']' || *p == '}')) d--;
        else if (p == b || (*p == ',' && d == 0)) {
            if (n >= max) return -1;
            pa[n] = s;
            pb[n] = p;
            trim(&pa[n], &pb[n]);
            n++;
            s = p + 1;
        }
    }
    if (n == 1 && pa[0] == pb[0]) return 0;
    return n;
}

static bool goX(GoSt *g, const char *a, const char *b, SBuf *o);
static bool goSortHead(const char *a, const char *b, char *xs, char *vi, char *vj);
static bool goCmpBody(const char *xs, const char *vi, const char *vj, const char **sa, const char **sb, int n, SBuf *o);

/* a Go format, `"%s: %d\n"`, as Rust's, `"{}: {}"`; nl: it ended with `\n` (taken off when strip) */
static bool goFmt(const char *a, const char *b, bool strip, bool *nl, SBuf *o) {
    trim(&a, &b);
    if (b - a < 2 || *a != '"' || b[-1] != '"') return false;
    const char *e = b - 1;
    *nl = false;
    if (strip && e - (a + 1) >= 2 && e[-2] == '\\' && e[-1] == 'n') {
        *nl = true;
        e -= 2;
    }
    bput(o, "\"");
    for (const char *c = a + 1; c < e; c++) {
        if (*c == '\\' && c + 1 < e) {
            bputn(o, c, 2);
            c++;
            continue;
        }
        if (*c == '{' || *c == '}') {
            bputn(o, c, 1);
            bputn(o, c, 1);
            continue;
        }
        if (*c != '%') {
            bputn(o, c, 1);
            continue;
        }
        c++;
        if (c >= e) return false;
        if (*c == '%') {
            bput(o, "%");
            continue;
        }
        /* the flags `-`, `+` and `0`, a width and a precision: `%-10s` is `{:<10}`, `%5d` `{:>5}` (Go puts a text on
           the right too), `%+.2f` `{:+.2}`, `%05d` `{:>05}` (a model tester's Go series, round 1430) */
        bool minus = false, plus = false, zero = false;
        for (; c < e && (*c == '-' || *c == '+' || *c == '0'); c++) {
            if (*c == '-') minus = true;
            else if (*c == '+') plus = true;
            else zero = true;
        }
        int width = 0, prec = -1;
        while (c < e && isdigit((unsigned char)*c) && width < 200) width = width * 10 + (*c++ - '0');
        if (c < e && *c == '.') {
            c++;
            prec = 0;
            while (c < e && isdigit((unsigned char)*c) && prec < 20) prec = prec * 10 + (*c++ - '0');
        }
        if (c >= e) return false;
        char verb = *c;
        if (verb == 'f' && prec < 0) prec = 6;
        if (!(verb == 'd' || verb == 's' || verb == 'v' || verb == 't' || verb == 'f') || (prec >= 0 && verb != 'f') ||
            (plus && verb != 'd' && verb != 'f') || (zero && (minus || plus || !width)))
            return false;
        if (!width && !plus && prec < 0) {
            bput(o, "{}");
            continue;
        }
        bput(o, "{:");
        if (width) bput(o, minus ? "<" : ">");
        if (plus) bput(o, "+");
        if (zero) bput(o, "0");
        if (width) bputf(o, "%d", width);
        if (prec >= 0) bputf(o, ".%d", prec);
        bput(o, "}");
        continue;
    }
    bput(o, "\"");
    return o->ok;
}

/* a call's arguments, a..b inside its parentheses, rewritten and joined */
static bool goArgs(GoSt *g, const char *a, const char *b, SBuf *o) {
    const char *pa[12], *pb[12];
    int n = goSplit(a, b, pa, pb, 12);
    if (n < 0) return false;
    for (int i = 0; i < n; i++) {
        if (i) bput(o, ", ");
        if (!goX(g, pa[i], pb[i], o)) return false;
    }
    return o->ok;
}

/* a list's items a..b, `{"ann", 7}, {"bob", 3}`, each `{...}` an `ty{...}` when ty is a struct's name (a model tester's
   Go series, round 1430); a trailing comma stays */
static bool goItems(GoSt *g, const char *ty, const char *a, const char *b, SBuf *o) {
    trim(&a, &b);
    bool trail = b > a && b[-1] == ',';
    if (trail) b--;
    const char *pa[24], *pb[24];
    int n = goSplit(a, b, pa, pb, 24);
    if (n < 0) return false;
    for (int i = 0; i < n; i++) {
        if (pa[i] == pb[i]) return false;
        if (i) bput(o, ", ");
        if (*pa[i] == '{' && ty && ty[0]) {
            char tmp[1200];
            int k = snprintf(tmp, sizeof(tmp), "%s%.*s", ty, (int)(pb[i] - pa[i]), pa[i]);
            if (k <= 0 || k >= (int)sizeof(tmp) || !goX(g, tmp, tmp + k, o)) return false;
        } else if (!goX(g, pa[i], pb[i], o))
            return false;
    }
    if (trail) bput(o, ",");
    return o->ok;
}

/* `fmt.Println(a, b)`, `fmt.Printf(f, a)`, `fmt.Print(a)` from p (the `(`): Rust's `println!` */
static bool goPrint(GoSt *g, const char *nm, const char *p, const char *b, SBuf *o) {
    const char *cp = goClose(p, b);
    if (!cp) return false;
    const char *pa[12], *pb[12];
    int n = goSplit(p + 1, cp, pa, pb, 12);
    if (n < 0) return false;
    bool nl = false;
    if (!strcmp(nm, "Printf") || !strcmp(nm, "Sprintf")) {
        if (n < 1) return false;
        bool sp = !strcmp(nm, "Sprintf");
        char f[1200];
        SBuf fb;
        binit(&fb, f, sizeof(f));
        if (!goFmt(pa[0], pb[0], !sp, &nl, &fb)) return false;
        bputf(o, "%s(%s", sp ? "format!" : nl ? "println!" : "print!", f);
        for (int i = 1; i < n; i++) {
            bput(o, ", ");
            if (!goX(g, pa[i], pb[i], o)) return false;
        }
        bput(o, ")");
        return o->ok;
    }
    if (strcmp(nm, "Println") && !(!strcmp(nm, "Print") && n == 1)) return false;
    /* Println's operands, a space between each */
    char f[1200];
    SBuf fb;
    binit(&fb, f, sizeof(f));
    bput(&fb, "\"");
    for (int i = 0; i < n; i++) {
        if (i) bput(&fb, " ");
        bool lit = *pa[i] == '"' && pb[i] - pa[i] >= 2 && pb[i][-1] == '"';
        for (const char *c = pa[i] + 1; lit && c < pb[i] - 1; c++)
            if (*c == '"' || *c == '{' || *c == '}') lit = false;
        if (lit) bputn(&fb, pa[i] + 1, (size_t)(pb[i] - pa[i] - 2));
        else bput(&fb, "{}");
    }
    bput(&fb, "\"");
    if (!fb.ok) return false;
    bputf(o, "%s(%s", !strcmp(nm, "Println") ? "println!" : "print!", n ? f : "");
    if (!n) bput(o, "\"\"");
    for (int i = 0; i < n; i++) {
        bool lit = *pa[i] == '"' && pb[i] - pa[i] >= 2 && pb[i][-1] == '"';
        for (const char *c = pa[i] + 1; lit && c < pb[i] - 1; c++)
            if (*c == '"' || *c == '{' || *c == '}') lit = false;
        if (lit) continue;
        bput(o, ", ");
        if (!goX(g, pa[i], pb[i], o)) return false;
    }
    bput(o, ")");
    return o->ok;
}

/* an expression in Rust's words, as far as the reader reads them */
static bool goX(GoSt *g, const char *a, const char *b, SBuf *o) {
    trim(&a, &b);
    g->openList = false;
    const char *c = a;
    while (c < b && o->ok) {
        if (*c == '"' || *c == '\'') {
            const char *e = c + 1;
            while (e < b && *e != *c) e += *e == '\\' ? 2 : 1;
            if (e >= b) return false;
            bputn(o, c, (size_t)(e + 1 - c));
            c = e + 1;
            continue;
        }
        if (*c == '`') {
            /* a raw string: Rust's quotes */
            const char *e = c + 1;
            while (e < b && *e != '`') e++;
            if (e >= b) return false;
            bput(o, "\"");
            for (const char *q = c + 1; q < e; q++) {
                if (*q == '"' || *q == '\\') bput(o, "\\");
                bputn(o, q, 1);
            }
            bput(o, "\"");
            c = e + 1;
            continue;
        }
        if (*c == '&' && c + 1 < b && identStart(c[1]) && (c == a || !wordCh(c[-1]))) {
            /* `&T{...}`: the value */
            const char *e = c + 1;
            while (e < b && wordCh(*e)) e++;
            if (e < b && *e == '{' && goIsStruct(g, c + 1, e)) {
                c++;
                continue;
            }
        }
        if (*c == '[' && c + 1 < b && c[1] == ']') {
            /* `[]T{a, b}` is `vec![a, b]`, `[]T{}` `Vec::new()`; over lines, `vec![` */
            const char *ob = c + 2;
            while (ob < b && *ob != '{' && *ob != '(') ob++;
            if (ob >= b || *ob != '{') return false;
            char rt[64], ety[32] = "";
            if (!goType(c + 2, ob, rt, sizeof(rt))) return false;
            {
                const char *ta = c + 2, *tb = ob;
                trim(&ta, &tb);
                if (goIsStruct(g, ta, tb) && tb - ta < (long)sizeof(ety)) snprintf(ety, sizeof(ety), "%.*s", (int)(tb - ta), ta);
            }
            const char *cb = goClose(ob, b);
            if (!cb) {
                const char *r = ob + 1;
                while (r < b && isspace((unsigned char)*r)) r++;
                if (r != b) return false;
                bput(o, "vec![");
                g->openList = true;
                snprintf(g->listTy, sizeof(g->listTy), "%s", ety);
                return o->ok;
            }
            const char *ia = ob + 1, *ib = cb;
            trim(&ia, &ib);
            if (ia == ib) bput(o, "Vec::new()");
            else {
                bput(o, "vec![");
                if (!goItems(g, ety, ia, ib, o)) return false;
                bput(o, "]");
            }
            c = cb + 1;
            continue;
        }
        if (*c == '[') {
            /* an index, or a slice `[a:b]` */
            const char *cb = goClose(c, b);
            if (!cb) return false;
            const char *pa[2], *pb[2];
            const char *colon = NULL;
            int d = 0;
            for (const char *p = c + 1; p < cb; p++) {
                if (*p == '"') {
                    const char *e = p + 1;
                    while (e < cb && *e != '"') e += *e == '\\' ? 2 : 1;
                    p = e;
                    continue;
                }
                if (*p == '(' || *p == '[' || *p == '{') d++;
                else if (*p == ')' || *p == ']' || *p == '}') d--;
                else if (*p == ':' && d == 0) colon = p;
            }
            bput(o, "[");
            if (colon) {
                pa[0] = c + 1;
                pb[0] = colon;
                pa[1] = colon + 1;
                pb[1] = cb;
                trim(&pa[0], &pb[0]);
                trim(&pa[1], &pb[1]);
                if (pa[0] == pb[0]) bput(o, "0");
                else if (!goX(g, pa[0], pb[0], o)) return false;
                bput(o, "..");
                /* `xs[1:]`, to the end (walked ahead of round 1432) */
                if (pa[1] != pb[1] && !goX(g, pa[1], pb[1], o)) return false;
            } else if (!goX(g, c + 1, cb, o))
                return false;
            bput(o, "]");
            c = cb + 1;
            continue;
        }
        if (identStart(*c) && (c == a || (!wordCh(c[-1]) && c[-1] != '.'))) {
            const char *e = c;
            while (e < b && (wordCh(*e) || (*e == '.' && e + 1 < b && identStart(e[1])))) e++;
            /* the last name of a selector, `m.Item`, is a field */
            const char *dot = memchr(c, '.', (size_t)(e - c));
            const char *p = e;
            while (p < b && *p == ' ') p++;
            bool call = p < b && *p == '(';
            char q[64];
            if (e - c >= (long)sizeof(q)) return false;
            snprintf(q, sizeof(q), "%.*s", (int)(e - c), c);
            if (dot && call && goIsSb(g, c, dot) && p + 1 < b && p[1] == ')' && (spanIs(dot + 1, e, "Len") || spanIs(dot + 1, e, "String"))) {
                /* a `strings.Builder`'s `Len()` and `String()`: the text's (walked ahead of round 1432) */
                bputf(o, "%.*s.%s()", (int)(dot - c), c, spanIs(dot + 1, e, "Len") ? "len" : "clone");
                c = p + 2;
                continue;
            }
            if (!dot && p == e && p < b && *p == '{') {
                /* `T{a, b}`: its fields by name, `T { A: a, B: b }` */
                int si = goStructIdx(g, c, e);
                const char *cb = si >= 0 ? goClose(p, b) : NULL;
                const char *ia = p + 1, *ib = cb;
                if (cb) trim(&ia, &ib);
                bool named = false;
                for (const char *x = ia; cb && x < ib && !named; x++) {
                    if (*x == '"') {
                        const char *y = x + 1;
                        while (y < ib && *y != '"') y += *y == '\\' ? 2 : 1;
                        x = y;
                        continue;
                    }
                    if (*x == ':') named = true;
                }
                if (cb && ia < ib && !named) {
                    const char *pa[12], *pb[12];
                    int n = goSplit(ia, ib, pa, pb, 12);
                    if (n != g->nsf[si]) return false;
                    bputf(o, "%s { ", q);
                    for (int i = 0; i < n; i++) {
                        bputf(o, "%s%s: ", i ? ", " : "", g->sf[si][i]);
                        if (!goX(g, pa[i], pb[i], o)) return false;
                    }
                    bput(o, " }");
                    c = cb + 1;
                    continue;
                }
            }
            if (call && !strncmp(q, "fmt.", 4)) {
                if (strcmp(q + 4, "Sprintf")) return false;
                const char *cp = goClose(p, b);
                if (!cp || !goPrint(g, q + 4, p, cp + 1, o)) return false;
                c = cp + 1;
                continue;
            }
            if (call && !strcmp(q, "strings.Fields")) {
                /* the words between runs of blanks (walked ahead of round 1432) */
                const char *cp = goClose(p, b);
                if (!cp) return false;
                bput(o, "(");
                if (!goX(g, p + 1, cp, o)) return false;
                bput(o, ").split_whitespace().collect::<Vec<String>>()");
                c = cp + 1;
                continue;
            }
            static const struct {
                const char *g, *a;
            } fns[] = { { "strings.Split", "split" },         { "strings.ToLower", "lower" },
                        { "strings.ToUpper", "upper" },       { "strings.TrimSpace", "trim" },
                        { "strings.Join", "join" },           { "strings.Contains", "contains" },
                        { "strings.HasPrefix", "starts_with" }, { "strings.HasSuffix", "ends_with" },
                        { "strings.ReplaceAll", "replace" },  { "strings.Repeat", "repeat" },
                        { "strconv.Itoa", "int_to_text" },    { "strconv.Atoi", "parse_int" },
                        { "len", "length" },                  { "float64", "real" },
                        { "int", "int" },                     { "math.Sqrt", "sqrt" },
                        { NULL, NULL } };
            bool done = false;
            for (int i = 0; call && fns[i].g && !done; i++)
                if (!strcmp(q, fns[i].g)) {
                    bput(o, fns[i].a);
                    c = p;
                    done = true;
                }
            if (done) continue;
            if (call && !strcmp(q, "strconv.ParseFloat")) {
                const char *cp = goClose(p, b);
                const char *pa[2], *pb[2];
                if (!cp || goSplit(p + 1, cp, pa, pb, 2) != 2) return false;
                bput(o, "parse_float(");
                if (!goX(g, pa[0], pb[0], o)) return false;
                bput(o, ")");
                c = cp + 1;
                continue;
            }
            if (call && !strcmp(q, "strings.Replace")) {
                const char *cp = goClose(p, b);
                const char *pa[4], *pb[4];
                if (!cp || goSplit(p + 1, cp, pa, pb, 4) != 4 || !spanIs(pa[3], pb[3], "-1")) return false;
                bput(o, "replace(");
                if (!goArgs(g, p + 1, pa[3] - 1, o)) return false;
                bput(o, ")");
                c = cp + 1;
                continue;
            }
            if (call && !strcmp(q, "strconv.FormatFloat")) {
                const char *cp = goClose(p, b);
                const char *pa[4], *pb[4];
                if (!cp || goSplit(p + 1, cp, pa, pb, 4) != 4 || !spanIs(pa[1], pb[1], "'f'")) return false;
                bput(o, "format_float(");
                if (!goX(g, pa[0], pb[0], o)) return false;
                bputf(o, ", %.*s)", (int)(pb[2] - pa[2]), pa[2]);
                c = cp + 1;
                continue;
            }
            if (call && !strcmp(q, "make")) {
                const char *cp = goClose(p, b);
                const char *pa[3], *pb[3];
                int n = cp ? goSplit(p + 1, cp, pa, pb, 3) : -1;
                char rt[64];
                if (n < 1 || !goType(pa[0], pb[0], rt, sizeof(rt))) return false;
                if (!strncmp(rt, "HashMap<", 8)) bput(o, "HashMap::new()");
                else if (!strncmp(rt, "Vec<", 4) && n >= 2 && spanIs(pa[1], pb[1], "0")) bput(o, "Vec::new()");
                else return false;
                c = cp + 1;
                continue;
            }
            if (!strcmp(q, "map") && p < b && *p == '[') {
                /* `map[K]V{}` */
                const char *ob = p;
                while (ob < b && *ob != '{') ob++;
                char rt[64];
                if (ob >= b || !goType(c, ob, rt, sizeof(rt))) return false;
                const char *cb = goClose(ob, b);
                if (!cb) return false;
                const char *ia = ob + 1, *ib = cb;
                trim(&ia, &ib);
                if (ia != ib) return false;
                bput(o, "HashMap::new()");
                c = cb + 1;
                continue;
            }
            if (!dot && p < b && *p == '[' && goMap(g, c, e)) {
                /* a map's read: Go's zero value for a missing key */
                GoMapV *m = goMap(g, c, e);
                const char *cb = goClose(p, b);
                if (!cb || !m->zero[0]) return false;
                bputf(o, "get(%s, ", m->name);
                if (!goX(g, p + 1, cb, o)) return false;
                bputf(o, ", %s)", m->zero);
                c = cb + 1;
                continue;
            }
            if (!dot) {
                /* `err != nil` is `!nOk` */
                for (int i = 0; i < g->ne; i++)
                    if (spanIs(c, e, g->ev[i])) {
                        const char *r = p;
                        if (startsWith(r, b, "!= nil")) {
                            bputf(o, "!%s", g->ok[i]);
                            c = r + 6;
                            done = true;
                        } else if (startsWith(r, b, "== nil")) {
                            bputf(o, "%s", g->ok[i]);
                            c = r + 6;
                            done = true;
                        } else
                            return false;
                        break;
                    }
                if (done) continue;
                if (spanIs(c, e, "nil") || spanIs(c, e, "append") || spanIs(c, e, "func")) return false;
            }
            if (dot && call && strncmp(q, "strings.", 8) && strncmp(q, "strconv.", 8) && strncmp(q, "math.", 5) &&
                strncmp(q, "sort.", 5) && strncmp(q, "os.", 3)) {
                /* a value's method: not Go's own, `x.Total()` */
                bputn(o, c, (size_t)(e - c));
                c = e;
                continue;
            }
            if (dot && call) return false;
            bputn(o, c, (size_t)(e - c));
            c = e;
            continue;
        }
        bputn(o, c, 1);
        c++;
    }
    return o->ok;
}

/* names a..b, `a, b`: the pieces */
static int goNames(const char *a, const char *b, const char **na, const char **nb, int max) {
    int n = goSplit(a, b, na, nb, max);
    for (int i = 0; i < n; i++) {
        if (na[i] >= nb[i]) return -1;
        for (const char *c = na[i]; c < nb[i]; c++)
            if (!wordCh(*c)) return -1;
    }
    return n;
}

/* `x := e`, `var x T = e`: one declaration; ty the Rust type or "" */
static bool goDecl(GoSt *g, const char *na, const char *nb, const char *ty, const char *ea, const char *eb, SBuf *o) {
    char rt[64] = "";
    if (ty) snprintf(rt, sizeof(rt), "%s", ty);
    if (ea) trim(&ea, &eb); /* `var m = map[string]int{}` (round 1430) */
    if (ea && ea < eb) {
        /* the type a literal says: `map[string]int{}`, `[]T{...}`, `make(...)` */
        const char *t0 = ea, *t1 = NULL;
        if (startsWith(ea, eb, "map[") || startsWith(ea, eb, "[]")) {
            t1 = ea;
            while (t1 < eb && *t1 != '{') t1++;
        } else if (startsWith(ea, eb, "make(")) {
            t0 = ea + 5;
            t1 = t0;
            int d = 0;
            while (t1 < eb && !(d == 0 && (*t1 == ',' || *t1 == ')'))) {
                if (*t1 == '[') d++;
                else if (*t1 == ']') d--;
                t1++;
            }
        }
        if (t1 && t1 < eb && !rt[0] && !goType(t0, t1, rt, sizeof(rt))) return false;
    }
    if (!strncmp(rt, "HashMap<", 8)) goAddMap(g, na, nb, rt);
    bputf(o, "let mut %.*s", (int)(nb - na), na);
    if (rt[0]) bputf(o, ": %s", rt);
    bput(o, " = ");
    if (ea && ea < eb) {
        if (!goX(g, ea, eb, o)) return false;
        if (g->openList) return o->ok;
    } else if (!strncmp(rt, "HashMap<", 8)) bput(o, "HashMap::new()");
    else if (!strncmp(rt, "Vec<", 4)) bput(o, "Vec::new()");
    else {
        char z[16];
        goZero(rt, z, sizeof(z));
        if (!z[0] && goIsStruct(g, rt, rt + strlen(rt))) {
            /* `var best Reading`: its zero value, every field's */
            bputf(o, "%s {};", rt);
            return o->ok;
        }
        if (!z[0]) return false;
        bput(o, !strcmp(rt, "String") ? "String::new()" : z);
    }
    bput(o, ";");
    return o->ok;
}

/* a `for` head's rest, a..b before its `{` */
static bool goFor(GoSt *g, const char *a, const char *b, SBuf *o) {
    trim(&a, &b);
    if (a == b) {
        bput(o, "loop {");
        return o->ok;
    }
    const char *rg = NULL;
    for (const char *c = a; c + 5 <= b && !rg; c++)
        if (startsWith(c, b, ":= range") || startsWith(c, b, "= range")) rg = c;
    if (rg) {
        const char *na[2], *nb[2];
        int n = goNames(a, rg, na, nb, 2);
        const char *ea = rg + (*rg == ':' ? 8 : 7), *eb = b;
        trim(&ea, &eb);
        if (n < 1) return false;
        bool isMap = goMap(g, ea, eb) != NULL;
        char x[600];
        SBuf xb;
        binit(&xb, x, sizeof(x));
        if (!goX(g, ea, eb, &xb)) return false;
        if (isMap) {
            /* goX read the map's name as itself */
            if (n == 1 || spanIs(na[1], nb[1], "_")) bputf(o, "for %.*s in keys(%s) {", (int)(nb[0] - na[0]), na[0], x);
            else bputf(o, "for (%.*s, %.*s) in &%s {", (int)(nb[0] - na[0]), na[0], (int)(nb[1] - na[1]), na[1], x);
            return o->ok;
        }
        if (n == 1) bputf(o, "for %.*s in 0..length(%s) {", (int)(nb[0] - na[0]), na[0], x);
        else if (spanIs(na[0], nb[0], "_")) bputf(o, "for %.*s in &%s {", (int)(nb[1] - na[1]), na[1], x);
        else bputf(o, "for (%.*s, %.*s) in %s.iter().enumerate() {", (int)(nb[0] - na[0]), na[0], (int)(nb[1] - na[1]),
                   na[1], x);
        return o->ok;
    }
    /* `i := 0; i < n; i++` */
    const char *s1 = memchr(a, ';', (size_t)(b - a));
    if (s1) {
        const char *s2 = memchr(s1 + 1, ';', (size_t)(b - s1 - 1));
        if (!s2) return false;
        const char *ia = a, *ib = s1, *ca = s1 + 1, *cb = s2, *pa = s2 + 1, *pb = b;
        trim(&ia, &ib);
        trim(&ca, &cb);
        trim(&pa, &pb);
        const char *as = NULL;
        for (const char *c = ia; c + 2 <= ib && !as; c++)
            if (startsWith(c, ib, ":=")) as = c;
        if (!as) return false;
        const char *va = ia, *vb = as;
        trim(&va, &vb);
        size_t vn = (size_t)(vb - va);
        if (!vn || (size_t)(cb - ca) <= vn || memcmp(ca, va, vn) || wordCh(ca[vn])) return false;
        if ((size_t)(pb - pa) != vn + 2 || memcmp(pa, va, vn) || strncmp(pa + vn, "++", 2)) return false;
        const char *op = ca + vn;
        while (op < cb && *op == ' ') op++;
        bool le = startsWith(op, cb, "<=");
        if (!le && !(startsWith(op, cb, "<") && !startsWith(op, cb, "<<"))) return false;
        bputf(o, "for %.*s in ", (int)vn, va);
        if (!goX(g, as + 2, ib, o)) return false;
        bput(o, le ? "..=" : "..");
        if (!goX(g, op + (le ? 2 : 1), cb, o)) return false;
        bput(o, " {");
        return o->ok;
    }
    bput(o, "while ");
    if (!goX(g, a, b, o)) return false;
    bput(o, " {");
    return o->ok;
}

/* `func f(a, b int, s string) float64 {` from the name: Rust's head */
static bool goFunc(GoSt *g, const char *a, const char *b, SBuf *o) {
    trim(&a, &b);
    const char *p = a;
    while (p < b && wordCh(*p)) p++;
    if (p == a || p >= b || *p != '(') return false;
    const char *cp = goClose(p, b);
    if (!cp || b[-1] != '{') return false;
    const char *ra = cp + 1, *rb = b - 1;
    trim(&ra, &rb);
    bputf(o, "fn %.*s(", (int)(p - a), a);
    const char *pa[12], *pb[12];
    int n = goSplit(p + 1, cp, pa, pb, 12);
    if (n < 0) return false;
    /* `a, b int`: a name with no type takes the next one's */
    char ty[12][64];
    for (int i = n - 1; i >= 0; i--) {
        const char *sp = memchr(pa[i], ' ', (size_t)(pb[i] - pa[i]));
        if (sp) {
            if (!goType(sp + 1, pb[i], ty[i], sizeof(ty[i]))) return false;
            pb[i] = sp;
        } else if (i == n - 1)
            return false;
        else
            snprintf(ty[i], sizeof(ty[i]), "%s", ty[i + 1]);
    }
    for (int i = 0; i < n; i++) {
        const char *nb = pb[i];
        while (nb > pa[i] && nb[-1] == ' ') nb--;
        if (ty[i][0] == 'V' || ty[i][0] == 'H') bputf(o, "%s%.*s: &%s", i ? ", " : "", (int)(nb - pa[i]), pa[i], ty[i]);
        else bputf(o, "%s%.*s: %s", i ? ", " : "", (int)(nb - pa[i]), pa[i], !strcmp(ty[i], "String") ? "&str" : ty[i]);
    }
    bput(o, ")");
    g->inOpt = g->inErr = g->inTup = false;
    /* a function's own `err`s: one of another function's is not this one's (round 1430) */
    g->ne = 0;
    if (ra < rb) {
        char rt[64];
        if (*ra == '(') {
            /* `(T, bool)`: Go's comma-ok, an `Option<T>`; `(T, error)` the same, `nil` its `true` (a model
               tester's Go series, round 1430) */
            const char *ta[3], *tb[3];
            const char *rc = goClose(ra, rb);
            int nt = rc && rc == rb - 1 ? goSplit(ra + 1, rc, ta, tb, 3) : -1;
            if (nt == 2 && !spanIs(ta[1], tb[1], "bool") && !spanIs(ta[1], tb[1], "error")) {
                /* `(int, int)`: Aether's pair (walked ahead of round 1432) */
                bput(o, " -> (");
                for (int i = 0; i < nt; i++) {
                    char pt[64];
                    if (!goType(ta[i], tb[i], pt, sizeof(pt)) || !strncmp(pt, "HashMap", 7)) return false;
                    bputf(o, "%s%s", i ? ", " : "", pt);
                }
                bput(o, ") {");
                g->inTup = true;
                goAddTupFn(g, a, p);
                return o->ok;
            }
            if (nt != 2 || !goType(ta[0], tb[0], rt, sizeof(rt))) return false;
            bputf(o, " -> Option<%s>", rt);
            g->inOpt = true;
            g->inErr = spanIs(ta[1], tb[1], "error");
            goAddOptFn(g, a, p, g->inErr);
        } else {
            if (!goType(ra, rb, rt, sizeof(rt))) return false;
            bputf(o, " -> %s", rt);
        }
    }
    bput(o, " {");
    return o->ok;
}

/* one simple statement, a..b, with its `;` */
static bool goSimple(GoSt *g, const char *a, const char *b, SBuf *o) {
    trim(&a, &b);
    if (a == b) return false;
    if (spanIs(a, b, "break") || spanIs(a, b, "continue")) {
        bputf(o, "%.*s;", (int)(b - a), a);
        return o->ok;
    }
    if (startsWord(a, b, "return")) {
        const char *ea = a + 6, *eb = b;
        trim(&ea, &eb);
        if (ea == eb) {
            bput(o, "return;");
            return o->ok;
        }
        const char *pa[3], *pb[3];
        int n = goSplit(ea, eb, pa, pb, 3);
        if (g->inOpt) {
            if (n != 2) return false;
            if (g->inErr ? !spanIs(pa[1], pb[1], "nil") : spanIs(pa[1], pb[1], "false")) bput(o, "return None;");
            else if (spanIs(pa[1], pb[1], g->inErr ? "nil" : "true")) {
                bput(o, "return Some(");
                if (!goX(g, pa[0], pb[0], o)) return false;
                bput(o, ");");
            } else
                return false;
            return o->ok;
        }
        if (g->inTup && n >= 2) {
            /* `return lo, hi`: the pair */
            bput(o, "return (");
            for (int i = 0; i < n; i++) {
                if (i) bput(o, ", ");
                if (!goX(g, pa[i], pb[i], o)) return false;
            }
            bput(o, ");");
            return o->ok;
        }
        if (n != 1) return false;
        bput(o, "return ");
        if (!goX(g, ea, eb, o)) return false;
        bput(o, ";");
        return o->ok;
    }
    if (startsWord(a, b, "var")) {
        /* `var x T`, `var x T = e`, `var x = e` */
        const char *c = a + 3;
        while (c < b && *c == ' ') c++;
        const char *na = c;
        while (c < b && wordCh(*c)) c++;
        const char *nb = c;
        if (na == nb) return false;
        const char *eq = memchr(c, '=', (size_t)(b - c));
        const char *ta = c, *tb = eq ? eq : b;
        trim(&ta, &tb);
        if (!eq && spanIs(ta, tb, "strings.Builder")) {
            /* `var sb strings.Builder`: a text it adds to (walked ahead of round 1432) */
            if (g->nsb >= 4 || nb - na >= 32) return false;
            snprintf(g->sbv[g->nsb++], sizeof(g->sbv[0]), "%.*s", (int)(nb - na), na);
            bputf(o, "let mut %.*s = String::new();", (int)(nb - na), na);
            return o->ok;
        }
        char rt[64] = "";
        if (ta < tb && !goType(ta, tb, rt, sizeof(rt))) return false;
        return goDecl(g, na, nb, rt[0] ? rt : NULL, eq ? eq + 1 : NULL, b, o);
    }
    if (startsWord(a, b, "const")) {
        const char *c = a + 5;
        while (c < b && *c == ' ') c++;
        const char *na = c;
        while (c < b && wordCh(*c)) c++;
        const char *nb = c;
        while (c < b && *c == ' ') c++;
        if (na == nb || c >= b || *c != '=') return false;
        const char *ea = c + 1, *eb = b;
        trim(&ea, &eb);
        const char *ty = *ea == '"' ? "&str" : memchr(ea, '.', (size_t)(eb - ea)) ? "f64" : "i64";
        bputf(o, "const %.*s: %s = ", (int)(nb - na), na, ty);
        if (!goX(g, ea, eb, o)) return false;
        bput(o, ";");
        return o->ok;
    }
    {
        /* `sb.WriteString(s)` of a `strings.Builder`: `sb.push_str(s)` */
        const char *d = a;
        while (d < b && wordCh(*d)) d++;
        if (d > a && d < b && *d == '.' && goIsSb(g, a, d)) {
            const char *ap = d + 12;
            const char *cp = startsWith(d, b, ".WriteString(") ? goClose(ap, b) : NULL;
            if (!cp || cp != b - 1) return false;
            const char *xa = ap + 1, *xb = cp;
            trim(&xa, &xb);
            bool simple = *xa == '"' || identStart(*xa);
            for (const char *x = xa + 1; simple && *xa != '"' && x < xb; x++)
                if (!wordCh(*x)) simple = false;
            bputf(o, "%.*s.push_str(%s", (int)(d - a), a, simple ? "" : "&(");
            if (!goX(g, xa, xb, o)) return false;
            bput(o, simple ? ");" : "));");
            return o->ok;
        }
    }
    /* the operator at the top: `:=`, `=`, `+=`, `++` */
    const char *op = NULL;
    int d = 0;
    for (const char *c = a; c < b && !op; c++) {
        if (*c == '"' || *c == '\'' || *c == '`') {
            const char *e = c + 1;
            while (e < b && *e != *c) e += *e == '\\' && *c != '`' ? 2 : 1;
            c = e;
            continue;
        }
        if (*c == '(' || *c == '[' || *c == '{') d++;
        else if (*c == ')' || *c == ']' || *c == '}') d--;
        else if (d == 0 && (startsWith(c, b, ":=") || (*c == '=' && c[1] != '=' && c > a && !strchr("=!<>:", c[-1])) ||
                            ((*c == '+' || *c == '-' || *c == '*' || *c == '/' || *c == '%') && c[1] == '=') ||
                            ((*c == '+' || *c == '-') && c[1] == *c)))
            op = c;
    }
    if (op && (*op == '+' || *op == '-') && op[1] == *op) {
        /* `n++`, `m[k]++` */
        const char *la = a, *lb = op;
        trim(&la, &lb);
        const char *br = memchr(la, '[', (size_t)(lb - la));
        if (br && goMap(g, la, br)) {
            GoMapV *m = goMap(g, la, br);
            const char *cb = goClose(br, lb);
            if (!cb || cb != lb - 1) return false;
            bputf(o, "*%s.entry(", m->name);
            if (!goX(g, br + 1, cb, o)) return false;
            bputf(o, ").or_insert(%s) %c= 1;", m->zero, *op);
            return o->ok;
        }
        if (!goX(g, la, lb, o)) return false;
        bputf(o, " %c= 1;", *op);
        return o->ok;
    }
    if (op && *op == ':') {
        const char *na[4], *nb[4], *ea[4], *eb[4];
        int n = goNames(a, op, na, nb, 4);
        int m = goSplit(op + 2, b, ea, eb, 4);
        if (n < 1) return false;
        if (n == 2 && m == 1 && (startsWith(ea[0], eb[0], "strconv.Atoi(") || startsWith(ea[0], eb[0], "strconv.ParseFloat("))) {
            /* `n, err := strconv.Atoi(s)` */
            bool real = startsWith(ea[0], eb[0], "strconv.ParseFloat(");
            const char *p = ea[0] + (real ? 18 : 12);
            const char *cp = goClose(p, eb[0]);
            if (!cp || cp != eb[0] - 1 || spanIs(na[0], nb[0], "_")) return false;
            const char *pa[2], *pb[2];
            int k = goSplit(p + 1, cp, pa, pb, 2);
            if (k != (real ? 2 : 1)) return false;
            char okn[40];
            snprintf(okn, sizeof(okn), "%.*sOk", (int)(nb[0] - na[0]), na[0]);
            bputf(o, "let (%.*s, %s) = %s(", (int)(nb[0] - na[0]), na[0], okn, real ? "try_parse_real" : "try_parse_int");
            if (!goX(g, pa[0], pb[0], o)) return false;
            bput(o, ");");
            int slot = g->ne;
            for (int i = 0; i < g->ne; i++)
                if (spanIs(na[1], nb[1], g->ev[i])) slot = i;
            if (slot < 8) {
                snprintf(g->ev[slot], sizeof(g->ev[0]), "%.*s", (int)(nb[1] - na[1]), na[1]);
                snprintf(g->ok[slot], sizeof(g->ok[0]), "%s", okn);
                if (slot == g->ne) g->ne++;
            }
            return o->ok;
        }
        if (n == 2 && m == 1) {
            const char *br = memchr(ea[0], '[', (size_t)(eb[0] - ea[0]));
            if (br && goMap(g, ea[0], br) && eb[0][-1] == ']') {
                /* `v, ok := m[k]` */
                GoMapV *mv = goMap(g, ea[0], br);
                char k[400];
                SBuf kb;
                binit(&kb, k, sizeof(k));
                if (!goX(g, br + 1, eb[0] - 1, &kb)) return false;
                bputf(o, "let mut %.*s = has(%s, %s);", (int)(nb[1] - na[1]), na[1], mv->name, k);
                if (!spanIs(na[0], nb[0], "_")) {
                    if (!mv->zero[0]) return false;
                    bputf(o, " let mut %.*s = get(%s, %s, %s);", (int)(nb[0] - na[0]), na[0], mv->name, k, mv->zero);
                }
                return o->ok;
            }
            const char *pp = ea[0];
            while (pp < eb[0] && wordCh(*pp)) pp++;
            if (pp < eb[0] && *pp == '(' && goIsErrFn(g, ea[0], pp)) {
                /* `b, err := f(x)`, a function that gives `(T, error)`: `err` is the Bool's negation (round 1430) */
                if (spanIs(na[0], nb[0], "_") || nb[0] - na[0] > 28) return false;
                char okn[40];
                snprintf(okn, sizeof(okn), "%.*sOk", (int)(nb[0] - na[0]), na[0]);
                bputf(o, "let (%.*s, %s) = ", (int)(nb[0] - na[0]), na[0], okn);
                if (!goX(g, ea[0], eb[0], o)) return false;
                bput(o, ";");
                if (!spanIs(na[1], nb[1], "_")) goBindErr(g, na[1], nb[1], okn);
                return o->ok;
            }
            if (pp < eb[0] && *pp == '(' && goIsTupFn(g, ea[0], pp)) {
                /* `lo, hi := minMax(xs)`, a function that gives two values (walked ahead of round 1432) */
                if (spanIs(na[0], nb[0], "_") || spanIs(na[1], nb[1], "_")) return false;
                bputf(o, "let (%.*s, %.*s) = ", (int)(nb[0] - na[0]), na[0], (int)(nb[1] - na[1]), na[1]);
                if (!goX(g, ea[0], eb[0], o)) return false;
                bput(o, ";");
                return o->ok;
            }
            if (pp < eb[0] && *pp == '(' && goIsOptFn(g, ea[0], pp)) {
                /* `v, ok := f(x)`, a function that gives `(T, bool)` */
                bputf(o, "let (%.*s, %.*s) = ", (int)(nb[0] - na[0]), na[0], (int)(nb[1] - na[1]), na[1]);
                if (!goX(g, ea[0], eb[0], o)) return false;
                bput(o, ";");
                return o->ok;
            }
            return false;
        }
        if (n != m) return false;
        for (int i = 0; i < n; i++) {
            if (i) bput(o, " ");
            if (!goDecl(g, na[i], nb[i], NULL, ea[i], eb[i], o)) return false;
            if (g->openList && i != n - 1) return false;
        }
        return o->ok;
    }
    if (op) {
        const char *la = a, *lb = op;
        trim(&la, &lb);
        bool plain = *op == '=';
        const char *ra = op + (plain ? 1 : 2), *rb = b;
        trim(&ra, &rb);
        const char *br = memchr(la, '[', (size_t)(lb - la));
        GoMapV *mv = br ? goMap(g, la, br) : NULL;
        if (mv) {
            const char *cb = goClose(br, lb);
            if (!cb || cb != lb - 1) return false;
            char k[400];
            SBuf kb;
            binit(&kb, k, sizeof(k));
            if (!goX(g, br + 1, cb, &kb)) return false;
            if (plain && startsWith(ra, rb, "append(")) {
                /* `m[k] = append(m[k], x)` */
                const char *cp = goClose(ra + 6, rb);
                const char *pa[3], *pb[3];
                if (!cp || cp != rb - 1 || goSplit(ra + 7, cp, pa, pb, 3) != 2 || spanIs(pa[0], pb[0], "") ||
                    (size_t)(pb[0] - pa[0]) != (size_t)(lb - la) || memcmp(pa[0], la, (size_t)(lb - la)))
                    return false;
                bputf(o, "%s.entry(%s).or_default().push(", mv->name, k);
                if (!goX(g, pa[1], pb[1], o)) return false;
                bput(o, ");");
                return o->ok;
            }
            if (plain) {
                bputf(o, "%s.insert(%s, ", mv->name, k);
                if (!goX(g, ra, rb, o)) return false;
                bput(o, ");");
                return o->ok;
            }
            if (!mv->zero[0]) return false;
            bputf(o, "*%s.entry(%s).or_insert(%s) %c= ", mv->name, k, mv->zero, *op);
            if (!goX(g, ra, rb, o)) return false;
            bput(o, ";");
            return o->ok;
        }
        const char *na[4], *nb[4], *ea[4], *eb[4];
        int n = goSplit(la, lb, na, nb, 4), m = goSplit(ra, rb, ea, eb, 4);
        if (n > 1) {
            /* `a, b = x, y`: one after the other, when no later value reads an earlier name */
            if (!plain || n != m) return false;
            for (int i = 1; i < n; i++)
                for (int j = 0; j < i; j++) {
                    char w[64];
                    if (nb[j] - na[j] >= (long)sizeof(w)) return false;
                    snprintf(w, sizeof(w), "%.*s", (int)(nb[j] - na[j]), na[j]);
                    if (hasWord(ea[i], eb[i], w)) return false;
                }
            for (int i = 0; i < n; i++) {
                if (i) bput(o, " ");
                if (!goX(g, na[i], nb[i], o)) return false;
                bput(o, " = ");
                if (!goX(g, ea[i], eb[i], o)) return false;
                bput(o, ";");
            }
            return o->ok;
        }
        if (plain && startsWith(ra, rb, "append(")) {
            /* `xs = append(xs, x)` */
            const char *cp = goClose(ra + 6, rb);
            const char *pa[6], *pb[6];
            int k = cp && cp == rb - 1 ? goSplit(ra + 7, cp, pa, pb, 6) : -1;
            if (k < 2 || (size_t)(pb[0] - pa[0]) != (size_t)(lb - la) || memcmp(pa[0], la, (size_t)(lb - la))) return false;
            for (int i = 1; i < k; i++) {
                if (i > 1) bput(o, " ");
                if (!goX(g, la, lb, o)) return false;
                bput(o, ".push(");
                if (!goX(g, pa[i], pb[i], o)) return false;
                bput(o, ");");
            }
            return o->ok;
        }
        if (!goX(g, la, lb, o)) return false;
        bputf(o, " %.*s ", plain ? 1 : 2, op);
        if (!goX(g, ra, rb, o)) return false;
        if (g->openList) return o->ok;
        bput(o, ";");
        return o->ok;
    }
    /* a call */
    if (startsWith(a, b, "fmt.")) {
        const char *p = a + 4;
        while (p < b && wordCh(*p)) p++;
        char nm[16];
        if (p - a - 4 >= (long)sizeof(nm) || p >= b || *p != '(' || goClose(p, b) != b - 1) return false;
        snprintf(nm, sizeof(nm), "%.*s", (int)(p - a - 4), a + 4);
        if (!goPrint(g, nm, p, b, o)) return false;
        bput(o, ";");
        return o->ok;
    }
    if (startsWith(a, b, "sort.Strings(") || startsWith(a, b, "sort.Ints(") || startsWith(a, b, "sort.Float64s(")) {
        const char *p = memchr(a, '(', (size_t)(b - a));
        if (goClose(p, b) != b - 1) return false;
        if (!goX(g, p + 1, b - 1, o)) return false;
        bput(o, ".sort();");
        return o->ok;
    }
    if (startsWith(a, b, "delete(")) return false;
    if (startsWith(a, b, "sort.Slice")) {
        /* `sort.Slice(xs, func(i, j int) bool { return xs[i].N < xs[j].N })` on one line */
        char xs[48], vi[16], vj[16];
        const char *ob = memchr(a, '{', (size_t)(b - a));
        if (!ob) return false;
        const char *cb = goClose(ob, b);
        if (!cb || !goSortHead(a, ob + 1, xs, vi, vj) || !spanIs(cb, b, "})")) return false;
        const char *sa[1] = { ob + 1 }, *sb[1] = { cb };
        trim(&sa[0], &sb[0]);
        bputf(o, "%s.sort_by(|a, b| ", xs);
        if (!goCmpBody(xs, vi, vj, sa, sb, 1, o)) return false;
        bput(o, ");");
        return o->ok;
    }
    if (!goX(g, a, b, o)) return false;
    bput(o, ";");
    return o->ok;
}

/* a comparator's `return` value, `xs[i].N > xs[j].N`, as Rust's `b.N.cmp(&a.N)` */
static bool goCmpKey(const char *xs, const char *vi, const char *vj, const char *a, const char *b, SBuf *o) {
    trim(&a, &b);
    const char *op = NULL;
    for (const char *c = a; c < b && !op; c++) {
        if (*c == '"') return false;
        if ((*c == '<' || *c == '>') && c[1] != '=' && c[1] != *c && (c == a || c[-1] != *c)) op = c;
    }
    if (!op) return false;
    const char *la = a, *lb = op, *ra = op + 1, *rb = b;
    trim(&la, &lb);
    trim(&ra, &rb);
    char pi[80], pj[80];
    snprintf(pi, sizeof(pi), "%s[%s]", xs, vi);
    snprintf(pj, sizeof(pj), "%s[%s]", xs, vj);
    bool lI = startsWith(la, lb, pi), lJ = startsWith(la, lb, pj);
    if (!lI && !lJ) return false;
    const char *ls = la + strlen(lI ? pi : pj), *rs;
    if (!startsWith(ra, rb, lI ? pj : pi)) return false;
    rs = ra + strlen(lI ? pj : pi);
    /* the same field on both sides */
    if (lb - ls != rb - rs || memcmp(ls, rs, (size_t)(lb - ls))) return false;
    for (const char *c = ls; c < lb; c++)
        if (!wordCh(*c) && *c != '.') return false;
    bool asc = lI == (*op == '<');
    bputf(o, "%c%.*s.cmp(&%c%.*s)", asc ? 'a' : 'b', (int)(lb - ls), ls, asc ? 'b' : 'a', (int)(lb - ls), ls);
    return o->ok;
}

/* `sort.Slice(xs, func(i, j int) bool {` at a..b: xs, i and j */
static bool goSortHead(const char *a, const char *b, char *xs, char *vi, char *vj) {
    const char *c = a;
    if (startsWith(c, b, "sort.SliceStable(")) c += 17;
    else if (startsWith(c, b, "sort.Slice(")) c += 11;
    else return false;
    const char *x0 = c;
    while (c < b && wordCh(*c)) c++;
    if (c == x0 || c - x0 >= 48 || !startsWith(c, b, ", func(")) return false;
    snprintf(xs, 48, "%.*s", (int)(c - x0), x0);
    c += 7;
    const char *i0 = c;
    while (c < b && wordCh(*c)) c++;
    if (c == i0 || c - i0 >= 16 || !startsWith(c, b, ", ")) return false;
    snprintf(vi, 16, "%.*s", (int)(c - i0), i0);
    c += 2;
    const char *j0 = c;
    while (c < b && wordCh(*c)) c++;
    if (c == j0 || c - j0 >= 16 || !startsWith(c, b, " int) bool {")) return false;
    snprintf(vj, 16, "%.*s", (int)(c - j0), j0);
    return true;
}

/* a comparator's body, its statements' code: `return k1`, or `if k != k { return k1 }` before `return k2` */
static bool goCmpBody(const char *xs, const char *vi, const char *vj, const char **sa, const char **sb, int n, SBuf *o) {
    int k = 0, keys = 0;
    while (k < n) {
        if (startsWord(sa[k], sb[k], "if") && sb[k][-1] == '{' && k + 2 < n && startsWord(sa[k + 1], sb[k + 1], "return") &&
            spanIs(sa[k + 2], sb[k + 2], "}")) {
            if (keys++) bput(o, ".then(");
            if (!goCmpKey(xs, vi, vj, sa[k + 1] + 6, sb[k + 1], o)) return false;
            if (keys > 1) bput(o, ")");
            k += 3;
            continue;
        }
        if (startsWord(sa[k], sb[k], "return") && k == n - 1) {
            if (keys++) bput(o, ".then(");
            if (!goCmpKey(xs, vi, vj, sa[k] + 6, sb[k], o)) return false;
            if (keys > 1) bput(o, ")");
            return o->ok;
        }
        return false;
    }
    return false;
}

/* whether Go puts a `;` after the line a..b */
static bool goSemi(const char *a, const char *b) {
    if (a >= b) return false;
    char e = b[-1];
    if (wordCh(e) || e == '"' || e == '\'' || e == '`' || e == ')' || e == ']' || e == '}') return true;
    return b - a >= 2 && (e == '+' || e == '-') && b[-2] == e;
}

/* one line of Go, code a..b, in Rust's words into o; false: the line stays as it is */
static bool goLine(GoSt *g, const char *a, const char *b, SBuf *o) {
    if (g->inImport) {
        if (spanIs(a, b, ")")) g->inImport = false;
        return false;
    }
    if (startsWord(a, b, "package")) return false;
    if (startsWord(a, b, "import")) {
        if (hasText(a, b, "(") && !hasText(a, b, ")")) g->inImport = true;
        return false;
    }
    char top = g->sp ? g->stk[g->sp - 1] : 'B';
    if (*a == '}') {
        /* a block's or a literal's end; what follows it on the line */
        if (g->sp) g->sp--;
        const char *r = a + 1;
        while (r < b && *r == ' ') r++;
        if (top == 'L') {
            g->listTy[0] = '\0';
            bput(o, "]");
            bputn(o, r, (size_t)(b - r));
            if (r == b || *r == ')') bput(o, ";");
            return o->ok;
        }
        if (top == 'S') {
            bput(o, "}");
            bputn(o, r, (size_t)(b - r));
            if (r == b || b[-1] == ')') bput(o, ";");
            return o->ok;
        }
        if (top == 'T') {
            bputn(o, a, (size_t)(b - a));
            return o->ok;
        }
        if (top == 'W') {
            /* a `switch`'s end: its last arm's */
            g->nsw--;
            if (r != b) return false;
            bput(o, g->swArm[g->nsw] ? "}}" : "}");
            return o->ok;
        }
        if (r == b) {
            bput(o, "}");
            return o->ok;
        }
        if (startsWord(r, b, "else")) {
            const char *s = r + 4;
            while (s < b && *s == ' ') s++;
            if (spanIs(s, b, "{")) {
                bput(o, "} else {");
                if (g->sp < 128) g->stk[g->sp++] = 'B';
                return o->ok;
            }
            if (startsWord(s, b, "if") && b[-1] == '{') {
                bput(o, "} else if ");
                if (!goX(g, s + 2, b - 1, o)) return false;
                bput(o, " {");
                if (g->sp < 128) g->stk[g->sp++] = 'B';
                return o->ok;
            }
        }
        return false;
    }
    if (top == 'T') {
        /* a struct's field: `Name string`, `A, B int` */
        const char *c = a;
        int nn = 0;
        while (c < b) {
            const char *na = c;
            while (c < b && wordCh(*c)) c++;
            if (na == c) return false;
            nn++;
            const char *nb = c;
            while (c < b && *c == ' ') c++;
            if (c < b && *c == ',') {
                bputf(o, "%.*s: @, ", (int)(nb - na), na);
                c++;
                while (c < b && *c == ' ') c++;
                continue;
            }
            const char *ta = c, *tb = b;
            const char *tag = memchr(ta, '`', (size_t)(tb - ta));
            if (tag) tb = tag;
            char rt[64];
            if (!goType(ta, tb, rt, sizeof(rt))) return false;
            bputf(o, "%.*s: %s,", (int)(nb - na), na, rt);
            /* the names before it take its type */
            char *s = o->s;
            for (char *q = strstr(s, "@"); q; q = strstr(s, "@")) {
                size_t rl = strlen(rt), tl = strlen(q + 1);
                if (o->u + rl >= o->n) return false;
                memmove(q + rl, q + 1, tl + 1);
                memcpy(q, rt, rl);
                o->u += rl - 1;
            }
            return o->ok && nn > 0;
        }
        return false;
    }
    if (top == 'L' || top == 'S') {
        /* a literal's item, `"a,in,5",`, or a struct's without its type, `{"ann", 7},` */
        if (top == 'L' && g->listTy[0] && *a == '{') {
            if (!goItems(g, g->listTy, a, b, o)) return false;
        } else if (!goX(g, a, b, o))
            return false;
        if (g->openList) {
            if (g->sp < 128) g->stk[g->sp++] = 'L';
        }
        return o->ok;
    }
    bool opens = b[-1] == '{';
    if (top == 'W' && (startsWord(a, b, "case") || startsWord(a, b, "default"))) {
        /* a `switch`'s arm: `case "a", "b":` is `if s == "a" || s == "b" {`, the next `} else if`, `default:` `} else {` */
        int w = g->nsw - 1;
        if (w < 0 || b[-1] != ':' || g->swDef[w]) return false;
        if (startsWord(a, b, "default")) {
            if (!spanIs(a, b, "default:")) return false;
            bput(o, g->swArm[w]++ ? "} else {" : "if (true) {");
            g->swDef[w] = true;
            return o->ok;
        }
        const char *pa[8], *pb[8];
        int n = goSplit(a + 4, b - 1, pa, pb, 8);
        if (n < 1) return false;
        bput(o, g->swArm[w]++ ? "} else if (" : "if (");
        for (int i = 0; i < n; i++) {
            if (i) bput(o, " || ");
            if (g->swTag[w][0]) bputf(o, "%s == ", g->swTag[w]);
            else if (n > 1) bput(o, "(");
            if (!goX(g, pa[i], pb[i], o)) return false;
            if (!g->swTag[w][0] && n > 1) bput(o, ")");
        }
        bput(o, ") {");
        return o->ok;
    }
    if (top == 'W' && (spanIs(a, b, "break") || spanIs(a, b, "fallthrough")))
        /* Go's `break` in a `switch` leaves the switch, an `if` chain's the loop */
        return false;
    if (startsWord(a, b, "switch") && opens) {
        const char *ta = a + 6, *tb = b - 1;
        trim(&ta, &tb);
        if (memchr(ta, ';', (size_t)(tb - ta)) || g->nsw >= 8 || g->sp >= 128) return false;
        char t[300];
        SBuf tb2;
        binit(&tb2, t, sizeof(t));
        if (ta < tb && !goX(g, ta, tb, &tb2)) return false;
        snprintf(g->swTag[g->nsw], sizeof(g->swTag[0]), "%s", ta < tb ? t : "");
        g->swArm[g->nsw] = 0;
        g->swDef[g->nsw] = false;
        g->nsw++;
        g->stk[g->sp++] = 'W';
        /* one statement to its `}`: the reader tells it whole, as the `if` chain its arms make */
        bput(o, "switch {");
        return o->ok;
    }
    if (startsWord(a, b, "type")) {
        const char *c = a + 4;
        while (c < b && *c == ' ') c++;
        const char *na = c;
        while (c < b && wordCh(*c)) c++;
        const char *nb = c;
        while (c < b && *c == ' ') c++;
        if (na == nb || !startsWord(c, b, "struct") || !opens) return false;
        if (!goIsStruct(g, na, nb) && g->ns < 16) snprintf(g->st[g->ns++], sizeof(g->st[0]), "%.*s", (int)(nb - na), na);
        bputf(o, "struct %.*s {", (int)(nb - na), na);
        if (g->sp < 128) g->stk[g->sp++] = 'T';
        return o->ok;
    }
    if (startsWord(a, b, "func")) {
        const char *c = a + 4;
        while (c < b && *c == ' ') c++;
        if (!opens) return false;
        if (*c == '(') {
            /* a method, `func (s Stats) Band() string {`: a function of the record, named as the Rust reader names
             * an `impl`'s (`statsBand`), so that it tells `s.Band()` as `statsBand(s)` */
            const char *rc = goClose(c, b);
            if (!rc) return false;
            const char *ra = c + 1, *rb = rc;
            trim(&ra, &rb);
            const char *sp = memchr(ra, ' ', (size_t)(rb - ra));
            if (!sp) return false;
            const char *ta = sp + 1, *tb = rb;
            trim(&ta, &tb);
            /* `(a *Acc)`: Aether passes a record by reference, so a function changes it as Go's pointer does */
            if (ta < tb && *ta == '*') ta++;
            if (!goIsStruct(g, ta, tb)) return false;
            const char *m = rc + 1;
            while (m < b && *m == ' ') m++;
            const char *me = m;
            while (me < b && wordCh(*me)) me++;
            if (me == m || *me != '(' || me - m >= 32 || tb - ta >= 48) return false;
            const char *pc = goClose(me, b);
            if (!pc) return false;
            const char *pa = me + 1, *pb = pc;
            trim(&pa, &pb);
            char tn[48], mn[32], fnm[96], syn[700];
            snprintf(tn, sizeof(tn), "%.*s", (int)(tb - ta), ta);
            snprintf(mn, sizeof(mn), "%.*s", (int)(me - m), m);
            rustMethodName(tn, mn, fnm, sizeof(fnm));
            int k = snprintf(syn, sizeof(syn), "%s(%.*s %s%s%.*s)%.*s", fnm, (int)(sp - ra), ra, tn, pa < pb ? ", " : "",
                             (int)(pb - pa), pa, (int)(b - pc - 1), pc + 1);
            if (k <= 0 || k >= (int)sizeof(syn) || !goFunc(g, syn, syn + k, o)) return false;
        } else if (!goFunc(g, c, b, o))
            return false;
        if (g->sp < 128) g->stk[g->sp++] = 'B';
        return o->ok;
    }
    if (startsWord(a, b, "for") && opens) {
        if (!goFor(g, a + 3, b - 1, o)) return false;
        if (g->sp < 128) g->stk[g->sp++] = 'B';
        return o->ok;
    }
    if (startsWord(a, b, "if") && opens) {
        const char *ca = a + 2, *cb = b - 1;
        trim(&ca, &cb);
        const char *semi = NULL;
        for (const char *c = ca; c < cb && !semi; c++) {
            if (*c == '"') {
                const char *e = c + 1;
                while (e < cb && *e != '"') e += *e == '\\' ? 2 : 1;
                c = e;
                continue;
            }
            if (*c == ';') semi = c;
        }
        if (semi) {
            /* `if _, ok := m[k]; ok {` */
            const char *ia = ca, *ib = semi;
            trim(&ia, &ib);
            const char *as = strstr(ia, ":=");
            if (as && as < ib && !startsWith(ia, ib, "_,")) {
                /* `if b, err := f(x); err == nil {` and `if v, ok := f(x); ok {`: Rust's `if let Some(b) = f(x) {` (a
                   model tester's Go series, round 1430) */
                const char *na[2], *nb[2];
                const char *ea = as + 2, *eb = ib;
                trim(&ea, &eb);
                const char *pp = ea;
                while (pp < eb && wordCh(*pp)) pp++;
                if (goNames(ia, as, na, nb, 2) != 2 || pp >= eb || *pp != '(' || !goIsOptFn(g, ea, pp) || eb[-1] != ')')
                    return false;
                bool err = goIsErrFn(g, ea, pp);
                const char *xa = semi + 1, *xb = cb;
                trim(&xa, &xb);
                char want[80];
                snprintf(want, sizeof(want), err ? "%.*s == nil" : "%.*s", (int)(nb[1] - na[1]), na[1]);
                if (!spanIs(xa, xb, want) || spanIs(na[0], nb[0], "_")) return false;
                bputf(o, "if let Some(%.*s) = ", (int)(nb[0] - na[0]), na[0]);
                if (!goX(g, ea, eb, o)) return false;
                bput(o, " {");
                if (g->sp < 128) g->stk[g->sp++] = 'B';
                return o->ok;
            }
            if (!as || as > ib || !startsWith(ia, ib, "_,")) return false;
            const char *va = ia + 2, *vb = as;
            trim(&va, &vb);
            const char *ea = as + 2, *eb = ib;
            trim(&ea, &eb);
            const char *br = memchr(ea, '[', (size_t)(eb - ea));
            GoMapV *mv = br ? goMap(g, ea, br) : NULL;
            if (!mv || eb[-1] != ']') return false;
            char k[400], hv[500], cond[600];
            SBuf kb;
            binit(&kb, k, sizeof(k));
            if (!goX(g, br + 1, eb - 1, &kb)) return false;
            snprintf(hv, sizeof(hv), "has(%s, %s)", mv->name, k);
            const char *xa = semi + 1, *xb = cb;
            trim(&xa, &xb);
            SBuf cbf;
            binit(&cbf, cond, sizeof(cond));
            for (const char *c = xa; c < xb;) {
                if ((size_t)(xb - c) >= (size_t)(vb - va) && !memcmp(c, va, (size_t)(vb - va)) &&
                    (c == xa || !wordCh(c[-1])) && (c + (vb - va) == xb || !wordCh(c[vb - va]))) {
                    bput(&cbf, hv);
                    c += vb - va;
                    continue;
                }
                bputn(&cbf, c, 1);
                c++;
            }
            if (!cbf.ok) return false;
            bput(o, "if ");
            if (!goX(g, cond, cond + strlen(cond), o)) return false;
            bput(o, " {");
        } else {
            bput(o, "if ");
            if (!goX(g, ca, cb, o)) return false;
            bput(o, " {");
        }
        if (g->sp < 128) g->stk[g->sp++] = 'B';
        return o->ok;
    }
    if (startsWord(a, b, "else") || startsWord(a, b, "switch") || startsWord(a, b, "case") ||
        startsWord(a, b, "default") || startsWord(a, b, "go") || startsWord(a, b, "defer") || startsWord(a, b, "select"))
        return false;
    if (opens) {
        /* a statement whose literal goes on over lines: `xs := []string{`, `moves = append(moves, Move{` */
        size_t u0 = o->u;
        if (goSimple(g, a, b, o) && g->openList) {
            if (g->sp < 128) g->stk[g->sp++] = 'L';
            return o->ok;
        }
        o->u = u0;
        if (o->n) o->s[u0] = '\0';
        o->ok = true;
        /* `xs = append(xs, T{`: the struct literal's `{`, its `})` later */
        if (hasText(a, b, "append(")) {
            const char *as = strstr(a, "= append(");
            if (!as || as > b) return false;
            const char *la = a, *lb = as;
            trim(&la, &lb);
            const char *pa = as + 9;
            const char *cm = memchr(pa, ',', (size_t)(b - pa));
            if (!cm || (size_t)(cm - pa) != (size_t)(lb - la) || memcmp(pa, la, (size_t)(lb - la))) return false;
            const char *sa = cm + 1, *sb = b - 1;
            trim(&sa, &sb);
            if (!goIsStruct(g, sa, sb)) return false;
            bputf(o, "%.*s.push(%.*s {", (int)(lb - la), la, (int)(sb - sa), sa);
            if (g->sp < 128) g->stk[g->sp++] = 'S';
            return o->ok;
        }
        return false;
    }
    return goSimple(g, a, b, o);
}

/* a line a draft already wrote in Aether: `let x: Int = 0;`, `loop x in xs {`, `fx { ... }`; what it declares is learnt */
static bool goAethLine(GoSt *g, const char *a, const char *b) {
    bool ty = startsWord(a, b, "type") && !hasWord(a, b, "struct");
    /* an `if` chain a draft wrote on one line, `if (c) { ret 1; } else { ret 2; }` */
    if ((startsWord(a, b, "if") || startsWord(a, b, "while")) && b[-1] == '}' && hasText(a, b, ";")) return true;
    if (!startsWord(a, b, "let") && !startsWord(a, b, "loop") && !startsWord(a, b, "fx") && !startsWord(a, b, "ret") &&
        !startsWord(a, b, "fn") && !ty)
        return false;
    if (ty) {
        const char *c = a + 4;
        while (c < b && *c == ' ') c++;
        const char *na = c;
        while (c < b && wordCh(*c)) c++;
        if (c > na && !goIsStruct(g, na, c) && g->ns < 16) snprintf(g->st[g->ns++], sizeof(g->st[0]), "%.*s", (int)(c - na), na);
        return true;
    }
    if (!startsWord(a, b, "let")) return true;
    const char *c = a + 3;
    while (c < b && *c == ' ') c++;
    if (*c == '(') {
        /* `let (n, nOk) = try_parse_int(s);`: a Go line's `err` after it is the Bool */
        const char *cm = memchr(c, ',', (size_t)(b - c)), *cp = memchr(c, ')', (size_t)(b - c));
        if (cm && cp && cm < cp && hasText(cp, b, "try_parse_") && g->ne < 8) {
            const char *oa = cm + 1, *ob = cp;
            trim(&oa, &ob);
            int slot = g->ne;
            for (int i = 0; i < g->ne; i++)
                if (!strcmp(g->ev[i], "err")) slot = i;
            snprintf(g->ev[slot], sizeof(g->ev[0]), "err");
            snprintf(g->ok[slot], sizeof(g->ok[0]), "%.*s", (int)(ob - oa), oa);
            if (slot == g->ne) g->ne++;
        }
        return true;
    }
    const char *na = c;
    while (c < b && wordCh(*c)) c++;
    const char *nb = c;
    while (c < b && *c == ' ') c++;
    if (na == nb || !startsWith(c, b, ": Map[Text, ")) return true;
    const char *va = c + 12, *vb = va;
    while (vb < b && *vb != ']') vb++;
    static const struct {
        const char *a, *r;
    } vt[] = { { "Int", "i64" }, { "Real", "f64" }, { "Text", "String" }, { "Bool", "bool" } };
    for (size_t i = 0; i < sizeof(vt) / sizeof(vt[0]); i++)
        if (spanIs(va, vb, vt[i].a)) {
            char rt[64];
            snprintf(rt, sizeof(rt), "HashMap<String, %s>", vt[i].r);
            goAddMap(g, na, nb, rt);
        }
    return true;
}

/* an Aether type in Rust's words: `Text[]` is `Vec<String>`, `Map[Text, Int]` `HashMap<String, i64>` */
static bool goAethType(const char *a, const char *b, SBuf *o) {
    trim(&a, &b);
    if (a >= b) return false;
    if (b - a > 2 && b[-1] == ']' && b[-2] == '[') {
        bput(o, "Vec<");
        if (!goAethType(a, b - 2, o)) return false;
        bput(o, ">");
        return o->ok;
    }
    if (startsWith(a, b, "Map[") && b[-1] == ']') {
        const char *pa[2], *pb[2];
        if (goSplit(a + 4, b - 1, pa, pb, 2) != 2) return false;
        bput(o, "HashMap<");
        if (!goAethType(pa[0], pb[0], o)) return false;
        bput(o, ", ");
        if (!goAethType(pa[1], pb[1], o)) return false;
        bput(o, ">");
        return o->ok;
    }
    if (*a == '(' && b[-1] == ')') {
        const char *pa[6], *pb[6];
        int n = goSplit(a + 1, b - 1, pa, pb, 6);
        if (n < 2) return false;
        bput(o, "(");
        for (int i = 0; i < n; i++) {
            if (i) bput(o, ", ");
            if (!goAethType(pa[i], pb[i], o)) return false;
        }
        bput(o, ")");
        return o->ok;
    }
    for (const char *c = a; c < b; c++)
        if (!wordCh(*c)) return false;
    bput(o, spanIs(a, b, "Text") ? "String" : spanIs(a, b, "Int") ? "i64" : spanIs(a, b, "Real") ? "f64" : spanIs(a, b, "Bool") ? "bool" : "");
    if (!spanIs(a, b, "Text") && !spanIs(a, b, "Int") && !spanIs(a, b, "Real") && !spanIs(a, b, "Bool")) bputn(o, a, (size_t)(b - a));
    return o->ok;
}

/* `A: T; B: U;`, a type's fields, as Rust's `A: T, B: U,` */
static bool goAethFields(const char *a, const char *b, SBuf *o) {
    bool any = false;
    for (const char *p = a; p < b;) {
        while (p < b && (*p == ' ' || *p == '\t' || *p == ';')) p++;
        if (p >= b) break;
        const char *colon = memchr(p, ':', (size_t)(b - p));
        const char *semi = memchr(p, ';', (size_t)(b - p));
        if (!semi) semi = b;
        if (!colon || colon > semi) return false;
        if (any) bput(o, " ");
        bputn(o, p, (size_t)(colon - p));
        bput(o, ": ");
        if (!goAethType(colon + 1, semi, o)) return false;
        bput(o, ",");
        any = true;
        p = semi;
    }
    return any && o->ok;
}

/* a draft's Aether line in Rust's words, for the reader to learn its names and types from: `type`, `let`, `fn`,
 * `loop`; false to keep it as it is. The hint never tells it. */
static bool goAethRust(const char *a, const char *b, bool inType, SBuf *o) {
    trim(&a, &b);
    if (inType) return *a != '}' && goAethFields(a, b, o);
    if (startsWord(a, b, "type")) {
        const char *ob = memchr(a, '{', (size_t)(b - a));
        if (!ob) return false;
        const char *na = a + 4, *nb = ob;
        trim(&na, &nb);
        bputf(o, "struct %.*s {", (int)(nb - na), na);
        if (b[-1] == '{') return o->ok;
        if (b[-1] != '}') return false;
        bput(o, " ");
        if (!goAethFields(ob + 1, b - 1, o)) return false;
        bput(o, " }");
        return o->ok;
    }
    if (startsWord(a, b, "let") && b[-1] == ';') {
        const char *c = a + 3;
        while (c < b && *c == ' ') c++;
        if (*c == '(') return false; /* `let (n, nOk) = ...;` reads as Rust already */
        const char *eq = NULL;
        for (const char *p = c; p < b && !eq; p++)
            if (*p == '=' && p[1] != '=' && p[-1] != '!' && p[-1] != '<' && p[-1] != '>') eq = p;
        const char *colon = memchr(c, ':', (size_t)(b - c));
        if (!eq || !colon || colon > eq) return false;
        const char *na = c, *nb = colon;
        trim(&na, &nb);
        bputf(o, "let mut %.*s: ", (int)(nb - na), na);
        if (!goAethType(colon + 1, eq, o)) return false;
        bput(o, " = ");
        const char *ea = eq + 1, *eb = b - 1;
        trim(&ea, &eb);
        if (spanIs(ea, eb, "[]")) bput(o, "Vec::new()");
        else if (spanIs(ea, eb, "{}")) bput(o, "HashMap::new()");
        else {
            if (*ea == '[') bput(o, "vec!");
            /* `new T { A: a }` is `T { A: a }` */
            for (const char *p = ea; p < eb;) {
                if (*p == '"') {
                    const char *e = p + 1;
                    while (e < eb && *e != '"') e += *e == '\\' ? 2 : 1;
                    if (e >= eb) return false;
                    bputn(o, p, (size_t)(e + 1 - p));
                    p = e + 1;
                    continue;
                }
                if (startsWord(p, eb, "new") && (p == ea || !wordCh(p[-1]))) {
                    p += 3;
                    while (p < eb && *p == ' ') p++;
                    continue;
                }
                bputn(o, p, 1);
                p++;
            }
        }
        bput(o, ";");
        return o->ok;
    }
    if (startsWord(a, b, "fn") && b[-1] == '{') {
        const char *op = memchr(a, '(', (size_t)(b - a));
        const char *cp = op ? goClose(op, b) : NULL;
        if (!cp) return false;
        bputf(o, "%.*s(", (int)(op - a), a);
        const char *pa[12], *pb[12];
        int n = op + 1 < cp ? goSplit(op + 1, cp, pa, pb, 12) : 0;
        if (n < 0) return false;
        for (int i = 0; i < n; i++) {
            const char *colon = memchr(pa[i], ':', (size_t)(pb[i] - pa[i]));
            if (!colon) return false;
            bputf(o, "%s%.*s: ", i ? ", " : "", (int)(colon - pa[i]), pa[i]);
            if (!goAethType(colon + 1, pb[i], o)) return false;
        }
        bput(o, ")");
        const char *ra = cp + 1, *rb = b - 1;
        trim(&ra, &rb);
        if (startsWith(ra, rb, "->")) {
            ra += 2;
            trim(&ra, &rb);
            const char *pa2[3], *pb2[3];
            if (*ra == '(' && rb[-1] == ')' && goSplit(ra + 1, rb - 1, pa2, pb2, 3) == 2 && spanIs(pa2[1], pb2[1], "Bool")) {
                /* `-> (T, Bool)` is the reader's `Option<T>` */
                bput(o, " -> Option<");
                if (!goAethType(pa2[0], pb2[0], o)) return false;
                bput(o, ">");
            } else if (!spanIs(ra, rb, "Void")) {
                bput(o, " -> ");
                if (!goAethType(ra, rb, o)) return false;
            }
        } else if (ra < rb)
            return false;
        bput(o, " {");
        return o->ok;
    }
    if (startsWord(a, b, "loop") && b[-1] == '{') {
        const char *ia = a + 4;
        while (ia < b && *ia == ' ') ia++;
        const char *in = ia;
        while (in < b && wordCh(*in)) in++;
        const char *xa = in;
        while (xa < b && *xa == ' ') xa++;
        if (in == ia || !startsWord(xa, b, "in")) return false;
        const char *ea = xa + 2, *eb = b - 1;
        trim(&ea, &eb);
        bool range = false;
        for (const char *p = ea; p + 1 < eb; p++)
            if (p[0] == '.' && p[1] == '.') range = true;
        bool word = true;
        for (const char *p = ea; p < eb; p++)
            if (!wordCh(*p)) word = false;
        bputf(o, "for %.*s in %s%.*s {", (int)(in - ia), ia, word && !range ? "&" : "", (int)(eb - ea), ea);
        return o->ok;
    }
    return false;
}

/* the program in Rust's words, line for line; NULL if it cannot be */
static const char *goRewrite(const char *src) {
    free(g_goText);
    g_goText = NULL;
    size_t sl = strlen(src);
    size_t cap = sl * 3 + 4096;
    char *out = (char *)malloc(cap);
    if (!out) return NULL;
    GoSt *g = &g_gs;
    memset(g, 0, sizeof(*g));
    int cur = -1; /* the struct whose fields the pre-scan is reading */
    int nl = 1;
    for (const char *p = src; *p; p++) nl += *p == '\n';
    free(g_goAeth);
    g_goAeth = (unsigned char *)calloc((size_t)nl + 2, 1);
    g_goAethN = g_goAeth ? nl + 2 : 0;
    int lno = 0;
    /* the struct types and the maps first, for the lines before their use */
    for (const char *ls = src; *ls;) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *a = ls, *b = le;
        trim(&a, &b);
        ls = *le ? le + 1 : le;
        /* a function that gives `(T, bool)` or `(T, error)`, in Go's words or a draft's Aether */
        bool errF = startsWord(a, b, "func") && hasText(a, b, ", error) {");
        if ((startsWord(a, b, "func") && (hasText(a, b, ", bool) {") || errF)) ||
            (startsWord(a, b, "fn") && hasText(a, b, ", Bool) {"))) {
            const char *c = a + (*a == 'f' && a[1] == 'u' ? 4 : 2);
            while (c < b && *c == ' ') c++;
            const char *na = c;
            while (c < b && wordCh(*c)) c++;
            if (c > na && *c == '(') goAddOptFn(g, na, c, errF);
        } else if (startsWord(a, b, "func") && b > a && b[-1] == '{') {
            /* a function that gives two other values, `func minMax(xs []int) (int, int) {` (walked ahead of round 1432) */
            const char *c = a + 4;
            while (c < b && *c == ' ') c++;
            const char *na = c;
            while (c < b && wordCh(*c)) c++;
            const char *pc = c > na && *c == '(' ? goClose(c, b) : NULL;
            const char *r = pc ? pc + 1 : NULL;
            while (r && r < b && *r == ' ') r++;
            const char *rc = r && *r == '(' ? goClose(r, b) : NULL;
            const char *ta[3], *tb[3];
            if (rc && goSplit(r + 1, rc, ta, tb, 3) == 2 && !memchr(ta[0], ' ', (size_t)(tb[0] - ta[0])) &&
                !memchr(ta[1], ' ', (size_t)(tb[1] - ta[1])))
                goAddTupFn(g, na, c);
        }
        if (cur >= 0) {
            /* a struct's fields, to its `}` */
            if (*a == '}') cur = -1;
            else goAddFields(g, cur, a, b, false);
            continue;
        }
        if (startsWord(a, b, "type") && g->ns < 16) {
            const char *c = a + 4;
            while (c < b && *c == ' ') c++;
            const char *na = c;
            while (c < b && wordCh(*c)) c++;
            const char *ob = memchr(a, '{', (size_t)(b - a));
            bool go = hasWord(a, b, "struct");
            if (c > na && ob && (go || memchr(ob, ':', (size_t)(b - ob))) && goStructIdx(g, na, c) < 0) {
                int si = g->ns;
                snprintf(g->st[g->ns++], sizeof(g->st[0]), "%.*s", (int)(c - na), na);
                const char *cb = goClose(ob, b);
                if (!cb && go && b[-1] == '{') cur = si;
                else if (cb && !go) goAddFields(g, si, ob + 1, cb, true);
                else if (cb)
                    /* `type P struct { X, Y int; Name string }` */
                    for (const char *p = ob + 1; p < cb;) {
                        const char *e = memchr(p, ';', (size_t)(cb - p));
                        if (!e) e = cb;
                        goAddFields(g, si, p, e, false);
                        p = e + 1;
                    }
            }
        }
    }
    SBuf o;
    binit(&o, out, cap);
    bool inCmt = false;
    for (const char *ls = src; *ls || ls == src;) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *ca, *cb;
        codeOf(ls, le, &ca, &cb);
        lno++;
        const char *ind = ls;
        while (ind < le && (*ind == ' ' || *ind == '\t')) ind++;
        char line[SXL];
        SBuf lb;
        binit(&lb, line, sizeof(line));
        bool done = false, aeth = false, cmt = inCmt || startsWith(ca, cb, "/*");
        if (inCmt) {
            if (hasText(ls, le, "*/")) inCmt = false;
        } else if (startsWith(ca, cb, "/*") && !hasText(ca, cb, "*/"))
            inCmt = true;
        else if (ca < cb && !startsWith(ca, cb, "/*")) {
            char top = g->sp ? g->stk[g->sp - 1] : 'B';
            bool tb = top == 'B';
            if ((tb && goAethLine(g, ca, cb)) || (top == 'A' && *ca != '}')) {
                /* Aether already: never told, and in Rust's words for the reader to learn its names */
                aeth = true;
                if (lno < g_goAethN) g_goAeth[lno] = 1;
                done = goAethRust(ca, cb, top == 'A', &lb) && lb.ok;
                if (!done) binit(&lb, line, sizeof(line));
                /* a draft's `fn parse(line: Text) -> (Reading, Bool) {`: its Go `return x, true` is still `Some(x)` */
                if (startsWord(ca, cb, "fn")) g->inOpt = hasText(ca, cb, ", Bool) {");
                if (*ca == '}' && g->sp) g->sp--;
                if (cb[-1] == '{' && g->sp < 128) g->stk[g->sp++] = startsWord(ca, cb, "type") ? 'A' : 'B';
            } else if (top == 'A') {
                g->sp--;
                aeth = true;
                if (lno < g_goAethN) g_goAeth[lno] = 1;
            }
        }
        char sxs[48], svi[16], svj[16];
        if (!aeth && !cmt && ca < cb && cb[-1] == '{' && goSortHead(ca, cb, sxs, svi, svj)) {
            /* `sort.Slice(xs, func(i, j int) bool {` to its `})`: the head, blank lines, and the comparator on the last */
            const char *sa[16], *sb[16];
            int ns = 0, d = 1;
            const char *p = *le ? le + 1 : le, *last = NULL, *lastE = NULL;
            while (*p && d > 0 && ns < 16) {
                const char *pe = strchr(p, '\n');
                if (!pe) pe = p + strlen(p);
                const char *qa, *qb;
                codeOf(p, pe, &qa, &qb);
                for (const char *c = qa; c < qb; c++) d += *c == '{' ? 1 : *c == '}' ? -1 : 0;
                if (d == 0) {
                    if (spanIs(qa, qb, "})")) {
                        last = p;
                        lastE = pe;
                    }
                    break;
                }
                if (qa < qb) {
                    sa[ns] = qa;
                    sb[ns] = qb;
                    ns++;
                }
                p = *pe ? pe + 1 : pe;
            }
            char cmp[600];
            SBuf cbf;
            binit(&cbf, cmp, sizeof(cmp));
            if (last && goCmpBody(sxs, svi, svj, sa, sb, ns, &cbf) && cbf.ok) {
                bputn(&o, ls, (size_t)(ind - ls));
                bputf(&o, "%s.sort_by(|a, b|", sxs);
                for (const char *q = le; q < last; q++)
                    if (*q == '\n') bput(&o, "\n");
                const char *li = last;
                while (li < lastE && (*li == ' ' || *li == '\t')) li++;
                bputn(&o, last, (size_t)(li - last));
                bputf(&o, "%s);", cmp);
                if (!*lastE) break;
                bput(&o, "\n");
                ls = lastE + 1;
                continue;
            }
        }
        if (!aeth && !cmt && ca < cb) {
            GoSt keep = *g;
            /* a Go line a draft ended with `;` */
            const char *cb2 = cb;
            if (cb2 > ca + 1 && cb2[-1] == ';' && !g->inImport) cb2--;
            done = goLine(g, ca, cb2, &lb) && lb.ok;
            if (!done) {
                /* the line as it is, with Go's `;`; its braces still count */
                bool inImp = g->inImport;
                *g = keep;
                g->inImport = inImp;
                if (!startsWord(ca, cb, "import") && !startsWord(ca, cb, "package") && !keep.inImport) {
                    if (*ca == '}' && g->sp) g->sp--;
                    if (cb[-1] == '{' && g->sp < 128) g->stk[g->sp++] = 'B';
                    if (startsWord(ca, cb, "func")) g->inOpt = false;
                }
            }
        }
        bputn(&o, ls, (size_t)(ind - ls));
        if (done) {
            bput(&o, line);
            bputn(&o, cb, (size_t)(le - cb));
        } else if (!aeth && !cmt && ca < cb && goSemi(ca, cb) && *ca != '}' && !startsWord(ca, cb, "package") &&
                   !startsWord(ca, cb, "import") && !g->inImport && !spanIs(ca, cb, ")")) {
            bputn(&o, ind, (size_t)(cb - ind));
            bput(&o, ";");
            bputn(&o, cb, (size_t)(le - cb));
        } else
            bputn(&o, ind, (size_t)(le - ind));
        if (!*le) break;
        bput(&o, "\n");
        ls = le + 1;
    }
    if (!o.ok) {
        free(out);
        return NULL;
    }
    g_goText = out;
    return out;
}
/* ---- whether the program is C# ---- */

bool aetherLooksLikeCs(const char *src) {
    if (!src) return false;
    int strong = 0, weak = 0;
    for (const char *ls = src; *ls;) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *a = ls, *b = le;
        trim(&a, &b);
        ls = *le ? le + 1 : le;
        if (a >= b || startsWith(a, b, "//")) continue;
        /* other languages' own: Java, Swift, Go, Rust, JavaScript, Python, C++, Kotlin */
        if (hasText(a, b, "System.out") || hasText(a, b, "void main(String") || startsWord(a, b, "import") ||
            startsWord(a, b, "package") || startsWord(a, b, "func") || hasText(a, b, ":=") || hasText(a, b, "fmt.") ||
            hasText(a, b, "let mut ") || hasText(a, b, "fn main(") || hasText(a, b, "println!") ||
            hasText(a, b, "console.log") || startsWord(a, b, "function") || startsWord(a, b, "def") ||
            startsWith(a, b, "#include") || hasText(a, b, "std::") || startsWord(a, b, "fun") || startsWord(a, b, "val") ||
            hasText(a, b, "printfn") || startsWord(a, b, "guard"))
            return false;
        if (startsWord(a, b, "using") && (hasWord(a, b, "System") || startsWith(a, b, "using System."))) {
            strong += 2;
            continue;
        }
        static const char *const sm[] = { "Console.WriteLine(", "Console.Write(", "static void Main(", "{ get; set; }",
                                          "{ get; init; }", "{ get; }", "out var ", ".TryParse(", "foreach (",
                                          "TryGetValue(", "string.Join(", "string.IsNullOrEmpty(", NULL };
        bool st = false;
        for (int i = 0; sm[i] && !st; i++)
            if (hasText(a, b, sm[i])) st = true;
        if (st) {
            strong++;
            continue;
        }
        static const char *const wm[] = { "new List<", "new Dictionary<", ".Select(", ".Where(", ".OrderBy(", "$\"",
                                          ".ToLower()", ".Trim()", ".Length", ".Count", "++;", NULL };
        for (int i = 0; wm[i]; i++)
            if (hasText(a, b, wm[i])) {
                weak++;
                break;
            }
    }
    return strong >= 2 || (strong >= 1 && weak >= 1);
}

/* whether the program is Java (a model tester's Java series, round 1372): the same reader, Java's words */
static bool aetherLooksLikeJava(const char *src) {
    if (!src) return false;
    int strong = 0, weak = 0, aeth = 0;
    for (const char *ls = src; *ls;) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *a = ls, *b = le;
        trim(&a, &b);
        ls = *le ? le + 1 : le;
        if (a >= b || startsWith(a, b, "//")) continue;
        /* a draft's lines already in Aether's words */
        if ((startsWord(a, b, "let") && hasText(a, b, ":")) || startsWord(a, b, "loop") || startsWith(a, b, "fx {") ||
            startsWord(a, b, "fn") || startsWord(a, b, "type")) {
            aeth++;
            continue;
        }
        /* other languages': C#, Kotlin, Scala, Go, Rust, Swift, JavaScript, Python */
        if (hasText(a, b, "Console.") || startsWith(a, b, "using System") || startsWord(a, b, "fun") ||
            startsWord(a, b, "val") || startsWord(a, b, "def") || startsWord(a, b, "object") || startsWord(a, b, "func") ||
            hasText(a, b, ":=") || hasText(a, b, "fn main(") || hasText(a, b, "println!") || hasText(a, b, "console.log") ||
            startsWord(a, b, "function") || startsWord(a, b, "guard") || startsWith(a, b, "#include"))
            return false;
        static const char *const sm[] = { "System.out.print", "void main(String", "import java.", "Integer.parseInt(",
                                          "Double.parseDouble(", ".stream()", "Collectors.", "new ArrayList<",
                                          "new HashMap<", "new TreeMap<", "new LinkedHashMap<", "Integer::sum",
                                          "Double::sum", "Long::sum", ".keySet()", ".entrySet()", ".getOrDefault(",
                                          NULL };
        bool st = false;
        for (int i = 0; sm[i] && !st; i++)
            if (hasText(a, b, sm[i])) st = true;
        if (st) {
            strong++;
            continue;
        }
        static const char *const wm[] = { "String[]", "List<", "Map<", ".equals(", ".length", ".size()", ".isEmpty()",
                                          "++;", NULL };
        for (int i = 0; wm[i]; i++)
            if (hasText(a, b, wm[i])) {
                weak++;
                break;
            }
    }
    /* a draft that is Aether but for a Java line or two is still Java's */
    return strong >= 2 || (strong >= 1 && (weak >= 1 || aeth >= 3));
}

/* ---- the hint ---- */

/* the forms for lines the hint does not tell, most needed first */
static const struct {
    unsigned bit;
    const char *text;
} kForms[] = {
    { CS_F_ORDER, "a `SortedDictionary`'s keys are `sorted(keys(m))`, since Aether's `keys(m)` gives them in the order they "
               "came in" },
    { CS_F_WRAP, "the program's statements run from the top: `class Program {` and `static void Main(string[] args) {` "
              "go, and so do their `}`" },
    { CS_F_PRINT, "`Console.WriteLine($\"{a}: {b}\")` is `fx { println(a, \": \", b); }`" },
    { CS_F_TYPE, "`class T { public int N { get; set; } }` is `type T { N: Int; }` and `new T { N = 1 }` is `new T { N: 1 }`" },
    { CS_F_TRY, "`decimal.TryParse(s, out var x)` is `let (x, xOk) = try_parse_real(s);` and then `xOk`, and "
             "`m.TryGetValue(k, out var v)` is `let v: T = get(m, k, new T { });` and then `has(m, k)`" },
    { CS_F_FUN, "`static int F(string s) {` is `fn F(s: Text) -> Int {` (`-> Void` when it gives nothing) and `return` is "
             "`ret`" },
    { CS_F_SWITCH, "`switch (s) { case \"a\": ...; break; default: ...; break; }` is an `if` chain: `if s == \"a\" { ... } "
                "else { ... }`, and so is `s switch { >= 90 => \"A\", _ => \"F\" }`" },
    { CS_F_LINQ, "a lambda is the loop it stands for: `var ys = xs.Select(x => f(x)).ToList();` is `let ys: T[] = []; loop "
              "x in xs { ys = ys + [f(x)]; }`, and `.Where(x => c)` keeps an item in an `if c { ... }`" },
    { CS_F_GROUP, "`xs.GroupBy(x => x.K)` is a map of lists filled by a loop, `let byK: Map[Text, X[]] = {}; loop x in xs { "
               "if !has(byK, x.K) { byK[x.K] = []; } byK[x.K] = byK[x.K] + [x]; }`, and a group's `g.Key` and items are "
               "each key `k` of `byK` and `byK[k]`" },
    { CS_F_SORT, "`xs.OrderByDescending(x => x.A).ThenBy(x => x.B)` is `sorted_by_desc(sorted_by(xs, \"B\"), \"A\")`, "
              "the last key innermost" },
    { CS_F_MAP, "`Dictionary<string, T>` is `Map[Text, T]`, `new Dictionary<string, T>()` is `{}`, `m.ContainsKey(k)` "
             "is `has(m, k)` and `m.Values` is `values(m)`" },
    { CS_F_FMT, "`{x:F2}` and `x.ToString(\"F2\")` are `format_float(x, 2)`" },
    { CS_F_METHOD, "`s.ToLower()` is `lower(s)`, `s.Trim()` is `trim(s)`, `s.Split(',')` is `split(s, \",\")`, `xs.Length` "
                "and `xs.Count` are `length(xs)`, `string.Join(\", \", xs)` is `join(xs, \", \")` and "
                "`string.IsNullOrEmpty(s)` is `s == \"\"`" },
    { CS_F_INC, "`n++` is `n += 1;`" },
    { CS_F_CONV, "`int.Parse(s)` is `parse_int(s)`, `(double)n` is `real(n)`, and `/` on two Ints is `div`" },
    { CS_F_BLOCK, "`foreach (var x in xs) {` is `loop x in xs {`, `for (int i = 0; i < n; i++) {` is `loop i in 0..n {` "
               "and `if (c) {` is `if c {`" },
    { CS_F_OPT, "a nullable is a value and a `Bool` that says it is there: `int? best = null;` is `let best: Int = 0; let "
             "hasBest: Bool = false;`" },
    { CS_F_DECL, "`var x = 0;` and `int x = 0;` are `let x: Int = 0;`, and `decimal` and `double` are `Real`" },
    { CS_F_LIST, "`List<string>` and `string[]` are `Text[]`, `new List<string> { \"a\" }` is `[\"a\"]` and `xs.Add(x);` is "
              "`xs = xs + [x];`" },
    { CS_F_PROP, "a computed property, `public int P => A * 2;`, is a function of its record: `fn P(t: T) -> Int { ret "
              "t.A * 2; }`" },
};

/* the same forms in Java's words */
static const struct {
    unsigned bit;
    const char *text;
} kJForms[] = {
    /* round 1373: a `TreeMap`'s loop left untold came back as `loop name in keys(counts)`, by first order */
    { CS_F_ORDER, "a `TreeMap`'s `keySet()` is `sorted(keys(m))`, and its `entrySet()` a loop over them, since Aether's "
               "`keys(m)` gives the keys in the order they came in" },
    { CS_F_WRAP, "the program's statements run from the top: `public class Main {` and `public static void main(String[] "
              "args) {` go, and so do their `}`" },
    { CS_F_PRINT, "`System.out.println(\"a: \" + b);` is `fx { println(\"a: \", b); }`, and `System.out.printf(\"%s: "
               "%.2f%n\", a, x);` is `fx { println(a, \": \", format_float(round_to(x, 2), 2)); }`" },
    { CS_F_TYPE, "`record T(String s, int n) {}` and `static class T { String s; int n; T(...) { ... } }` are `type T { s: "
              "Text; n: Int; }`, `new T(\"a\", 1)` is `new T { s: \"a\", n: 1 }`, and a record's `t.s()` is `t.s`" },
    { CS_F_TRY, "`try { int q = Integer.parseInt(s); ... } catch (NumberFormatException e) { ... }` is `let (q, qOk) = "
             "try_parse_int(s); if qOk { ... } else { ... }`, and `try { t = Double.parseDouble(s); } catch ...` is `let "
             "(tValue, tOk) = try_parse_real(s); if tOk { t = tValue; } else { ... }`" },
    { CS_F_FUN, "`static int f(String s) {` is `fn f(s: Text) -> Int {` (`-> Void` when it gives nothing) and `return` is "
             "`ret`" },
    { CS_F_SWITCH, "`switch (s) { case \"a\": ...; break; default: ...; }` is an `if` chain: `if s == \"a\" { ... } else "
                "{ ... }`, and `return switch (s) { case \"a\", \"b\" -> x; default -> y; };` is `if s == \"a\" || s == "
                "\"b\" { ret x; } else { ret y; }`" },
    { CS_F_LINQ, "a stream is the loop it stands for: `xs.stream().filter(x -> c).map(x -> f(x)).collect(Collectors.toList())` "
              "is `let ys: T[] = []; loop x in xs { if c { ys = ys + [f(x)]; } }`, `.distinct()` is `unique(ys)`, "
              "`.sorted()` is `sorted(ys)`, `.average().orElse(0)` is `if length(ys) > 0 { sum(ys) / real(length(ys)) } "
              "else { 0.0 }`, and a `summaryStatistics()` is the list itself: `getMin()`, `getMax()` and `getCount()` are "
              "`min_of(ys)`, `max_of(ys)` and `length(ys)`" },
    { CS_F_GROUP, "`Collectors.groupingBy(x -> x.k)` is a map of lists filled by a loop, `let byK: Map[Text, X[]] = {}; loop "
               "x in xs { if !has(byK, x.k) { byK[x.k] = []; } byK[x.k] = byK[x.k] + [x]; }`" },
    { CS_F_SORT, "`xs.sort(Comparator.comparing(x -> x.a).thenComparing(x -> x.b))` is `xs = sorted_by(sorted_by(xs, "
              "\"b\"), \"a\");`, the last key first since a sort keeps ties in order, a key that is not a field goes in a "
              "row type first, and `Collections.sort(xs);` is `xs = sorted(xs);`" },
    { CS_F_MAP, "`Map<String, T>` is `Map[Text, T]`, `new HashMap<>()` is `{}`, `m.get(k)` is `m[k]`, `m.put(k, v);` is "
             "`m[k] = v;`, `m.getOrDefault(k, 0)` is `get(m, k, 0)`, `m.containsKey(k)` is `has(m, k)`, `m.merge(k, 1, "
             "Integer::sum);` is `m[k] = get(m, k, 0) + 1;`, and `m.keySet()` is `sorted(keys(m))` (`keys(m)` keeps the order "
             "the keys came in); a `Set<String>` that `new HashSet<>()` makes is a `Map[Text, Bool]`, `s.add(x);` is "
             "`s[x] = true;` and `s.contains(x)` is `has(s, x)`" },
    { CS_F_FMT, "`String.format(\"%.2f\", x)` and `printf`'s `%.2f` round a half up, so they are `format_float(round_to(x, "
             "2), 2)`: `format_float(x, 2)` alone rounds the stored value, a half to even" },
    { CS_F_METHOD, "`s.toLowerCase()` is `lower(s)`, `s.trim()` is `trim(s)`, `s.split(\",\")` is `split(s, \",\")`, "
                "`s.isEmpty()` is `s == \"\"`, `a.equals(b)` is `a == b`, `a.compareTo(b) < 0` is `a < b`, `xs.length` and "
                "`xs.size()` are `length(xs)`, `xs.get(i)` is `xs[i]` and `String.join(\", \", xs)` is `join(xs, \", \")`" },
    { CS_F_INC, "`n++` is `n += 1;`" },
    { CS_F_CONV, "`Integer.parseInt(s)` is `parse_int(s)`, `Double.parseDouble(s)` is `parse_float(s)`, `(double) n` is "
              "`real(n)`, and `/` on two Ints is `div`" },
    { CS_F_BLOCK, "`for (String x : xs) {` is `loop x in xs {`, `for (int i = 0; i < n; i++) {` is `loop i in 0..n {` and "
               "`if (c) {` is `if c {`" },
    { CS_F_OPT, "a variable that may be `null` is a value and a `Bool` that says it is there: `String top = null;` is `let "
             "top: Text = \"\"; let hasTop: Bool = false;`, and `top == null` is `!hasTop`" },
    { CS_F_DECL, "`int x = 0;` and `var x = 0;` are `let x: Int = 0;`, and `double` is `Real`" },
    { CS_F_LIST, "`List<String>` and `String[]` are `Text[]`, `new ArrayList<>()` is `[]`, `List.of(\"a\")` and "
              "`Set.of(\"a\")` are `[\"a\"]` and `xs.add(x);` is `xs = xs + [x];`" },
    { CS_F_PROP, "a record's method, `double total() { return qty * price; }` in `class Order`, is a function of it, `fn "
              "orderTotal(order: Order) -> Real { ret real(order.qty) * order.price; }`, and `o.total()` is `orderTotal(o)`" },
};

/* the same forms in Rust's words (a model tester's Rust series, round 1377) */
static const struct {
    unsigned bit;
    const char *text;
} kRForms[] = {
    { CS_F_ORDER, "a `BTreeMap`'s `keys()` and `iter()` go in key order, so they are `sorted(keys(m))`: Aether's `keys(m)` "
               "gives the keys in the order they came in" },
    { CS_F_WRAP, "`use` lines go, since Aether's builtins need none, and `fn main() {` is `fn main() -> Void {`" },
    { CS_F_PRINT, "`println!(\"{}: {}\", a, b);` is `fx { println(a, \": \", b); }`, `print!` is `print`, and `{:.2}` is "
               "`format_float(x, 2)`" },
    { CS_F_TYPE, "`struct T { s: String, n: i32 }` is `type T { s: Text; n: Int; }`, `T { s, n: 1 }` is `new T { s: s, n: "
              "1 }`, and `#[derive(...)]` goes" },
    { CS_F_TRY, "`let n: i32 = match s.parse() { Ok(v) => v, Err(_) => { ...; continue; } };` is `let (n, nOk) = "
             "try_parse_int(s); if !nOk { ...; continue; }`, and `try_parse_real` reads an `f64`" },
    { CS_F_FUN, "`fn f(s: &str, n: i32) -> f64 {` is `fn f(s: Text, n: Int) -> Real {`, and `return x;` and a function's "
             "last expression `x` are `ret x;`" },
    { CS_F_SWITCH, "`match s { \"a\" | \"b\" => x, _ => y }` is an `if` chain: `if s == \"a\" || s == \"b\" { ... } else { ... "
                "}`" },
    { CS_F_LINQ, "an iterator chain is the loop it stands for: `let ys: Vec<T> = xs.iter().filter(|x| c).map(|x| f(x))"
              ".collect();` is `let ys: T[] = []; loop x in xs { if c { ys = ys + [f(x)]; } }`, and `.sum()` of it is "
              "`sum(ys)`" },
    { CS_F_GROUP, "`m.entry(k).or_default().push(x);` is `if !has(m, k) { m[k] = []; } m[k] = m[k] + [x];`" },
    { CS_F_SORT, "`xs.sort_by(|a, b| b.n.cmp(&a.n).then(a.s.cmp(&b.s)));` is `xs = sorted_by_desc(sorted_by(xs, \"s\"), "
              "\"n\");`, the last key innermost since a sort keeps ties in order, `xs.sort();` is `xs = sorted(xs);` and "
              "`xs.dedup();` after it is `xs = unique(xs);`" },
    { CS_F_MAP, "`HashMap<String, T>` and `BTreeMap<String, T>` are `Map[Text, T]`, `HashMap::new()` is `{}`, `*m.entry(k)"
             ".or_insert(0) += 1;` is `m[k] = get(m, k, 0) + 1;`, `m.get(&k).copied().unwrap_or(0.0)` is `get(m, k, 0.0)`, "
             "`m.contains_key(&k)` is `has(m, k)` and `m.insert(k, v);` is `m[k] = v;`; a `HashSet<String>` is a "
             "`Map[Text, Bool]`" },
    { CS_F_FMT, "`format!(\"{}-{}\", a, b)` is `a + \"-\" + b`, and its `{:.2}` is `format_float(x, 2)`" },
    { CS_F_METHOD, "`s.to_lowercase()` is `lower(s)`, `s.trim()` is `trim(s)`, `s.split(',')` is `split(s, \",\")`, "
                "`s.is_empty()` is `s == \"\"`, `xs.len()` is `length(xs)` and `xs.join(\", \")` is `join(xs, \", \")`" },
    { CS_F_INC, "`n += 1;` is the same in Aether" },
    { CS_F_CONV, "`s.parse::<i32>().unwrap()` is `parse_int(s)`, `s.parse::<f64>().unwrap()` is `parse_float(s)`, `n as f64` "
              "is `real(n)`, `x as i32` is `int(x)`, and `/` on two Ints is `div`" },
    { CS_F_BLOCK, "`for x in &xs {` is `loop x in xs {`, `for i in 0..n {` is `loop i in 0..n {`, `for (k, v) in &m {` is "
               "`loop k in sorted(keys(m)) {` with `m[k]` for `v`, `if c {` is the same, and `loop {` is `while true {`" },
    { CS_F_OPT, "an `Option<T>` is a value and a `Bool` that says it is there: `let mut best: Option<i32> = None;` is `let "
             "best: Int = 0; let hasBest: Bool = false;`, and `if let Some(b) = best {` is `if hasBest {`; a function's "
             "`-> Option<f64>` is `-> (Real, Bool)`, its `Some(x)` is `ret (x, true);` and its `None` `ret (0.0, false);`, "
             "and `if let Some(m) = f(x) {` is `let (m, mOk) = f(x); if mOk {`" },
    { CS_F_DECL, "`let mut x = 0;` and `let x: i32 = 0;` are `let x: Int = 0;`, `f64` is `Real`, `String` and `&str` are "
              "`Text`, and Aether has no `mut`" },
    { CS_F_LIST, "`Vec<String>` and `&[String]` are `Text[]`, `Vec::new()` is `[]`, `vec![\"a\"]` is `[\"a\"]` and "
              "`xs.push(x);` is `xs = xs + [x];`" },
    { CS_F_PROP, "a method in `impl Item`, `fn total(&self) -> f64 { self.qty as f64 * self.price }`, is a function of "
              "the `Item`, `fn itemTotal(item: Item) -> Real { ret real(item.qty) * item.price; }`, `o.total()` is "
              "`itemTotal(o)`, and `Item::new(a, b)` is `newItem(a, b)`" },
};

static const struct {
    unsigned bit;
    const char *text;
} kGForms[] = {
    { CS_F_ORDER, "a Go map gives its keys in no order, and Aether's `keys(m)` gives them in the order they came in" },
    { CS_F_WRAP, "`package` and `import` lines go, and `func main() {` is `fn main() -> Void {`" },
    { CS_F_PRINT, "`fmt.Printf(\"%s: %d\\n\", a, n)` is `fx { println(a, \": \", n); }`, `fmt.Println(a, b)` is `fx { "
               "println(a, \" \", b); }`, and `%.2f` is `format_float(x, 2)`" },
    { CS_F_TYPE, "`type T struct { Name string; N int }` is `type T { Name: Text; N: Int; }`, and `T{Name: s, N: 1}` is "
              "`new T { Name: s, N: 1 }`" },
    { CS_F_TRY, "`n, err := strconv.Atoi(s)` is `let (n, nOk) = try_parse_int(s);`, its `err != nil` is `!nOk`, and "
             "`strconv.ParseFloat(s, 64)` is `try_parse_real(s)`" },
    { CS_F_FUN, "`func f(s string, n int) float64 {` is `fn f(s: Text, n: Int) -> Real {` and `return x` is `ret x;`; a "
             "function's `(float64, bool)` is `-> (Real, Bool)`, its `return x, true` `ret (x, true);`" },
    { CS_F_SWITCH, "`switch s { case \"a\", \"b\": ... default: ... }` is an `if` chain: `if s == \"a\" || s == \"b\" { ... "
                "} else { ... }`" },
    { CS_F_LINQ, "a loop over a list is `loop x in xs { ... }`" },
    { CS_F_GROUP, "`m[k] = append(m[k], x)` is `if !has(m, k) { m[k] = []; } m[k] = m[k] + [x];`" },
    { CS_F_SORT, "`sort.Strings(xs)` is `xs = sorted(xs);`, and `sort.Slice(xs, func(i, j int) bool { return xs[i].N > "
              "xs[j].N })` is `xs = sorted_by_desc(xs, \"N\");`" },
    { CS_F_MAP, "`map[string]int{}` and `make(map[string]int)` are `{}`, of type `Map[Text, Int]`; a read `m[k]` is `get(m, "
             "k, 0)`, since Aether's `m[k]` of a missing key stops the program where Go's gives 0; `m[k] += n` and "
             "`m[k]++` are `m[k] = get(m, k, 0) + n;`, and `_, ok := m[k]` is `has(m, k)`" },
    { CS_F_FMT, "`fmt.Sprintf(\"%s-%d\", a, n)` is `a + \"-\" + int_to_text(n)`, and `%.2f` is `format_float(x, 2)`" },
    { CS_F_METHOD, "`strings.ToLower(s)` is `lower(s)`, `strings.TrimSpace(s)` is `trim(s)`, `strings.Split(s, \",\")` is "
                "`split(s, \",\")`, `strings.Join(xs, \", \")` is `join(xs, \", \")` and `len(xs)` is `length(xs)`" },
    { CS_F_INC, "`n++` is `n += 1;`" },
    { CS_F_CONV, "`strconv.Atoi(s)` with no error check is `parse_int(s)`, `float64(n)` is `real(n)`, `int(x)` is `int(x)`, "
              "and `/` on two Ints is `div`" },
    { CS_F_BLOCK, "`for _, x := range xs {` is `loop x in xs {`, `for i := 0; i < n; i++ {` is `loop i in 0..n {`, `for k := "
               "range m {` is `loop k in keys(m) {`, and `for c {` is `while c {`" },
    { CS_F_OPT, "Aether has no `nil`: a value that may be missing is the value and a `Bool` that says it is there" },
    { CS_F_DECL, "`x := 0` and `var x int` are `let x: Int = 0;`, `float64` is `Real`, `string` is `Text`, and `a, b := 0, "
              "1` is `let a: Int = 0; let b: Int = 1;`" },
    { CS_F_LIST, "`[]string` is `Text[]`, `[]string{\"a\"}` is `[\"a\"]`, `var xs []T` and `make([]T, 0)` are `[]`, and `xs = "
              "append(xs, x)` is `xs = xs + [x];`" },
    { CS_F_PROP, "a method, `func (it Item) Total() float64 {`, is a function of the `Item`, `fn itemTotal(it: Item) -> Real "
              "{`, and `it.Total()` is `itemTotal(it)`" },
};


/* the same forms in TypeScript's words (a model tester's TypeScript series, round 1390) */
static const struct {
    unsigned bit;
    const char *text;
} kTForms[] = {
    { CS_F_ORDER, "a `Map` gives its keys in the order they came in, as Aether's `keys(m)` does" },
    { CS_F_WRAP, "`main();` stays, and `function main(): void {` is `fn main() -> Void {`" },
    { CS_F_PRINT, "``console.log(`${a}: ${n}`);`` is `fx { println(a, \": \", n); }`, and `${x.toFixed(2)}` is "
               "`format_float(x, 2)`" },
    { CS_F_TYPE, "`interface T { s: string; n: number; }` is `type T { s: Text; n: Real; }` (`Int` for a whole number), and "
              "`{ s, n: 1 }` is `new T { s: s, n: 1 }`" },
    { CS_F_TRY, "`const n = parseFloat(s);` is `let (n, nOk) = try_parse_real(trim(s));` and its `isNaN(n)` is `!nOk`; "
             "`Number(s)` with `Number.isInteger(n)` and `parseInt(s)` are `try_parse_int`" },
    { CS_F_FUN, "`function f(s: string, n: number): number {` is `fn f(s: Text, n: Real) -> Real {` and `return x;` is "
             "`ret x;`; a function's `T | null` is `-> (T, Bool)`, its `return x;` `ret (x, true);`, its `return null;` "
             "`ret (new T { }, false);`, and `const t = f(a); if (t === null) ...` is `let (t, tOk) = f(a); if !tOk ...`" },
    { CS_F_SWITCH, "`switch (s) { case \"a\": ... default: ... }` is an `if` chain: `if s == \"a\" { ... } else { ... }`" },
    { CS_F_LINQ, "`xs.filter((x) => c)` is a loop: `let ys: T[] = []; loop x in xs { if c { ys = ys + [x]; } }`, its "
              "`.length` is `length(ys)`, `.map((x) => f(x))` the same with `ys + [f(x)]`, and `xs.reduce((a, x) => a + "
              "x.n, 0)` is a sum in a loop" },
    { CS_F_GROUP, "`if (!m.has(k)) m.set(k, []); m.get(k)!.push(x);` is `if !has(m, k) { m[k] = []; } m[k] = m[k] + [x];`" },
    { CS_F_SORT, "`xs.sort((a, b) => b.n - a.n || a.s.localeCompare(b.s));` is `xs = sorted_by_desc(sorted_by(xs, "
              "\"s\"), \"n\");`, the last key innermost since a sort keeps ties in order" },
    { CS_F_MAP, "`new Map<string, T>()` is `{}`, of type `Map[Text, T]`; `m.has(k)` is `has(m, k)`, `m.get(k)!` is "
             "`m[k]`, `m.get(k) ?? 0` is `get(m, k, 0)` and `m.set(k, v);` is `m[k] = v;`" },
    { CS_F_FMT, "a template literal, `` `${a}-${n}` ``, is `a + \"-\" + int_to_text(n)`, `s.padEnd(6)` is `s + repeat(\" \", 6 - "
             "length(s))` (`padStart` puts the spaces first), and `x.toFixed(2)` is "
             "`format_float(x, 2)`" },
    { CS_F_METHOD, "`s.toLowerCase()` is `lower(s)`, `s.trim()` is `trim(s)`, `s.split(\",\")` is `split(s, \",\")`, "
                "`xs.length` is `length(xs)` and `xs.join(\", \")` is `join(xs, \", \")`" },
    { CS_F_INC, "`n++` is `n += 1;`" },
    { CS_F_CONV, "`Math.round(x)` is `round(x)`, an Int `n` in a Real's place is `real(n)`, and `/` on two Ints is `real(a) / "
              "real(b)` where TypeScript's gives a fraction" },
    { CS_F_BLOCK, "`for (const x of xs) {` is `loop x in xs {`, `for (let i = 0; i < n; i++) {` is `loop i in 0..n {`, "
               "`for (const [k, v] of m) {` is `loop k in keys(m) {` with `m[k]` for `v`, and `if (c) x;` is `if c { x; }`" },
    { CS_F_OPT, "Aether has no `null`: a value that may be missing is the value and a `Bool` that says it is there" },
    { CS_F_DECL, "`const x = 0;` and `let x = 0;` are `let x: Int = 0;`, `number` is `Real`, `string` is `Text`, `boolean` "
              "is `Bool`, and `===` is `==`" },
    { CS_F_LIST, "`string[]` is `Text[]`, `[]` is `[]` with its type on the `let`, and `xs.push(x);` is `xs = xs + [x];`" },
    { CS_F_PROP, "a class is a `type` with its fields and methods: `class Item { price = 0.0; constructor(public name: string) {} "
              "cost(n: number): number { return this.price * n; } }` is `type Item { price: Real = 0.0; name: Text; fn "
              "cost(n: Real) -> Real { ret self.price * n; } }`, `this.` is `self.`, and `new Item(a)` is `new Item { name: a }`" },
};

/* ---- TypeScript (a model tester's TypeScript series, round 1390) ----
 *
 * TypeScript is read as Go is: each statement is rewritten into Rust's words, the reader tells the Rust, and the hint
 * tells the Aether against the TypeScript as written. A statement over several lines is rewritten whole on its first
 * line, and its other lines are told with it. `interface T {` is `struct T {`; a `number` is an `f64`, or an `i64` when
 * the program tests it with `Number.isInteger` or reads it with `parseInt`; `function f(a: string): T | null {` is `fn
 * f(a: &str) -> Option<T> {`; `const x = parseFloat(s);` is `let (x, xOk) = try_parse_real(trim(s));`, with its
 * `isNaN(x)` as `!xOk`, and `const t = f(a);` of such a function `let (t, tOk) = f(a);`, with its `t === null` as
 * `!tOk`; a `Map<string, T>` is a `HashMap` whose keys keep the order they came in, as Aether's do; `xs.reduce((a, s) =>
 * a + s.kg, 0)` is the sum of a map; and `[...m.entries()].map(([k, v]) => ({ ... }))` is a loop over the map that
 * pushes a row, whose type the rewrite declares after the program for the reader and the hint tells with the line. */

typedef struct {
    char name[32];
    char fn[12][32];
    char ft[12][48]; /* in Rust's words */
    int nf;
    int line; /* a row type made for an object literal: the line it is told with */
} TsTy;

/* a class: its fields are its TsTy's; its methods are read as functions of their own, `fn Account__apply(self_: &mut
   Account, ...)`, whose told lines the hint turns back into a method inside the type (a model tester's round 1392) */
typedef struct {
    char name[32];
    int ty;                /* its TsTy */
    int l0, l1;            /* its head's line and its `}`'s */
    char cp[8][32];        /* the constructor's parameters, */
    char cf[8][32];        /* the field each one sets */
    char cpt[8][48];       /* and its type */
    int ncp;
    int c0, c1;            /* the constructor's lines */
    char mn[10][32];       /* its methods, */
    char mr[10][48];       /* what each gives, */
    char mpt[10][6][48];   /* its parameters' types */
    int mnp[10];
    int ml[10];            /* and its head's line */
    int nm;
    char fd[12][64];       /* a field's start value, in Aether */
    int fl[12];            /* the line that declares a field, 0 for the constructor's */
    char fnum[12];         /* a number field whose type is decided by what is added to it */
} TsCls;

typedef struct {
    TsTy ty[16];
    int nty;
    TsCls cls[4];
    int ncls;
    char self[32]; /* in a method: its class */
    char fnN[24][32], fnR[24][48]; /* the functions, and what each gives in Rust's words */
    bool fnOpt[24];                /* `T | null` */
    int nfn;
    char vn[160][32], vt[160][48]; /* the names, and their types in Rust's words */
    int nv;
    char okN[32][32], okV[32][40]; /* a name read with `parseFloat` or from a `T | null`, and its `Bool` */
    bool okNull[32];               /* from a `T | null` */
    int nok;
    char ints[24][32]; /* the names the program tests with `Number.isInteger` or reads with `parseInt` */
    int nint;
    char reals[24][32]; /* `let total = 0;` that a `Real` is added to */
    int nreal;
    char ret[48]; /* the function being read gives this, */
    bool opt;     /* or `null` */
    char want[48]; /* the type an object literal makes */
    bool atom;     /* the last expression was a primary and its calls, not an operator's */
} TsSt;

typedef struct {
    const char *a, *b;
    char k; /* i a name, n a number, s a string, t a template, p punctuation, g a generic's `<` or `>` */
} TsTok;

#define TS_MAXT 900
static PSCAL_THREAD_LOCAL TsSt g_tss;
static PSCAL_THREAD_LOCAL const char *g_tsSrc;   /* the program being rewritten */
static PSCAL_THREAD_LOCAL char g_tsDeclNm[32];   /* the name a `const x = ...` declares, while its value is read */
static PSCAL_THREAD_LOCAL int g_tsLine;          /* the line being rewritten, for a form the rewrite tells itself */
static PSCAL_THREAD_LOCAL char g_tsRedo[8][32];  /* `let widest = -1;` that a Real is put in: a `Real`, in a second pass */
static PSCAL_THREAD_LOCAL int g_tsNRedo;
/* the statement is in a `xs.forEach((x) => {` body told as a loop: its bare `return;` is `continue;` */
static PSCAL_THREAD_LOCAL bool g_tsEach;

/* the parts of a tuple type in Rust's words, `(Vec<Reading>, i64)` */
static int tsTupleParts(const char *t, char parts[4][48]) {
    size_t n = strlen(t);
    if (n < 4 || t[0] != '(' || t[n - 1] != ')') return 0;
    int np = 0, d = 0;
    const char *s0 = t + 1;
    for (const char *c = t + 1; c <= t + n - 1; c++) {
        if (c < t + n - 1 && (*c == '<' || *c == '(' || *c == '[')) d++;
        else if (c < t + n - 1 && (*c == '>' || *c == ')' || *c == ']')) d--;
        else if ((c == t + n - 1 || (*c == ',' && !d))) {
            if (np >= 4) return 0;
            while (*s0 == ' ') s0++;
            if (c - s0 <= 0 || c - s0 >= 48) return 0;
            snprintf(parts[np++], 48, "%.*s", (int)(c - s0), s0);
            s0 = c + 1;
        }
    }
    return np >= 2 ? np : 0;
}

/* whether `let bad = 0;` stays a whole number: counted with `++`, or given whole numbers */
static bool tsWholeLet(const char *nm) {
    if (!g_tsSrc) return false;
    size_t nl = strlen(nm);
    bool decl = false;
    for (const char *p = strstr(g_tsSrc, nm); p; p = strstr(p + 1, nm)) {
        if ((p > g_tsSrc && (isalnum((unsigned char)p[-1]) || p[-1] == '_' || p[-1] == '.')) ||
            isalnum((unsigned char)p[nl]) || p[nl] == '_')
            continue;
        const char *q = p + nl;
        if (p >= g_tsSrc + 4 && !strncmp(p - 4, "let ", 4) && !strncmp(q, " = ", 3)) {
            const char *v = q + 3;
            if (*v == '-') v++;
            if (!isdigit((unsigned char)*v)) return false;
            while (isdigit((unsigned char)*v)) v++;
            if (*v != ';') return false;
            decl = true;
            continue;
        }
        if (!strncmp(q, " = ", 3) || !strncmp(q, " *= ", 4) || !strncmp(q, " /= ", 4)) return false;
        if (!strncmp(q, " += ", 4) || !strncmp(q, " -= ", 4)) {
            const char *v = q + 4;
            if (!isdigit((unsigned char)*v)) return false;
            while (isdigit((unsigned char)*v)) v++;
            if (*v != ';') return false;
        }
    }
    return decl;
}

/* `function readAll(...): [Reading[], number]` that returns `[out, bad]` with `let bad = 0;`: `(Vec<Reading>, i64)` */
static void tsTupleWhole(const char *fn, char *rt, size_t rn) {
    char parts[4][48];
    int np = tsTupleParts(rt, parts);
    if (!np || !strstr(rt, "f64") || !g_tsSrc) return;
    char pat[48];
    snprintf(pat, sizeof(pat), "function %s(", fn);
    const char *f = strstr(g_tsSrc, pat);
    if (!f) return;
    const char *r = strstr(f, "return [");
    const char *nf = strstr(f + 1, "function ");
    if (!r || (nf && nf < r)) return;
    r += 8;
    const char *e = strchr(r, ']');
    if (!e) return;
    int k = 0;
    for (const char *c = r; c <= e && k < np; c++) {
        if (c < e && *c != ',') continue;
        const char *a = r, *b = c;
        while (a < b && *a == ' ') a++;
        while (b > a && b[-1] == ' ') b--;
        char nm[32];
        bool id = b > a && b - a < 32;
        for (const char *x = a; id && x < b; x++)
            if (!(isalnum((unsigned char)*x) || *x == '_')) id = false;
        if (id && !strcmp(parts[k], "f64")) {
            snprintf(nm, sizeof(nm), "%.*s", (int)(b - a), a);
            if (tsWholeLet(nm)) snprintf(parts[k], 48, "i64");
        }
        k++;
        r = c + 1;
    }
    if (k != np) return;
    char out[96];
    SBuf ob;
    binit(&ob, out, sizeof(out));
    bput(&ob, "(");
    for (int x = 0; x < np; x++) bputf(&ob, "%s%s", x ? ", " : "", parts[x]);
    bput(&ob, ")");
    if (ob.ok && strlen(out) < rn) snprintf(rt, rn, "%s", out);
}

/* a name the program does not use: `base`, `base2`, ... */
static bool tsFresh(const char *base, char *o, size_t n) {
    for (int i = 1; i < 50; i++) {
        if (i == 1) snprintf(o, n, "%s", base);
        else snprintf(o, n, "%s%d", base, i);
        size_t ol = strlen(o);
        bool used = false;
        for (const char *p = g_tsSrc ? strstr(g_tsSrc, o) : NULL; p && !used; p = strstr(p + 1, o))
            if ((p == g_tsSrc || !(isalnum((unsigned char)p[-1]) || p[-1] == '_' || p[-1] == '$')) &&
                !(isalnum((unsigned char)p[ol]) || p[ol] == '_' || p[ol] == '$'))
                used = true;
        if (!used) return true;
    }
    return false;
}
static PSCAL_THREAD_LOCAL TsTok g_tk[TS_MAXT];
static PSCAL_THREAD_LOCAL int g_tkn;
static PSCAL_THREAD_LOCAL char *g_tsText;
static PSCAL_THREAD_LOCAL int *g_tsSpan; /* a statement's last line, at its first */
static PSCAL_THREAD_LOCAL int g_tsSpanN, g_tsOrigN;
static PSCAL_THREAD_LOCAL char **g_tsTold; /* a line the rewrite tells itself, in Aether: a class's head, field, constructor */
static PSCAL_THREAD_LOCAL char *g_tsTK;    /* its kind: T told, D deleted (g_tsTold its why), S the same */
static PSCAL_THREAD_LOCAL int g_tsToldN;

/* the tokens of a to b, after the ones there are; false if there are too many */
static bool tsLexAt(const char *a, const char *b) {
    const char *c = a;
    int first = g_tkn;
    while (c < b) {
        if (isspace((unsigned char)*c)) {
            c++;
            continue;
        }
        if (c + 1 < b && c[0] == '/' && c[1] == '/') break;
        if (g_tkn >= TS_MAXT) return false;
        TsTok *t = &g_tk[g_tkn];
        t->a = c;
        if (isalpha((unsigned char)*c) || *c == '_' || *c == '$') {
            while (c < b && (wordCh(*c) || *c == '$')) c++;
            t->k = 'i';
        } else if (isdigit((unsigned char)*c)) {
            while (c < b && (isalnum((unsigned char)*c) || *c == '_' ||
                             (*c == '.' && c + 1 < b && isdigit((unsigned char)c[1]))))
                c++;
            t->k = 'n';
        } else if (*c == '"' || *c == '\'') {
            char q = *c++;
            while (c < b && *c != q) {
                if (*c == '\\') c++;
                c++;
            }
            if (c >= b) return false;
            c++;
            t->k = 's';
        } else if (*c == '`') {
            c++;
            int d = 0;
            while (c < b) {
                if (*c == '\\') {
                    c += 2;
                    continue;
                }
                if (d == 0 && *c == '`') break;
                if (*c == '$' && c + 1 < b && c[1] == '{') {
                    d++;
                    c += 2;
                    continue;
                }
                if (d > 0 && *c == '{') d++;
                else if (d > 0 && *c == '}') d--;
                c++;
            }
            if (c >= b) return false;
            c++;
            t->k = 't';
        } else {
            static const char *const ops[] = { "===", "!==", "...", "**", "==", "!=", "<=", ">=", "&&", "||", "??",
                                               "=>", "++", "--", "+=", "-=", "*=", "/=", "?.", NULL };
            int n = 1;
            for (int i = 0; ops[i]; i++) {
                size_t l = strlen(ops[i]);
                if ((size_t)(b - c) >= l && !strncmp(c, ops[i], l)) {
                    n = (int)l;
                    break;
                }
            }
            c += n;
            t->k = 'p';
        }
        t->b = c;
        g_tkn++;
    }
    /* a generic's `<` and `>`, `new Map<string, T[]>()` and `Array<T>`: brackets, not comparisons */
    for (int i = first; i + 2 < g_tkn; i++) {
        if (g_tk[i].k != 'i' || g_tk[i + 1].b - g_tk[i + 1].a != 1 || *g_tk[i + 1].a != '<') continue;
        bool gen = (i > first && g_tk[i - 1].b - g_tk[i - 1].a == 3 && !memcmp(g_tk[i - 1].a, "new", 3)) ||
                   isupper((unsigned char)*g_tk[i].a);
        if (!gen) continue;
        int d = 0, e = -1, br = 0;
        for (int k = i + 1; k < g_tkn; k++) {
            if (g_tk[k].b - g_tk[k].a != 1) continue;
            if (*g_tk[k].a == '{') br++; /* `Map<string, { n: number; total: number }>` (walked ahead of round 1438) */
            else if (*g_tk[k].a == '}' && br > 0) br--;
            else if (*g_tk[k].a == '<') d++;
            else if (*g_tk[k].a == '>' && --d == 0) {
                e = k;
                break;
            } else if ((*g_tk[k].a == ';' && !br) || *g_tk[k].a == '=' || *g_tk[k].a == '(') break;
        }
        if (e < 0) continue;
        for (int k = i + 1; k <= e; k++)
            if (g_tk[k].b - g_tk[k].a == 1 && (*g_tk[k].a == '<' || *g_tk[k].a == '>')) g_tk[k].k = 'g';
    }
    return true;
}

static bool kIs(int i, const char *s) {
    if (i < 0 || i >= g_tkn) return false;
    size_t n = strlen(s);
    return (size_t)(g_tk[i].b - g_tk[i].a) == n && !memcmp(g_tk[i].a, s, n);
}
static bool kId(int i) { return i >= 0 && i < g_tkn && g_tk[i].k == 'i'; }
static bool kOpenT(int i) {
    return i >= 0 && i < g_tkn && g_tk[i].b - g_tk[i].a == 1 &&
           (*g_tk[i].a == '(' || *g_tk[i].a == '[' || *g_tk[i].a == '{' || (*g_tk[i].a == '<' && g_tk[i].k == 'g'));
}
static bool kCloseT(int i) {
    return i >= 0 && i < g_tkn && g_tk[i].b - g_tk[i].a == 1 &&
           (*g_tk[i].a == ')' || *g_tk[i].a == ']' || *g_tk[i].a == '}' || (*g_tk[i].a == '>' && g_tk[i].k == 'g'));
}
static int kCloseOf(int i) {
    int d = 0;
    for (int k = i; k < g_tkn; k++) {
        if (kOpenT(k)) d++;
        else if (kCloseT(k) && --d == 0) return k;
    }
    return -1;
}
/* the first op at depth 0 in i to j */
static int kTop(int i, int j, const char *op) {
    int d = 0;
    for (int k = i; k < j; k++) {
        if (kOpenT(k)) d++;
        else if (kCloseT(k)) d--;
        else if (d == 0 && kIs(k, op)) return k;
    }
    return -1;
}
static void kText(int i, char *out, size_t n) { snprintf(out, n, "%.*s", (int)(g_tk[i].b - g_tk[i].a), g_tk[i].a); }

/* ---- names and types ---- */

static TsTy *tsTyOf(const char *nm) {
    for (int i = 0; i < g_tss.nty; i++)
        if (!strcmp(g_tss.ty[i].name, nm)) return &g_tss.ty[i];
    return NULL;
}
static const char *tsFieldT(const char *ty, const char *f) {
    TsTy *T = tsTyOf(ty);
    if (!T) return NULL;
    for (int i = 0; i < T->nf; i++)
        if (!strcmp(T->fn[i], f)) return T->ft[i];
    return NULL;
}
static bool tsInList(char (*l)[32], int n, const char *s) {
    for (int i = 0; i < n; i++)
        if (!strcmp(l[i], s)) return true;
    return false;
}
static const char *tsVarT(const char *nm) {
    for (int i = g_tss.nv - 1; i >= 0; i--)
        if (!strcmp(g_tss.vn[i], nm)) return g_tss.vt[i];
    return NULL;
}
static void tsSetVar(const char *nm, const char *ty) {
    if (!nm[0] || strlen(nm) >= 32) return;
    if (g_tss.nv >= 160) {
        memmove(g_tss.vn, g_tss.vn + 40, sizeof(g_tss.vn[0]) * 120);
        memmove(g_tss.vt, g_tss.vt + 40, sizeof(g_tss.vt[0]) * 120);
        g_tss.nv = 120;
    }
    snprintf(g_tss.vn[g_tss.nv], sizeof(g_tss.vn[0]), "%s", nm);
    snprintf(g_tss.vt[g_tss.nv], sizeof(g_tss.vt[0]), "%s", ty ? ty : "");
    g_tss.nv++;
}
static const char *tsOkOf(int i) {
    if (!kId(i)) return NULL;
    char nm[32];
    kText(i, nm, sizeof(nm));
    for (int k = g_tss.nok - 1; k >= 0; k--)
        if (!strcmp(g_tss.okN[k], nm)) return g_tss.okV[k];
    return NULL;
}
static const char *tsAddOk(const char *nm, bool null) {
    for (int k = 0; k < g_tss.nok; k++)
        if (!strcmp(g_tss.okN[k], nm)) {
            g_tss.okNull[k] = null;
            return g_tss.okV[k];
        }
    if (g_tss.nok >= 32 || strlen(nm) >= 28) return NULL;
    snprintf(g_tss.okN[g_tss.nok], sizeof(g_tss.okN[0]), "%s", nm);
    snprintf(g_tss.okV[g_tss.nok], sizeof(g_tss.okV[0]), "%sOk", nm);
    g_tss.okNull[g_tss.nok] = null;
    return g_tss.okV[g_tss.nok++];
}
static int tsFn(const char *nm) {
    for (int i = 0; i < g_tss.nfn; i++)
        if (!strcmp(g_tss.fnN[i], nm)) return i;
    return -1;
}
static bool tsIsReal(const char *t) { return !strcmp(t, "f64"); }
static bool tsIsInt(const char *t) { return !strcmp(t, "i64") || !strcmp(t, "usize"); }
static bool tsIsStr(const char *t) { return !strcmp(t, "String") || !strcmp(t, "&str"); }
static bool tsIsVec(const char *t) { return !strncmp(t, "Vec<", 4) || !strncmp(t, "&[", 2); }
static bool tsIsMapT(const char *t) { return !strncmp(t, "HashMap<", 8); }
/* `Vec<T>` and `&[T]`'s T, `HashMap<String, T>`'s T, `@iter<T>`'s T */
static void tsInner(const char *t, char *out, size_t n) {
    out[0] = '\0';
    const char *s = NULL;
    if (!strncmp(t, "Vec<", 4)) s = t + 4;
    else if (!strncmp(t, "&[", 2)) s = t + 2;
    else if (!strncmp(t, "@iter<", 6)) s = t + 6;
    else if (!strncmp(t, "HashMap<String, ", 16)) s = t + 16;
    else if (!strncmp(t, "HashMap<i64, ", 13)) s = t + 13;
    if (!s) return;
    size_t l = strlen(s);
    if (l < 1) return;
    snprintf(out, n, "%.*s", (int)(l - 1), s);
}

static TsCls *tsCls(const char *nm) {
    for (int i = 0; nm && i < g_tss.ncls; i++)
        if (!strcmp(g_tss.cls[i].name, nm)) return &g_tss.cls[i];
    return NULL;
}

static TsCls *tsClsAt(int k) {
    char nm[32];
    if (k < 0 || k >= g_tkn || g_tk[k].b - g_tk[k].a >= 32) return NULL;
    snprintf(nm, sizeof(nm), "%.*s", (int)(g_tk[k].b - g_tk[k].a), g_tk[k].a);
    return tsCls(nm);
}

static int tsMethod(const TsCls *C, const char *m) {
    for (int i = 0; C && i < C->nm; i++)
        if (!strcmp(C->mn[i], m)) return i;
    return -1;
}

/* a type in Rust's words in Aether's: `f64` is `Real`, `Vec<String>` `Text[]` */
static bool tsAethT(const char *t, char *o, size_t n) {
    char in[48], ai[48];
    if (tsIsReal(t)) snprintf(o, n, "Real");
    else if (tsIsInt(t)) snprintf(o, n, "Int");
    else if (tsIsStr(t)) snprintf(o, n, "Text");
    else if (!strcmp(t, "bool")) snprintf(o, n, "Bool");
    else if (!strcmp(t, "HashSet<String>")) snprintf(o, n, "Map[Text, Bool]");
    else if (tsIsVec(t) || tsIsMapT(t)) {
        tsInner(t, in, sizeof(in));
        if (!in[0] || !tsAethT(in, ai, sizeof(ai))) return false;
        if (tsIsVec(t)) snprintf(o, n, "%s[]", ai);
        else snprintf(o, n, "Map[%s, %s]", strncmp(t, "HashMap<i64", 11) ? "Text" : "Int", ai);
    } else if (tsTyOf(t))
        snprintf(o, n, "%s", t);
    else
        return false;
    return true;
}

/* line l told by the rewrite: kind T with its Aether, D deleted with its why, S the same */
static void tsTell(int l, char kind, const char *s) {
    if (l < 1 || l >= g_tsToldN) return;
    free(g_tsTold[l]);
    g_tsTold[l] = s ? strdup(s) : NULL;
    g_tsTK[l] = kind;
}

/* a TypeScript type from i to j in Rust's words; a parameter's `string` is `&str` and its `T[]` `&[T]` */
static bool tsType(int i, int j, bool param, char *out, size_t n);

/* a number field of an object type made in place: whole when the program only counts it up, `.n++`, or adds whole
   numbers to it, `.total += r.ms` of a field `Number.isInteger` tests */
static bool tsWholeField(const char *f) {
    if (tsInList(g_tss.ints, g_tss.nint, f)) return true;
    if (!g_tsSrc) return false;
    size_t fl = strlen(f);
    for (const char *p = strstr(g_tsSrc, f); p; p = strstr(p + 1, f)) {
        if (p == g_tsSrc || p[-1] != '.' || wordCh(p[fl])) continue;
        const char *q = p + fl;
        while (*q == ' ') q++;
        if (!strncmp(q, "++", 2) || !strncmp(q, "--", 2)) continue;
        if (strncmp(q, "+=", 2) && strncmp(q, "-=", 2) && !(q[0] == '=' && q[1] != '=')) continue;
        q += q[0] == '=' ? 1 : 2;
        while (*q == ' ') q++;
        /* `1`, `r.ms` with `ms` whole */
        const char *e = q;
        while (*e && *e != ';' && *e != '\n' && *e != '}') e++;
        bool whole = true;
        for (const char *c = q; c < e && whole; c++) {
            if (*c == '.' && isdigit((unsigned char)c[1])) whole = false;
            else if (*c == '/') whole = false;
            else if (*c == '.' && wordCh(c[1])) {
                const char *w = c + 1, *we = w;
                while (we < e && wordCh(*we)) we++;
                char nm[32];
                snprintf(nm, sizeof(nm), "%.*s", (int)(we - w), w);
                if (!tsInList(g_tss.ints, g_tss.nint, nm) && strcmp(nm, "length")) whole = false;
                c = we - 1;
            } else if (wordCh(*c) && !isdigit((unsigned char)*c) && (c == q || !wordCh(c[-1]))) {
                const char *we = c;
                while (we < e && wordCh(*we)) we++;
                if (*we != '.') whole = false; /* a name of its own: not known whole */
                c = we - 1;
            }
        }
        if (!whole) return false;
    }
    return true;
}

static bool tsType(int i, int j, bool param, char *out, size_t n) {
    if (i >= j) return false;
    if (kIs(i, "{") && kCloseOf(i) == j - 1 && g_tsDeclNm[0] && j > i + 4) {
        /* `new Map<string, { n: number; total: number }>()`: a record of its own, named for the map, `Stat` for
           `stats` (a model tester's TypeScript series, walked ahead of round 1438) */
        TsTy R;
        memset(&R, 0, sizeof(R));
        char base[32];
        snprintf(base, sizeof(base), "%s", g_tsDeclNm);
        size_t bl = strlen(base);
        if (bl > 2 && base[bl - 1] == 's' && base[bl - 2] != 's') base[--bl] = '\0';
        base[0] = (char)toupper((unsigned char)base[0]);
        snprintf(R.name, sizeof(R.name), "%s", base);
        for (int p = i + 1; p < j - 1;) {
            int e = kTop(p, j - 1, ";");
            if (e < 0) e = kTop(p, j - 1, ",");
            if (e < 0) e = j - 1;
            if (e == p) {
                p++;
                continue;
            }
            if (!kId(p) || !kIs(p + 1, ":") || R.nf >= 12) return false;
            kText(p, R.fn[R.nf], sizeof(R.fn[0]));
            if (e == p + 3 && kIs(p + 2, "number"))
                snprintf(R.ft[R.nf], sizeof(R.ft[0]), "%s", tsWholeField(R.fn[R.nf]) ? "i64" : "f64");
            else if (!tsType(p + 2, e, false, R.ft[R.nf], sizeof(R.ft[0])) || R.ft[R.nf][0] == '&')
                return false;
            R.nf++;
            p = e + 1;
        }
        if (!R.nf) return false;
        TsTy *T = tsTyOf(R.name);
        if (T) {
            if (T->nf != R.nf) return false;
            for (int f = 0; f < R.nf; f++)
                if (strcmp(T->fn[f], R.fn[f]) || strcmp(T->ft[f], R.ft[f])) return false;
        } else {
            if (g_tss.nty >= 16) return false;
            R.line = -1; /* told with the line that makes it */
            g_tss.ty[g_tss.nty++] = R;
        }
        snprintf(out, n, "%s", R.name);
        return true;
    }
    if (kIs(i, "[") && kCloseOf(i) == j - 1 && j > i + 3) {
        /* `[Reading[], number]`: a tuple, `(Vec<Reading>, f64)` (a model tester's TypeScript series, walked ahead of
           round 1440) */
        char tb0[96];
        SBuf tb;
        binit(&tb, tb0, sizeof(tb0));
        bput(&tb, "(");
        int np = 0;
        for (int p = i + 1; p < j - 1;) {
            int e = kTop(p, j - 1, ",");
            if (e < 0) e = j - 1;
            char et[48];
            if (e == p || !tsType(p, e, false, et, sizeof(et)) || et[0] == '&') return false;
            bputf(&tb, "%s%s", np++ ? ", " : "", et);
            p = e + 1;
        }
        bput(&tb, ")");
        if (np < 2 || !tb.ok || strlen(tb0) >= n || strlen(tb0) >= 48) return false;
        snprintf(out, n, "%s", tb0);
        return true;
    }
    if (j - i == 1) {
        char nm[32];
        kText(i, nm, sizeof(nm));
        if (!strcmp(nm, "string")) snprintf(out, n, "%s", param ? "&str" : "String");
        else if (!strcmp(nm, "number")) snprintf(out, n, "f64");
        else if (!strcmp(nm, "int")) snprintf(out, n, "i64"); /* JavaScript's whole numbers, typed by jsTypes */
        else if (!strcmp(nm, "boolean")) snprintf(out, n, "bool");
        else if (tsTyOf(nm)) snprintf(out, n, "%s", nm);
        else return false;
        return true;
    }
    if (j - i >= 3 && kIs(j - 2, "[") && kIs(j - 1, "]")) {
        char e[48];
        if (!tsType(i, j - 2, false, e, sizeof(e))) return false;
        snprintf(out, n, param ? "&[%s]" : "Vec<%s>", e);
        return true;
    }
    if (kIs(i + 1, "<") && kIs(j - 1, ">") && kId(i)) {
        if (kIs(i, "Array")) {
            char e[48];
            if (!tsType(i + 2, j - 1, false, e, sizeof(e))) return false;
            snprintf(out, n, param ? "&[%s]" : "Vec<%s>", e);
            return true;
        }
        if (kIs(i, "Map") || kIs(i, "Record")) {
            int c = kTop(i + 2, j - 1, ",");
            char v[48];
            if (c < 0 || !tsType(c + 1, j - 1, false, v, sizeof(v))) return false;
            if (kIs(i + 2, "string") && c == i + 3) snprintf(out, n, "HashMap<String, %s>", v);
            else if (kIs(i + 2, "number") && c == i + 3) snprintf(out, n, "HashMap<i64, %s>", v);
            else return false;
            return true;
        }
        if (kIs(i, "Set") && kIs(i + 2, "string") && j == i + 4) {
            snprintf(out, n, "HashSet<String>");
            return true;
        }
    }
    return false;
}

/* ---- expressions, in Rust's words ---- */

static bool tsX(int i, int j, SBuf *o, char *ty, size_t tn);

/* a string literal in double quotes */
static void tsStr(int k, SBuf *o) {
    const char *a = g_tk[k].a + 1, *b = g_tk[k].b - 1;
    bput(o, "\"");
    for (const char *c = a; c < b; c++) {
        if (*c == '\\' && c + 1 < b) {
            if (c[1] == '\'') bput(o, "'");
            else bputn(o, c, 2);
            c++;
            continue;
        }
        if (*c == '"') bput(o, "\\\"");
        else bputn(o, c, 1);
    }
    bput(o, "\"");
}

/* a string literal's text in a format string, its braces doubled */
static void tsFmtText(const char *a, const char *b, char q, SBuf *f) {
    for (const char *c = a; c < b; c++) {
        if (*c == '\\' && c + 1 < b) {
            if (c[1] == '`' || c[1] == '\'' || c[1] == '$') bputn(f, c + 1, 1);
            else bputn(f, c, 2);
            c++;
            continue;
        }
        if (*c == '{') bput(f, "{{");
        else if (*c == '}') bput(f, "}}");
        else if (*c == '"' && q != '"') bput(f, "\\\"");
        else bputn(f, c, 1);
    }
}

/* the value from i to j as a format's piece: `{}` or `{:.1}` in f, its Rust in args */
static bool tsFmtArg(int i, int j, SBuf *f, SBuf *args) {
    /* `a.name.padEnd(6)`, `a.balance.toFixed(2).padStart(9)`: `{:<6}`, `{:>9.2}` (a model tester's round 1392) */
    if (j - i >= 6 && kIs(j - 1, ")") && g_tk[j - 2].k == 'n' && kIs(j - 3, "(") &&
        (kIs(j - 4, "padEnd") || kIs(j - 4, "padStart")) && kIs(j - 5, ".")) {
        char w[8], d[8] = "";
        kText(j - 2, w, sizeof(w));
        char al = kIs(j - 4, "padEnd") ? '<' : '>';
        int e = j - 5;
        if (e - i >= 5 && kIs(e - 1, ")") && g_tk[e - 2].k == 'n' && kIs(e - 3, "(") && kIs(e - 4, "toFixed") &&
            kIs(e - 5, ".")) {
            kText(e - 2, d, sizeof(d));
            e -= 5;
        }
        bputf(f, d[0] ? "{:%c%s.%s}" : "{:%c%s}", al, w, d);
        char ty[48];
        bput(args, ", ");
        return tsX(i, e, args, ty, sizeof(ty));
    }
    /* `x.toFixed(1)` */
    if (j - i >= 5 && kIs(j - 1, ")") && g_tk[j - 2].k == 'n' && kIs(j - 3, "(") && kIs(j - 4, "toFixed") &&
        kIs(j - 5, ".")) {
        char d[8];
        kText(j - 2, d, sizeof(d));
        bputf(f, "{:.%s}", d);
        char ty[48];
        bput(args, ", ");
        return tsX(i, j - 5, args, ty, sizeof(ty));
    }
    if (j == i + 1 && g_tk[i].k == 's') {
        tsFmtText(g_tk[i].a + 1, g_tk[i].b - 1, *g_tk[i].a, f);
        return true;
    }
    bput(f, "{}");
    char ty[48];
    bput(args, ", ");
    return tsX(i, j, args, ty, sizeof(ty));
}

/* a template literal at k: its format string in f and its values in args */
static bool tsTemplate(int k, SBuf *f, SBuf *args) {
    const char *c = g_tk[k].a + 1, *e = g_tk[k].b - 1;
    while (c < e) {
        const char *d = c;
        while (d < e && !(*d == '$' && d + 1 < e && d[1] == '{')) {
            if (*d == '\\') d++;
            d++;
        }
        if (d > e) d = e;
        tsFmtText(c, d, '`', f);
        if (d >= e) break;
        const char *xa = d + 2, *xb = xa;
        int depth = 1;
        while (xb < e) {
            if (*xb == '{') depth++;
            else if (*xb == '}' && --depth == 0) break;
            xb++;
        }
        if (xb >= e) return false;
        int save = g_tkn;
        if (!tsLexAt(xa, xb) || g_tkn == save) {
            g_tkn = save;
            return false;
        }
        bool ok = tsFmtArg(save, g_tkn, f, args);
        g_tkn = save;
        if (!ok) return false;
        c = xb + 1;
    }
    return f->ok && args->ok;
}

/* an arrow function from i to j: its names and the range of its value */
static bool tsArrow(int i, int j, char nm[3][32], int *nn, bool *pair, int *ea, int *eb) {
    int k = i;
    *nn = 0;
    *pair = false;
    if (kId(k) && kIs(k + 1, "=>")) {
        kText(k, nm[(*nn)++], 32);
        k += 2;
    } else if (kIs(k, "(")) {
        int e = kCloseOf(k);
        if (e < 0 || e >= j || !kIs(e + 1, "=>")) return false;
        int p = k + 1;
        if (kIs(p, "[")) {
            /* `([k, v]) =>` */
            int pe = kCloseOf(p);
            if (pe != e - 1 || !kId(p + 1) || !kIs(p + 2, ",") || !kId(p + 3) || p + 4 != pe) return false;
            kText(p + 1, nm[0], 32);
            kText(p + 3, nm[1], 32);
            *nn = 2;
            *pair = true;
        } else
            while (p < e) {
                if (!kId(p) || *nn >= 3) return false;
                kText(p, nm[(*nn)++], 32);
                int c = kTop(p, e, ",");
                p = c < 0 ? e : c + 1;
            }
        k = e + 2;
    } else
        return false;
    if (kIs(k, "{")) {
        int e = kCloseOf(k);
        if (e != j - 1 || !kIs(k + 1, "return")) return false;
        *ea = k + 2;
        *eb = kIs(e - 1, ";") ? e - 1 : e;
        if (kTop(*ea, *eb, ";") >= 0) return false;
    } else {
        *ea = k;
        *eb = j;
    }
    return *ea < *eb;
}

/* a number literal's text, as a Real when it is an Int */
static void tsRealLit(const char *s, SBuf *o) {
    bput(o, s);
    if (!strchr(s, '.') && !strchr(s, 'e')) bput(o, ".0");
}
static bool tsIntLit(int i, int j) {
    return j == i + 1 && g_tk[i].k == 'n' && !memchr(g_tk[i].a, '.', (size_t)(g_tk[i].b - g_tk[i].a));
}

/* the value from i to j, as type want: an Int literal as a Real, an Int as `x as f64` */
static bool tsXAs(int i, int j, const char *want, SBuf *o, char *ty, size_t tn) {
    char buf[1500];
    SBuf b;
    binit(&b, buf, sizeof(buf));
    char saveWant[48];
    snprintf(saveWant, sizeof(saveWant), "%s", g_tss.want);
    if (want && *want) snprintf(g_tss.want, sizeof(g_tss.want), "%s", want);
    bool ok = tsX(i, j, &b, ty, tn);
    snprintf(g_tss.want, sizeof(g_tss.want), "%s", saveWant);
    if (!ok || !b.ok) return false;
    if (want && tsIsReal(want) && tsIsInt(ty)) {
        if (tsIntLit(i, j) || (kIs(i, "-") && tsIntLit(i + 1, j) && buf[0] == '-')) tsRealLit(buf, o);
        else if (g_tss.atom) bputf(o, "%s as f64", buf);
        else bputf(o, "(%s) as f64", buf);
        snprintf(ty, tn, "f64");
        return o->ok;
    }
    bput(o, buf);
    return o->ok;
}

/* an object literal from i (its `{`) to e (its `}`) as type want: `T { a, b: x }` */
static bool tsObj(int i, int e, const char *want, SBuf *o) {
    TsTy *T = want ? tsTyOf(want) : NULL;
    if (!T) return false;
    bputf(o, "%s { ", want);
    int p = i + 1, nf = 0;
    while (p < e) {
        int c = kTop(p, e, ",");
        int fe = c < 0 ? e : c;
        if (fe == p) {
            p = fe + 1;
            continue;
        }
        if (!kId(p)) return false;
        char f[32];
        kText(p, f, sizeof(f));
        const char *ft = tsFieldT(want, f);
        if (!ft) return false;
        bputf(o, "%s%s", nf ? ", " : "", f);
        if (fe == p + 1) {
            /* `{ city }` */
            const char *vt = tsVarT(f);
            if (vt && tsIsReal(ft) && tsIsInt(vt)) bputf(o, ": %s as f64", f);
        } else {
            if (!kIs(p + 1, ":")) return false;
            bput(o, ": ");
            char ty[48];
            if (!tsXAs(p + 2, fe, ft, o, ty, sizeof(ty))) return false;
        }
        nf++;
        p = fe + 1;
    }
    bput(o, " }");
    return o->ok;
}

/* a method call's arguments from i to j, each in Rust's words, split at the top's commas */
static int tsArgs(int i, int j, int *as, int *ae, int max) {
    int n = 0;
    int p = i;
    while (p < j && n < max) {
        int c = kTop(p, j, ",");
        int e = c < 0 ? j : c;
        as[n] = p;
        ae[n] = e;
        n++;
        p = e + 1;
    }
    return n;
}

/* `xs.reduce((a, s) => a + s.kg, 0)` on rc (the receiver, of item type et) from ai to aj: its sum */
static bool tsReduce(const char *rc, const char *et, int ai, int aj, SBuf *o, char *ty, size_t tn) {
    int as[3], ae[3];
    if (tsArgs(ai, aj, as, ae, 3) != 2) return false;
    char nm[3][32];
    int nn, ea, eb;
    bool pair;
    if (!tsArrow(as[0], ae[0], nm, &nn, &pair, &ea, &eb) || nn != 2 || pair) return false;
    /* `a + E`: E's sum */
    if (!kIs(ea, nm[0]) || !kIs(ea + 1, "+")) return false;
    tsSetVar(nm[1], et);
    char body[800], bt[48];
    SBuf b;
    binit(&b, body, sizeof(body));
    if (!tsX(ea + 2, eb, &b, bt, sizeof(bt)) || !b.ok) return false;
    /* a Real start makes the sum Real */
    if (tsIsInt(bt) && ae[1] == as[1] + 1 && g_tk[as[1]].k == 'n' && memchr(g_tk[as[1]].a, '.', (size_t)(g_tk[as[1]].b - g_tk[as[1]].a)))
        snprintf(bt, sizeof(bt), "f64");
    if (!tsIsInt(bt) && !tsIsReal(bt)) return false;
    if (eb == ea + 3 && kIs(ea + 2, nm[1])) bputf(o, "%s.iter().sum::<%s>()", rc, bt);
    else bputf(o, "%s.iter().map(|%s| %s).sum::<%s>()", rc, nm[1], body, bt);
    snprintf(ty, tn, "%s", bt);
    return o->ok;
}

/* an arrow's value with its names typed: `|s| E` */
static bool tsLambda(int i, int j, const char *et, SBuf *o, char *bt, size_t bn, int want) {
    char nm[3][32];
    int nn, ea, eb;
    bool pair;
    if (!tsArrow(i, j, nm, &nn, &pair, &ea, &eb) || nn != want || pair) return false;
    tsSetVar(nm[0], et);
    bputf(o, "|%s| ", nm[0]);
    return tsX(ea, eb, o, bt, bn);
}

/* a primary and its calls from i to j */
static bool tsPost(int i, int j, SBuf *o, char *ty, size_t tn) {
    char cur[1500], ct[48] = "";
    SBuf c;
    binit(&c, cur, sizeof(cur));
    int k = i;
    if (kIs(k, "(")) {
        int e = kCloseOf(k);
        if (e < 0 || e >= j || kIs(e + 1, "=>")) return false;
        bput(&c, "(");
        if (!tsX(k + 1, e, &c, ct, sizeof(ct))) return false;
        bput(&c, ")");
        k = e + 1;
    } else if (kIs(k, "[")) {
        int e = kCloseOf(k);
        if (e < 0 || e >= j) return false;
        if (kIs(k + 1, "...") && kId(k + 2)) {
            /* `[...m.keys()]`, `[...m.values()]`, `[...xs]` */
            char nm[32];
            kText(k + 2, nm, sizeof(nm));
            const char *vt = tsVarT(nm);
            if (!vt) return false;
            char in[48];
            tsInner(vt, in, sizeof(in));
            if (k + 3 == e && tsIsVec(vt)) {
                bputf(&c, "%s.clone()", nm);
                snprintf(ct, sizeof(ct), "Vec<%s>", in);
            } else if (k + 7 == e && kIs(k + 3, ".") && kIs(k + 5, "(") && kIs(k + 6, ")") && tsIsMapT(vt) &&
                       (kIs(k + 4, "keys") || kIs(k + 4, "values"))) {
                bool keys = kIs(k + 4, "keys");
                bputf(&c, "%s.%s().cloned().collect::<Vec<%s>>()", nm, keys ? "keys" : "values", keys ? "String" : in);
                snprintf(ct, sizeof(ct), "Vec<%s>", keys ? "String" : in);
            } else {
                /* `[...m.held]` of a set: its members (round 1400) */
                char sx[800], st[48];
                SBuf sB;
                binit(&sB, sx, sizeof(sx));
                if (!tsX(k + 2, e, &sB, st, sizeof(st)) || !sB.ok || strcmp(st, "HashSet<String>")) return false;
                bputf(&c, g_tss.atom ? "%s.keys().cloned().collect::<Vec<String>>()" : "(%s).keys().cloned().collect::<Vec<String>>()", sx);
                snprintf(ct, sizeof(ct), "Vec<String>");
            }
        } else {
            /* `["a", "b"]` */
            bput(&c, "vec![");
            int p = k + 1, n = 0;
            char et[48] = "";
            while (p < e) {
                int cm = kTop(p, e, ",");
                int pe = cm < 0 ? e : cm;
                if (pe > p) {
                    char it[48];
                    if (n) bput(&c, ", ");
                    char inner[48];
                    tsInner(g_tss.want, inner, sizeof(inner));
                    if (!tsXAs(p, pe, inner, &c, it, sizeof(it))) return false;
                    if (!n) snprintf(et, sizeof(et), "%s", tsIsStr(it) ? "String" : it);
                    n++;
                }
                p = pe + 1;
            }
            bput(&c, "]");
            if (!n && !tsIsVec(g_tss.want)) return false;
            if (n) snprintf(ct, sizeof(ct), "Vec<%s>", et);
            else snprintf(ct, sizeof(ct), "%s", g_tss.want);
            if (!n) {
                binit(&c, cur, sizeof(cur));
                bput(&c, "Vec::new()");
            }
        }
        k = e + 1;
    } else if (kIs(k, "new") && kId(k + 1) && kIs(k + 2, "(") && tsClsAt(k + 1)) {
        /* `new Account(name)`: the fields the constructor sets, `Account { name: name }` */
        TsCls *C = tsClsAt(k + 1);
        int ce = kCloseOf(k + 2);
        if (ce < 0 || ce >= j) return false;
        int as[8], ae[8];
        int na = ce > k + 3 ? tsArgs(k + 3, ce, as, ae, 8) : 0;
        if (na > C->ncp) return false;
        bputf(&c, "%s {", C->name);
        for (int a = 0; a < na; a++) {
            const char *ft = C->cf[a][0] ? tsFieldT(C->name, C->cf[a]) : NULL;
            char t0[48];
            if (!ft) return false;
            bputf(&c, "%s %s: ", a ? "," : "", C->cf[a]);
            if (!tsXAs(as[a], ae[a], ft, &c, t0, sizeof(t0))) return false;
        }
        bput(&c, na ? " }" : "}");
        snprintf(ct, sizeof(ct), "%s", C->name);
        k = ce + 1;
    } else if (kIs(k, "new") && kId(k + 1)) {
        /* `new Map<string, T[]>()`, `new Set<string>()` */
        int p = k + 2, ge = k + 1;
        if (kIs(p, "<")) {
            ge = kCloseOf(p);
            if (ge < 0) return false;
            p = ge + 1;
        }
        if (!kIs(p, "(") || !kIs(p + 1, ")")) return false;
        if (kIs(k + 1, "Map")) {
            if (ge > k + 1 && !tsType(k + 1, ge + 1, false, ct, sizeof(ct))) return false;
            if (ge == k + 1) snprintf(ct, sizeof(ct), "%s", tsIsMapT(g_tss.want) ? g_tss.want : "");
            bput(&c, "HashMap::new()");
        } else if (kIs(k + 1, "Set")) {
            snprintf(ct, sizeof(ct), "HashSet<String>");
            bput(&c, "HashSet::new()");
        } else if (kIs(k + 1, "Array") && ge > k + 1) {
            if (!tsType(k + 1, ge + 1, false, ct, sizeof(ct))) return false;
            bput(&c, "Vec::new()");
        } else
            return false;
        k = p + 2;
    } else if (g_tk[k].k == 'n') {
        bputn(&c, g_tk[k].a, (size_t)(g_tk[k].b - g_tk[k].a));
        snprintf(ct, sizeof(ct), "%s", memchr(g_tk[k].a, '.', (size_t)(g_tk[k].b - g_tk[k].a)) ? "f64" : "i64");
        k++;
    } else if (g_tk[k].k == 's') {
        tsStr(k, &c);
        snprintf(ct, sizeof(ct), "&str");
        k++;
    } else if (g_tk[k].k == 't') {
        char f[800], a[1200];
        SBuf fb, ab;
        binit(&fb, f, sizeof(f));
        binit(&ab, a, sizeof(a));
        if (!tsTemplate(k, &fb, &ab) || !fb.ok || !ab.ok) return false;
        bputf(&c, "format!(\"%s\"%s)", f, a);
        snprintf(ct, sizeof(ct), "String");
        k++;
    } else if (kIs(k, "{") && kCloseOf(k) == k + 1 && (tsIsMapT(g_tss.want) || !strcmp(g_tss.want, "HashSet<String>"))) {
        /* `const accounts: Record<string, Account> = {};` */
        bput(&c, tsIsMapT(g_tss.want) ? "HashMap::new()" : "HashSet::new()");
        snprintf(ct, sizeof(ct), "%s", g_tss.want);
        k += 2;
    } else if (kIs(k, "{")) {
        int e = kCloseOf(k);
        if (e < 0 || e >= j || !tsObj(k, e, g_tss.want, &c)) return false;
        snprintf(ct, sizeof(ct), "%s", g_tss.want);
        k = e + 1;
    } else if (kId(k)) {
        char nm[32];
        kText(k, nm, sizeof(nm));
        bool call = kIs(k + 1, "(");
        int ce = call ? kCloseOf(k + 1) : -1;
        if (call && (ce < 0 || ce >= j)) return false;
        int as[8], ae[8], na = call ? tsArgs(k + 2, ce, as, ae, 8) : 0;
        if (!strcmp(nm, "true") || !strcmp(nm, "false")) {
            bput(&c, nm);
            snprintf(ct, sizeof(ct), "bool");
            k++;
        } else if (!strcmp(nm, "Math") && kIs(k + 1, ".") && kId(k + 2) && kIs(k + 3, "(")) {
            char m[16];
            kText(k + 2, m, sizeof(m));
            ce = kCloseOf(k + 3);
            if (ce < 0 || ce >= j) return false;
            na = tsArgs(k + 4, ce, as, ae, 8);
            char t0[48], t1[48];
            if ((!strcmp(m, "max") || !strcmp(m, "min")) && na == 1 && kIs(as[0], "...") && kId(as[0] + 1) &&
                ae[0] == as[0] + 2) {
                /* `Math.min(...temps)`: `*temps.iter().min().unwrap()`, which the reader tells as `min_of(temps)` (a
                   model tester's TypeScript series, walked ahead of round 1440) */
                char xn[32], in[48];
                kText(as[0] + 1, xn, sizeof(xn));
                const char *xt = tsVarT(xn);
                if (!xt || !tsIsVec(xt)) return false;
                tsInner(xt, in, sizeof(in));
                if (!tsIsInt(in) && !tsIsReal(in)) return false;
                bputf(&c, "*%s.iter().%s().unwrap()", xn, m);
                snprintf(ct, sizeof(ct), "%s", in);
            } else if ((!strcmp(m, "max") || !strcmp(m, "min")) && na == 2) {
                /* `Math.max(0, hours - LIMIT)`: `f64::max(0.0, hours - LIMIT as f64)`, of the wider type; it was
                   `0.max(...)` (a model tester's JavaScript series, walked ahead of round 1446) */
                char x0[800], x1[800];
                SBuf b0, b1;
                binit(&b0, x0, sizeof(x0));
                binit(&b1, x1, sizeof(x1));
                if (!tsX(as[0], ae[0], &b0, t0, sizeof(t0)) || !tsX(as[1], ae[1], &b1, t1, sizeof(t1))) return false;
                if (!(tsIsReal(t0) || tsIsInt(t0)) || !(tsIsReal(t1) || tsIsInt(t1))) return false;
                const char *w = tsIsReal(t0) || tsIsReal(t1) ? "f64" : "i64";
                bputf(&c, "%s::%s(", w, m);
                if (!tsXAs(as[0], ae[0], w, &c, t0, sizeof(t0))) return false;
                bput(&c, ", ");
                if (!tsXAs(as[1], ae[1], w, &c, t1, sizeof(t1))) return false;
                bput(&c, ")");
                snprintf(ct, sizeof(ct), "%s", w);
            } else if ((!strcmp(m, "round") || !strcmp(m, "floor") || !strcmp(m, "ceil") || !strcmp(m, "abs") ||
                        !strcmp(m, "sqrt")) && na == 1) {
                bool at = false;
                char x[800];
                SBuf xb;
                binit(&xb, x, sizeof(x));
                if (!tsX(as[0], ae[0], &xb, t0, sizeof(t0))) return false;
                at = g_tss.atom;
                bputf(&c, at ? "%s.%s()" : "(%s).%s()", x, m);
                snprintf(ct, sizeof(ct), "%s", strcmp(m, "abs") ? "f64" : t0);
            } else
                return false;
            k = ce + 1;
        } else if (!strcmp(nm, "Number") && kIs(k + 1, ".") && kIs(k + 2, "isInteger") && kIs(k + 3, "(") &&
                   kId(k + 4) && kIs(k + 5, ")")) {
            const char *ok = tsOkOf(k + 4);
            if (!ok) return false;
            bput(&c, ok);
            snprintf(ct, sizeof(ct), "bool");
            k += 6;
        } else if (!strcmp(nm, "Number") && kIs(k + 1, ".") && kIs(k + 2, "isNaN") && kIs(k + 3, "(") && kId(k + 4) &&
                   kIs(k + 5, ")") && tsOkOf(k + 4)) {
            /* `Number.isNaN(amount)` of a parsed number */
            bputf(&c, "!%s", tsOkOf(k + 4));
            snprintf(ct, sizeof(ct), "bool");
            k += 6;
        } else if (!strcmp(nm, "Object") && kIs(k + 1, ".") && (kIs(k + 2, "keys") || kIs(k + 2, "values")) &&
                   kIs(k + 3, "(")) {
            /* `Object.keys(m)`, `Object.values(m)` of a `Record` */
            ce = kCloseOf(k + 3);
            if (ce < 0 || ce >= j) return false;
            char mx[800], mt[48], in[48];
            SBuf mb;
            binit(&mb, mx, sizeof(mx));
            if (!tsX(k + 4, ce, &mb, mt, sizeof(mt)) || !mb.ok || !tsIsMapT(mt)) return false;
            bool keys = kIs(k + 2, "keys");
            tsInner(mt, in, sizeof(in));
            const char *kt = strncmp(mt, "HashMap<i64", 11) ? "String" : "i64";
            bputf(&c, g_tss.atom ? "%s.%s().cloned().collect::<Vec<%s>>()" : "(%s).%s().cloned().collect::<Vec<%s>>()", mx,
                  keys ? "keys" : "values", keys ? kt : in);
            snprintf(ct, sizeof(ct), "Vec<%s>", keys ? kt : in);
            k = ce + 1;
        } else if (!strcmp(nm, "isNaN") && na == 1 && ae[0] == as[0] + 1 && tsOkOf(as[0])) {
            bputf(&c, "!%s", tsOkOf(as[0]));
            snprintf(ct, sizeof(ct), "bool");
            k = ce + 1;
        } else if ((!strcmp(nm, "parseFloat") || !strcmp(nm, "parseInt") || !strcmp(nm, "Number")) && na >= 1) {
            bool in = !strcmp(nm, "parseInt");
            char t0[48];
            if (!tsX(as[0], ae[0], &c, t0, sizeof(t0))) return false;
            bputf(&c, ".trim().parse::<%s>().unwrap()", in ? "i64" : "f64");
            snprintf(ct, sizeof(ct), "%s", in ? "i64" : "f64");
            k = ce + 1;
        } else if (!strcmp(nm, "String") && na == 1) {
            char t0[48];
            if (!tsX(as[0], ae[0], &c, t0, sizeof(t0))) return false;
            bput(&c, ".to_string()");
            snprintf(ct, sizeof(ct), "String");
            k = ce + 1;
        } else if (call) {
            int f = tsFn(nm);
            if (f < 0 || g_tss.fnOpt[f]) return false;
            bputf(&c, "%s(", nm);
            for (int a = 0; a < na; a++) {
                char t0[48];
                if (a) bput(&c, ", ");
                if (!tsX(as[a], ae[a], &c, t0, sizeof(t0))) return false;
            }
            bput(&c, ")");
            snprintf(ct, sizeof(ct), "%s", g_tss.fnR[f]);
            k = ce + 1;
        } else {
            const char *vt = tsVarT(nm);
            bput(&c, nm);
            snprintf(ct, sizeof(ct), "%s", vt ? vt : "");
            k++;
        }
    } else
        return false;
    /* its calls */
    while (k < j) {
        if (kIs(k, "!")) {
            /* `m.get(k)!` */
            k++;
            continue;
        }
        if (kIs(k, "[") && tsIsStr(ct) && tsIntLit(k + 1, kCloseOf(k))) {
            /* `w[0]` of a text is its first letter: `w[0..1].to_string()` (a model tester's JavaScript series, walked
               ahead of round 1446) */
            char d[12];
            kText(k + 1, d, sizeof(d));
            bputf(&c, "[%s..%d].to_string()", d, atoi(d) + 1);
            snprintf(ct, sizeof(ct), "String");
            k = kCloseOf(k) + 1;
            continue;
        }
        if (kIs(k, "[")) {
            int e = kCloseOf(k);
            if (e < 0 || e >= j) return false;
            char it[48], in[48];
            bput(&c, "[");
            if (tsIsMapT(ct)) bput(&c, "&");
            if (!tsX(k + 1, e, &c, it, sizeof(it))) return false;
            bput(&c, "]");
            tsInner(ct, in, sizeof(in));
            if (!in[0] && !strcmp(ct, "Vec<&str>")) snprintf(in, sizeof(in), "&str");
            snprintf(ct, sizeof(ct), "%s", in);
            k = e + 1;
            continue;
        }
        if (!kIs(k, ".") || !kId(k + 1)) return false;
        char m[32];
        kText(k + 1, m, sizeof(m));
        if (!kIs(k + 2, "(")) {
            if (!strcmp(m, "length") || !strcmp(m, "size")) {
                if (!strncmp(ct, "@iter<", 6)) bput(&c, ".count()");
                else bput(&c, ".len()");
                snprintf(ct, sizeof(ct), "i64");
            } else {
                const char *ft = tsFieldT(ct, m);
                if (!ft) return false;
                bputf(&c, ".%s", m);
                snprintf(ct, sizeof(ct), "%s", ft);
            }
            k += 2;
            continue;
        }
        int ce = kCloseOf(k + 2);
        if (ce < 0 || ce >= j) return false;
        int as[8], ae[8];
        int na = ce > k + 3 ? tsArgs(k + 3, ce, as, ae, 8) : 0;
        char t0[48], in[48];
        tsInner(ct, in, sizeof(in));
        TsCls *Cm = tsCls(ct);
        int mi = tsMethod(Cm, m);
        if (mi >= 0) {
            /* `accounts[name].apply(kind, amount)`: `Account__apply(&mut accounts[&name], kind, amount)` */
            if (na != Cm->mnp[mi]) return false;
            char rc[1500];
            snprintf(rc, sizeof(rc), "%s", cur);
            binit(&c, cur, sizeof(cur));
            bputf(&c, "%s__%s(&mut %s", Cm->name, m, rc);
            for (int a = 0; a < na; a++) {
                bput(&c, ", ");
                if (!tsXAs(as[a], ae[a], Cm->mpt[mi][a], &c, t0, sizeof(t0))) return false;
            }
            bput(&c, ")");
            snprintf(ct, sizeof(ct), "%s", Cm->mr[mi]);
            k = ce + 1;
            continue;
        }
        if (tsIsStr(ct)) {
            if (!strcmp(m, "trim") && !na) bput(&c, ".trim()");
            else if (!strcmp(m, "toLowerCase") && !na) bput(&c, ".to_lowercase()");
            else if (!strcmp(m, "toUpperCase") && !na) bput(&c, ".to_uppercase()");
            else if (!strcmp(m, "toString") && !na) bput(&c, ".to_string()");
            else if (!strcmp(m, "split") && na == 1 && g_tk[as[0]].k == 's' && ae[0] == as[0] + 1) {
                const char *sa = g_tk[as[0]].a + 1, *sb = g_tk[as[0]].b - 1;
                if (sb - sa == 1 && *sa != '\\' && *sa != '\'') bputf(&c, ".split('%c').collect::<Vec<&str>>()", *sa);
                else {
                    bput(&c, ".split(");
                    tsStr(as[0], &c);
                    bput(&c, ").collect::<Vec<&str>>()");
                }
                snprintf(ct, sizeof(ct), "Vec<&str>");
                k = ce + 1;
                continue;
            } else if ((!strcmp(m, "includes") || !strcmp(m, "startsWith") || !strcmp(m, "endsWith")) && na == 1) {
                bputf(&c, ".%s(", !strcmp(m, "includes") ? "contains" : !strcmp(m, "startsWith") ? "starts_with" : "ends_with");
                if (!tsX(as[0], ae[0], &c, t0, sizeof(t0))) return false;
                bput(&c, ")");
                snprintf(ct, sizeof(ct), "bool");
                k = ce + 1;
                continue;
            } else if ((!strcmp(m, "padStart") || !strcmp(m, "padEnd")) && na == 1 && tsIntLit(as[0], ae[0])) {
                char w[8];
                kText(as[0], w, sizeof(w));
                char x[1500];
                snprintf(x, sizeof(x), "%s", cur);
                binit(&c, cur, sizeof(cur));
                bputf(&c, "format!(\"{:%s%s}\", %s)", !strcmp(m, "padStart") ? ">" : "<", w, x);
                snprintf(ct, sizeof(ct), "String");
                k = ce + 1;
                continue;
            } else if ((!strcmp(m, "slice") || !strcmp(m, "substring")) && (na == 1 || na == 2) &&
                       tsIntLit(as[0], ae[0]) && (na == 1 || tsIntLit(as[1], ae[1]))) {
                /* `w.slice(1)`: from the second letter, `w[1..].to_string()`; `w.slice(0, 3)` is `w[0..3]` (a model
                   tester's JavaScript series, walked ahead of round 1446) */
                char d0[12], d1[12] = "";
                kText(as[0], d0, sizeof(d0));
                if (na == 2) kText(as[1], d1, sizeof(d1));
                bputf(&c, "[%s..%s].to_string()", d0, d1);
            } else if (!strcmp(m, "repeat") && na == 1) {
                bput(&c, ".repeat(");
                if (!tsX(as[0], ae[0], &c, t0, sizeof(t0))) return false;
                bput(&c, ")");
            } else
                return false;
            if (strcmp(m, "trim")) snprintf(ct, sizeof(ct), "String");
            k = ce + 1;
            continue;
        }
        if (tsIsReal(ct) || tsIsInt(ct)) {
            if (!strcmp(m, "toFixed") && na == 1 && tsIntLit(as[0], ae[0])) {
                char d[8], x[1500];
                kText(as[0], d, sizeof(d));
                snprintf(x, sizeof(x), "%s", cur);
                binit(&c, cur, sizeof(cur));
                bputf(&c, "format!(\"{:.%s}\", %s)", d, x);
                snprintf(ct, sizeof(ct), "String");
            } else if (!strcmp(m, "toString") && !na) {
                bput(&c, ".to_string()");
                snprintf(ct, sizeof(ct), "String");
            } else
                return false;
            k = ce + 1;
            continue;
        }
        if (tsIsVec(ct) || !strncmp(ct, "@iter<", 6)) {
            bool it = !strncmp(ct, "@iter<", 6);
            if (!strcmp(m, "includes") && na == 1 && !it) {
                bput(&c, ".contains(&");
                if (!tsX(as[0], ae[0], &c, t0, sizeof(t0))) return false;
                bput(&c, ")");
                snprintf(ct, sizeof(ct), "bool");
            } else if (!strcmp(m, "join") && na == 1 && !it) {
                bput(&c, ".join(");
                if (!tsX(as[0], ae[0], &c, t0, sizeof(t0))) return false;
                bput(&c, ")");
                snprintf(ct, sizeof(ct), "String");
            } else if (!strcmp(m, "slice") && !na && !it) {
                bput(&c, ".clone()");
            } else if (!strcmp(m, "sort") && na == 1 && !it) {
                /* `.sort((a, b) => a.name.localeCompare(b.name))`: `sorted_by(xs, "name")`, a tie's key inside (round 1400) */
                char an[3][32], keys[3][32];
                int nn, ea, eb, nk = 0, p;
                bool pair, desc[3];
                if (!tsArrow(as[0], ae[0], an, &nn, &pair, &ea, &eb) || nn != 2 || pair) return false;
                for (p = ea; p < eb && nk < 3;) {
                    int e = kTop(p, eb, "||");
                    if (e < 0) e = eb;
                    char x[32], y[32], f[32], f2[32];
                    bool num = e - p == 7 && kId(p) && kIs(p + 1, ".") && kId(p + 2) && kIs(p + 3, "-") && kId(p + 4) &&
                               kIs(p + 5, ".") && kId(p + 6);
                    bool txt = e - p == 10 && kId(p) && kIs(p + 1, ".") && kId(p + 2) && kIs(p + 3, ".") &&
                               kIs(p + 4, "localeCompare") && kIs(p + 5, "(") && kId(p + 6) && kIs(p + 7, ".") && kId(p + 8) &&
                               kIs(p + 9, ")");
                    if (!num && !txt) return false;
                    kText(p, x, sizeof(x));
                    kText(p + 2, f, sizeof(f));
                    kText(num ? p + 4 : p + 6, y, sizeof(y));
                    kText(num ? p + 6 : p + 8, f2, sizeof(f2));
                    const char *ft = tsFieldT(in, f);
                    if (!ft || strcmp(f, f2) || (num ? !(tsIsReal(ft) || tsIsInt(ft)) : !tsIsStr(ft))) return false;
                    if (!strcmp(x, an[0]) && !strcmp(y, an[1])) desc[nk] = false;
                    else if (!strcmp(x, an[1]) && !strcmp(y, an[0])) desc[nk] = true;
                    else return false;
                    snprintf(keys[nk++], sizeof(keys[0]), "%s", f);
                    p = e + 1;
                }
                if (p < eb || !nk) return false;
                char rc[1500];
                snprintf(rc, sizeof(rc), "%s", cur);
                binit(&c, cur, sizeof(cur));
                for (int x = 0; x < nk; x++) bput(&c, desc[x] ? "sorted_by_desc(" : "sorted_by(");
                bput(&c, rc);
                for (int x = nk - 1; x >= 0; x--) bputf(&c, ", \"%s\")", keys[x]);
            } else if (!strcmp(m, "sort") && !na && !it && !strcmp(in, "String")) {
                /* `Object.keys(m).sort()` */
                char rc[1500];
                snprintf(rc, sizeof(rc), "%s", cur);
                binit(&c, cur, sizeof(cur));
                bputf(&c, "sorted(%s)", rc);
            } else if ((!strcmp(m, "filter") || !strcmp(m, "map") || !strcmp(m, "some") || !strcmp(m, "every")) &&
                       na == 1) {
                char bt[48], body[1200];
                SBuf bb;
                binit(&bb, body, sizeof(body));
                if (!tsLambda(as[0], ae[0], in, &bb, bt, sizeof(bt), 1) || !bb.ok) return false;
                const char *rm = !strcmp(m, "some") ? "any" : !strcmp(m, "every") ? "all" : m;
                bputf(&c, "%s.%s(%s)", it ? "" : ".iter()", rm, body);
                if (!strcmp(m, "filter")) snprintf(ct, sizeof(ct), "@iter<%s>", in);
                else if (!strcmp(m, "map")) snprintf(ct, sizeof(ct), "@iter<%s>", tsIsStr(bt) ? "String" : bt);
                else snprintf(ct, sizeof(ct), "bool");
            } else if (!strcmp(m, "reduce") && !it) {
                char rc[1500];
                snprintf(rc, sizeof(rc), "%s", cur);
                binit(&c, cur, sizeof(cur));
                if (!tsReduce(rc, in, k + 3, ce, &c, ct, sizeof(ct))) return false;
            } else
                return false;
            k = ce + 1;
            continue;
        }
        if (tsIsMapT(ct)) {
            if (!strcmp(m, "has") && na == 1) {
                bput(&c, ".contains_key(&");
                if (!tsX(as[0], ae[0], &c, t0, sizeof(t0))) return false;
                bput(&c, ")");
                snprintf(ct, sizeof(ct), "bool");
            } else if (!strcmp(m, "get") && na == 1) {
                bput(&c, "[&");
                if (!tsX(as[0], ae[0], &c, t0, sizeof(t0))) return false;
                bput(&c, "]");
                snprintf(ct, sizeof(ct), "%s", in);
            } else
                return false;
            k = ce + 1;
            continue;
        }
        return false;
    }
    if (!strncmp(ct, "@iter<", 6)) {
        /* the end of a chain: its list */
        char in[48];
        tsInner(ct, in, sizeof(in));
        if (strstr(cur, ".filter(") && !strstr(cur, ".map(")) bputf(&c, ".cloned().collect::<Vec<%s>>()", in);
        else bputf(&c, ".collect::<Vec<%s>>()", in);
        snprintf(ct, sizeof(ct), "Vec<%s>", in);
    }
    if (!c.ok) return false;
    bput(o, cur);
    snprintf(ty, tn, "%s", ct);
    g_tss.atom = true;
    return o->ok;
}

/* the last op of one of ops at depth 0 in i to j, a binary one */
static int kTopLast(int i, int j, const char *const *ops) {
    int d = 0, at = -1;
    for (int k = i; k < j; k++) {
        if (kOpenT(k)) d++;
        else if (kCloseT(k)) d--;
        else if (d == 0 && k > i)
            for (int q = 0; ops[q]; q++)
                if (kIs(k, ops[q]) && g_tk[k].k == 'p') {
                    /* `-` after an operator is a sign */
                    TsTok *p = &g_tk[k - 1];
                    bool val = p->k == 'i' || p->k == 'n' || p->k == 's' || p->k == 't' || kCloseT(k - 1) ||
                               (p->k == 'p' && p->b - p->a == 1 && *p->a == '!');
                    if (val) at = k;
                    break;
                }
    }
    return at;
}

/* `a + "-" + b` with a string: `format!("{}-{}", a, b)` */
static bool tsConcat(int i, int j, SBuf *o) {
    char f[800], a[1200];
    SBuf fb, ab;
    binit(&fb, f, sizeof(f));
    binit(&ab, a, sizeof(a));
    int p = i;
    while (p < j) {
        int d = 0, e = j;
        for (int k = p; k < j; k++) {
            if (kOpenT(k)) d++;
            else if (kCloseT(k)) d--;
            else if (d == 0 && k > p && kIs(k, "+")) {
                e = k;
                break;
            }
        }
        if (e == p + 1 && g_tk[p].k == 't') {
            if (!tsTemplate(p, &fb, &ab)) return false;
        } else if (!tsFmtArg(p, e, &fb, &ab))
            return false;
        p = e + 1;
    }
    if (!fb.ok || !ab.ok) return false;
    bputf(o, "format!(\"%s\"%s)", f, a);
    return o->ok;
}

static bool tsX(int i, int j, SBuf *o, char *ty, size_t tn) {
    if (i >= j) return false;
    ty[0] = '\0';
    /* `c ? a : b` */
    int q = kTop(i, j, "?");
    if (q > i) {
        int cl = kTop(q + 1, j, ":");
        if (cl < 0) return false;
        char t0[48], t1[48], cb[800];
        SBuf cB;
        binit(&cB, cb, sizeof(cb));
        if (!tsX(i, q, &cB, t0, sizeof(t0)) || !cB.ok) return false;
        bool ca = g_tss.atom;
        bput(o, "if ");
        /* `xs.length ? a : b`: a number is true when it is not 0 (round 1398) */
        if (tsIsInt(t0) || tsIsReal(t0)) bputf(o, ca ? "%s != 0%s" : "(%s) != 0%s", cb, tsIsReal(t0) ? ".0" : "");
        else bput(o, cb);
        bput(o, " { ");
        if (!tsX(q + 1, cl, o, t1, sizeof(t1))) return false;
        bput(o, " } else { ");
        if (!tsXAs(cl + 1, j, t1, o, t0, sizeof(t0))) return false;
        bput(o, " }");
        snprintf(ty, tn, "%s", t1);
        g_tss.atom = false;
        return o->ok;
    }
    static const char *const lv0[] = { "??", NULL }, *const lv1[] = { "||", NULL }, *const lv2[] = { "&&", NULL },
                             *const lv3[] = { "===", "!==", "==", "!=", NULL }, *const lv4[] = { "<", ">", "<=", ">=", NULL },
                             *const lv5[] = { "+", "-", NULL }, *const lv6[] = { "*", "/", "%", NULL };
    static const char *const *const lv[] = { lv0, lv1, lv2, lv3, lv4, lv5, lv6 };
    for (int L = 0; L < 7; L++) {
        if (L == 4) {
            /* `name in accounts`: `accounts.contains_key(&name)` (a model tester's round 1392) */
            int kin = -1, d = 0;
            for (int q = i; q < j && kin < 0; q++) {
                if (kOpenT(q)) d++;
                else if (kCloseT(q)) d--;
                else if (d == 0 && q > i && g_tk[q].k == 'i' && kIs(q, "in")) kin = q;
            }
            if (kin > i && kin + 1 < j) {
                char mx[800], mt[48], kt[48];
                SBuf mb;
                binit(&mb, mx, sizeof(mx));
                if (!tsX(kin + 1, j, &mb, mt, sizeof(mt)) || !mb.ok) return false;
                bool set = !strcmp(mt, "HashSet<String>");
                if (!tsIsMapT(mt) && !set) return false;
                bputf(o, g_tss.atom ? "%s.%s(&" : "(%s).%s(&", mx, set ? "contains" : "contains_key");
                if (!tsX(i, kin, o, kt, sizeof(kt))) return false;
                bput(o, ")");
                snprintf(ty, tn, "bool");
                g_tss.atom = true;
                return o->ok;
            }
        }
        int k = kTopLast(i, j, lv[L]);
        if (k < 0) continue;
        char op[4];
        kText(k, op, sizeof(op));
        bool eq = !strcmp(op, "===") || !strcmp(op, "=="), ne = !strcmp(op, "!==") || !strcmp(op, "!=");
        /* `s === null` */
        if ((eq || ne) && k == i + 1 && k + 2 == j && (kIs(k + 1, "null") || kIs(k + 1, "undefined"))) {
            const char *ok = tsOkOf(i);
            if (!ok) return false;
            bputf(o, "%s%s", eq ? "!" : "", ok);
            snprintf(ty, tn, "bool");
            g_tss.atom = false;
            return o->ok;
        }
        bool orGet = !strcmp(op, "??") || !strcmp(op, "||");
        if (orGet && kId(i) && kIs(i + 1, ".") && kIs(i + 2, "get") && kIs(i + 3, "(") && kCloseOf(i + 3) == k - 1) {
            /* `m.get(k) ?? 0` */
            char nm[32];
            kText(i, nm, sizeof(nm));
            const char *mt = tsVarT(nm);
            if (!mt || !tsIsMapT(mt)) return false;
            char vt[48], kt[48], dt[48];
            tsInner(mt, vt, sizeof(vt));
            bputf(o, "%s.get(&", nm);
            if (!tsX(i + 4, k - 1, o, kt, sizeof(kt))) return false;
            bputf(o, ").%s().unwrap_or(", tsIsReal(vt) || tsIsInt(vt) || !strcmp(vt, "bool") ? "copied" : "cloned");
            if (!tsXAs(k + 1, j, vt, o, dt, sizeof(dt))) return false;
            bput(o, ")");
            snprintf(ty, tn, "%s", vt);
            g_tss.atom = true;
            return o->ok;
        }
        if (!strcmp(op, "??")) return false;
        char lb[1500], rb[1500], lt[48], rt[48];
        SBuf lB, rB;
        binit(&lB, lb, sizeof(lb));
        binit(&rB, rb, sizeof(rb));
        if (!tsX(i, k, &lB, lt, sizeof(lt))) return false;
        bool la = g_tss.atom;
        if (!tsX(k + 1, j, &rB, rt, sizeof(rt))) return false;
        bool ra = g_tss.atom;
        if (!lB.ok || !rB.ok) return false;
        if (!strcmp(op, "||") && tsIsStr(lt) && tsIsStr(rt)) {
            /* `text || "none"`: the text, or "none" when it is empty (round 1400) */
            bputf(o, la ? "if %s.is_empty() { %s } else { %s }" : "if (%s).is_empty() { %s } else { %s }", lb, rb, lb);
            snprintf(ty, tn, "String");
            g_tss.atom = false;
            return o->ok;
        }
        if (!strcmp(op, "+") && (tsIsStr(lt) || tsIsStr(rt))) {
            if (!tsConcat(i, j, o)) return false;
            snprintf(ty, tn, "String");
            g_tss.atom = true;
            return o->ok;
        }
        bool num = L >= 4;
        if (L == 3 || L == 4 || L == 5 || L == 6) {
            bool lr = tsIsReal(lt), rr = tsIsReal(rt), li = tsIsInt(lt), ri = tsIsInt(rt);
            char nl[1520], nr[1520];
            snprintf(nl, sizeof(nl), "%s", lb);
            snprintf(nr, sizeof(nr), "%s", rb);
            bool toReal = !strcmp(op, "/") && li && ri;
            if ((lr && ri) || toReal) {
                if (tsIntLit(k + 1, j) || (kIs(k + 1, "-") && tsIntLit(k + 2, j) && rb[0] == '-'))
                    snprintf(nr, sizeof(nr), "%s.0", rb);
                else snprintf(nr, sizeof(nr), ra ? "%s as f64" : "(%s) as f64", rb);
            }
            if ((li && rr) || toReal) {
                if (tsIntLit(i, k) || (kIs(i, "-") && tsIntLit(i + 1, k) && lb[0] == '-')) snprintf(nl, sizeof(nl), "%s.0", lb);
                else snprintf(nl, sizeof(nl), la ? "%s as f64" : "(%s) as f64", lb);
            }
            bputf(o, "%s %s %s", nl, eq ? "==" : ne ? "!=" : op, nr);
            if (L >= 5) snprintf(ty, tn, "%s", lr || rr || toReal ? "f64" : lt);
            else snprintf(ty, tn, "bool");
        } else {
            bputf(o, "%s %s %s", lb, op, rb);
            snprintf(ty, tn, "bool");
        }
        (void)num;
        g_tss.atom = false;
        return o->ok;
    }
    if (kIs(i, "!")) {
        char mn[32] = "";
        if (kId(i + 1)) kText(i + 1, mn, sizeof(mn));
        const char *mt = mn[0] ? tsVarT(mn) : NULL;
        if (j == i + 2 && tsOkOf(i + 1)) {
            /* `!s` of a `T | null` */
            bputf(o, "!%s", tsOkOf(i + 1));
        } else if (mt && tsIsMapT(mt) && kIs(i + 2, "[") && kCloseOf(i + 2) == j - 1) {
            /* `!m[k]` of a map: `!m.contains_key(&k)` (round 1398) */
            char t0[48];
            bputf(o, "!%s.contains_key(&", mn);
            if (!tsX(i + 3, j - 1, o, t0, sizeof(t0))) return false;
            bput(o, ")");
        } else {
            /* `!name` of a string is `name.is_empty()` (a model tester's round 1392) */
            char x[1500], t0[48];
            SBuf xb;
            binit(&xb, x, sizeof(x));
            if (!tsX(i + 1, j, &xb, t0, sizeof(t0)) || !xb.ok) return false;
            bool at = g_tss.atom;
            if (tsIsStr(t0)) bputf(o, at ? "%s.is_empty()" : "(%s).is_empty()", x);
            else if (tsIsInt(t0) || tsIsReal(t0)) bputf(o, at ? "%s == 0%s" : "(%s) == 0%s", x, tsIsReal(t0) ? ".0" : "");
            else bputf(o, "!%s", x);
        }
        snprintf(ty, tn, "bool");
        g_tss.atom = false;
        return o->ok;
    }
    if (kIs(i, "-")) {
        bput(o, "-");
        if (!tsX(i + 1, j, o, ty, tn)) return false;
        g_tss.atom = false;
        return o->ok;
    }
    return tsPost(i, j, o, ty, tn);
}

/* ---- statements ---- */

static bool tsStmts(int i, int j, SBuf *o);
static bool tsStmt(int i, int j, SBuf *o);
static bool tsSwitch(int i, int j, SBuf *o);

/* a body from i to j: a block, an open `{` the next lines go on, or one statement */
static bool tsBody(int i, int j, SBuf *o) {
    if (kIs(i, "{")) {
        int e = kCloseOf(i);
        if (e < 0) {
            if (i + 1 != j) return false;
            bput(o, "{");
            return o->ok;
        }
        if (e != j - 1) return false;
        bput(o, "{ ");
        if (!tsStmts(i + 1, e, o)) return false;
        bput(o, " }");
        return o->ok;
    }
    bput(o, "{ ");
    if (!tsStmt(i, j, o)) return false;
    bput(o, " }");
    return o->ok;
}

/* a `const` or `let` from i (the word) to j */
static bool tsDecl0(int i, int j, SBuf *o);

/* `const x = ...;`, with the name it declares known while its value is read */
static bool tsDecl(int i, int j, SBuf *o) {
    char saved[32];
    snprintf(saved, sizeof(saved), "%s", g_tsDeclNm);
    if (kId(i + 1)) kText(i + 1, g_tsDeclNm, sizeof(g_tsDeclNm));
    bool ok = tsDecl0(i, j, o);
    snprintf(g_tsDeclNm, sizeof(g_tsDeclNm), "%s", saved);
    return ok;
}

static bool tsArrowFn(int k, int j, SBuf *o, bool record);

static bool tsDecl0(int i, int j, SBuf *o) {
    int n = i + 1;
    if (!kId(n)) return false;
    if (kIs(n + 1, "=") && kIs(n + 2, "(") && kCloseOf(n + 2) > 0 && kTop(kCloseOf(n + 2) + 1, j, "=>") > 0)
        return tsArrowFn(i, j, o, false);
    char nm[32];
    kText(n, nm, sizeof(nm));
    int eq = kTop(n, j, "=");
    if (eq < 0) {
        /* `let best: Shipment | undefined;` and the like */
        return false;
    }
    char at[48] = "";
    if (kIs(n + 1, ":")) {
        if (!tsType(n + 2, eq, false, at, sizeof(at))) return false;
    } else if (eq != n + 1)
        return false;
    int r = eq + 1;
    if (r >= j) return false;
    /* `parseFloat(s)`, `Number(s)`, `parseInt(s, 10)`: the value and a Bool that says it is a number */
    if (kId(r) && kIs(r + 1, "(") && kCloseOf(r + 1) == j - 1 &&
        (kIs(r, "parseFloat") || kIs(r, "parseInt") || kIs(r, "Number"))) {
        int as[3], ae[3];
        int na = tsArgs(r + 2, j - 1, as, ae, 3);
        if (na < 1 || (na > 1 && !kIs(r, "parseInt"))) return false;
        bool in = kIs(r, "parseInt") || (kIs(r, "Number") && tsInList(g_tss.ints, g_tss.nint, nm));
        /* the text in Aether's words: `parts[1]`, `p[2].trim()` */
        int ea = ae[0];
        if (ea - as[0] >= 4 && kIs(ea - 1, ")") && kIs(ea - 2, "(") && kIs(ea - 3, "trim") && kIs(ea - 4, ".")) ea -= 4;
        for (int k = as[0]; k < ea; k++)
            if (kIs(k, "(") || (kIs(k, ".") && !(kId(k + 1) && !kIs(k + 2, "(")))) return false;
        char arg[400];
        SBuf ab;
        binit(&ab, arg, sizeof(arg));
        char t0[48];
        if (!tsX(as[0], ea, &ab, t0, sizeof(t0)) || !ab.ok) return false;
        const char *ok = tsAddOk(nm, false);
        if (!ok) return false;
        bputf(o, "let (%s, %s) = %s(trim(%s));", nm, ok, in ? "try_parse_int" : "try_parse_real", arg);
        tsSetVar(nm, in ? "i64" : "f64");
        return o->ok;
    }
    /* `const s = parse(line);` of a `T | null` */
    if (kId(r) && kIs(r + 1, "(") && kCloseOf(r + 1) == j - 1) {
        char fn[32];
        kText(r, fn, sizeof(fn));
        int f = tsFn(fn);
        if (f >= 0 && g_tss.fnOpt[f]) {
            const char *ok = tsAddOk(nm, true);
            if (!ok) return false;
            bputf(o, "let (%s, %s) = %s(", nm, ok, fn);
            int as[8], ae[8];
            int na = tsArgs(r + 2, j - 1, as, ae, 8);
            for (int a = 0; a < na; a++) {
                char t0[48];
                if (a) bput(o, ", ");
                for (int k = as[a]; k < ae[a]; k++)
                    if (kIs(k, "(") || kIs(k, "[")) return false;
                if (!tsX(as[a], ae[a], o, t0, sizeof(t0))) return false;
            }
            bput(o, ");");
            tsSetVar(nm, g_tss.fnR[f]);
            return o->ok;
        }
    }
    /* `[...stats.keys()].sort((a, b) => stats.get(b)!.n - stats.get(a)!.n || a.localeCompare(b))`: the keys, sorted
       through a record of keys that the rewrite tells itself (a model tester's TypeScript series, walked ahead of round
       1438) */
    {
        int mvk = -1, sp = -1;
        if (kIs(r, "[") && kIs(r + 1, "...") && kId(r + 2) && kIs(r + 3, ".") && kIs(r + 4, "keys") && kIs(r + 5, "(") &&
            kIs(r + 6, ")") && kIs(r + 7, "]"))
            mvk = r + 2, sp = r + 8;
        else if (kIs(r, "Array") && kIs(r + 1, ".") && kIs(r + 2, "from") && kIs(r + 3, "(") && kId(r + 4) &&
                 kIs(r + 5, ".") && kIs(r + 6, "keys") && kIs(r + 7, "(") && kIs(r + 8, ")") && kIs(r + 9, ")"))
            mvk = r + 4, sp = r + 10;
        if (mvk > 0 && kIs(sp, ".") && kIs(sp + 1, "sort") && kIs(sp + 2, "(") && kCloseOf(sp + 2) == j - 1 &&
            kCloseOf(sp + 2) > sp + 3 && g_tsLine > 0 && g_tsLine < g_tsToldN) {
            char mn[32], an[3][32], vt[48];
            kText(mvk, mn, sizeof(mn));
            const char *mt = tsVarT(mn);
            int nn, ea, eb;
            bool pair;
            if (!mt || strncmp(mt, "HashMap<String, ", 16) || !tsArrow(sp + 3, j - 1, an, &nn, &pair, &ea, &eb) ||
                nn != 2 || pair)
                return false;
            tsInner(mt, vt, sizeof(vt));
            char kf[4][32], kt[4][8];
            bool kdesc[4], kname[4];
            int nk = 0, nnum = 0;
            for (int p = ea; p < eb;) {
                int e = kTop(p, eb, "||");
                if (e < 0) e = eb;
                if (nk >= 4) return false;
                if (e == p + 6 && kId(p) && kIs(p + 1, ".") && kIs(p + 2, "localeCompare") && kIs(p + 3, "(") &&
                    kId(p + 4) && kIs(p + 5, ")")) {
                    bool asc = kIs(p, an[0]) && kIs(p + 4, an[1]), desc = kIs(p, an[1]) && kIs(p + 4, an[0]);
                    if (!asc && !desc) return false;
                    kname[nk] = true;
                    kdesc[nk] = desc;
                    kf[nk][0] = '\0';
                    nk++;
                } else {
                    int m = kTop(p, e, "-");
                    if (m < 0) return false;
                    char fl[2][32];
                    int who[2];
                    for (int side = 0; side < 2; side++) {
                        int s0 = side ? m + 1 : p, s1 = side ? e : m;
                        if (!(kIs(s0, mn) && kIs(s0 + 1, ".") && kIs(s0 + 2, "get") && kIs(s0 + 3, "(") && kId(s0 + 4) &&
                              kIs(s0 + 5, ")") && kIs(s0 + 6, "!")))
                            return false;
                        who[side] = kIs(s0 + 4, an[0]) ? 0 : kIs(s0 + 4, an[1]) ? 1 : -1;
                        if (who[side] < 0) return false;
                        if (s1 == s0 + 7) fl[side][0] = '\0';
                        else if (s1 == s0 + 9 && kIs(s0 + 7, ".") && kId(s0 + 8)) kText(s0 + 8, fl[side], sizeof(fl[0]));
                        else return false;
                    }
                    if (who[0] == who[1] || strcmp(fl[0], fl[1])) return false;
                    const char *ft = fl[0][0] ? tsFieldT(vt, fl[0]) : vt;
                    if (!ft || (!tsIsInt(ft) && !tsIsReal(ft))) return false;
                    snprintf(kt[nk], sizeof(kt[0]), "%s", tsIsInt(ft) ? "Int" : "Real");
                    snprintf(kf[nk], sizeof(kf[0]), "%s", fl[0]);
                    kname[nk] = false;
                    kdesc[nk] = who[0] == 1;
                    nk++;
                    nnum++;
                }
                p = e + 1;
            }
            if (!nk || !nnum) return false;
            char ty[32], ln[32], kv[32], kd[32];
            if (!tsFresh("Keyed", ty, sizeof(ty)) || !tsFresh("keyed", ln, sizeof(ln)) || !tsFresh("k", kv, sizeof(kv)) ||
                !tsFresh("kd", kd, sizeof(kd)))
                return false;
            static PSCAL_THREAD_LOCAL char told[1600];
            SBuf tb;
            binit(&tb, told, sizeof(told));
            bputf(&tb, "type %s { item: Text;", ty);
            for (int x = 0, q = 1; x < nk; x++)
                if (!kname[x]) bputf(&tb, " k%d: %s;", q++, kt[x]);
            bputf(&tb, " } let %s: %s[] = []; loop %s in keys(%s) { %s = %s + [new %s { item: %s", ln, ty, kv, mn, ln, ln, ty,
                  kv);
            for (int x = 0, q = 1; x < nk; x++)
                if (!kname[x]) bputf(&tb, ", k%d: %s[%s]%s%s", q++, mn, kv, kf[x][0] ? "." : "", kf[x]);
            bputf(&tb, " }]; } let %s: Text[] = []; loop %s in ", nm, kd);
            char keyN[4][8];
            for (int x = 0, q = 1; x < nk; x++) {
                if (kname[x]) snprintf(keyN[x], sizeof(keyN[0]), "item");
                else snprintf(keyN[x], sizeof(keyN[0]), "k%d", q++);
            }
            for (int x = 0; x < nk; x++) bput(&tb, kdesc[x] ? "sorted_by_desc(" : "sorted_by(");
            bput(&tb, ln);
            for (int x = nk - 1; x >= 0; x--) bputf(&tb, ", \"%s\")", keyN[x]);
            bputf(&tb, " { %s = %s + [%s.item]; }", nm, nm, kd);
            if (!tb.ok) return false;
            tsTell(g_tsLine, 'T', told);
            bputf(o, "let mut %s: Vec<String> = Vec::new();", nm);
            tsSetVar(nm, "Vec<String>");
            return o->ok;
        }
    }
    /* `const methods = new Set(reqs.map((r) => r.method));`: a set filled in a loop (a model tester's TypeScript
       series, walked ahead of round 1438) */
    if (kIs(r, "new") && kIs(r + 1, "Set") && kIs(r + 2, "(") && kCloseOf(r + 2) == j - 1 && kId(r + 3) &&
        kIs(r + 4, ".") && kIs(r + 5, "map") && kIs(r + 6, "(") && kCloseOf(r + 6) == j - 2) {
        char xn[32], an[3][32], in[48], body[800], bt[48];
        kText(r + 3, xn, sizeof(xn));
        const char *xt = tsVarT(xn);
        int nn, ea, eb;
        bool pair;
        if (!xt || !tsIsVec(xt) || !tsArrow(r + 7, j - 2, an, &nn, &pair, &ea, &eb) || nn != 1 || pair) return false;
        tsInner(xt, in, sizeof(in));
        tsSetVar(an[0], in);
        SBuf bb;
        binit(&bb, body, sizeof(body));
        if (!tsX(ea, eb, &bb, bt, sizeof(bt)) || !bb.ok || !tsIsStr(bt)) return false;
        bool own = bb.u > 0 && body[bb.u - 1] == ')';
        bputf(o, "let mut %s: HashSet<String> = HashSet::new(); for %s in &%s { %s.insert(%s%s); }", nm, an[0], xn, nm, body,
              own ? "" : ".clone()");
        tsSetVar(nm, "HashSet<String>");
        return o->ok;
    }
    /* `Object.keys(m).sort((a, b) => m[b] - m[a] || a.localeCompare(b))[0]`: the key with the most, the first by name
       on a tie, in a loop (round 1398) */
    if (kIs(r, "Object") && kIs(r + 1, ".") && kIs(r + 2, "keys") && kIs(r + 3, "(") && kId(r + 4) && kIs(r + 5, ")") &&
        kIs(r + 6, ".") && kIs(r + 7, "sort") && kIs(r + 8, "(")) {
        int se = kCloseOf(r + 8);
        char mn[32], an[3][32], vt[48];
        kText(r + 4, mn, sizeof(mn));
        const char *mt = tsVarT(mn);
        int nn, ea, eb;
        bool pair;
        if (se < 0 || !kIs(se + 1, "[") || !kIs(se + 2, "0") || !kIs(se + 3, "]") || se + 4 != j || !mt || !tsIsMapT(mt) ||
            !tsArrow(r + 9, se, an, &nn, &pair, &ea, &eb) || nn != 2 || pair)
            return false;
        tsInner(mt, vt, sizeof(vt));
        int x = ea;
        if (!(tsIsInt(vt) || tsIsReal(vt)) || !kIs(x, mn) || !kIs(x + 1, "[") || !kId(x + 2) || !kIs(x + 3, "]") ||
            !kIs(x + 4, "-") || !kIs(x + 5, mn) || !kIs(x + 6, "[") || !kId(x + 7) || !kIs(x + 8, "]"))
            return false;
        bool desc = kIs(x + 2, an[1]) && kIs(x + 7, an[0]), asc = kIs(x + 2, an[0]) && kIs(x + 7, an[1]);
        bool tie = eb == x + 16 && kIs(x + 9, "||") && kIs(x + 10, an[0]) && kIs(x + 11, ".") && kIs(x + 12, "localeCompare") &&
                   kIs(x + 13, "(") && kIs(x + 14, an[1]) && kIs(x + 15, ")");
        if ((!desc && !asc) || (!tie && eb != x + 9)) return false;
        bputf(o, "let mut %sKeys: Vec<String> = %s.keys().cloned().collect(); ", nm, mn);
        if (tie) bputf(o, "%sKeys.sort(); ", nm);
        bputf(o, "let mut %s = String::new(); let mut %sCount: %s = 0%s; for %sKey in &%sKeys { if %s.is_empty() || %s[%sKey] %s "
                 "%sCount { %sCount = %s[%sKey]; %s = %sKey.clone(); } }",
              nm, nm, vt, tsIsReal(vt) ? ".0" : "", nm, nm, nm, mn, nm, desc ? ">" : "<", nm, nm, mn, nm, nm, nm);
        tsSetVar(nm, "String");
        return o->ok;
    }
    /* `[...m.entries()].map(([k, v]) => ({ a: x, b }))`: a row type, and a loop that makes the rows */
    int mp = -1, mv = -1;
    if (kIs(r, "[") && kIs(r + 1, "...") && kId(r + 2)) {
        int e = kCloseOf(r);
        if ((e == r + 7 && kIs(r + 3, ".") && kIs(r + 4, "entries") && kIs(r + 5, "(") && kIs(r + 6, ")")) || e == r + 3) {
            mv = r + 2;
            mp = e + 1;
        }
    } else if (kIs(r, "Array") && kIs(r + 1, ".") && kIs(r + 2, "from") && kIs(r + 3, "(") && kId(r + 4)) {
        int e = kCloseOf(r + 3);
        if ((e == r + 9 && kIs(r + 5, ".") && kIs(r + 6, "entries") && kIs(r + 7, "(") && kIs(r + 8, ")")) || e == r + 5) {
            mv = r + 4;
            mp = e + 1;
        }
    } else if (kIs(r, "Object") && kIs(r + 1, ".") && kIs(r + 2, "entries") && kIs(r + 3, "(") && kId(r + 4) &&
               kIs(r + 5, ")")) {
        /* `Object.entries(m)` (round 1398) */
        mv = r + 4;
        mp = r + 6;
    }
    if (mp > 0 && kIs(mp, ".") && kIs(mp + 1, "map") && kIs(mp + 2, "(") && kCloseOf(mp + 2) == j - 1) {
        char mn[32];
        kText(mv, mn, sizeof(mn));
        const char *mt = tsVarT(mn);
        if (!mt || !tsIsMapT(mt)) return false;
        char vt[48];
        tsInner(mt, vt, sizeof(vt));
        char an[3][32];
        int nn, ea, eb, oa, bs = -1, be = -1;
        bool pair;
        if (tsArrow(mp + 3, j - 1, an, &nn, &pair, &ea, &eb)) {
            if (!pair || !kIs(ea, "(") || kCloseOf(ea) != eb - 1 || !kIs(ea + 1, "{") || kCloseOf(ea + 1) != eb - 2) return false;
            oa = ea + 1;
        } else {
            /* `([k, v]) => { const t = ...; return { k, t }; }`: its statements in the loop (round 1398) */
            int a0 = mp + 3;
            if (!kIs(a0, "(") || !kIs(a0 + 1, "[") || !kId(a0 + 2) || !kIs(a0 + 3, ",") || !kId(a0 + 4) || !kIs(a0 + 5, "]") ||
                !kIs(a0 + 6, ")") || !kIs(a0 + 7, "=>") || !kIs(a0 + 8, "{") || kCloseOf(a0 + 8) != j - 2)
                return false;
            int rt = kTop(a0 + 9, j - 2, "return");
            int oc = rt > 0 && kIs(rt + 1, "{") ? kCloseOf(rt + 1) : -1;
            if (oc < 0 || !(oc + 1 == j - 2 || (kIs(oc + 1, ";") && oc + 2 == j - 2))) return false;
            kText(a0 + 2, an[0], sizeof(an[0]));
            kText(a0 + 4, an[1], sizeof(an[1]));
            oa = rt + 1;
            bs = a0 + 9;
            be = rt;
        }
        tsSetVar(an[0], "String");
        tsSetVar(an[1], vt);
        static PSCAL_THREAD_LOCAL char body[4000];
        SBuf bb;
        binit(&bb, body, sizeof(body));
        if (be > bs && (!tsStmts(bs, be, &bb) || !bb.ok)) return false;
        if (g_tss.nty >= 16) return false;
        /* `rows` is `Row` */
        TsTy R;
        memset(&R, 0, sizeof(R));
        char base[32];
        snprintf(base, sizeof(base), "%s", nm);
        size_t bl = strlen(base);
        if (bl > 1 && base[bl - 1] == 's') base[--bl] = '\0';
        base[0] = (char)toupper((unsigned char)base[0]);
        snprintf(R.name, sizeof(R.name), "%s%s", base, tsTyOf(base) ? "Row" : "");
        char fields[1400];
        SBuf fb;
        binit(&fb, fields, sizeof(fields));
        int p = oa + 1, e = kCloseOf(oa);
        while (p < e) {
            int c = kTop(p, e, ",");
            int fe = c < 0 ? e : c;
            if (fe == p) {
                p = fe + 1;
                continue;
            }
            if (!kId(p) || R.nf >= 12) return false;
            kText(p, R.fn[R.nf], sizeof(R.fn[0]));
            char ft[48];
            bputf(&fb, "%s%s: ", R.nf ? ", " : "", R.fn[R.nf]);
            if (fe == p + 1) {
                const char *t = tsVarT(R.fn[R.nf]);
                if (!t) return false;
                snprintf(ft, sizeof(ft), "%s", t);
                bputf(&fb, tsIsStr(t) ? "%s.clone()" : "%s", R.fn[R.nf]);
            } else {
                if (!kIs(p + 1, ":") || !tsX(p + 2, fe, &fb, ft, sizeof(ft))) return false;
            }
            if (tsIsStr(ft)) snprintf(ft, sizeof(ft), "String");
            if (!strcmp(ft, "usize")) snprintf(ft, sizeof(ft), "i64");
            if (!ft[0] || ft[0] == '@') return false;
            snprintf(R.ft[R.nf], sizeof(R.ft[0]), "%s", ft);
            R.nf++;
            p = fe + 1;
        }
        if (!R.nf || !fb.ok) return false;
        R.line = -1; /* set by the caller to its line */
        g_tss.ty[g_tss.nty++] = R;
        bputf(o, "let mut %s: Vec<%s> = Vec::new(); for (%s, %s) in &%s { %s%s%s.push(%s { %s }); }", nm, R.name, an[0],
              an[1], mn, body, bb.u ? " " : "", nm, R.name, fields);
        char lt[48];
        snprintf(lt, sizeof(lt), "Vec<%s>", R.name);
        tsSetVar(nm, lt);
        return o->ok;
    }
    if (mp > 0 && kIs(mp, ".") && (kIs(mp + 1, "filter") || kIs(mp + 1, "map")) && kIs(mp + 2, "(")) {
        /* `[...m.entries()].filter(([k, v]) => c).map(([k]) => k).sort()`: a loop that keeps what passes (round 1398) */
        char mn[32], vt[48], k1[32] = "", v1[32] = "";
        kText(mv, mn, sizeof(mn));
        const char *mt = tsVarT(mn);
        if (!mt || !tsIsMapT(mt)) return false;
        tsInner(mt, vt, sizeof(vt));
        int q = mp, cs = -1, ce = -1;
        if (kIs(q + 1, "filter")) {
            int fe = kCloseOf(q + 2);
            char an[3][32];
            int nn;
            bool pair;
            if (fe < 0 || !tsArrow(q + 3, fe, an, &nn, &pair, &cs, &ce) || !pair) return false;
            snprintf(k1, sizeof(k1), "%s", an[0]);
            snprintf(v1, sizeof(v1), "%s", an[1]);
            q = fe + 1;
        }
        if (!kIs(q, ".") || !kIs(q + 1, "map") || !kIs(q + 2, "(")) return false;
        int me = kCloseOf(q + 2), a0 = q + 3, ab;
        char m1[32] = "", m2[32] = "";
        if (me < 0) return false;
        if (kIs(a0, "(") && kIs(a0 + 1, "[") && kId(a0 + 2) && kIs(a0 + 3, "]") && kIs(a0 + 4, ")") && kIs(a0 + 5, "=>")) {
            kText(a0 + 2, m1, sizeof(m1));
            ab = a0 + 6;
        } else if (kIs(a0, "(") && kIs(a0 + 1, "[") && kId(a0 + 2) && kIs(a0 + 3, ",") && kId(a0 + 4) && kIs(a0 + 5, "]") &&
                   kIs(a0 + 6, ")") && kIs(a0 + 7, "=>")) {
            kText(a0 + 2, m1, sizeof(m1));
            kText(a0 + 4, m2, sizeof(m2));
            ab = a0 + 8;
        } else
            return false;
        if (ab >= me || kIs(ab, "{") || (kIs(ab, "(") && kIs(ab + 1, "{"))) return false;
        if ((k1[0] && strcmp(k1, m1)) || (v1[0] && m2[0] && strcmp(v1, m2))) return false;
        snprintf(k1, sizeof(k1), "%s", m1);
        if (!v1[0]) snprintf(v1, sizeof(v1), "%s", m2);
        q = me + 1;
        bool srt = kIs(q, ".") && kIs(q + 1, "sort") && kIs(q + 2, "(") && kIs(q + 3, ")");
        if (srt) q += 4;
        if (q != j) return false;
        tsSetVar(k1, "String");
        if (v1[0]) tsSetVar(v1, vt);
        char cb[800], ct[48], xb[800], xt[48];
        SBuf cB, xB;
        binit(&cB, cb, sizeof(cb));
        binit(&xB, xb, sizeof(xb));
        if ((cs >= 0 && (!tsX(cs, ce, &cB, ct, sizeof(ct)) || !cB.ok)) || !tsX(ab, me, &xB, xt, sizeof(xt)) || !xB.ok)
            return false;
        if (!strcmp(xt, "&str")) snprintf(xt, sizeof(xt), "String");
        if (v1[0]) bputf(o, "let mut %s: Vec<%s> = Vec::new(); for (%s, %s) in &%s { ", nm, xt, k1, v1, mn);
        else bputf(o, "let mut %s: Vec<%s> = Vec::new(); for %s in %s.keys() { ", nm, xt, k1, mn);
        if (cs >= 0) bputf(o, "if %s { %s.push(%s); } }", cb, nm, xb);
        else bputf(o, "%s.push(%s); }", nm, xb);
        if (srt) bputf(o, " %s.sort();", nm);
        char lt[56];
        snprintf(lt, sizeof(lt), "Vec<%s>", xt);
        tsSetVar(nm, lt);
        return o->ok;
    }
    /* `xs.reduce((best, a) => (a.balance > best.balance ? a : best))`: a loop that keeps the one (round 1392) */
    int rp = -1, rs[3], re[3];
    for (int q = r + 2; q < j - 2; q++)
        if (kIs(q, "reduce") && kIs(q - 1, ".") && kIs(q + 1, "(") && kCloseOf(q + 1) == j - 1) rp = q;
    /* a sum, `xs.reduce((s, x) => s + x.n, 0)`, is the expression's (round 1398) */
    if (rp > 0 && !at[0] && tsArgs(rp + 2, j - 1, rs, re, 3) == 1) {
        int as[3], ae[3];
        int na = tsArgs(rp + 2, j - 1, as, ae, 3);
        char an[3][32];
        int nn, ea, eb;
        bool pair;
        if (na != 1 || !tsArrow(as[0], ae[0], an, &nn, &pair, &ea, &eb) || nn != 2 || pair) return false;
        if (kIs(ea, "(") && kCloseOf(ea) == eb - 1) ea++, eb--;
        int q = kTop(ea, eb, "?");
        int cl = q > ea ? kTop(q + 1, eb, ":") : -1;
        if (cl != q + 2 || eb != cl + 2 || !kId(q + 1) || !kId(cl + 1)) return false;
        bool keepX = kIs(q + 1, an[1]) && kIs(cl + 1, an[0]), keepAcc = kIs(q + 1, an[0]) && kIs(cl + 1, an[1]);
        if (!keepX && !keepAcc) return false;
        char xs[800], xt[48], et[48];
        SBuf xB;
        binit(&xB, xs, sizeof(xs));
        if (!tsX(r, rp - 1, &xB, xt, sizeof(xt)) || !xB.ok || !tsIsVec(xt) || tsVarT(an[0])) return false;
        tsInner(xt, et, sizeof(et));
        tsSetVar(an[0], et);
        tsSetVar(an[1], et);
        char cs[800], ctt[48];
        SBuf cB;
        binit(&cB, cs, sizeof(cs));
        if (!tsX(ea, q, &cB, ctt, sizeof(ctt)) || !cB.ok) return false;
        bool ca = g_tss.atom;
        bputf(o, "let %sItems: Vec<%s> = %s; let mut %s = %sItems[0].clone(); for %s in &%sItems { if ", nm, et, xs, an[0],
              nm, an[1], nm);
        if (keepX) bput(o, cs);
        else bputf(o, ca ? "!%s" : "!(%s)", cs);
        bputf(o, " { %s = %s.clone(); } } let %s = %s;", an[0], an[1], nm, an[0]);
        tsSetVar(nm, et);
        return o->ok;
    }
    char rb[1500], rt[48];
    SBuf rB;
    binit(&rB, rb, sizeof(rb));
    if (!tsXAs(r, j, at, &rB, rt, sizeof(rt)) || !rB.ok) return false;
    const char *ty = at[0] ? at : rt;
    /* `let total = 0;` that a Real is added to */
    if (!at[0] && (tsIntLit(r, j) || (kIs(r, "-") && tsIntLit(r + 1, j))) && tsInList(g_tss.reals, g_tss.nreal, nm)) {
        bputf(o, "let mut %s: f64 = %s.0;", nm, rb);
        tsSetVar(nm, "f64");
        return o->ok;
    }
    /* `.split(',').collect::<Vec<&str>>()` is `let parts: Vec<&str> = s.split(',').collect();` */
    size_t rl = strlen(rb);
    const char *tf = NULL; /* the last: `.collect::<Vec<&str>>().iter().map(|s| s.trim()).collect::<...>()` (round 1400) */
    for (const char *s = strstr(rb, ".collect::<"); s; s = strstr(s + 1, ".collect::<")) tf = s;
    /* only when the `collect` ends the chain: `[...m.values()].reduce(...)` is `...collect::<Vec<i64>>().iter().sum::<i64>()`
       (a model tester's JavaScript series, walked ahead of round 1448) */
    if (tf && !strcmp(tf + strlen(tf) - 3, ">()") && (size_t)(tf - rb) + 11 < rl &&
        !memchr(tf + 11, '(', rl - (size_t)(tf - rb) - 11 - 3)) {
        char lt[48];
        snprintf(lt, sizeof(lt), "%.*s", (int)(rl - (size_t)(tf - rb) - 11 - 3), tf + 11);
        bputf(o, "let mut %s: %s = %.*s.collect();", nm, at[0] ? at : lt, (int)(tf - rb), rb);
        tsSetVar(nm, at[0] ? at : lt);
        return o->ok;
    }
    /* `new Map<string, T[]>()`: its type on the `let` */
    if (!at[0] && (tsIsMapT(rt) || tsIsVec(rt) || !strcmp(rt, "HashSet<String>")) &&
        (!strcmp(rb, "HashMap::new()") || !strcmp(rb, "Vec::new()") || !strcmp(rb, "HashSet::new()")))
        snprintf(at, sizeof(at), "%s", rt);
    if (at[0]) bputf(o, "let mut %s: %s = %s;", nm, at, rb);
    else bputf(o, "let mut %s = %s;", nm, rb);
    tsSetVar(nm, !strcmp(ty, "usize") ? "i64" : ty);
    return o->ok;
}

/* `rows.sort((a, b) => b.kg - a.kg || a.city.localeCompare(b.city))` from the receiver's name at i */
static bool tsSort(int i, int ai, int aj, SBuf *o) {
    char xs[32];
    kText(i, xs, sizeof(xs));
    const char *lt = tsVarT(xs);
    if (!lt || !tsIsVec(lt)) return false;
    char et[48];
    tsInner(lt, et, sizeof(et));
    if (ai == aj) {
        bputf(o, "%s.sort();", xs);
        return o->ok;
    }
    char an[3][32];
    int nn, ea, eb;
    bool pair;
    if (!tsArrow(ai, aj, an, &nn, &pair, &ea, &eb) || nn != 2 || pair) return false;
    bputf(o, "%s.sort_by(|%s, %s| ", xs, an[0], an[1]);
    int p = ea, n = 0;
    while (p < eb) {
        int d = 0, e = eb;
        for (int k = p; k < eb; k++) {
            if (kOpenT(k)) d++;
            else if (kCloseT(k)) d--;
            else if (d == 0 && kIs(k, "||")) {
                e = k;
                break;
            }
        }
        /* `b.kg - a.kg`, `a.n - b.n`, `a.city.localeCompare(b.city)` */
        char x[32], y[32], f[32];
        bool ok = false;
        if (e - p == 7 && kId(p) && kIs(p + 1, ".") && kId(p + 2) && kIs(p + 3, "-") && kId(p + 4) && kIs(p + 5, ".") &&
            kId(p + 6)) {
            kText(p, x, sizeof(x));
            kText(p + 4, y, sizeof(y));
            kText(p + 2, f, sizeof(f));
            char f2[32];
            kText(p + 6, f2, sizeof(f2));
            const char *ft = tsFieldT(et, f);
            if (ft && !strcmp(f, f2) && (tsIsReal(ft) || tsIsInt(ft))) {
                if (tsIsReal(ft)) bputf(o, n ? ".then_with(|| %s.%s.partial_cmp(&%s.%s).unwrap())" : "%s.%s.partial_cmp(&%s.%s).unwrap()", x, f, y, f);
                else bputf(o, n ? ".then_with(|| %s.%s.cmp(&%s.%s))" : "%s.%s.cmp(&%s.%s)", x, f, y, f);
                ok = true;
            }
        } else if (e - p == 10 && kId(p) && kIs(p + 1, ".") && kId(p + 2) && kIs(p + 3, ".") && kIs(p + 4, "localeCompare") &&
                   kIs(p + 5, "(") && kId(p + 6) && kIs(p + 7, ".") && kId(p + 8) && kIs(p + 9, ")")) {
            kText(p, x, sizeof(x));
            kText(p + 6, y, sizeof(y));
            kText(p + 2, f, sizeof(f));
            bputf(o, n ? ".then_with(|| %s.%s.cmp(&%s.%s))" : "%s.%s.cmp(&%s.%s)", x, f, y, f);
            ok = true;
        } else if (e - p == 3 && kId(p) && kIs(p + 1, "-") && kId(p + 2)) {
            kText(p, x, sizeof(x));
            kText(p + 2, y, sizeof(y));
            bputf(o, n ? ".then_with(|| %s.partial_cmp(%s).unwrap())" : "%s.partial_cmp(%s).unwrap()", x, y);
            ok = true;
        }
        if (!ok) return false;
        n++;
        p = e + 1;
    }
    bput(o, ");");
    return o->ok;
}

/* `console.log(...)` from its `(` at p to its `)` at e */
static bool tsLog(int p, int e, bool err, SBuf *o) {
    char f[1000], a[1400];
    SBuf fb, ab;
    binit(&fb, f, sizeof(f));
    binit(&ab, a, sizeof(a));
    int as[12], ae[12];
    int na = p + 1 < e ? tsArgs(p + 1, e, as, ae, 12) : 0;
    for (int k = 0; k < na; k++) {
        if (k) bput(&fb, " ");
        if (ae[k] == as[k] + 1 && g_tk[as[k]].k == 't') {
            if (!tsTemplate(as[k], &fb, &ab)) return false;
        } else {
            /* `"a" + b` */
            int pl = kTop(as[k], ae[k], "+");
            char t0[48];
            char tb[400];
            SBuf tB;
            binit(&tB, tb, sizeof(tb));
            if (pl > 0 && tsX(as[k], ae[k], &tB, t0, sizeof(t0)) && tsIsStr(t0) && !strncmp(tb, "format!(\"", 9)) {
                /* its format's pieces, in this one */
                const char *q = tb + 9, *qe = strchr(q, '"');
                while (qe && qe[-1] == '\\') qe = strchr(qe + 1, '"');
                if (!qe) return false;
                bputn(&fb, q, (size_t)(qe - q));
                bput(&ab, qe + 1);
                ab.u--;
                ab.s[ab.u] = '\0';
            } else if (!tsFmtArg(as[k], ae[k], &fb, &ab))
                return false;
        }
    }
    if (!fb.ok || !ab.ok) return false;
    bputf(o, "%s!(\"%s\"%s);", err ? "eprintln" : "println", f, a);
    return o->ok;
}

static bool tsStmt(int i, int j, SBuf *o) {
    while (j > i && kIs(j - 1, ";")) j--;
    if (i >= j) return true;
    if (kIs(i, "export")) i++;
    if (kIs(i, "}")) {
        bput(o, "}");
        if (i + 1 < j) {
            bput(o, " ");
            return tsStmt(i + 1, j, o);
        }
        return o->ok;
    }
    if ((kIs(i, "const") || kIs(i, "let") || kIs(i, "var")) && kId(i + 1)) {
        /* `let refused = 0, skipped = 0;`: a `let` each (round 1400) */
        bool many = kTop(i + 1, j, ",") > 0;
        for (int p = i; many && p < j;) {
            int e = kTop(p + 1, j, ",");
            if (!kId(p + 1) || !kIs(p + 2, "=") || e == p + 3) many = false;
            p = e < 0 ? j : e;
        }
        if (!many) return tsDecl(i, j, o);
        for (int p = i; p < j;) {
            int e = kTop(p + 1, j, ",");
            if (e < 0) e = j;
            if (p > i) bput(o, " ");
            if (!tsDecl(p, e, o)) return false;
            p = e;
        }
        return o->ok;
    }
    if ((kIs(i, "const") || kIs(i, "let")) && kIs(i + 1, "[") && kCloseOf(i + 1) > 0 && kIs(kCloseOf(i + 1) + 1, "=")) {
        /* `const [who, action, book] = parts;`: a `let` each (round 1400) */
        int rb = kCloseOf(i + 1);
        char xb[800], xt[48], et[48];
        SBuf xB;
        binit(&xB, xb, sizeof(xb));
        if (rb + 2 >= j || !tsX(rb + 2, j, &xB, xt, sizeof(xt)) || !xB.ok) return false;
        char parts[4][48];
        int np = tsTupleParts(xt, parts);
        if (np) {
            /* `const [readings, bad] = readAll(raw);` of a tuple: `let (readings, bad) = readAll(raw);` (a model
               tester's TypeScript series, walked ahead of round 1440) */
            bput(o, "let (");
            int x = 0;
            for (int p = i + 2; p < rb; p += 2, x++) {
                if (x >= np || !kId(p) || !(kIs(p + 1, ",") || p + 1 == rb)) return false;
                char dn[32];
                kText(p, dn, sizeof(dn));
                bputf(o, "%s%s", x ? ", " : "", dn);
                tsSetVar(dn, parts[x]);
            }
            if (x != np) return false;
            bputf(o, ") = %s;", xb);
            return o->ok;
        }
        if (!g_tss.atom || !tsIsVec(xt)) return false;
        tsInner(xt, et, sizeof(et));
        if (!strcmp(et, "&str")) snprintf(et, sizeof(et), "String");
        int n = 0;
        for (int p = i + 2; p < rb; p += 2, n++) {
            if (!kId(p) || !(kIs(p + 1, ",") || p + 1 == rb)) return false;
            char dn[32];
            kText(p, dn, sizeof(dn));
            bputf(o, "%slet mut %s = %s[%d].clone();", n ? " " : "", dn, xb, n);
            tsSetVar(dn, et);
        }
        return n > 0 && o->ok;
    }
    if (kIs(i, "return")) {
        if (i + 1 == j && g_tsEach) {
            bput(o, "continue;");
            return o->ok;
        }
        if (i + 1 == j) {
            bput(o, g_tss.opt ? "return None;" : "return;");
            return o->ok;
        }
        if (g_tss.opt && j == i + 2 && (kIs(i + 1, "null") || kIs(i + 1, "undefined"))) {
            bput(o, "return None;");
            return o->ok;
        }
        /* `return this.held.delete(book);`: whether it was there, then it is out (round 1400) */
        for (int p = i + 2; !g_tss.opt && p + 2 < j; p++) {
            if (!kIs(p, ".") || !kIs(p + 1, "delete") || !kIs(p + 2, "(") || kCloseOf(p + 2) != j - 1) continue;
            char x[800], lt[48], kb[400], t1[48];
            SBuf xb, kB;
            binit(&xb, x, sizeof(x));
            binit(&kB, kb, sizeof(kb));
            if (!tsX(i + 1, p, &xb, lt, sizeof(lt)) || !xb.ok) return false;
            bool set = !strcmp(lt, "HashSet<String>");
            if ((!set && !tsIsMapT(lt)) || !tsX(p + 3, j - 1, &kB, t1, sizeof(t1)) || !kB.ok) return false;
            bputf(o, "let had = %s.%s(&%s); %s.remove(&%s); return had;", x, set ? "contains" : "contains_key", kb, x, kb);
            return o->ok;
        }
        char parts[4][48];
        int np = tsTupleParts(g_tss.ret, parts);
        if (np && !g_tss.opt && kIs(i + 1, "[") && kCloseOf(i + 1) == j - 1) {
            /* `return [out, bad];` of a tuple: `return (out, bad);` (a model tester's TypeScript series, walked ahead of
               round 1440) */
            bput(o, "return (");
            int x = 0;
            for (int p = i + 2; p < j - 1; x++) {
                int e = kTop(p, j - 1, ",");
                if (e < 0) e = j - 1;
                char t1[48];
                if (x >= np || e == p) return false;
                if (x) bput(o, ", ");
                if (!tsXAs(p, e, parts[x], o, t1, sizeof(t1))) return false;
                p = e + 1;
            }
            if (x != np) return false;
            bput(o, ");");
            return o->ok;
        }
        char t0[48];
        if (g_tss.opt) {
            /* `return Number.isNaN(n) ? null : { sku: parts[0], n };` is `if !nOk { return None; } return Some(...);`
               (a model tester's JavaScript series, walked ahead of round 1448) */
            int q = kTop(i + 1, j, "?"), c2 = q > i + 1 ? kTop(q + 1, j, ":") : -1;
            bool nf = q > i + 1 && c2 == q + 2 && kIs(q + 1, "null"), nl = q > i + 1 && c2 > q + 1 && c2 == j - 2 && kIs(j - 1, "null");
            if (nf || nl) {
                bput(o, nl ? "if !(" : "if ");
                if (!tsX(i + 1, q, o, t0, sizeof(t0))) return false;
                bput(o, nl ? ") { return None; } return Some(" : " { return None; } return Some(");
                if (!tsXAs(nf ? c2 + 1 : q + 1, nf ? j : c2, g_tss.ret, o, t0, sizeof(t0))) return false;
                bput(o, ");");
                return o->ok;
            }
        }
        bput(o, g_tss.opt ? "return Some(" : "return ");
        if (!tsXAs(i + 1, j, g_tss.ret, o, t0, sizeof(t0))) return false;
        bput(o, g_tss.opt ? ");" : ";");
        return o->ok;
    }
    if (kIs(i, "if") && kIs(i + 1, "(")) {
        int e = kCloseOf(i + 1);
        if (e < 0 || e >= j) return false;
        char t0[48];
        bput(o, "if ");
        if (e == i + 3 && tsOkOf(i + 2)) bput(o, tsOkOf(i + 2));
        else if (!tsX(i + 2, e, o, t0, sizeof(t0))) return false;
        bput(o, " ");
        /* `if (c) x; else y;` */
        int el = -1;
        if (!kIs(e + 1, "{")) {
            el = kTop(e + 1, j, "else");
        } else {
            int be = kCloseOf(e + 1);
            if (be > 0 && kIs(be + 1, "else")) el = be + 1;
        }
        int be = el > 0 ? el : j;
        if (el > 0 && kIs(el - 1, ";")) be = el - 1;
        if (!tsBody(e + 1, be, o)) return false;
        if (el > 0) {
            bput(o, " else ");
            if (kIs(el + 1, "if")) return tsStmt(el + 1, j, o);
            return tsBody(el + 1, j, o);
        }
        return o->ok;
    }
    if (kIs(i, "else")) {
        bput(o, "else ");
        if (kIs(i + 1, "if")) return tsStmt(i + 1, j, o);
        return tsBody(i + 1, j, o);
    }
    if (kIs(i, "switch") && kIs(i + 1, "(")) return tsSwitch(i, j, o);
    if (kIs(i, "for") && kIs(i + 1, "(")) {
        int e = kCloseOf(i + 1);
        if (e < 0 || e >= j) return false;
        int p = i + 2;
        if ((kIs(p, "const") || kIs(p, "let")) && kIs(p + 1, "[") && kId(p + 2) && kIs(p + 3, ",") && kId(p + 4) &&
            kIs(p + 5, "]") && kIs(p + 6, "of") && kId(p + 7)) {
            /* `for (const [k, v] of m)`, `of m.entries()` */
            char k1[32], v1[32], mn[32];
            kText(p + 2, k1, sizeof(k1));
            kText(p + 4, v1, sizeof(v1));
            kText(p + 7, mn, sizeof(mn));
            const char *mt = tsVarT(mn);
            if (!mt || !tsIsMapT(mt)) return false;
            if (!(e == p + 8 || (e == p + 12 && kIs(p + 8, ".") && kIs(p + 9, "entries") && kIs(p + 10, "(") && kIs(p + 11, ")"))))
                return false;
            char vt[48];
            tsInner(mt, vt, sizeof(vt));
            tsSetVar(k1, "String");
            tsSetVar(v1, vt);
            bputf(o, "for (%s, %s) in &%s ", k1, v1, mn);
            return tsBody(e + 1, j, o);
        }
        if ((kIs(p, "const") || kIs(p, "let")) && kId(p + 1) && kIs(p + 2, "of")) {
            char x[32];
            kText(p + 1, x, sizeof(x));
            /* `of m.keys()`, `of m.values()` */
            if (e == p + 8 && kId(p + 3) && kIs(p + 4, ".") && (kIs(p + 5, "keys") || kIs(p + 5, "values")) &&
                kIs(p + 6, "(") && kIs(p + 7, ")")) {
                char mn[32];
                kText(p + 3, mn, sizeof(mn));
                const char *mt = tsVarT(mn);
                if (!mt || !tsIsMapT(mt)) return false;
                char vt[48];
                tsInner(mt, vt, sizeof(vt));
                bool keys = kIs(p + 5, "keys");
                tsSetVar(x, keys ? "String" : vt);
                bputf(o, "for %s in %s.%s() ", x, mn, keys ? "keys" : "values");
                return tsBody(e + 1, j, o);
            }
            char lb[800], lt[48], et[48];
            SBuf lB;
            binit(&lB, lb, sizeof(lb));
            if (!tsX(p + 3, e, &lB, lt, sizeof(lt)) || !lB.ok || !tsIsVec(lt)) return false;
            tsInner(lt, et, sizeof(et));
            tsSetVar(x, et);
            bputf(o, g_tss.atom ? "for %s in &%s " : "for %s in &(%s) ", x, lb);
            return tsBody(e + 1, j, o);
        }
        if (kIs(p, "let") && kId(p + 1) && kIs(p + 2, "=")) {
            /* `for (let i = 0; i < n; i++)` */
            int s1 = kTop(p, e, ";");
            int s2 = s1 > 0 ? kTop(s1 + 1, e, ";") : -1;
            char iv[32];
            kText(p + 1, iv, sizeof(iv));
            if (s2 < 0 || !kIs(s1 + 1, iv) || !kIs(s1 + 2, "<") || !kIs(s2 + 1, iv) || !kIs(s2 + 2, "++") || s2 + 3 != e)
                return false;
            char t0[48];
            tsSetVar(iv, "i64");
            bputf(o, "for %s in ", iv);
            if (!tsX(p + 3, s1, o, t0, sizeof(t0))) return false;
            bput(o, "..");
            if (!tsX(s1 + 3, s2, o, t0, sizeof(t0))) return false;
            bput(o, " ");
            return tsBody(e + 1, j, o);
        }
        return false;
    }
    if (kIs(i, "while") && kIs(i + 1, "(")) {
        int e = kCloseOf(i + 1);
        if (e < 0 || e >= j) return false;
        char t0[48];
        bput(o, "while ");
        if (!tsX(i + 2, e, o, t0, sizeof(t0))) return false;
        bput(o, " ");
        return tsBody(e + 1, j, o);
    }
    if ((kIs(i, "break") || kIs(i, "continue")) && j == i + 1) {
        bputf(o, "%s;", kIs(i, "break") ? "break" : "continue");
        return o->ok;
    }
    /* `this.ops++`: a field's */
    if (j > i + 2 && (kIs(j - 1, "++") || kIs(j - 1, "--")) && kId(i)) {
        char t0[48];
        if (!tsX(i, j - 1, o, t0, sizeof(t0))) return false;
        bputf(o, " %c= 1;", *g_tk[j - 1].a);
        return o->ok;
    }
    /* `n++`, `++n` */
    if (j == i + 2 && (kIs(i + 1, "++") || kIs(i + 1, "--")) && kId(i)) {
        bputf(o, "%.*s %c= 1;", (int)(g_tk[i].b - g_tk[i].a), g_tk[i].a, *g_tk[i + 1].a);
        return o->ok;
    }
    if (j == i + 2 && (kIs(i, "++") || kIs(i, "--")) && kId(i + 1)) {
        bputf(o, "%.*s %c= 1;", (int)(g_tk[i + 1].b - g_tk[i + 1].a), g_tk[i + 1].a, *g_tk[i].a);
        return o->ok;
    }
    if (kIs(i, "console") && kIs(i + 1, ".") && (kIs(i + 2, "log") || kIs(i + 2, "error")) && kIs(i + 3, "(") &&
        kCloseOf(i + 3) == j - 1)
        return tsLog(i + 3, j - 1, kIs(i + 2, "error"), o);
    /* `x = e`, `x += e` */
    static const char *const asg[] = { "=", "+=", "-=", "*=", "/=", NULL };
    for (int a = 0; asg[a]; a++) {
        int k = kTop(i, j, asg[a]);
        if (k <= i) continue;
        if (!a && kId(i) && kIs(i + 1, "[") && kCloseOf(i + 1) == k - 1) {
            /* `accounts[name] = new Account(name);` of a map: `accounts.insert(name, ...)` */
            char mn[32], t0[48], in[48];
            kText(i, mn, sizeof(mn));
            const char *mt = tsVarT(mn);
            if (mt && tsIsMapT(mt)) {
                tsInner(mt, in, sizeof(in));
                int v0 = k + 1;
                if (kIs(v0, "(") && kIs(v0 + 1, mn) && kIs(v0 + 2, "[")) {
                    /* `m[k] = (m[k] || 0) + n`: `*m.entry(k).or_insert(0) += n` (round 1398) */
                    int ie = kCloseOf(v0 + 2), pe = kCloseOf(v0);
                    if (ie > 0 && pe == ie + 3 && (kIs(ie + 1, "||") || kIs(ie + 1, "??")) && g_tk[ie + 2].k == 'n' &&
                        kIs(pe + 1, "+") && pe + 2 < j) {
                        bputf(o, "*%s.entry(", mn);
                        if (!tsX(i + 2, k - 1, o, t0, sizeof(t0))) return false;
                        bput(o, tsIsStr(t0) && strcmp(t0, "String") ? ".to_string()).or_insert(" : ").or_insert(");
                        if (!tsXAs(ie + 2, ie + 3, in, o, t0, sizeof(t0))) return false;
                        bput(o, ") += ");
                        if (!tsXAs(pe + 2, j, in, o, t0, sizeof(t0))) return false;
                        bput(o, ";");
                        return o->ok;
                    }
                }
                bputf(o, "%s.insert(", mn);
                if (!tsX(i + 2, k - 1, o, t0, sizeof(t0))) return false;
                bput(o, ", ");
                if (!tsXAs(k + 1, j, in, o, t0, sizeof(t0))) return false;
                bput(o, ");");
                return o->ok;
            }
        }
        char lb[400], lt[48], t0[48];
        SBuf lB;
        binit(&lB, lb, sizeof(lb));
        if (!tsX(i, k, &lB, lt, sizeof(lt)) || !lB.ok) return false;
        bputf(o, "%s %s ", lb, asg[a]);
        if (!tsXAs(k + 1, j, lt, o, t0, sizeof(t0))) return false;
        if (k == i + 1 && kId(i) && a <= 2 && tsIsInt(lt) && tsIsReal(t0) && g_tsNRedo < 8) {
            /* `widestRange = hi - lo;` of `let widestRange = -1;`: a `Real` from the start, in a second pass (a model
               tester's TypeScript series, walked ahead of round 1440) */
            char vn[32];
            kText(i, vn, sizeof(vn));
            bool seen = false;
            for (int x = 0; x < g_tsNRedo; x++) seen |= !strcmp(g_tsRedo[x], vn);
            if (!seen) snprintf(g_tsRedo[g_tsNRedo++], sizeof(g_tsRedo[0]), "%s", vn);
        }
        bput(o, ";");
        return o->ok;
    }
    /* `xs.push(x)`, `m.set(k, v)`, `m.get(k)!.push(x)`, `xs.sort(...)`, `xs.forEach(...)` */
    if (kId(i) && kIs(i + 1, ".") && kId(i + 2) && kIs(i + 3, "(") && kCloseOf(i + 3) == j - 1) {
        char nm[32], m[32];
        kText(i, nm, sizeof(nm));
        kText(i + 2, m, sizeof(m));
        const char *vt = tsVarT(nm);
        int as[4], ae[4];
        int na = i + 4 < j - 1 ? tsArgs(i + 4, j - 1, as, ae, 4) : 0;
        char in[48], t0[48];
        if (vt) tsInner(vt, in, sizeof(in));
        if (vt && tsIsVec(vt) && !strcmp(m, "push") && na == 1) {
            bputf(o, "%s.push(", nm);
            if (!tsXAs(as[0], ae[0], in, o, t0, sizeof(t0))) return false;
            bput(o, ");");
            return o->ok;
        }
        if (vt && tsIsVec(vt) && !strcmp(m, "sort")) return tsSort(i, i + 4, j - 1, o);
        if (vt && tsIsVec(vt) && !strcmp(m, "forEach") && na == 1) {
            char an[3][32];
            int nn, ea, eb;
            bool pair;
            if (!tsArrow(as[0], ae[0], an, &nn, &pair, &ea, &eb) || nn != 1) return false;
            tsSetVar(an[0], in);
            bputf(o, "for %s in &%s { ", an[0], nm);
            if (!tsStmt(ea, eb, o)) return false;
            bput(o, " }");
            return o->ok;
        }
        if (vt && tsIsMapT(vt) && !strcmp(m, "set") && na == 2) {
            /* `m.set(k, (m.get(k) ?? 0) + n)` */
            int v0 = as[1];
            if (kIs(v0, "(") && kIs(v0 + 1, nm) && kIs(v0 + 2, ".") && kIs(v0 + 3, "get") && kIs(v0 + 4, "(")) {
                int ge = kCloseOf(v0 + 4), pe = kCloseOf(v0);
                if (ge > 0 && pe == ge + 3 && (kIs(ge + 1, "??") || kIs(ge + 1, "||")) && g_tk[ge + 2].k == 'n' &&
                    kIs(pe + 1, "+") && pe + 2 < ae[1]) {
                    bputf(o, "*%s.entry(", nm);
                    if (!tsX(as[0], ae[0], o, t0, sizeof(t0))) return false;
                    bput(o, tsIsStr(t0) && strcmp(t0, "String") ? ".to_string()).or_insert(" : ").or_insert(");
                    if (!tsXAs(ge + 2, ge + 3, in, o, t0, sizeof(t0))) return false;
                    bput(o, ") += ");
                    if (!tsXAs(pe + 2, ae[1], in, o, t0, sizeof(t0))) return false;
                    bput(o, ";");
                    return o->ok;
                }
            }
            bputf(o, "%s.insert(", nm);
            if (!tsX(as[0], ae[0], o, t0, sizeof(t0))) return false;
            bput(o, ", ");
            if (!tsXAs(as[1], ae[1], in, o, t0, sizeof(t0))) return false;
            bput(o, ");");
            return o->ok;
        }
    }
    if (kId(i) && kIs(i + 1, ".") && kIs(i + 2, "get") && kIs(i + 3, "(")) {
        /* `m.get(k)!.push(x)` */
        int ge = kCloseOf(i + 3);
        char nm[32];
        kText(i, nm, sizeof(nm));
        const char *vt = tsVarT(nm);
        int gq = ge > 0 && kIs(ge + 1, "!") ? ge + 1 : ge;
        if (vt && tsIsMapT(vt) && ge > 0 && kIs(gq + 1, ".") && (kIs(gq + 2, "push") || kIs(gq + 2, "add")) &&
            kIs(gq + 3, "(") && kCloseOf(gq + 3) == j - 1) {
            /* JavaScript's `m.get(k).add(x)` of a map of sets is `insert` (round 1398) */
            char in[48], li[48], t0[48];
            tsInner(vt, in, sizeof(in));
            bool set = !strcmp(in, "HashSet<String>");
            if (set != kIs(gq + 2, "add")) return false;
            if (set) snprintf(li, sizeof(li), "String");
            else tsInner(in, li, sizeof(li));
            bputf(o, "%s.get_mut(&", nm);
            if (!tsX(i + 4, ge, o, t0, sizeof(t0))) return false;
            bputf(o, ").unwrap().%s(", set ? "insert" : "push");
            if (!tsXAs(gq + 4, j - 1, li, o, t0, sizeof(t0))) return false;
            bput(o, ");");
            return o->ok;
        }
    }
    /* a call, `main()` */
    if (kId(i) && kIs(i + 1, "(") && kCloseOf(i + 1) == j - 1) {
        char t0[48];
        char nm[32];
        kText(i, nm, sizeof(nm));
        if (tsFn(nm) < 0) return false;
        if (!tsX(i, j, o, t0, sizeof(t0))) return false;
        bput(o, ";");
        return o->ok;
    }
    /* `m[k].push(x)` of a map of lists: `m.get_mut(&k).unwrap().push(x)` (round 1398) */
    if (kId(i) && kIs(i + 1, "[")) {
        int kc = kCloseOf(i + 1);
        char nm[32], in[48], li[48], t0[48];
        kText(i, nm, sizeof(nm));
        const char *vt = tsVarT(nm);
        if (vt && tsIsMapT(vt) && kc > 0 && kIs(kc + 1, ".") && kIs(kc + 2, "push") && kIs(kc + 3, "(") &&
            kCloseOf(kc + 3) == j - 1) {
            tsInner(vt, in, sizeof(in));
            if (!tsIsVec(in)) return false;
            tsInner(in, li, sizeof(li));
            bputf(o, "%s.get_mut(&", nm);
            if (!tsX(i + 2, kc, o, t0, sizeof(t0))) return false;
            bput(o, ").unwrap().push(");
            if (!tsXAs(kc + 4, j - 1, li, o, t0, sizeof(t0))) return false;
            bput(o, ");");
            return o->ok;
        }
    }
    /* `this.tags.push(x)`: a field's list */
    for (int p = i + 3; p + 2 < j; p++)
        if (kIs(p, ".") && kIs(p + 1, "push") && kIs(p + 2, "(") && kCloseOf(p + 2) == j - 1 && kTop(i, p, "=") < 0) {
            char x[800], lt[48], in[48], t0[48];
            SBuf xb;
            binit(&xb, x, sizeof(x));
            if (!tsX(i, p, &xb, lt, sizeof(lt)) || !xb.ok || !tsIsVec(lt)) return false;
            tsInner(lt, in, sizeof(in));
            bputf(o, "%s.push(", x);
            if (!tsXAs(p + 3, j - 1, in, o, t0, sizeof(t0))) return false;
            bput(o, ");");
            return o->ok;
        }
    /* `s.add(x)`, `this.held.add(x)` of a set; `m.delete(k)` of a map or a set (round 1400) */
    for (int p = i + 1; p + 2 < j; p++)
        if (kIs(p, ".") && (kIs(p + 1, "add") || kIs(p + 1, "delete")) && kIs(p + 2, "(") && kCloseOf(p + 2) == j - 1 &&
            kTop(i, p, "=") < 0) {
            char x[800], lt[48], t0[48];
            SBuf xb;
            binit(&xb, x, sizeof(x));
            if (!tsX(i, p, &xb, lt, sizeof(lt)) || !xb.ok) return false;
            bool set = !strcmp(lt, "HashSet<String>");
            if (kIs(p + 1, "add")) {
                if (!set) return false;
                bputf(o, "%s.insert(", x);
                if (!tsXAs(p + 3, j - 1, "String", o, t0, sizeof(t0))) return false;
            } else {
                if (!set && !tsIsMapT(lt)) return false;
                bputf(o, "%s.remove(&", x);
                if (!tsX(p + 3, j - 1, o, t0, sizeof(t0))) return false;
            }
            bput(o, ");");
            return o->ok;
        }
    /* a method's call, `acct.apply(kind, amount);` */
    if (g_tss.ncls && kId(i) && kIs(j - 1, ")")) {
        char x[1500], t0[48];
        SBuf xb;
        binit(&xb, x, sizeof(x));
        if (tsX(i, j, &xb, t0, sizeof(t0)) && xb.ok && strstr(x, "__")) {
            bputf(o, "%s;", x);
            return o->ok;
        }
    }
    return false;
}

/* `switch (kind) { case "a": ...; break; case "b": case "c": ...; break; default: ... }`: an `if` chain */
static bool tsSwitch(int i, int j, SBuf *o) {
    int e = kCloseOf(i + 1);
    if (e < 0 || !kIs(e + 1, "{") || kCloseOf(e + 1) != j - 1) return false;
    char sx[400], st[48], cond[1200];
    SBuf sB, cB;
    binit(&sB, sx, sizeof(sx));
    if (!tsX(i + 2, e, &sB, st, sizeof(st)) || !sB.ok) return false;
    bool satom = g_tss.atom;
    binit(&cB, cond, sizeof(cond));
    int p = e + 2, end = j - 1, nc = 0, arms = 0;
    bool dflt = false;
    while (p < end) {
        if (kIs(p, "case")) {
            int co = kTop(p + 1, end, ":");
            if (co < 0 || dflt) return false;
            char t0[48];
            bputf(&cB, satom ? "%s%s == " : "%s(%s) == ", nc ? " || " : "", sx);
            if (!tsXAs(p + 1, co, st, &cB, t0, sizeof(t0))) return false;
            nc++;
            p = co + 1;
            continue;
        }
        if (kIs(p, "default") && kIs(p + 1, ":")) {
            if (nc) return false;
            dflt = true;
            p += 2;
        } else if (!nc)
            return false;
        /* the arm's statements, to the next `case` */
        int q = p, d = 0;
        for (; q < end; q++) {
            if (kOpenT(q)) d++;
            else if (kCloseT(q)) d--;
            else if (d == 0 && (kIs(q, "case") || (kIs(q, "default") && kIs(q + 1, ":")))) break;
        }
        int be = q;
        while (be > p && kIs(be - 1, ";")) be--;
        bool brk = be > p && kIs(be - 1, "break");
        if (brk) be--;
        for (int k = p; k < be; k++)
            if (kIs(k, "break")) return false;
        if (!brk && q < end) {
            /* a fall into the next arm is not read, but a `return` or `continue` ends it */
            int s = p;
            for (int k = p, dd = 0; k < be; k++) {
                if (kOpenT(k)) dd++;
                else if (kCloseT(k)) dd--;
                else if (dd == 0 && kIs(k, ";") && k + 1 < be) s = k + 1;
            }
            if (!(kIs(s, "return") || kIs(s, "continue") || kIs(s, "throw"))) return false;
        }
        if (arms) bput(o, " else ");
        if (dflt) bput(o, "{ ");
        else bputf(o, "if %s { ", cond);
        if (be > p && !tsStmts(p, be, o)) return false;
        bput(o, " }");
        arms++;
        binit(&cB, cond, sizeof(cond));
        nc = 0;
        p = q;
        if (dflt && p < end) return false;
    }
    if (nc || !arms) return false;
    return o->ok;
}

static bool tsStmts(int i, int j, SBuf *o) {
    int p = i, n = 0;
    while (p < j) {
        int e = kTop(p, j, ";");
        if (e < 0) e = j;
        /* `if (c) { ... }` with no `;` after its block */
        int d = 0;
        for (int k = p; k < e; k++) {
            if (kOpenT(k)) d++;
            else if (kCloseT(k)) {
                d--;
                if (d == 0 && kIs(k, "}") && k + 1 < e && !kIs(k + 1, "else") && !kIs(k + 1, ")")) {
                    e = k + 1;
                    break;
                }
            }
        }
        if (e > p) {
            if (n) bput(o, " ");
            if (!tsStmt(p, e, o)) return false;
            n++;
        }
        p = e < j && kIs(e, ";") ? e + 1 : e;
    }
    return o->ok;
}

/* a function's head from i (`function`) to j (its `{`): `fn f(a: &str) -> Option<T> {`, and what it gives */
static bool tsFnHead(int i, int j, SBuf *o, bool record, const char *cls) {
    if (!kId(i + 1) || !kIs(i + 2, "(")) return false;
    int pe = kCloseOf(i + 2);
    if (pe < 0 || pe >= j) return false;
    char nm[32];
    kText(i + 1, nm, sizeof(nm));
    char rt[48] = "";
    bool opt = false;
    if (kIs(pe + 1, ":")) {
        int te = j;
        int bar = kTop(pe + 2, te, "|");
        if (bar > 0) {
            if (!(kIs(bar + 1, "null") || kIs(bar + 1, "undefined")) || bar + 2 != te) return false;
            opt = true;
            te = bar;
        }
        if (!(te == pe + 3 && kIs(pe + 2, "void")) && !tsType(pe + 2, te, false, rt, sizeof(rt))) return false;
        if (rt[0] == '(') tsTupleWhole(nm, rt, sizeof(rt));
    } else if (pe + 1 != j)
        return false;
    if (record) {
        int f = tsFn(nm);
        if (f < 0 && g_tss.nfn < 24) f = g_tss.nfn++;
        if (f < 0) return false;
        snprintf(g_tss.fnN[f], sizeof(g_tss.fnN[0]), "%s", nm);
        snprintf(g_tss.fnR[f], sizeof(g_tss.fnR[0]), "%s", rt);
        g_tss.fnOpt[f] = opt;
        return true;
    }
    int p = i + 3, n = 0;
    if (cls) {
        /* a method: `fn Account__apply(self_: &mut Account, ...` */
        bputf(o, "fn %s__%s(self_: &mut %s", cls, nm, cls);
        n = 1;
    } else
        bputf(o, "fn %s(", nm);
    while (p < pe) {
        int c = kTop(p, pe, ",");
        int e = c < 0 ? pe : c;
        if (!kId(p) || !kIs(p + 1, ":")) return false;
        char pn[32], pt[48], vt[48];
        kText(p, pn, sizeof(pn));
        if (!tsType(p + 2, e, true, pt, sizeof(pt)) || !tsType(p + 2, e, false, vt, sizeof(vt))) return false;
        bputf(o, "%s%s: %s", n ? ", " : "", pn, pt);
        tsSetVar(pn, vt);
        n++;
        p = e + 1;
    }
    bput(o, ")");
    if (rt[0]) bputf(o, opt ? " -> Option<%s>" : " -> %s", rt);
    bput(o, " {");
    snprintf(g_tss.ret, sizeof(g_tss.ret), "%s", rt);
    g_tss.opt = opt;
    return o->ok;
}

/* `const avg = (xs: number[]): number => xs.reduce((a, b) => a + b, 0) / xs.length;`: a function of its own,
   `fn avg(xs: &[f64]) -> f64 { return ...; }` (a model tester's TypeScript series, walked ahead of round 1440) */
static bool tsArrowFn(int k, int j, SBuf *o, bool record) {
    while (j > k && kIs(j - 1, ";")) j--;
    if (!(kIs(k, "const") || kIs(k, "let")) || !kId(k + 1) || !kIs(k + 2, "=") || !kIs(k + 3, "(")) return false;
    int pe = kCloseOf(k + 3);
    if (pe < 0 || pe + 1 >= j) return false;
    int ar = kTop(pe + 1, j, "=>");
    if (ar < 0 || ar + 1 >= j || kIs(ar + 1, "{")) return false;
    char nm[32], rt[48] = "";
    kText(k + 1, nm, sizeof(nm));
    if (kIs(pe + 1, ":")) {
        if (!tsType(pe + 2, ar, false, rt, sizeof(rt))) return false;
    } else if (pe + 1 != ar)
        return false;
    if (record && rt[0]) {
        int f = tsFn(nm);
        if (f < 0 && g_tss.nfn < 24) f = g_tss.nfn++;
        if (f < 0) return false;
        snprintf(g_tss.fnN[f], sizeof(g_tss.fnN[0]), "%s", nm);
        snprintf(g_tss.fnR[f], sizeof(g_tss.fnR[0]), "%s", rt);
        g_tss.fnOpt[f] = false;
        return true;
    }
    char hb[400];
    SBuf h;
    binit(&h, hb, sizeof(hb));
    bputf(&h, "fn %s(", nm);
    int n = 0;
    for (int p = k + 4; p < pe;) {
        int c = kTop(p, pe, ",");
        int e = c < 0 ? pe : c;
        if (!kId(p) || !kIs(p + 1, ":")) return false;
        char pn[32], pt[48], vt[48];
        kText(p, pn, sizeof(pn));
        if (!tsType(p + 2, e, true, pt, sizeof(pt)) || !tsType(p + 2, e, false, vt, sizeof(vt))) return false;
        bputf(&h, "%s%s: %s", n ? ", " : "", pn, pt);
        tsSetVar(pn, vt);
        n++;
        p = e + 1;
    }
    char bb[1500], bt[48] = "";
    SBuf bB;
    binit(&bB, bb, sizeof(bb));
    if (!(rt[0] ? tsXAs(ar + 1, j, rt, &bB, bt, sizeof(bt)) : tsX(ar + 1, j, &bB, bt, sizeof(bt))) || !bB.ok || !h.ok)
        return false;
    if (!rt[0]) {
        if (!bt[0] || bt[0] == '@' || bt[0] == '&') return false;
        snprintf(rt, sizeof(rt), "%s", bt);
    }
    if (record) {
        int f = tsFn(nm);
        if (f < 0 && g_tss.nfn < 24) f = g_tss.nfn++;
        if (f < 0) return false;
        snprintf(g_tss.fnN[f], sizeof(g_tss.fnN[0]), "%s", nm);
        snprintf(g_tss.fnR[f], sizeof(g_tss.fnR[0]), "%s", rt);
        g_tss.fnOpt[f] = false;
        return true;
    }
    bputf(o, "%s) -> %s { return %s; }", hb, rt, bb);
    return o->ok;
}

/* an interface's field line, `kg: number;`, in a struct: `kg: f64,`; ty is the interface's index */
static bool tsField(int i, int j, int ty, SBuf *o, bool record) {
    while (j > i && (kIs(j - 1, ";") || kIs(j - 1, ","))) j--;
    if (!kId(i) || !kIs(i + 1, ":") || j <= i + 2) return false;
    char f[32], t[48];
    kText(i, f, sizeof(f));
    if (j == i + 3 && kIs(i + 2, "number") && tsInList(g_tss.ints, g_tss.nint, f)) snprintf(t, sizeof(t), "i64");
    else if (!tsType(i + 2, j, false, t, sizeof(t))) return false;
    if (record) {
        TsTy *T = &g_tss.ty[ty];
        if (T->nf >= 12) return false;
        snprintf(T->fn[T->nf], sizeof(T->fn[0]), "%s", f);
        snprintf(T->ft[T->nf], sizeof(T->ft[0]), "%s", t);
        T->nf++;
        return true;
    }
    bputf(o, "%s: %s,", f, t);
    return o->ok;
}

/* whether a line is Aether already: `fx {`, `let x: Int = 0;`, `loop x in xs {` */
static bool tsAethLine(const char *a, const char *b) {
    if (startsWith(a, b, "fx {") || startsWord(a, b, "ret") || (startsWord(a, b, "loop") && hasWord(a, b, "in")))
        return true;
    if (startsWord(a, b, "fn") && hasText(a, b, "->")) return true;
    if (startsWord(a, b, "type") && !hasText(a, b, "=")) return true;
    if (startsWord(a, b, "let") && (hasText(a, b, ": Text") || hasText(a, b, ": Int") || hasText(a, b, ": Real") ||
                                    hasText(a, b, ": Bool") || hasText(a, b, ": Map[") || hasText(a, b, "try_parse_")))
        return true;
    return false;
}

/* ---- classes (a model tester's round 1392) ---- */

static void tsLineAt(const char **ls, int l, const char **a, const char **b) {
    const char *s = ls[l], *e = strchr(ls[l], '\n');
    if (!e) e = s + strlen(s);
    codeOf(s, e, a, b);
}

/* a field's start value from i to j in Aether: `0`, `"x"`, `true`, `[]`; "" if it has none Aether can write */
static void tsStartVal(int i, int j, char *o, size_t n) {
    o[0] = '\0';
    if (j == i + 1 && g_tk[i].k == 'n') kText(i, o, n);
    else if (j == i + 2 && kIs(i, "-") && g_tk[i + 1].k == 'n') {
        o[0] = '-';
        kText(i + 1, o + 1, n - 1);
    } else if (j == i + 1 && g_tk[i].k == 's') {
        SBuf b;
        binit(&b, o, n);
        tsStr(i, &b);
        if (!b.ok) o[0] = '\0';
    } else if (j == i + 1 && (kIs(i, "true") || kIs(i, "false")))
        kText(i, o, n);
    else if (j == i + 2 && kIs(i, "[") && kIs(i + 1, "]"))
        snprintf(o, n, "[]");
    else if ((j == i + 2 && kIs(i, "{") && kIs(i + 1, "}")) ||
             (kIs(i, "new") && (kIs(i + 1, "Map") || kIs(i + 1, "Set")) && kIs(j - 1, ")") && kIs(j - 2, "(")))
        snprintf(o, n, "{}");
}

/* a field's type from its start value, i to j, with no annotation; *num for a number */
static bool tsStartType(int i, int j, char *o, size_t n, bool *num) {
    *num = false;
    int k = kIs(i, "-") ? i + 1 : i;
    if (j == k + 1 && g_tk[k].k == 'n') {
        *num = true;
        snprintf(o, n, "%s", memchr(g_tk[k].a, '.', (size_t)(g_tk[k].b - g_tk[k].a)) ? "f64" : "i64");
        return true;
    }
    if (j == i + 1 && g_tk[i].k == 's') {
        snprintf(o, n, "String");
        return true;
    }
    if (j == i + 1 && (kIs(i, "true") || kIs(i, "false"))) {
        snprintf(o, n, "bool");
        return true;
    }
    if (kIs(i, "new") && kIs(i + 2, "<")) {
        int ge = kCloseOf(i + 2);
        if (ge > 0 && ge + 3 == j && kIs(ge + 1, "(") && kIs(ge + 2, ")")) return tsType(i + 1, ge + 1, false, o, n);
    }
    return false;
}

/* a field of class C */
static bool tsClsField(TsCls *C, const char *f, const char *t, int line, const char *fd, bool num) {
    TsTy *T = &g_tss.ty[C->ty];
    for (int x = 0; x < T->nf; x++)
        if (!strcmp(T->fn[x], f)) return false;
    if (T->nf >= 12) return false;
    snprintf(T->fn[T->nf], sizeof(T->fn[0]), "%s", f);
    snprintf(T->ft[T->nf], sizeof(T->ft[0]), "%s", t);
    snprintf(C->fd[T->nf], sizeof(C->fd[0]), "%s", fd ? fd : "");
    C->fl[T->nf] = line;
    C->fnum[T->nf] = num;
    T->nf++;
    return true;
}

/* the constructor's `this.f = x;` statements from i to j */
static bool tsCtorBody(TsCls *C, int i, int j) {
    int p = i;
    while (p < j) {
        if (kIs(p, ";")) {
            p++;
            continue;
        }
        int e = kTop(p, j, ";");
        if (e < 0) e = j;
        if (!(kIs(p, "this") && kIs(p + 1, ".") && kId(p + 2) && kIs(p + 3, "=") && e > p + 4)) return false;
        char f[32];
        kText(p + 2, f, sizeof(f));
        int q = -1;
        if (e == p + 5 && kId(p + 4))
            for (int x = 0; x < C->ncp; x++)
                if (kIs(p + 4, C->cp[x])) q = x;
        if (q >= 0) {
            /* `this.name = name;` */
            snprintf(C->cf[q], sizeof(C->cf[0]), "%s", f);
            if (!tsFieldT(C->name, f) && !tsClsField(C, f, C->cpt[q], 0, "", !strcmp(C->cpt[q], "f64"))) return false;
        } else {
            /* `this.items = [];`: a start value */
            char t[48], fd[64];
            bool num;
            tsStartVal(p + 4, e, fd, sizeof(fd));
            if (!fd[0]) return false;
            if (tsFieldT(C->name, f)) {
                TsTy *T = &g_tss.ty[C->ty];
                for (int x = 0; x < T->nf; x++)
                    if (!strcmp(T->fn[x], f)) snprintf(C->fd[x], sizeof(C->fd[0]), "%s", fd);
            } else if (!tsStartType(p + 4, e, t, sizeof(t), &num) || !tsClsField(C, f, t, 0, fd, num))
                return false;
        }
        p = e + 1;
    }
    return true;
}

/* a member's line at the class's depth, its tokens lexed; false for one the hint cannot read */
static bool tsMember(TsCls *C, int m, bool *ctorOpen) {
    int p = 0, n = g_tkn;
    while (n > 0 && kIs(n - 1, ";")) n--;
    if (!n) return true;
    while (kIs(p, "public") || kIs(p, "private") || kIs(p, "protected") || kIs(p, "readonly")) p++;
    if (kIs(p, "static") || kIs(p, "async") || kIs(p, "abstract") || ((kIs(p, "get") || kIs(p, "set")) && kId(p + 1)))
        return false;
    if (kIs(p, "constructor") && kIs(p + 1, "(")) {
        int pe = kCloseOf(p + 1);
        if (pe < 0 || C->c0 || !kIs(pe + 1, "{")) return false;
        for (int q = p + 2; q < pe;) {
            int e = kTop(q, pe, ",");
            if (e < 0) e = pe;
            bool pm = false;
            while (kIs(q, "public") || kIs(q, "private") || kIs(q, "protected") || kIs(q, "readonly")) {
                q++;
                pm = true;
            }
            if (!kId(q) || !kIs(q + 1, ":") || C->ncp >= 8) return false;
            int eq = kTop(q + 2, e, "=");
            int te = eq > 0 ? eq : e;
            char t[48], fd[64] = "";
            if (!tsType(q + 2, te, false, t, sizeof(t))) return false;
            kText(q, C->cp[C->ncp], sizeof(C->cp[0]));
            snprintf(C->cpt[C->ncp], sizeof(C->cpt[0]), "%s", t);
            C->cf[C->ncp][0] = '\0';
            if (eq > 0) {
                tsStartVal(eq + 1, e, fd, sizeof(fd));
                if (!fd[0]) return false;
            }
            if (pm) {
                snprintf(C->cf[C->ncp], sizeof(C->cf[0]), "%s", C->cp[C->ncp]);
                if (!tsClsField(C, C->cp[C->ncp], t, 0, fd, kIs(q + 2, "number") && te == q + 3)) return false;
            }
            C->ncp++;
            q = e + 1;
        }
        C->c0 = C->c1 = m;
        int cb = kCloseOf(pe + 1);
        if (cb > 0) return cb == n - 1 && tsCtorBody(C, pe + 2, cb);
        if (pe + 2 != n) return false;
        *ctorOpen = true;
        return true;
    }
    if (kId(p) && kIs(p + 1, "(")) {
        /* a method's head, `apply(kind: string, amount: number): boolean {` */
        int pe = kCloseOf(p + 1);
        if (pe < 0 || !kIs(n - 1, "{") || kCloseOf(n - 1) >= 0 || C->nm >= 10) return false;
        int x = C->nm;
        kText(p, C->mn[x], sizeof(C->mn[0]));
        if (!strcmp(C->mn[x], "constructor")) return false;
        C->mr[x][0] = '\0';
        if (kIs(pe + 1, ":")) {
            if (!(n - 1 == pe + 3 && kIs(pe + 2, "void")) && !tsType(pe + 2, n - 1, false, C->mr[x], sizeof(C->mr[0])))
                return false;
        } else if (pe + 1 != n - 1)
            return false;
        C->mnp[x] = 0;
        for (int q = p + 2; q < pe;) {
            int e = kTop(q, pe, ",");
            if (e < 0) e = pe;
            if (!kId(q) || !kIs(q + 1, ":") || C->mnp[x] >= 6) return false;
            if (!tsType(q + 2, e, false, C->mpt[x][C->mnp[x]], sizeof(C->mpt[0][0]))) return false;
            C->mnp[x]++;
            q = e + 1;
        }
        C->ml[x] = m;
        C->nm++;
        return true;
    }
    if (kId(p)) {
        /* a field, `balance = 0;`, `name: string;`, `items: Item[] = [];` */
        char f[32], t[48] = "", fd[64] = "";
        kText(p, f, sizeof(f));
        int q = p + 1;
        if (kIs(q, "?") || kIs(q, "!")) q++;
        int eq = kTop(q, n, "=");
        bool num = false;
        if (kIs(q, ":")) {
            int te = eq > 0 ? eq : n;
            if (!tsType(q + 1, te, false, t, sizeof(t))) return false;
            num = kIs(q + 1, "number") && te == q + 2;
        } else if (eq != q || !tsStartType(eq + 1, n, t, sizeof(t), &num))
            return false;
        if (eq > 0) {
            tsStartVal(eq + 1, n, fd, sizeof(fd));
            if (!fd[0]) return false;
        }
        return tsClsField(C, f, t, m, fd, num);
    }
    return false;
}

/* whether a number field is a Real: a Real is added to it, `this.balance += amount` of an `amount: number` */
static void tsClsNums(TsCls *C, const char **ls) {
    TsTy *T = &g_tss.ty[C->ty];
    for (int x = 0; x < T->nf; x++) {
        if (!C->fnum[x]) continue;
        bool real = C->fd[x][0] && strchr(C->fd[x], '.'), intish = tsInList(g_tss.ints, g_tss.nint, T->fn[x]);
        char pat[48];
        snprintf(pat, sizeof(pat), "this.%s", T->fn[x]);
        size_t pl = strlen(pat);
        for (int l = C->l0; l <= C->l1 && !real; l++) {
            const char *a, *b;
            tsLineAt(ls, l, &a, &b);
            for (const char *c = a; c + pl <= b; c++) {
                if (strncmp(c, pat, pl) || (c > a && wordCh(c[-1])) || (c + pl < b && wordCh(c[pl]))) continue;
                const char *r = c + pl;
                while (r < b && *r == ' ') r++;
                if (startsWith(r, b, "++") || startsWith(r, b, "--")) {
                    intish = true;
                    continue;
                }
                if (!(startsWith(r, b, "+=") || startsWith(r, b, "-=") || startsWith(r, b, "*=") || startsWith(r, b, "/=") ||
                      (startsWith(r, b, "=") && !startsWith(r, b, "=="))))
                    continue;
                if (*r == '/' ) real = true;
                r += *r == '=' ? 1 : 2;
                while (r < b && *r == ' ') r++;
                const char *w = r;
                while (w < b && (wordCh(*w) || *w == '.')) w++;
                char word[40];
                snprintf(word, sizeof(word), "%.*s", (int)(w - r < 39 ? w - r : 39), r);
                if (strchr(word, '.') && isdigit((unsigned char)word[0])) real = true;
                for (const char *q = r; q < b && *q != ';'; q++)
                    if (*q == '/') real = true;
                /* a method's `number` parameter */
                for (int mm = 0; mm < C->nm && !real; mm++) {
                    char pp[48];
                    snprintf(pp, sizeof(pp), "%s: number", word);
                    const char *ha, *hb;
                    tsLineAt(ls, C->ml[mm], &ha, &hb);
                    if (word[0] && isalpha((unsigned char)word[0]) && hasText(ha, hb, pp) &&
                        !tsInList(g_tss.ints, g_tss.nint, word))
                        real = true;
                }
            }
        }
        bool isReal = real || (!intish && !(C->fd[x][0] && !strchr(C->fd[x], '.')));
        snprintf(T->ft[x], sizeof(T->ft[0]), "%s", isReal ? "f64" : "i64");
        if (isReal && C->fd[x][0] && !strchr(C->fd[x], '.')) {
            size_t fl = strlen(C->fd[x]);
            if (fl + 2 < sizeof(C->fd[0])) memcpy(C->fd[x] + fl, ".0", 3);
        }
        for (int q = 0; q < C->ncp; q++)
            if (!strcmp(C->cf[q], T->fn[x])) snprintf(C->cpt[q], sizeof(C->cpt[0]), "%s", T->ft[x]);
    }
}

/* a field's start value as Aether gives it: an empty map or list is none, the field starts empty (FIELD-003, round 1400) */
static const char *tsFd(const char *fd) { return strcmp(fd, "{}") && strcmp(fd, "[]") ? fd : ""; }

/* the classes: `class Account {` to its `}`, read whole or not at all */
static void tsClassScan(const char **ls, int nl) {
    for (int l = 1; l <= nl; l++) {
        const char *a, *b;
        tsLineAt(ls, l, &a, &b);
        if (a >= b) continue;
        g_tkn = 0;
        if (!tsLexAt(a, b)) continue;
        int k = kIs(0, "export") ? 1 : 0;
        if (!(kIs(k, "class") && kId(k + 1) && kIs(k + 2, "{") && k + 3 == g_tkn)) continue;
        if (g_tss.ncls >= 4 || g_tss.nty >= 16) return;
        TsCls *C = &g_tss.cls[g_tss.ncls];
        memset(C, 0, sizeof(*C));
        kText(k + 1, C->name, sizeof(C->name));
        if (tsTyOf(C->name)) continue;
        C->ty = g_tss.nty;
        TsTy *T = &g_tss.ty[g_tss.nty];
        memset(T, 0, sizeof(*T));
        snprintf(T->name, sizeof(T->name), "%s", C->name);
        g_tss.nty++; /* for now: its own fields' types may name it */
        C->l0 = l;
        bool ok = true, ctorOpen = false;
        int d = 1, m = l;
        while (d > 0 && ok) {
            if (++m > nl) {
                ok = false;
                break;
            }
            const char *c, *e;
            tsLineAt(ls, m, &c, &e);
            if (c >= e) continue;
            g_tkn = 0;
            if (!tsLexAt(c, e)) {
                ok = false;
                break;
            }
            int d0 = d;
            for (int q = 0; q < g_tkn; q++) d += kIs(q, "{") ? 1 : kIs(q, "}") ? -1 : 0;
            if (d <= 0) {
                /* the class's `}` */
                ok = d == 0 && g_tkn == 1;
                break;
            }
            if (ctorOpen) {
                /* the constructor's body, to its `}` */
                if (d == 1) {
                    ctorOpen = false;
                    C->c1 = m;
                    if (!(g_tkn == 1 && kIs(0, "}"))) ok = false;
                } else if (!tsCtorBody(C, 0, g_tkn))
                    ok = false;
                continue;
            }
            if (d0 == 1 && !tsMember(C, m, &ctorOpen)) ok = false;
        }
        C->l1 = m;
        g_tss.nty--;
        if (!ok || !T->nf) {
            memset(T, 0, sizeof(*T));
            continue;
        }
        tsClsNums(C, ls);
        g_tss.nty++;
        g_tss.ncls++;
        l = C->l1;
    }
}

/* a method's text with `this` as `self_`, outside its strings */
static PSCAL_THREAD_LOCAL char g_tsThis[12000];
static bool tsThisSub(const char *a, const char *b, const char **na, const char **nb) {
    SBuf t;
    binit(&t, g_tsThis, sizeof(g_tsThis));
    char q = 0;
    for (const char *c = a; c < b; c++) {
        if (q) {
            if (*c == '\\' && c + 1 < b) {
                bputn(&t, c, 2);
                c++;
                continue;
            }
            if (*c == q) q = 0;
            bputn(&t, c, 1);
            continue;
        }
        if (*c == '"' || *c == '\'') {
            q = *c;
            bputn(&t, c, 1);
            continue;
        }
        if (startsWith(c, b, "this") && (c == a || !wordCh(c[-1])) && (c + 4 >= b || !wordCh(c[4]))) {
            bput(&t, "self_");
            c += 3;
            continue;
        }
        bputn(&t, c, 1);
    }
    *na = g_tsThis;
    *nb = g_tsThis + t.u;
    return t.ok;
}

/* the program in Rust's words, line for line; NULL if it cannot be */
/* ---- JavaScript: the types its names hold, found from what the program does with them and written in as
 * TypeScript's, so that the TypeScript reader reads it (a model tester's round 1398). A function's parameters take the
 * types of the arguments its calls pass; a `return { a, b }` makes a record named for the name its result is given,
 * `const sale = parse(line)` a `Sale`; an empty `{}`, `new Map()`, `new Set()` or `[]` takes the types of what is put
 * in it. Types here are in Rust's words, as the TypeScript reader's are; `int` is TypeScript's `number` that holds
 * whole numbers. ---- */

typedef struct {
    char name[32];
    char pn[6][32], pt[6][48]; /* its parameters, and their types once known */
    int np;
    bool typed;                /* its head has types already: left as it is */
    char ret[48];              /* what it gives */
    bool null;                 /* it gives `null` too */
    int head;                  /* its head's line */
    TsTy obj;                  /* the record its `return { ... }` makes */
    bool hasObj;
    int po;                    /* its `(`'s token: 2 after `function f`, 1 for a class's method or constructor */
    bool arrow;                /* `const f = (x) => {` over lines: told as `function f(x) {` */
    int depth, tail;           /* an arrow's: the depth its head opens at, and the line of its `};` */
} JsFn;

/* a class (round 1400): its constructor is the function named for it, its methods `Class.method`, and a field that
   holds a Map or a Set is a box named `Class.field` */
typedef struct {
    char name[32];
    char fn[12][32], ft[12][48]; /* its fields, and their types once known (none for a box's) */
    int nf;
} JsCls;

typedef struct {
    char name[32];
    char kind;              /* `{` an object, M a Map, S a Set, [ an array */
    int line;               /* its declaration's */
    char key[48], val[48];  /* the key, and the value (an array's or a Set's member) */
} JsBox;

static PSCAL_THREAD_LOCAL struct {
    JsFn fn[12];
    int nfn;
    JsBox box[24];
    int nbox;
    char vn[200][32], vt[200][48];
    int nv;
    TsTy ty[4];
    int nty;
    JsCls cls[4];
    int ncls;
    int cur; /* the class whose lines these are, or -1 */
    bool on; /* the program is JavaScript: its hint says so */
} g_js;

static PSCAL_THREAD_LOCAL char *g_jsText;

static const char *jsVar(const char *nm) {
    for (int i = g_js.nv - 1; i >= 0; i--)
        if (!strcmp(g_js.vn[i], nm)) return g_js.vt[i];
    return NULL;
}
static void jsSet(const char *nm, const char *t) {
    if (!t || !t[0] || strchr(t, '?') || strlen(nm) >= 32 || strlen(t) >= 48) return;
    if (g_js.nv >= 200) {
        memmove(g_js.vn, g_js.vn + 50, sizeof(g_js.vn[0]) * 150);
        memmove(g_js.vt, g_js.vt + 50, sizeof(g_js.vt[0]) * 150);
        g_js.nv = 150;
    }
    snprintf(g_js.vn[g_js.nv], sizeof(g_js.vn[0]), "%s", nm);
    snprintf(g_js.vt[g_js.nv], sizeof(g_js.vt[0]), "%s", t);
    g_js.nv++;
}
static JsFn *jsFnOf(const char *nm) {
    for (int i = 0; i < g_js.nfn; i++)
        if (!strcmp(g_js.fn[i].name, nm)) return &g_js.fn[i];
    return NULL;
}
static JsBox *jsBoxOf(const char *nm) {
    for (int i = 0; i < g_js.nbox; i++)
        if (!strcmp(g_js.box[i].name, nm)) return &g_js.box[i];
    return NULL;
}
static TsTy *jsTyOf(const char *nm) {
    for (int i = 0; i < g_js.nty; i++)
        if (!strcmp(g_js.ty[i].name, nm)) return &g_js.ty[i];
    return NULL;
}
static int jsClsIdx(const char *nm) {
    for (int i = 0; i < g_js.ncls; i++)
        if (!strcmp(g_js.cls[i].name, nm)) return i;
    return -1;
}
static JsCls *jsClsOf(const char *nm) {
    int i = jsClsIdx(nm);
    return i < 0 ? NULL : &g_js.cls[i];
}
/* `Vec<T>` with pre `Vec<` is T */
static bool jsInner(const char *t, const char *pre, char *o, size_t n) {
    size_t pl = strlen(pre), tl = strlen(t);
    if (strncmp(t, pre, pl) || tl <= pl + 1 || t[tl - 1] != '>') return false;
    snprintf(o, n, "%.*s", (int)(tl - pl - 1), t + pl);
    return true;
}
/* a box's type, once its key and value are known */
static bool jsBoxT(const JsBox *B, char *o, size_t n) {
    if (!B->val[0] || strchr(B->val, '?')) return false;
    int r;
    if (B->kind == 'S') r = snprintf(o, n, "HashSet<%s>", B->val);
    else if (B->kind == '[') r = snprintf(o, n, "Vec<%s>", B->val);
    else r = snprintf(o, n, "HashMap<%s, %s>", B->key[0] ? B->key : "String", B->val);
    return r > 0 && (size_t)r < n;
}
/* a type in TypeScript's words: `Vec<Sale>` is `Sale[]` */
static bool jsTsWords(const char *t, char *o, size_t n) {
    char in[48], tw[64];
    int r = -1;
    if (!strcmp(t, "String")) r = snprintf(o, n, "string");
    else if (!strcmp(t, "f64")) r = snprintf(o, n, "number");
    else if (!strcmp(t, "i64")) r = snprintf(o, n, "int");
    else if (!strcmp(t, "bool")) r = snprintf(o, n, "boolean");
    else if (jsInner(t, "Vec<", in, sizeof(in))) {
        if (!jsTsWords(in, tw, sizeof(tw))) return false;
        r = snprintf(o, n, "%s[]", tw);
    } else if (jsInner(t, "HashSet<", in, sizeof(in))) {
        if (!jsTsWords(in, tw, sizeof(tw))) return false;
        r = snprintf(o, n, "Set<%s>", tw);
    } else if (jsInner(t, "HashMap<String, ", in, sizeof(in))) {
        if (!jsTsWords(in, tw, sizeof(tw))) return false;
        r = snprintf(o, n, "Map<string, %s>", tw);
    } else if (jsTyOf(t) || jsClsOf(t))
        r = snprintf(o, n, "%s", t);
    return r > 0 && (size_t)r < n;
}

static bool jsT(int i, int j, char *o, size_t n);
static bool jsNum(const char *t) { return !strcmp(t, "f64") || !strcmp(t, "i64"); }

/* the type of `x.m` or `x.m(...)` on a t */
static bool jsMember(const char *t, const char *m, bool call, int ai, int aj, char *o, size_t n) {
    char e[48];
    (void)ai;
    (void)aj;
    if (!strcmp(m, "length") && !call) return snprintf(o, n, "i64") > 0;
    if (!strcmp(t, "String")) {
        static const char *const str[] = { "trim", "trimStart", "trimEnd", "toLowerCase", "toUpperCase", "padStart",
                                           "padEnd", "slice", "substring", "substr", "replace", "replaceAll", "repeat",
                                           "charAt", "concat", "toString", NULL };
        for (int k = 0; str[k]; k++)
            if (!strcmp(m, str[k]) && call) return snprintf(o, n, "String") > 0;
        if (!strcmp(m, "split") && call) return snprintf(o, n, "Vec<String>") > 0;
        if ((!strcmp(m, "indexOf") || !strcmp(m, "lastIndexOf") || !strcmp(m, "localeCompare")) && call)
            return snprintf(o, n, "i64") > 0;
        if ((!strcmp(m, "includes") || !strcmp(m, "startsWith") || !strcmp(m, "endsWith")) && call)
            return snprintf(o, n, "bool") > 0;
        return false;
    }
    if (jsInner(t, "Vec<", e, sizeof(e))) {
        if (!strcmp(m, "join") && call) return snprintf(o, n, "String") > 0;
        if ((!strcmp(m, "filter") || !strcmp(m, "slice") || !strcmp(m, "sort") || !strcmp(m, "reverse") ||
             !strcmp(m, "concat")) && call)
            return snprintf(o, n, "%s", t) > 0;
        if ((!strcmp(m, "includes") || !strcmp(m, "some") || !strcmp(m, "every")) && call) return snprintf(o, n, "bool") > 0;
        if ((!strcmp(m, "indexOf") || !strcmp(m, "findIndex") || !strcmp(m, "push")) && call) return snprintf(o, n, "i64") > 0;
        if ((!strcmp(m, "find") || !strcmp(m, "pop") || !strcmp(m, "shift") || !strcmp(m, "at")) && call)
            return snprintf(o, n, "%s", e) > 0;
        if (!strcmp(m, "map") && call && !strchr(e, '?') && g_js.nv < 199) {
            /* `xs.map((s) => s.trim())`: what the arrow gives (round 1400) */
            int p = ai, pn;
            if (kId(p) && kIs(p + 1, "=>")) pn = p, p += 2;
            else if (kIs(p, "(") && kId(p + 1) && kIs(p + 2, ")") && kIs(p + 3, "=>")) pn = p + 1, p += 4;
            else return false;
            if (p >= aj || kIs(p, "{")) return false;
            char an[32], bt[48];
            kText(pn, an, sizeof(an));
            int nv = g_js.nv;
            jsSet(an, e);
            bool ok = jsT(p, aj, bt, sizeof(bt));
            g_js.nv = nv;
            return ok && !strchr(bt, '?') && snprintf(o, n, "Vec<%s>", bt) > 0;
        }
        return false;
    }
    if (jsInner(t, "HashMap<String, ", e, sizeof(e))) {
        if (!strcmp(m, "get") && call) return snprintf(o, n, "%s", e) > 0;
        if (!strcmp(m, "has") && call) return snprintf(o, n, "bool") > 0;
        if (!strcmp(m, "size") && !call) return snprintf(o, n, "i64") > 0;
        if (!strcmp(m, "keys") && call) return snprintf(o, n, "Vec<String>") > 0;
        if (!strcmp(m, "values") && call) return snprintf(o, n, "Vec<%s>", e) > 0;
        if (!strcmp(m, "delete") && call) return snprintf(o, n, "bool") > 0;
        if (!strcmp(m, "set") && call) return snprintf(o, n, "%s", t) > 0;
        return false;
    }
    if (jsInner(t, "HashSet<", e, sizeof(e))) {
        if ((!strcmp(m, "has") || !strcmp(m, "delete")) && call) return snprintf(o, n, "bool") > 0;
        if (!strcmp(m, "size") && !call) return snprintf(o, n, "i64") > 0;
        if (!strcmp(m, "add") && call) return snprintf(o, n, "%s", t) > 0;
        return false;
    }
    if (!strcmp(t, "f64") || !strcmp(t, "i64")) {
        if ((!strcmp(m, "toFixed") || !strcmp(m, "toString")) && call) return snprintf(o, n, "String") > 0;
        return false;
    }
    TsTy *T = jsTyOf(t);
    if (T && !call)
        for (int f = 0; f < T->nf; f++)
            if (!strcmp(T->fn[f], m)) return snprintf(o, n, "%s", T->ft[f]) > 0;
    JsCls *C = jsClsOf(t);
    if (C) {
        char q[64];
        snprintf(q, sizeof(q), "%s.%s", t, m);
        if (call) {
            JsFn *G = jsFnOf(q);
            return G && G->ret[0] && snprintf(o, n, "%s", G->ret) > 0;
        }
        JsBox *B = jsBoxOf(q);
        if (B) {
            /* a field's Set or Map, its members known or not yet */
            if (jsBoxT(B, o, n)) return true;
            return snprintf(o, n, B->kind == 'S' ? "HashSet<?>" : "HashMap<String, ?>") > 0;
        }
        for (int f = 0; f < C->nf; f++)
            if (!strcmp(C->fn[f], m)) return C->ft[f][0] && snprintf(o, n, "%s", C->ft[f]) > 0;
    }
    return false;
}

/* a primary and what follows it: calls, members, indexes */
static bool jsPost(int i, int j, char *o, size_t n) {
    char t[48] = "";
    int p = i + 1;
    if (g_tk[i].k == 's' || g_tk[i].k == 't') snprintf(t, sizeof(t), "String");
    else if (g_tk[i].k == 'n') snprintf(t, sizeof(t), memchr(g_tk[i].a, '.', (size_t)(g_tk[i].b - g_tk[i].a)) ? "f64" : "i64");
    else if (kIs(i, "true") || kIs(i, "false")) snprintf(t, sizeof(t), "bool");
    else if (kIs(i, "(")) {
        int c = kCloseOf(i);
        if (c < 0 || c >= j || !jsT(i + 1, c, t, sizeof(t))) return false;
        p = c + 1;
    } else if (kIs(i, "[")) {
        int c = kCloseOf(i);
        if (c < 0 || c >= j || c == i + 1) return false;
        if (kIs(i + 1, "...")) {
            /* `[...m.entries()]`, `[...xs]`, `[...set]` */
            char e[48];
            if (!jsT(i + 2, c, t, sizeof(t))) return false;
            if (jsInner(t, "HashSet<", e, sizeof(e))) snprintf(t, sizeof(t), "Vec<%s>", e);
        } else {
            int e = kTop(i + 1, c, ",");
            char et[40];
            if (!jsT(i + 1, e < 0 ? c : e, et, sizeof(et))) return false;
            snprintf(t, sizeof(t), "Vec<%s>", et);
        }
        p = c + 1;
    } else if (kIs(i, "new") && kId(i + 1) && kIs(i + 2, "(")) {
        /* `new Member(who)` of a class (round 1400) */
        char cn[32];
        kText(i + 1, cn, sizeof(cn));
        int c = kCloseOf(i + 2);
        if (c < 0 || c >= j || !jsClsOf(cn)) return false;
        snprintf(t, sizeof(t), "%s", cn);
        p = c + 1;
    } else if (kId(i)) {
        char nm[32];
        kText(i, nm, sizeof(nm));
        if (kIs(i + 1, "(")) {
            int c = kCloseOf(i + 1);
            if (c < 0 || c >= j) return false;
            JsFn *F = jsFnOf(nm);
            if (!strcmp(nm, "Number") || !strcmp(nm, "parseFloat")) snprintf(t, sizeof(t), "f64");
            else if (!strcmp(nm, "parseInt")) snprintf(t, sizeof(t), "i64");
            else if (!strcmp(nm, "String")) snprintf(t, sizeof(t), "String");
            else if (!strcmp(nm, "isNaN") || !strcmp(nm, "Boolean")) snprintf(t, sizeof(t), "bool");
            else if (F && F->ret[0]) snprintf(t, sizeof(t), "%s", F->ret);
            else return false;
            p = c + 1;
        } else if ((!strcmp(nm, "Object") || !strcmp(nm, "Math")) && kIs(i + 1, ".") && kId(i + 2) && kIs(i + 3, "(")) {
            int c = kCloseOf(i + 3);
            if (c < 0 || c >= j) return false;
            char m[16], at[48], v[48];
            kText(i + 2, m, sizeof(m));
            int e = kTop(i + 4, c, ",");
            if (!jsT(i + 4, e < 0 ? c : e, at, sizeof(at))) return false;
            if (!strcmp(nm, "Math")) {
                if (!strcmp(m, "round") || !strcmp(m, "floor") || !strcmp(m, "ceil") || !strcmp(m, "trunc"))
                    snprintf(t, sizeof(t), "i64");
                else snprintf(t, sizeof(t), "%s", at);
                /* `Math.max(0, hours - LIMIT)`: a Real when any argument is (a model tester's JavaScript series, walked
                   ahead of round 1446) */
                for (int q = e; (!strcmp(m, "max") || !strcmp(m, "min")) && q > 0 && q < c;) {
                    int qe = kTop(q + 1, c, ",");
                    if (qe < 0) qe = c;
                    if (jsT(q + 1, qe, at, sizeof(at)) && !strcmp(at, "f64")) snprintf(t, sizeof(t), "f64");
                    q = qe;
                }
            } else if (!jsInner(at, "HashMap<String, ", v, sizeof(v)))
                return false;
            else if (!strcmp(m, "keys")) snprintf(t, sizeof(t), "Vec<String>");
            else if (!strcmp(m, "values")) snprintf(t, sizeof(t), "Vec<%s>", v);
            else if (!strcmp(m, "entries")) snprintf(t, sizeof(t), "Vec<(String, %s)>", v);
            else return false;
            p = c + 1;
        } else {
            const char *vt = jsVar(nm);
            if (!vt) return false;
            snprintf(t, sizeof(t), "%s", vt);
        }
    } else
        return false;
    while (p < j) {
        if (kIs(p, "!")) {
            p++;
            continue;
        }
        if ((kIs(p, ".") || kIs(p, "?.")) && kId(p + 1)) {
            char m[32], nt[48], v[48];
            kText(p + 1, m, sizeof(m));
            bool call = kIs(p + 2, "(");
            int c = call ? kCloseOf(p + 2) : p + 1;
            if (c < 0 || c >= j) return false;
            if (!strcmp(m, "entries") && call && jsInner(t, "HashMap<String, ", v, sizeof(v)))
                snprintf(nt, sizeof(nt), "Vec<(String, %s)>", v);
            else if (!jsMember(t, m, call, p + 3, c, nt, sizeof(nt)))
                return false;
            snprintf(t, sizeof(t), "%s", nt);
            p = c + 1;
            continue;
        }
        if (kIs(p, "[")) {
            int c = kCloseOf(p);
            char e[48];
            if (c < 0 || c >= j) return false;
            if (jsInner(t, "Vec<", e, sizeof(e)) || jsInner(t, "HashMap<String, ", e, sizeof(e))) snprintf(t, sizeof(t), "%s", e);
            else if (strcmp(t, "String")) return false;
            p = c + 1;
            continue;
        }
        return false;
    }
    return snprintf(o, n, "%s", t) > 0;
}

/* the first operator of ops at depth 0 in i..j that has an operand on its left */
static int jsOpAt(int i, int j, const char *const *ops) {
    int d = 0;
    for (int k = i; k < j; k++) {
        if (kOpenT(k)) d++;
        else if (kCloseT(k)) d--;
        else if (d == 0 && k > i && g_tk[k].k == 'p' && !(g_tk[k - 1].k == 'p' && !kCloseT(k - 1)))
            for (int x = 0; ops[x]; x++)
                if (kIs(k, ops[x])) return k;
    }
    return -1;
}

static bool jsT(int i, int j, char *o, size_t n) {
    if (i >= j) return false;
    int q = kTop(i, j, "?");
    if (q > i) {
        int c = kTop(q + 1, j, ":");
        return c > q && (jsT(q + 1, c, o, n) || jsT(c + 1, j, o, n));
    }
    static const char *const orOps[] = { "||", "??", NULL };
    static const char *const andOps[] = { "&&", NULL };
    static const char *const cmpOps[] = { "===", "!==", "==", "!=", "<=", ">=", "<", ">", NULL };
    static const char *const addOps[] = { "+", "-", NULL };
    static const char *const mulOps[] = { "*", "/", "%", NULL };
    int k = jsOpAt(i, j, orOps);
    if (k > 0) {
        char a[48], b[48];
        bool ka = jsT(i, k, a, sizeof(a)), kb = jsT(k + 1, j, b, sizeof(b));
        if (ka && kb && !strcmp(a, "bool") && !strcmp(b, "bool")) return snprintf(o, n, "bool") > 0;
        if (ka) return snprintf(o, n, "%s", a) > 0;
        return kb && snprintf(o, n, "%s", b) > 0;
    }
    if (jsOpAt(i, j, andOps) > 0 || jsOpAt(i, j, cmpOps) > 0) return snprintf(o, n, "bool") > 0;
    const char *const *lv[] = { addOps, mulOps };
    for (int x = 0; x < 2; x++) {
        k = jsOpAt(i, j, lv[x]);
        if (k <= 0) continue;
        char a[48], b[48];
        bool ka = jsT(i, k, a, sizeof(a)), kb = jsT(k + 1, j, b, sizeof(b));
        if (kIs(k, "+") && ((ka && !strcmp(a, "String")) || (kb && !strcmp(b, "String")))) return snprintf(o, n, "String") > 0;
        if (!ka || !kb || !jsNum(a) || !jsNum(b)) return false;
        bool real = kIs(k, "/") || !strcmp(a, "f64") || !strcmp(b, "f64");
        return snprintf(o, n, real ? "f64" : "i64") > 0;
    }
    if (kIs(i, "!")) return snprintf(o, n, "bool") > 0;
    if (kIs(i, "-") || kIs(i, "+")) return jsT(i + 1, j, o, n);
    if (kIs(i, "typeof")) return snprintf(o, n, "String") > 0;
    return jsPost(i, j, o, n);
}

/* where an expression from p ends: a `;` or `,` at its depth, or a bracket it did not open */
static int jsExprEnd(int p, int j) {
    int d = 0;
    for (int k = p; k < j; k++) {
        if (kOpenT(k)) d++;
        else if (kCloseT(k)) {
            if (--d < 0) return k;
        } else if (d == 0 && (kIs(k, ";") || kIs(k, ","))) return k;
    }
    return j;
}

/* a value a box is given: `[]`, `new Set()`, or a value of a type */
static bool jsBoxVal(int p, int e, char *o, size_t n) {
    if (e == p + 2 && kIs(p, "[") && kIs(p + 1, "]")) return snprintf(o, n, "Vec<?>") > 0;
    if (e == p + 4 && kIs(p, "new") && kIs(p + 1, "Set") && kIs(p + 2, "(")) return snprintf(o, n, "HashSet<?>") > 0;
    if (e == p + 4 && kIs(p, "new") && kIs(p + 1, "Map") && kIs(p + 2, "(")) return snprintf(o, n, "HashMap<String, ?>") > 0;
    return jsT(p, e, o, n);
}
/* the record a box of objects holds, from the fields of the literal `{ total: 0, over: 0 }` from p to e (its `}`):
   `people` holds `Person`, `totals` `Total`; its name into o */
static bool jsBoxRec(const JsBox *B, int p, int e, char *o, size_t n) {
    char rn[32];
    if (!strcmp(B->name, "people")) snprintf(rn, sizeof(rn), "Person");
    else {
        snprintf(rn, sizeof(rn), "%s", B->name);
        size_t l = strlen(rn);
        if (l > 3 && !strcmp(rn + l - 3, "ies")) snprintf(rn + l - 3, sizeof(rn) - (l - 3), "y");
        else if (l > 1 && rn[l - 1] == 's' && rn[l - 2] != 's') rn[l - 1] = '\0';
        else if (strlen(rn) + 4 < sizeof(rn)) strcat(rn, "Item");
    }
    rn[0] = (char)toupper((unsigned char)rn[0]);
    TsTy *T = jsTyOf(rn);
    if (!T) {
        if (g_js.nty >= 4 || jsClsOf(rn) || jsFnOf(rn)) return false;
        TsTy R;
        memset(&R, 0, sizeof(R));
        snprintf(R.name, sizeof(R.name), "%s", rn);
        for (int q = p; q < e && R.nf < 12;) {
            int fe = kTop(q, e, ",");
            if (fe < 0) fe = e;
            char t[48];
            if (fe == q) break; /* a trailing comma */
            if (!kId(q) || !kIs(q + 1, ":") || !jsT(q + 2, fe, t, sizeof(t)) ||
                !(jsNum(t) || !strcmp(t, "String") || !strcmp(t, "bool")))
                return false;
            kText(q, R.fn[R.nf], sizeof(R.fn[0]));
            snprintf(R.ft[R.nf], sizeof(R.ft[0]), "%s", t);
            R.nf++;
            q = fe + 1;
        }
        if (!R.nf) return false;
        R.line = B->line;
        T = &g_js.ty[g_js.nty++];
        *T = R;
    }
    return snprintf(o, n, "%s", T->name) > 0;
}

/* a box's value learned: a whole type, or a member put into a `Vec<?>` or `HashSet<?>` */
static void jsLearn(char *val, size_t vn, const char *t) {
    if (!t || !t[0]) return;
    if (!val[0] || (strchr(val, '?') && !strchr(t, '?'))) snprintf(val, vn, "%s", t);
}
static void jsLearnMember(char *val, size_t vn, const char *wrap, const char *mt) {
    char w[48];
    if (snprintf(w, sizeof(w), "%s<%s>", wrap, mt) >= (int)sizeof(w)) return;
    if (!val[0] || !strncmp(val, wrap, strlen(wrap))) jsLearn(val, vn, w);
}

/* what one statement's tokens, 0 to g_tkn, say about the types; F the function it is in */
static void jsStmt(JsFn *F, int l) {
    char t[48], nm[32];
    /* calls of the program's functions: their parameters' types */
    for (int k = 0; k < g_tkn; k++) {
        if (!kId(k) || !kIs(k + 1, "(") || (k > 0 && kIs(k - 1, "function"))) continue;
        kText(k, nm, sizeof(nm));
        JsFn *G = NULL;
        if (k > 0 && (kIs(k - 1, ".") || kIs(k - 1, "?."))) {
            /* `m.borrow(book)` of a class's value: its method's (round 1400) */
            char rn[32], q[64];
            if (k < 2 || !kId(k - 2) || (k > 2 && (kIs(k - 3, ".") || kIs(k - 3, "?.")))) continue;
            kText(k - 2, rn, sizeof(rn));
            const char *rt = jsVar(rn);
            if (!rt || !jsClsOf(rt)) continue;
            snprintf(q, sizeof(q), "%s.%s", rt, nm);
            G = jsFnOf(q);
        } else
            G = jsFnOf(nm);
        int c = kCloseOf(k + 1);
        if (!G || G->typed || c < 0) continue;
        for (int p = k + 2, a = 0; p < c && a < G->np; a++) {
            int e = kTop(p, c, ",");
            if (e < 0) e = c;
            if (!G->pt[a][0] && jsT(p, e, t, sizeof(t)) && !strchr(t, '?')) snprintf(G->pt[a], sizeof(G->pt[0]), "%s", t);
            p = e + 1;
        }
    }
    /* what is put in the boxes */
    for (int k0b = 0; k0b < g_tkn; k0b++) {
        if (!kId(k0b) || (k0b > 0 && (kIs(k0b - 1, ".") || kIs(k0b - 1, "?.")))) continue;
        int k = k0b; /* the reference's last token: `this.held` is a field's box (round 1400) */
        if (kIs(k0b, "this") && kIs(k0b + 1, ".") && kId(k0b + 2) && g_js.cur >= 0) {
            char f[32];
            kText(k0b + 2, f, sizeof(f));
            if (snprintf(nm, sizeof(nm), "%s.%s", g_js.cls[g_js.cur].name, f) >= (int)sizeof(nm)) continue;
            k = k0b + 2;
        } else
            kText(k0b, nm, sizeof(nm));
        JsBox *B = jsBoxOf(nm);
        if (!B) continue;
        if (kIs(k + 1, "[") && B->kind == '{') {
            int c = kCloseOf(k + 1);
            if (c < 0) continue;
            if (!B->key[0] && jsT(k + 2, c, t, sizeof(t)) && (!strcmp(t, "String") || !strcmp(t, "i64")))
                snprintf(B->key, sizeof(B->key), "%s", t);
            if (kIs(c + 1, "=") && kIs(c + 2, "{") && kCloseOf(c + 2) > 0 && !strchr(B->name, '.')) {
                /* `people[name] = { total: 0, over: 0 };`: a record, `Person`, declared with the box (a model tester's
                   JavaScript series, walked ahead of round 1446) */
                int oc = kCloseOf(c + 2);
                if (jsBoxRec(B, c + 3, oc, t, sizeof(t))) jsLearn(B->val, sizeof(B->val), t);
            } else if (kIs(c + 1, "=")) {
                int e = jsExprEnd(c + 2, g_tkn);
                if (jsBoxVal(c + 2, e, t, sizeof(t))) jsLearn(B->val, sizeof(B->val), t);
            } else if (kIs(c + 1, ".") && kId(c + 2) && (kIs(c + 3, "+=") || kIs(c + 3, "-=") || kIs(c + 3, "="))) {
                /* `people[name].total += hours;` of a record's number field: a Real makes the field Real */
                TsTy *R = B->val[0] ? jsTyOf(B->val) : NULL;
                char f[32];
                kText(c + 2, f, sizeof(f));
                int e = jsExprEnd(c + 4, g_tkn);
                for (int x = 0; R && x < R->nf; x++)
                    if (!strcmp(R->fn[x], f) && !strcmp(R->ft[x], "i64") && jsT(c + 4, e, t, sizeof(t)) && !strcmp(t, "f64"))
                        snprintf(R->ft[x], sizeof(R->ft[0]), "f64");
            } else if (kIs(c + 1, ".") && kIs(c + 2, "push") && kIs(c + 3, "(")) {
                int e = kCloseOf(c + 3);
                if (e > 0 && jsT(c + 4, e, t, sizeof(t))) jsLearnMember(B->val, sizeof(B->val), "Vec", t);
            }
        } else if (kIs(k + 1, ".") && kId(k + 2) && kIs(k + 3, "(")) {
            int c = kCloseOf(k + 3);
            if (c < 0) continue;
            if (kIs(k + 2, "set") && B->kind == 'M') {
                int e = kTop(k + 4, c, ",");
                if (e < 0) continue;
                if (!B->key[0] && jsT(k + 4, e, t, sizeof(t))) snprintf(B->key, sizeof(B->key), "%s", t);
                if (jsBoxVal(e + 1, c, t, sizeof(t))) jsLearn(B->val, sizeof(B->val), t);
            } else if (kIs(k + 2, "get") && B->kind == 'M') {
                int m = c + 1;
                if (kIs(m, "!")) m++;
                if (kIs(m, ".") && kId(m + 1) && kIs(m + 2, "(")) {
                    int e = kCloseOf(m + 2);
                    if (e > 0 && jsT(m + 3, e, t, sizeof(t))) {
                        if (kIs(m + 1, "add")) jsLearnMember(B->val, sizeof(B->val), "HashSet", t);
                        else if (kIs(m + 1, "push")) jsLearnMember(B->val, sizeof(B->val), "Vec", t);
                    }
                }
            } else if ((kIs(k + 2, "add") && B->kind == 'S') || (kIs(k + 2, "push") && B->kind == '[')) {
                if (jsT(k + 4, c, t, sizeof(t))) jsLearn(B->val, sizeof(B->val), t);
            }
        }
        if (jsBoxT(B, t, sizeof(t))) jsSet(B->name, t);
    }
    int k0 = 0;
    /* `for (const x of xs)` */
    if (kIs(0, "for") && kIs(1, "(") && (kIs(2, "const") || kIs(2, "let")) && kId(3) && kIs(4, "of")) {
        int c = kCloseOf(1);
        char e[48];
        if (c > 5 && jsT(5, c, t, sizeof(t)) && jsInner(t, "Vec<", e, sizeof(e))) {
            kText(3, nm, sizeof(nm));
            jsSet(nm, e);
        }
        return;
    }
    if (kIs(0, "if") && kIs(1, "(")) {
        /* `if (c) return null;` */
        int c = kCloseOf(1);
        if (c > 0) k0 = c + 1;
        if (kIs(k0, "{")) k0++;
    }
    /* `return x;` */
    if (kIs(k0, "return") && F) {
        int e = jsExprEnd(k0 + 1, g_tkn);
        /* the object it gives: `return { ... };`, or a branch of `return c ? null : { sku: parts[0], n };`, which gives
           `null` too (a model tester's JavaScript series, walked ahead of round 1448) */
        int ob = -1;
        if (kIs(k0 + 1, "{") && kCloseOf(k0 + 1) == e - 1) ob = k0 + 1;
        else {
            int q = kTop(k0 + 1, e, "?"), c2 = q > k0 + 1 ? kTop(q + 1, e, ":") : -1;
            if (c2 == q + 2 && kIs(q + 1, "null") && kIs(c2 + 1, "{") && kCloseOf(c2 + 1) == e - 1) ob = c2 + 1;
            else if (c2 > q && kIs(q + 1, "{") && kCloseOf(q + 1) == c2 - 1 && c2 + 2 == e && kIs(c2 + 1, "null")) ob = q + 1;
            if (ob > 0) F->null = true;
        }
        int oc = ob > 0 ? kCloseOf(ob) : -1;
        if (e == k0 + 2 && (kIs(k0 + 1, "null") || kIs(k0 + 1, "undefined"))) F->null = true;
        else if (ob > 0) {
            /* `return { region, product, amount };`: its fields' types */
            TsTy R;
            memset(&R, 0, sizeof(R));
            snprintf(R.name, sizeof(R.name), "%s", F->obj.name);
            bool all = true;
            for (int p = ob + 1; p < oc && R.nf < 12;) {
                int fe = kTop(p, oc, ",");
                if (fe < 0) fe = oc;
                if (!kId(p) || fe == p) {
                    all = false;
                    break;
                }
                kText(p, R.fn[R.nf], sizeof(R.fn[0]));
                const char *vt = fe == p + 1 ? jsVar(R.fn[R.nf]) : NULL;
                if (fe == p + 1 ? !vt : !(kIs(p + 1, ":") && jsT(p + 2, fe, t, sizeof(t)))) all = false;
                else snprintf(R.ft[R.nf], sizeof(R.ft[0]), "%s", vt ? vt : t);
                R.nf++;
                p = fe + 1;
            }
            if (all && R.nf) {
                F->obj = R;
                F->hasObj = true;
            }
        } else if (e > k0 + 1 && jsT(k0 + 1, e, t, sizeof(t)) && !F->ret[0] && !strchr(t, '?'))
            snprintf(F->ret, sizeof(F->ret), "%s", t);
        return;
    }
    /* `this.held = new Set();`, `this.name = name;` in a class: its fields (round 1400) */
    if (kIs(0, "this") && kIs(1, ".") && kId(2) && kIs(3, "=") && g_js.cur >= 0) {
        JsCls *C = &g_js.cls[g_js.cur];
        char f[32], q[64];
        kText(2, f, sizeof(f));
        int e = jsExprEnd(4, g_tkn), x = -1;
        for (int y = 0; y < C->nf; y++)
            if (!strcmp(C->fn[y], f)) x = y;
        if (x < 0 && C->nf < 12) {
            x = C->nf++;
            snprintf(C->fn[x], sizeof(C->fn[0]), "%s", f);
            C->ft[x][0] = '\0';
        }
        if (x < 0) return;
        char kind = 0;
        if (e == 8 && kIs(4, "new") && kIs(6, "(") && kIs(7, ")")) kind = kIs(5, "Map") ? 'M' : kIs(5, "Set") ? 'S' : 0;
        if (kind && snprintf(q, sizeof(q), "%s.%s", C->name, f) < 32 && !jsBoxOf(q) && g_js.nbox < 24) {
            JsBox *B = &g_js.box[g_js.nbox++];
            memset(B, 0, sizeof(*B));
            snprintf(B->name, sizeof(B->name), "%s", q);
            B->kind = kind;
            B->line = l;
        } else if (!kind && !C->ft[x][0] && jsT(4, e, t, sizeof(t)) && !strchr(t, '?'))
            snprintf(C->ft[x], sizeof(C->ft[0]), "%s", t);
        return;
    }
    /* `const [who, action, book] = parts;` (round 1400) */
    if ((kIs(0, "const") || kIs(0, "let")) && kIs(1, "[")) {
        int rb = kCloseOf(1);
        char e[48];
        if (rb > 0 && kIs(rb + 1, "=") && jsT(rb + 2, jsExprEnd(rb + 2, g_tkn), t, sizeof(t)) &&
            jsInner(t, "Vec<", e, sizeof(e)) && !strchr(e, '?'))
            for (int p = 2; p < rb; p += 2)
                if (kId(p)) {
                    kText(p, nm, sizeof(nm));
                    jsSet(nm, e);
                }
        return;
    }
    /* `const x = ...;` */
    if ((kIs(0, "const") || kIs(0, "let") || kIs(0, "var")) && kId(1) && kIs(2, "=")) {
        kText(1, nm, sizeof(nm));
        int e = jsExprEnd(3, g_tkn);
        char kind = 0;
        if (e == 5 && kIs(3, "{") && kIs(4, "}")) kind = '{';
        else if (e == 5 && kIs(3, "[") && kIs(4, "]")) kind = '[';
        else if (e == 7 && kIs(3, "new") && kIs(5, "(") && kIs(6, ")") && kIs(4, "Map")) kind = 'M';
        else if (e == 7 && kIs(3, "new") && kIs(5, "(") && kIs(6, ")") && kIs(4, "Set")) kind = 'S';
        if (kind) {
            JsBox *B = jsBoxOf(nm);
            if (!B && g_js.nbox < 24) {
                B = &g_js.box[g_js.nbox++];
                memset(B, 0, sizeof(*B));
                snprintf(B->name, sizeof(B->name), "%s", nm);
                B->kind = kind;
                B->line = l;
            }
            if (B && jsBoxT(B, t, sizeof(t))) jsSet(nm, t);
            return;
        }
        /* `const sale = parse(line);`: what parse's `return { ... }` makes is a `Sale` */
        if (kId(3) && kIs(4, "(") && kCloseOf(4) == e - 1) {
            char fnm[32];
            kText(3, fnm, sizeof(fnm));
            JsFn *G = jsFnOf(fnm);
            if (G && G->hasObj && !G->obj.name[0]) {
                capFirst(nm, G->obj.name, sizeof(G->obj.name));
                if (jsTyOf(G->obj.name) || tsTyOf(G->obj.name)) G->obj.name[0] = '\0';
            }
        }
        if (jsT(3, e, t, sizeof(t))) jsSet(nm, t);
    }
}

/* the program read as TypeScript, line for line; NULL if it has no JavaScript's untyped names to type */
static const char *jsTypes(const char *src) {
    memset(&g_js, 0, sizeof(g_js));
    /* the TypeScript reader's state is left from before tsRewrite runs on this program: a record named `Reading` here
       was refused because a stale one of that name was in it (a model tester's JavaScript series, walked ahead of
       round 1448) */
    memset(&g_tss, 0, sizeof(g_tss));
    free(g_jsText);
    g_jsText = NULL;
    int nl = 1;
    for (const char *p = src; *p; p++) nl += *p == '\n';
    if (nl > SMAXL - 20) return NULL;
    const char **ls = (const char **)calloc((size_t)nl + 2, sizeof(char *));
    if (!ls) return NULL;
    {
        int l = 1;
        ls[1] = src;
        for (const char *p = src; *p; p++)
            if (*p == '\n' && l < nl) ls[++l] = p + 1;
        ls[nl + 1] = src + strlen(src) + 1;
    }
#define JS_LINE(l, A, B)                                                                                                 \
    const char *A##_le = strchr(ls[l], '\n');                                                                            \
    if (!A##_le) A##_le = ls[l] + strlen(ls[l]);                                                                         \
    const char *A, *B;                                                                                                   \
    codeOf(ls[l], A##_le, &A, &B)
    /* the functions and the classes, and whether any is untyped */
    bool untyped = false;
    g_js.cur = -1;
    int cdepth = 0, clsAt = -1, clsD = 0;
    for (int l = 1; l <= nl; l++) {
        JS_LINE(l, a, b);
        if (a >= b) continue;
        if (startsWord(a, b, "interface") || hasText(a, b, ": string") || hasText(a, b, ": number") ||
            hasText(a, b, "): void")) {
            free(ls);
            return NULL; /* TypeScript's own */
        }
        g_tkn = 0;
        if (!tsLexAt(a, b)) continue;
        int dd = 0, d0 = cdepth;
        for (int k = 0; k < g_tkn; k++) dd += kOpenT(k) ? 1 : kCloseT(k) ? -1 : 0;
        cdepth += dd;
        for (int f = 0; f < g_js.nfn; f++)
            if (g_js.fn[f].arrow && !g_js.fn[f].tail && l > g_js.fn[f].head && cdepth <= g_js.fn[f].depth)
                g_js.fn[f].tail = l;
        if (clsAt >= 0 && cdepth <= clsD) {
            clsAt = -1;
            continue;
        }
        if (kIs(0, "class") && kId(1) && kIs(2, "{") && g_tkn == 3 && g_js.ncls < 4 && clsAt < 0) {
            /* `class Member {` (round 1400) */
            JsCls *C = &g_js.cls[g_js.ncls];
            memset(C, 0, sizeof(*C));
            kText(1, C->name, sizeof(C->name));
            clsAt = g_js.ncls++;
            clsD = d0;
            continue;
        }
        int po = 2;
        char fname[64];
        bool arrow = false;
        if (clsAt >= 0 && d0 == clsD + 1 && kId(0) && kIs(1, "(")) {
            /* its `constructor(name) {`, the function named for the class, and `borrow(book) {`, `Member.borrow` */
            char mn[32];
            kText(0, mn, sizeof(mn));
            if (!strcmp(mn, "constructor")) snprintf(fname, sizeof(fname), "%s", g_js.cls[clsAt].name);
            else snprintf(fname, sizeof(fname), "%s.%s", g_js.cls[clsAt].name, mn);
            po = 1;
        } else if (kIs(0, "function") && kId(1) && kIs(2, "("))
            kText(1, fname, sizeof(fname));
        else if ((kIs(0, "const") || kIs(0, "let")) && kId(1) && kIs(2, "=") && kIs(3, "(") && kCloseOf(3) > 3 &&
                 kIs(kCloseOf(3) + 1, "=>") && kIs(kCloseOf(3) + 2, "{") && kCloseOf(3) + 3 == g_tkn && d0 == 0) {
            /* `const parseMove = (line) => {` over lines: a function (a model tester's JavaScript series, walked ahead
               of round 1448) */
            kText(1, fname, sizeof(fname));
            po = 3;
            arrow = true;
        } else
            continue;
        if (g_js.nfn >= 12 || strlen(fname) >= 32) continue;
        int c = kCloseOf(po);
        if (c < 0 || !kIs(c + (arrow ? 2 : 1), "{")) continue;
        JsFn *F = &g_js.fn[g_js.nfn++];
        memset(F, 0, sizeof(*F));
        snprintf(F->name, sizeof(F->name), "%s", fname);
        F->head = l;
        F->po = po;
        F->arrow = arrow;
        F->depth = d0;
        for (int p = po + 1; p < c && F->np < 6;) {
            int e = kTop(p, c, ",");
            if (e < 0) e = c;
            if (e != p + 1 || !kId(p)) F->typed = true;
            else kText(p, F->pn[F->np++], sizeof(F->pn[0]));
            p = e + 1;
        }
        if (F->np && !F->typed) untyped = true;
    }
    for (int l = 1; l <= nl && !untyped; l++) {
        JS_LINE(l, a, b);
        if (hasText(a, b, "= {};") || hasText(a, b, "= new Map();") || hasText(a, b, "= new Set();")) untyped = true;
    }
    if (!untyped) {
        free(ls);
        return NULL;
    }
    g_js.on = true;
    /* three passes: a function's parameters are learned from calls that may come after it */
    static PSCAL_THREAD_LOCAL char joined[8000];
    for (int pass = 0; pass < 3; pass++) {
        g_js.nv = 0;
        g_js.cur = -1;
        JsFn *stack[16];
        int depth[16], sp = 0, d = 0, clsDepth = 0;
        for (int l = 1; l <= nl; l++) {
            JS_LINE(l, a, b);
            if (a >= b) continue;
            g_tkn = 0;
            if (!tsLexAt(a, b)) continue;
            int dd = 0;
            for (int k = 0; k < g_tkn; k++) dd += kOpenT(k) ? 1 : kCloseT(k) ? -1 : 0;
            JsFn *AF = NULL;
            for (int f = 0; f < g_js.nfn; f++)
                if (g_js.fn[f].arrow && g_js.fn[f].head == l) AF = &g_js.fn[f];
            if ((kIs(0, "function") && kId(1)) || AF) {
                char nm[32];
                kText(1, nm, sizeof(nm));
                JsFn *F = AF ? AF : jsFnOf(nm);
                if (F && sp < 16) {
                    stack[sp] = F;
                    depth[sp++] = d;
                    for (int p = 0; p < F->np; p++) jsSet(F->pn[p], F->pt[p]);
                }
                d += dd;
                continue;
            }
            if (kIs(0, "class") && kId(1) && kIs(2, "{") && g_tkn == 3) {
                char nm[32];
                kText(1, nm, sizeof(nm));
                g_js.cur = jsClsIdx(nm);
                clsDepth = d;
                d += dd;
                continue;
            }
            if (g_js.cur >= 0 && d == clsDepth + 1 && kId(0) && kIs(1, "(") && kIs(g_tkn - 1, "{")) {
                /* a method's head, or the constructor's: its parameters, and `this` */
                char mn[32], q[64];
                kText(0, mn, sizeof(mn));
                if (!strcmp(mn, "constructor")) snprintf(q, sizeof(q), "%s", g_js.cls[g_js.cur].name);
                else snprintf(q, sizeof(q), "%s.%s", g_js.cls[g_js.cur].name, mn);
                JsFn *F = jsFnOf(q);
                if (F && sp < 16) {
                    stack[sp] = F;
                    depth[sp++] = d;
                    for (int p = 0; p < F->np; p++) jsSet(F->pn[p], F->pt[p]);
                    jsSet("this", g_js.cls[g_js.cur].name);
                }
                d += dd;
                continue;
            }
            int last = l;
            if (dd > 0 && !kIs(g_tkn - 1, "{")) {
                /* a statement over several lines: `const lines = [` */
                SBuf jb;
                binit(&jb, joined, sizeof(joined));
                bputn(&jb, a, (size_t)(b - a));
                int m = l, dj = dd;
                while (dj > 0 && m < nl && m - l < 40) {
                    m++;
                    JS_LINE(m, c, e);
                    if (c >= e) continue;
                    bput(&jb, " ");
                    bputn(&jb, c, (size_t)(e - c));
                    g_tkn = 0;
                    if (!tsLexAt(c, e)) break;
                    for (int k = 0; k < g_tkn; k++) dj += kOpenT(k) ? 1 : kCloseT(k) ? -1 : 0;
                }
                g_tkn = 0;
                if (dj == 0 && jb.ok && tsLexAt(joined, joined + jb.u)) {
                    last = m;
                    dd = 0;
                } else {
                    g_tkn = 0;
                    tsLexAt(a, b);
                }
            }
            /* `.map(([region, sales]) => {` over an entries list: its names' types */
            for (int k = 2; k + 8 < g_tkn; k++) {
                if (!kIs(k, "(") || !kIs(k + 1, "(") || !kIs(k + 2, "[") || !kId(k + 3) || !kIs(k + 4, ",") || !kId(k + 5) ||
                    !kIs(k + 6, "]") || !kIs(k + 7, ")") || !kIs(k + 8, "=>") || !kId(k - 1) || !kIs(k - 2, "."))
                    continue;
                int s = k - 3;
                while (s >= 0 && !kIs(s, "=") && !kIs(s, "(") && !kIs(s, "return")) s--;
                char et[48], kt[48], vt[48];
                if (jsT(s + 1, k - 2, et, sizeof(et)) && jsInner(et, "Vec<(", kt, sizeof(kt))) {
                    char *cm = strstr(kt, ", ");
                    size_t kl = strlen(kt);
                    if (cm && kl && kt[kl - 1] == ')') {
                        kt[kl - 1] = '\0';
                        snprintf(vt, sizeof(vt), "%s", cm + 2);
                        *cm = '\0';
                        char an[32];
                        kText(k + 3, an, sizeof(an));
                        jsSet(an, kt);
                        kText(k + 5, an, sizeof(an));
                        jsSet(an, vt);
                    }
                }
            }
            jsStmt(sp ? stack[sp - 1] : NULL, l);
            /* an arrow's block: its `return` is not the function's */
            bool lam = false;
            for (int k = 0; k < g_tkn; k++) lam |= kIs(k, "=>");
            if (lam && dd > 0 && kIs(g_tkn - 1, "{") && sp < 16) {
                stack[sp] = NULL;
                depth[sp++] = d;
            }
            d += dd;
            while (sp && d <= depth[sp - 1]) sp--;
            if (g_js.cur >= 0 && d <= clsDepth) g_js.cur = -1;
            l = last;
        }
        /* the records the functions make: a function that gives one gives its type */
        for (int f = 0; f < g_js.nfn; f++) {
            JsFn *F = &g_js.fn[f];
            if (!F->hasObj || !F->obj.name[0]) continue;
            TsTy *T = jsTyOf(F->obj.name);
            if (!T && g_js.nty < 4) T = &g_js.ty[g_js.nty++];
            if (!T) continue;
            *T = F->obj;
            T->line = F->head;
            snprintf(F->ret, sizeof(F->ret), "%s", T->name);
        }
    }
    /* the program with its types written in */
    size_t cap = strlen(src) + 4096;
    char *out = (char *)malloc(cap);
    if (!out) {
        free(ls);
        return NULL;
    }
    SBuf o;
    binit(&o, out, cap);
    for (int l = 1; l <= nl; l++) {
        const char *le = strchr(ls[l], '\n');
        if (!le) le = ls[l] + strlen(ls[l]);
        if (l > 1) bput(&o, "\n");
        JS_LINE(l, a, b);
        g_tkn = 0;
        bool lexed = a < b && tsLexAt(a, b);
        char tw[96];
        JsFn *F = NULL;
        for (int f = 0; f < g_js.nfn; f++)
            if (g_js.fn[f].head == l) F = &g_js.fn[f];
        if (lexed && F && !F->typed) {
            /* `function parse(line) {` is `function parse(line: string): Sale | null {`; a method's head the same */
            int c = kCloseOf(F->po);
            bool all = true;
            char ps[400];
            SBuf pb;
            binit(&pb, ps, sizeof(ps));
            for (int p = 0; p < F->np; p++) {
                if (!F->pt[p][0] || !jsTsWords(F->pt[p], tw, sizeof(tw))) all = false;
                else bputf(&pb, "%s%s: %s", p ? ", " : "", F->pn[p], tw);
            }
            char rs[120] = "";
            if (F->ret[0]) {
                if (!jsTsWords(F->ret, tw, sizeof(tw))) all = false;
                else snprintf(rs, sizeof(rs), ": %s%s", tw, F->null ? " | null" : "");
            } else if (F->null)
                all = false;
            if (all && pb.ok && c > 0 && F->arrow && kIs(c + 1, "=>")) {
                /* `const parseMove = (line) => {` is `function parseMove(line: string): Move | null {` */
                bputn(&o, ls[l], (size_t)(g_tk[0].a - ls[l]));
                bputf(&o, "function %s(%s)%s {", F->name, ps, rs);
                continue;
            }
            if (all && pb.ok && c > 0 && !F->arrow) {
                bputn(&o, ls[l], (size_t)(g_tk[F->po].b - ls[l]));
                bput(&o, ps);
                bputn(&o, g_tk[c].a, 1);
                bput(&o, rs);
                bputn(&o, g_tk[c].b, (size_t)(le - g_tk[c].b));
                continue;
            }
        }
        bool tail = false;
        for (int f = 0; f < g_js.nfn; f++)
            if (g_js.fn[f].arrow && g_js.fn[f].tail == l && g_js.fn[f].ret[0]) tail = true;
        if (lexed && tail && g_tkn == 2 && kIs(0, "}") && kIs(1, ";")) {
            /* its `};` */
            bputn(&o, ls[l], (size_t)(g_tk[0].a - ls[l]));
            bput(&o, "}");
            continue;
        }
        JsBox *B = NULL;
        for (int x = 0; x < g_js.nbox; x++)
            if (g_js.box[x].line == l) B = &g_js.box[x];
        char bt[48];
        if (lexed && B && jsBoxT(B, bt, sizeof(bt)) && jsTsWords(bt, tw, sizeof(tw))) {
            /* `const counts = {};` is `const counts: Record<string, int> = {};` */
            /* a field's `this.held = new Set();` is `this.held = new Set<string>();` */
            int nk = kIs(0, "this") ? 5 : 4;
            if (kIs(0, "this") && B->kind != 'M' && B->kind != 'S') {
                bputn(&o, ls[l], (size_t)(le - ls[l]));
                continue;
            }
            const char *at = B->kind == 'M' || B->kind == 'S' ? g_tk[nk].b : g_tk[1].b;
            bputn(&o, ls[l], (size_t)(at - ls[l]));
            if (B->kind == '{') {
                char vw[64];
                if (!jsTsWords(B->val, vw, sizeof(vw))) vw[0] = '\0';
                bputf(&o, ": Record<%s, %s>", !strcmp(B->key, "i64") ? "number" : "string", vw);
            } else if (B->kind == 'M') bput(&o, tw + 3);
            else if (B->kind == 'S') bput(&o, tw + 3);
            else bputf(&o, ": %s", tw);
            bputn(&o, at, (size_t)(le - at));
            continue;
        }
        bputn(&o, ls[l], (size_t)(le - ls[l]));
    }
#undef JS_LINE
    free(ls);
    if (!o.ok) {
        free(out);
        return NULL;
    }
    g_jsText = out;
    return out;
}

static const char *tsRewrite1(const char *src);

/* the rewrite, and once more when a name made a whole number is given a Real */
static const char *tsRewrite(const char *src) {
    g_tsNRedo = 0;
    const char *r = tsRewrite1(src);
    if (r && g_tsNRedo) r = tsRewrite1(src);
    g_tsNRedo = 0;
    return r;
}

static const char *tsRewrite1(const char *src) {
    free(g_tsText);
    g_tsText = NULL;
    g_tsEach = false;
    memset(&g_tss, 0, sizeof(g_tss));
    g_tsSrc = src;
    g_tsDeclNm[0] = '\0';
    /* JavaScript's records, which jsTypes made: told with the head of the function that makes them */
    if (g_jsOn)
        for (int t = 0; t < g_js.nty && g_tss.nty < 16; t++) g_tss.ty[g_tss.nty++] = g_js.ty[t];
    int nl = 1;
    for (const char *p = src; *p; p++) nl += *p == '\n';
    if (nl > SMAXL - 20) return NULL;
    free(g_tsSpan);
    g_tsSpan = (int *)calloc((size_t)nl + 2, sizeof(int));
    g_tsSpanN = g_tsSpan ? nl + 2 : 0;
    g_tsOrigN = nl;
    free(g_goAeth);
    g_goAeth = (unsigned char *)calloc((size_t)nl + 2, 1);
    g_goAethN = g_goAeth ? nl + 2 : 0;
    for (int l = 0; l < g_tsToldN; l++) free(g_tsTold[l]);
    free(g_tsTold);
    free(g_tsTK);
    g_tsTold = (char **)calloc((size_t)nl + 2, sizeof(char *));
    g_tsTK = (char *)calloc((size_t)nl + 2, 1);
    g_tsToldN = g_tsTold && g_tsTK ? nl + 2 : 0;
    if (!g_tsSpan || !g_goAeth || !g_tsToldN) return NULL;
    /* the line starts */
    const char **ls = (const char **)calloc((size_t)nl + 2, sizeof(char *));
    if (!ls) return NULL;
    {
        int l = 1;
        ls[1] = src;
        for (const char *p = src; *p; p++)
            if (*p == '\n' && l < nl) ls[++l] = p + 1;
        ls[nl + 1] = src + strlen(src) + 1;
    }
#define TS_LINE(l, A, B)                                                                                                 \
    const char *A##_ls = ls[l], *A##_le = strchr(ls[l], '\n');                                                           \
    if (!A##_le) A##_le = ls[l] + strlen(ls[l]);                                                                         \
    const char *A, *B;                                                                                                   \
    codeOf(A##_ls, A##_le, &A, &B)
    /* first the names the program tests with `Number.isInteger`, reads with `parseInt`, and adds Reals to */
    for (int l = 1; l <= nl; l++) {
        TS_LINE(l, a, b);
        for (const char *p = a; p < b; p++) {
            const char *w = NULL;
            if (!strncmp(p, "Number.isInteger(", 17)) w = p + 17;
            if (w) {
                const char *e = w;
                while (e < b && wordCh(*e)) e++;
                if (e > w && e - w < 32 && g_tss.nint < 24)
                    snprintf(g_tss.ints[g_tss.nint++], sizeof(g_tss.ints[0]), "%.*s", (int)(e - w), w);
            }
        }
        if ((startsWord(a, b, "const") || startsWord(a, b, "let")) && hasText(a, b, "= parseInt(")) {
            const char *w = a + (*a == 'c' ? 6 : 4), *e = w;
            while (e < b && wordCh(*e)) e++;
            if (e > w && e - w < 32 && g_tss.nint < 24)
                snprintf(g_tss.ints[g_tss.nint++], sizeof(g_tss.ints[0]), "%.*s", (int)(e - w), w);
        }
    }
    /* then the interfaces and the functions */
    int cur = -1;
    for (int l = 1; l <= nl; l++) {
        TS_LINE(l, a, b);
        if (a >= b) continue;
        g_tkn = 0;
        if (!tsLexAt(a, b)) continue;
        if (cur >= 0) {
            if (kIs(0, "}")) cur = -1;
            else tsField(0, g_tkn, cur, NULL, true);
            continue;
        }
        int k = kIs(0, "export") ? 1 : 0;
        bool iface = kIs(k, "interface") && kId(k + 1) && kIs(k + 2, "{");
        bool alias = kIs(k, "type") && kId(k + 1) && kIs(k + 2, "=") && kIs(k + 3, "{");
        if ((iface || alias) && g_tss.nty < 16) {
            TsTy *T = &g_tss.ty[g_tss.nty];
            memset(T, 0, sizeof(*T));
            kText(k + 1, T->name, sizeof(T->name));
            int ob = iface ? k + 2 : k + 3;
            int cb = kCloseOf(ob);
            if (cb < 0) cur = g_tss.nty;
            else
                for (int p = ob + 1; p < cb;) {
                    int e = kTop(p, cb, ";");
                    if (e < 0) e = kTop(p, cb, ",");
                    if (e < 0) e = cb;
                    tsField(p, e, g_tss.nty, NULL, true);
                    p = e + 1;
                }
            g_tss.nty++;
        }
    }
    tsClassScan(ls, nl);
    for (int l = 1; l <= nl; l++) {
        TS_LINE(l, a, b);
        if (a >= b) continue;
        g_tkn = 0;
        if (!tsLexAt(a, b)) continue;
        int k = kIs(0, "export") ? 1 : 0;
        if (kIs(k, "function") && kIs(g_tkn - 1, "{")) tsFnHead(k, g_tkn - 1, NULL, true, NULL);
        else if ((kIs(k, "const") || kIs(k, "let")) && kIs(k + 3, "(") && kTop(k + 3, g_tkn, "=>") > 0)
            tsArrowFn(k, g_tkn, NULL, true);
    }
    /* the names that hold a Real: `const amount = Number(parts[2]);`, `amount: number` */
    char rw[24][32];
    int nrw = 0;
    for (int l = 1; l <= nl && nrw < 24; l++) {
        TS_LINE(l, a, b);
        for (const char *p = a; p < b && nrw < 24; p++) {
            if (p > a && wordCh(p[-1])) continue;
            const char *w = p, *e = p;
            while (e < b && wordCh(*e)) e++;
            if (e == w || e - w >= 32) continue;
            bool real = startsWith(e, b, ": number") ||
                        ((startsWith(e, b, " = Number(") || startsWith(e, b, " = parseFloat(")) &&
                         (startsWith(w - 6 >= a ? w - 6 : w, b, "const ") || startsWith(w - 4 >= a ? w - 4 : w, b, "let ")));
            char nm[32];
            snprintf(nm, sizeof(nm), "%.*s", (int)(e - w), w);
            if (real && !tsInList(g_tss.ints, g_tss.nint, nm) && !tsInList(rw, nrw, nm))
                snprintf(rw[nrw++], sizeof(rw[0]), "%s", nm);
            p = e - 1;
        }
    }
    /* `let total = 0;` that a Real is added to: `total += s.kg` */
    for (int l = 1; l <= nl; l++) {
        TS_LINE(l, a, b);
        if (!startsWord(a, b, "let")) continue;
        const char *w = a + 4, *e = w;
        while (e < b && wordCh(*e)) e++;
        if (e == w || e - w >= 32 || !startsWith(e, b, " = ") || !isdigit((unsigned char)e[3])) continue;
        char nm[32], pat[48];
        snprintf(nm, sizeof(nm), "%.*s", (int)(e - w), w);
        snprintf(pat, sizeof(pat), "%s += ", nm);
        bool real = false;
        for (int m = l + 1; m <= nl && !real; m++) {
            TS_LINE(m, c, d);
            const char *at = c;
            while (at < d && !(startsWith(at, d, pat) && (at == c || !wordCh(at[-1])))) at++;
            if (at >= d) continue;
            const char *r = at + strlen(pat);
            {
                const char *we = r;
                while (we < d && wordCh(*we)) we++;
                char w0[32];
                snprintf(w0, sizeof(w0), "%.*s", (int)(we - r < 31 ? we - r : 31), r);
                if (we < d && (*we == ';' || *we == ' ') && tsInList(rw, nrw, w0)) real = true;
            }
            for (const char *q = r; q < d && !real; q++) {
                if (*q == '.' && q > r && isdigit((unsigned char)q[-1]) && q + 1 < d && isdigit((unsigned char)q[1])) real = true;
                if (*q == '/' || startsWith(q, d, "parseFloat")) real = true;
                if (*q == '.' && q + 1 < d && isalpha((unsigned char)q[1])) {
                    const char *fe = q + 1;
                    while (fe < d && wordCh(*fe)) fe++;
                    char f[32];
                    snprintf(f, sizeof(f), "%.*s", (int)(fe - q - 1 < 31 ? fe - q - 1 : 31), q + 1);
                    for (int t = 0; t < g_tss.nty && !real; t++)
                        for (int x = 0; x < g_tss.ty[t].nf; x++)
                            if (!strcmp(g_tss.ty[t].fn[x], f) && tsIsReal(g_tss.ty[t].ft[x])) real = true;
                }
            }
        }
        if (real && g_tss.nreal < 24) snprintf(g_tss.reals[g_tss.nreal++], sizeof(g_tss.reals[0]), "%s", nm);
    }
    for (int x = 0; x < g_tsNRedo && g_tss.nreal < 24; x++)
        if (!tsInList(g_tss.reals, g_tss.nreal, g_tsRedo[x]))
            snprintf(g_tss.reals[g_tss.nreal++], sizeof(g_tss.reals[0]), "%s", g_tsRedo[x]);
    size_t cap = strlen(src) * 3 + 8192;
    char *out = (char *)malloc(cap);
    if (!out) {
        free(ls);
        return NULL;
    }
    SBuf o;
    binit(&o, out, cap);
    char stk[128]; /* the blocks open: F a function, I an interface, B another */
    char saveRet[128][48];
    bool saveOpt[128];
    int sp = 0;
    bool inCmt = false;
    static PSCAL_THREAD_LOCAL char joined[12000];
    for (int l = 1; l <= nl; l++) {
        TS_LINE(l, a, b);
        g_tsLine = l;
        const char *ind = a_ls;
        while (ind < a_le && (*ind == ' ' || *ind == '\t')) ind++;
        if (l > 1) bput(&o, "\n");
        if (inCmt) {
            if (hasText(a_ls, a_le, "*/")) inCmt = false;
            bputn(&o, a_ls, (size_t)(a_le - a_ls));
            continue;
        }
        if (startsWith(a, b, "/*") && !hasText(a, b, "*/")) {
            inCmt = true;
            bputn(&o, a_ls, (size_t)(a_le - a_ls));
            continue;
        }
        if (a >= b || startsWith(a, b, "/*")) {
            bputn(&o, a_ls, (size_t)(a_le - a_ls));
            continue;
        }
        /* a class's own lines: its head, fields, constructor, methods' heads and `}` */
        TsCls *Cl = NULL;
        for (int c = 0; c < g_tss.ncls; c++)
            if (l >= g_tss.cls[c].l0 && l <= g_tss.cls[c].l1) Cl = &g_tss.cls[c];
        if (Cl && !g_tss.self[0]) {
            TsTy *T = &g_tss.ty[Cl->ty];
            char told[SXL], at[48];
            SBuf tb;
            binit(&tb, told, sizeof(told));
            bputn(&o, a_ls, (size_t)(ind - a_ls));
            if (l == Cl->l0) {
                /* the reader learns the type from a struct on the head's line */
                bputf(&o, "struct %s {", Cl->name);
                for (int f = 0; f < T->nf; f++) bputf(&o, " %s: %s%s", T->fn[f], T->ft[f], f + 1 < T->nf ? "," : "");
                bput(&o, " }");
                bputf(&tb, "type %s {", Cl->name);
                tsTell(l, 'T', told);
                continue;
            }
            if (l == Cl->l1) {
                tsTell(l, 'S', NULL);
                continue;
            }
            if (Cl->c0 && l >= Cl->c0 && l <= Cl->c1) {
                /* the constructor: the fields it declares, or nothing */
                bool ok = true;
                for (int f = 0; f < T->nf; f++) {
                    if (Cl->fl[f]) continue;
                    if (!tsAethT(T->ft[f], at, sizeof(at))) ok = false;
                    bputf(&tb, "%s%s: %s%s%s;", tb.u ? " " : "", T->fn[f], at, tsFd(Cl->fd[f])[0] ? " = " : "", tsFd(Cl->fd[f]));
                }
                if (!ok || !tb.ok) {
                    bputn(&o, a, (size_t)(b - a));
                    continue;
                }
                if (tb.u) tsTell(l, 'T', told);
                else {
                    char why[200];
                    snprintf(why, sizeof(why), "Aether has no constructor: `new %s { a: ... }` sets the fields, and a field "
                                               "with a start value may be left out",
                             Cl->name);
                    tsTell(l, 'D', why);
                }
                if (Cl->c1 > l) {
                    g_tsSpan[l] = Cl->c1;
                    for (int m = l + 1; m <= Cl->c1; m++) bput(&o, "\n");
                    l = Cl->c1;
                }
                continue;
            }
            int mi = -1;
            for (int x = 0; x < Cl->nm; x++)
                if (Cl->ml[x] == l) mi = x;
            if (mi >= 0) {
                /* a method's head: a function of its own that takes the record, `self_` */
                g_tkn = 0;
                char line[SXL];
                SBuf lb;
                binit(&lb, line, sizeof(line));
                bool lexed = tsLexAt(a, b);
                int p = 0;
                while (lexed && (kIs(p, "public") || kIs(p, "private") || kIs(p, "protected"))) p++;
                char sr[48];
                snprintf(sr, sizeof(sr), "%s", g_tss.ret);
                bool so = g_tss.opt;
                if (lexed && tsFnHead(p - 1, g_tkn - 1, &lb, false, Cl->name) && lb.ok && sp < 128) {
                    bput(&o, line);
                    snprintf(saveRet[sp], sizeof(saveRet[0]), "%s", sr);
                    saveOpt[sp] = so;
                    stk[sp++] = 'M';
                    snprintf(g_tss.self, sizeof(g_tss.self), "%s", Cl->name);
                    tsSetVar("self_", Cl->name);
                } else
                    bputn(&o, a, (size_t)(b - a));
                continue;
            }
            /* a field's line */
            for (int f = 0; f < T->nf; f++) {
                if (Cl->fl[f] != l) continue;
                if (!tsAethT(T->ft[f], at, sizeof(at))) {
                    tb.u = 0;
                    break;
                }
                bputf(&tb, "%s%s: %s%s%s;", tb.u ? " " : "", T->fn[f], at, tsFd(Cl->fd[f])[0] ? " = " : "", tsFd(Cl->fd[f]));
            }
            if (tb.u && tb.ok) tsTell(l, 'T', told);
            else bputn(&o, a, (size_t)(b - a));
            continue;
        }
        char top = sp ? stk[sp - 1] : 'B';
        if (top != 'I' && tsAethLine(a, b)) {
            /* Aether already: never told */
            if (l < g_goAethN) g_goAeth[l] = 1;
            bputn(&o, a_ls, (size_t)(a_le - a_ls));
            if (b[-1] == '{' && sp < 128) {
                saveRet[sp][0] = '\0';
                saveOpt[sp] = false;
                stk[sp++] = 'B';
            }
            continue;
        }
        if (top == 'E' && b - a >= 2 && b - a <= 3 && a[0] == '}' && a[1] == ')' && (b - a == 2 || b[-1] == ';')) {
            /* the `});` of a `xs.forEach((x) => {` told as a loop: `}` */
            sp--;
            bputn(&o, a_ls, (size_t)(ind - a_ls));
            bput(&o, "}");
            tsTell(l, 'T', "}");
            continue;
        }
        if (top != 'I' && *a == '}' && b - a <= 2 && sp && (b - a == 1 || b[-1] == ';')) {
            /* a block's end */
            sp--;
            if (stk[sp] == 'F' || stk[sp] == 'M') {
                snprintf(g_tss.ret, sizeof(g_tss.ret), "%s", saveRet[sp]);
                g_tss.opt = saveOpt[sp];
            }
            if (stk[sp] == 'M') g_tss.self[0] = '\0';
            bputn(&o, a_ls, (size_t)(ind - a_ls));
            bput(&o, "}");
            continue;
        }
        if (top == 'I') {
            bputn(&o, a_ls, (size_t)(ind - a_ls));
            g_tkn = 0;
            if (*a == '}') {
                sp--;
                bput(&o, "}");
                continue;
            }
            char line[400];
            SBuf lb;
            binit(&lb, line, sizeof(line));
            if (tsLexAt(a, b) && tsField(0, g_tkn, -1, &lb, false) && lb.ok) bput(&o, line);
            else bputn(&o, a, (size_t)(b - a));
            continue;
        }
        /* the statement, over the lines it takes */
        int last = l;
        g_tkn = 0;
        const char *sa = a, *sb = b;
        if ((g_tss.self[0] && !tsThisSub(a, b, &sa, &sb)) || !tsLexAt(sa, sb)) {
            bputn(&o, a_ls, (size_t)(a_le - a_ls));
            continue;
        }
        int d = 0;
        for (int k = 0; k < g_tkn; k++) d += kOpenT(k) ? 1 : kCloseT(k) ? -1 : 0;
        {
            /* `xs.forEach((x) => {` over lines: `for x in &xs {`, line for line, and its `});` is `}` (a model tester's
               JavaScript series, walked ahead of round 1446) */
            int pa = -1;
            if (d == 2 && g_tkn >= 8 && kId(0) && kIs(1, ".") && kIs(2, "forEach") && kIs(3, "(") && kIs(g_tkn - 1, "{") &&
                kIs(g_tkn - 2, "=>")) {
                if (g_tkn == 9 && kIs(4, "(") && kId(5) && kIs(6, ")")) pa = 5;
                else if (g_tkn == 7 && kId(4)) pa = 4;
            }
            char xn[32], pn[32], in[48];
            const char *xt = NULL;
            if (pa > 0) {
                kText(0, xn, sizeof(xn));
                kText(pa, pn, sizeof(pn));
                xt = tsVarT(xn);
            }
            if (xt && tsIsVec(xt) && sp < 128) {
                tsInner(xt, in, sizeof(in));
                tsSetVar(pn, in);
                saveRet[sp][0] = '\0';
                saveOpt[sp] = false;
                stk[sp++] = 'E';
                bputn(&o, a_ls, (size_t)(ind - a_ls));
                bputf(&o, "for %s in &%s {", pn, xn);
                continue;
            }
        }
        if (d == 0 && g_tkn == 6 && kIs(0, "Object") && kIs(1, ".") && kIs(2, "entries") && kIs(3, "(") && kId(4) &&
            kIs(5, ")") && l + 1 <= nl && sp < 128) {
            /* `Object.entries(people)` with `.sort((a, b) => b[1].total - a[1].total)` and `.forEach(([name, p]) => {` on
               the lines after it: in Aether the entries as records sorted by the field, then a loop that names the key
               and the value; the reader gets `for (name, p) in &people {` (a model tester's JavaScript series, walked
               ahead of round 1446) */
            char mn[32], kn[32] = "", vn[32] = "", fd[32] = "", vt[48] = "", at[48] = "";
            kText(4, mn, sizeof(mn));
            const char *mt = tsVarT(mn);
            bool desc = false, ok = mt && tsIsMapT(mt) && !strncmp(mt, "HashMap<String", 14);
            if (ok) tsInner(mt, vt, sizeof(vt));
            int m = l + 1, fe = -1;
            for (int step = 0; ok && step < 2 && m <= nl && fe < 0; step++, m++) {
                TS_LINE(m, c, e);
                g_tkn = 0;
                if (!tsLexAt(c, e) || !kIs(0, ".")) {
                    ok = false;
                    break;
                }
                if (g_tkn == 23 && kIs(1, "sort") && kIs(2, "(") && kIs(3, "(") && kId(4) && kIs(5, ",") && kId(6) &&
                    kIs(7, ")") && kIs(8, "=>") && kId(9) && kIs(10, "[") && kIs(11, "1") && kIs(12, "]") && kIs(13, ".") &&
                    kId(14) && kIs(15, "-") && kId(16) && kIs(17, "[") && kIs(18, "1") && kIs(19, "]") && kIs(20, ".") &&
                    kId(21) && kIs(22, ")") && !fd[0]) {
                    char a0[32], b0[32], x[32], y[32], f2[32];
                    kText(4, a0, sizeof(a0));
                    kText(6, b0, sizeof(b0));
                    kText(9, x, sizeof(x));
                    kText(16, y, sizeof(y));
                    kText(14, fd, sizeof(fd));
                    kText(21, f2, sizeof(f2));
                    const char *ft = tsFieldT(vt, fd);
                    if (strcmp(fd, f2) || !ft || !(tsIsReal(ft) || tsIsInt(ft)) || !tsAethT(ft, at, sizeof(at))) ok = false;
                    else if (!strcmp(x, b0) && !strcmp(y, a0)) desc = true;
                    else if (!(!strcmp(x, a0) && !strcmp(y, b0))) ok = false;
                } else if (g_tkn == 12 && kIs(1, "forEach") && kIs(2, "(") && kIs(3, "(") && kIs(4, "[") && kId(5) &&
                           kIs(6, ",") && kId(7) && kIs(8, "]") && kIs(9, ")") && kIs(10, "=>") && kIs(11, "{")) {
                    kText(5, kn, sizeof(kn));
                    kText(7, vn, sizeof(vn));
                    fe = m;
                } else
                    ok = false;
            }
            char vat[48];
            if (ok && fe > 0 && tsAethT(vt, vat, sizeof(vat))) {
                char told[1500];
                SBuf tb;
                binit(&tb, told, sizeof(told));
                if (fd[0]) {
                    char en[48];
                    snprintf(en, sizeof(en), "%c%sEntry", toupper((unsigned char)mn[0]), mn + 1);
                    bputf(&tb, "type %s { key: Text; %s: %s; } let %sEntries: %s[] = []; loop key in keys(%s) { %sEntries = %sEntries + "
                               "[new %s { key: key, %s: %s[key].%s }]; } loop entry in %s(%sEntries, \"%s\") { let %s: Text = "
                               "entry.key; let %s: %s = %s[%s];",
                          en, fd, at, mn, en, mn, mn, mn, en, fd, mn, fd, desc ? "sorted_by_desc" : "sorted_by", mn, fd, kn, vn,
                          vat, mn, kn);
                } else
                    bputf(&tb, "loop %s in keys(%s) { let %s: %s = %s[%s];", kn, mn, vn, vat, mn, kn);
                if (tb.ok) {
                    tsSetVar(kn, "String");
                    tsSetVar(vn, vt);
                    saveRet[sp][0] = '\0';
                    saveOpt[sp] = false;
                    stk[sp++] = 'E';
                    bputn(&o, a_ls, (size_t)(ind - a_ls));
                    bputf(&o, "for (%s, %s) in &%s {", kn, vn, mn);
                    tsTell(l, 'T', told);
                    g_tsSpan[l] = fe;
                    for (int q = l + 1; q <= fe; q++) bput(&o, "\n");
                    l = fe;
                    continue;
                }
            }
            g_tkn = 0;
            if (!tsLexAt(sa, sb)) {
                bputn(&o, a_ls, (size_t)(a_le - a_ls));
                continue;
            }
        }
        g_tsEach = false;
        for (int q = sp - 1; q >= 0; q--) {
            if (stk[q] == 'E') g_tsEach = true;
            if (stk[q] == 'E' || stk[q] == 'F' || stk[q] == 'M') break;
        }
        bool head = false;
        if (d == 1 && kIs(g_tkn - 1, "{")) {
            /* a block's head, `if (c) {`, or an object literal, `return {` */
            int q = g_tkn - 2;
            head = q >= 0 && !(kIs(q, "=") || kIs(q, "(") || kIs(q, ",") || kIs(q, "[") || kIs(q, "return") ||
                               kIs(q, ":") || kIs(q, "?") || kIs(q, "??") || kIs(q, "||"));
            if (kIs(0, "type") && kIs(2, "=")) head = true;
            /* a `switch` is read whole, as an `if` chain */
            if (kIs(0, "switch")) head = false;
        }
        if (d > 0 && !head) {
            /* the lines to where its brackets close */
            SBuf jb;
            binit(&jb, joined, sizeof(joined));
            bputn(&jb, a, (size_t)(b - a));
            int m = l;
            while (d > 0 && m < nl && m - l < 60) {
                m++;
                TS_LINE(m, c, e);
                if (c >= e) continue;
                bput(&jb, " ");
                bputn(&jb, c, (size_t)(e - c));
                int save = g_tkn;
                g_tkn = 0;
                if (!tsLexAt(c, e)) {
                    d = -99;
                    break;
                }
                for (int k = 0; k < g_tkn; k++) d += kOpenT(k) ? 1 : kCloseT(k) ? -1 : 0;
                g_tkn = save;
            }
            if (d == 0 && jb.ok) {
                last = m;
                g_tkn = 0;
                const char *ja = joined, *je = joined + jb.u;
                if ((g_tss.self[0] && !tsThisSub(joined, joined + jb.u, &ja, &je)) || !tsLexAt(ja, je)) last = -1;
            } else
                last = -1;
            if (last < 0) {
                bputn(&o, a_ls, (size_t)(a_le - a_ls));
                continue;
            }
        }
        char line[SXL];
        SBuf lb;
        binit(&lb, line, sizeof(line));
        int k0 = kIs(0, "export") ? 1 : 0;
        bool ok = false;
        char kind = 0;
        if (head && (kIs(k0, "interface") || (kIs(k0, "type") && kIs(k0 + 2, "=")))) {
            for (int t = 0; t < g_tss.nty; t++)
                if (kIs(k0 + 1, g_tss.ty[t].name)) {
                    bputf(&lb, "struct %s {", g_tss.ty[t].name);
                    ok = true;
                }
            kind = 'I';
        } else if (kIs(k0, "function") && head) {
            char sr[48];
            snprintf(sr, sizeof(sr), "%s", g_tss.ret);
            bool so = g_tss.opt;
            ok = tsFnHead(k0, g_tkn - 1, &lb, false, NULL) && lb.ok;
            if (ok && sp < 128) {
                snprintf(saveRet[sp], sizeof(saveRet[0]), "%s", sr);
                saveOpt[sp] = so;
            }
            kind = 'F';
        } else if (!head && (kIs(k0, "interface") || (kIs(k0, "type") && kIs(k0 + 2, "="))) && kId(k0 + 1)) {
            /* `type Req = { method: string; ms: number };` on one line: Rust's one-line `struct` (a model tester's
               TypeScript series, walked ahead of round 1438) */
            int ob = kIs(k0, "interface") ? k0 + 2 : k0 + 3;
            int cb = kIs(ob, "{") ? kCloseOf(ob) : -1;
            bool known = false;
            for (int t = 0; t < g_tss.nty; t++)
                if (kIs(k0 + 1, g_tss.ty[t].name)) known = true;
            if (known && cb > ob + 1 && (cb == g_tkn - 1 || (kIs(cb + 1, ";") && cb + 2 == g_tkn))) {
                char tn[32];
                kText(k0 + 1, tn, sizeof(tn));
                bputf(&lb, "struct %s { ", tn);
                ok = true;
                for (int p = ob + 1; p < cb && ok;) {
                    int e = kTop(p, cb, ";");
                    if (e < 0) e = kTop(p, cb, ",");
                    if (e < 0) e = cb;
                    if (e > p) {
                        ok = tsField(p, e, -1, &lb, false);
                        bput(&lb, " ");
                    }
                    p = e + 1;
                }
                bput(&lb, "}");
                ok = ok && lb.ok;
            }
        } else if (kIs(0, "interface") || kIs(0, "type") || kIs(0, "class") || kIs(k0, "import")) {
            ok = false;
        } else {
            ok = tsStmts(0, g_tkn, &lb) && lb.ok;
            if (head || (g_tkn && kIs(g_tkn - 1, "{") && kCloseOf(g_tkn - 1) < 0)) kind = 'B';
            if (ok && kIs(0, "}") && sp) {
                sp--;
                if (stk[sp] == 'F' || stk[sp] == 'M') {
                    snprintf(g_tss.ret, sizeof(g_tss.ret), "%s", saveRet[sp]);
                    g_tss.opt = saveOpt[sp];
                }
                if (stk[sp] == 'M') g_tss.self[0] = '\0';
            }
        }
        if (kind && sp < 128) {
            if (kind != 'F') {
                saveRet[sp][0] = '\0';
                saveOpt[sp] = false;
            }
            stk[sp++] = kind;
        }
        bputn(&o, a_ls, (size_t)(ind - a_ls));
        if (ok) {
            bput(&o, line);
            /* a row type's line */
            for (int t = 0; t < g_tss.nty; t++)
                if (g_tss.ty[t].line == -1) g_tss.ty[t].line = l;
        } else {
            /* the line as it is, for the reader to fail on */
            bputn(&o, a, (size_t)(b - a));
            for (int t = 0; t < g_tss.nty; t++)
                if (g_tss.ty[t].line == -1) g_tss.ty[t].line = 0;
        }
        if (last > l) {
            g_tsSpan[l] = last;
            for (int m = l + 1; m <= last; m++) bput(&o, "\n");
            l = last;
        }
    }
    /* the row types, after the program, for the reader */
    for (int t = 0; t < g_tss.nty; t++) {
        TsTy *T = &g_tss.ty[t];
        if (T->line <= 0) continue;
        bputf(&o, "\nstruct %s {", T->name);
        for (int f = 0; f < T->nf; f++) bputf(&o, " %s: %s%s", T->fn[f], T->ft[f], f + 1 < T->nf ? "," : "");
        bput(&o, " }");
    }
#undef TS_LINE
    free(ls);
    if (!o.ok) {
        free(out);
        return NULL;
    }
    g_tsText = out;
    return out;
}

/* whether the program is TypeScript or JavaScript: `interface`, `function f(a: string)`, `console.log`, `===` */
static bool aetherLooksLikeTs(const char *src) {
    if (!src) return false;
    int strong = 0;
    for (const char *ls = src; *ls;) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *a = ls, *b = le;
        trim(&a, &b);
        ls = *le ? le + 1 : le;
        if (a >= b || startsWith(a, b, "//")) continue;
        /* a draft with Aether in it, `fn main() -> Void {`, is the expression hints' (js_hints.c) */
        if ((startsWord(a, b, "fn") && hasText(a, b, "->")) || startsWith(a, b, "fx {") ||
            (startsWord(a, b, "loop") && hasWord(a, b, "in")) || startsWord(a, b, "ret"))
            return false;
        /* other languages' */
        if (startsWord(a, b, "def") || startsWord(a, b, "func") || startsWord(a, b, "fun") || startsWord(a, b, "package") ||
            hasText(a, b, "println!") || hasText(a, b, "System.out") || hasText(a, b, "Console.") ||
            startsWith(a, b, "#include") || startsWord(a, b, "using") || hasText(a, b, ":=") ||
            hasText(a, b, "public static"))
            return false;
        if (hasText(a, b, "console.log(") || startsWord(a, b, "interface") || hasText(a, b, "=== ") ||
            hasText(a, b, "!== ") || hasText(a, b, "new Map<") || hasText(a, b, ": string") || hasText(a, b, ": number") ||
            hasText(a, b, "): void") || (startsWord(a, b, "function") && hasText(a, b, ") {")) ||
            (startsWord(a, b, "export") && hasWord(a, b, "function")))
            strong++;
    }
    return strong >= 3;
}


/* a word in told text, outside its strings, as another: `self_` as `self` */
static void tsWordBack(char *s, size_t n, const char *w, const char *by) {
    char out[SXL];
    SBuf ob;
    binit(&ob, out, sizeof(out));
    size_t wl = strlen(w);
    bool q = false, ch = false;
    for (const char *c = s; *c; c++) {
        if (*c == '"' && (c == s || c[-1] != '\\')) q = !q;
        if (!q && !strncmp(c, w, wl) && (c == s || !wordCh(c[-1])) && !wordCh(c[wl])) {
            bput(&ob, by);
            c += wl - 1;
            ch = true;
            continue;
        }
        bputn(&ob, c, 1);
    }
    if (ch && ob.ok) snprintf(s, n, "%s", out);
}

/* a method's call in told text, `Account__apply(accounts[name], kind, amount)`, as `accounts[name].apply(kind, amount)` */
static void tsCallsBack(char *s, size_t n) {
    for (int round = 0; round < 6; round++) {
        char out[SXL];
        SBuf ob;
        binit(&ob, out, sizeof(out));
        bool ch = false;
        const char *c = s;
        while (*c) {
            if (*c == '"') {
                const char *e = c + 1;
                while (*e && *e != '"') e += *e == '\\' && e[1] ? 2 : 1;
                if (*e) e++;
                bputn(&ob, c, (size_t)(e - c));
                c = e;
                continue;
            }
            const TsCls *hit = NULL;
            int mi = -1;
            size_t pl = 0;
            if (c == s || !wordCh(c[-1]))
                for (int k = 0; k < g_tss.ncls && !hit; k++)
                    for (int x = 0; x < g_tss.cls[k].nm; x++) {
                        char pre[80];
                        snprintf(pre, sizeof(pre), "%s__%s(", g_tss.cls[k].name, g_tss.cls[k].mn[x]);
                        if (!strncmp(c, pre, strlen(pre))) {
                            hit = &g_tss.cls[k];
                            mi = x;
                            pl = strlen(pre);
                            break;
                        }
                    }
            if (!hit) {
                bputn(&ob, c, 1);
                c++;
                continue;
            }
            const char *a0 = c + pl, *p = a0, *comma = NULL;
            int d = 0;
            bool simple = true;
            while (*p) {
                if (*p == '"') {
                    p++;
                    while (*p && *p != '"') p += *p == '\\' && p[1] ? 2 : 1;
                    if (*p) p++;
                    continue;
                }
                if (*p == '(' || *p == '[' || *p == '{') d++;
                else if (*p == ')' || *p == ']' || *p == '}') {
                    if (!d) break;
                    d--;
                } else if (!d && *p == ',' && !comma)
                    comma = p;
                else if (!d && *p == ' ' && !comma)
                    simple = false;
                p++;
            }
            if (*p != ')') return;
            const char *re = comma ? comma : p;
            bputf(&ob, simple ? "%.*s.%s(" : "(%.*s).%s(", (int)(re - a0), a0, hit->mn[mi]);
            if (comma) {
                const char *ra = comma + 1;
                while (*ra == ' ') ra++;
                bputn(&ob, ra, (size_t)(p - ra));
            }
            bput(&ob, ")");
            c = p + 1;
            ch = true;
        }
        if (!ch || !ob.ok) return;
        snprintf(s, n, "%s", out);
    }
}

/* TypeScript, after the reader: the row types told with their lines, a statement over lines told as one */
static void tsAfterPlan(SCx *cx) {
    int n0 = g_tsOrigN < cx->n ? g_tsOrigN : cx->n;
    int t = 0;
    for (int l = n0 + 1; l <= cx->n; l++) {
        SLine *L = &cx->L[l];
        while (t < g_tss.nty && g_tss.ty[t].line <= 0) t++;
        if (t < g_tss.nty && L->res == CS_R_OK && g_tss.ty[t].line <= n0) {
            SLine *T = &cx->L[g_tss.ty[t].line];
            if (T->res == CS_R_OK) {
                char tmp[SXL];
                int r = snprintf(tmp, sizeof(tmp), "%s %s", L->xl, T->xl);
                if (r > 0 && (size_t)r < sizeof(tmp)) memcpy(T->xl, tmp, (size_t)r + 1);
                else T->res = CS_R_FAIL;
            }
        }
        t++;
        L->res = CS_R_SAME;
    }
    for (int l = 1; l <= n0 && l < g_tsSpanN; l++) {
        int e = g_tsSpan[l];
        if (e <= l || e > n0) continue;
        cx->L[l].spanEnd = e;
        for (int k = l + 1; k <= e; k++) {
            cx->L[k].inSpan = l;
            cx->L[k].res = CS_R_SAME;
        }
    }
    /* the lines the rewrite told itself: a class's head, fields and constructor */
    for (int l = 1; l <= n0 && l < g_tsToldN; l++) {
        SLine *L = &cx->L[l];
        if (!g_tsTK[l]) continue;
        if (g_tsTK[l] == 'S') {
            L->res = CS_R_SAME;
            continue;
        }
        L->kind = CS_L_CODE;
        L->spanEnd = l < g_tsSpanN && g_tsSpan[l] > l ? g_tsSpan[l] : l;
        if (g_tsTK[l] == 'D') {
            L->res = CS_R_DEL;
            snprintf(L->why, sizeof(L->why), "%s", g_tsTold[l] ? g_tsTold[l] : "");
        } else {
            L->res = CS_R_OK;
            snprintf(L->xl, sizeof(L->xl), "%s", g_tsTold[l] ? g_tsTold[l] : "");
        }
    }
    /* a method is told inside its type: `fn Account__apply(self_: Account, kind: Text)` is `fn apply(kind: Text)`, and
       `self_.` is `self.` */
    for (int c = 0; c < g_tss.ncls; c++) {
        TsCls *C = &g_tss.cls[c];
        for (int l = C->l0; l <= C->l1 && l <= n0; l++) {
            SLine *L = &cx->L[l];
            if (L->res != CS_R_OK) continue;
            for (int x = 0; x < C->nm; x++) {
                if (C->ml[x] != l) continue;
                char pre[120], tmp[SXL];
                snprintf(pre, sizeof(pre), "fn %s__%s(self_: %s", C->name, C->mn[x], C->name);
                size_t pl = strlen(pre);
                if (strncmp(L->xl, pre, pl)) {
                    L->res = CS_R_FAIL;
                    continue;
                }
                const char *rest = L->xl + pl;
                if (!strncmp(rest, ", ", 2)) rest += 2;
                snprintf(tmp, sizeof(tmp), "fn %s(%s", C->mn[x], rest);
                snprintf(L->xl, sizeof(L->xl), "%s", tmp);
            }
            tsWordBack(L->xl, sizeof(L->xl), "self_", "self");
        }
    }
    if (g_tss.ncls)
        for (int l = 1; l <= n0; l++)
            if (cx->L[l].res == CS_R_OK) tsCallsBack(cx->L[l].xl, sizeof(cx->L[l].xl));
    /* a line the rewrite left blank: still TypeScript */
    for (int l = 1; l <= n0; l++) {
        SLine *L = &cx->L[l];
        if ((l < g_tsToldN && g_tsTK[l]) || L->kind == CS_L_CODE || L->inSpan || L->oa >= L->ob || startsWith(L->oa, L->ob, "//") ||
            startsWith(L->oa, L->ob, "/*") || startsWith(L->oa, L->ob, "*"))
            continue;
        L->kind = CS_L_CODE;
        L->spanEnd = l;
        L->res = CS_R_FAIL;
    }
}

/* ---- C++, read as Java ---- */

/* A hurried model with C++ habits (a model tester's C++ series, round 1406,
 * 2026-12-10) writes six `#include`s and `using namespace std;`, a `struct
 * Course { int count = 0; string top; int topScore = -1; };`, a `static
 * string trim(const string &s)` of `find_first_not_of` and `substr`, a
 * `static vector<string> split(const string &s, char sep)` of `stringstream`
 * and `getline`, `int main() {`, `vector<string> lines = { ... };` over
 * three lines, `map<string, Course> courses;`, `map<string, pair<int, int>>
 * students;`, `for (const auto &line : lines)`, `try { score =
 * stoi(trim(parts[2])); } catch (...) { ++skipped; continue; }`, `Course &c =
 * courses[course];`, `students[student].first += score;`, `student < c.top`,
 * `cout << fixed << setprecision(1);`, `for (const auto &[name, c] :
 * courses)` with its body on the next line, `cout << name << ": " << ... <<
 * "\n";` and `return 0;`. The build said only that `#include` is not Aether.
 * Its lines are written in Java's words, line for line, for the Java reader:
 * a `map` is a `TreeMap`, a `pair<int, int>` an `int[]`, a range `for` a
 * `for (var x : xs)`, `m[k]` a `get`, `stoi` `Integer.parseInt`, a `cout`
 * chain a `printf` whose `fixed` and `setprecision` give its `%.1f` (rounded
 * to even, as `format_float` is, not up as Java's). The lines the reader
 * cannot know are told here: the `#include`s go, `trim` and `split` are
 * Aether's own, `main` goes around the program, and `T &c = m[k];` makes the
 * entry first, as C++'s `[]` does: `if !has(m, k) { m[k] = new T {
 * topScore: -1 }; } let c: T = m[k];`. */
static PSCAL_THREAD_LOCAL char *g_cppText;
static PSCAL_THREAD_LOCAL char **g_cppPre; /* Aether put before what the reader tells line l: a map entry made first */
static PSCAL_THREAD_LOCAL int g_cppPreN;

static const char *const kCppIncWhy = "Aether's builtins need no `#include` or `using namespace`";
static const char *const kCppMainWhy = "Aether runs a program's lines from the top, with no `main` around them";
static const char *const kCppRetWhy = "Aether's program ends with its last line, with no status to return";
#define CP_FMT_WHY "Aether gives a number's decimals where it prints it, `format_float(x, %d)`, as the lines below do"

/* whether the program is C++ */
/* a whole C++ program: one of its `#include`s, and one more sign; a fragment without them keeps the
   line-by-line hints */
static bool aetherLooksLikeCpp(const char *src) {
    if (!src) return false;
    int strong = 0;
    bool included = false;
    for (const char *ls = src; *ls;) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *a = ls, *b = le;
        trim(&a, &b);
        ls = *le ? le + 1 : le;
        if (a >= b || startsWith(a, b, "//")) continue;
        static const char *const inc[] = { "#include <iostream>", "#include <vector>", "#include <map>",
                                           "#include <string>", "#include <sstream>", "#include <unordered_map>",
                                           "#include <algorithm>", "#include <iomanip>", "#include <set>",
                                           "#include <bits/stdc++.h>", NULL };
        bool hit = false;
        for (int i = 0; inc[i] && !hit; i++)
            if (startsWith(a, b, inc[i])) hit = true;
        if (hit) strong++, included = true;
        else if (startsWith(a, b, "using namespace std")) strong += 2;
        else if (hasText(a, b, "std::") || hasText(a, b, "cout <<") || hasText(a, b, "cout<<") ||
                 hasText(a, b, "vector<") || hasText(a, b, ".push_back(") || hasText(a, b, "stoi("))
            strong++;
    }
    return included && strong >= 2;
}

/* tokens of one line */
typedef struct {
    const char *a;
    int n;
    char k; /* i a name, n a number, s a string, c a char, p punctuation */
} CpTok;

#define CP_MAXT 400
static PSCAL_THREAD_LOCAL CpTok g_cpt[CP_MAXT + 1];
static PSCAL_THREAD_LOCAL int g_cpn;

static bool cpLex(const char *a, const char *b) {
    g_cpn = 0;
    const char *c = a;
    while (c < b) {
        if (isspace((unsigned char)*c)) {
            c++;
            continue;
        }
        if (g_cpn >= CP_MAXT) return false;
        CpTok *t = &g_cpt[g_cpn++];
        t->a = c;
        if (identStart(*c)) {
            while (c < b && wordCh(*c)) c++;
            t->k = 'i';
        } else if (isdigit((unsigned char)*c) || (*c == '.' && c + 1 < b && isdigit((unsigned char)c[1]))) {
            while (c < b && (isalnum((unsigned char)*c) || *c == '.' ||
                             ((*c == '+' || *c == '-') && (c[-1] == 'e' || c[-1] == 'E'))))
                c++;
            t->k = 'n';
        } else if (*c == '"' || *c == '\'') {
            char q = *c++;
            while (c < b && *c != q) {
                if (*c == '\\' && c + 1 < b) c++;
                c++;
            }
            if (c >= b) return false;
            c++;
            t->k = q == '"' ? 's' : 'c';
        } else {
            /* no `>>`: it closes two templates, `map<string, pair<int, int>>` */
            static const char *const ops[] = { "...", "::", "->", "++", "--", "<<", "<=", ">=", "==", "!=", "&&", "||",
                                               "+=", "-=", "*=", "/=", "%=", NULL };
            int len = 1;
            for (int i = 0; ops[i]; i++) {
                size_t ol = strlen(ops[i]);
                if ((size_t)(b - c) >= ol && !strncmp(c, ops[i], ol)) {
                    len = (int)ol;
                    break;
                }
            }
            c += len;
            t->k = 'p';
        }
        t->n = (int)(c - t->a);
    }
    g_cpt[g_cpn].a = b;
    g_cpt[g_cpn].n = 0;
    g_cpt[g_cpn].k = 0;
    return true;
}

static bool cpIs(int i, const char *w) {
    if (i < 0 || i >= g_cpn) return false;
    size_t n = strlen(w);
    return (size_t)g_cpt[i].n == n && !strncmp(g_cpt[i].a, w, n);
}

/* the token matching the bracket at i, or -1 */
static int cpClose(int i) {
    char o = g_cpt[i].a[0], c = o == '(' ? ')' : o == '[' ? ']' : '}';
    int d = 0;
    for (int k = i; k < g_cpn; k++) {
        if (g_cpt[k].k != 'p' || g_cpt[k].n != 1) continue;
        if (g_cpt[k].a[0] == o) d++;
        else if (g_cpt[k].a[0] == c && --d == 0) return k;
    }
    return -1;
}

/* the first token after a leading `std::`: 2, else 0 */
static int cpStd0(void) { return cpIs(0, "std") && cpIs(1, "::") ? 2 : 0; }

/* what the program declares: its records, names and helpers */
typedef struct {
    char name[32];
    char ty[96]; /* the C++ type, without `const`, `std::`, `&` or spaces: `map<string,Course>` */
} CpVar;

typedef struct {
    char name[32];
    int nf;
    char fn[16][32];
    char ft[16][48];
    char fd[16][48]; /* a field's initializer, or "" */
    bool pair;       /* a `pair` the program made a record of: its `first` and `second` are fields 0 and 1 */
} CpStruct;

typedef struct {
    CpVar v[160];
    int nv;
    CpStruct st[8];
    int ns;
    char hn[8][32]; /* a helper that Aether's own builtin does */
    char hk[8];     /* t `trim`, s `split` */
    int nh;
    char fnn[24][32]; /* the program's other functions, and the type they give */
    char fnr[24][48];
    int nfn;
    int prec; /* `fixed` and `setprecision(n)` on `cout`: n, else -1 */
    char guard[160]; /* the map entry the line before made */
    /* a `vector<pair<K, V>> rows(m.begin(), m.end());`: a record type of Aether's, `Row`, whose fields the
       `[name, total]` of a loop over it names; the Java gets the record on the blank line after the `#include`s */
    char rowVar[32], rowTy[16], rowMap[32];
    int rowL, rowHost;
    /* `while (getline(ss, field, ';'))`: the stream, the name each piece gets and the loop's line */
    char glS[4][32], glV[4][32];
    int glL[4], ngl;
    bool glW[4]; /* `while (in >> tok)`: the words of the stream's text, not pieces at a separator */
    bool left;   /* `left` on `cout`: a `setw` pads after, not before */
    /* `istringstream ss(line);`: the stream and the text it reads, in Java */
    char ssN[4][32], ssJ[4][200];
    int nss;
} CpSt;

static PSCAL_THREAD_LOCAL CpSt g_cps;

static int cpStructIdx(const char *a, int n) {
    for (int i = 0; i < g_cps.ns; i++)
        if ((int)strlen(g_cps.st[i].name) == n && !strncmp(g_cps.st[i].name, a, (size_t)n)) return i;
    return -1;
}

static void cpVarSet(const char *a, int n, const char *ty) {
    if (n <= 0 || n >= 32) return;
    if (g_cps.nv == 160) {
        memmove(&g_cps.v[0], &g_cps.v[1], sizeof(CpVar) * 159);
        g_cps.nv = 159;
    }
    CpVar *v = &g_cps.v[g_cps.nv++];
    snprintf(v->name, sizeof(v->name), "%.*s", n, a);
    snprintf(v->ty, sizeof(v->ty), "%s", ty);
}

/* the latest declaration of a name before this line */
static const char *cpVarTy(const char *a, int n) {
    for (int i = g_cps.nv - 1; i >= 0; i--)
        if ((int)strlen(g_cps.v[i].name) == n && !strncmp(g_cps.v[i].name, a, (size_t)n)) return g_cps.v[i].ty;
    return NULL;
}

static int cpHelper(const char *a, int n) {
    for (int i = 0; i < g_cps.nh; i++)
        if ((int)strlen(g_cps.hn[i]) == n && !strncmp(g_cps.hn[i], a, (size_t)n)) return i;
    return -1;
}

static const char *cpFnTy(const char *a, int n) {
    for (int i = 0; i < g_cps.nfn; i++)
        if ((int)strlen(g_cps.fnn[i]) == n && !strncmp(g_cps.fnn[i], a, (size_t)n)) return g_cps.fnr[i];
    return NULL;
}

static bool cpIsTypeWord(int i) {
    static const char *const tn[] = { "int",  "long",   "short", "double", "float",         "bool",
                                      "char", "string", "auto",  "void",   "size_t",        "vector",
                                      "map",  "set",    "pair",  "unsigned", "unordered_map", "unordered_set",
                                      NULL };
    if (cpIs(i, "std") && cpIs(i + 1, "::")) i += 2;
    for (int k = 0; tn[k]; k++)
        if (cpIs(i, tn[k])) return true;
    return i < g_cpn && g_cpt[i].k == 'i' && cpStructIdx(g_cpt[i].a, g_cpt[i].n) >= 0;
}

/* a C++ type at token i: the token after it and the type in out, or -1 */
static int cpType(int i, char *out, size_t n) {
    SBuf o;
    binit(&o, out, n);
    while (cpIs(i, "const") || cpIs(i, "static") || cpIs(i, "inline")) i++;
    if (cpIs(i, "std") && cpIs(i + 1, "::")) i += 2;
    if (!cpIsTypeWord(i)) return -1;
    if (cpIs(i, "unsigned")) {
        i++;
        if (!cpIs(i, "int") && !cpIs(i, "long")) {
            bput(&o, "int");
            goto args;
        }
    }
    if (cpIs(i, "long") && cpIs(i + 1, "long")) i++;
    bputn(&o, g_cpt[i].a, (size_t)g_cpt[i].n);
    i++;
args:
    if (cpIs(i, "<")) {
        bput(&o, "<");
        i++;
        for (;;) {
            char sub[96];
            int e = cpType(i, sub, sizeof(sub));
            if (e < 0) return -1;
            bput(&o, sub);
            i = e;
            if (cpIs(i, ",")) {
                bput(&o, ",");
                i++;
                continue;
            }
            if (cpIs(i, ">")) {
                bput(&o, ">");
                i++;
                break;
            }
            return -1;
        }
    }
    while (cpIs(i, "const")) i++;
    return o.ok ? i : -1;
}

/* a type's name and its arguments: `map<string,Course>` is map, string and Course */
static int cpTypeArgs(const char *t, char *name, size_t nn, char args[][96], int max) {
    const char *lt = strchr(t, '<');
    snprintf(name, nn, "%.*s", (int)(lt ? lt - t : (long)strlen(t)), t);
    if (!lt) return 0;
    int na = 0, d = 0;
    const char *s = lt + 1;
    for (const char *c = lt + 1; *c; c++) {
        if (*c == '<') d++;
        else if (*c == '>' && d > 0) d--;
        else if ((*c == ',' && d == 0) || (*c == '>' && d == 0)) {
            if (na < max) snprintf(args[na++], 96, "%.*s", (int)(c - s), s);
            s = c + 1;
            if (*c == '>') break;
        }
    }
    return na;
}

static bool cpIntTy(const char *t) {
    return !strcmp(t, "int") || !strcmp(t, "long") || !strcmp(t, "short") || !strcmp(t, "size_t");
}

static bool cpRealTy(const char *t) { return !strcmp(t, "double") || !strcmp(t, "float"); }

/* a C++ type in Java's words; boxed for a generic's argument */
static bool cpJava(const char *t, bool boxed, char *out, size_t n) {
    char name[48], args[4][96];
    int na = cpTypeArgs(t, name, sizeof(name), args, 4);
    char j0[96], j1[96];
    if (!strcmp(name, "int") || !strcmp(name, "short") || !strcmp(name, "size_t"))
        snprintf(out, n, "%s", boxed ? "Integer" : "int");
    else if (!strcmp(name, "long")) snprintf(out, n, "%s", boxed ? "Long" : "long");
    else if (cpRealTy(name)) snprintf(out, n, "%s", boxed ? "Double" : "double");
    else if (!strcmp(name, "bool")) snprintf(out, n, "%s", boxed ? "Boolean" : "boolean");
    else if (!strcmp(name, "string")) snprintf(out, n, "String");
    else if (!strcmp(name, "auto")) snprintf(out, n, "var");
    else if (!strcmp(name, "vector") && na == 1 && cpJava(args[0], true, j0, sizeof(j0)))
        snprintf(out, n, "List<%s>", j0);
    else if ((!strcmp(name, "set") || !strcmp(name, "unordered_set")) && na == 1 && cpJava(args[0], true, j0, sizeof(j0)))
        snprintf(out, n, "%s<%s>", name[0] == 's' ? "TreeSet" : "HashSet", j0);
    else if ((!strcmp(name, "map") || !strcmp(name, "unordered_map")) && na == 2 &&
             cpJava(args[0], true, j0, sizeof(j0)) && cpJava(args[1], true, j1, sizeof(j1)))
        snprintf(out, n, "%s<%s, %s>", name[0] == 'm' ? "TreeMap" : "HashMap", j0, j1);
    else if (!strcmp(name, "pair") && na == 2 && cpIntTy(args[0]) && cpIntTy(args[1]))
        snprintf(out, n, "int[]");
    else if (!strcmp(name, "pair") && na == 2 && (cpIntTy(args[0]) || cpRealTy(args[0])) &&
             (cpIntTy(args[1]) || cpRealTy(args[1])))
        snprintf(out, n, "double[]");
    else if (cpStructIdx(name, (int)strlen(name)) >= 0 && !na)
        snprintf(out, n, "%s", name);
    else
        return false;
    return true;
}

/* what a variable of a type starts as, in Java, when C++ gives it none */
static const char *cpJavaZero(const char *t, char *out, size_t n) {
    char name[48], args[4][96];
    cpTypeArgs(t, name, sizeof(name), args, 4);
    if (!strcmp(name, "string")) snprintf(out, n, "\"\"");
    else if (!strcmp(name, "vector")) snprintf(out, n, "new ArrayList<>()");
    else if (!strcmp(name, "map")) snprintf(out, n, "new TreeMap<>()");
    else if (!strcmp(name, "unordered_map")) snprintf(out, n, "new HashMap<>()");
    else if (!strcmp(name, "set")) snprintf(out, n, "new TreeSet<>()");
    else if (!strcmp(name, "unordered_set")) snprintf(out, n, "new HashSet<>()");
    else if (!strcmp(name, "pair")) snprintf(out, n, "new %s[2]", cpIntTy(args[0]) && cpIntTy(args[1]) ? "int" : "double");
    else if (cpStructIdx(name, (int)strlen(name)) >= 0) snprintf(out, n, "new %s()", name);
    else return NULL;
    return out;
}

/* the element a type holds: a vector's, a map's value; a pair's first or second */
static bool cpElem(const char *t, int which, char *out, size_t n) {
    char name[48], args[4][96];
    int na = cpTypeArgs(t, name, sizeof(name), args, 4);
    if (!strcmp(name, "vector") && na == 1 && !which) snprintf(out, n, "%s", args[0]);
    else if ((!strcmp(name, "map") || !strcmp(name, "unordered_map")) && na == 2 && which < 2)
        snprintf(out, n, "%s", args[which ? 0 : 1]);
    else if (!strcmp(name, "pair") && na == 2 && which >= 2) snprintf(out, n, "%s", args[which - 2]);
    else if (!strcmp(name, "string") && !which) snprintf(out, n, "char");
    else return false;
    return true;
}

static bool cpIsMapTy(const char *t) { return t && (!strncmp(t, "map<", 4) || !strncmp(t, "unordered_map<", 14)); }

static const char *cpFieldTy(const char *st, const char *a, int n) {
    int s = cpStructIdx(st, (int)strlen(st));
    if (s < 0) return NULL;
    CpStruct *S = &g_cps.st[s];
    for (int f = 0; f < S->nf; f++)
        if ((int)strlen(S->fn[f]) == n && !strncmp(S->fn[f], a, (size_t)n)) return S->ft[f];
    return NULL;
}

/* the type of the chain of names, fields and indexes at i: its end, and the type ("" unknown) */
static int cpChain(int i, int j, char *ty, size_t n) {
    ty[0] = '\0';
    if (i >= j || g_cpt[i].k != 'i') return i;
    const char *t = cpVarTy(g_cpt[i].a, g_cpt[i].n);
    snprintf(ty, n, "%s", t ? t : "");
    i++;
    while (i < j) {
        if (cpIs(i, ".") && i + 1 < j && g_cpt[i + 1].k == 'i' && !cpIs(i + 2, "(")) {
            char nt[96] = "";
            if (cpIs(i + 1, "first") || cpIs(i + 1, "second")) {
                if (!cpElem(ty, cpIs(i + 1, "first") ? 2 : 3, nt, sizeof(nt))) nt[0] = '\0';
            } else {
                const char *f = ty[0] ? cpFieldTy(ty, g_cpt[i + 1].a, g_cpt[i + 1].n) : NULL;
                if (f) snprintf(nt, sizeof(nt), "%s", f);
            }
            snprintf(ty, n, "%s", nt);
            i += 2;
        } else if (cpIs(i, "[")) {
            int c = cpClose(i);
            if (c < 0 || c >= j) break;
            char nt[96] = "";
            if (!cpElem(ty, 0, nt, sizeof(nt))) nt[0] = '\0';
            snprintf(ty, n, "%s", nt);
            i = c + 1;
        } else if (cpIs(i, ".") && (cpIs(i + 1, "size") || cpIs(i + 1, "length")) && cpIs(i + 2, "(") && cpIs(i + 3, ")")) {
            snprintf(ty, n, "int");
            i += 4;
        } else
            break;
    }
    return i;
}

/* whether tokens i..j are a Real */
static bool cpIsReal(int i, int j) {
    for (int k = i; k < j; k++) {
        if (cpIs(k, "double") || cpIs(k, "float") || cpIs(k, "stod") || cpIs(k, "stof")) return true;
        if (g_cpt[k].k == 'n' && (memchr(g_cpt[k].a, '.', (size_t)g_cpt[k].n) || memchr(g_cpt[k].a, 'e', (size_t)g_cpt[k].n)))
            return true;
        if (g_cpt[k].k == 'i' && (k == i || !cpIs(k - 1, "."))) {
            char ty[96];
            int e = cpChain(k, j, ty, sizeof(ty));
            if (cpRealTy(ty)) return true;
            const char *fr = cpIs(k + 1, "(") ? cpFnTy(g_cpt[k].a, g_cpt[k].n) : NULL;
            if (fr && cpRealTy(fr)) return true;
            if (e > k + 1) k = e - 1;
        }
    }
    return false;
}

/* the default a C++ value is in Aether: a record's fields that start other than at zero */
static bool cpAetherNew(const char *t, char *out, size_t n) {
    char name[48], args[4][96];
    int na = cpTypeArgs(t, name, sizeof(name), args, 4);
    if (!strcmp(name, "pair") && na == 2) {
        snprintf(out, n, "%s", cpIntTy(args[0]) && cpIntTy(args[1]) ? "[0, 0]" : "[0.0, 0.0]");
        return true;
    }
    int s = cpStructIdx(name, (int)strlen(name));
    if (s < 0 || na) return false;
    CpStruct *S = &g_cps.st[s];
    SBuf o;
    binit(&o, out, n);
    bputf(&o, "new %s {", S->name);
    int k = 0;
    for (int f = 0; f < S->nf; f++) {
        const char *d = S->fd[f];
        if (!d[0] || !strcmp(d, "0") || !strcmp(d, "0.0") || !strcmp(d, "\"\"") || !strcmp(d, "false")) continue;
        bool real = cpRealTy(S->ft[f]);
        bool num = true;
        for (const char *c = *d == '-' ? d + 1 : d; *c; c++)
            if (!isdigit((unsigned char)*c) && *c != '.') num = false;
        if (num && real && !strchr(d, '.')) bputf(&o, "%s %s: %s.0", k++ ? "," : "", S->fn[f], d);
        else if (num || *d == '"' || !strcmp(d, "true")) bputf(&o, "%s %s: %s", k++ ? "," : "", S->fn[f], d);
        else return false;
    }
    bput(&o, k ? " }" : "}");
    return o.ok;
}

/* tokens i..j in Java's words */
static bool cpExpr(int i, int j, SBuf *o);

/* a token's text, spaced from the one before it */
static void cpPut(SBuf *o, const char *s, size_t n) {
    if (!n) return;
    if (o->u) {
        char p = o->s[o->u - 1], c = s[0];
        bool pw = wordCh(p) || p == '"' || p == '\'' || p == ')' || p == ']';
        /* `if (`, not `if(`: a keyword before a parenthesis */
        size_t w = o->u;
        while (w > 0 && wordCh(o->s[w - 1])) w--;
        const char *pv = o->s + w;
        bool kw = !strcmp(pv, "if") || !strcmp(pv, "for") || !strcmp(pv, "while") || !strcmp(pv, "switch") ||
                  !strcmp(pv, "catch") || !strcmp(pv, "return");
        bool tight = p == ' ' || p == '(' || p == '[' || p == '.' || p == '!' || c == ',' || c == ';' || c == ')' ||
                     c == ']' || c == '.' || (c == '(' && !kw && (wordCh(p) || p == ']' || p == '>')) || (c == '[' && pw) ||
                     ((c == '+' || c == '-') && n == 2 && s[1] == c && pw);
        if (!tight) bputn(o, " ", 1);
    }
    bputn(o, s, n);
}

static void cpPutS(SBuf *o, const char *s) { cpPut(o, s, strlen(s)); }

/* `trim(x)` and `split(s, ',')`, a helper Aether's builtins do, as Java's methods */
static bool cpHelperCall(int i, int j, SBuf *o, int *next) {
    int h = cpHelper(g_cpt[i].a, g_cpt[i].n);
    if (h < 0 || !cpIs(i + 1, "(")) return false;
    int c = cpClose(i + 1);
    if (c < 0 || c >= j) return false;
    if (g_cps.hk[h] == 't') {
        char ty[96];
        bool simple = cpChain(i + 2, c, ty, sizeof(ty)) == c;
        if (!simple) cpPutS(o, "(");
        if (!cpExpr(i + 2, c, o)) return false;
        if (!simple) cpPutS(o, ")");
        cpPutS(o, ".trim()");
    } else {
        int comma = -1;
        for (int k = i + 2, d = 0; k < c; k++) {
            if (cpIs(k, "(") || cpIs(k, "[")) d++;
            else if (cpIs(k, ")") || cpIs(k, "]")) d--;
            else if (cpIs(k, ",") && !d) comma = k;
        }
        if (comma < 0 || comma + 2 != c || (g_cpt[comma + 1].k != 'c' && g_cpt[comma + 1].k != 's')) return false;
        char ty[96];
        bool simple = cpChain(i + 2, comma, ty, sizeof(ty)) == comma;
        if (!simple) cpPutS(o, "(");
        if (!cpExpr(i + 2, comma, o)) return false;
        if (!simple) cpPutS(o, ")");
        const CpTok *s = &g_cpt[comma + 1];
        char sep[16];
        snprintf(sep, sizeof(sep), "%.*s", s->n - 2, s->a + 1);
        if (!sep[0] || strlen(sep) > 2) return false;
        bput(o, ".split(\"");
        if (!sep[1] && strchr(".|*+?()[]{}^$", sep[0])) bput(o, "\\\\");
        bput(o, sep);
        bput(o, "\")");
    }
    *next = c + 1;
    return true;
}

static int cpRange(int k);

static bool cpExpr(int i, int j, SBuf *o) {
    for (int k = i; k < j;) {
        const CpTok *t = &g_cpt[k];
        {
            /* `*min_element(v.begin(), v.end())` of a list of numbers is Aether's `min_of(v)`, `*max_element` its
               `max_of(v)`, and `accumulate(v.begin(), v.end(), 0.0)` its `sum(v)`: with a start of 0 of the list's own
               kind, as C++ sums in the start's (a model tester's C++ series, walked ahead of round 1454) */
            int q = k;
            bool deref = cpIs(q, "*") && (q == i || cpIs(q - 1, "return") ||
                                          (g_cpt[q - 1].k == 'p' && !cpIs(q - 1, ")") && !cpIs(q - 1, "]")));
            if (deref) q++;
            if (cpIs(q, "std") && cpIs(q + 1, "::")) q += 2;
            bool mn = cpIs(q, "min_element"), mx = cpIs(q, "max_element"), ac = cpIs(q, "accumulate");
            int v = ((mn || mx) == deref) && (mn || mx || ac) && cpIs(q + 1, "(") ? cpRange(q + 2) : -1;
            const char *vt = v > 0 ? cpVarTy(g_cpt[v].a, g_cpt[v].n) : NULL;
            char el[96] = "";
            if (vt && !strncmp(vt, "vector<", 7) && cpElem(vt, 0, el, sizeof(el)) && (cpIntTy(el) || cpRealTy(el))) {
                int c = -1;
                if (!ac && cpIs(v + 11, ")")) c = v + 11;
                else if (ac && cpIs(v + 11, ",") && g_cpt[v + 12].k == 'n' && cpIs(v + 13, ")")) {
                    const CpTok *z = &g_cpt[v + 12];
                    bool zr = (z->n == 3 && !strncmp(z->a, "0.0", 3)) || (z->n == 2 && !strncmp(z->a, "0.", 2));
                    bool zi = z->n == 1 && z->a[0] == '0';
                    if (cpRealTy(el) ? zr : zi) c = v + 13;
                }
                if (c > 0 && c < j) {
                    bputf(o, "%s(%.*s)", ac ? "sum" : mn ? "min_of" : "max_of", g_cpt[v].n, g_cpt[v].a);
                    k = c + 1;
                    continue;
                }
            }
        }
        if (cpIs(k, "std") && cpIs(k + 1, "::")) {
            k += 2;
            continue;
        }
        {
            /* `isalpha(static_cast<unsigned char>(c))` is Aether's `is_alpha(c)`, `tolower(...)` its `lower(c)`: on a
               one-character Text (a model tester's C++ series, walked ahead of round 1456) */
            static const char *const cc[][2] = { { "isalpha", "is_alpha" }, { "isdigit", "is_digit" },
                                                 { "isspace", "is_space" }, { "isalnum", "is_alnum" },
                                                 { "isupper", "is_upper" }, { "islower", "is_lower" },
                                                 { "tolower", "lower" },    { "toupper", "upper" },
                                                 { NULL, NULL } };
            int ci = -1;
            for (int x = 0; t->k == 'i' && cc[x][0]; x++)
                if (cpIs(k, cc[x][0])) ci = x;
            if (ci >= 0 && cpIs(k + 1, "(") && (k == i || !cpIs(k - 1, ".")) && !cpVarTy(t->a, t->n) && !cpFnTy(t->a, t->n)) {
                int c = cpClose(k + 1), a0 = k + 2;
                if (cpIs(a0, "static_cast") && cpIs(a0 + 1, "<") && cpIs(a0 + 2, "unsigned") && cpIs(a0 + 3, "char") &&
                    cpIs(a0 + 4, ">") && cpIs(a0 + 5, "(") && cpClose(a0 + 5) == c - 1)
                    a0 += 6;
                else if (cpIs(a0, "(") && cpIs(a0 + 1, "unsigned") && cpIs(a0 + 2, "char") && cpIs(a0 + 3, ")"))
                    a0 += 4;
                int a1 = a0 + 1;
                const char *vt = g_cpt[a0].k == 'i' ? cpVarTy(g_cpt[a0].a, g_cpt[a0].n) : NULL;
                if (c > 0 && c < j && (a1 == c || a1 == c - 1) && vt && !strcmp(vt, "char")) {
                    bputf(o, "%s(%.*s)", cc[ci][1], g_cpt[a0].n, g_cpt[a0].a);
                    k = c + 1;
                    continue;
                }
            }
        }
        if ((cpIs(k, "min") || cpIs(k, "max")) && cpIs(k + 1, "<") && (k == i || !cpIs(k - 1, ".")) && !cpVarTy(t->a, t->n)) {
            /* `min<size_t>(3, v.size())`: the type said, Java's `Math.min` (a model tester's C++ series, walked ahead of round 1456) */
            char ty[96];
            int e = cpType(k + 2, ty, sizeof(ty));
            if (e > 0 && cpIs(e, ">") && cpIs(e + 1, "(") && (cpIntTy(ty) || cpRealTy(ty))) {
                bputf(o, "Math.%.*s", t->n, t->a);
                k = e + 1;
                continue;
            }
        }
        if (cpIs(k, "count_if") && cpIs(k + 1, "(") && (k == i || !cpIs(k - 1, "."))) {
            /* `count_if(v.begin(), v.end(), [](const auto& p) { return p.second == 1; })`: the items it holds for, in
               Java's words (a model tester's C++ series, walked ahead of round 1456) */
            int v = cpRange(k + 2), c = cpClose(k + 1);
            const char *vt = v > 0 ? cpVarTy(g_cpt[v].a, g_cpt[v].n) : NULL;
            char el[96] = "";
            int lb = v + 12;
            if (!vt || strncmp(vt, "vector<", 7) || !cpElem(vt, 0, el, sizeof(el)) || !cpIs(v + 11, ",") || !cpIs(lb, "[") ||
                !cpIs(lb + 1, "]") || !cpIs(lb + 2, "(") || c < 0 || c >= j)
                return false;
            int pc = cpClose(lb + 2);
            if (pc < 0 || g_cpt[pc - 1].k != 'i' || !cpIs(pc + 1, "{") || !cpIs(pc + 2, "return") || cpClose(pc + 1) != c - 1 ||
                !cpIs(c - 2, ";"))
                return false;
            for (int x = lb + 3; x < pc - 1; x++)
                if (cpIs(x, ",")) return false;
            const CpTok *P = &g_cpt[pc - 1];
            cpVarSet(P->a, P->n, el);
            bputf(o, "(int) %.*s.stream().filter(%.*s -> ", g_cpt[v].n, g_cpt[v].a, P->n, P->a);
            if (!cpExpr(pc + 3, c - 2, o)) return false;
            bput(o, ").count()");
            k = c + 1;
            continue;
        }
        if (t->k == 'i' && cpHelperCall(k, j, o, &k)) continue;
        /* a minus before a number: `-1` */
        if (cpIs(k, "-") && k + 1 < j && g_cpt[k + 1].k == 'n' &&
            (k == i || cpIs(k - 1, "return") || (g_cpt[k - 1].k == 'p' && !cpIs(k - 1, ")") && !cpIs(k - 1, "]")))) {
            char nb[64];
            snprintf(nb, sizeof(nb), "-%.*s", g_cpt[k + 1].n, g_cpt[k + 1].a);
            cpPutS(o, nb);
            k += 2;
            continue;
        }
        if (cpIs(k, "string") && cpIs(k + 1, "::") && cpIs(k + 2, "npos")) {
            cpPutS(o, "-1");
            k += 3;
            continue;
        }
        /* `max(a, b)` and the like are Java's `Math.max` */
        if (t->k == 'i' && cpIs(k + 1, "(") && (k == i || !cpIs(k - 1, ".")) && !cpVarTy(t->a, t->n) &&
            !cpFnTy(t->a, t->n) &&
            (cpIs(k, "abs") || cpIs(k, "fabs") || cpIs(k, "max") || cpIs(k, "min") || cpIs(k, "sqrt") || cpIs(k, "pow") ||
             cpIs(k, "floor") || cpIs(k, "ceil") || cpIs(k, "round"))) {
            char mb[32];
            snprintf(mb, sizeof(mb), "Math.%.*s", cpIs(k, "fabs") ? 3 : t->n, cpIs(k, "fabs") ? "abs" : t->a);
            cpPutS(o, mb);
            k++;
            continue;
        }
        if (cpIs(k, "nullptr") || cpIs(k, "NULL")) {
            cpPutS(o, "null");
            k++;
            continue;
        }
        if ((cpIs(k, "stoi") || cpIs(k, "stol") || cpIs(k, "stoll") || cpIs(k, "stod") || cpIs(k, "stof")) &&
            cpIs(k + 1, "(")) {
            cpPutS(o, cpIs(k, "stoi") ? "Integer.parseInt" : cpIs(k, "stol") || cpIs(k, "stoll") ? "Long.parseLong"
                                                                                                    : "Double.parseDouble");
            k++;
            continue;
        }
        if (cpIs(k, "to_string") && cpIs(k + 1, "(")) {
            cpPutS(o, "String.valueOf");
            k++;
            continue;
        }
        if (cpIs(k, "static_cast") && cpIs(k + 1, "<")) {
            char ty[96], jt[96];
            int e = cpType(k + 2, ty, sizeof(ty));
            if (e < 0 || !cpIs(e, ">") || !cpIs(e + 1, "(") || !cpJava(ty, false, jt, sizeof(jt))) return false;
            cpPutS(o, "(");
            cpPutS(o, jt);
            cpPutS(o, ")");
            k = e + 1;
            continue;
        }
        if (cpIs(k, "catch") && cpIs(k + 1, "(")) {
            int c = cpClose(k + 1);
            if (c < 0) return false;
            cpPutS(o, "catch (Exception e)");
            k = c + 1;
            continue;
        }
        /* `++x;` at a statement's start is `x++;` */
        if ((cpIs(k, "++") || cpIs(k, "--")) && (k == i || cpIs(k - 1, "{") || cpIs(k - 1, ";")) && k + 1 < j &&
            g_cpt[k + 1].k == 'i') {
            int e = k + 2;
            while (e < j && ((cpIs(e, ".") && g_cpt[e + 1].k == 'i') || g_cpt[e].k == 'i')) e++;
            if (cpIs(e, ";") || e == j || (cpIs(e, ")") && cpIs(k - 1, ";"))) {
                if (!cpExpr(k + 1, e, o)) return false;
                cpPutS(o, cpIs(k, "++") ? "++" : "--");
                k = e;
                continue;
            }
        }
        if (t->k == 'i' && (k == i || !cpIs(k - 1, "."))) {
            char ty[96];
            int e = cpChain(k, j, ty, sizeof(ty));
            /* a comparison of texts: `a < b` is `a.compareTo(b) < 0` */
            if (e > k && e < j && (cpIs(e, "<") || cpIs(e, ">") || cpIs(e, "<=") || cpIs(e, ">="))) {
                char rt[96];
                int re = cpChain(e + 1, j, rt, sizeof(rt));
                if (re > e + 1 && (!strcmp(ty, "string") || !strcmp(rt, "string")) &&
                    (re == j || !cpIs(re, "(")) && (cpIs(re, ")") || cpIs(re, "&&") || cpIs(re, "||") || cpIs(re, ";") ||
                                                    cpIs(re, "?") || re == j)) {
                    SBuf l;
                    char lb[400];
                    binit(&l, lb, sizeof(lb));
                    if (!cpExpr(k, e, &l)) return false;
                    cpPutS(o, lb);
                    bput(o, ".compareTo(");
                    binit(&l, lb, sizeof(lb));
                    if (!cpExpr(e + 1, re, &l)) return false;
                    bput(o, lb);
                    bput(o, ")");
                    cpPut(o, g_cpt[e].a, (size_t)g_cpt[e].n);
                    cpPutS(o, "0");
                    k = re;
                    continue;
                }
            }
            /* `top->first` of `max_element` over a map is its key, `top->second` the map's value there */
            const char *it = cpVarTy(t->a, t->n);
            if (it && !strncmp(it, "iter:", 5) && cpIs(k + 1, "->") && (cpIs(k + 2, "first") || cpIs(k + 2, "second"))) {
                char ib[200];
                if (cpIs(k + 2, "first")) snprintf(ib, sizeof(ib), "%.*s", t->n, t->a);
                else snprintf(ib, sizeof(ib), "%s.get(%.*s)", it + 5, t->n, t->a);
                cpPutS(o, ib);
                k += 3;
                continue;
            }
            /* `m[k]` is `m.get(k)`; a pair's `.first` and `.second` its `[0]` and `[1]` */
            const char *vt = cpVarTy(t->a, t->n);
            cpPut(o, t->a, (size_t)t->n);
            int p = k + 1;
            char cur[96];
            snprintf(cur, sizeof(cur), "%s", vt ? vt : "");
            while (p < j) {
                if (cpIs(p, "[") && cpIsMapTy(cur)) {
                    int c = cpClose(p);
                    if (c < 0 || c >= j) return false;
                    bput(o, ".get(");
                    SBuf in;
                    char ib[400];
                    binit(&in, ib, sizeof(ib));
                    if (!cpExpr(p + 1, c, &in)) return false;
                    bput(o, ib);
                    bput(o, ")");
                    char nt[96] = "";
                    if (!cpElem(cur, 0, nt, sizeof(nt))) nt[0] = '\0';
                    snprintf(cur, sizeof(cur), "%s", nt);
                    p = c + 1;
                } else if (cpIs(p, "[")) {
                    int c = cpClose(p);
                    if (c < 0 || c >= j) return false;
                    bput(o, "[");
                    SBuf in;
                    char ib[400];
                    binit(&in, ib, sizeof(ib));
                    if (!cpExpr(p + 1, c, &in)) return false;
                    bput(o, ib);
                    bput(o, "]");
                    char nt[96] = "";
                    if (!cpElem(cur, 0, nt, sizeof(nt))) nt[0] = '\0';
                    snprintf(cur, sizeof(cur), "%s", nt);
                    p = c + 1;
                } else if (cpIs(p, ".") && (cpIs(p + 1, "first") || cpIs(p + 1, "second")) && cur[0] &&
                           cpStructIdx(cur, (int)strlen(cur)) >= 0 && g_cps.st[cpStructIdx(cur, (int)strlen(cur))].pair) {
                    /* the pairs' record names its two fields */
                    const CpStruct *R = &g_cps.st[cpStructIdx(cur, (int)strlen(cur))];
                    int f = cpIs(p + 1, "second");
                    bputf(o, ".%s", R->fn[f]);
                    snprintf(cur, sizeof(cur), "%s", R->ft[f]);
                    p += 2;
                } else if (cpIs(p, ".") && (cpIs(p + 1, "first") || cpIs(p + 1, "second")) && !strncmp(cur, "pair<", 5)) {
                    bput(o, cpIs(p + 1, "first") ? "[0]" : "[1]");
                    char nt[96] = "";
                    if (!cpElem(cur, cpIs(p + 1, "first") ? 2 : 3, nt, sizeof(nt))) nt[0] = '\0';
                    snprintf(cur, sizeof(cur), "%s", nt);
                    p += 2;
                } else if (cpIs(p, ".") && (cpIs(p + 1, "find") || cpIs(p + 1, "substr")) && cpIs(p + 2, "(") &&
                           !strcmp(cur, "string")) {
                    /* `s.find(c)` is `indexOf`, `s.substr(a, n)` `substring(a, a + n)` */
                    int c = cpClose(p + 2), comma = -1;
                    if (c < 0 || c >= j) return false;
                    for (int x = p + 3, d = 0; x < c; x++) {
                        if (cpIs(x, "(") || cpIs(x, "[")) d++;
                        else if (cpIs(x, ")") || cpIs(x, "]")) d--;
                        else if (cpIs(x, ",") && !d && comma < 0) comma = x;
                    }
                    char a0[300], a1[300];
                    SBuf ab;
                    binit(&ab, a0, sizeof(a0));
                    a1[0] = '\0';
                    int ae = comma > 0 ? comma : c;
                    if (cpIs(p + 1, "find") && ae == p + 4 && g_cpt[p + 3].k == 'c' && g_cpt[p + 3].n == 3 &&
                        g_cpt[p + 3].a[1] != '"')
                        bputf(&ab, "\"%c\"", g_cpt[p + 3].a[1]);
                    else if (!cpExpr(p + 3, ae, &ab))
                        return false;
                    if (comma > 0) {
                        SBuf bb;
                        binit(&bb, a1, sizeof(a1));
                        if (!cpExpr(comma + 1, c, &bb)) return false;
                    }
                    if (cpIs(p + 1, "find")) {
                        if (comma > 0) return false;
                        bputf(o, ".indexOf(%s)", a0);
                        snprintf(cur, sizeof(cur), "int");
                    } else {
                        bool simple = ae == p + 4;
                        if (comma > 0 && !strcmp(a0, "0")) bputf(o, ".substring(0, %s)", a1);
                        else if (comma > 0) bputf(o, simple ? ".substring(%s, %s + %s)" : ".substring(%s, (%s) + %s)", a0, a0, a1);
                        else bputf(o, ".substring(%s)", a0);
                        snprintf(cur, sizeof(cur), "string");
                    }
                    p = c + 1;
                } else if (cpIs(p, ".") && cpIs(p + 1, "size") && cpIs(p + 2, "(") && cpIs(p + 3, ")") && !strcmp(cur, "string")) {
                    bput(o, ".length()");
                    snprintf(cur, sizeof(cur), "int");
                    p += 4;
                } else if (cpIs(p, ".") && cpIs(p + 1, "empty") && cpIs(p + 2, "(") && cpIs(p + 3, ")")) {
                    bput(o, ".isEmpty()");
                    snprintf(cur, sizeof(cur), "bool");
                    p += 4;
                } else if (cpIs(p, ".") && (cpIs(p + 1, "push_back") || (cpIs(p + 1, "insert") && !strncmp(cur, "set<", 4))) &&
                           cpIs(p + 2, "(")) {
                    /* `xs.push_back(x)`, and a set's `insert(x)`, are Java's `add` */
                    bput(o, ".add");
                    cur[0] = '\0';
                    p += 2;
                    break;
                } else if (cpIs(p, ".") && cpIs(p + 1, "count") && cpIs(p + 2, "(") && cpIsMapTy(cur)) {
                    /* `m.count(k)` is whether the key is there */
                    int c = cpClose(p + 2);
                    if (c < 0 || c >= j) return false;
                    bool neg = cpIs(c + 1, "==") && cpIs(c + 2, "0");
                    bool pos = (cpIs(c + 1, ">") || cpIs(c + 1, "!=")) && cpIs(c + 2, "0");
                    if (neg) {
                        /* `!` before the name, which is already written */
                        size_t nl = (size_t)t->n;
                        if (o->u < nl) return false;
                        o->u -= nl;
                        o->s[o->u] = '\0';
                        cpPutS(o, "!");
                        bputn(o, t->a, nl);
                    }
                    bput(o, ".containsKey(");
                    SBuf in;
                    char ib[400];
                    binit(&in, ib, sizeof(ib));
                    if (!cpExpr(p + 3, c, &in)) return false;
                    bput(o, ib);
                    bput(o, ")");
                    p = c + 1 + (neg || pos ? 2 : 0);
                    cur[0] = '\0';
                } else if (cpIs(p, ".") && g_cpt[p + 1].k == 'i' && !cpIs(p + 2, "(")) {
                    bput(o, ".");
                    bputn(o, g_cpt[p + 1].a, (size_t)g_cpt[p + 1].n);
                    const char *f = cur[0] ? cpFieldTy(cur, g_cpt[p + 1].a, g_cpt[p + 1].n) : NULL;
                    snprintf(cur, sizeof(cur), "%s", f ? f : "");
                    p += 2;
                } else
                    break;
            }
            k = p;
            continue;
        }
        if (t->k == 'p' && t->n == 1 && t->a[0] == '(' && cpIsTypeWord(k + 1)) {
            /* a cast: `(double)x` */
            char ty[96], jt[96];
            int e = cpType(k + 1, ty, sizeof(ty));
            if (e > 0 && cpIs(e, ")") && cpJava(ty, false, jt, sizeof(jt))) {
                cpPutS(o, "(");
                cpPutS(o, jt);
                cpPutS(o, ")");
                k = e + 1;
                continue;
            }
        }
        cpPut(o, t->a, (size_t)t->n);
        k++;
    }
    return o->ok;
}

/* a `cout << ... ;` statement as a `printf` */
static bool cpCout(int i, int j, SBuf *o, bool *only) {
    char fmt[600], args[1200];
    SBuf f, a;
    binit(&f, fmt, sizeof(fmt));
    binit(&a, args, sizeof(args));
    bool fixed = false, lay = false;
    int w = -1; /* `setw(n)`: the next value's width */
    *only = true;
    int k = i + 1;
    while (k < j) {
        if (!cpIs(k, "<<")) return false;
        int e = k + 1, d = 0;
        while (e < j && !(d == 0 && cpIs(e, "<<"))) {
            if (cpIs(e, "(") || cpIs(e, "[")) d++;
            else if (cpIs(e, ")") || cpIs(e, "]")) d--;
            e++;
        }
        int s = k + 1;
        if (cpIs(s, "std") && cpIs(s + 1, "::")) s += 2;
        if (e == s + 1 && cpIs(s, "fixed")) fixed = true;
        else if (e == s + 1 && (cpIs(s, "left") || cpIs(s, "right"))) {
            /* `left << setw(4) << name` is `%-4s`, `right << setw(2) << n` `%2s` (a model tester's C++ series, walked ahead of round 1454) */
            g_cps.left = cpIs(s, "left");
            lay = true;
        } else if (cpIs(s, "setw") && cpIs(s + 1, "(") && e == s + 4 && g_cpt[s + 2].k == 'n' && g_cpt[s + 2].n <= 2) {
            w = atoi(g_cpt[s + 2].a);
            lay = true;
        } else if (cpIs(s, "setprecision") && cpIs(s + 1, "(") && e == s + 4 && g_cpt[s + 2].k == 'n') {
            g_cps.prec = atoi(g_cpt[s + 2].a);
            if (!fixed && g_cps.prec >= 0) fixed = true;
        } else if (e == s + 1 && cpIs(s, "endl")) {
            bput(&f, "%n");
            *only = false;
        } else if (w >= 0 && e == s + 1 && (g_cpt[s].k == 's' || g_cpt[s].k == 'c')) {
            return false; /* a padded literal */
        } else if (e == s + 1 && (g_cpt[s].k == 's' || g_cpt[s].k == 'c')) {
            const char *c = g_cpt[s].a + 1, *ce = g_cpt[s].a + g_cpt[s].n - 1;
            for (; c < ce; c++) {
                if (*c == '\\' && c + 1 < ce && c[1] == 'n') {
                    bput(&f, "%n");
                    c++;
                } else if (*c == '%') bput(&f, "%%");
                else if (*c == '\\' && c + 1 < ce) {
                    bputn(&f, c, 2);
                    c++;
                } else if (*c == '"' && g_cpt[s].k == 'c') bput(&f, "\\\"");
                else bputn(&f, c, 1);
            }
            *only = false;
        } else {
            /* a value: a Real with `fixed` and `setprecision` is `%.nf` */
            bool real = cpIsReal(s, e);
            if (real && g_cps.prec < 0) return false;
            char wd[16] = "";
            if (w >= 0) snprintf(wd, sizeof(wd), "%s%d", g_cps.left ? "-" : "", w);
            w = -1;
            if (real) bputf(&f, "%%%s.%df", wd, g_cps.prec);
            else bputf(&f, "%%%ss", wd);
            bput(&a, ", ");
            if (!cpExpr(s, e, &a)) return false;
            *only = false;
        }
        k = e;
    }
    if (fixed && g_cps.prec < 0) g_cps.prec = 6;
    if (*only && lay) return false; /* a layout alone, for the next `cout` */
    if (*only) return true;
    bputf(o, "System.out.printf(\"%s\"%s);", fmt, args);
    return f.ok && a.ok && o->ok;
}

static void cpPre(int l, const char *s);

/* a statement, tokens s to e with its `;` last, in Java's words: a `cout` chain, a map entry's `m[k] = v;`,
   `m[k]++;` or `m[k].first += n;` (whose entry line l makes first), or any other; *only when it is a `cout` of
   `fixed` and `setprecision` alone */
static bool cpStmt(int s, int e, int l, SBuf *o, bool *only) {
    *only = false;
    if ((cpIs(s, "++") || cpIs(s, "--")) && g_cpt[s + 1].k == 'i' && cpIsMapTy(cpVarTy(g_cpt[s + 1].a, g_cpt[s + 1].n)) &&
        cpIs(s + 2, "[") && cpClose(s + 2) == e - 2 && cpIs(e - 1, ";")) {
        /* `++freq[w];` makes the entry first, as `freq[w]++;` does: it was told `freq[w] += 1;`, which stops at a
           word not yet counted (a model tester's C++ series, walked ahead of round 1456) */
        const CpTok *M = &g_cpt[s + 1];
        char vt[96] = "", key[200];
        cpElem(cpVarTy(M->a, M->n), 0, vt, sizeof(vt));
        SBuf kb;
        binit(&kb, key, sizeof(key));
        if (!cpIntTy(vt) || !cpExpr(s + 3, e - 2, &kb) || !kb.ok) return false;
        bputf(o, "%.*s.put(%s, %.*s.getOrDefault(%s, 0) %c 1);", M->n, M->a, key, M->n, M->a, key, g_cpt[s].a[0]);
        return o->ok;
    }
    if (cpIs(s, "cout") || (cpIs(s, "std") && cpIs(s + 2, "cout"))) {
        int c0 = cpIs(s, "std") ? s + 2 : s;
        return cpIs(e - 1, ";") && cpCout(c0, e - 1, o, only);
    }
    if (g_cpt[s].k == 'i' && cpIsMapTy(cpVarTy(g_cpt[s].a, g_cpt[s].n)) && cpIs(s + 1, "[")) {
        int c = cpClose(s + 1);
        const CpTok *M = &g_cpt[s];
        const char *mt = cpVarTy(M->a, M->n);
        char vt[96] = "", key[200];
        cpElem(mt, 0, vt, sizeof(vt));
        SBuf kb;
        binit(&kb, key, sizeof(key));
        if (c < 0 || c >= e || !cpExpr(s + 2, c, &kb)) return false;
        if (cpIs(c + 1, "=") && cpIs(e - 1, ";")) {
            bputf(o, "%.*s.put(%s, ", M->n, M->a, key);
            if (!cpExpr(c + 2, e - 1, o)) return false;
            bput(o, ");");
            return o->ok;
        }
        if ((cpIs(c + 1, "+=") || cpIs(c + 1, "-=")) && cpIs(e - 1, ";") && (cpIntTy(vt) || cpRealTy(vt))) {
            bputf(o, "%.*s.put(%s, %.*s.getOrDefault(%s, %s) %c ", M->n, M->a, key, M->n, M->a, key,
                  cpRealTy(vt) ? "0.0" : "0", g_cpt[c + 1].a[0]);
            if (!cpExpr(c + 2, e - 1, o)) return false;
            bput(o, ");");
            return o->ok;
        }
        if ((cpIs(c + 1, "++") || cpIs(c + 1, "--")) && cpIs(c + 2, ";") && c + 3 == e && cpIntTy(vt)) {
            bputf(o, "%.*s.put(%s, %.*s.getOrDefault(%s, 0) %c 1);", M->n, M->a, key, M->n, M->a, key, g_cpt[c + 1].a[0]);
            return o->ok;
        }
        if (cpIs(c + 1, ".") && (cpIs(c + 2, "push_back") || cpIs(c + 2, "emplace_back")) && cpIs(c + 3, "(") &&
            !strncmp(vt, "vector<", 7) && cpClose(c + 3) == e - 2 && cpIs(e - 1, ";")) {
            /* `m[k].push_back(x);`: the list C++'s `[]` makes first, then added to, in Java's words
               (a model tester's C++ series, walked ahead of round 1454) */
            bputf(o, "%.*s.computeIfAbsent(%s, k -> new ArrayList<>()).add(", M->n, M->a, key);
            if (!cpExpr(c + 4, e - 2, o)) return false;
            bput(o, ");");
            return o->ok;
        }
        if (cpIs(c + 1, ".")) {
            /* a field of the entry, which C++'s `[]` makes first */
            char dv[300], gk[160];
            snprintf(gk, sizeof(gk), "%.*s[%s]", M->n, M->a, key);
            bool simpleKey = c == s + 3 && (g_cpt[s + 2].k == 'i' || g_cpt[s + 2].k == 's');
            if (!simpleKey || !cpAetherNew(vt, dv, sizeof(dv))) return false;
            if (strcmp(gk, g_cps.guard)) {
                char pre[700];
                snprintf(pre, sizeof(pre), "if !has(%.*s, %s) { %s = %s; }", M->n, M->a, key, gk, dv);
                cpPre(l, pre);
            }
            snprintf(g_cps.guard, sizeof(g_cps.guard), "%s", gk);
        }
    }
    return cpExpr(s, e, o);
}

/* line l told by the rewrite (tsTell's tables), and a span of lines its first tells */
static void cpTell(int l, int to, char kind, const char *s) {
    tsTell(l, kind, s);
    if (to > l && l < g_tsSpanN) g_tsSpan[l] = to;
}

static void cpPre(int l, const char *s) {
    if (l < 1 || l >= g_cppPreN) return;
    free(g_cppPre[l]);
    g_cppPre[l] = strdup(s);
}

/* the C++ types of the parameters in the parentheses at open: how many, the first two in p0 and p1 */
static int cpParams(int open, char *p0, char *p1) {
    int c = cpClose(open), np = 0;
    p0[0] = p1[0] = '\0';
    for (int k = open + 1; c > 0 && k < c;) {
        char pt[96];
        int pe = cpType(k, pt, sizeof(pt));
        if (pe < 0) break;
        while (cpIs(pe, "&")) pe++;
        if (np == 0) snprintf(p0, 96, "%s", pt);
        if (np == 1) snprintf(p1, 96, "%s", pt);
        np++;
        k = pe + 1;
        if (cpIs(k, ",")) k++;
    }
    return np;
}

/* a helper whose work an Aether builtin does, by its name and parameters (ty "" for a lambda's) */
static bool cpLearnHelper(const char *nm, const char *ty, int np, const char *p0, const char *p1) {
    if (g_cps.nh >= 8) return false;
    if ((!strcmp(nm, "trim") || !strcmp(nm, "strip")) && (!ty[0] || !strcmp(ty, "string")) && np == 1 &&
        !strcmp(p0, "string")) {
        snprintf(g_cps.hn[g_cps.nh], 32, "%s", nm);
        g_cps.hk[g_cps.nh++] = 't';
        return true;
    }
    if ((!strcmp(nm, "split") || !strcmp(nm, "splitLine") || !strcmp(nm, "tokenize")) &&
        (!ty[0] || !strcmp(ty, "vector<string>")) && np == 2 && !strcmp(p0, "string") && !strcmp(p1, "char")) {
        snprintf(g_cps.hn[g_cps.nh], 32, "%s", nm);
        g_cps.hk[g_cps.nh++] = 's';
        return true;
    }
    return false;
}

/* a C++ type in Aether's words, for the types the rewrite writes itself */
static bool cpAeTy(const char *t, char *out, size_t n) {
    if (!strcmp(t, "string")) snprintf(out, n, "Text");
    else if (cpIntTy(t)) snprintf(out, n, "Int");
    else if (cpRealTy(t)) snprintf(out, n, "Real");
    else if (!strcmp(t, "bool")) snprintf(out, n, "Bool");
    else return false;
    return true;
}

/* the program's records and helpers, before its lines */
static void cpLearn(const char **ls, int nl) {
    int cur = -1, incEnd = 0;
    bool codeAfterInc = false;
    char rowF[2][32] = { "", "" }, rowT[2][96] = { "", "" };
    for (int l = 1; l <= nl; l++) {
        const char *le = strchr(ls[l], '\n');
        if (!le) le = ls[l] + strlen(ls[l]);
        const char *a, *b;
        codeOf(ls[l], le, &a, &b);
        {
            const char *ra = ls[l], *rb = le;
            trim(&ra, &rb);
            if (ra >= rb) {
                /* the first blank line after the `#include`s */
                if (incEnd && !codeAfterInc && !g_cps.rowHost) g_cps.rowHost = l;
                continue;
            }
            if (a < b && (*a == '#' || startsWord(a, b, "using"))) {
                incEnd = l;
                continue;
            }
            if (incEnd) codeAfterInc = true;
        }
        if (!cpLex(a, b) || !g_cpn) continue;
        if (cur >= 0) {
            if (cpIs(0, "}")) {
                cur = -1;
                continue;
            }
            char ty[96];
            int e = cpType(0, ty, sizeof(ty));
            CpStruct *S = &g_cps.st[cur];
            while (e > 0 && e < g_cpn && g_cpt[e].k == 'i' && S->nf < 16) {
                snprintf(S->fn[S->nf], 32, "%.*s", g_cpt[e].n, g_cpt[e].a);
                snprintf(S->ft[S->nf], 48, "%s", ty);
                S->fd[S->nf][0] = '\0';
                e++;
                if (cpIs(e, "=") || cpIs(e, "{")) {
                    int s = e + 1, x = s;
                    while (x < g_cpn && !cpIs(x, ",") && !cpIs(x, ";") && !cpIs(x, "}")) x++;
                    SBuf d;
                    binit(&d, S->fd[S->nf], 48);
                    for (int k = s; k < x; k++) bputn(&d, g_cpt[k].a, (size_t)g_cpt[k].n);
                    e = cpIs(x, "}") ? x + 1 : x;
                }
                S->nf++;
                if (!cpIs(e, ",")) break;
                e++;
            }
            continue;
        }
        if (cpIs(0, "struct") && g_cpn >= 3 && g_cpt[1].k == 'i' && cpIs(2, "{") && g_cps.ns < 8) {
            cur = g_cps.ns++;
            memset(&g_cps.st[cur], 0, sizeof(CpStruct));
            snprintf(g_cps.st[cur].name, 32, "%.*s", g_cpt[1].n, g_cpt[1].a);
            continue;
        }
        /* a lambda helper: `auto trim = [](const string &s) {` */
        if (cpIs(0, "auto") && g_cpn > 4 && g_cpt[1].k == 'i' && cpIs(2, "=") && cpIs(3, "[")) {
            int cb = cpClose(3);
            if (cb > 0 && cpIs(cb + 1, "(")) {
                char nm[32], p0[96], p1[96];
                snprintf(nm, sizeof(nm), "%.*s", g_cpt[1].n, g_cpt[1].a);
                int np = cpParams(cb + 1, p0, p1);
                cpLearnHelper(nm, "", np, p0, p1);
            }
            continue;
        }
        /* `while (getline(ss, field, ';'))` */
        if (cpIs(0, "while") && cpIs(1, "(") && cpIs(2, "getline") && cpIs(3, "(") && g_cpt[4].k == 'i' && cpIs(5, ",") &&
            g_cpt[6].k == 'i' && cpIs(7, ",") && g_cpt[8].k == 'c' && g_cpt[8].n == 3 && cpIs(9, ")") && cpIs(10, ")") &&
            g_cps.ngl < 4) {
            snprintf(g_cps.glS[g_cps.ngl], 32, "%.*s", g_cpt[4].n, g_cpt[4].a);
            snprintf(g_cps.glV[g_cps.ngl], 32, "%.*s", g_cpt[6].n, g_cpt[6].a);
            g_cps.glL[g_cps.ngl++] = l;
            continue;
        }
        /* `while (in >> tok)`, `>>` as two `>` tokens side by side (a model tester's C++ series, walked ahead of round 1454) */
        if (cpIs(0, "while") && cpIs(1, "(") && g_cpt[2].k == 'i' && cpIs(3, ">") && cpIs(4, ">") &&
            g_cpt[4].a == g_cpt[3].a + 1 && g_cpt[5].k == 'i' && cpIs(6, ")") && g_cps.ngl < 4) {
            snprintf(g_cps.glS[g_cps.ngl], 32, "%.*s", g_cpt[2].n, g_cpt[2].a);
            snprintf(g_cps.glV[g_cps.ngl], 32, "%.*s", g_cpt[5].n, g_cpt[5].a);
            g_cps.glW[g_cps.ngl] = true;
            g_cps.glL[g_cps.ngl++] = l;
            continue;
        }
        /* `for (const auto &[name, total] : rows)`: the names a pair's record gets */
        if (cpIs(0, "for") && cpIs(1, "(")) {
            for (int k = 2; k + 6 < g_cpn; k++)
                if (cpIs(k, "[") && g_cpt[k + 1].k == 'i' && cpIs(k + 2, ",") && g_cpt[k + 3].k == 'i' && cpIs(k + 4, "]") &&
                    cpIs(k + 5, ":") && g_cpt[k + 6].k == 'i' && cpIs(k + 7, ")") && g_cps.rowVar[0] &&
                    (int)strlen(g_cps.rowVar) == g_cpt[k + 6].n && !strncmp(g_cps.rowVar, g_cpt[k + 6].a, (size_t)g_cpt[k + 6].n)) {
                    snprintf(rowF[0], 32, "%.*s", g_cpt[k + 1].n, g_cpt[k + 1].a);
                    snprintf(rowF[1], 32, "%.*s", g_cpt[k + 3].n, g_cpt[k + 3].a);
                }
            continue;
        }
        char ty[96];
        int e = cpType(0, ty, sizeof(ty));
        /* `vector<pair<string, double>> rows(totals.begin(), totals.end());` */
        if (e > 0 && !strncmp(ty, "vector<pair<", 12) && g_cpt[e].k == 'i' && cpIs(e + 1, "(") && g_cpt[e + 2].k == 'i' &&
            cpIs(e + 3, ".") && cpIs(e + 4, "begin") && cpIs(e + 5, "(") && cpIs(e + 6, ")") && cpIs(e + 7, ",") &&
            g_cpt[e + 8].k == 'i' && g_cpt[e + 8].n == g_cpt[e + 2].n && !strncmp(g_cpt[e + 8].a, g_cpt[e + 2].a, (size_t)g_cpt[e + 2].n) &&
            cpIs(e + 9, ".") && cpIs(e + 10, "end") && cpIs(e + 11, "(") && cpIs(e + 12, ")") && cpIs(e + 13, ")") &&
            cpIs(e + 14, ";") && !g_cps.rowVar[0]) {
            char pt[96];
            if (cpElem(ty, 0, pt, sizeof(pt)) && cpElem(pt, 2, rowT[0], 96) && cpElem(pt, 3, rowT[1], 96) &&
                cpIsMapTy(cpVarTy(g_cpt[e + 2].a, g_cpt[e + 2].n))) {
                snprintf(g_cps.rowVar, sizeof(g_cps.rowVar), "%.*s", g_cpt[e].n, g_cpt[e].a);
                snprintf(g_cps.rowMap, sizeof(g_cps.rowMap), "%.*s", g_cpt[e + 2].n, g_cpt[e + 2].a);
                g_cps.rowL = l;
            }
            continue;
        }
        /* a declaration the rows above need the type of: a map's */
        if (e > 0 && e < g_cpn && g_cpt[e].k == 'i' && cpIsMapTy(ty) && (cpIs(e + 1, ";") || cpIs(e + 1, "=")))
            cpVarSet(g_cpt[e].a, g_cpt[e].n, ty);
        /* a function's head: `static string trim(const string &s) {` */
        if (e > 0 && e + 1 < g_cpn && g_cpt[e].k == 'i' && cpIs(e + 1, "(") && !cpIs(e, "main")) {
            char nm[32], p0[96], p1[96];
            snprintf(nm, sizeof(nm), "%.*s", g_cpt[e].n, g_cpt[e].a);
            int np = cpParams(e + 1, p0, p1);
            if (!cpLearnHelper(nm, ty, np, p0, p1) && g_cps.nfn < 24) {
                snprintf(g_cps.fnn[g_cps.nfn], 32, "%s", nm);
                snprintf(g_cps.fnr[g_cps.nfn++], 48, "%s", ty);
            }
        }
    }
    /* the pair's record: Aether's types for its two fields, the names the loop over it gives, else first and second */
    g_cps.nv = 0;
    char at0[16], at1[16];
    if (g_cps.rowVar[0] && g_cps.rowHost && g_cps.ns < 8 && cpAeTy(rowT[0], at0, sizeof(at0)) &&
        cpAeTy(rowT[1], at1, sizeof(at1))) {
        const char *nm = cpStructIdx("Row", 3) < 0 ? "Row" : cpStructIdx("Entry", 5) < 0 ? "Entry" : NULL;
        if (nm) {
            snprintf(g_cps.rowTy, sizeof(g_cps.rowTy), "%s", nm);
            CpStruct *S = &g_cps.st[g_cps.ns++];
            memset(S, 0, sizeof(*S));
            snprintf(S->name, sizeof(S->name), "%s", nm);
            S->nf = 2;
            S->pair = true;
            for (int f = 0; f < 2; f++) {
                snprintf(S->fn[f], 32, "%s", rowF[0][0] && rowF[1][0] ? rowF[f] : f ? "second" : "first");
                snprintf(S->ft[f], 48, "%s", rowT[f]);
            }
        }
    }
}

/* the closing line of a block that opens on line l, by braces; 0 if none */
static int cpBlockEnd(const char **ls, int nl, int l) {
    int d = 0;
    for (int m = l; m <= nl; m++) {
        const char *le = strchr(ls[m], '\n');
        if (!le) le = ls[m] + strlen(ls[m]);
        const char *a, *b;
        codeOf(ls[m], le, &a, &b);
        for (const char *c = a; c < b; c++) {
            if (litAt(c, b)) {
                const char *e = litEnd(c, b);
                if (!e) break;
                c = e - 1;
                continue;
            }
            if (*c == '{') d++;
            else if (*c == '}' && --d == 0) return m;
        }
    }
    return 0;
}

/* the line a statement that starts on line l ends on: its brackets closed and a `;` last; 0 if none */
static int cpStmtEndLine(const char **ls, int nl, int l) {
    int d = 0;
    for (int m = l; m <= nl && m < l + 40; m++) {
        const char *le = strchr(ls[m], '\n');
        if (!le) le = ls[m] + strlen(ls[m]);
        const char *a, *b, *ra = ls[m], *rb = le;
        codeOf(ls[m], le, &a, &b);
        trim(&ra, &rb);
        if (b != rb) return 0; /* a comment among its lines */
        for (const char *c = a; c < b; c++) {
            if (litAt(c, b)) {
                const char *e = litEnd(c, b);
                if (!e) return 0;
                c = e - 1;
                continue;
            }
            if (*c == '(' || *c == '[' || *c == '{') d++;
            else if (*c == ')' || *c == ']' || *c == '}') d--;
        }
        if (d < 0) return 0;
        if (d == 0 && b > a && b[-1] == ';') return m;
    }
    return 0;
}

/* lines l to m as one run of tokens */
static bool cpLexLines(const char **ls, int l, int m) {
    const char *le = strchr(ls[l], '\n'), *me = strchr(ls[m], '\n');
    if (!le) le = ls[l] + strlen(ls[l]);
    if (!me) me = ls[m] + strlen(ls[m]);
    const char *a, *b, *ma, *mb;
    codeOf(ls[l], le, &a, &b);
    codeOf(ls[m], me, &ma, &mb);
    return a < mb && cpLex(a, mb);
}

static bool cpTokIs(int k, const CpTok *t) { return k < g_cpn && g_cpt[k].n == t->n && !strncmp(g_cpt[k].a, t->a, (size_t)t->n); }

/* `a.f < b.f` (or `>`, or `b.f < a.f`) at k, in a comparator of a and b over records of type el: the field
   (a pair's `first` and `second` named as its record's), whether it sorts up; the token after it, or -1 */
static int cpCmpKey(int k, const CpTok *A, const CpTok *B, const char *el, char *fld, bool *up) {
    bool pa = cpTokIs(k, A), pb = cpTokIs(k, B);
    if (!(pa || pb) || !cpIs(k + 1, ".") || g_cpt[k + 2].k != 'i' || !(cpIs(k + 3, "<") || cpIs(k + 3, ">")) ||
        !cpTokIs(k + 4, pa ? B : A) || !cpIs(k + 5, ".") || g_cpt[k + 6].n != g_cpt[k + 2].n ||
        strncmp(g_cpt[k + 6].a, g_cpt[k + 2].a, (size_t)g_cpt[k + 2].n))
        return -1;
    const char *nm = NULL, *ft = NULL;
    char pt[96];
    int s = cpStructIdx(el, (int)strlen(el));
    if (cpIsMapTy(el)) {
        /* a map's entry: its key is `first`, its value `second` */
        if (!(cpIs(k + 2, "first") || cpIs(k + 2, "second")) || !cpElem(el, cpIs(k + 2, "first") ? 1 : 0, pt, sizeof(pt)))
            return -1;
        nm = cpIs(k + 2, "first") ? "first" : "second";
        ft = pt;
    } else if (s < 0)
        return -1;
    CpStruct *S = s >= 0 ? &g_cps.st[s] : NULL;
    if (!S) {
    } else if (S->pair && (cpIs(k + 2, "first") || cpIs(k + 2, "second"))) {
        int f = cpIs(k + 2, "second");
        nm = S->fn[f];
        ft = S->ft[f];
    } else
        for (int f = 0; f < S->nf; f++)
            if ((int)strlen(S->fn[f]) == g_cpt[k + 2].n && !strncmp(S->fn[f], g_cpt[k + 2].a, (size_t)g_cpt[k + 2].n)) {
                nm = S->fn[f];
                ft = S->ft[f];
            }
    if (!nm || !(cpIntTy(ft) || cpRealTy(ft) || !strcmp(ft, "string"))) return -1;
    snprintf(fld, 32, "%s", nm);
    *up = pa == cpIs(k + 3, "<");
    return k + 7;
}

/* a comparator lambda at k, `[](const T &a, const T &b) { ... }` over records of type el: its sort keys, the
   major first, in f0/u0 and f1/u1 (f1 "" for one key); the token after it, or -1. It reads
   `return a.x < b.x;`, `return a.x < b.x || (a.x == b.x && a.y > b.y);` and
   `if (a.x != b.x) return a.x > b.x; return a.y < b.y;` */
static int cpComparator(int k, const char *el, char *f0, bool *u0, char *f1, bool *u1) {
    f1[0] = '\0';
    if (!cpIs(k, "[") || !cpIs(k + 1, "]") || !cpIs(k + 2, "(")) return -1;
    int pc = cpClose(k + 2);
    if (pc < 0 || !cpIs(pc + 1, "{")) return -1;
    int bc = cpClose(pc + 1);
    if (bc < 0) return -1;
    /* the parameters' names: the last name before the `,` and before the `)` */
    int comma = -1;
    for (int x = k + 3; x < pc; x++)
        if (cpIs(x, ",")) comma = x;
    if (comma < 0 || g_cpt[comma - 1].k != 'i' || g_cpt[pc - 1].k != 'i') return -1;
    const CpTok *A = &g_cpt[comma - 1], *B = &g_cpt[pc - 1];
    int x = pc + 2;
    char g[32];
    bool gu;
    if (cpIs(x, "return")) {
        x = cpCmpKey(x + 1, A, B, el, f0, u0);
        if (x < 0) return -1;
        if (cpIs(x, ";") && x + 1 == bc) return bc + 1;
        /* `|| (a.x == b.x && a.y > b.y)` */
        if (!cpIs(x, "||") || !cpIs(x + 1, "(")) return -1;
        int c = cpClose(x + 1);
        if (c < 0 || !cpIs(c + 1, ";") || c + 2 != bc) return -1;
        int y = x + 2;
        if (!(cpTokIs(y, A) || cpTokIs(y, B)) || !cpIs(y + 1, ".") || !cpIs(y + 3, "==") || !cpIs(y + 5, ".") || !cpIs(y + 7, "&&"))
            return -1;
        y = cpCmpKey(y + 8, A, B, el, f1, u1);
        if (y != c) return -1;
        return bc + 1;
    }
    /* `if (a.x != b.x) return a.x > b.x; return a.y < b.y;` */
    if (!cpIs(x, "if") || !cpIs(x + 1, "(") || !cpIs(x + 5, "!=") || cpClose(x + 1) != x + 9 || !cpIs(x + 10, "return"))
        return -1;
    int y = cpCmpKey(x + 11, A, B, el, f0, u0);
    if (y < 0 || !cpIs(y, ";") || !cpIs(y + 1, "return")) return -1;
    y = cpCmpKey(y + 2, A, B, el, g, &gu);
    if (y < 0 || !cpIs(y, ";") || y + 1 != bc) return -1;
    snprintf(f1, 32, "%s", g);
    *u1 = gu;
    return bc + 1;
}

/* a name for a loop's variable the program does not use */
static const char *cpFresh(const char *const *names) {
    for (int i = 0; names[i]; i++)
        if (!cpVarTy(names[i], (int)strlen(names[i])) && cpStructIdx(names[i], (int)strlen(names[i])) < 0) return names[i];
    return NULL;
}

static const char *const kCppTrimWhy = "Aether has `trim(s)`, which takes the spaces off both ends of a text";
static const char *const kCppSplitWhy = "Aether has `split(s, \",\")`, which cuts a text at each `,` into a `Text[]`";
static const char *const kCppStreamWhy = "Aether cuts a text into its pieces with `split`, as the loop below does";

/* the `getline` loop on line l, and one whose stream or name is n */
static int cpGetlineAt(int l) {
    for (int i = 0; i < g_cps.ngl; i++)
        if (g_cps.glL[i] == l) return i;
    return -1;
}

static bool cpGetlineStream(const char *a, int n) {
    for (int i = 0; i < g_cps.ngl; i++)
        if ((int)strlen(g_cps.glS[i]) == n && !strncmp(g_cps.glS[i], a, (size_t)n)) return true;
    return false;
}

static bool cpGetlineVar(const char *a, int n, int l) {
    for (int i = 0; i < g_cps.ngl; i++)
        if (g_cps.glL[i] > l && (int)strlen(g_cps.glV[i]) == n && !strncmp(g_cps.glV[i], a, (size_t)n)) return true;
    return false;
}

static int cpStream(const char *a, int n) {
    for (int i = g_cps.nss - 1; i >= 0; i--)
        if ((int)strlen(g_cps.ssN[i]) == n && !strncmp(g_cps.ssN[i], a, (size_t)n)) return i;
    return -1;
}

/* `v.begin(), v.end()` at k, the same name twice: the name's token, or -1 */
static int cpRange(int k) {
    if (g_cpt[k].k != 'i' || !cpIs(k + 1, ".") || !cpIs(k + 2, "begin") || !cpIs(k + 3, "(") || !cpIs(k + 4, ")") ||
        !cpIs(k + 5, ",") || !cpTokIs(k + 6, &g_cpt[k]) || !cpIs(k + 7, ".") || !cpIs(k + 8, "end") || !cpIs(k + 9, "(") ||
        !cpIs(k + 10, ")"))
        return -1;
    return k;
}

/* `sort(v.begin(), v.end(), [](...) { ... });` from line l over its lines: Aether's `sorted_by`, the minor key
   first; `sort(v.begin(), v.end());` Java's `Collections.sort(v)`. False with the line's own tokens back */
static bool cpSortStmt(const char **ls, int nl, int l, const char *a, const char *b, SBuf *lb, int *skipTo) {
    int m = cpStmtEndLine(ls, nl, l);
    if (m && cpLexLines(ls, l, m)) {
        int k = cpIs(0, "std") && cpIs(1, "::") ? 2 : 0;
        int v = cpIs(k + 1, "(") ? cpRange(k + 2) : -1;
        const char *vt = v > 0 ? cpVarTy(g_cpt[v].a, g_cpt[v].n) : NULL;
        char el[96] = "";
        if (vt && !strncmp(vt, "vector<", 7) && cpElem(vt, 0, el, sizeof(el))) {
            if (cpIs(v + 11, ")") && cpIs(v + 12, ";") && v + 13 == g_cpn && m == l &&
                (!strcmp(el, "string") || cpIntTy(el) || cpRealTy(el))) {
                bputf(lb, "Collections.sort(%.*s);", g_cpt[v].n, g_cpt[v].a);
                return true;
            }
            char f0[32], f1[32];
            bool u0 = true, u1 = true;
            int e = cpIs(v + 11, ",") ? cpComparator(v + 12, el, f0, &u0, f1, &u1) : -1;
            if (e > 0 && cpIs(e, ")") && cpIs(e + 1, ";") && e + 2 == g_cpn) {
                char told[400];
                const CpTok *V = &g_cpt[v];
                if (f1[0])
                    snprintf(told, sizeof(told), "%.*s = %s(%s(%.*s, \"%s\"), \"%s\");", V->n, V->a,
                             u0 ? "sorted_by" : "sorted_by_desc", u1 ? "sorted_by" : "sorted_by_desc", V->n, V->a, f1, f0);
                else
                    snprintf(told, sizeof(told), "%.*s = %s(%.*s, \"%s\");", V->n, V->a, u0 ? "sorted_by" : "sorted_by_desc",
                             V->n, V->a, f0);
                cpTell(l, m, 'T', told);
                *skipTo = m;
                return true;
            }
        }
    }
    cpLex(a, b);
    return false;
}

/* `auto top = max_element(m.begin(), m.end(), [](...) { ... });` over a map: the key with the largest value,
   ties to the smallest key (min_element the smallest value); `top->first` is then the key, `top->second`
   `m[top]`. False with the line's own tokens back */
static bool cpMaxStmt(const char **ls, int nl, int l, const char *a, const char *b, SBuf *lb, int *skipTo) {
    int m = cpStmtEndLine(ls, nl, l);
    if (m && cpLexLines(ls, l, m) && cpIs(0, "auto") && g_cpt[1].k == 'i' && cpIs(2, "=")) {
        int k = cpIs(3, "std") && cpIs(4, "::") ? 5 : 3;
        bool mx = cpIs(k, "max_element");
        int v = (mx || cpIs(k, "min_element")) && cpIs(k + 1, "(") ? cpRange(k + 2) : -1;
        const char *mt = v > 0 ? cpVarTy(g_cpt[v].a, g_cpt[v].n) : NULL;
        char kt[96] = "", ka[16], kj[48], kz[48], f0[32], f1[32];
        bool u0 = true, u1 = true;
        int e = mt && cpIsMapTy(mt) && cpIs(v + 11, ",") ? cpComparator(v + 12, mt, f0, &u0, f1, &u1) : -1;
        static const char *const kn[] = { "k", "key", "mk", NULL };
        const char *lv = cpFresh(kn);
        if (e > 0 && cpIs(e, ")") && cpIs(e + 1, ";") && e + 2 == g_cpn && !strcmp(f0, "second") && u0 &&
            (!f1[0] || (!strcmp(f1, "first") && u1 == !mx)) && cpElem(mt, 1, kt, sizeof(kt)) && cpAeTy(kt, ka, sizeof(ka)) &&
            cpJava(kt, false, kj, sizeof(kj)) && cpJavaZero(kt, kz, sizeof(kz)) && lv) {
            const CpTok *N = &g_cpt[1], *M = &g_cpt[v];
            char told[600], it[96];
            snprintf(told, sizeof(told),
                     "let %.*s: %s = sorted(keys(%.*s))[0]; loop %s in sorted(keys(%.*s)) { if %.*s[%s] %s %.*s[%.*s] { %.*s = %s; } }",
                     N->n, N->a, ka, M->n, M->a, lv, M->n, M->a, M->n, M->a, lv, mx ? ">" : "<", M->n, M->a, N->n, N->a,
                     N->n, N->a, lv);
            bputf(lb, "%s %.*s = %s;", kj, N->n, N->a, kz);
            cpTell(l, m, 'T', told);
            *skipTo = m;
            snprintf(it, sizeof(it), "iter:%.*s", M->n, M->a);
            cpVarSet(N->a, N->n, it);
            return true;
        }
    }
    cpLex(a, b);
    return false;
}

/* what follows a range `for`'s `)` at c: nothing (the next line is its statement), `{`, or its one statement on the
   same line, `for (const auto &e : es) cout << e;` (a model tester's round 1408 variant) */
static bool cpRangeBody(int c, int l, SBuf *lb, bool *closeNext) {
    if (c + 1 == g_cpn) {
        *closeNext = true;
        return true;
    }
    if (cpIs(c + 1, "{")) return c + 2 == g_cpn;
    bool only = false;
    if (!cpIs(g_cpn - 1, ";") || !cpStmt(c + 1, g_cpn, l, lb, &only) || only) return false;
    bput(lb, " }");
    return true;
}

static const char *cppRewrite(const char *src) {
    free(g_cppText);
    g_cppText = NULL;
    memset(&g_cps, 0, sizeof(g_cps));
    g_cps.prec = -1;
    int nl = 1;
    for (const char *p = src; *p; p++) nl += *p == '\n';
    if (nl > SMAXL - 20) return NULL;
    free(g_tsSpan);
    g_tsSpan = (int *)calloc((size_t)nl + 2, sizeof(int));
    g_tsSpanN = g_tsSpan ? nl + 2 : 0;
    g_tsOrigN = nl;
    for (int l = 0; l < g_tsToldN; l++) free(g_tsTold[l]);
    free(g_tsTold);
    free(g_tsTK);
    g_tsTold = (char **)calloc((size_t)nl + 2, sizeof(char *));
    g_tsTK = (char *)calloc((size_t)nl + 2, 1);
    g_tsToldN = g_tsTold && g_tsTK ? nl + 2 : 0;
    for (int l = 0; l < g_cppPreN; l++) free(g_cppPre[l]);
    free(g_cppPre);
    g_cppPre = (char **)calloc((size_t)nl + 2, sizeof(char *));
    g_cppPreN = g_cppPre ? nl + 2 : 0;
    if (!g_tsSpan || !g_tsToldN || !g_cppPreN) return NULL;
    const char **ls = (const char **)calloc((size_t)nl + 2, sizeof(char *));
    if (!ls) return NULL;
    {
        int l = 1;
        ls[1] = src;
        for (const char *p = src; *p; p++)
            if (*p == '\n' && l < nl) ls[++l] = p + 1;
    }
    cpLearn(ls, nl);
    size_t cap = strlen(src) * 3 + 8192;
    char *out = (char *)malloc(cap);
    if (!out) {
        free(ls);
        return NULL;
    }
    SBuf o;
    binit(&o, out, cap);
    int depth = 0, mainOpen = 0, mainDepth = -1, skipTo = 0, incFirst = 0, incLast = 0;
    bool inStruct = false, inInit = false, closeNext = false;
    for (int l = 1; l <= nl; l++) {
        const char *le = strchr(ls[l], '\n');
        if (!le) le = ls[l] + strlen(ls[l]);
        const char *a, *b;
        codeOf(ls[l], le, &a, &b);
        const char *ind = ls[l];
        while (ind < le && (*ind == ' ' || *ind == '\t')) ind++;
        char line[SXL];
        SBuf lb;
        binit(&lb, line, sizeof(line));
        bool asIs = false, lexed = false;
        if (l <= skipTo) {
            /* a helper Aether's builtin does: its lines go with its head */
        } else if (a >= b) {
            int rs = g_cps.rowTy[0] && l == g_cps.rowHost ? cpStructIdx(g_cps.rowTy, (int)strlen(g_cps.rowTy)) : -1;
            char j0[48], j1[48];
            if (rs >= 0 && cpJava(g_cps.st[rs].ft[0], false, j0, sizeof(j0)) && cpJava(g_cps.st[rs].ft[1], false, j1, sizeof(j1))) {
                /* the pairs' record, for the Java reader; Aether gets it where the program makes the pairs */
                const CpStruct *R = &g_cps.st[rs];
                bputf(&lb, "static class %s { %s %s; %s %s; }", R->name, j0, R->fn[0], j1, R->fn[1]);
                cpTell(l, l, 'S', NULL);
            } else if (ind < le && le - ind >= 2 && ind[0] == '/' && ind[1] == '/')
                bputn(&lb, ind, (size_t)(le - ind));
        } else if (*a == '#' || startsWord(a, b, "using")) {
            /* the `#include`s and `using namespace std;`, as one run, blank lines between */
            bool gap = !incFirst;
            for (int m = incLast + 1; !gap && m < l; m++) {
                const char *me = strchr(ls[m], '\n');
                if (!me) me = ls[m] + strlen(ls[m]);
                const char *ma, *mb;
                codeOf(ls[m], me, &ma, &mb);
                if (ma < mb) gap = true;
            }
            if (gap) incFirst = l;
            incLast = l;
            cpTell(incFirst, l, 'D', kCppIncWhy);
        } else if (!cpLex(a, b)) {
            asIs = true;
        } else if ((lexed = true) && inStruct) {
            if (cpIs(0, "}")) {
                bput(&lb, "}");
                inStruct = false;
            } else {
                char ty[96], jt[96];
                int e = cpType(0, ty, sizeof(ty));
                if (e < 0 || !cpJava(ty, false, jt, sizeof(jt))) asIs = true;
                else {
                    bput(&lb, jt);
                    bput(&lb, " ");
                    if (!cpExpr(e, g_cpn, &lb)) asIs = true;
                }
            }
        } else if (inInit) {
            /* the rest of `vector<string> lines = { ... };` */
            for (int k = 0; k < g_cpn; k++) {
                if (cpIs(k, "}") && cpIs(k + 1, ";")) {
                    cpPutS(&lb, ");");
                    inInit = false;
                    break;
                }
                cpPut(&lb, g_cpt[k].a, (size_t)g_cpt[k].n);
            }
        } else if (depth == 0 && cpIs(0, "struct") && g_cpn >= 3 && cpIs(2, "{")) {
            bputf(&lb, "static class %.*s {", g_cpt[1].n, g_cpt[1].a);
            inStruct = true;
        } else if (depth == 0 && (cpIs(0, "int") || cpIs(0, "auto")) && cpIs(1, "main") && cpIs(2, "(")) {
            bput(&lb, "public static void main(String[] args) {");
            cpTell(l, l, 'D', kCppMainWhy);
            mainOpen = l;
            mainDepth = depth + 1;
        } else if (mainOpen && depth == mainDepth && cpIs(0, "return") && g_cpn <= 4 && cpIs(g_cpn - 1, ";") &&
                   (g_cpn == 2 || cpIs(1, "0") || cpIs(1, "EXIT_SUCCESS"))) {
            bput(&lb, "return;");
            cpTell(l, l, 'D', kCppRetWhy);
        } else if (mainOpen && depth == mainDepth && g_cpn == 1 && cpIs(0, "}")) {
            bput(&lb, "}");
            cpTell(l, l, 'D', kCppMainWhy);
            mainOpen = 0;
            mainDepth = -1;
        } else if (cpIs(0, "auto") && g_cpn > 4 && g_cpt[1].k == 'i' && cpIs(2, "=") && cpIs(3, "[") &&
                   cpHelper(g_cpt[1].a, g_cpt[1].n) >= 0) {
            /* a lambda Aether's builtin does: its lines go with its head */
            int h = cpHelper(g_cpt[1].a, g_cpt[1].n);
            int end = cpBlockEnd(ls, nl, l);
            if (!end) asIs = true;
            else {
                cpTell(l, end, 'D', g_cps.hk[h] == 't' ? kCppTrimWhy : kCppSplitWhy);
                skipTo = end;
            }
        } else if ((cpIs(cpStd0(), "istringstream") || cpIs(cpStd0(), "stringstream")) && g_cpn > cpStd0() + 4 &&
                   g_cpt[cpStd0() + 1].k == 'i' && cpIs(cpStd0() + 2, "(") && cpClose(cpStd0() + 2) == g_cpn - 2 &&
                   cpIs(g_cpn - 1, ";") && cpGetlineStream(g_cpt[cpStd0() + 1].a, g_cpt[cpStd0() + 1].n) && g_cps.nss < 4) {
            /* the stream a `getline` or `>>` loop below reads: Aether's `split` cuts the text itself */
            int q0 = cpStd0();
            SBuf sb;
            binit(&sb, g_cps.ssJ[g_cps.nss], sizeof(g_cps.ssJ[0]));
            if (!cpExpr(q0 + 3, g_cpn - 2, &sb) || !sb.ok) asIs = true;
            else {
                snprintf(g_cps.ssN[g_cps.nss++], 32, "%.*s", g_cpt[q0 + 1].n, g_cpt[q0 + 1].a);
                cpTell(l, l, 'D', kCppStreamWhy);
            }
        } else if (cpIs(0, "while") && cpGetlineAt(l) >= 0 && g_cps.glW[cpGetlineAt(l)] &&
                   cpStream(g_cpt[2].a, g_cpt[2].n) >= 0 && !strcmp(cpVarTy(g_cpt[5].a, g_cpt[5].n) ? cpVarTy(g_cpt[5].a, g_cpt[5].n) : "", "string")) {
            /* `while (in >> tok) {` is a loop over the text's words: the pieces at its spaces, the empty ones passed
               over, as `>>` passes over spaces (a model tester's C++ series, walked ahead of round 1454) */
            int s = cpStream(g_cpt[2].a, g_cpt[2].n);
            const CpTok *V = &g_cpt[5];
            bputf(&lb, "for (var %.*s : %s.split(\" \")) { if (%.*s.isEmpty()) { continue; }", V->n, V->a, g_cps.ssJ[s],
                  V->n, V->a);
            if (g_cpn == 7) closeNext = true;
            else if (!(cpIs(7, "{") && g_cpn == 8)) asIs = true;
        } else if (cpIs(0, "while") && cpGetlineAt(l) >= 0 && !g_cps.glW[cpGetlineAt(l)] && cpStream(g_cpt[4].a, g_cpt[4].n) >= 0) {
            /* `while (getline(ss, field, ';')) ...` is a loop over `split`'s pieces */
            int s = cpStream(g_cpt[4].a, g_cpt[4].n);
            char sep = g_cpt[8].a[1]; /* Java's `split` reads a pattern: a `|` is `"\\|"` there */
            bputf(&lb, "for (var %.*s : %s.split(\"%s%c\")) {", g_cpt[6].n, g_cpt[6].a, g_cps.ssJ[s],
                  sep == '"' ? "\\" : strchr(".[]{}()*+?^$|", sep) ? "\\\\" : "", sep);
            cpVarSet(g_cpt[6].a, g_cpt[6].n, "string");
            if (g_cpn == 11) closeNext = true;
            else if (!(cpIs(11, "{") && g_cpn == 12)) {
                bool only = false;
                if (!cpIs(g_cpn - 1, ";") || !cpStmt(11, g_cpn, l, &lb, &only) || only) asIs = true;
                else bput(&lb, " }");
            }
        } else if (cpIs(cpStd0(), "string") && g_cpn == cpStd0() + 3 && g_cpt[cpStd0() + 1].k == 'i' &&
                   cpIs(cpStd0() + 2, ";") && cpGetlineVar(g_cpt[cpStd0() + 1].a, g_cpt[cpStd0() + 1].n, l)) {
            /* the name a `getline` or `>>` loop below fills: Aether's loop declares its own */
            const CpTok *V = &g_cpt[cpStd0() + 1];
            char why[200];
            snprintf(why, sizeof(why), "the `loop` below declares `%.*s` itself", V->n, V->a);
            cpTell(l, l, 'D', why);
            cpVarSet(V->a, V->n, "string");
        } else if (l == g_cps.rowL && g_cps.rowTy[0] && mainOpen && depth == mainDepth) {
            /* the pairs as records of Aether's: the type, then a loop over the map */
            int rs = cpStructIdx(g_cps.rowTy, (int)strlen(g_cps.rowTy));
            const CpStruct *R = &g_cps.st[rs];
            const char *mt = cpVarTy(g_cps.rowMap, (int)strlen(g_cps.rowMap));
            static const char *const kn[] = { "k", "key", "mk", NULL };
            const char *kv = cpFresh(kn);
            char a0[16], a1[16], told[800], vt[96];
            if (rs < 0 || !mt || !kv || !cpAeTy(R->ft[0], a0, sizeof(a0)) || !cpAeTy(R->ft[1], a1, sizeof(a1))) asIs = true;
            else {
                const char *V = g_cps.rowVar, *M = g_cps.rowMap;
                bool ordered = !strncmp(mt, "map<", 4);
                snprintf(told, sizeof(told),
                         "type %s { %s: %s; %s: %s; } let %s: %s[] = []; loop %s in %s%s)%s { %s = %s + [new %s { %s: %s, %s: %s[%s] }]; }",
                         R->name, R->fn[0], a0, R->fn[1], a1, V, R->name, kv, ordered ? "sorted(keys(" : "keys(", M,
                         ordered ? ")" : "", V, V, R->name, R->fn[0], kv, R->fn[1], M, kv);
                bputf(&lb, "List<%s> %s = new ArrayList<>();", R->name, V);
                cpTell(l, l, 'T', told);
                snprintf(vt, sizeof(vt), "vector<%s>", R->name);
                cpVarSet(V, (int)strlen(V), vt);
            }
        } else if ((cpIs(0, "sort") || cpIs(0, "stable_sort") || (cpIs(0, "std") && cpIs(1, "::") &&
                                                                  (cpIs(2, "sort") || cpIs(2, "stable_sort")))) &&
                   cpSortStmt(ls, nl, l, a, b, &lb, &skipTo)) {
            /* told, or `Collections.sort(v);` */
        } else if (cpIs(0, "auto") && g_cpt[1].k == 'i' && cpIs(2, "=") &&
                   (cpIs(3, "max_element") || cpIs(3, "min_element") || cpIs(5, "max_element") || cpIs(5, "min_element")) &&
                   cpMaxStmt(ls, nl, l, a, b, &lb, &skipTo)) {
            /* told */
        } else {
            char ty[96];
            int e = cpType(0, ty, sizeof(ty));
            int h = e > 0 && e < g_cpn && g_cpt[e].k == 'i' ? cpHelper(g_cpt[e].a, g_cpt[e].n) : -1;
            if (depth == 0 && h >= 0 && cpIs(e + 1, "(")) {
                int end = cpBlockEnd(ls, nl, l);
                if (!end) asIs = true;
                else {
                    char why[200];
                    if (g_cps.hk[h] == 't')
                        snprintf(why, sizeof(why), "Aether has `trim(s)`, which takes the spaces off both ends of a text");
                    else
                        snprintf(why, sizeof(why), "Aether has `split(s, \",\")`, which cuts a text at each `,` into a `Text[]`");
                    cpTell(l, end, 'D', why);
                    skipTo = end;
                }
            } else if (depth == 0 && e > 0 && e < g_cpn && g_cpt[e].k == 'i' && cpIs(e + 1, "(")) {
                /* a function of the program's own */
                char jt[96];
                int c = cpClose(e + 1);
                if (c < 0 || !cpJava(ty, false, jt, sizeof(jt))) {
                    if (!strcmp(ty, "void") && c > 0) snprintf(jt, sizeof(jt), "void");
                    else asIs = true;
                }
                if (!asIs) {
                    bputf(&lb, "static %s %.*s(", jt, g_cpt[e].n, g_cpt[e].a);
                    for (int k = e + 2, np = 0; k < c; np++) {
                        char pt[96], pj[96];
                        int pe = cpType(k, pt, sizeof(pt));
                        while (pe > 0 && cpIs(pe, "&")) pe++;
                        if (pe < 0 || g_cpt[pe].k != 'i' || !cpJava(pt, false, pj, sizeof(pj))) {
                            asIs = true;
                            break;
                        }
                        bputf(&lb, "%s%s %.*s", np ? ", " : "", pj, g_cpt[pe].n, g_cpt[pe].a);
                        cpVarSet(g_cpt[pe].a, g_cpt[pe].n, pt);
                        k = pe + 1;
                        if (cpIs(k, ",")) k++;
                    }
                    bput(&lb, ")");
                    if (cpIs(c + 1, "{")) bput(&lb, " {");
                }
            } else if (cpIs(0, "for") && cpIs(1, "(")) {
                int c = cpClose(1);
                int colon = -1;
                for (int k = 2; c > 0 && k < c; k++)
                    if (cpIs(k, ":")) colon = k;
                if (c < 0) asIs = true;
                else if (colon > 0) {
                    /* a range `for`: over a list, or a map's `[k, v]` */
                    int k = 2;
                    while (cpIs(k, "const")) k++;
                    char vt[96] = "";
                    int te = cpType(k, vt, sizeof(vt));
                    if (te < 0) asIs = true;
                    else {
                        k = te;
                        while (cpIs(k, "&")) k++;
                        char ct[96];
                        int ce = cpChain(colon + 1, c, ct, sizeof(ct));
                        SBuf cb;
                        char cbuf[400];
                        binit(&cb, cbuf, sizeof(cbuf));
                        if (!cpExpr(colon + 1, c, &cb)) asIs = true;
                        else if (cpIs(k, "[") && cpIs(k + 4, "]") && cpIs(k + 2, ",") && k + 5 == colon && cpIsMapTy(ct) &&
                                 ce == c) {
                            char kt[96] = "", et[96] = "";
                            cpElem(ct, 1, kt, sizeof(kt));
                            cpElem(ct, 0, et, sizeof(et));
                            const CpTok *K = &g_cpt[k + 1], *V = &g_cpt[k + 3];
                            bputf(&lb, "for (var %.*s : %s.keySet()) { var %.*s = %s.get(%.*s);", K->n, K->a, cbuf, V->n, V->a,
                                  cbuf, K->n, K->a);
                            cpVarSet(K->a, K->n, kt);
                            cpVarSet(V->a, V->n, et);
                            if (!cpRangeBody(c, l, &lb, &closeNext)) asIs = true;
                        } else if (cpIs(k, "[") && cpIs(k + 4, "]") && cpIs(k + 2, ",") && k + 5 == colon && ce == c &&
                                   !strncmp(ct, "vector<", 7) && g_cps.rowTy[0] && !strncmp(ct + 7, g_cps.rowTy, strlen(g_cps.rowTy)) &&
                                   ct[7 + strlen(g_cps.rowTy)] == '>') {
                            /* `[name, total]` over the pairs' records: their two fields */
                            int rs = cpStructIdx(g_cps.rowTy, (int)strlen(g_cps.rowTy));
                            static const char *const rn[] = { "row", "entry", "pr", NULL };
                            const char *rv = cpFresh(rn);
                            const CpTok *K = &g_cpt[k + 1], *V = &g_cpt[k + 3];
                            if (rs < 0 || !rv) asIs = true;
                            else {
                                const CpStruct *R = &g_cps.st[rs];
                                bputf(&lb, "for (var %s : %s) { var %.*s = %s.%s; var %.*s = %s.%s;", rv, cbuf, K->n, K->a, rv,
                                      R->fn[0], V->n, V->a, rv, R->fn[1]);
                                cpVarSet(K->a, K->n, R->ft[0]);
                                cpVarSet(V->a, V->n, R->ft[1]);
                                if (!cpRangeBody(c, l, &lb, &closeNext)) asIs = true;
                            }
                        } else if (k + 1 == colon && g_cpt[k].k == 'i') {
                            char et[96] = "";
                            if (!strcmp(vt, "auto")) cpElem(ct, 0, et, sizeof(et));
                            else snprintf(et, sizeof(et), "%s", vt);
                            bputf(&lb, "for (var %.*s : %s) {", g_cpt[k].n, g_cpt[k].a, cbuf);
                            cpVarSet(g_cpt[k].a, g_cpt[k].n, et);
                            if (c + 1 < g_cpn && cpIs(c + 1, "{") && c + 2 < g_cpn) {
                                if (!cpExpr(c + 2, g_cpn, &lb)) asIs = true;
                            } else if (!cpRangeBody(c, l, &lb, &closeNext))
                                asIs = true;
                        } else
                            asIs = true;
                    }
                } else {
                    /* `for (int i = 0; i < n; i++)` */
                    char it[96], ij[96];
                    int ie = cpType(2, it, sizeof(it));
                    if (ie > 0 && g_cpt[ie].k == 'i') cpVarSet(g_cpt[ie].a, g_cpt[ie].n, it);
                    if (ie > 2 && g_cpt[ie].k == 'i' && cpIntTy(it) && cpJava(it, false, ij, sizeof(ij))) {
                        /* `for (size_t i = 0; ...)`: Java's `int` (a model tester's C++ series, walked ahead of round 1456) */
                        bputf(&lb, "for (%s ", ij);
                        if (!cpExpr(ie, g_cpn, &lb)) asIs = true;
                    } else if (!cpExpr(0, g_cpn, &lb))
                        asIs = true;
                    if (!cpIs(g_cpn - 1, "{") && !cpIs(g_cpn - 1, ";") && !cpIs(g_cpn - 1, "}")) {
                        bput(&lb, " {");
                        closeNext = true;
                    }
                }
            } else if (e > 0 && e < g_cpn && (g_cpt[e].k == 'i' || cpIs(e, "&")) && !cpIs(e + 1, "(") && !cpIs(0, "return")) {
                /* a declaration */
                int k = e;
                bool ref = false;
                while (cpIs(k, "&")) {
                    ref = true;
                    k++;
                }
                const CpTok *N = &g_cpt[k];
                char jt[96], vt[96];
                snprintf(vt, sizeof(vt), "%s", ty);
                if (N->k != 'i') asIs = true;
                else if (cpIs(k + 1, ";")) {
                    char z[96];
                    if (!cpJava(ty, false, jt, sizeof(jt)) || !strcmp(jt, "var")) asIs = true;
                    else if (cpJavaZero(ty, z, sizeof(z))) bputf(&lb, "%s %.*s = %s;", jt, N->n, N->a, z);
                    else bputf(&lb, "%s %.*s;", jt, N->n, N->a);
                } else if (cpIs(k + 1, "=") && cpIs(k + 2, "{") && !strncmp(ty, "vector<", 7) &&
                           cpJava(ty, false, jt, sizeof(jt))) {
                    /* `vector<string> lines = { ...` */
                    int c = cpClose(k + 2);
                    bputf(&lb, "%s %.*s = List.of(", jt, N->n, N->a);
                    int to = c > 0 ? c : g_cpn;
                    for (int x = k + 3; x < to; x++) cpPut(&lb, g_cpt[x].a, (size_t)g_cpt[x].n);
                    if (c > 0) cpPutS(&lb, ");");
                    else inInit = true;
                } else if (cpIs(k + 1, "=")) {
                    int ve = g_cpn - (cpIs(g_cpn - 1, ";") ? 1 : 0);
                    if (!strcmp(ty, "auto")) {
                        /* the type its value gives */
                        char ct[96] = "";
                        int h2 = g_cpt[k + 2].k == 'i' ? cpHelper(g_cpt[k + 2].a, g_cpt[k + 2].n) : -1;
                        if (h2 >= 0) snprintf(ct, sizeof(ct), "%s", g_cps.hk[h2] == 't' ? "string" : "vector<string>");
                        else if (cpIs(k + 2, "stoi")) snprintf(ct, sizeof(ct), "int");
                        else if (cpIs(k + 2, "stod")) snprintf(ct, sizeof(ct), "double");
                        else if (g_cpt[k + 2].k == 's') snprintf(ct, sizeof(ct), "string");
                        else if (cpChain(k + 2, ve, ct, sizeof(ct)) != ve) ct[0] = '\0';
                        snprintf(vt, sizeof(vt), "%s", ct);
                        snprintf(jt, sizeof(jt), "var");
                    } else if (!cpJava(ty, false, jt, sizeof(jt)))
                        asIs = true;
                    if (!asIs) {
                        char ct[96];
                        bool mapRef = ref && g_cpt[k + 2].k == 'i' && cpIsMapTy(cpVarTy(g_cpt[k + 2].a, g_cpt[k + 2].n)) &&
                                      cpIs(k + 3, "[") && cpClose(k + 3) == ve - 1;
                        if (mapRef) {
                            /* `Course &c = courses[course];`: C++'s `[]` makes the entry */
                            const CpTok *M = &g_cpt[k + 2];
                            int c = cpClose(k + 3);
                            char key[200], dv[300];
                            SBuf kb;
                            binit(&kb, key, sizeof(key));
                            const char *mt = cpVarTy(M->a, M->n);
                            if (c == k + 5 && (g_cpt[k + 4].k == 'i' || g_cpt[k + 4].k == 's') && cpElem(mt, 0, ct, sizeof(ct)) &&
                                cpAetherNew(ct, dv, sizeof(dv))) {
                                bputn(&kb, g_cpt[k + 4].a, (size_t)g_cpt[k + 4].n);
                                char pre[700];
                                snprintf(pre, sizeof(pre), "if !has(%.*s, %s) { %.*s[%s] = %s; }", M->n, M->a, key, M->n, M->a,
                                         key, dv);
                                cpPre(l, pre);
                                snprintf(g_cps.guard, sizeof(g_cps.guard), "%.*s[%s]", M->n, M->a, key);
                            } else
                                asIs = true;
                        }
                        if (!asIs) {
                            bputf(&lb, "%s %.*s = ", jt, N->n, N->a);
                            if (!cpExpr(k + 2, ve, &lb)) asIs = true;
                            else bput(&lb, ";");
                        }
                    }
                } else
                    asIs = true;
                if (!asIs) cpVarSet(N->a, N->n, vt);
            } else {
                /* a statement, or a one-line `if (...)`, `else` or `while (...)` and the statement it runs */
                int hd = -1;
                int k0 = cpIs(0, "}") ? 1 : 0;
                if ((cpIs(k0, "if") || cpIs(k0, "while")) && cpIs(k0 + 1, "(")) hd = cpClose(k0 + 1) + 1;
                else if (cpIs(k0, "else") && cpIs(k0 + 1, "if") && cpIs(k0 + 2, "(")) hd = cpClose(k0 + 2) + 1;
                else if (cpIs(k0, "else")) hd = k0 + 1;
                bool only = false;
                if (hd > 0 && hd < g_cpn && !cpIs(hd, "{") && cpIs(g_cpn - 1, ";")) {
                    bool brace = false;
                    for (int x = hd; x < g_cpn; x++)
                        if (cpIs(x, "{")) brace = true;
                    if (brace || !cpExpr(0, hd, &lb)) asIs = true;
                    else {
                        bput(&lb, " {");
                        if (!cpStmt(hd, g_cpn, l, &lb, &only) || only) asIs = true;
                        else bput(&lb, " }");
                    }
                } else if (hd < 0 && (cpIs(0, "cout") || (cpIs(0, "std") && cpIs(1, "::") && cpIs(2, "cout"))) &&
                           !cpIs(g_cpn - 1, ";")) {
                    /* a `cout` chain over lines: one `printf` on its first, the rest in its span (a model tester's C++ series, walked ahead of round 1454) */
                    int m2 = cpStmtEndLine(ls, nl, l);
                    if (m2 <= l || m2 > l + 6 || !cpLexLines(ls, l, m2) || !cpStmt(0, g_cpn, l, &lb, &only) || only) {
                        asIs = true;
                        cpLex(a, b);
                    } else {
                        if (l < g_tsSpanN) g_tsSpan[l] = m2;
                        skipTo = m2;
                    }
                } else if (!cpStmt(0, g_cpn, l, &lb, &only))
                    asIs = true;
                else if (only) {
                    char why[200];
                    snprintf(why, sizeof(why), CP_FMT_WHY, g_cps.prec);
                    cpTell(l, l, 'D', why);
                } else if (hd > 0 && hd == g_cpn) {
                    /* a header whose statement is the next line */
                    bput(&lb, " {");
                    closeNext = true;
                    goto told;
                }
            }
            if (!asIs && closeNext && !(cpIs(0, "for") || cpIs(0, "if") || cpIs(0, "while"))) {
                /* the one line of a `for` without braces */
                bput(&lb, " }");
                closeNext = false;
            }
        }
    told:
        if (asIs) {
            binit(&lb, line, sizeof(line));
            bputn(&lb, a, (size_t)(b - a));
        }
        /* a line that makes no map entry: the next one that reads it makes it */
        if (!g_cppPre[l] && !(lexed && g_cpn && g_cpt[0].k == 'i' && cpIsMapTy(cpVarTy(g_cpt[0].a, g_cpt[0].n))))
            g_cps.guard[0] = '\0';
        /* the depth of braces, in the Java, where an initializer's are a `List.of`'s parentheses */
        {
            const char *x = line, *xe = line + strlen(line);
            for (const char *c = x; c < xe; c++) {
                if (litAt(c, xe)) {
                    const char *y = litEnd(c, xe);
                    if (!y) break;
                    c = y - 1;
                    continue;
                }
                if (*c == '{') depth++;
                else if (*c == '}' && depth > 0) depth--;
            }
        }
        bputn(&o, ls[l], (size_t)(ind - ls[l]));
        bput(&o, line);
        if (l < nl) bput(&o, "\n");
    }
    free(ls);
    if (!o.ok) {
        free(out);
        return NULL;
    }
    g_cppText = out;
    return out;
}

/* what the rewrite told itself, over the reader's plan */
static void cppAfterPlan(SCx *cx) {
    int n0 = g_tsOrigN < cx->n ? g_tsOrigN : cx->n;
    for (int l = 1; l <= n0 && l < g_tsSpanN; l++) {
        int e = g_tsSpan[l];
        if (e <= l || e > n0) continue;
        cx->L[l].spanEnd = e;
        for (int k = l + 1; k <= e; k++) {
            cx->L[k].inSpan = l;
            cx->L[k].res = CS_R_SAME;
        }
    }
    for (int l = 1; l <= n0 && l < g_tsToldN; l++) {
        SLine *L = &cx->L[l];
        if (!g_tsTK[l]) continue;
        L->kind = CS_L_CODE;
        L->spanEnd = l < g_tsSpanN && g_tsSpan[l] > l ? g_tsSpan[l] : l;
        if (g_tsTK[l] == 'D') {
            L->res = CS_R_DEL;
            snprintf(L->why, sizeof(L->why), "%s", g_tsTold[l] ? g_tsTold[l] : "");
        } else if (g_tsTK[l] == 'T') {
            L->res = CS_R_OK;
            snprintf(L->xl, sizeof(L->xl), "%s", g_tsTold[l] ? g_tsTold[l] : "");
        } else if (g_tsTK[l] == 'F')
            L->res = CS_R_FAIL; /* a line the reader leaves as it is */
        else
            L->res = CS_R_SAME;
    }
    for (int l = 1; l <= n0 && l < g_cppPreN; l++) {
        SLine *L = &cx->L[l];
        if (!g_cppPre[l]) continue;
        if (L->res != CS_R_OK) {
            L->res = CS_R_FAIL;
            continue;
        }
        char tmp[SXL];
        int r = snprintf(tmp, sizeof(tmp), "%s %s", g_cppPre[l], L->xl);
        if (r > 0 && (size_t)r < sizeof(tmp)) memcpy(L->xl, tmp, (size_t)r + 1);
        else L->res = CS_R_FAIL;
    }
}

/* ---- Ruby: a whole program told line for line in Aether (a model tester's Ruby series, round 1410) ----
   The reader lexes the Ruby, learns the types its names hold over the whole program (a record's fields from
   `Rental.new(...)`, a def's parameters from its calls, a list's elements from `<<`, a hash's keys and values from
   `h[k] += v`), and tells each line itself, in the told tables, over blank Java. A line it cannot tell is left as
   Ruby, and the hint says so. */


typedef struct {
    const char *a;
    int n;
    char k; /* i name, C constant, n whole number, f real, s "text", q 'text', y :symbol, v @name, p punctuation */
} RbTok;

typedef struct {
    int l, m;   /* its first and last lines */
    int t0, t1; /* its tokens */
    char kind;  /* c comment, e `end`, E a brace block's `}`, d def, i if, u unless, w while, W until, f elsif,
                   l else, b a `do |x|` block, B a `{ |x|` block, r require, x what the reader does not take, s a statement */
    int depth;  /* the blocks open before it */
    int fn;     /* the def it is in, or -1 */
    int open;   /* an `end`'s opener; an opener's `end` */
    const char *ca, *cb; /* a comment line's text */
} RbSt;

typedef struct {
    char nm[32];
    char t[64];
    int fn;      /* its def, or -1 for the program's top */
    int from, to; /* the statements it is seen in */
    char dflt[32]; /* `Hash.new(0.0)`'s value */
    bool maybe;  /* nil when a parse fails or a def returns nil: told `let (x, xOk) = ...` */
    bool untold; /* its line is left as it is, so its `xOk` is not there */
    bool local;  /* a loop's or a block's name */
    bool param;  /* a def's parameter */
    char ok[40]; /* that `xOk` */
    char keysOf[32]; /* a loop's name over that hash's keys */
    bool fold;   /* a map of a def that gives nil, told as one loop with its `count(&:nil?)` and `compact` */
    bool clash;  /* Aether refuses the name where it is set: a name of the program's top */
} RbVar;

typedef struct {
    char nm[32];
    int np;
    char pn[8][32];
    char pt[8][64];
    char ret[64];
    bool nilRet, valRet;
    bool tailBlock, valUsed; /* its last statement is a block's `end`, whose value it gives; a call uses that value */
    int s0, s1; /* its `def` and `end` */
} RbFn;

typedef struct {
    char nm[32];
    int nf;
    char fn[12][32];
    char ft[12][64];
} RbRec;

typedef struct {
    int tok;    /* the text's token */
    int np;     /* its pieces: text, then a `#{...}`, ..., then text */
    const char *la[9];
    int ln[9];
    int e0[8], e1[8];
} RbInterp;

typedef struct {
    RbTok *tk;
    int ntk, ctk;
    RbSt *st;
    int ns;
    RbVar v[192];
    int nv;
    RbFn f[24];
    int nf;
    RbRec r[12];
    int nr;
    RbInterp in[96];
    int nin;
    char gen[64][32]; /* names the hint makes up */
    int ngen;
    const char *src;
} RbProg;

static PSCAL_THREAD_LOCAL RbProg *g_rp;
static PSCAL_THREAD_LOCAL int g_rbFn;     /* the def being read, or -1 */
static PSCAL_THREAD_LOCAL int g_rbSt;     /* the statement being read */
static PSCAL_THREAD_LOCAL bool g_rbInfer; /* a pass that learns types and tells nothing */
static PSCAL_THREAD_LOCAL SBuf *g_rbPre;  /* what a told line needs before it, or NULL where nothing may go */
static PSCAL_THREAD_LOCAL int g_rbCallTok = -1; /* a call that is a statement by itself */
static PSCAL_THREAD_LOCAL int g_rbDepth;        /* how deep the reader is: a thread's stack is small on iOS */

static bool rbPush(const char *a, int n, char k) {
    RbProg *P = g_rp;
    if (P->ntk >= P->ctk) {
        int c = P->ctk ? P->ctk * 2 : 1024;
        RbTok *t = (RbTok *)realloc(P->tk, (size_t)c * sizeof(RbTok));
        if (!t) return false;
        P->tk = t;
        P->ctk = c;
    }
    P->tk[P->ntk].a = a;
    P->tk[P->ntk].n = n;
    P->tk[P->ntk].k = k;
    P->ntk++;
    return true;
}

static const char *const kRbOps[] = { "**=", "<=>", "===", "...", "&&=", "||=", "**", "==", "!=", ">=", "<=", "&&",
                                       "||",  "<<",  "+=",  "-=",  "*=",  "/=",  "%=", "=>", "->", "..", "::", "&.",
                                       NULL };

/* a line's tokens from a to b; *cmt the `#` of a comment after them, or NULL; false for a text left open */
static bool rbLex(const char *a, const char *b, const char **cmt) {
    *cmt = NULL;
    const char *p = a;
    while (p < b) {
        char c = *p;
        if (c == ' ' || c == '\t' || c == '\r') {
            p++;
            continue;
        }
        if (c == '#') {
            *cmt = p;
            break;
        }
        if (c == '"' || c == '\'') {
            const char *s = p++;
            int d = 0;
            while (p < b) {
                if (*p == '\\' && p + 1 < b) {
                    p += 2;
                    continue;
                }
                if (c == '"' && *p == '#' && p + 1 < b && p[1] == '{') {
                    d++;
                    p += 2;
                    continue;
                }
                if (d && *p == '}') {
                    d--;
                    p++;
                    continue;
                }
                if (!d && *p == c) break;
                p++;
            }
            if (p >= b) return false;
            p++;
            if (!rbPush(s, (int)(p - s), c == '"' ? 's' : 'q')) return false;
            continue;
        }
        if (isdigit((unsigned char)c)) {
            const char *s = p;
            while (p < b && (isdigit((unsigned char)*p) || *p == '_')) p++;
            char k = 'n';
            if (p + 1 < b && *p == '.' && isdigit((unsigned char)p[1])) {
                p++;
                while (p < b && (isdigit((unsigned char)*p) || *p == '_')) p++;
                k = 'f';
            }
            if (!rbPush(s, (int)(p - s), k)) return false;
            continue;
        }
        if (isalpha((unsigned char)c) || c == '_' || c == '@' || c == '$') {
            const char *s = p++;
            while (p < b && (isalnum((unsigned char)*p) || *p == '_')) p++;
            if (c != '@' && c != '$' && p < b && (*p == '?' || *p == '!') && !(p + 1 < b && p[1] == '=')) p++;
            if (!rbPush(s, (int)(p - s), c == '@' || c == '$' ? 'v' : isupper((unsigned char)c) ? 'C' : 'i')) return false;
            continue;
        }
        if (c == ':' && p + 1 < b && (isalpha((unsigned char)p[1]) || p[1] == '_') &&
            !(p > a && (isalnum((unsigned char)p[-1]) || p[-1] == '_' || p[-1] == ')' || p[-1] == ']' || p[-1] == ':'))) {
            const char *s = p++;
            while (p < b && (isalnum((unsigned char)*p) || *p == '_')) p++;
            if (p < b && (*p == '?' || *p == '!')) p++;
            if (!rbPush(s, (int)(p - s), 'y')) return false;
            continue;
        }
        if (c == '%' && p + 2 < b && p[1] == 'w' && strchr("[(", p[2])) {
            /* `%w[jan feb mar]`, where a value goes: not after a value, where `%` is the remainder */
            const char *q = p;
            while (q > a && (q[-1] == ' ' || q[-1] == '\t')) q--;
            if (q == a || !(isalnum((unsigned char)q[-1]) || q[-1] == '_' || q[-1] == ')' || q[-1] == ']' || q[-1] == '"' ||
                             q[-1] == '\'')) {
                const char *e = memchr(p + 3, p[2] == '[' ? ']' : ')', (size_t)(b - p - 3));
                if (!e) return false;
                if (!rbPush(p, (int)(e + 1 - p), 'W')) return false;
                p = e + 1;
                continue;
            }
        }
        int L = 1;
        for (int i = 0; kRbOps[i]; i++) {
            size_t n = strlen(kRbOps[i]);
            if ((size_t)(b - p) >= n && !strncmp(p, kRbOps[i], n)) {
                L = (int)n;
                break;
            }
        }
        if (!rbPush(p, L, 'p')) return false;
        p += L;
    }
    return true;
}

static bool rbIs(int k, const char *s) {
    if (k < 0 || k >= g_rp->ntk) return false;
    const RbTok *t = &g_rp->tk[k];
    return (int)strlen(s) == t->n && !strncmp(t->a, s, (size_t)t->n) && t->k != 's' && t->k != 'q';
}

static bool rbAt(int k, int j, const char *s) { return k < j && rbIs(k, s); }

static char rbK(int k) { return k >= 0 && k < g_rp->ntk ? g_rp->tk[k].k : 0; }

static void rbTx(int k, char *o, size_t n) {
    const RbTok *t = &g_rp->tk[k];
    snprintf(o, n, "%.*s", t->n, t->a);
}

static bool rbSame(int k, const char *s, int n) {
    const RbTok *t = &g_rp->tk[k];
    return t->n == n && !strncmp(t->a, s, (size_t)n);
}

/* the bracket that closes the one at k, before j; -1 if none */
static int rbClose(int k, int j) {
    int d = 0;
    for (int x = k; x < j; x++) {
        if (rbK(x) != 'p') continue;
        if (rbIs(x, "(") || rbIs(x, "[") || rbIs(x, "{")) d++;
        else if (rbIs(x, ")") || rbIs(x, "]") || rbIs(x, "}")) {
            if (--d == 0) return x;
            if (d < 0) return -1;
        }
    }
    return -1;
}

/* the first token from k to j at bracket depth 0 that is s; -1 if none */
static int rbFind(int k, int j, const char *s) {
    int d = 0;
    for (int x = k; x < j; x++) {
        if (rbK(x) == 'p' && (rbIs(x, "(") || rbIs(x, "[") || rbIs(x, "{"))) d++;
        else if (rbK(x) == 'p' && (rbIs(x, ")") || rbIs(x, "]") || rbIs(x, "}"))) d--;
        else if (!d && rbIs(x, s)) return x;
    }
    return -1;
}

/* ---- types: Aether's words; "?" where the reader does not know yet ---- */

static bool rbKnown(const char *t) { return t[0] && !strchr(t, '?') && strcmp(t, "nil"); }
static bool rbIsList(const char *t) {
    size_t n = strlen(t);
    return n > 2 && !strcmp(t + n - 2, "[]");
}
static void rbElem(const char *t, char *o, size_t n) {
    size_t L = strlen(t);
    if (L > 2 && !strcmp(t + L - 2, "[]")) snprintf(o, n, "%.*s", (int)(L - 2), t);
    else snprintf(o, n, "?");
}
static bool rbIsMap(const char *t) { return !strncmp(t, "Map[", 4); }
static bool rbKV(const char *t, char *k, char *v, size_t n) {
    if (!rbIsMap(t)) return false;
    const char *p = t + 4;
    int d = 0;
    for (const char *q = p; *q; q++) {
        if (*q == '[') d++;
        else if (*q == ']') {
            if (!d) return false;
            d--;
        } else if (*q == ',' && !d) {
            snprintf(k, n, "%.*s", (int)(q - p), p);
            const char *vs = q + 2;
            size_t L = strlen(vs);
            if (L < 1) return false;
            snprintf(v, n, "%.*s", (int)(L - 1), vs);
            return true;
        }
    }
    return false;
}
static bool rbNum(const char *t) { return !strcmp(t, "Int") || !strcmp(t, "Real"); }

/* what both say: d's type with what s adds to it */
static void rbMerge(char *d, size_t n, const char *s) {
    if (!s[0] || !strcmp(s, "nil")) return;
    if (!d[0] || !strcmp(d, "?") || !strcmp(d, "nil")) {
        snprintf(d, n, "%s", s);
        return;
    }
    if (!strcmp(d, s)) return;
    if (!strcmp(d, "Int") && !strcmp(s, "Real")) {
        snprintf(d, n, "Real");
        return;
    }
    if (rbIsList(d) && rbIsList(s)) {
        char a[64], b[64];
        rbElem(d, a, sizeof(a));
        rbElem(s, b, sizeof(b));
        rbMerge(a, sizeof(a), b);
        snprintf(d, n, "%s[]", a);
        return;
    }
    char k1[64], v1[64], k2[64], v2[64];
    if (rbKV(d, k1, v1, sizeof(k1)) && rbKV(s, k2, v2, sizeof(k2))) {
        rbMerge(k1, sizeof(k1), k2);
        rbMerge(v1, sizeof(v1), v2);
        snprintf(d, n, "Map[%s, %s]", k1, v1);
        return;
    }
    if (strchr(d, '?') && !strchr(s, '?')) snprintf(d, n, "%s", s);
}

/* a value of type t that stands for none: `0`, `""`, `new Rental { }` */
static bool rbZero(const char *t, char *o, size_t n) {
    if (!strcmp(t, "Int")) snprintf(o, n, "0");
    else if (!strcmp(t, "Real")) snprintf(o, n, "0.0");
    else if (!strcmp(t, "Text")) snprintf(o, n, "\"\"");
    else if (!strcmp(t, "Bool")) snprintf(o, n, "false");
    else if (rbIsList(t)) snprintf(o, n, "[]");
    else if (rbIsMap(t)) snprintf(o, n, "{}");
    else if (rbKnown(t)) snprintf(o, n, "new %s { }", t);
    else return false;
    return true;
}

/* ---- the program's names ---- */

static int rbRecIdx(const char *a, int n) {
    for (int i = 0; i < g_rp->nr; i++)
        if ((int)strlen(g_rp->r[i].nm) == n && !strncmp(g_rp->r[i].nm, a, (size_t)n)) return i;
    return -1;
}

static int rbFnIdx(const char *a, int n) {
    for (int i = 0; i < g_rp->nf; i++)
        if ((int)strlen(g_rp->f[i].nm) == n && !strncmp(g_rp->f[i].nm, a, (size_t)n)) return i;
    return -1;
}

static RbVar *rbVarIn(const char *a, int n, int fn, int at) {
    RbVar *best = NULL;
    for (int i = 0; i < g_rp->nv; i++) {
        RbVar *v = &g_rp->v[i];
        if (v->fn != fn || (int)strlen(v->nm) != n || strncmp(v->nm, a, (size_t)n)) continue;
        if (at < v->from || at > v->to) continue;
        if (!best || v->from > best->from) best = v;
    }
    return best;
}

/* the name a at statement g_rbSt: the def's own, else a constant of the program's top */
static RbVar *rbVar(const char *a, int n) {
    RbVar *v = rbVarIn(a, n, g_rbFn, g_rbSt);
    if (!v && g_rbFn >= 0 && isupper((unsigned char)a[0])) v = rbVarIn(a, n, -1, g_rbSt);
    return v;
}

static RbVar *rbVarAdd(const char *a, int n, int fn, int from, int to) {
    for (int i = 0; i < g_rp->nv; i++) {
        RbVar *v = &g_rp->v[i];
        if (v->fn == fn && v->from == from && (int)strlen(v->nm) == n && !strncmp(v->nm, a, (size_t)n)) return v;
    }
    if (g_rp->nv >= (int)(sizeof(g_rp->v) / sizeof(g_rp->v[0])) || n >= 32) return NULL;
    RbVar *v = &g_rp->v[g_rp->nv++];
    memset(v, 0, sizeof(*v));
    snprintf(v->nm, sizeof(v->nm), "%.*s", n, a);
    v->fn = fn;
    v->from = from;
    v->to = to;
    return v;
}

/* a name of the program's top, a def's or a record's: Aether's locals may not take it, wherever it is declared */
static bool rbClashes(const char *nm) {
    for (int i = 0; i < g_rp->nv; i++) {
        const RbVar *v = &g_rp->v[i];
        if (v->fn == -1 && !v->local && g_rp->st[v->from].depth == 0 && !strcmp(v->nm, nm)) return true;
    }
    for (int i = 0; i < g_rp->nf; i++)
        if (!strcmp(g_rp->f[i].nm, nm)) return true;
    for (int i = 0; i < g_rp->nr; i++)
        if (!strcmp(g_rp->r[i].nm, nm)) return true;
    return false;
}

/* whether a loop's name at token k may be declared here: not a name already in reach, nor one of the top's */
static bool rbLoopNameOk(int k) {
    if (g_rbInfer) return true;
    const RbTok *t = &g_rp->tk[k];
    for (int i = 0; i < g_rp->nv; i++) {
        const RbVar *v = &g_rp->v[i];
        if (v->fn == g_rbFn && v->from < g_rbSt && g_rbSt <= v->to && (int)strlen(v->nm) == t->n && !strncmp(v->nm, t->a, (size_t)t->n))
            return false;
    }
    char nm[40];
    rbTx(k, nm, sizeof(nm));
    return !rbClashes(nm);
}

/* whether the program or the hint already has the name */
static bool rbTaken(const char *nm) {
    size_t n = strlen(nm);
    for (int k = 0; k < g_rp->ntk; k++) {
        const RbTok *t = &g_rp->tk[k];
        if ((t->k == 'i' || t->k == 'C') && (size_t)t->n == n && !strncmp(t->a, nm, n)) return true;
    }
    for (int i = 0; i < g_rp->ngen; i++)
        if (!strcmp(g_rp->gen[i], nm)) return true;
    for (int i = 0; i < g_rp->nr; i++)
        if (!strcmp(g_rp->r[i].nm, nm)) return true;
    static const char *const kw[] = { "let", "fn", "ret", "loop", "in", "type", "new", "fx", "if", "else", "while",
                                      "break", "continue", "true", "false", "div", "and", "or", "not", "const", NULL };
    for (int i = 0; kw[i]; i++)
        if (!strcmp(kw[i], nm)) return true;
    return false;
}

/* a name of the hint's own: base, else base2, base3 ... */
static const char *rbGen(const char *base) {
    static PSCAL_THREAD_LOCAL char nm[40];
    snprintf(nm, sizeof(nm), "%s", base);
    for (int i = 2; rbTaken(nm) && i < 50; i++) snprintf(nm, sizeof(nm), "%s%d", base, i);
    if (!g_rbInfer && g_rp->ngen < 64) snprintf(g_rp->gen[g_rp->ngen++], 32, "%s", nm);
    return nm;
}

/* a loop's name of the hint's own, the same in every loop: x, el, item */
static const char *rbLoopName(void) {
    static const char *const c[] = { "x", "el", "item", "elem", NULL };
    for (int i = 0; c[i]; i++) {
        size_t n = strlen(c[i]);
        bool used = false;
        for (int k = 0; k < g_rp->ntk && !used; k++) {
            const RbTok *t = &g_rp->tk[k];
            if (t->k == 'i' && (size_t)t->n == n && !strncmp(t->a, c[i], n)) used = true;
        }
        if (!used) return c[i];
    }
    return NULL;
}

static RbInterp *rbInterpOf(int tok) {
    for (int i = 0; i < g_rp->nin; i++)
        if (g_rp->in[i].tok == tok) return &g_rp->in[i];
    return NULL;
}

/* ---- expressions ---- */

typedef struct {
    char s[SXL];
    char t[64];
    int p;  /* 9 a value, 8 `!x`, 6 `*`, 5 `+`, 4 `<`, 3 `==`, 2 `&&`, 1 `||` */
    RbVar *var; /* a name that holds nil when a parse failed */
    bool nil;
} RbV;

static bool rbExpr(int i, int j, RbV *v);
static bool rbBinary(int *k, int j, int min, RbV *v);
static bool rbStmt(int i, int j, SBuf *o);

static RbV *rbNew(void) { return (RbV *)calloc(1, sizeof(RbV)); }

static void rbSet(RbV *v, const char *t, int p, const char *fmt, ...) {
    char tmp[SXL];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    snprintf(v->s, sizeof(v->s), "%s", tmp);
    snprintf(v->t, sizeof(v->t), "%s", t);
    v->p = p;
    v->var = NULL;
    v->nil = false;
}

/* v in parentheses when its operator binds less than p */
static void rbParen(RbV *v, int p) {
    if (v->p >= p) return;
    char tmp[SXL];
    snprintf(tmp, sizeof(tmp), "(%s)", v->s);
    snprintf(v->s, sizeof(v->s), "%s", tmp);
    v->p = 9;
}

/* an `Int` where a `Real` goes: `real(n)` */
static void rbReal(RbV *v) {
    if (strcmp(v->t, "Int")) return;
    char tmp[SXL];
    bool lit = v->s[0] != '\0';
    for (const char *c = v->s; *c; c++)
        if (!isdigit((unsigned char)*c)) lit = false;
    snprintf(tmp, sizeof(tmp), lit ? "%s.0" : "real(%s)", v->s);
    snprintf(v->s, sizeof(v->s), "%s", tmp);
    snprintf(v->t, sizeof(v->t), "Real");
    v->p = 9;
}

/* the negation of a condition: `a != b` for `a == b`, `!x` for `x`, `!(...)` */
static void rbNot(RbV *v) {
    static const char *const ops[][2] = { { " == ", " != " }, { " != ", " == " }, { " <= ", " > " },
                                           { " >= ", " < " }, { " < ", " >= " }, { " > ", " <= " } };
    if (v->p == 3 || v->p == 4) {
        /* one comparison: its other operator */
        int at = -1, which = -1, d = 0;
        for (int i = 0; v->s[i]; i++) {
            char c = v->s[i];
            if (c == '"') {
                for (i++; v->s[i] && v->s[i] != '"'; i++)
                    if (v->s[i] == '\\' && v->s[i + 1]) i++;
                if (!v->s[i]) break;
                continue;
            }
            if (c == '(' || c == '[') d++;
            else if (c == ')' || c == ']') d--;
            else if (!d)
                for (int k = 0; k < 6; k++)
                    if (!strncmp(v->s + i, ops[k][0], strlen(ops[k][0]))) {
                        if (at >= 0) at = -2;
                        else if (at == -1) at = i, which = k;
                        break;
                    }
        }
        if (at >= 0) {
            char tmp[SXL];
            snprintf(tmp, sizeof(tmp), "%.*s%s%s", at, v->s, ops[which][1], v->s + at + strlen(ops[which][0]));
            snprintf(v->s, sizeof(v->s), "%s", tmp);
            return;
        }
    }
    if (v->p == 8 && v->s[0] == '!') {
        char tmp[SXL];
        snprintf(tmp, sizeof(tmp), "%s", v->s + 1);
        snprintf(v->s, sizeof(v->s), "%s", tmp);
        v->p = 9;
        return;
    }
    rbParen(v, 8);
    char tmp[SXL];
    snprintf(tmp, sizeof(tmp), "!%s", v->s);
    snprintf(v->s, sizeof(v->s), "%s", tmp);
    v->p = 8;
}

/* a double-quoted text with `#{...}` in it */
static bool rbHasInterp(int k) {
    const RbTok *t = &g_rp->tk[k];
    if (t->k != 's') return false;
    for (int i = 1; i + 1 < t->n; i++) {
        if (t->a[i] == '\\') {
            i++;
            continue;
        }
        if (t->a[i] == '#' && t->a[i + 1] == '{') return true;
    }
    return false;
}

/* a text token's Aether: 'x' in double quotes */
static void rbTextLit(int k, char *o, size_t n) {
    const RbTok *t = &g_rp->tk[k];
    if (t->k == 's') {
        snprintf(o, n, "%.*s", t->n, t->a);
        return;
    }
    SBuf b;
    binit(&b, o, n);
    bput(&b, "\"");
    for (int i = 1; i < t->n - 1; i++) {
        char c = t->a[i];
        if (c == '\\' && i + 1 < t->n - 1 && (t->a[i + 1] == '\'' || t->a[i + 1] == '\\')) {
            c = t->a[++i];
            bput(&b, c == '\\' ? "\\\\" : "'");
        } else if (c == '\\') bput(&b, "\\\\");
        else if (c == '"') bput(&b, "\\\"");
        else bputn(&b, &c, 1);
    }
    bput(&b, "\"");
}

/* the arguments between ( at k and its ) at c: their tokens' bounds */
static int rbArgs(int k, int c, int *as, int *ae, int max) {
    int n = 0, s = k + 1;
    if (s == c) return 0;
    for (int x = s; x <= c; x++) {
        if (x < c && rbK(x) == 'p' && (rbIs(x, "(") || rbIs(x, "[") || rbIs(x, "{"))) {
            int e = rbClose(x, c);
            if (e < 0) return -1;
            x = e;
            continue;
        }
        if (x == c || (rbK(x) == 'p' && rbIs(x, ","))) {
            if (n >= max || x == s) return -1;
            as[n] = s;
            ae[n] = x;
            n++;
            s = x + 1;
        }
    }
    return n;
}

/* `format("%s: %.2f", a, b)`'s pieces, each a text or a value; for println its arguments, else one text; without the
   last `trim` characters of the format (printf's `\n`) */
static bool rbFormat(int fk, int *as, int *ae, int na, bool args, int trim, RbV *v) {
    const RbTok *f = &g_rp->tk[fk];
    if (f->k != 's' && f->k != 'q') return false;
    if (rbHasInterp(fk)) return false;
    SBuf o;
    binit(&o, v->s, sizeof(v->s));
    int ai = 0, np = 0;
    char lit[400];
    size_t ln = 0;
    int end = f->n - 1 - trim;
    if (end < 1) return false;
    for (int i = 1; i <= end; i++) {
        char c = i < end ? f->a[i] : 0;
        bool flush = !c;
        RbV *x = NULL;
        if (c == '%') {
            int q = i + 1;
            if (q < end && f->a[q] == '%') {
                if (ln + 2 < sizeof(lit)) lit[ln++] = '%';
                i = q;
                continue;
            }
            int prec = -1;
            if (q < end && f->a[q] == '.') {
                prec = 0;
                for (q++; q < end && isdigit((unsigned char)f->a[q]); q++) prec = prec * 10 + (f->a[q] - '0');
            }
            char conv = q < end ? f->a[q] : 0;
            if (ai >= na || !strchr("sdif", conv) || !conv) return false;
            x = rbNew();
            if (!x || !rbExpr(as[ai], ae[ai], x)) {
                free(x);
                return false;
            }
            ai++;
            if (conv == 'f') {
                if (!g_rbInfer && !rbNum(x->t)) {
                    free(x);
                    return false;
                }
                rbReal(x);
                char tmp[SXL];
                snprintf(tmp, sizeof(tmp), "format_float(%s, %d)", x->s, prec < 0 ? 6 : prec);
                snprintf(x->s, sizeof(x->s), "%s", tmp);
                snprintf(x->t, sizeof(x->t), "Text");
            } else if (prec >= 0 || (!g_rbInfer && conv != 's' && strcmp(x->t, "Int"))) {
                /* `%d` of a Real drops its fraction */
                free(x);
                return false;
            }
            i = q;
            flush = true;
        } else if (c) {
            if (c == '\\' && f->k == 'q') {
                if (ln + 3 < sizeof(lit)) lit[ln++] = '\\', lit[ln++] = '\\';
            } else if (c == '\\' && i + 1 < end) {
                if (ln + 3 < sizeof(lit)) lit[ln++] = c, lit[ln++] = f->a[++i];
            } else if (c == '"') {
                if (ln + 3 < sizeof(lit)) lit[ln++] = '\\', lit[ln++] = '"';
            } else if (ln + 2 < sizeof(lit))
                lit[ln++] = c;
        }
        if (flush && ln) {
            bputf(&o, "%s\"%.*s\"", np ? (args ? ", " : " + ") : "", (int)ln, lit);
            np++;
            ln = 0;
        }
        if (x) {
            if (!args && !strcmp(x->t, "Int")) {
                char tmp[SXL];
                snprintf(tmp, sizeof(tmp), "int_to_text(%s)", x->s);
                snprintf(x->s, sizeof(x->s), "%s", tmp);
            } else if (!args && strcmp(x->t, "Text") && !g_rbInfer) {
                free(x);
                return false;
            }
            if (!args) rbParen(x, 6);
            bputf(&o, "%s%s", np ? (args ? ", " : " + ") : "", x->s);
            np++;
            free(x);
        }
    }
    if (ai != na) return false;
    if (!np) bput(&o, "\"\"");
    snprintf(v->t, sizeof(v->t), "Text");
    v->p = np > 1 ? 5 : 9;
    v->var = NULL;
    return o.ok;
}

/* a text with `#{...}` in it: its pieces, as println's arguments or joined with `+` */
static bool rbInterp(int k, bool args, RbV *v) {
    RbInterp *in = rbInterpOf(k);
    if (!in) return false;
    SBuf o;
    binit(&o, v->s, sizeof(v->s));
    int np = 0;
    for (int i = 0; i < in->np; i++) {
        if (in->ln[i]) {
            bputf(&o, "%s\"%.*s\"", np ? (args ? ", " : " + ") : "", in->ln[i], in->la[i]);
            np++;
        }
        if (i == in->np - 1) break;
        RbV *x = rbNew();
        if (!x || !rbExpr(in->e0[i], in->e1[i], x)) {
            free(x);
            return false;
        }
        if (!args && !strcmp(x->t, "Int")) {
            char tmp[SXL];
            snprintf(tmp, sizeof(tmp), "int_to_text(%s)", x->s);
            snprintf(x->s, sizeof(x->s), "%s", tmp);
        } else if (!g_rbInfer && ((!args && strcmp(x->t, "Text")) || !rbKnown(x->t) || rbIsList(x->t) || rbIsMap(x->t))) {
            free(x);
            return false;
        }
        if (!args) rbParen(x, 6);
        bputf(&o, "%s%s", np ? (args ? ", " : " + ") : "", x->s);
        np++;
        free(x);
    }
    if (!np) bput(&o, "\"\"");
    snprintf(v->t, sizeof(v->t), "Text");
    v->p = np > 1 ? 5 : 9;
    v->var = NULL;
    return o.ok;
}

/* `{ |a, b| body }` or `(&:name)` after a method at k: the parameters' tokens and the body's bounds */
typedef struct {
    int np;
    int pk[3]; /* the parameters' tokens */
    int b0, b1; /* the body */
    int sym;   /* `&:name`'s token, or -1 */
    int end;   /* the token after it */
} RbBlk;

static bool rbBlock(int k, int j, RbBlk *b) {
    memset(b, 0, sizeof(*b));
    b->sym = -1;
    if (rbAt(k, j, "(") && rbAt(k + 1, j, "&") && rbK(k + 2) == 'y' && rbAt(k + 3, j, ")")) {
        b->sym = k + 2;
        b->end = k + 4;
        return true;
    }
    if (!rbAt(k, j, "{")) return false;
    int c = rbClose(k, j);
    if (c < 0) return false;
    int x = k + 1;
    if (rbAt(x, c, "|")) {
        for (x++; x < c && !rbIs(x, "|"); x++) {
            if (rbK(x) == 'i' && b->np < 3) b->pk[b->np++] = x;
            else if (!rbIs(x, ",")) return false;
        }
        if (x >= c) return false;
        x++;
    }
    b->b0 = x;
    b->b1 = c;
    b->end = c + 1;
    return true;
}

/* a block's parameter as a name of the program for the statement being read */
static RbVar *rbBind(int pk, const char *t) {
    RbVar *v = rbVarAdd(g_rp->tk[pk].a, g_rp->tk[pk].n, g_rbFn, g_rbSt, g_rbSt);
    if (v) {
        v->local = true;
        rbMerge(v->t, sizeof(v->t), t);
    }
    return v;
}

/* the value of `&:name` or of a block's body for the element in x: `trim(x)`, `x.days` */
static bool rbBlockValue(const RbBlk *b, const char *x, const char *et, RbV *v) {
    if (b->sym >= 0) {
        char m[32];
        rbTx(b->sym, m, sizeof(m));
        const char *nm = m + 1;
        if (!strcmp(nm, "strip")) rbSet(v, "Text", 9, "trim(%s)", x);
        else if (!strcmp(nm, "downcase")) rbSet(v, "Text", 9, "lower(%s)", x);
        else if (!strcmp(nm, "upcase")) rbSet(v, "Text", 9, "upper(%s)", x);
        else if (!strcmp(nm, "to_s") && !strcmp(et, "Int")) rbSet(v, "Text", 9, "int_to_text(%s)", x);
        else if (!strcmp(nm, "to_f") && !strcmp(et, "Int")) rbSet(v, "Real", 9, "real(%s)", x);
        else {
            int r = rbRecIdx(et, (int)strlen(et));
            if (r < 0) return false;
            for (int f = 0; f < g_rp->r[r].nf; f++)
                if (!strcmp(g_rp->r[r].fn[f], nm)) {
                    rbSet(v, g_rp->r[r].ft[f], 9, "%s.%s", x, nm);
                    return true;
                }
            return false;
        }
        return true;
    }
    if (b->np != 1) return false;
    /* the body with its parameter as x: the parameter keeps its own name when the program's is free */
    rbBind(b->pk[0], et);
    if (!rbExpr(b->b0, b->b1, v)) return false;
    return true;
}

static PSCAL_THREAD_LOCAL const char *g_rbInto; /* the name an assignment builds its list or hash into, or NULL */
static PSCAL_THREAD_LOCAL int g_rbIntoI, g_rbIntoJ;
static PSCAL_THREAD_LOCAL bool g_rbBuilt;      /* the assignment's value was built into its name */

/* a name that holds nil when a parse failed, as a condition: its `xOk` */
static void rbCond(RbV *v) {
    if (v->var && strcmp(v->t, "Bool")) rbSet(v, "Bool", 9, "%s", v->var->ok);
}

/* a loop before the told line that builds what a block over a list gives: `map`, `select`, `reject`, `sum`,
   `count`, `max_by`, `min_by`, `group_by`; into the assignment's own name where the value is the whole of it */
static bool rbBuild(const RbV *recv, const char *m, const RbBlk *b, bool whole, RbV *v) {
    char et[64];
    rbElem(recv->t, et, sizeof(et));
    if (!g_rbInfer && !rbKnown(et)) return false;
    const char *lv = b->np ? NULL : rbLoopName();
    char lvb[32];
    if (b->np) {
        rbTx(b->pk[0], lvb, sizeof(lvb));
        lv = lvb;
        if (!rbLoopNameOk(b->pk[0])) return false;
    }
    if (!lv) return false;
    RbV *e = rbNew();
    if (!e) return false;
    SBuf *pre = g_rbPre;
    g_rbPre = NULL; /* a loop the block's value needs would go before this one */
    bool ok = rbBlockValue(b, lv, et, e);
    g_rbPre = pre;
    if (!ok && !g_rbInfer) {
        free(e);
        return false;
    }
    char rt[64] = "?";
    const char *kind = NULL;
    if (!strcmp(m, "map") || !strcmp(m, "collect")) snprintf(rt, sizeof(rt), "%s[]", e->t), kind = "map";
    else if (!strcmp(m, "select") || !strcmp(m, "filter") || !strcmp(m, "reject"))
        snprintf(rt, sizeof(rt), "%s[]", et), kind = m[0] == 'r' ? "reject" : "select";
    else if (!strcmp(m, "sum")) snprintf(rt, sizeof(rt), "%s", e->t), kind = "sum";
    else if (!strcmp(m, "count")) snprintf(rt, sizeof(rt), "Int"), kind = "count";
    else if (!strcmp(m, "max_by") || !strcmp(m, "min_by")) snprintf(rt, sizeof(rt), "%s", et), kind = m;
    else if (!strcmp(m, "group_by")) snprintf(rt, sizeof(rt), "Map[%s, %s[]]", e->t, et), kind = "group";
    if (!kind) {
        free(e);
        return false;
    }
    if (g_rbInfer) {
        rbSet(v, rt, 9, "%s", recv->s);
        free(e);
        return true;
    }
    if (!g_rbPre || !rbKnown(rt) || (!strcmp(kind, "sum") && !rbNum(e->t)) ||
        ((!strcmp(kind, "select") || !strcmp(kind, "reject") || !strcmp(kind, "count")) && strcmp(e->t, "Bool"))) {
        free(e);
        return false;
    }
    bool into = whole && g_rbInto;
    char nm[40];
    if (into) snprintf(nm, sizeof(nm), "%s", g_rbInto);
    else {
        const char *base = !strcmp(kind, "sum") ? "total" : !strcmp(kind, "count") ? "count" : !strcmp(kind, "group") ? "groups"
                           : !strcmp(kind, "map") ? "mapped" : !strcmp(kind, "max_by") ? "best" : !strcmp(kind, "min_by") ? "least"
                                                                                                                         : "kept";
        snprintf(nm, sizeof(nm), "%s", rbGen(base));
    }
    char rs[SXL];
    snprintf(rs, sizeof(rs), "%s", recv->s);
    if (!strcmp(kind, "map")) bputf(g_rbPre, "let %s: %s = []; loop %s in %s { %s = %s + [%s]; } ", nm, rt, lv, rs, nm, nm, e->s);
    else if (!strcmp(kind, "select") || !strcmp(kind, "reject")) {
        if (kind[0] == 'r') rbNot(e);
        bputf(g_rbPre, "let %s: %s = []; loop %s in %s { if %s { %s = %s + [%s]; } } ", nm, rt, lv, rs, e->s, nm, nm, lv);
    } else if (!strcmp(kind, "sum"))
        bputf(g_rbPre, "let %s: %s = %s; loop %s in %s { %s += %s; } ", nm, rt, strcmp(rt, "Real") ? "0" : "0.0", lv, rs, nm, e->s);
    else if (!strcmp(kind, "count")) bputf(g_rbPre, "let %s: Int = 0; loop %s in %s { if %s { %s += 1; } } ", nm, lv, rs, e->s, nm);
    else if (!strcmp(kind, "group")) {
        rbParen(e, 9);
        bputf(g_rbPre, "let %s: %s = {}; loop %s in %s { %s[%s] = get(%s, %s, []) + [%s]; } ", nm, rt, lv, rs, nm, e->s, nm, e->s, lv);
    } else {
        /* the first largest (smallest): only a field's value, which reads the same for the one kept */
        if (b->sym < 0 || !rbNum(e->t)) {
            free(e);
            return false;
        }
        char f[32];
        rbTx(b->sym, f, sizeof(f));
        bputf(g_rbPre, "let %s: %s = %s[0]; loop %s in %s { if %s %s %s.%s { %s = %s; } } ", nm, rt, rs, lv, rs, e->s,
              kind[1] == 'a' ? ">" : "<", nm, f + 1, nm, lv);
    }
    if (into) g_rbBuilt = true;
    rbSet(v, rt, 9, "%s", nm);
    free(e);
    return true;
}

/* `sort_by { |r| [-r.total, r.name] }` over a list of records: `sorted_by_desc(sorted_by(rs, "name"), "total")`;
   over texts or numbers, `{ |w| w }` is `sorted` and `{ |n| -n }` `sorted_desc` */
static bool rbSortBy(const RbV *recv, const RbBlk *b, RbV *v) {
    char et[64];
    rbElem(recv->t, et, sizeof(et));
    if (g_rbInfer) {
        rbSet(v, recv->t, 9, "%s", recv->s);
        return true;
    }
    int keys[4][2], nk = 0; /* token bounds of each key, minus sign included */
    if (b->sym >= 0) {
        keys[0][0] = b->sym;
        keys[0][1] = b->sym + 1;
        nk = 1;
    } else if (b->np == 1) {
        int i = b->b0, j = b->b1;
        if (rbAt(i, j, "[") && rbClose(i, j) == j - 1) {
            int as[4], ae[4];
            int n = rbArgs(i, j - 1, as, ae, 4);
            if (n < 1) return false;
            for (int q = 0; q < n; q++) keys[q][0] = as[q], keys[q][1] = ae[q];
            nk = n;
        } else {
            keys[0][0] = i;
            keys[0][1] = j;
            nk = 1;
        }
    } else
        return false;
    char out[SXL];
    snprintf(out, sizeof(out), "%s", recv->s);
    for (int q = nk - 1; q >= 0; q--) {
        int i = keys[q][0], j = keys[q][1];
        bool desc = rbAt(i, j, "-");
        if (desc) i++;
        char field[32] = "";
        if (b->sym >= 0) rbTx(b->sym, field, sizeof(field)), memmove(field, field + 1, strlen(field));
        else if (j - i == 3 && rbSame(i, g_rp->tk[b->pk[0]].a, g_rp->tk[b->pk[0]].n) && rbIs(i + 1, ".") && rbK(i + 2) == 'i')
            rbTx(i + 2, field, sizeof(field));
        else if (!(j - i == 1 && rbSame(i, g_rp->tk[b->pk[0]].a, g_rp->tk[b->pk[0]].n)))
            return false;
        char tmp[SXL];
        if (field[0]) {
            int r = rbRecIdx(et, (int)strlen(et));
            bool has = false;
            for (int f = 0; r >= 0 && f < g_rp->r[r].nf; f++)
                if (!strcmp(g_rp->r[r].fn[f], field) && (rbNum(g_rp->r[r].ft[f]) || !strcmp(g_rp->r[r].ft[f], "Text"))) has = true;
            if (!has) return false;
            snprintf(tmp, sizeof(tmp), "%s(%s, \"%s\")", desc ? "sorted_by_desc" : "sorted_by", out, field);
        } else {
            if (!rbNum(et) && strcmp(et, "Text")) return false;
            if (desc && !rbNum(et)) return false;
            snprintf(tmp, sizeof(tmp), "%s(%s)", desc ? "sorted_desc" : "sorted", out);
        }
        snprintf(out, sizeof(out), "%s", tmp);
    }
    rbSet(v, recv->t, 9, "%s", out);
    return true;
}

/* `xs.tally`: a hash of each element's count, built in a loop before the told line */
static bool rbTally(RbV *v, const char *et, bool whole) {
    char t[96];
    snprintf(t, sizeof(t), "Map[%s, Int]", et);
    if (g_rbInfer) {
        rbSet(v, t, 9, "%s", v->s);
        return true;
    }
    if (!g_rbPre || !rbKnown(et) || (strcmp(et, "Text") && strcmp(et, "Int"))) return false;
    const char *lv = rbLoopName();
    if (!lv) return false;
    char nm[40], rs[SXL];
    snprintf(nm, sizeof(nm), "%s", whole && g_rbInto ? g_rbInto : rbGen("counts"));
    snprintf(rs, sizeof(rs), "%s", v->s);
    bputf(g_rbPre, "let %s: %s = {}; loop %s in %s { %s[%s] = get(%s, %s, 0) + 1; } ", nm, t, lv, rs, nm, lv, nm, lv);
    if (whole && g_rbInto) g_rbBuilt = true;
    rbSet(v, t, 9, "%s", nm);
    return true;
}

static bool rbBody(int i, int j, SBuf *o);

/* the text t with the name a, where it is a name and not in a text, as b */
static void rbRename(const char *t, const char *a, const char *b, char *o, size_t n) {
    SBuf r;
    binit(&r, o, n);
    size_t al = strlen(a);
    for (const char *p = t; *p;) {
        if (*p == '"') {
            const char *q = p + 1;
            while (*q && *q != '"') q += q[0] == '\\' && q[1] ? 2 : 1;
            if (*q) q++;
            bputn(&r, p, (size_t)(q - p));
            p = q;
            continue;
        }
        if (!strncmp(p, a, al) && !(isalnum((unsigned char)p[al]) || p[al] == '_') &&
            !(p > t && (isalnum((unsigned char)p[-1]) || p[-1] == '_' || p[-1] == '.'))) {
            bput(&r, b);
            p += al;
            continue;
        }
        bputn(&r, p, 1);
        p++;
    }
}

/* `h = xs.each_with_object(Hash.new(0.0)) { |x, acc| acc[x.k] += x.v }`: `let h: Map[Text, Real] = {};` and a loop
   over xs whose body is the block's, with acc as h */
static bool rbWithObject(RbV *v, int ia, int ja, const RbV *init, const RbBlk *b, bool whole) {
    char et[64];
    rbElem(v->t, et, sizeof(et));
    if (b->sym >= 0 || b->np != 2 || (!rbIsMap(init->t) && !rbIsList(init->t))) return false;
    if (!g_rbInfer && (!rbKnown(et) || !whole || !g_rbInto || !g_rbPre)) return false;
    const char *into = g_rbInto;
    RbVar *X = rbBind(b->pk[0], et), *A = rbBind(b->pk[1], init->t);
    if (!X || !A || !rbLoopNameOk(b->pk[0])) return false;
    if (rbAt(ia, ja, "Hash") && rbAt(ia + 1, ja, ".") && rbAt(ia + 2, ja, "new") && rbAt(ia + 3, ja, "(") && rbClose(ia + 3, ja) == ja - 1 &&
        ja - ia > 5 && !A->dflt[0]) {
        RbV *d = rbNew();
        if (d && rbExpr(ia + 4, ja - 1, d) && strlen(d->s) < sizeof(A->dflt)) snprintf(A->dflt, sizeof(A->dflt), "%s", d->s);
        free(d);
    }
    char body[SXL];
    SBuf bb;
    binit(&bb, body, sizeof(body));
    bool built = g_rbBuilt;
    bool ok = rbBody(b->b0, b->b1, &bb) && bb.ok;
    g_rbInto = into;
    g_rbBuilt = built;
    if (g_rbInfer) {
        rbSet(v, A->t, 9, "%s", v->s);
        return true;
    }
    if (!ok || !rbKnown(A->t)) return false;
    char ren[SXL], rs[SXL];
    rbRename(body, A->nm, into, ren, sizeof(ren));
    snprintf(rs, sizeof(rs), "%s", v->s);
    bputf(g_rbPre, "let %s: %s = %s; loop %s in %s { %s } ", into, A->t, init->s, X->nm, rs, ren);
    g_rbBuilt = true;
    rbSet(v, A->t, 9, "%s", into);
    return true;
}

/* method m on v, with its arguments and block */
static bool rbMethod(RbV *v, const char *m, int *as, int *ae, int na, const RbBlk *b, bool whole) {
    const char *T = v->t;
    char S[SXL];
    RbV *a0 = NULL;
    bool ok = false;
    if (na > 0) {
        a0 = rbNew();
        if (!a0 || !rbExpr(as[0], ae[0], a0)) {
            free(a0);
            return false;
        }
    }
#define RB_DONE(x)                                                                                                     \
    do {                                                                                                               \
        ok = (x);                                                                                                      \
        goto out;                                                                                                      \
    } while (0)
    if (!strcmp(m, "nil?") && !na && !b) {
        if (!v->var) RB_DONE(g_rbInfer);
        rbSet(v, "Bool", 8, "!%s", v->var->ok);
        RB_DONE(true);
    }
    if (!rbKnown(T) && !rbIsList(T) && !rbIsMap(T)) {
        if (!g_rbInfer) RB_DONE(false);
        rbSet(v, "?", 9, "%s", v->s);
        RB_DONE(true);
    }
    rbParen(v, 9);
    snprintf(S, sizeof(S), "%s", v->s);
    if (!strcmp(T, "Text")) {
        if ((!strcmp(m, "size") || !strcmp(m, "length")) && !na && !b) rbSet(v, "Int", 9, "length(%s)", S);
        else if (!strcmp(m, "empty?") && !na && !b) rbSet(v, "Bool", 3, "%s == \"\"", S);
        else if (!strcmp(m, "strip") && !na && !b) rbSet(v, "Text", 9, "trim(%s)", S);
        else if (!strcmp(m, "downcase") && !na && !b) rbSet(v, "Text", 9, "lower(%s)", S);
        else if (!strcmp(m, "upcase") && !na && !b) rbSet(v, "Text", 9, "upper(%s)", S);
        else if (!strcmp(m, "to_s") && !na && !b) rbSet(v, "Text", 9, "%s", S);
        else if (!strcmp(m, "split") && na == 1 && !b && !strcmp(a0->t, "Text") && a0->s[0] == '"' && strcmp(a0->s, "\" \"") &&
                 strcmp(a0->s, "\"\""))
            /* Ruby's `split(" ")` splits at runs of white space, Aether's at each space */
            rbSet(v, "Text[]", 9, "split(%s, %s)", S, a0->s);
        else if ((!strcmp(m, "include?") || !strcmp(m, "start_with?") || !strcmp(m, "end_with?")) && na == 1 && !b &&
                 !strcmp(a0->t, "Text"))
            rbSet(v, "Bool", 9, "%s(%s, %s)", m[0] == 'i' ? "contains" : m[0] == 's' ? "starts_with" : "ends_with", S, a0->s);
        else RB_DONE(false);
        RB_DONE(true);
    }
    if (rbNum(T)) {
        bool in = !strcmp(T, "Int");
        if (!strcmp(m, "abs") && !na && !b) rbSet(v, T, 9, "abs(%s)", S);
        else if (!strcmp(m, "round") && na == 1 && !b && !strcmp(a0->t, "Int")) {
            if (in) rbSet(v, T, 9, "%s", S);
            else rbSet(v, "Real", 9, "round_to(%s, %s)", S, a0->s);
        } else if ((!strcmp(m, "round") || !strcmp(m, "floor") || !strcmp(m, "ceil")) && !na && !b)
            rbSet(v, "Int", 9, in ? "%s" : "%s(%s)", in ? S : m, S);
        else if (!strcmp(m, "to_f") && !na && !b) rbSet(v, "Real", 9, in ? "real(%s)" : "%s", S);
        else if (!strcmp(m, "to_i") && !na && !b) rbSet(v, "Int", 9, in ? "%s" : "trunc(%s)", S);
        else if (!strcmp(m, "to_s") && !na && !b && in) rbSet(v, "Text", 9, "int_to_text(%s)", S);
        else RB_DONE(false);
        RB_DONE(true);
    }
    if (rbIsList(T)) {
        char et[64];
        rbElem(T, et, sizeof(et));
        if ((!strcmp(m, "size") || !strcmp(m, "length") || !strcmp(m, "count")) && !na && !b) rbSet(v, "Int", 9, "length(%s)", S);
        else if (!strcmp(m, "empty?") && !na && !b) rbSet(v, "Bool", 3, "length(%s) == 0", S);
        else if (!strcmp(m, "any?") && !na && !b) rbSet(v, "Bool", 4, "length(%s) > 0", S);
        else if (!strcmp(m, "first") && !na && !b) rbSet(v, et, 9, "%s[0]", S);
        else if (!strcmp(m, "last") && !na && !b) rbSet(v, et, 9, "%s[length(%s) - 1]", S, S);
        else if (!strcmp(m, "sum") && !na && !b && (rbNum(et) || g_rbInfer)) rbSet(v, et, 9, "sum(%s)", S);
        else if ((!strcmp(m, "min") || !strcmp(m, "max")) && !na && !b) rbSet(v, et, 9, "%s(%s)", m[1] == 'i' ? "min_of" : "max_of", S);
        else if (!strcmp(m, "sort") && !na && !b) rbSet(v, T, 9, "sorted(%s)", S);
        else if (!strcmp(m, "reverse") && !na && !b) rbSet(v, T, 9, "reversed(%s)", S);
        else if (!strcmp(m, "uniq") && !na && !b) rbSet(v, T, 9, "unique(%s)", S);
        else if (!strcmp(m, "include?") && na == 1 && !b) rbSet(v, "Bool", 9, "contains(%s, %s)", S, a0->s);
        else if (!strcmp(m, "join") && na <= 1 && !b) rbSet(v, "Text", 9, "join(%s, %s)", S, na ? a0->s : "\"\"");
        else if (!strcmp(m, "sort_by") && !na && b) RB_DONE(rbSortBy(v, b, v));
        else if (!strcmp(m, "compact") && !na && !b && g_rbInfer) rbSet(v, T, 9, "%s", S); /* told with the map it follows */
        else if (!strcmp(m, "tally") && !na && !b) RB_DONE(rbTally(v, et, whole));
        else if (!strcmp(m, "each_with_object") && na == 1 && b) RB_DONE(rbWithObject(v, as[0], ae[0], a0, b, whole));
        else if (b && !na) {
            RbV *r = rbNew();
            if (!r) RB_DONE(false);
            *r = *v;
            bool k = rbBuild(r, m, b, whole, v);
            free(r);
            RB_DONE(k);
        } else
            RB_DONE(false);
        RB_DONE(true);
    }
    if (rbIsMap(T)) {
        char kt[64], vt[64];
        if (!rbKV(T, kt, vt, sizeof(kt))) RB_DONE(false);
        if ((!strcmp(m, "size") || !strcmp(m, "length") || !strcmp(m, "count")) && !na && !b)
            rbSet(v, "Int", 9, "length(keys(%s))", S);
        else if (!strcmp(m, "keys") && !na && !b) rbSet(v, "", 9, "keys(%s)", S), snprintf(v->t, sizeof(v->t), "%s[]", kt);
        else if (!strcmp(m, "values") && !na && !b) rbSet(v, "", 9, "values(%s)", S), snprintf(v->t, sizeof(v->t), "%s[]", vt);
        else if (!strcmp(m, "empty?") && !na && !b) rbSet(v, "Bool", 3, "length(keys(%s)) == 0", S);
        else if ((!strcmp(m, "key?") || !strcmp(m, "has_key?") || !strcmp(m, "include?") || !strcmp(m, "member?")) && na == 1 && !b)
            rbSet(v, "Bool", 9, "has(%s, %s)", S, a0->s);
        else if (!strcmp(m, "fetch") && na == 2 && !b) {
            RbV *a1 = rbNew();
            if (!a1 || !rbExpr(as[1], ae[1], a1)) {
                free(a1);
                RB_DONE(false);
            }
            rbSet(v, vt, 9, "get(%s, %s, %s)", S, a0->s, a1->s);
            free(a1);
        } else
            RB_DONE(false);
        RB_DONE(true);
    }
    {
        /* a record's field */
        int r = rbRecIdx(T, (int)strlen(T));
        if (r >= 0 && !na && !b)
            for (int f = 0; f < g_rp->r[r].nf; f++)
                if (!strcmp(g_rp->r[r].fn[f], m)) {
                    char ft[64];
                    snprintf(ft, sizeof(ft), "%s", g_rp->r[r].ft[f]);
                    rbSet(v, ft[0] ? ft : "?", 9, "%s.%s", S, m);
                    RB_DONE(true);
                }
    }
    RB_DONE(false);
out:
#undef RB_DONE
    free(a0);
    return ok;
}

/* a value and the methods and indexes after it */
static bool rbPrimary(int *k, int j, RbV *v);

static bool rbPostfix(int *k, int j, RbV *v) {
    int start = *k;
    if (!rbPrimary(k, j, v)) return false;
    while (*k < j) {
        if (rbIs(*k, "[") && rbK(*k) == 'p') {
            int c = rbClose(*k, j);
            if (c < 0) return false;
            RbV *ix = rbNew();
            if (!ix || !rbExpr(*k + 1, c, ix)) {
                free(ix);
                return false;
            }
            rbParen(v, 9);
            char S[SXL];
            snprintf(S, sizeof(S), "%s", v->s);
            if (rbIsList(v->t)) {
                char et[64];
                rbElem(v->t, et, sizeof(et));
                rbSet(v, et, 9, "%s[%s]", S, ix->s);
            } else if (!strcmp(v->t, "Text"))
                rbSet(v, "Text", 9, "%s[%s]", S, ix->s);
            else if (rbIsMap(v->t)) {
                char kt[64], vt[64];
                rbKV(v->t, kt, vt, sizeof(kt));
                RbVar *mv = rbVar(S, (int)strlen(S));
                bool keyed = mv && mv->keysOf[0] && !strcmp(mv->keysOf, ix->s);
                if (mv && mv->dflt[0] && !keyed) rbSet(v, vt, 9, "get(%s, %s, %s)", S, ix->s, mv->dflt);
                else rbSet(v, vt, 9, "%s[%s]", S, ix->s);
            } else if (!g_rbInfer) {
                free(ix);
                return false;
            } else
                rbSet(v, "?", 9, "%s", S);
            free(ix);
            *k = c + 1;
            continue;
        }
        if (!rbIs(*k, ".") || (rbK(*k + 1) != 'i' && rbK(*k + 1) != 'C') || *k + 1 >= j) break;
        int mk = *k + 1, x = mk + 1;
        char m[32];
        rbTx(mk, m, sizeof(m));
        int as[8], ae[8], na = 0;
        if (rbAt(x, j, "(") && !(rbAt(x + 1, j, "&") && rbK(x + 2) == 'y')) {
            int c = rbClose(x, j);
            if (c < 0) return false;
            na = rbArgs(x, c, as, ae, 8);
            if (na < 0) return false;
            x = c + 1;
        }
        RbBlk blk;
        bool hb = rbBlock(x, j, &blk);
        if (hb) x = blk.end;
        bool whole = g_rbInto && start == g_rbIntoI && x == g_rbIntoJ;
        if (!rbMethod(v, m, as, ae, na, hb ? &blk : NULL, whole)) return false;
        *k = x;
    }
    return true;
}

static bool rbPrimary(int *k, int j, RbV *v) {
    int x = *k;
    if (x >= j) return false;
    char kk = rbK(x);
    v->var = NULL;
    v->nil = false;
    if (kk == 'n' || kk == 'f') {
        char nb[64];
        size_t n = 0;
        for (int i = 0; i < g_rp->tk[x].n && n + 1 < sizeof(nb); i++)
            if (g_rp->tk[x].a[i] != '_') nb[n++] = g_rp->tk[x].a[i];
        nb[n] = '\0';
        rbSet(v, kk == 'n' ? "Int" : "Real", 9, "%s", nb);
        *k = x + 1;
        return true;
    }
    if (kk == 's' || kk == 'q') {
        if (rbHasInterp(x)) {
            if (!rbInterp(x, false, v)) return false;
        } else {
            char t[SXL];
            rbTextLit(x, t, sizeof(t));
            rbSet(v, "Text", 9, "%s", t);
        }
        *k = x + 1;
        /* `"%.2f" % x` and `'%d: %s' % [n, s]` */
        if (rbAt(*k, j, "%")) {
            int as[8], ae[8], na;
            int y = *k + 1;
            if (rbAt(y, j, "[")) {
                int c = rbClose(y, j);
                if (c < 0) return false;
                na = rbArgs(y, c, as, ae, 8);
                *k = c + 1;
            } else {
                int e = y;
                RbV *t = rbNew();
                if (!t) return false;
                bool okp = rbPostfix(&e, j, t);
                free(t);
                if (!okp) return false;
                as[0] = y;
                ae[0] = e;
                na = 1;
                *k = e;
            }
            if (na < 1 || !rbFormat(x, as, ae, na, false, 0, v)) return false;
        }
        return true;
    }
    if (kk == 'W') {
        /* `%w[jan feb mar]`: `["jan", "feb", "mar"]` */
        const RbTok *t = &g_rp->tk[x];
        SBuf o;
        char buf[SXL];
        binit(&o, buf, sizeof(buf));
        bput(&o, "[");
        int nw = 0;
        for (int q = 3; q < t->n - 1;) {
            while (q < t->n - 1 && isspace((unsigned char)t->a[q])) q++;
            int w = q;
            while (q < t->n - 1 && !isspace((unsigned char)t->a[q])) {
                if (t->a[q] == '"' || t->a[q] == '\\' || t->a[q] == '#') return false;
                q++;
            }
            if (q > w) bputf(&o, "%s\"%.*s\"", nw++ ? ", " : "", q - w, t->a + w);
        }
        bput(&o, "]");
        if (!o.ok) return false;
        rbSet(v, nw ? "Text[]" : "?[]", 9, "%s", buf);
        *k = x + 1;
        return true;
    }
    if (kk == 'p' && rbIs(x, "(")) {
        int c = rbClose(x, j);
        if (c < 0 || !rbExpr(x + 1, c, v)) return false;
        rbParen(v, 9);
        *k = c + 1;
        return true;
    }
    if (kk == 'p' && rbIs(x, "[")) {
        int c = rbClose(x, j);
        if (c < 0) return false;
        int as[64], ae[64];
        int n = rbArgs(x, c, as, ae, 64);
        if (n < 0) return false;
        SBuf o;
        char buf[SXL];
        binit(&o, buf, sizeof(buf));
        char et[64] = "";
        bput(&o, "[");
        for (int i = 0; i < n; i++) {
            RbV *e = rbNew();
            if (!e || !rbExpr(as[i], ae[i], e)) {
                free(e);
                return false;
            }
            rbMerge(et, sizeof(et), e->t);
            bputf(&o, "%s%s", i ? ", " : "", e->s);
            free(e);
        }
        bput(&o, "]");
        if (!o.ok) return false;
        char t[64];
        snprintf(t, sizeof(t), "%s[]", et[0] ? et : "?");
        rbSet(v, t, 9, "%s", buf);
        *k = c + 1;
        return true;
    }
    if (kk == 'p' && rbIs(x, "{") && rbAt(x + 1, j, "}")) {
        rbSet(v, "Map[?, ?]", 9, "{}");
        *k = x + 2;
        return true;
    }
    if (kk != 'i' && kk != 'C') return false;
    char nm[64];
    rbTx(x, nm, sizeof(nm));
    if (!strcmp(nm, "true") || !strcmp(nm, "false")) {
        rbSet(v, "Bool", 9, "%s", nm);
        *k = x + 1;
        return true;
    }
    if (!strcmp(nm, "nil")) {
        rbSet(v, "nil", 9, "nil");
        v->nil = true;
        *k = x + 1;
        return true;
    }
    if ((!strcmp(nm, "format") || !strcmp(nm, "sprintf")) && rbAt(x + 1, j, "(")) {
        int c = rbClose(x + 1, j);
        int as[8], ae[8];
        int n = c < 0 ? -1 : rbArgs(x + 1, c, as, ae, 8);
        if (n < 1 || !rbFormat(as[0], as + 1, ae + 1, n - 1, false, 0, v)) return false;
        *k = c + 1;
        return true;
    }
    if (!strcmp(nm, "Hash") && rbAt(x + 1, j, ".") && rbAt(x + 2, j, "new")) {
        int e = x + 3;
        char vt[64] = "?";
        if (rbAt(e, j, "(")) {
            int c = rbClose(e, j);
            RbV *d = rbNew();
            if (c < 0 || !d || !rbExpr(e + 1, c, d)) {
                free(d);
                return false;
            }
            snprintf(vt, sizeof(vt), "%s", d->t);
            free(d);
            e = c + 1;
        }
        char t[96];
        snprintf(t, sizeof(t), "Map[?, %s]", vt);
        rbSet(v, t, 9, "{}");
        *k = e;
        return true;
    }
    if ((!strcmp(nm, "Integer") || !strcmp(nm, "Float")) && rbAt(x + 1, j, "(")) {
        /* told where it is set: `let (n, nOk) = try_parse_int(s);` */
        int c = rbClose(x + 1, j);
        if (c < 0 || !g_rbInfer) return false;
        rbSet(v, nm[0] == 'I' ? "Int" : "Real", 9, "%s", nm);
        *k = c + 1;
        return true;
    }
    int r = kk == 'C' ? rbRecIdx(g_rp->tk[x].a, g_rp->tk[x].n) : -1;
    if (r >= 0 && rbAt(x + 1, j, ".") && rbAt(x + 2, j, "new") && rbAt(x + 3, j, "(")) {
        int c = rbClose(x + 3, j);
        int as[12], ae[12];
        int n = c < 0 ? -1 : rbArgs(x + 3, c, as, ae, 12);
        RbRec *R = &g_rp->r[r];
        if (n != R->nf) return false;
        SBuf o;
        char buf[SXL];
        binit(&o, buf, sizeof(buf));
        bputf(&o, "new %s { ", R->nm);
        for (int i = 0; i < n; i++) {
            RbV *e = rbNew();
            if (!e || !rbExpr(as[i], ae[i], e)) {
                free(e);
                return false;
            }
            if (g_rbInfer) rbMerge(R->ft[i], sizeof(R->ft[i]), e->t);
            else if (!strcmp(R->ft[i], "Real")) rbReal(e);
            bputf(&o, "%s%s: %s", i ? ", " : "", R->fn[i], e->s);
            free(e);
        }
        bput(&o, " }");
        if (!o.ok) return false;
        rbSet(v, R->nm, 9, "%s", buf);
        *k = c + 1;
        return true;
    }
    RbVar *var = rbVar(g_rp->tk[x].a, g_rp->tk[x].n);
    int f = rbFnIdx(g_rp->tk[x].a, g_rp->tk[x].n);
    if (var && !(f >= 0 && rbAt(x + 1, j, "("))) {
        /* a name whose own line is left: its `xOk`, or a loop's or a def's name the model may rename there, or one
           Aether refuses there, which as told would read the top's */
        if (var->untold && (var->maybe || var->local || var->param || var->clash) && !g_rbInfer) return false;
        rbSet(v, var->t[0] ? var->t : "?", 9, "%s", var->nm);
        if (var->maybe) v->var = var;
        *k = x + 1;
        return true;
    }
    if (f >= 0) {
        RbFn *F = &g_rp->f[f];
        int as[8], ae[8], n = 0, e = x + 1;
        if (rbAt(x + 1, j, "(")) {
            int c = rbClose(x + 1, j);
            n = c < 0 ? -1 : rbArgs(x + 1, c, as, ae, 8);
            if (n < 0) return false;
            e = c + 1;
        }
        if (n != F->np) return false;
        if (F->tailBlock && x != g_rbCallTok) {
            /* the value of the def's last `if` block, which the reader does not tell */
            F->valUsed = true;
            if (!g_rbInfer) return false;
        }
        SBuf o;
        char buf[SXL];
        binit(&o, buf, sizeof(buf));
        bputf(&o, "%s(", F->nm);
        for (int i = 0; i < n; i++) {
            RbV *a = rbNew();
            if (!a || !rbExpr(as[i], ae[i], a)) {
                free(a);
                return false;
            }
            if (g_rbInfer) rbMerge(F->pt[i], sizeof(F->pt[i]), a->t);
            else if (!strcmp(F->pt[i], "Real")) rbReal(a);
            bputf(&o, "%s%s", i ? ", " : "", a->s);
            free(a);
        }
        bput(&o, ")");
        if (!o.ok) return false;
        rbSet(v, F->ret[0] ? F->ret : "?", 9, "%s", buf);
        if (F->nilRet && F->valRet && !g_rbInfer) return false; /* told where it is set: `let (r, rOk) = parse(line);` */
        *k = e;
        return true;
    }
    if (!g_rbInfer) return false;
    rbSet(v, "?", 9, "%s", nm);
    *k = x + 1;
    return true;
}

static int rbOpPrec(int k, int j) {
    if (k >= j || (rbK(k) != 'p' && rbK(k) != 'i')) return 0;
    if (rbIs(k, "||") || rbIs(k, "or")) return 1;
    if (rbIs(k, "&&") || rbIs(k, "and")) return 2;
    if (rbIs(k, "==") || rbIs(k, "!=")) return 3;
    if (rbIs(k, "<") || rbIs(k, ">") || rbIs(k, "<=") || rbIs(k, ">=")) return 4;
    if (rbIs(k, "+") || rbIs(k, "-")) return 5;
    if (rbIs(k, "*") || rbIs(k, "/") || rbIs(k, "%")) return 6;
    return 0;
}

static bool rbUnary1(int *k, int j, RbV *v);

static bool rbUnary(int *k, int j, RbV *v) {
    if (g_rbDepth >= 40) return false;
    g_rbDepth++;
    bool ok = rbUnary1(k, j, v);
    g_rbDepth--;
    return ok;
}

static bool rbUnary1(int *k, int j, RbV *v) {
    if (rbAt(*k, j, "!")) {
        (*k)++;
        if (!rbUnary(k, j, v)) return false;
        rbCond(v);
        rbNot(v);
        snprintf(v->t, sizeof(v->t), "Bool");
        return true;
    }
    if (rbAt(*k, j, "not")) {
        (*k)++;
        if (!rbBinary(k, j, 3, v)) return false;
        rbCond(v);
        rbNot(v);
        snprintf(v->t, sizeof(v->t), "Bool");
        return true;
    }
    if (rbAt(*k, j, "-")) {
        (*k)++;
        if (!rbUnary(k, j, v)) return false;
        rbParen(v, 8);
        char tmp[SXL];
        snprintf(tmp, sizeof(tmp), "-%s", v->s);
        snprintf(v->s, sizeof(v->s), "%s", tmp);
        v->p = 8;
        return true;
    }
    return rbPostfix(k, j, v);
}

static bool rbCombine(RbV *l, int op, int prec, RbV *r) {
    char o[8];
    rbTx(op, o, sizeof(o));
    if (!strcmp(o, "and")) snprintf(o, sizeof(o), "&&");
    if (!strcmp(o, "or")) snprintf(o, sizeof(o), "||");
    bool eq = !strcmp(o, "==") || !strcmp(o, "!=");
    if (eq && (l->nil || r->nil)) {
        RbV *m = r->nil ? l : r;
        if (!m->var) return g_rbInfer;
        if (o[0] == '=') rbSet(l, "Bool", 8, "!%s", m->var->ok);
        else rbSet(l, "Bool", 9, "%s", m->var->ok);
        return true;
    }
    char t[64] = "?";
    if (prec <= 2) {
        rbCond(l);
        rbCond(r);
        if (!g_rbInfer && (strcmp(l->t, "Bool") || strcmp(r->t, "Bool"))) return false;
        snprintf(t, sizeof(t), "Bool");
    } else if (prec <= 4) {
        if (rbNum(l->t) && rbNum(r->t) && strcmp(l->t, r->t)) rbReal(l), rbReal(r);
        else if (!g_rbInfer && strcmp(l->t, r->t)) return false;
        snprintf(t, sizeof(t), "Bool");
    } else {
        if (!strcmp(o, "+") && !strcmp(l->t, "Text") && !strcmp(r->t, "Text")) snprintf(t, sizeof(t), "Text");
        else if (!strcmp(o, "+") && rbIsList(l->t) && rbIsList(r->t)) {
            snprintf(t, sizeof(t), "%s", l->t);
            rbMerge(t, sizeof(t), r->t);
        } else if (rbNum(l->t) && rbNum(r->t)) {
            if (!strcmp(o, "%") && (strcmp(l->t, "Int") || strcmp(r->t, "Int"))) return false;
            if (!strcmp(o, "/") && !strcmp(l->t, "Int") && !strcmp(r->t, "Int")) {
                /* Ruby's whole numbers divide to a whole number */
                snprintf(o, sizeof(o), "div");
                snprintf(t, sizeof(t), "Int");
            } else if (strcmp(l->t, r->t)) {
                rbReal(l);
                rbReal(r);
                snprintf(t, sizeof(t), "Real");
            } else
                snprintf(t, sizeof(t), "%s", l->t);
        } else if (!g_rbInfer)
            return false;
    }
    rbParen(l, prec);
    rbParen(r, prec + 1);
    char tmp[SXL];
    snprintf(tmp, sizeof(tmp), "%s %s %s", l->s, o, r->s);
    rbSet(l, t, prec, "%s", tmp);
    return true;
}

static bool rbBinary(int *k, int j, int min, RbV *v) {
    if (!rbUnary(k, j, v)) return false;
    for (;;) {
        int p = rbOpPrec(*k, j);
        if (!p || p < min) return true;
        int op = (*k)++;
        RbV *r = rbNew();
        if (!r) return false;
        if (!rbBinary(k, j, p + 1, r) || !rbCombine(v, op, p, r)) {
            free(r);
            return false;
        }
        free(r);
    }
}

static bool rbExpr(int i, int j, RbV *v) {
    if (i >= j) return false;
    int k = i;
    if (!rbBinary(&k, j, 1, v)) return false;
    return k == j;
}

/* ---- statements ---- */

static PSCAL_THREAD_LOCAL bool g_rbDel; /* the statement is to be deleted; its why is the text */
static PSCAL_THREAD_LOCAL int *g_rbEncl; /* each statement's innermost `do` block or def's `end`, or the last */

/* a name the statement sets: the program's own, else a new one from here to its block's end */
static RbVar *rbSetName(int k, const char *t, bool *fresh) {
    RbVar *v = rbVar(g_rp->tk[k].a, g_rp->tk[k].n);
    *fresh = !v || v->from == g_rbSt;
    if (!v) v = rbVarAdd(g_rp->tk[k].a, g_rp->tk[k].n, g_rbFn, g_rbSt, g_rbEncl[g_rbSt]);
    if (v && g_rbInfer) rbMerge(v->t, sizeof(v->t), t);
    if (v && !g_rbInfer && *fresh && (g_rbFn >= 0 || g_rp->st[g_rbSt].depth > 0) && rbClashes(v->nm)) {
        v->clash = true;
        return NULL;
    }
    return v;
}

/* `return x` in the def being read */
static bool rbRet(int i, int j, SBuf *o) {
    if (g_rbFn < 0) return false;
    RbFn *F = &g_rp->f[g_rbFn];
    bool pair = F->nilRet && F->valRet;
    RbV *v = rbNew();
    if (!v) return false;
    bool ok = true;
    if (i >= j || (j - i == 1 && rbIs(i, "nil"))) {
        if (g_rbInfer) F->nilRet = F->nilRet || i < j;
        else if (pair) {
            char z[200];
            ok = rbZero(F->ret, z, sizeof(z));
            if (ok) bputf(o, "ret (%s, false);", z);
        } else if (i >= j)
            bput(o, "ret;");
        else
            ok = false;
    } else if (!rbExpr(i, j, v))
        ok = false;
    else if (g_rbInfer) {
        F->valRet = true;
        rbMerge(F->ret, sizeof(F->ret), v->t);
    } else if (!rbKnown(v->t))
        ok = false;
    else {
        if (!strcmp(F->ret, "Real")) rbReal(v);
        if (pair) bputf(o, "ret (%s, true);", v->s);
        else bputf(o, "ret %s;", v->s);
    }
    free(v);
    return ok;
}

/* the top-level `if` or `unless` of a statement written after it: `return nil unless ok`; -1 if none */
static int rbModifier(int i, int j) {
    int d = 0;
    for (int x = i + 1; x < j; x++) {
        if (rbK(x) == 'p' && (rbIs(x, "(") || rbIs(x, "[") || rbIs(x, "{"))) d++;
        else if (rbK(x) == 'p' && (rbIs(x, ")") || rbIs(x, "]") || rbIs(x, "}"))) d--;
        else if (!d && rbK(x) == 'i' && (rbIs(x, "if") || rbIs(x, "unless") || rbIs(x, "while") || rbIs(x, "until")))
            return x;
    }
    return -1;
}

/* a condition from i to j: `xOk` for a name that holds nil when its parse failed */
static bool rbCondition(int i, int j, bool neg, RbV *c) {
    if (!rbExpr(i, j, c)) return false;
    rbCond(c);
    if (!g_rbInfer && strcmp(c->t, "Bool")) return false;
    if (neg) rbNot(c);
    return true;
}

/* a call's arguments from i to j, in parentheses or not; -1 if they are not plain */
static int rbCallArgs(int i, int j, int *as, int *ae, int max) {
    if (rbAt(i, j, "(") && rbClose(i, j) == j - 1) return rbArgs(i, j - 1, as, ae, max);
    int n = 0, s = i;
    if (i >= j) return 0;
    for (int x = i; x <= j; x++) {
        if (x < j && rbK(x) == 'p' && (rbIs(x, "(") || rbIs(x, "[") || rbIs(x, "{"))) {
            int e = rbClose(x, j);
            if (e < 0) return -1;
            x = e;
            continue;
        }
        if (x == j || (rbK(x) == 'p' && rbIs(x, ","))) {
            if (n >= max || x == s) return -1;
            as[n] = s;
            ae[n] = x;
            n++;
            s = x + 1;
        }
    }
    return n;
}

/* `printf("%s: %.2f\n", a, b)`: println of its pieces; print where the format does not end with `\n` */
static bool rbPrintf(int i, int j, SBuf *o) {
    int as[8], ae[8];
    int n = rbCallArgs(i, j, as, ae, 8);
    if (n < 1 || ae[0] != as[0] + 1) return false;
    const RbTok *f = &g_rp->tk[as[0]];
    int bs = 0;
    for (int q = f->n - 3; q > 0 && f->a[q] == '\\'; q--) bs++;
    bool nl = f->k == 's' && f->n >= 4 && f->a[f->n - 2] == 'n' && bs % 2 == 1;
    RbV *v = rbNew();
    if (!v) return false;
    bool ok = rbFormat(as[0], as + 1, ae + 1, n - 1, true, nl ? 2 : 0, v);
    if (ok && !g_rbInfer) bputf(o, "fx { %s(%s); }", nl ? "println" : "print", v->s);
    free(v);
    return ok;
}

/* `puts a`, `print a`: println's arguments */
static bool rbPrintArgs(int i, int j, SBuf *o, bool line) {
    int as[8], ae[8];
    int n = rbCallArgs(i, j, as, ae, 8);
    if (n < 0) return false;
    if (!n) {
        if (!line) return false;
        bput(o, "fx { println(\"\"); }");
        return true;
    }
    bput(o, "fx {");
    for (int a = 0; a < n; a++) {
        RbV *v = rbNew();
        if (!v) return false;
        bool ok;
        if (ae[a] - as[a] == 1 && rbHasInterp(as[a])) ok = rbInterp(as[a], true, v);
        else if (rbAt(as[a], ae[a], "format") || rbAt(as[a], ae[a], "sprintf")) {
            int c = rbAt(as[a] + 1, ae[a], "(") ? rbClose(as[a] + 1, ae[a]) : -1;
            int fa[8], fe[8];
            int fn = c == ae[a] - 1 ? rbArgs(as[a] + 1, c, fa, fe, 8) : -1;
            ok = fn >= 1 && rbFormat(fa[0], fa + 1, fe + 1, fn - 1, true, 0, v);
        } else {
            ok = rbExpr(as[a], ae[a], v);
            if (ok && !g_rbInfer && !strcmp(v->t, "Bool") && v->var) rbCond(v);
            if (ok && !g_rbInfer && !rbKnown(v->t)) ok = false;
            if (ok && (rbIsList(v->t) || rbIsMap(v->t))) ok = false;
        }
        if (ok) bputf(o, " %s(%s);", line ? "println" : "print", v->s);
        free(v);
        if (!ok) return false;
    }
    bput(o, " }");
    return true;
}

/* `a, b = h.sort_by { |k, v| [-v, k] }.first`, `h.max_by { |k, v| v }`: the key kept and its value */
static bool rbBestPair(int i, int j, SBuf *o) {
    if (!(rbK(i) == 'i' && rbAt(i + 1, j, ",") && rbK(i + 2) == 'i' && rbAt(i + 3, j, "=") && rbK(i + 4) == 'i' &&
          rbAt(i + 5, j, ".") && rbK(i + 6) == 'i'))
        return false;
    RbVar *M = rbVar(g_rp->tk[i + 4].a, g_rp->tk[i + 4].n);
    if (!M || !rbIsMap(M->t)) return false;
    char kt[64], vt[64], m[32];
    rbKV(M->t, kt, vt, sizeof(kt));
    rbTx(i + 6, m, sizeof(m));
    RbBlk b;
    if (!rbBlock(i + 7, j, &b) || b.np != 2) return false;
    int e = b.end;
    bool sortFirst = !strcmp(m, "sort_by") && rbAt(e, j, ".") && rbAt(e + 1, j, "first") && e + 2 == j;
    bool by = (!strcmp(m, "max_by") || !strcmp(m, "min_by")) && e == j;
    if (!sortFirst && !by) return false;
    const RbTok *K = &g_rp->tk[b.pk[0]], *V = &g_rp->tk[b.pk[1]];
    /* the keys: -v or v, then k or nothing */
    int x = b.b0, y = b.b1;
    bool list = rbAt(x, y, "[") && rbClose(x, y) == y - 1;
    if (list) x++, y--;
    bool desc = rbAt(x, y, "-");
    if (desc) x++;
    if (!(x < y && rbSame(x, V->a, V->n))) return false;
    x++;
    bool tie = false;
    if (list && rbAt(x, y, ",")) {
        if (!(x + 2 == y && rbSame(x + 1, K->a, K->n))) return false;
        tie = true;
    } else if (x != y)
        return false;
    /* the least of (±v, k) for sort_by's first and min_by, the most for max_by: among equal values the first key in
       order, or for max_by with k the last */
    bool asc = sortFirst || m[1] == 'i';
    bool largest = asc ? desc : !desc;
    bool strict = !tie || asc;
    bool fresh1, fresh2;
    RbVar *A = rbSetName(i, kt, &fresh1), *B = rbSetName(i + 2, vt, &fresh2);
    if (!A || !B) return false;
    if (g_rbInfer) return true;
    if (!fresh1 || !fresh2 || !rbKnown(kt) || !rbKnown(vt) || (!rbNum(vt) && strcmp(vt, "Text"))) return false;
    char order[200];
    snprintf(order, sizeof(order), tie ? "sorted(keys(%s))" : "keys(%s)", M->nm);
    const char *c = rbGen("key");
    bputf(o, "let %s: %s = %s[0]; loop %s in %s { if %s[%s] %s %s[%s] { %s = %s; } } let %s: %s = %s[%s];", A->nm, kt,
          order, c, order, M->nm, c, largest ? (strict ? ">" : ">=") : (strict ? "<" : "<="), M->nm, A->nm, A->nm, c, B->nm, vt,
          M->nm, A->nm);
    return true;
}

/* `a, b = h.sort_by { ... }.first`, `h.max_by { ... }`, `h.min_by { ... }`: rbBestPair's */
static bool rbBestPairShape(int i, int j) {
    return rbK(i) == 'i' && rbAt(i + 1, j, ",") && rbK(i + 2) == 'i' && rbAt(i + 3, j, "=") && rbK(i + 4) == 'i' && rbAt(i + 5, j, ".") &&
           (rbAt(i + 6, j, "sort_by") || rbAt(i + 6, j, "max_by") || rbAt(i + 6, j, "min_by"));
}

/* whether a statement before s in its block leaves when the list P has fewer than n elements, where Ruby's names
   would be nil and Aether's `P[i]` stops the program: `return nil unless parts.size == 3`, `next if row.length < 2` */
static bool rbSizeGuarded(int s, const char *P, int n) {
    int L = (int)strlen(P), fn = g_rp->st[s].fn, depth = g_rp->st[s].depth;
    for (int t = s - 1; t >= 0; t--) {
        const RbSt *S = &g_rp->st[t];
        if (S->kind == 'c' || S->depth > depth) continue;
        if (S->fn != fn || S->depth < depth) return false;
        int i = S->t0, j = S->t1;
        if (rbK(i) == 'i' && rbSame(i, P, L) && (rbAt(i + 1, j, "=") || rbAt(i + 1, j, ","))) return false;
        if (S->kind != 's' || !(rbIs(i, "return") || rbIs(i, "next"))) continue;
        int m = rbModifier(i, j);
        if (m < 0 || m + 6 != j || !rbSame(m + 1, P, L) || rbK(m + 1) != 'i' || !rbIs(m + 2, ".") ||
            !(rbIs(m + 3, "size") || rbIs(m + 3, "length") || rbIs(m + 3, "count")) || rbK(m + 5) != 'n')
            continue;
        int num = atoi(g_rp->tk[m + 5].a);
        bool un = rbIs(m, "unless");
        if (!un && !rbIs(m, "if")) continue;
        if ((un && ((rbIs(m + 4, "==") && num >= n) || (rbIs(m + 4, ">=") && num >= n) || (rbIs(m + 4, ">") && num >= n - 1))) ||
            (!un && ((rbIs(m + 4, "!=") && num >= n) || (rbIs(m + 4, "<") && num >= n) || (rbIs(m + 4, "<=") && num >= n - 1))))
            return true;
    }
    return false;
}

/* `cat, amt, mon = parts` after a guard of its size: `let cat: Text = parts[0];` and so on */
static bool rbDestructure(int i, int j, SBuf *o) {
    int nk[8], n = 0, x = i;
    for (;;) {
        if (x >= j || rbK(x) != 'i' || n >= 8) return false;
        nk[n++] = x;
        if (rbAt(x + 1, j, ",")) {
            x += 2;
            continue;
        }
        if (rbAt(x + 1, j, "=")) {
            x += 2;
            break;
        }
        return false;
    }
    if (n < 2 || x + 1 != j || rbK(x) != 'i' || !rbVar(g_rp->tk[x].a, g_rp->tk[x].n)) return false;
    RbV *v = rbNew();
    bool ok = v && rbExpr(x, j, v);
    char et[64] = "?";
    if (ok) rbElem(v->t, et, sizeof(et));
    ok = ok && (rbIsList(v->t) || g_rbInfer);
    RbVar *vs[8];
    bool fresh[8];
    for (int q = 0; ok && q < n; q++) {
        vs[q] = rbSetName(nk[q], et, &fresh[q]);
        if (!vs[q] || (!g_rbInfer && !fresh[q])) ok = false;
    }
    if (ok && !g_rbInfer) {
        ok = rbKnown(et) && rbSizeGuarded(g_rbSt, v->s, n);
        for (int q = 0; ok && q < n; q++) bputf(o, "%slet %s: %s = %s[%d];", q ? " " : "", vs[q]->nm, et, v->s, q);
    }
    free(v);
    return ok;
}

/* `parsed = LINES.map { |l| parse(l) }` of a def that gives nil when its parse fails, or with `.compact` after it,
   or `filter_map`: the def, the map's `.` and its block; -1 if the value is not such a map */
static int rbNilMapShape(int x, int j, int *dot, RbBlk *b, bool *compact) {
    for (int k = x; k < j; k++) {
        if (rbK(k) == 'p' && (rbIs(k, "(") || rbIs(k, "[") || rbIs(k, "{"))) {
            int c = rbClose(k, j);
            if (c < 0) return -1;
            k = c;
            continue;
        }
        if (!(rbIs(k, ".") && (rbAt(k + 1, j, "map") || rbAt(k + 1, j, "collect") || rbAt(k + 1, j, "filter_map")) && rbAt(k + 2, j, "{")))
            continue;
        if (k == x || !rbBlock(k + 2, j, b) || b->np != 1) return -1;
        int e = b->end;
        *compact = rbIs(k + 1, "filter_map");
        if (!*compact && rbAt(e, j, ".") && rbAt(e + 1, j, "compact") && e + 2 == j) {
            *compact = true;
            e = j;
        }
        int y = b->b0;
        int fi = e == j && rbK(y) == 'i' ? rbFnIdx(g_rp->tk[y].a, g_rp->tk[y].n) : -1;
        if (fi < 0 || !g_rp->f[fi].nilRet || !g_rp->f[fi].valRet || !rbAt(y + 1, b->b1, "(") || rbClose(y + 1, b->b1) != b->b1 - 1)
            return -1;
        *dot = k;
        return fi;
    }
    return -1;
}

/* statement t as a use of such a map P: 'n' for `N = P.count(&:nil?)`, 'c' for `C = P.compact` or `P.reject(&:nil?)` */
static char rbNilUse(int t, const char *P) {
    const RbSt *S = &g_rp->st[t];
    int i = S->t0, j = S->t1, n = (int)strlen(P);
    if (S->kind != 's' || rbK(i) != 'i' || !rbIs(i + 1, "=") || i + 4 >= j || rbK(i + 2) != 'i' || !rbSame(i + 2, P, n) || !rbIs(i + 3, "."))
        return 0;
    if (j == i + 5 && rbIs(i + 4, "compact")) return 'c';
    if (j == i + 9 && rbIs(i + 5, "(") && rbIs(i + 6, "&") && rbIs(i + 7, ":nil?") && rbIs(i + 8, ")"))
        return rbIs(i + 4, "count") ? 'n' : rbIs(i + 4, "reject") ? 'c' : 0;
    return 0;
}

/* the statements after s that read P, when they are its `count(&:nil?)` and its `compact` only, at its own depth */
static bool rbNilUsers(int s, const char *P, int *cnt, int *cmp) {
    *cnt = *cmp = -1;
    int n = (int)strlen(P);
    for (int k = g_rp->st[g_rp->ns - 1].t1; k < g_rp->ntk; k++) /* the `#{...}`s */
        if (rbK(k) == 'i' && rbSame(k, P, n)) return false;
    for (int t = s + 1; t < g_rp->ns; t++) {
        const RbSt *S = &g_rp->st[t];
        bool reads = false;
        for (int k = S->t0; k < S->t1 && !reads; k++) reads = rbK(k) == 'i' && rbSame(k, P, n);
        if (!reads) continue;
        char u = rbNilUse(t, P);
        if (!u || t >= g_rbEncl[s] || S->fn != g_rp->st[s].fn || S->depth != g_rp->st[s].depth) return false;
        int *w = u == 'n' ? cnt : cmp;
        if (*w >= 0) return false;
        *w = t;
    }
    return *cnt >= 0 || *cmp >= 0;
}

/* such a map told as one loop: `let expenses: Expense[] = []; let skipped: Int = 0; loop l in LINES {
   let (expense, expenseOk) = parse(l); if expenseOk { ... } else { skipped += 1; } }`, its uses' lines deleted */
static bool rbNilMap(int i, int x, int j, int fi, int dot, const RbBlk *b, bool compact, SBuf *o) {
    (void)j;
    RbFn *F = &g_rp->f[fi];
    RbV *r = rbNew(), *c = rbNew();
    bool ok = r && c && rbExpr(x, dot, r);
    char et[64] = "?", lt[80];
    if (ok) rbElem(r->t, et, sizeof(et));
    RbVar *p = ok ? rbBind(b->pk[0], et) : NULL;
    F->valRet = false; /* the call as a plain value */
    ok = ok && p && rbExpr(b->b0, b->b1, c);
    F->valRet = true;
    snprintf(lt, sizeof(lt), "%s[]", F->ret[0] ? F->ret : "?");
    bool fresh = false;
    RbVar *P = ok ? rbSetName(i, lt, &fresh) : NULL;
    ok = ok && P;
    if (!ok || g_rbInfer) goto out;
    ok = fresh && rbKnown(F->ret) && rbKnown(et) && rbLoopNameOk(b->pk[0]);
    char base[40], rn[40], okn[48];
    snprintf(base, sizeof(base), "%c%s", tolower((unsigned char)F->ret[0]), F->ret + 1);
    snprintf(rn, sizeof(rn), "%s", rbGen(base));
    snprintf(base, sizeof(base), "%sOk", rn);
    snprintf(okn, sizeof(okn), "%s", rbGen(base));
    if (ok && compact) {
        bputf(o, "let %s: %s = []; loop %s in %s { let (%s, %s) = %s; if %s { %s = %s + [%s]; } }", P->nm, lt, p->nm, r->s, rn, okn,
              c->s, okn, P->nm, P->nm, rn);
        goto out;
    }
    int cnt, cmp;
    char N[40] = "", C[40] = "";
    ok = ok && rbNilUsers(g_rbSt, P->nm, &cnt, &cmp);
    if (!ok) goto out;
    if (cnt >= 0) rbTx(g_rp->st[cnt].t0, N, sizeof(N));
    if (cmp >= 0) rbTx(g_rp->st[cmp].t0, C, sizeof(C));
    /* declared here, before their own lines */
    bool inner = g_rbFn >= 0 || g_rp->st[g_rbSt].depth > 0;
    if (!strcmp(N, C) || (N[0] && (rbVar(N, (int)strlen(N)) || (inner && rbClashes(N)))) ||
        (C[0] && (rbVar(C, (int)strlen(C)) || (inner && rbClashes(C))))) {
        ok = false;
        goto out;
    }
    if (C[0]) bputf(o, "let %s: %s = []; ", C, lt);
    if (N[0]) bputf(o, "let %s: Int = 0; ", N);
    bputf(o, "loop %s in %s { let (%s, %s) = %s; ", p->nm, r->s, rn, okn, c->s);
    if (C[0] && N[0]) bputf(o, "if %s { %s = %s + [%s]; } else { %s += 1; } }", okn, C, C, rn, N);
    else if (C[0]) bputf(o, "if %s { %s = %s + [%s]; } }", okn, C, C, rn);
    else bputf(o, "if !%s { %s += 1; } }", okn, N);
    P->fold = true;
out:
    free(r);
    free(c);
    return ok;
}

/* the statements of a block's body on one line, `a; b` */
static bool rbBody(int i, int j, SBuf *o) {
    int s = i;
    bool first = true;
    SBuf *pre = g_rbPre;
    g_rbPre = NULL;
    for (int x = i; x <= j; x++) {
        if (x < j && rbK(x) == 'p' && (rbIs(x, "(") || rbIs(x, "[") || rbIs(x, "{"))) {
            int e = rbClose(x, j);
            if (e < 0) return false;
            x = e;
            continue;
        }
        if (x == j || (rbK(x) == 'p' && rbIs(x, ";"))) {
            if (x > s) {
                if (!first) bput(o, " ");
                if (!rbStmt(s, x, o) || g_rbDel) {
                    g_rbPre = pre;
                    return false;
                }
                first = false;
            }
            s = x + 1;
        }
    }
    g_rbPre = pre;
    return !first;
}

/* the head of a loop over what comes before `.each`: `loop x in xs {`, `loop k in keys(h) { let v: Real = h[k];`,
   and over a hash sorted by a block, the rows of a record type of its own, sorted */
static bool rbLoopHead(int i, int j, const int *pk, int np, SBuf *o) {
    /* the last method */
    int dot = -1, d = 0;
    for (int x = i; x < j; x++) {
        if (rbK(x) == 'p' && (rbIs(x, "(") || rbIs(x, "[") || rbIs(x, "{"))) d++;
        else if (rbK(x) == 'p' && (rbIs(x, ")") || rbIs(x, "]") || rbIs(x, "}"))) d--;
        else if (!d && rbIs(x, ".")) dot = x;
    }
    if (dot < 0 || dot + 2 != j || !(rbIs(dot + 1, "each") || rbIs(dot + 1, "each_pair"))) return false;
    /* `h.sort_by { |t, rs| [-rs.size, t] }.each do |t, rs|`: a record per entry, sorted */
    if (np == 2 && rbK(i) == 'i' && rbAt(i + 1, dot, ".") && rbAt(i + 2, dot, "sort_by")) {
        RbVar *M = rbVar(g_rp->tk[i].a, g_rp->tk[i].n);
        RbBlk b;
        if (!M || !rbIsMap(M->t) || !rbBlock(i + 3, dot, &b) || b.end != dot || b.np != 2) return false;
        char kt[64], vt[64];
        rbKV(M->t, kt, vt, sizeof(kt));
        RbVar *Kv = rbVarAdd(g_rp->tk[pk[0]].a, g_rp->tk[pk[0]].n, g_rbFn, g_rbSt, g_rp->st[g_rbSt].open);
        RbVar *Vv = rbVarAdd(g_rp->tk[pk[1]].a, g_rp->tk[pk[1]].n, g_rbFn, g_rbSt, g_rp->st[g_rbSt].open);
        RbVar *Kb = rbBind(b.pk[0], kt), *Vb = rbBind(b.pk[1], vt);
        if (!Kv || !Vv || !Kb || !Vb || !rbLoopNameOk(pk[0]) || !rbLoopNameOk(pk[1])) return false;
        Kv->local = Vv->local = true;
        if (g_rbInfer) {
            rbMerge(Kv->t, sizeof(Kv->t), kt);
            rbMerge(Vv->t, sizeof(Vv->t), vt);
            return true;
        }
        if (g_rbFn >= 0 || g_rp->st[g_rbSt].depth || !rbKnown(kt) || !rbKnown(vt) || !rbSame(b.pk[0], Kv->nm, (int)strlen(Kv->nm)) ||
            !rbSame(b.pk[1], Vv->nm, (int)strlen(Vv->nm)))
            return false;
        int x = b.b0, y = b.b1;
        bool list = rbAt(x, y, "[") && rbClose(x, y) == y - 1;
        int as[4], ae[4], nk = 1;
        if (list) {
            nk = rbArgs(x, y - 1, as, ae, 4);
            if (nk < 1) return false;
        } else
            as[0] = x, ae[0] = y;
        char rec[40], base[40], fields[400], vals[SXL], sorted[SXL];
        const char *mn = M->nm;
        if (!strncmp(mn, "by_", 3)) mn += 3;
        snprintf(base, sizeof(base), "%c%sRow", toupper((unsigned char)mn[0]), mn + 1);
        for (char *c = base; *c; c++)
            if (*c == '_' && c[1]) {
                memmove(c, c + 1, strlen(c));
                *c = (char)toupper((unsigned char)*c);
            }
        snprintf(rec, sizeof(rec), "%s", rbGen(base));
        char listBase[48];
        snprintf(listBase, sizeof(listBase), "%c%ss", tolower((unsigned char)rec[0]), rec + 1);
        char rows[48];
        snprintf(rows, sizeof(rows), "%s", rbGen(listBase));
        snprintf(fields, sizeof(fields), "%s: %s; %s: %s;", Kv->nm, kt, Vv->nm, vt);
        snprintf(vals, sizeof(vals), "%s: %s, %s: %s", Kv->nm, Kv->nm, Vv->nm, Vv->nm);
        snprintf(sorted, sizeof(sorted), "%s", rows);
        char keyF[4][32];
        bool desc[4];
        int nc = 0;
        for (int q = 0; q < nk; q++) {
            int a = as[q], e = ae[q];
            desc[q] = rbAt(a, e, "-");
            if (desc[q]) a++;
            if (e - a == 1 && rbSame(a, Kv->nm, (int)strlen(Kv->nm))) snprintf(keyF[q], 32, "%s", Kv->nm);
            else if (e - a == 1 && rbSame(a, Vv->nm, (int)strlen(Vv->nm)) && (rbNum(vt) || !strcmp(vt, "Text")))
                snprintf(keyF[q], 32, "%s", Vv->nm);
            else {
                RbV *c = rbNew();
                if (!c || !rbExpr(a, e, c) || (!rbNum(c->t) && strcmp(c->t, "Text"))) {
                    free(c);
                    return false;
                }
                char fn[8];
                snprintf(fn, sizeof(fn), nc ? "n%d" : "n", nc + 1);
                if (!strcmp(fn, Kv->nm) || !strcmp(fn, Vv->nm)) snprintf(fn, sizeof(fn), "key%d", nc + 1);
                nc++;
                snprintf(keyF[q], 32, "%s", fn);
                size_t fl = strlen(fields), vl = strlen(vals);
                snprintf(fields + fl, sizeof(fields) - fl, " %s: %s;", fn, c->t);
                snprintf(vals + vl, sizeof(vals) - vl, ", %s: %s", fn, c->s);
                free(c);
            }
            if (desc[q] && !strcmp(keyF[q], Kv->nm) && !rbNum(kt)) return false;
        }
        for (int q = nk - 1; q >= 0; q--) {
            char tmp[SXL];
            snprintf(tmp, sizeof(tmp), "%s(%s, \"%s\")", desc[q] ? "sorted_by_desc" : "sorted_by", sorted, keyF[q]);
            snprintf(sorted, sizeof(sorted), "%s", tmp);
        }
        const char *row = rbGen("row");
        bputf(o, "type %s { %s } let %s: %s[] = []; loop %s in keys(%s) { let %s: %s = %s[%s]; %s = %s + [new %s { %s }]; } "
                 "loop %s in %s { let %s: %s = %s.%s; let %s: %s = %s.%s;",
              rec, fields, rows, rec, Kv->nm, M->nm, Vv->nm, vt, M->nm, Kv->nm, rows, rows, rec, vals, row, sorted, Kv->nm, kt,
              row, Kv->nm, Vv->nm, vt, row, Vv->nm);
        return true;
    }
    RbV *r = rbNew();
    if (!r) return false;
    if (!rbExpr(i, dot, r)) {
        free(r);
        return false;
    }
    bool ok = true;
    if (rbIsMap(r->t) && np == 2) {
        char kt[64], vt[64];
        rbKV(r->t, kt, vt, sizeof(kt));
        RbVar *Kv = rbVarAdd(g_rp->tk[pk[0]].a, g_rp->tk[pk[0]].n, g_rbFn, g_rbSt, g_rp->st[g_rbSt].open);
        RbVar *Vv = rbVarAdd(g_rp->tk[pk[1]].a, g_rp->tk[pk[1]].n, g_rbFn, g_rbSt, g_rp->st[g_rbSt].open);
        if (Kv) Kv->local = true;
        if (Vv) Vv->local = true;
        if (!Kv || !Vv || !rbLoopNameOk(pk[0]) || !rbLoopNameOk(pk[1])) ok = false;
        else if (g_rbInfer) {
            rbMerge(Kv->t, sizeof(Kv->t), kt);
            rbMerge(Vv->t, sizeof(Vv->t), vt);
        } else if (!rbKnown(vt))
            ok = false;
        else
            bputf(o, "loop %s in keys(%s) { let %s: %s = %s[%s];", Kv->nm, r->s, Vv->nm, vt, r->s, Kv->nm);
    } else if (rbIsList(r->t) && np == 1) {
        char et[64];
        rbElem(r->t, et, sizeof(et));
        RbVar *X = rbVarAdd(g_rp->tk[pk[0]].a, g_rp->tk[pk[0]].n, g_rbFn, g_rbSt, g_rp->st[g_rbSt].open);
        if (X) X->local = true;
        if (!X || !rbLoopNameOk(pk[0])) ok = false;
        else if (g_rbInfer) rbMerge(X->t, sizeof(X->t), et);
        else {
            bputf(o, "loop %s in %s {", X->nm, r->s);
            /* a loop over a hash's keys reads its values as they are */
            const char *ks = strstr(r->s, "keys(");
            if (ks && (ks == r->s || !strncmp(r->s, "sorted(keys(", 12))) {
                char mn[40];
                snprintf(mn, sizeof(mn), "%s", ks + 5);
                char *e = strchr(mn, ')');
                if (e) *e = '\0';
                RbVar *M = rbVar(mn, (int)strlen(mn));
                if (M) snprintf(M->keysOf, sizeof(M->keysOf), "%s", X->nm);
            }
        }
    } else
        ok = g_rbInfer;
    free(r);
    return ok;
}

/* `xs.each { |x| body }` on one line */
static bool rbInlineLoop(int i, int j, SBuf *o, bool *took) {
    *took = false;
    if (!rbAt(j - 1, j, "}")) return false;
    int d = 0, open = -1;
    for (int x = j - 1; x >= i; x--) {
        if (rbK(x) == 'p' && (rbIs(x, ")") || rbIs(x, "]") || rbIs(x, "}"))) d++;
        else if (rbK(x) == 'p' && (rbIs(x, "(") || rbIs(x, "[") || rbIs(x, "{"))) {
            if (--d == 0) {
                open = x;
                break;
            }
        }
    }
    if (open < 2 || !rbIs(open - 1, "each") || !rbIs(open - 2, ".")) return false;
    RbBlk b;
    if (!rbBlock(open, j, &b) || b.end != j || !b.np) return false;
    *took = true;
    /* the block's names last as long as the statement */
    int save = g_rp->st[g_rbSt].open;
    g_rp->st[g_rbSt].open = g_rbSt;
    bool ok = rbLoopHead(i, open, b.pk, b.np, o);
    g_rp->st[g_rbSt].open = save;
    if (!ok) return false;
    if (!g_rbInfer) bput(o, " ");
    if (!rbBody(b.b0, b.b1, o) && !g_rbInfer) return false;
    if (!g_rbInfer) bput(o, " }");
    return true;
}

static bool rbStmt1(int i, int j, SBuf *o);

static bool rbStmt(int i, int j, SBuf *o) {
    if (g_rbDepth >= 40) return false;
    g_rbDepth++;
    bool ok = rbStmt1(i, j, o);
    g_rbDepth--;
    return ok;
}

static bool rbStmt1(int i, int j, SBuf *o) {
    g_rbDel = false;
    if (i >= j) return false;
    /* `return nil unless ok`, `skipped += 1 if bad` */
    int mod = rbModifier(i, j);
    if (mod > 0) {
        SBuf *pre = g_rbPre;
        if (rbIs(mod, "while") || rbIs(mod, "until")) g_rbPre = NULL;
        char inner[SXL];
        SBuf ib;
        binit(&ib, inner, sizeof(inner));
        g_rbPre = NULL; /* what the statement needs goes inside the `if`, where nothing may go before it */
        bool innerOk = rbStmt(i, mod, &ib);
        g_rbPre = rbIs(mod, "while") || rbIs(mod, "until") ? NULL : pre;
        if (!innerOk || g_rbDel || (!g_rbInfer && !strncmp(inner, "let ", 4))) {
            /* a name set inside the `if` would end with it */
            g_rbPre = pre;
            return false;
        }
        RbV *c = rbNew();
        if (!c) {
            g_rbPre = pre;
            return false;
        }
        bool neg = rbIs(mod, "unless") || rbIs(mod, "until");
        bool ok = rbCondition(mod + 1, j, neg, c);
        if (ok && !g_rbInfer)
            bputf(o, "%s %s { %s }", rbIs(mod, "while") || rbIs(mod, "until") ? "while" : "if", c->s, inner);
        free(c);
        g_rbPre = pre;
        return ok;
    }
    if (rbIs(i, "return")) return rbRet(i + 1, j, o);
    if ((rbIs(i, "next") || rbIs(i, "break")) && j == i + 1) {
        bput(o, rbIs(i, "next") ? "continue;" : "break;");
        return true;
    }
    if (rbIs(i, "puts") || rbIs(i, "print")) return rbPrintArgs(i + 1, j, o, rbIs(i, "puts"));
    if (rbIs(i, "printf")) return rbPrintf(i + 1, j, o);
    if (rbAt(i + 1, j, ",")) return rbBestPairShape(i, j) ? rbBestPair(i, j, o) : rbDestructure(i, j, o);
    /* `Rental = Struct.new(:member, :title, :days)` */
    if (rbK(i) == 'C' && rbAt(i + 1, j, "=") && rbAt(i + 2, j, "Struct")) {
        int r = rbRecIdx(g_rp->tk[i].a, g_rp->tk[i].n);
        if (r < 0) return false;
        RbRec *R = &g_rp->r[r];
        if (g_rbInfer) return true;
        bputf(o, "type %s {", R->nm);
        for (int f = 0; f < R->nf; f++) {
            if (!rbKnown(R->ft[f])) return false;
            bputf(o, " %s: %s;", R->fn[f], R->ft[f]);
        }
        bput(o, " }");
        return true;
    }
    bool took;
    bool inl = rbInlineLoop(i, j, o, &took);
    if (took) return inl && (g_rbInfer || o->ok);
    int eq = rbFind(i, j, "=");
    int ce = -1;
    static const char *const cops[] = { "+=", "-=", "*=", "/=", "||=", "<<", NULL };
    int cw = -1;
    for (int c = 0; cops[c] && ce < 0; c++)
        if ((ce = rbFind(i, j, cops[c])) >= 0) cw = c;
    if (eq > i && (ce < 0 || eq < ce)) ce = -1;
    else if (ce > i) eq = -1;
    if (eq > i) {
        RbV *v = rbNew();
        if (!v) return false;
        bool ok = false;
        if (eq == i + 1 && (rbK(i) == 'i' || rbK(i) == 'C')) {
            /* `x = ...` */
            int x = eq + 1;
            bool parse = (rbAt(x, j, "Integer") || rbAt(x, j, "Float")) && rbAt(x + 1, j, "(");
            int pc = parse ? rbClose(x + 1, j) : -1;
            int pa[3], pe[3];
            int pn = pc > 0 ? rbArgs(x + 1, pc, pa, pe, 3) : -1;
            bool lenient = pn == 2 && rbIs(pa[1], "exception") && rbAt(pa[1] + 1, pe[1], ":") && rbAt(pa[1] + 2, pe[1], "false") &&
                           pa[1] + 3 == pe[1];
            bool rescue = pn == 1 && rbAt(pc + 1, j, "rescue") && rbAt(pc + 2, j, "nil") && pc + 3 == j;
            int fi = rbK(x) == 'i' ? rbFnIdx(g_rp->tk[x].a, g_rp->tk[x].n) : -1;
            bool maybeCall = fi >= 0 && g_rp->f[fi].nilRet && g_rp->f[fi].valRet && rbAt(x + 1, j, "(") && rbClose(x + 1, j) == j - 1;
            int nmDot = -1;
            RbBlk nmB;
            bool nmCompact = false;
            int nmF = parse || maybeCall ? -1 : rbNilMapShape(x, j, &nmDot, &nmB, &nmCompact);
            RbVar *used = !g_rbInfer && rbK(x) == 'i' && rbAt(x + 1, j, ".") && i == g_rp->st[g_rbSt].t0 && j == g_rp->st[g_rbSt].t1
                              ? rbVar(g_rp->tk[x].a, g_rp->tk[x].n)
                              : NULL;
            char use = used ? rbNilUse(g_rbSt, used->nm) : 0;
            if (parse && pc > 0 && ((lenient && pc + 1 == j) || rescue)) {
                bool fresh;
                const char *t = rbIs(x, "Integer") ? "Int" : "Real";
                RbVar *n = rbSetName(i, t, &fresh);
                RbV *s = rbNew();
                ok = n && s && rbExpr(pa[0], pe[0], s);
                if (ok && n) {
                    n->maybe = true;
                    if (!n->ok[0]) snprintf(n->ok, sizeof(n->ok), "%sOk", n->nm);
                }
                if (ok && !g_rbInfer) {
                    ok = fresh && !strcmp(s->t, "Text");
                    if (ok) bputf(o, "let (%s, %s) = %s(%s);", n->nm, n->ok, t[0] == 'I' ? "try_parse_int" : "try_parse_real", s->s);
                }
                free(s);
            } else if (maybeCall) {
                bool fresh;
                g_rp->f[fi].valRet = false; /* read the call as a plain value */
                ok = rbExpr(x, j, v);
                g_rp->f[fi].valRet = true;
                RbVar *n = ok ? rbSetName(i, v->t, &fresh) : NULL;
                ok = ok && n;
                if (ok) {
                    n->maybe = true;
                    if (!n->ok[0]) snprintf(n->ok, sizeof(n->ok), "%sOk", n->nm);
                }
                if (ok && !g_rbInfer) {
                    ok = fresh;
                    if (ok) bputf(o, "let (%s, %s) = %s;", n->nm, n->ok, v->s);
                }
            } else if (nmF >= 0) {
                ok = rbNilMap(i, x, j, nmF, nmDot, &nmB, nmCompact, o);
            } else if (use) {
                /* told in the map's loop */
                ok = used->fold;
                if (ok) {
                    char nm[40];
                    rbTx(i, nm, sizeof(nm));
                    bputf(o, use == 'n' ? "the loop of line %d counts `%s`" : "the loop of line %d keeps `%s`", g_rp->st[used->from].l, nm);
                    g_rbDel = true;
                }
            } else {
                RbVar *pre = rbVar(g_rp->tk[i].a, g_rp->tk[i].n);
                bool first = !pre || pre->from == g_rbSt;
                char nm[40];
                rbTx(i, nm, sizeof(nm));
                g_rbInto = first ? nm : NULL;
                g_rbIntoI = x;
                g_rbIntoJ = j;
                g_rbBuilt = false;
                ok = rbExpr(x, j, v);
                g_rbInto = NULL;
                bool fresh = false;
                RbVar *n = ok ? rbSetName(i, v->t, &fresh) : NULL;
                ok = ok && n;
                if (ok && rbAt(x, j, "Hash") && rbAt(x + 1, j, ".") && rbAt(x + 2, j, "new") && rbAt(x + 3, j, "(")) {
                    int c = rbClose(x + 3, j);
                    RbV *d = rbNew();
                    if (c > 0 && d && rbExpr(x + 4, c, d) && !n->dflt[0]) snprintf(n->dflt, sizeof(n->dflt), "%s", d->s);
                    free(d);
                }
                if (ok && !g_rbInfer) {
                    if (g_rbBuilt) ok = fresh;
                    else if (!rbKnown(n->t)) ok = false;
                    else {
                        if (!strcmp(n->t, "Real")) rbReal(v);
                        if (fresh) bputf(o, "let %s: %s = %s;", n->nm, n->t, v->s);
                        else bputf(o, "%s = %s;", n->nm, v->s);
                    }
                }
            }
        } else if (rbAt(eq - 1, j, "]")) {
            /* `h[k] = v`, `xs[i] = v` */
            int ob = -1;
            for (int x = eq - 1; x >= i; x--)
                if (rbIs(x, "[") && rbClose(x, eq) == eq - 1) {
                    ob = x;
                    break;
                }
            RbV *c = rbNew(), *ix = rbNew();
            ok = ob > i && c && ix && rbExpr(i, ob, c) && rbExpr(ob + 1, eq - 1, ix) && rbExpr(eq + 1, j, v);
            if (ok && g_rbInfer && rbIsMap(c->t)) {
                RbVar *M = rbVar(c->s, (int)strlen(c->s));
                if (M) {
                    char t[96];
                    snprintf(t, sizeof(t), "Map[%s, %s]", ix->t, v->t);
                    rbMerge(M->t, sizeof(M->t), t);
                }
            }
            if (ok && !g_rbInfer) {
                char kt[64], vt[64];
                if (rbKV(c->t, kt, vt, sizeof(kt)) && !strcmp(vt, "Real")) rbReal(v);
                bputf(o, "%s[%s] = %s;", c->s, ix->s, v->s);
            }
            free(c);
            free(ix);
        } else if (rbAt(eq - 2, j, ".") && rbK(eq - 1) == 'i') {
            RbV *c = rbNew();
            ok = c && rbExpr(i, eq, c) && rbExpr(eq + 1, j, v);
            if (ok && !g_rbInfer) bputf(o, "%s = %s;", c->s, v->s);
            free(c);
        }
        free(v);
        return ok;
    }
    if (ce > i) {
        /* `x += e`, `h[k] += e`, `xs << x`, `h[k] << x`, `h[k] ||= []` */
        RbV *l = rbNew(), *r = rbNew();
        bool ok = l && r && rbExpr(i, ce, l) && rbExpr(ce + 1, j, r);
        const char *op = cops[cw];
        bool idx = rbAt(ce - 1, j, "]");
        int ob = -1;
        if (idx)
            for (int x = ce - 1; x >= i; x--)
                if (rbIs(x, "[") && rbClose(x, ce) == ce - 1) {
                    ob = x;
                    break;
                }
        RbV *h = NULL, *ix = NULL;
        if (ok && idx && ob > i) {
            h = rbNew();
            ix = rbNew();
            ok = h && ix && rbExpr(i, ob, h) && rbExpr(ob + 1, ce - 1, ix) && rbIsMap(h->t);
        }
        if (ok && h && g_rbInfer) {
            RbVar *M = rbVar(h->s, (int)strlen(h->s));
            if (M) {
                char t[96];
                snprintf(t, sizeof(t), !strcmp(op, "<<") ? "Map[%s, %s[]]" : "Map[%s, %s]", ix->t, r->t);
                if (!strcmp(op, "||=")) snprintf(t, sizeof(t), "Map[%s, %s]", ix->t, r->t);
                rbMerge(M->t, sizeof(M->t), t);
            }
        } else if (ok && !h && g_rbInfer && !strcmp(op, "<<")) {
            /* only a name that holds a list: `seen = Set.new` does not */
            RbVar *X = rbVar(l->s, (int)strlen(l->s));
            if (X && rbIsList(X->t)) {
                char t[96];
                snprintf(t, sizeof(t), "%s[]", r->t);
                rbMerge(X->t, sizeof(X->t), t);
            }
        }
        if (ok && !g_rbInfer) {
            if (h) {
                char kt[64], vt[64], z[200];
                RbVar *M = rbVar(h->s, (int)strlen(h->s));
                ok = rbKV(h->t, kt, vt, sizeof(kt));
                if (ok && !strcmp(op, "||=")) {
                    /* `h[k] ||= []` before `h[k] << x`: `get(h, k, [])` gives the empty list */
                    ok = rbIsList(vt) && !strcmp(r->s, "[]");
                    if (ok) {
                        bputf(o, "the next line's `get(%s, %s, [])` gives `[]` where `%s` has no `%s` yet", h->s, ix->s, h->s, ix->s);
                        g_rbDel = true;
                    }
                } else if (ok && !strcmp(op, "<<"))
                    bputf(o, "%s[%s] = get(%s, %s, []) + [%s];", h->s, ix->s, h->s, ix->s, r->s);
                else if (ok && (op[0] == '+' || op[0] == '-' || op[0] == '*')) {
                    if (!strcmp(vt, "Real")) rbReal(r);
                    rbParen(r, op[0] == '*' ? 7 : 6);
                    char z[200];
                    if (M && M->dflt[0]) snprintf(z, sizeof(z), "%s", M->dflt);
                    else ok = rbZero(vt, z, sizeof(z));
                    if (ok) bputf(o, "%s[%s] = get(%s, %s, %s) %c %s;", h->s, ix->s, h->s, ix->s, z, op[0], r->s);
                } else
                    ok = false;
                (void)z;
            } else if (!strcmp(op, "<<")) {
                ok = rbIsList(l->t);
                if (ok) bputf(o, "%s = %s + [%s];", l->s, l->s, r->s);
            } else if (!strcmp(op, "/=")) {
                ok = rbNum(l->t) && rbNum(r->t);
                if (ok && !strcmp(l->t, "Int") && !strcmp(r->t, "Int")) bputf(o, "%s = %s div %s;", l->s, l->s, r->s);
                else if (ok) {
                    rbReal(r);
                    ok = !strcmp(l->t, "Real");
                    if (ok) bputf(o, "%s /= %s;", l->s, r->s);
                }
            } else if (!strcmp(op, "||="))
                ok = false;
            else {
                if (!strcmp(l->t, "Real")) rbReal(r);
                ok = (rbNum(l->t) && rbNum(r->t) && !(strcmp(l->t, "Int") == 0 && strcmp(r->t, "Real") == 0)) ||
                     (op[0] == '+' && !strcmp(l->t, "Text") && !strcmp(r->t, "Text"));
                if (ok) bputf(o, "%s %s %s;", l->s, op, r->s);
            }
        }
        free(l);
        free(r);
        free(h);
        free(ix);
        return ok;
    }
    /* a call of the program's own def */
    if (rbK(i) == 'i' && rbFnIdx(g_rp->tk[i].a, g_rp->tk[i].n) >= 0) {
        RbV *v = rbNew();
        g_rbCallTok = i;
        bool ok = v && rbExpr(i, j, v);
        g_rbCallTok = -1;
        if (ok && !g_rbInfer) bputf(o, "%s;", v->s);
        free(v);
        return ok;
    }
    return false;
}

/* ---- the program ---- */

/* Ruby: `end` lines, and `def`s without Python's colon, `puts`, `do |x|` blocks, `#{...}` */
static bool aetherLooksLikeRuby(const char *src) {
    int ends = 0, marks = 0;
    for (const char *p = src; *p;) {
        const char *e = strchr(p, '\n');
        if (!e) e = p + strlen(p);
        const char *a = p, *b = e;
        while (a < b && (*a == ' ' || *a == '\t')) a++;
        while (b > a && (b[-1] == ' ' || b[-1] == '\t' || b[-1] == '\r')) b--;
        size_t n = (size_t)(b - a);
#define RB_STARTS(s) (n >= sizeof(s) - 1 && !strncmp(a, s, sizeof(s) - 1))
        if (RB_STARTS("local ") || RB_STARTS("function ") || RB_STARTS("defmodule ") || RB_STARTS("fn ") || RB_STARTS("let ") ||
            RB_STARTS("func ") || RB_STARTS("proc ") || RB_STARTS("var ") || RB_STARTS("import ") || RB_STARTS("#include") ||
            hasText(a, b, "IO.puts") || hasText(a, b, "|>") || hasText(a, b, "println("))
            return false;
        if (n == 3 && !strncmp(a, "end", 3)) ends++;
        if (RB_STARTS("def ") && b[-1] != ':') marks++;
        if (RB_STARTS("puts ") || RB_STARTS("puts(") || RB_STARTS("elsif ") || RB_STARTS("require '") || RB_STARTS("require \""))
            marks++;
        if (hasText(a, b, " do |") || hasText(a, b, "{ |") || hasText(a, b, "Struct.new(") || hasText(a, b, "#{") ||
            hasText(a, b, ".nil?") || hasText(a, b, "(&:") || hasText(a, b, ".each do"))
            marks++;
#undef RB_STARTS
        p = *e ? e + 1 : e;
    }
    return ends >= 1 && marks >= 3;
}

/* the `#{...}`s of the double-quoted texts: their pieces, and their values' tokens after the program's */
static bool rbInterps(void) {
    int n0 = g_rp->ntk;
    for (int k = 0; k < n0; k++) {
        if (!rbHasInterp(k)) continue;
        if (g_rp->nin >= (int)(sizeof(g_rp->in) / sizeof(g_rp->in[0]))) return true;
        RbInterp in;
        memset(&in, 0, sizeof(in));
        in.tok = k;
        const char *a = g_rp->tk[k].a + 1, *e = g_rp->tk[k].a + g_rp->tk[k].n - 1;
        const char *lit = a;
        bool ok = true;
        for (const char *p = a; p < e && ok;) {
            if (*p == '\\') {
                if (p + 1 < e && p[1] == '#') ok = false;
                p += 2;
                continue;
            }
            if (!(*p == '#' && p + 1 < e && p[1] == '{')) {
                p++;
                continue;
            }
            if (in.np >= 8) {
                ok = false;
                break;
            }
            in.la[in.np] = lit;
            in.ln[in.np] = (int)(p - lit);
            const char *x = p + 2;
            int d = 0;
            const char *q = x;
            for (; q < e; q++) {
                if (*q == '\'' || *q == '"') {
                    char c = *q;
                    for (q++; q < e && *q != c; q++)
                        if (*q == '\\') q++;
                    continue;
                }
                if (*q == '{') d++;
                else if (*q == '}' && !d--) break;
            }
            if (q >= e) {
                ok = false;
                break;
            }
            const char *cmt;
            in.e0[in.np] = g_rp->ntk;
            if (!rbLex(x, q, &cmt) || cmt || g_rp->ntk == in.e0[in.np]) ok = false;
            in.e1[in.np] = g_rp->ntk;
            in.np++;
            lit = p = q + 1;
        }
        if (!ok) continue;
        in.la[in.np] = lit;
        in.ln[in.np] = (int)(e - lit);
        in.np++;
        g_rp->in[g_rp->nin++] = in;
    }
    return true;
}

static PSCAL_THREAD_LOCAL int *g_rbDo; /* a `do` block's `do` token */

/* the statement's kind, and whether it opens a block that `end` closes */
static char rbKind(RbSt *S, bool *opens, int *doTok) {
    int i = S->t0, j = S->t1;
    *opens = false;
    *doTok = -1;
    if (i == j) return 'c';
    /* `x = if ...`, `y = case ...`: a value from a block */
    for (int k = i + 1; k < j; k++)
        if (rbK(k) == 'i' && (rbIs(k, "if") || rbIs(k, "unless") || rbIs(k, "case") || rbIs(k, "begin") || rbIs(k, "while")) &&
            (rbIs(k - 1, "=") || rbIs(k - 1, "(") || rbIs(k - 1, "<<") || rbIs(k - 1, "return") || rbIs(k - 1, ",") ||
             rbIs(k - 1, "+=") || rbIs(k - 1, "||="))) {
            *opens = true;
            return 'x';
        }
    for (int k = i + 1; k < j; k++)
        if (rbIs(k, "end")) return 'x';
    if (rbIs(i, "end")) return j == i + 1 ? 'e' : 'x';
    if (rbIs(i, "def")) {
        *opens = true;
        return 'd';
    }
    if (rbIs(i, "if") || rbIs(i, "unless") || rbIs(i, "while") || rbIs(i, "until")) {
        *opens = true;
        return rbIs(i, "if") ? 'i' : rbIs(i, "unless") ? 'u' : rbIs(i, "while") ? 'w' : 'W';
    }
    if (rbIs(i, "elsif")) return 'f';
    if (rbIs(i, "else")) return j == i + 1 ? 'l' : 'x';
    if (rbIs(i, "require") || rbIs(i, "require_relative")) return 'r';
    if (rbIs(i, "class") || rbIs(i, "module") || rbIs(i, "begin") || rbIs(i, "case") || rbIs(i, "for")) {
        *opens = true;
        return 'x';
    }
    /* `xs.each do |x|`, `loop do` */
    int dk = -1;
    if (rbIs(j - 1, "do")) dk = j - 1;
    else if (rbIs(j - 1, "|"))
        for (int k = j - 2; k > i; k--)
            if (rbIs(k, "|")) {
                if (rbIs(k - 1, "do")) dk = k - 1;
                break;
            }
    if (dk > i) {
        *opens = true;
        *doTok = dk;
        return 'b';
    }
    if (rbIs(i, "when") || rbIs(i, "rescue") || rbIs(i, "ensure") || rbIs(i, "raise") || rbIs(i, "private") ||
        rbIs(i, "attr_accessor") || rbIs(i, "attr_reader") || rbIs(i, "include") || rbIs(i, "then"))
        return 'x';
    return 's';
}

/* `def name(a, b)`: the def's names */
static void rbDef(int s, int fi) {
    RbFn *F = &g_rp->f[fi];
    RbSt *S = &g_rp->st[s];
    memset(F, 0, sizeof(*F));
    F->s0 = s;
    F->s1 = S->open;
    int i = S->t0 + 1, j = S->t1;
    if (i >= j || rbK(i) != 'i' || g_rp->tk[i].n >= 32 || strchr("?!", g_rp->tk[i].a[g_rp->tk[i].n - 1])) {
        F->np = -1;
        snprintf(F->nm, sizeof(F->nm), "?");
        return;
    }
    rbTx(i, F->nm, sizeof(F->nm));
    i++;
    if (i == j) return;
    bool paren = rbIs(i, "(");
    if (paren) {
        if (rbClose(i, j) != j - 1) {
            F->np = -1;
            return;
        }
        i++;
        j--;
    }
    for (int k = i; k < j; k++) {
        if (rbK(k) == 'i' && F->np < 8 && g_rp->tk[k].n < 32 && (k + 1 == j || rbIs(k + 1, ","))) {
            rbTx(k, F->pn[F->np], sizeof(F->pn[0]));
            F->np++;
            k++;
            continue;
        }
        F->np = -1;
        return;
    }
}

/* `Rental = Struct.new(:member, :title, :days)` */
static void rbStruct(int s) {
    RbSt *S = &g_rp->st[s];
    int i = S->t0, j = S->t1;
    if (!(rbK(i) == 'C' && rbIs(i + 1, "=") && rbIs(i + 2, "Struct") && rbIs(i + 3, ".") && rbIs(i + 4, "new") &&
          rbIs(i + 5, "(") && rbClose(i + 5, j) == j - 1))
        return;
    if (g_rp->nr >= (int)(sizeof(g_rp->r) / sizeof(g_rp->r[0])) || g_rp->tk[i].n >= 32) return;
    RbRec R;
    memset(&R, 0, sizeof(R));
    rbTx(i, R.nm, sizeof(R.nm));
    for (int k = i + 6; k < j - 1; k++) {
        if (rbK(k) == 'y' && R.nf < 12 && g_rp->tk[k].n < 32 && (k + 1 == j - 1 || rbIs(k + 1, ","))) {
            rbTx(k, R.fn[R.nf], sizeof(R.fn[0]));
            memmove(R.fn[R.nf], R.fn[R.nf] + 1, strlen(R.fn[R.nf]));
            R.nf++;
            k++;
            continue;
        }
        return;
    }
    if (R.nf) g_rp->r[g_rp->nr++] = R;
}

/* a block head's condition, without `then` or `do` after it */
static int rbHeadEnd(int i, int j) {
    if (j > i && (rbIs(j - 1, "then") || rbIs(j - 1, "do"))) return j - 1;
    return j;
}

/* statement s in Aether: true when told */
static bool rbTellSt(int s, SBuf *o) {
    RbSt *S = &g_rp->st[s];
    int i = S->t0, j = S->t1;
    g_rbDel = false;
    switch (S->kind) {
    case 'c': {
        if (S->l == 1 && S->cb - S->ca >= 1 && S->ca[0] == '!') {
            bput(o, "a script's first line names what runs it; `aether file.aether` runs Aether");
            g_rbDel = true;
            return true;
        }
        const char *a = S->ca, *b = S->cb;
        while (b > a && (b[-1] == ' ' || b[-1] == '\t' || b[-1] == '\r')) b--;
        bputf(o, "//%.*s", (int)(b - a), a);
        return o->ok;
    }
    case 'r':
        bput(o, "Aether's builtins need no `require`");
        g_rbDel = true;
        return true;
    case 'e': {
        const RbSt *O = &g_rp->st[S->open];
        if (O->kind == 'x') return false;
        bput(o, "}");
        return true;
    }
    case 'l':
        bput(o, "} else {");
        return true;
    case 'f':
    case 'i':
    case 'u':
    case 'w':
    case 'W': {
        RbV *c = rbNew();
        if (!c) return false;
        bool ok = rbCondition(i + 1, rbHeadEnd(i + 1, j), S->kind == 'u' || S->kind == 'W', c);
        if (ok && !g_rbInfer)
            bputf(o, "%s %s {", S->kind == 'f' ? "} else if" : S->kind == 'w' || S->kind == 'W' ? "while" : "if", c->s);
        free(c);
        return ok;
    }
    case 'd': {
        int fi = S->fn;
        if (fi < 0) return false;
        RbFn *F = &g_rp->f[fi];
        if (F->np < 0 || (F->tailBlock && F->valUsed)) return false;
        if (g_rbInfer) return true;
        bputf(o, "fn %s(", F->nm);
        for (int p = 0; p < F->np; p++) {
            if (!rbKnown(F->pt[p]) || rbClashes(F->pn[p])) return false;
            bputf(o, "%s%s: %s", p ? ", " : "", F->pn[p], F->pt[p]);
        }
        bput(o, ")");
        if (F->valRet) {
            /* the def's last statement gives its value */
            const RbSt *L = NULL;
            for (int k = F->s1 - 1; k > s; k--)
                if (g_rp->st[k].kind != 'c') {
                    L = &g_rp->st[k];
                    break;
                }
            if (!rbKnown(F->ret) || !L || !(L->kind == 'v' || (L->kind == 's' && rbIs(L->t0, "return") && rbModifier(L->t0, L->t1) < 0)))
                return false;
            bputf(o, F->nilRet ? " -> (%s, Bool)" : " -> %s", F->ret);
        } else if (F->nilRet)
            return false;
        bput(o, " {");
        return o->ok;
    }
    case 'b': {
        int dk = g_rbDo[s];
        int pk[3], np = 0;
        if (rbIs(dk + 1, "|")) {
            for (int k = dk + 2; k < j - 1; k++) {
                if (rbK(k) == 'i' && np < 3) pk[np++] = k;
                else if (!rbIs(k, ",")) return false;
            }
        }
        if (!np) return false;
        return rbLoopHead(i, dk, pk, np, o);
    }
    case 'v':
        return rbRet(i, j, o);
    case 's':
        return rbStmt(i, j, o);
    default:
        return false;
    }
}

/* every statement once: learning types, or telling the lines */
static void rbPass(bool infer) {
    g_rbInfer = infer;
    for (int fi = 0; fi < g_rp->nf; fi++) {
        RbFn *F = &g_rp->f[fi];
        for (int p = 0; p < F->np; p++) {
            RbVar *v = rbVarAdd(F->pn[p], (int)strlen(F->pn[p]), fi, F->s0, F->s1);
            if (v) {
                v->param = true;
                rbMerge(v->t, sizeof(v->t), F->pt[p]);
            }
        }
    }
    if (!infer) g_rp->ngen = 0;
    for (int s = 0; s < g_rp->ns; s++) {
        RbSt *S = &g_rp->st[s];
        g_rbSt = s;
        g_rbFn = S->fn;
        char text[SXL], pre[SXL];
        SBuf o, pb;
        binit(&o, text, sizeof(text));
        binit(&pb, pre, sizeof(pre));
        g_rbPre = S->kind == 'f' || S->kind == 'w' || S->kind == 'W' || S->kind == 'e' || S->kind == 'l' ? NULL : &pb;
        bool ok = rbTellSt(s, &o) && o.ok && pb.ok;
        g_rbPre = NULL;
        if (infer) continue;
        if (!ok) {
            cpTell(S->l, S->m, 'F', NULL);
            for (int k = 0; k < g_rp->nv; k++)
                if (g_rp->v[k].from == s) g_rp->v[k].untold = true, g_rp->v[k].fold = false;
            continue;
        }
        if (g_rbDel) {
            cpTell(S->l, S->m, 'D', text);
            continue;
        }
        char full[SXL];
        SBuf f;
        binit(&f, full, sizeof(full));
        bput(&f, pre);
        bput(&f, text);
        while (f.u && full[f.u - 1] == ' ') full[--f.u] = '\0';
        if (S->kind != 'c' && S->ca) {
            const char *a = S->ca, *b = S->cb;
            while (b > a && (b[-1] == ' ' || b[-1] == '\t' || b[-1] == '\r')) b--;
            bputf(&f, " //%.*s", (int)(b - a), a);
        }
        if (!f.ok) {
            cpTell(S->l, S->m, 'F', NULL);
            for (int k = 0; k < g_rp->nv; k++)
                if (g_rp->v[k].from == s) g_rp->v[k].untold = true, g_rp->v[k].fold = false;
            continue;
        }
        cpTell(S->l, S->m, 'T', full);
    }
}

/* the program's lines as statements, their blocks and names; then its types; then each line told */
static bool rbRead(const char **ls, int nl) {
    RbProg *P = g_rp;
    for (int l = 1; l <= nl;) {
        const char *le = strchr(ls[l], '\n');
        if (!le) le = ls[l] + strlen(ls[l]);
        int t0 = P->ntk;
        const char *cmt;
        if (!rbLex(ls[l], le, &cmt)) return false;
        if (P->ntk == t0 && !cmt) {
            l++;
            continue;
        }
        int m = l;
        const char *cme = le;
        for (;;) {
            int d = 0;
            for (int k = t0; k < P->ntk; k++)
                if (rbK(k) == 'p') {
                    if (rbIs(k, "(") || rbIs(k, "[") || rbIs(k, "{")) d++;
                    else if (rbIs(k, ")") || rbIs(k, "]") || rbIs(k, "}")) d--;
                }
            int lt = P->ntk - 1;
            bool cont = d > 0 ||
                        (lt >= t0 && rbK(lt) == 'p' &&
                         (rbIs(lt, ",") || rbIs(lt, "+") || rbIs(lt, "-") || rbIs(lt, "*") || rbIs(lt, "||") || rbIs(lt, "&&") ||
                          rbIs(lt, "=") || rbIs(lt, ".")));
            if (!cont && m < nl) {
                const char *q = ls[m + 1];
                while (*q == ' ' || *q == '\t') q++;
                if ((q[0] == '.' && q[1] != '.') || (q[0] == '&' && q[1] == '.')) cont = true;
            }
            if (!cont || m >= nl || P->ntk == t0) break;
            m++;
            const char *e2 = strchr(ls[m], '\n');
            if (!e2) e2 = ls[m] + strlen(ls[m]);
            const char *c2;
            if (!rbLex(ls[m], e2, &c2)) return false;
            cmt = c2;
            cme = e2;
        }
        if (P->ns >= nl + 1) return false;
        RbSt *S = &P->st[P->ns++];
        memset(S, 0, sizeof(*S));
        S->l = l;
        S->m = m;
        S->t0 = t0;
        S->t1 = P->ntk;
        if (cmt) {
            S->ca = cmt + 1;
            S->cb = cme;
        }
        l = m + 1;
    }
    /* the blocks */
    int stack[64], sp = 0;
    int *parent = (int *)calloc((size_t)P->ns + 1, sizeof(int));
    if (!parent) return false;
    for (int s = 0; s < P->ns; s++) {
        RbSt *S = &P->st[s];
        bool opens;
        int dk;
        S->kind = rbKind(S, &opens, &dk);
        g_rbDo[s] = dk;
        S->open = -1;
        S->fn = -1;
        for (int k = sp - 1; k >= 0; k--)
            if (P->st[stack[k]].kind == 'd') {
                S->fn = P->st[stack[k]].fn;
                break;
            }
        if (S->kind == 'e' || S->kind == 'f' || S->kind == 'l') {
            if (!sp) {
                free(parent);
                return false;
            }
            int o = stack[sp - 1];
            S->open = o;
            S->depth = sp - 1;
            parent[s] = sp > 1 ? stack[sp - 2] : -1;
            if (S->kind == 'e') {
                P->st[o].open = s;
                sp--;
            } else if (P->st[o].kind != 'i' && P->st[o].kind != 'u')
                S->kind = 'x';
            continue;
        }
        S->depth = sp;
        parent[s] = sp ? stack[sp - 1] : -1;
        if (S->kind == 'd') {
            if (P->nf >= (int)(sizeof(P->f) / sizeof(P->f[0])) || S->fn >= 0) S->kind = 'x';
            else S->fn = P->nf++;
        }
        if (opens) {
            if (sp >= 64) {
                free(parent);
                return false;
            }
            stack[sp++] = s;
        }
    }
    if (sp) {
        free(parent);
        return false;
    }
    for (int s = 0; s < P->ns; s++) {
        RbSt *S = &P->st[s];
        /* a name set here lasts to its block's next `elsif`, `else` or `end` */
        g_rbEncl[s] = P->ns;
        for (int k = s + 1; k < P->ns; k++)
            if (P->st[k].depth < S->depth) {
                g_rbEncl[s] = k;
                break;
            }
        if (S->kind == 'd') rbDef(s, S->fn);
        if (S->kind == 's') rbStruct(s);
    }
    free(parent);
    /* a def's last statement, when it is a value, is what the def gives */
    for (int fi = 0; fi < P->nf; fi++) {
        RbFn *F = &P->f[fi];
        int k = F->s1 - 1;
        while (k > F->s0 && P->st[k].kind == 'c') k--;
        if (k <= F->s0) continue;
        RbSt *L = &P->st[k];
        if (L->kind == 'e' && L->open >= 0 && strchr("iux", P->st[L->open].kind)) F->tailBlock = true;
        if (L->kind != 's' || L->depth != P->st[F->s0].depth + 1) continue;
        int i = L->t0, j = L->t1;
        if (rbIs(i, "puts") || rbIs(i, "print") || rbIs(i, "p") || rbIs(i, "return") || rbIs(i, "next") || rbIs(i, "break") ||
            rbModifier(i, j) > 0 || rbFind(i, j, "=") >= 0 || rbFind(i, j, "+=") >= 0 || rbFind(i, j, "-=") >= 0 ||
            rbFind(i, j, "<<") >= 0 || rbFind(i, j, "||=") >= 0 || rbFind(i, j, "*=") >= 0 || rbAt(i + 1, j, ","))
            continue;
        bool took;
        char tmp[8];
        SBuf t;
        binit(&t, tmp, sizeof(tmp));
        g_rbInfer = true;
        g_rbSt = k;
        g_rbFn = fi;
        bool inl = rbInlineLoop(i, j, &t, &took) || took;
        g_rbInfer = false;
        if (inl) continue;
        L->kind = 'v';
    }
    if (!rbInterps()) return false;
    for (int pass = 0; pass < 4; pass++) rbPass(true);
    rbPass(false);
    return true;
}

static const char *rbRewrite(const char *src) {
    free(g_cppText);
    g_cppText = NULL;
    int nl = 1;
    for (const char *p = src; *p; p++) nl += *p == '\n';
    if (nl > SMAXL - 20) return NULL;
    free(g_tsSpan);
    g_tsSpan = (int *)calloc((size_t)nl + 2, sizeof(int));
    g_tsSpanN = g_tsSpan ? nl + 2 : 0;
    g_tsOrigN = nl;
    for (int l = 0; l < g_tsToldN; l++) free(g_tsTold[l]);
    free(g_tsTold);
    free(g_tsTK);
    g_tsTold = (char **)calloc((size_t)nl + 2, sizeof(char *));
    g_tsTK = (char *)calloc((size_t)nl + 2, 1);
    g_tsToldN = g_tsTold && g_tsTK ? nl + 2 : 0;
    for (int l = 0; l < g_cppPreN; l++) free(g_cppPre[l]);
    free(g_cppPre);
    g_cppPre = (char **)calloc((size_t)nl + 2, sizeof(char *));
    g_cppPreN = g_cppPre ? nl + 2 : 0;
    if (!g_tsSpan || !g_tsToldN || !g_cppPreN) return NULL;
    const char **ls = (const char **)calloc((size_t)nl + 2, sizeof(char *));
    RbProg *P = (RbProg *)calloc(1, sizeof(RbProg));
    int *encl = (int *)calloc((size_t)nl + 2, sizeof(int));
    int *dos = (int *)calloc((size_t)nl + 2, sizeof(int));
    char *out = (char *)malloc((size_t)nl + 1);
    bool ok = ls && P && encl && dos && out;
    if (ok) {
        P->st = (RbSt *)calloc((size_t)nl + 2, sizeof(RbSt));
        ok = P->st != NULL;
    }
    if (ok) {
        int l = 1;
        ls[1] = src;
        for (const char *p = src; *p; p++)
            if (*p == '\n' && l < nl) ls[++l] = p + 1;
        g_rp = P;
        g_rbEncl = encl;
        g_rbDo = dos;
        P->src = src;
        ok = rbRead(ls, nl);
        g_rp = NULL;
        g_rbEncl = NULL;
        g_rbDo = NULL;
        g_rbInfer = false;
        g_rbPre = NULL;
    }
    if (P) {
        free(P->tk);
        free(P->st);
    }
    free(P);
    free(encl);
    free(dos);
    free(ls);
    if (!ok) {
        free(out);
        return NULL;
    }
    /* the reader's text: a blank line for each of the program's */
    memset(out, '\n', (size_t)nl - 1);
    out[nl - 1] = '\0';
    g_cppText = out;
    return out;
}

typedef struct {
    int line;
    bool del;
} STold;

static int unitOf(SCx *cx, int l) {
    while (cx->L[l].inSpan) l = cx->L[l].inSpan;
    return l;
}

static void putLines(SBuf *h, SCx *cx, int l) {
    if (cx->L[l].spanEnd > l) bputf(h, "%d to %d", l, cx->L[l].spanEnd);
    else bputf(h, "%d", l);
}

static const char *csHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line < 1) return NULL;
    bool rb = aetherLooksLikeRuby(src);
    bool go = !rb && aetherLooksLikeGo(src);
    bool ts = !rb && !go && aetherLooksLikeTs(src);
    bool rust = !rb && (go || ts || aetherLooksLikeRust(src));
    bool cpp = !rb && !rust && aetherLooksLikeCpp(src);
    bool java = !rb && !rust && (cpp || aetherLooksLikeJava(src));
    if (!rb && !rust && !java && !aetherLooksLikeCs(src)) return NULL;
    g_rb = rb;
    g_go = go;
    g_ts = ts;
    g_jsOn = false;
    g_rust = rust;
    g_java = java;
    g_cpp = cpp;
    if (src == g_csLastSrc && strlen(src) == g_csLastLen && line == g_csLastLine) {
        snprintf(g_csHint, sizeof(g_csHint), "this is %s: the hint above tells line %d.", LANG, line);
        return g_csHint;
    }
    const char *psrc = src;
    if (go) {
        /* Go: its lines in Rust's words, line for line */
        psrc = goRewrite(src);
        if (!psrc) return NULL;
        g_goOrig = src;
        if (getenv("AETHER_CS_DEBUG")) fprintf(stderr, "go rewrite:\n%s\n", psrc);
    } else if (ts) {
        /* TypeScript: its statements in Rust's words, line for line; JavaScript first has its types written in */
        const char *js = jsTypes(src);
        g_jsOn = js != NULL;
        if (js && getenv("AETHER_CS_DEBUG")) fprintf(stderr, "js types:\n%s\n", js);
        psrc = tsRewrite(js ? js : src);
        if (!psrc) return NULL;
        g_goOrig = src;
        if (getenv("AETHER_CS_DEBUG")) fprintf(stderr, "ts rewrite:\n%s\n", psrc);
    } else if (rb) {
        /* Ruby: each line told by its own reader, over blank lines */
        psrc = rbRewrite(src);
        if (!psrc) return NULL;
        g_goOrig = src;
    } else if (cpp) {
        /* C++: its lines in Java's words, line for line */
        psrc = cppRewrite(src);
        if (!psrc) return NULL;
        g_goOrig = src;
        if (getenv("AETHER_CS_DEBUG")) fprintf(stderr, "c++ rewrite:\n%s\n", psrc);
    }
    SCx *cx = planFor(psrc);
    if (!cx || line > cx->n) return NULL;
    if (ts) tsAfterPlan(cx);
    if (cpp || rb) cppAfterPlan(cx);
    if (getenv("AETHER_CS_DEBUG"))
        for (int l = 1; l <= cx->n; l++)
            fprintf(stderr, "cs %3d %c %s\n", l, "SODF"[cx->L[l].res & 3],
                    cx->L[l].res == CS_R_OK ? cx->L[l].xl : cx->L[l].res == CS_R_DEL ? cx->L[l].why : "");
    int target = line;
    int delLead = 0;
    if (cx->L[line].inSpan) {
        target = unitOf(cx, line);
        if (cx->L[target].res != CS_R_OK) target = 0;
    }
    if (target && cx->L[target].res == CS_R_DEL) {
        delLead = target;
        target = 0;
        for (int k = 1; k <= cx->n && !target; k++)
            if (cx->L[k].res == CS_R_OK && !cx->L[k].inSpan) target = k;
    } else if (target && cx->L[target].res != CS_R_OK) {
        int was = target;
        target = 0;
        for (int l = was - 1; l >= 1 && l >= was - 2; l--) {
            if (cx->L[l].kind == CS_L_BLANK) continue;
            if (cx->L[l].res == CS_R_OK && !cx->L[l].inSpan) target = l;
            break;
        }
        if (!target)
            for (int l = 1; l <= cx->n && !target; l++)
                if (cx->L[l].res == CS_R_OK && !cx->L[l].inSpan) target = l;
        if (!target && cx->L[was].res != CS_R_FAIL) return NULL;
    } else if (!target) {
        for (int l = 1; l <= cx->n && !target; l++)
            if (cx->L[l].res == CS_R_OK && !cx->L[l].inSpan) target = l;
    }
    bool *told = (bool *)calloc((size_t)cx->n + 2, sizeof(bool));
    if (!told) return NULL;
    if (delLead) told[delLead] = true;
    STold items[48];
    int ni = 0, nk = 0;
    size_t total = 0;
    if (target) {
        items[0].line = target;
        items[0].del = false;
        ni = nk = 1;
        total = strlen(cx->L[target].xl);
        told[target] = true;
    }
    for (int l = 1; l <= cx->n && ni < 46; l++) {
        SLine *L = &cx->L[l];
        if (told[l] || L->res == CS_R_SAME || L->res == CS_R_FAIL || L->inSpan) continue;
        if (L->res == CS_R_DEL) {
            items[ni].line = l;
            items[ni].del = true;
            ni++;
            told[l] = true;
            continue;
        }
        /* the whole program, as Python's hint tells it: C# since round 1418, Java since 1422, Rust since 1426, Go since
           1430 */
        bool whole = true;
        if (nk >= (whole ? 44 : 9) || total + strlen(L->xl) > (whole ? 8000u : 1500u)) continue;
        items[ni].line = l;
        items[ni].del = false;
        ni++;
        nk++;
        total += strlen(L->xl);
        told[l] = true;
    }
    if ((g_rust || g_rb) && !target && !delLead && !ni) {
        /* nothing this reader can tell: the parser's own hint is the better one */
        free(told);
        return NULL;
    }
    SBuf h;
    binit(&h, g_csHint, sizeof(g_csHint));
    SLine *F = &cx->L[target];
    int leadGrp[48], nlg = 0;
    if (delLead && g_rust)
        for (int i = 0; i < ni; i++)
            if (items[i].del && items[i].line != delLead && !strcmp(cx->L[items[i].line].why, cx->L[delLead].why))
                leadGrp[nlg++] = i;
    if (delLead && nlg) {
        /* `use` lines one after another: one sentence */
        bputf(&h, "this is %s: delete lines ", LANG);
        putLines(&h, cx, delLead);
        for (int k = 0; k < nlg; k++) {
            bput(&h, k == nlg - 1 ? " and " : ", ");
            putLines(&h, cx, items[leadGrp[k]].line);
        }
        bputf(&h, ": %s.", cx->L[delLead].why);
        for (int k = 0; k < nlg; k++) items[leadGrp[k]].line = delLead;
    } else if (delLead) {
        bputf(&h, cx->L[delLead].spanEnd > delLead ? "this is %s: delete lines " : "this is %s: delete line ", LANG);
        putLines(&h, cx, delLead);
        bputf(&h, ": %s.", cx->L[delLead].why);
    }
    else if (!target) bputf(&h, "this is %s:", LANG);
    else if (target == line && F->spanEnd <= target) bputf(&h, "this is %s: in Aether the line is `%s`.", LANG, F->xl);
    else {
        bputf(&h, "this is %s: in Aether line", LANG);
        if (F->spanEnd > target) bput(&h, "s");
        bput(&h, " ");
        putLines(&h, cx, target);
        bputf(&h, " %s `%s`.", F->spanEnd > target ? "are" : "is", F->xl);
    }
    int rest[48], nr = 0;
    for (int i = delLead || !target ? 0 : 1; i < ni; i++)
        if (!items[i].del) rest[nr++] = i;
    for (int i = 1; i < nr; i++)
        for (int k = i; k > 0 && items[rest[k]].line < items[rest[k - 1]].line; k--) {
            int t = rest[k];
            rest[k] = rest[k - 1];
            rest[k - 1] = t;
        }
    if (nr == 1) {
        int l = items[rest[0]].line;
        bput(&h, cx->L[l].spanEnd > l ? " Lines " : " Line ");
        putLines(&h, cx, l);
        bputf(&h, " %s %s %s: in Aether %s `%s`.", cx->L[l].spanEnd > l ? "are" : "is", LANG, delLead ? "as well" : "too",
              cx->L[l].spanEnd > l ? "they are" : "it is", cx->L[l].xl);
    } else if (nr > 1) {
        bput(&h, " Lines ");
        for (int i = 0; i < nr; i++) {
            bput(&h, i == 0 ? "" : i == nr - 1 ? " and " : ", ");
            putLines(&h, cx, items[rest[i]].line);
        }
        bputf(&h, " are %s %s: in Aether they are ", LANG, delLead ? "as well" : "too");
        for (int i = 0; i < nr; i++)
            bputf(&h, "%s`%s`", i == 0 ? "" : i == nr - 1 ? " and " : ", ", cx->L[items[rest[i]].line].xl);
        bput(&h, ".");
    }
    bool done[48] = { false };
    for (int i = 0; i < ni; i++) {
        if (!items[i].del || done[i] || items[i].line == delLead) continue;
        const char *why = cx->L[items[i].line].why;
        int grp[48], ng = 0;
        for (int k = i; k < ni; k++)
            if (items[k].del && !done[k] && !strcmp(cx->L[items[k].line].why, why)) {
                grp[ng++] = k;
                done[k] = true;
            }
        bput(&h, ng > 1 || cx->L[items[grp[0]].line].spanEnd > items[grp[0]].line ? " Delete lines " : " Delete line ");
        for (int k = 0; k < ng; k++) {
            bput(&h, k == 0 ? "" : k == ng - 1 ? " and " : ", ");
            putLines(&h, cx, items[grp[k]].line);
        }
        bputf(&h, ": %s.", why);
    }
    int more = 0, firstMore = 0, lastMore = 0;
    unsigned toldForms = 0, pending = 0;
    bool unsignedParse = false; /* Rust: an untold parse into a `u32` or another unsigned type */
    for (int l = 1; l <= cx->n; l++) {
        SLine *L = &cx->L[l];
        if (told[l]) {
            toldForms |= L->forms;
            continue;
        }
        if (L->kind != CS_L_CODE || L->inSpan || (L->res != CS_R_OK && L->res != CS_R_FAIL)) continue;
        more++;
        if (!firstMore) firstMore = l;
        lastMore = l;
        pending |= L->forms;
        const char *e = L->spanEnd > l ? cx->L[L->spanEnd].b : L->b;
        if (g_rust && hasText(L->a, e, ".parse") && hasWord(L->a, e, "match") &&
            (hasWord(L->a, e, "u8") || hasWord(L->a, e, "u16") || hasWord(L->a, e, "u32") || hasWord(L->a, e, "u64") ||
             hasWord(L->a, e, "usize")))
            unsignedParse = true;
    }
    if (more) {
        bool only = !target && !delLead && !ni;
        if (more == 1 && cx->L[firstMore].spanEnd > firstMore)
            bputf(&h, only ? " lines %d to %d are still %s" : " Lines %d to %d are still %s", firstMore,
                  cx->L[firstMore].spanEnd, LANG);
        else if (more == 1) bputf(&h, only ? " line %d is still %s" : " Line %d is still %s", firstMore, LANG);
        else bputf(&h, only ? " %d lines, %d to %d, are still %s" : " %d more lines, %d to %d, are still %s", more,
                   firstMore, lastMore, LANG);
        /* a line this file cannot tell still has the forms its words name */
        for (int l = 1; l <= cx->n; l++) {
            SLine *L = &cx->L[l];
            if (told[l] || L->res != CS_R_FAIL || L->inSpan || g_rb) continue;
            const char *e = L->spanEnd > l ? cx->L[L->spanEnd].b : L->b;
            if (g_ts) {
                /* the TypeScript as written */
                const char *a = L->oa;
                e = L->spanEnd > l ? cx->L[L->spanEnd].ob : L->ob;
                if (hasText(a, e, "console.")) pending |= CS_F_PRINT;
                if (hasText(a, e, "`") || hasText(a, e, "toFixed")) pending |= CS_F_FMT;
                if (hasText(a, e, "parse") || hasText(a, e, "isNaN") || hasText(a, e, "Number(")) pending |= CS_F_TRY;
                if (hasText(a, e, "Math.")) pending |= CS_F_CONV;
                if (hasWord(a, e, "switch") || hasWord(a, e, "case")) pending |= CS_F_SWITCH;
                if (hasText(a, e, ".sort(")) pending |= CS_F_SORT;
                if (hasText(a, e, "Map") || hasText(a, e, ".get(") || hasText(a, e, ".set(") || hasText(a, e, ".has("))
                    pending |= CS_F_MAP;
                if (hasText(a, e, ".filter(") || hasText(a, e, ".map(") || hasText(a, e, ".reduce(")) pending |= CS_F_LINQ;
                if (hasText(a, e, ".push(") || hasText(a, e, "[]")) pending |= CS_F_LIST;
                if (hasWord(a, e, "for") || hasWord(a, e, "if") || hasWord(a, e, "while")) pending |= CS_F_BLOCK;
                if (hasWord(a, e, "interface") || hasWord(a, e, "type")) pending |= CS_F_TYPE;
                if (hasWord(a, e, "function") || hasWord(a, e, "return")) pending |= CS_F_FUN;
                if (hasWord(a, e, "const") || hasWord(a, e, "let") || hasText(a, e, "===")) pending |= CS_F_DECL;
                if (hasText(a, e, ".length") || hasText(a, e, ".trim") || hasText(a, e, ".split") ||
                    hasText(a, e, ".toLowerCase"))
                    pending |= CS_F_METHOD;
                if (hasText(a, e, "++") || hasText(a, e, "--")) pending |= CS_F_INC;
                if (hasWord(a, e, "null") || hasWord(a, e, "undefined")) pending |= CS_F_OPT;
                if (hasWord(a, e, "class") || hasText(a, e, "this.")) pending |= CS_F_PROP;
                if (hasText(a, e, "Object.") || hasWord(a, e, "in")) pending |= CS_F_MAP;
                if (hasText(a, e, ".padEnd(") || hasText(a, e, ".padStart(")) pending |= CS_F_FMT;
                continue;
            }
            if (g_go) {
                /* the Go as written */
                const char *a = L->oa;
                e = L->spanEnd > l ? cx->L[L->spanEnd].ob : L->ob;
                if (hasText(a, e, "fmt.Print")) pending |= CS_F_PRINT;
                if (hasText(a, e, "Sprintf") || hasText(a, e, "%.")) pending |= CS_F_FMT;
                if (hasText(a, e, "strconv.")) pending |= hasWord(a, e, "err") ? CS_F_TRY : CS_F_CONV;
                if (hasText(a, e, "float64(") || hasText(a, e, "int(")) pending |= CS_F_CONV;
                if (hasWord(a, e, "switch") || hasWord(a, e, "case")) pending |= CS_F_SWITCH;
                if (hasText(a, e, "sort.")) pending |= CS_F_SORT;
                if (hasText(a, e, "map[") || hasText(a, e, "make(map")) pending |= CS_F_MAP;
                if (hasText(a, e, "append(") || hasText(a, e, "[]")) pending |= CS_F_LIST;
                if (hasWord(a, e, "for")) pending |= CS_F_BLOCK;
                if (hasWord(a, e, "struct")) pending |= CS_F_TYPE;
                if (hasWord(a, e, "func") || hasWord(a, e, "return")) pending |= CS_F_FUN;
                if (hasText(a, e, ":=") || hasWord(a, e, "var")) pending |= CS_F_DECL;
                if (hasText(a, e, "strings.") || hasText(a, e, "len(")) pending |= CS_F_METHOD;
                if (hasText(a, e, "++") || hasText(a, e, "--")) pending |= CS_F_INC;
                if (hasWord(a, e, "nil")) pending |= CS_F_OPT;
                continue;
            }
            if (g_rust) {
                if (hasText(L->a, e, "println!") || hasText(L->a, e, "print!")) pending |= CS_F_PRINT;
                if (hasText(L->a, e, "format!") || hasText(L->a, e, "{:")) pending |= CS_F_FMT;
                if (hasText(L->a, e, ".parse")) pending |= hasWord(L->a, e, "match") ? CS_F_TRY : CS_F_CONV;
                if (hasWord(L->a, e, "as")) pending |= CS_F_CONV;
                if (hasWord(L->a, e, "match") && !hasText(L->a, e, ".parse")) pending |= CS_F_SWITCH;
                if (hasText(L->a, e, ".iter()") || hasText(L->a, e, ".filter(") || hasText(L->a, e, ".map(") ||
                    hasText(L->a, e, ".collect") || hasText(L->a, e, ".sum"))
                    pending |= CS_F_LINQ;
                if (hasText(L->a, e, ".sort") || hasText(L->a, e, ".dedup") || hasText(L->a, e, "max_by") ||
                    hasText(L->a, e, "min_by"))
                    pending |= CS_F_SORT;
                if (hasText(L->a, e, "Map<") || hasText(L->a, e, "Map::") || hasText(L->a, e, ".entry(") ||
                    hasText(L->a, e, ".insert(") || hasText(L->a, e, ".get(") || hasText(L->a, e, "contains_key") ||
                    hasText(L->a, e, "HashSet"))
                    pending |= CS_F_MAP;
                if (hasText(L->a, e, "or_default().push") || hasText(L->a, e, "or_insert_with(Vec::new)")) pending |= CS_F_GROUP;
                if ((hasText(L->a, e, ".keys()") || hasText(L->a, e, ".iter()") || hasText(L->a, e, ".values()") ||
                     hasWord(L->a, e, "for")) && strstr(cx->src, "BTreeMap"))
                    pending |= CS_F_ORDER;
                if (hasText(L->a, e, "Vec") || hasText(L->a, e, "vec!") || hasText(L->a, e, ".push(")) pending |= CS_F_LIST;
                if (hasWord(L->a, e, "for") || hasWord(L->a, e, "loop")) pending |= CS_F_BLOCK;
                if (hasWord(L->a, e, "struct") || hasText(L->a, e, "#[")) pending |= CS_F_TYPE;
                if (hasWord(L->a, e, "fn") || hasWord(L->a, e, "return")) pending |= CS_F_FUN;
                if (hasWord(L->a, e, "impl") || hasText(L->a, e, "self.")) pending |= CS_F_PROP;
                if (hasText(L->a, e, "Option") || hasText(L->a, e, "Some(") || hasWord(L->a, e, "None")) pending |= CS_F_OPT;
                if (hasText(L->a, e, ".to_lowercase") || hasText(L->a, e, ".trim") || hasText(L->a, e, ".len()") ||
                    hasText(L->a, e, ".split") || hasText(L->a, e, ".is_empty") || hasText(L->a, e, ".join("))
                    pending |= CS_F_METHOD;
                if (hasWord(L->a, e, "mut") || hasText(L->a, e, ": f64") || hasText(L->a, e, ": i32") ||
                    hasText(L->a, e, ": usize") || hasText(L->a, e, ": String") || hasText(L->a, e, "&str"))
                    pending |= CS_F_DECL;
                continue;
            }
            if (g_java) {
                if (hasText(L->a, e, "System.out")) pending |= CS_F_PRINT;
                if ((hasText(L->a, e, ".keySet()") || hasText(L->a, e, ".entrySet()") || hasText(L->a, e, ".values()")) &&
                    (strstr(cx->src, "TreeMap") || strstr(cx->src, "SortedMap")))
                    pending |= CS_F_ORDER;
                if (hasWord(L->a, e, "catch")) pending |= CS_F_TRY;
                if (hasText(L->a, e, ".stream()") || hasText(L->a, e, ".filter(") || hasText(L->a, e, "->")) pending |= CS_F_LINQ;
                if (hasText(L->a, e, "groupingBy")) pending |= CS_F_GROUP;
                if (hasText(L->a, e, "Comparator") || hasText(L->a, e, "sort(")) pending |= CS_F_SORT;
                if (hasWord(L->a, e, "switch")) pending |= CS_F_SWITCH;
                if (hasText(L->a, e, "++") || hasText(L->a, e, "--")) pending |= CS_F_INC;
                if (hasText(L->a, e, "Map<") || hasText(L->a, e, "Map<>") || hasText(L->a, e, ".put(") ||
                    hasText(L->a, e, ".merge(") || hasText(L->a, e, ".getOrDefault(")) pending |= CS_F_MAP;
                if (hasText(L->a, e, "List<") || hasText(L->a, e, "[]") || hasText(L->a, e, ".add(")) pending |= CS_F_LIST;
                if (hasWord(L->a, e, "for")) pending |= CS_F_BLOCK;
                if (hasWord(L->a, e, "class")) pending |= CS_F_TYPE;
                if (hasText(L->a, e, "%.") || hasText(L->a, e, "String.format")) pending |= CS_F_FMT;
                if (hasText(L->a, e, ".toLowerCase") || hasText(L->a, e, ".trim") || hasText(L->a, e, ".length") ||
                    hasText(L->a, e, ".size()") || hasText(L->a, e, ".split") || hasText(L->a, e, ".equals(") ||
                    hasText(L->a, e, ".compareTo(") || hasText(L->a, e, "String.join"))
                    pending |= CS_F_METHOD;
                if (hasText(L->a, e, ".parse") || hasText(L->a, e, "(double)") || hasText(L->a, e, "(int)")) pending |= CS_F_CONV;
                if (hasWord(L->a, e, "var")) pending |= CS_F_DECL;
                if (hasWord(L->a, e, "null")) pending |= CS_F_OPT;
                continue;
            }
            if (hasText(L->a, e, "Console.Write")) pending |= CS_F_PRINT;
            if (hasText(L->a, e, "TryParse") || hasText(L->a, e, "TryGetValue")) pending |= CS_F_TRY;
            if (hasText(L->a, e, ".Select(") || hasText(L->a, e, ".Where(")) pending |= CS_F_LINQ;
            if (hasText(L->a, e, "OrderBy") || hasText(L->a, e, ".Sort(")) pending |= CS_F_SORT;
            if (hasText(L->a, e, ".GroupBy(")) pending |= CS_F_GROUP;
            if (hasWord(L->a, e, "switch")) pending |= CS_F_SWITCH;
            if (hasText(L->a, e, "++") || hasText(L->a, e, "--")) pending |= CS_F_INC;
            if (hasText(L->a, e, "Dictionary")) pending |= CS_F_MAP;
            if (hasText(L->a, e, "List<") || hasText(L->a, e, "[]")) pending |= CS_F_LIST;
            if (hasWord(L->a, e, "foreach") || hasWord(L->a, e, "for")) pending |= CS_F_BLOCK;
            if (hasText(L->a, e, "{ get;")) pending |= CS_F_TYPE;
            if (hasText(L->a, e, ":F") || hasText(L->a, e, "ToString(\"")) pending |= CS_F_FMT;
            if (hasText(L->a, e, ".ToLower") || hasText(L->a, e, ".Trim") || hasText(L->a, e, ".Length") ||
                hasText(L->a, e, ".Count") || hasText(L->a, e, ".Split") || hasText(L->a, e, "string."))
                pending |= CS_F_METHOD;
            if (hasText(L->a, e, ".Parse(") || hasText(L->a, e, "(double)") || hasText(L->a, e, "(int)")) pending |= CS_F_CONV;
            if (hasWord(L->a, e, "var")) pending |= CS_F_DECL;
            if (hasText(L->a, e, "?")) pending |= CS_F_OPT;
        }
        int nf = 0;
        unsigned shown = 0;
        for (int pass = 0; pass < 2 && nf < 5; pass++)
            for (size_t i = 0; i < sizeof(kForms) / sizeof(kForms[0]) && nf < 5; i++) {
                unsigned bit = g_ts ? kTForms[i].bit : g_go ? kGForms[i].bit : g_rust ? kRForms[i].bit : g_java ? kJForms[i].bit : kForms[i].bit;
                const char *text = g_ts ? kTForms[i].text
                                   : g_go ? kGForms[i].text
                                   : g_rust ? kRForms[i].text
                                   : g_java ? kJForms[i].text
                                            : kForms[i].text;
                /* `try_parse_int` reads `-5`, which Rust's `u32` does not (a model tester's round 1380) */
                if (g_rust && !g_go && !g_ts && bit == CS_F_TRY && unsignedParse)
                    text = "`let n: u32 = match s.parse() { Ok(v) => v, Err(_) => { ...; continue; } };` is `let (n, nOk) = "
                           "try_parse_int(s); if !nOk || n < 0 { ...; continue; }`, since `try_parse_int` reads `-5` and a "
                           "`u32` does not, `i32` the same without `n < 0`, and `try_parse_real` reads an `f64`";
                if (!(pending & bit) || (shown & bit) || (pass == 0 && (toldForms & bit))) continue;
                if (h.u + strlen(text) + 60 > 2400) continue;
                bputf(&h, "%s%s", nf == 0 ? ": in Aether, " : "; ", text);
                shown |= bit;
                nf++;
            }
        bput(&h, nf ? "; and each statement ends with `;`." : ".");
    }
    free(told);
    if (!h.ok) return NULL;
    if (!aetherStderrMuted()) {
        g_csLastSrc = src;
        g_csLastLen = strlen(src);
        g_csLastLine = line;
    }
    return g_csHint;
}

const char *aetherCsLineHint(int line) { return csHint(line); }
