/* Zig lines in Aether's words.
 *
 * A hurried model with Zig habits writes `const std = @import("std");`, `pub
 * fn main() !void {`, `const stdout = std.io.getStdOut().writer();`, a
 * general purpose allocator, `const lines = [_][]const u8{ ... };`,
 * `std.StringHashMap(Stats).init(allocator)` with `defer stats.deinit();`,
 * `for (lines) |line| {`, `std.mem.splitScalar(u8, line, ',')` read with
 * `it.next() orelse { ... }`, `std.fmt.parseInt(u32, s, 10) catch { ... }`,
 * `getOrPut` and `entry.value_ptr`, `@as(f64, @floatFromInt(n))`,
 * `std.mem.sort` with a `lessThan` function, `while (d <= 7) : (d += 1)` and
 * `try stdout.print("{s}: {d:.1}\n", .{ name, x })` (a model tester's Zig
 * series, round 1344, 2026-12-09, whose first answer was a bare SYN-001 on
 * line 1's `@`). When the program is plainly Zig, an error on a Zig line is
 * told that line as Aether writes it, with the program's other Zig lines from
 * its top (eight in all at most), the lines Aether does without (the import,
 * `main`, the allocator, `defer`), and the Aether form of each Zig form the
 * rest use, as the Bash module does (sh_hints.c).
 *
 * aetherZigLineHint(line) gives that hint, or NULL when the program is not
 * Zig or the module cannot tell the line. AETHER_ZIG_DEBUG=1 prints its
 * reading of each line to stderr. */

#include "aether/zig_hints.h"
#include "aether/nim_hints.h"
#include "aether/swift_hints.h"
#include "aether/hint_lines.h"
#include "aether/parser.h"
#include "core/globals.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ZB 1600

typedef struct {
    char *s;
    size_t n, u;
    bool ok;
} ZBuf;

static void binit(ZBuf *b, char *s, size_t n) {
    b->s = s;
    b->n = n;
    b->u = 0;
    b->ok = true;
    s[0] = '\0';
}

static void bputn(ZBuf *b, const char *s, size_t len) {
    if (!b->ok) return;
    if (b->u + len + 1 > b->n) {
        b->ok = false;
        return;
    }
    memcpy(b->s + b->u, s, len);
    b->u += len;
    b->s[b->u] = '\0';
}

static void bput(ZBuf *b, const char *s) { bputn(b, s, strlen(s)); }

static void bputf(ZBuf *b, const char *fmt, ...) {
    char tmp[4000];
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
static bool identStart(char c) { return isalpha((unsigned char)c) || c == '_'; }

static const char *skipSp(const char *c, const char *b) {
    while (c < b && (*c == ' ' || *c == '\t' || *c == '\r' || *c == '\n')) c++;
    return c;
}

static void trim(const char **a, const char **b) {
    *a = skipSp(*a, *b);
    while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t' || (*b)[-1] == '\r' || (*b)[-1] == '\n')) (*b)--;
}

static bool spanIs(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return (size_t)(b - a) == n && memcmp(a, w, n) == 0;
}

static bool startsWith(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return (size_t)(b - a) >= n && memcmp(a, w, n) == 0;
}

static bool startsWord(const char *a, const char *b, const char *w) {
    size_t n = strlen(w);
    return startsWith(a, b, w) && (a + n == b || !wordCh(a[n]));
}

static const char *wordEnd(const char *c, const char *b) {
    while (c < b && wordCh(*c)) c++;
    return c;
}

static const char *lineEnd(const char *ls) {
    const char *e = strchr(ls, '\n');
    return e ? e : ls + strlen(ls);
}

/* past a "..." or '...' that starts at q, or NULL */
static const char *strEnd(const char *q, const char *b) {
    char d = *q;
    for (const char *c = q + 1; c < b; c++) {
        if (*c == '\\') {
            c++;
            continue;
        }
        if (*c == d) return c + 1;
        if (*c == '\n') return NULL;
    }
    return NULL;
}

/* past the bracket that closes the one at `open`, or NULL */
static const char *matchClose(const char *open, const char *b) {
    int depth = 0;
    for (const char *c = open; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            const char *e = strEnd(c, b);
            if (!e) return NULL;
            c = e - 1;
            continue;
        }
        if (*c == '(' || *c == '[' || *c == '{') depth++;
        else if (*c == ')' || *c == ']' || *c == '}') {
            if (--depth == 0) return c + 1;
            if (depth < 0) return NULL;
        }
    }
    return NULL;
}

/* the top-level pieces of a..b between `sep`s; -1 when there are more than max */
static int splitTop(const char *a, const char *b, char sep, const char **pa, const char **pb, int max) {
    int n = 0, depth = 0;
    const char *s = a;
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            const char *e = strEnd(c, b);
            if (!e) return -1;
            c = e - 1;
            continue;
        }
        if (*c == '(' || *c == '[' || *c == '{') depth++;
        else if (*c == ')' || *c == ']' || *c == '}') depth--;
        else if (*c == sep && depth == 0) {
            if (n >= max) return -1;
            pa[n] = s;
            pb[n] = c;
            trim(&pa[n], &pb[n]);
            n++;
            s = c + 1;
        }
    }
    const char *ta = s, *tb = b;
    trim(&ta, &tb);
    if (ta < tb) {
        if (n >= max) return -1;
        pa[n] = ta;
        pb[n] = tb;
        n++;
    }
    return n;
}

/* the first top-level `w` (a word) in a..b, or NULL */
static const char *findTopWord(const char *a, const char *b, const char *w) {
    int depth = 0;
    size_t n = strlen(w);
    for (const char *c = a; c < b; c++) {
        if (*c == '"' || *c == '\'') {
            const char *e = strEnd(c, b);
            if (!e) return NULL;
            c = e - 1;
            continue;
        }
        if (*c == '(' || *c == '[' || *c == '{') depth++;
        else if (*c == ')' || *c == ']' || *c == '}') depth--;
        else if (depth == 0 && (c == a || !wordCh(c[-1])) && (size_t)(b - c) >= n && !memcmp(c, w, n) &&
                 (c + n == b || !wordCh(c[n])))
            return c;
    }
    return NULL;
}

/* ---- the program's lines ---- */

enum { ZG_L_BLANK, ZG_L_CMT, ZG_L_CODE };
enum { ZG_Z_SAME, ZG_Z_OK, ZG_Z_DEL, ZG_Z_FAIL };
enum { ZG_B_BLOCK, ZG_B_MAIN, ZG_B_STRUCT, ZG_B_ARRAY, ZG_B_FN, ZG_B_STEP };

enum {
    ZG_F_IMPORT = 1u << 0, ZG_F_MAIN = 1u << 1, ZG_F_ALLOC = 1u << 2, ZG_F_OUT = 1u << 3, ZG_F_DECL = 1u << 4, ZG_F_ARRAY = 1u << 5,
    ZG_F_MAP = 1u << 6, ZG_F_ENTRY = 1u << 7, ZG_F_LIST = 1u << 8, ZG_F_FOR = 1u << 9, ZG_F_WHILE = 1u << 10, ZG_F_IF = 1u << 11,
    ZG_F_SPLIT = 1u << 12, ZG_F_PARSE = 1u << 13, ZG_F_CAST = 1u << 14, ZG_F_SORT = 1u << 15, ZG_F_STRUCT = 1u << 16,
    ZG_F_FN = 1u << 17, ZG_F_LEN = 1u << 18, ZG_F_SORTKEY = 1u << 19, ZG_F_OPT = 1u << 20
};

typedef struct {
    const char *ls, *le; /* the line */
    const char *a, *b;   /* its code, without a `//` comment, trimmed */
    const char *cm;      /* the comment's text after `//`, or NULL */
    int kind, res;
    int open, openLine;  /* a `{` left open on the line: its kind; a `}` line: the line it closes */
    int closeLine;       /* an opener: the line of its `}` */
    int spanEnd;         /* a statement over several lines: its last line */
    bool inSpan, quiet, aeth;
    char *xl;
    char why[220];
    unsigned forms;
    char step[120]; /* `while (c) : (i += 1) {`: `i += 1;` for its `}` */
    char defName[48];    /* a deleted line's name (`entry`, `kit`, `lessThan`) ... */
    int usedFrom, usedTo; /* ... and the first and last lines that use it */
} ZLine;

enum { ZG_N_VAL, ZG_N_SPLIT, ZG_N_ENTRY, ZG_N_KEYIT, ZG_N_MAPIT, ZG_N_KEYREF, ZG_N_MAPENT, ZG_N_OUT, ZG_N_ALLOC, ZG_N_OPT };

typedef struct {
    char name[48], ty[64];
    int kind, nexts;
    char map[48], key[160], sep[24];
} ZName;

typedef struct {
    char name[48];
    int nf;
    char fname[16][32], fty[16][48];
} ZStruct;

typedef struct {
    char field[32]; /* "" for the element itself */
    bool desc;
} ZKey;

typedef struct {
    char name[48];
    int line, end;
    bool isMain, cmp, desc;
    char ret[64];
    ZKey keys[4];
    int nkeys;
} ZFn;

#define Z_MAXV 256

typedef struct {
    const char *src;
    int n;
    ZLine *L;
    ZName v[Z_MAXV];
    int nv;
    ZStruct st[16];
    int nst;
    ZFn f[16];
    int nf;
    unsigned forms;
    int line;
    int depthFail;
} ZCx;

static PSCAL_THREAD_LOCAL ZCx g_zcx;
static PSCAL_THREAD_LOCAL char g_zigHint[6000];
/* the program and line last told: a second error on that line gets a short hint */
static PSCAL_THREAD_LOCAL const char *g_zigLastSrc;
static PSCAL_THREAD_LOCAL size_t g_zigLastLen;
static PSCAL_THREAD_LOCAL int g_zigLastLine;

static void freePlan(ZCx *cx) {
    if (cx->L) {
        for (int l = 0; l <= cx->n + 1; l++) free(cx->L[l].xl);
        free(cx->L);
    }
    cx->L = NULL;
}

static ZName *findN(ZCx *cx, const char *a, const char *b) {
    for (int i = cx->nv - 1; i >= 0; i--)
        if (spanIs(a, b, cx->v[i].name)) return &cx->v[i];
    return NULL;
}

static ZName *addN(ZCx *cx, const char *a, const char *b, const char *ty, int kind) {
    if (b - a <= 0 || b - a >= 48) return NULL;
    ZName *v = findN(cx, a, b);
    if (!v) {
        if (cx->nv >= Z_MAXV) return NULL;
        v = &cx->v[cx->nv++];
    }
    memset(v, 0, sizeof(*v));
    memcpy(v->name, a, (size_t)(b - a));
    snprintf(v->ty, sizeof(v->ty), "%s", ty ? ty : "");
    v->kind = kind;
    return v;
}

static ZStruct *findSt(ZCx *cx, const char *a, const char *b) {
    for (int i = 0; i < cx->nst; i++)
        if (spanIs(a, b, cx->st[i].name)) return &cx->st[i];
    return NULL;
}

static ZFn *findFn(ZCx *cx, const char *a, const char *b) {
    for (int i = 0; i < cx->nf; i++)
        if (spanIs(a, b, cx->f[i].name)) return &cx->f[i];
    return NULL;
}

/* names Aether keeps for itself */
static bool reserved(const char *a, const char *b) {
    static const char *const kw[] = { "let", "loop", "fx", "type", "ret", "new", "in", "step", "fn", "all", "any",
                                      "par", "mod", "use" };
    for (size_t i = 0; i < sizeof(kw) / sizeof(kw[0]); i++)
        if (spanIs(a, b, kw[i])) return true;
    return false;
}

/* ---- types ---- */

static bool isList(const char *t) {
    size_t n = strlen(t);
    return n > 2 && !strcmp(t + n - 2, "[]");
}

static bool isMap(const char *t) { return !strncmp(t, "Map[Text, ", 10); }

static void valueOf(const char *t, char *out, size_t n) {
    size_t l = strlen(t);
    if (isMap(t) && l > 11) snprintf(out, n, "%.*s", (int)(l - 11), t + 10);
    else out[0] = '\0';
}

/* what `x[i]` is */
static void elemOf(const char *t, char *out, size_t n) {
    size_t l = strlen(t);
    if (isMap(t)) valueOf(t, out, n);
    else if (l > 2 && !strcmp(t + l - 2, "[]")) snprintf(out, n, "%.*s", (int)(l - 2), t);
    else if (!strcmp(t, "Text")) snprintf(out, n, "Text");
    else out[0] = '\0';
}

/* a Zig type in Aether's words */
static bool zigType(ZCx *cx, const char *a, const char *b, char *out, size_t n) {
    if (pscalStackLow()) return false;
    trim(&a, &b);
    if (a >= b) return false;
    static const char *const ints[] = { "u8", "u16", "u32", "u64", "u128", "usize", "i8", "i16", "i32", "i64",
                                        "i128", "isize", "comptime_int", "c_int", "c_long", "c_uint" };
    for (size_t i = 0; i < sizeof(ints) / sizeof(ints[0]); i++)
        if (spanIs(a, b, ints[i])) {
            snprintf(out, n, "Int");
            return true;
        }
    if (spanIs(a, b, "f16") || spanIs(a, b, "f32") || spanIs(a, b, "f64") || spanIs(a, b, "f80") ||
        spanIs(a, b, "f128") || spanIs(a, b, "comptime_float")) {
        snprintf(out, n, "Real");
        return true;
    }
    if (spanIs(a, b, "bool")) {
        snprintf(out, n, "Bool");
        return true;
    }
    /* `[]const u8` without its spaces */
    char sq[96];
    size_t k = 0;
    for (const char *c = a; c < b && k + 1 < sizeof(sq); c++)
        if (*c != ' ') sq[k++] = *c;
    sq[k] = '\0';
    if (!strcmp(sq, "[]constu8") || !strcmp(sq, "[]u8") || !strcmp(sq, "[:0]constu8") || !strcmp(sq, "[:0]u8")) {
        snprintf(out, n, "Text");
        return true;
    }
    if (*a == '[') {
        const char *e = memchr(a, ']', (size_t)(b - a));
        if (!e) return false;
        const char *t = skipSp(e + 1, b);
        if (startsWord(t, b, "const")) t = skipSp(t + 5, b);
        char el[64];
        if (!zigType(cx, t, b, el, sizeof(el)) || strchr(el, '[')) return false;
        snprintf(out, n, "%s[]", el);
        return true;
    }
    const char *c = a;
    if (startsWith(c, b, "std.")) c += 4;
    if (startsWith(c, b, "ArrayList(") && b[-1] == ')') {
        char el[64];
        if (!zigType(cx, c + 10, b - 1, el, sizeof(el)) || strchr(el, '[')) return false;
        snprintf(out, n, "%s[]", el);
        return true;
    }
    static const char *const maps[] = { "StringHashMap(", "StringArrayHashMap(", "StringHashMapUnmanaged(",
                                         "StringArrayHashMapUnmanaged(" };
    for (size_t i = 0; i < sizeof(maps) / sizeof(maps[0]); i++)
        if (startsWith(c, b, maps[i]) && b[-1] == ')') {
            char v[64];
            if (!zigType(cx, c + strlen(maps[i]), b - 1, v, sizeof(v)) || isMap(v)) return false;
            snprintf(out, n, "Map[Text, %s]", v);
            return true;
        }
    if (findSt(cx, a, b)) {
        snprintf(out, n, "%.*s", (int)(b - a), a);
        return true;
    }
    return false;
}

/* `v` as type `want`: an `Int` literal for a `Real` gets its `.0`, an `Int` its `real(...)` */
static bool asType(ZBuf *o, const char *v, const char *have, const char *want) {
    if (!want[0] || !strcmp(have, want) || !have[0]) {
        bput(o, v);
        return o->ok;
    }
    if (!strcmp(want, "Real") && !strcmp(have, "Int")) {
        size_t n = strlen(v);
        bool lit = n > 0 && strspn(v + (v[0] == '-'), "0123456789") == n - (v[0] == '-');
        if (lit) bputf(o, "%s.0", v);
        else bputf(o, "real(%s)", v);
        return o->ok;
    }
    return false;
}

/* ---- expressions ---- */

static bool xExpr(ZCx *cx, const char *a, const char *b, ZBuf *o, char *ty);
static bool xStructLit(ZCx *cx, const char *stName, const char *a, const char *b, ZBuf *o);

/* `"..."` as Aether writes it */
static bool xString(const char *a, const char *b, ZBuf *o) {
    for (const char *c = a + 1; c < b - 1; c++)
        if (*c == '\\' && (c[1] == 'x' || c[1] == 'u')) return false;
    bputn(o, a, (size_t)(b - a));
    return o->ok;
}

/* the arguments of a call whose `(` is at `open`; -1 on failure */
static int callArgs(const char *open, const char *b, const char **pa, const char **pb, int max, const char **after) {
    const char *e = matchClose(open, b);
    if (!e) return -1;
    *after = e;
    return splitTop(open + 1, e - 1, ',', pa, pb, max);
}

/* `@as(T, e)`, `@floatFromInt(e)`, `@min(a, b)`, ...: `c` at the `@` */
static const char *xBuiltin(ZCx *cx, const char *c, const char *b, ZBuf *o, char *ty) {
    const char *w = wordEnd(c + 1, b);
    if (w >= b || *w != '(') return NULL;
    const char *pa[4], *pb[4], *after;
    int n = callArgs(w, b, pa, pb, 4, &after);
    if (n < 0) return NULL;
    char ab[ZB], at[64];
    ZBuf ao;
    binit(&ao, ab, sizeof(ab));
    if (spanIs(c, w, "@as") && n == 2) {
        char want[64];
        if (!zigType(cx, pa[0], pb[0], want, sizeof(want)) || !xExpr(cx, pa[1], pb[1], &ao, at)) return NULL;
        if (!asType(o, ab, at, want)) return NULL;
        snprintf(ty, 64, "%s", want);
    } else if (spanIs(c, w, "@floatFromInt") && n == 1) {
        if (!xExpr(cx, pa[0], pb[0], &ao, at)) return NULL;
        bputf(o, "real(%s)", ab);
        snprintf(ty, 64, "Real");
    } else if ((spanIs(c, w, "@intCast") || spanIs(c, w, "@floatCast") || spanIs(c, w, "@truncate")) && n == 1) {
        if (!xExpr(cx, pa[0], pb[0], o, ty)) return NULL;
    } else if ((spanIs(c, w, "@min") || spanIs(c, w, "@max")) && n == 2) {
        char bb2[ZB], bt[64];
        ZBuf bo;
        binit(&bo, bb2, sizeof(bb2));
        if (!xExpr(cx, pa[0], pb[0], &ao, at) || !xExpr(cx, pa[1], pb[1], &bo, bt)) return NULL;
        bool real = !strcmp(at, "Real") || !strcmp(bt, "Real");
        bputf(o, "%s(", c[2] == 'i' ? "min" : "max");
        if (!asType(o, ab, at, real ? "Real" : at)) return NULL;
        bput(o, ", ");
        if (!asType(o, bb2, bt, real ? "Real" : bt)) return NULL;
        bput(o, ")");
        snprintf(ty, 64, "%s", real ? "Real" : at);
    } else if ((spanIs(c, w, "@abs") || spanIs(c, w, "@sqrt")) && n == 1) {
        if (!xExpr(cx, pa[0], pb[0], &ao, at)) return NULL;
        bputf(o, "%s(%s)", c[1] == 'a' ? "abs" : "sqrt", ab);
        snprintf(ty, 64, "%s", c[1] == 'a' ? at : "Real");
    } else if ((spanIs(c, w, "@divTrunc") || spanIs(c, w, "@divFloor") || spanIs(c, w, "@mod") ||
                spanIs(c, w, "@rem")) &&
               n == 2) {
        char bb2[ZB], bt[64];
        ZBuf bo;
        binit(&bo, bb2, sizeof(bb2));
        if (!xExpr(cx, pa[0], pb[0], &ao, at) || !xExpr(cx, pa[1], pb[1], &bo, bt)) return NULL;
        bputf(o, "(%s %s %s)", ab, c[1] == 'd' ? "/" : "%", bb2);
        snprintf(ty, 64, "Int");
    } else return NULL;
    cx->forms |= ZG_F_CAST;
    return o->ok ? after : NULL;
}

/* `std.mem.eql(u8, a, b)`, `std.mem.join(allocator, ", ", xs)`, ...: `c` at `std.` */
static const char *xStd(ZCx *cx, const char *c, const char *b, ZBuf *o, char *ty) {
    const char *w = c;
    while (w < b && (wordCh(*w) || *w == '.')) w++;
    if (w >= b || *w != '(') return NULL;
    const char *pa[4], *pb[4], *after;
    int n = callArgs(w, b, pa, pb, 4, &after);
    if (n < 0) return NULL;
    char x1[ZB], x2[ZB], t1[64], t2[64];
    ZBuf o1, o2;
    binit(&o1, x1, sizeof(x1));
    binit(&o2, x2, sizeof(x2));
    if ((spanIs(c, w, "std.mem.eql") || spanIs(c, w, "std.mem.lessThan")) && n == 3) {
        if (!xExpr(cx, pa[1], pb[1], &o1, t1) || !xExpr(cx, pa[2], pb[2], &o2, t2)) return NULL;
        bputf(o, "(%s %s %s)", x1, c[8] == 'e' ? "==" : "<", x2);
        snprintf(ty, 64, "Bool");
    } else if (spanIs(c, w, "std.mem.join") && n == 3) {
        if (!xExpr(cx, pa[1], pb[1], &o1, t1) || !xExpr(cx, pa[2], pb[2], &o2, t2)) return NULL;
        bputf(o, "join(%s, %s)", x2, x1);
        snprintf(ty, 64, "Text");
    } else if (spanIs(c, w, "std.mem.trim") && n == 3) {
        if (!spanIs(pa[2], pb[2], "\" \"") && !spanIs(pa[2], pb[2], "\" \\t\"") &&
            !spanIs(pa[2], pb[2], "\" \\t\\r\\n\"") && !spanIs(pa[2], pb[2], "&std.ascii.whitespace"))
            return NULL;
        if (!xExpr(cx, pa[1], pb[1], &o1, t1)) return NULL;
        bputf(o, "trim(%s)", x1);
        snprintf(ty, 64, "Text");
    } else if ((spanIs(c, w, "std.ascii.allocLowerString") || spanIs(c, w, "std.ascii.allocUpperString") ||
                spanIs(c, w, "std.ascii.lowerString") || spanIs(c, w, "std.ascii.upperString")) &&
               n == 2) {
        if (!xExpr(cx, pa[1], pb[1], &o1, t1)) return NULL;
        bool low = strstr(c, "ower") && strstr(c, "ower") < w;
        bputf(o, "%s(%s)", low ? "lower" : "upper", x1);
        snprintf(ty, 64, "Text");
    } else if ((spanIs(c, w, "std.ascii.toLower") || spanIs(c, w, "std.ascii.toUpper")) && n == 1) {
        if (!xExpr(cx, pa[0], pb[0], &o1, t1)) return NULL;
        bputf(o, "%s(%s)", c[12] == 'L' ? "lower" : "upper", x1);
        snprintf(ty, 64, "Text");
    } else if (spanIs(c, w, "std.ascii.isDigit") && n == 1) {
        if (!xExpr(cx, pa[0], pb[0], &o1, t1)) return NULL;
        bputf(o, "is_digit(%s)", x1);
        snprintf(ty, 64, "Bool");
    } else return NULL;
    return o->ok ? after : NULL;
}

/* an operand with its `.field`, `[i]` and calls; `*getMap`/`*getKey` set by a map's `.get(k)` */
static const char *xPostfix(ZCx *cx, const char *c, const char *b, ZBuf *o, char *ty) {
    if (pscalStackLow()) return NULL;
    c = skipSp(c, b);
    if (c >= b) return NULL;
    char pb_[ZB];
    ZBuf p;
    binit(&p, pb_, sizeof(pb_));
    char t[64] = "";
    int kind = ZG_N_VAL;
    ZName *nm = NULL;
    char getMap[ZB] = "", getKey[ZB] = "";
    const char *e;
    if (*c == '(') {
        e = matchClose(c, b);
        if (!e) return NULL;
        char ib[ZB];
        ZBuf io;
        binit(&io, ib, sizeof(ib));
        if (!xExpr(cx, c + 1, e - 1, &io, t)) return NULL;
        bputf(&p, "(%s)", ib);
        c = e;
    } else if (*c == '"') {
        e = strEnd(c, b);
        if (!e || !xString(c, e, &p)) return NULL;
        snprintf(t, sizeof(t), "Text");
        c = e;
    } else if (*c == '\'') {
        /* a byte: one character of Text */
        e = strEnd(c, b);
        if (!e || e - c < 3) return NULL;
        if (e - c == 3) {
            if (c[1] == '"') bput(&p, "\"\\\"\"");
            else bputf(&p, "\"%c\"", c[1]);
        } else if (e - c == 4 && c[1] == '\\' && strchr("nt\\'", c[2]))
            bputf(&p, c[2] == '\'' ? "\"'\"" : "\"\\%c\"", c[2]);
        else return NULL;
        snprintf(t, sizeof(t), "Text");
        c = e;
    } else if (isdigit((unsigned char)*c)) {
        e = c;
        bool real = false;
        while (e < b && (isalnum((unsigned char)*e) || *e == '_' || (*e == '.' && e + 1 < b && isdigit((unsigned char)e[1])))) {
            if (*e == '.' || *e == 'e' || *e == 'E') real = true;
            if (*e == 'x' || *e == 'o' || *e == 'b') return NULL;
            e++;
        }
        for (const char *z = c; z < e; z++)
            if (*z != '_') bputn(&p, z, 1);
        snprintf(t, sizeof(t), "%s", real ? "Real" : "Int");
        c = e;
    } else if (*c == '@') {
        c = xBuiltin(cx, c, b, &p, t);
        if (!c) return NULL;
    } else if (startsWith(c, b, "std.")) {
        c = xStd(cx, c, b, &p, t);
        if (!c) return NULL;
    } else if (identStart(*c)) {
        e = wordEnd(c, b);
        if (spanIs(c, e, "true") || spanIs(c, e, "false")) {
            bputn(&p, c, (size_t)(e - c));
            snprintf(t, sizeof(t), "Bool");
        } else if (spanIs(c, e, "null") || spanIs(c, e, "undefined") || spanIs(c, e, "try") || reserved(c, e))
            return NULL;
        else {
            ZFn *f = findFn(cx, c, e);
            ZStruct *st = findSt(cx, c, e);
            const char *q = skipSp(e, b);
            nm = findN(cx, c, e);
            if (!nm && st && q < b && *q == '{') {
                const char *qe = matchClose(q, b);
                if (!qe || !xStructLit(cx, st->name, q, qe, &p)) return NULL;
                snprintf(t, sizeof(t), "%s", st->name);
                e = qe;
            } else if (!nm && f && q < b && *q == '(') {
                const char *pa[8], *pb2[8], *after;
                int n = callArgs(q, b, pa, pb2, 8, &after);
                if (n < 0) return NULL;
                bputf(&p, "%s(", f->name);
                snprintf(t, sizeof(t), "%s", f->ret);
                for (int i = 0; i < n; i++) {
                    char ab[ZB], at[64];
                    ZBuf ao;
                    binit(&ao, ab, sizeof(ab));
                    if (!xExpr(cx, pa[i], pb2[i], &ao, at)) return NULL;
                    bputf(&p, "%s%s", i ? ", " : "", ab);
                }
                bput(&p, ")");
                e = after;
            } else if (nm && nm->kind == ZG_N_OPT) {
                /* `top == null`, `top != null`, `top.?` */
                ZName *m = findN(cx, nm->map, nm->map + strlen(nm->map));
                if (!m) return NULL;
                const char *q2 = skipSp(e, b);
                bool eq = startsWith(q2, b, "=="), ne = startsWith(q2, b, "!=");
                if (eq || ne) {
                    const char *z = skipSp(q2 + 2, b);
                    if (!startsWord(z, b, "null")) return NULL;
                    bputf(&p, "%shas(%s, %s)", eq ? "!" : "", nm->map, nm->key);
                    snprintf(t, sizeof(t), "Bool");
                    e = z + 4;
                } else if (e + 1 < b && e[0] == '.' && e[1] == '?') {
                    bputf(&p, "%s[%s]", nm->map, nm->key);
                    valueOf(m->ty, t, sizeof(t));
                    e += 2;
                } else return NULL;
                cx->forms |= ZG_F_OPT;
            } else {
                if (nm && (nm->kind == ZG_N_OUT || nm->kind == ZG_N_ALLOC || nm->kind == ZG_N_SPLIT || nm->kind == ZG_N_KEYIT ||
                           nm->kind == ZG_N_MAPIT))
                    return NULL;
                bputn(&p, c, (size_t)(e - c));
                if (nm) {
                    snprintf(t, sizeof(t), "%s", nm->ty);
                    kind = nm->kind;
                }
            }
        }
        c = e;
    } else return NULL;
    /* the chain */
    for (;;) {
        if (c < b && *c == '.' && c + 1 < b && c[1] == '?') {
            c += 2;
            continue;
        }
        if (c < b && *c == '.' && c + 1 < b && c[1] == '*') {
            if (kind != ZG_N_KEYREF && kind != -1) return NULL;
            c += 2;
            continue;
        }
        if (c < b && *c == '.' && c + 1 < b && identStart(c[1])) {
            const char *fa = c + 1, *fe = wordEnd(fa, b);
            const char *q = fe;
            if (q < b && *q == '(') {
                const char *pa[4], *pb2[4], *after;
                int n = callArgs(q, b, pa, pb2, 4, &after);
                if (n < 0 || !isMap(t)) return NULL;
                char kb[ZB], kt[64], cur[ZB];
                ZBuf ko;
                binit(&ko, kb, sizeof(kb));
                snprintf(cur, sizeof(cur), "%s", pb_);
                char vt[64];
                valueOf(t, vt, sizeof(vt));
                if (spanIs(fa, fe, "count") && n == 0) {
                    binit(&p, pb_, sizeof(pb_));
                    bputf(&p, "length(keys(%s))", cur);
                    snprintf(t, sizeof(t), "Int");
                } else if (n == 1 && (spanIs(fa, fe, "get") || spanIs(fa, fe, "contains"))) {
                    if (!xExpr(cx, pa[0], pb2[0], &ko, kt)) return NULL;
                    binit(&p, pb_, sizeof(pb_));
                    if (fa[0] == 'g') {
                        bputf(&p, "%s[%s]", cur, kb);
                        snprintf(getMap, sizeof(getMap), "%s", cur);
                        snprintf(getKey, sizeof(getKey), "%s", kb);
                        snprintf(t, sizeof(t), "%s", vt);
                    } else {
                        bputf(&p, "has(%s, %s)", cur, kb);
                        snprintf(t, sizeof(t), "Bool");
                    }
                    cx->forms |= ZG_F_MAP;
                } else return NULL;
                kind = ZG_N_VAL;
                c = after;
                continue;
            }
            if (getMap[0] && !spanIs(fa, fe, "len")) getMap[0] = '\0';
            if (kind == ZG_N_ENTRY && nm) {
                binit(&p, pb_, sizeof(pb_));
                char vt[64];
                ZName *m = findN(cx, nm->map, nm->map + strlen(nm->map));
                if (!m) return NULL;
                valueOf(m->ty, vt, sizeof(vt));
                if (spanIs(fa, fe, "found_existing")) {
                    bputf(&p, "has(%s, %s)", nm->map, nm->key);
                    snprintf(t, sizeof(t), "Bool");
                    kind = ZG_N_VAL;
                } else if (spanIs(fa, fe, "value_ptr")) {
                    bputf(&p, "%s[%s]", nm->map, nm->key);
                    snprintf(t, sizeof(t), "%s", vt);
                    kind = -1;
                } else if (spanIs(fa, fe, "key_ptr")) {
                    bput(&p, nm->key);
                    snprintf(t, sizeof(t), "Text");
                    kind = -1;
                } else return NULL;
                cx->forms |= ZG_F_ENTRY;
                c = fe;
                continue;
            }
            if (kind == ZG_N_MAPENT && nm) {
                binit(&p, pb_, sizeof(pb_));
                char vt[64];
                ZName *m = findN(cx, nm->map, nm->map + strlen(nm->map));
                if (!m) return NULL;
                valueOf(m->ty, vt, sizeof(vt));
                if (spanIs(fa, fe, "key_ptr")) {
                    bput(&p, nm->key);
                    snprintf(t, sizeof(t), "Text");
                } else if (spanIs(fa, fe, "value_ptr")) {
                    bputf(&p, "%s[%s]", nm->map, nm->key);
                    snprintf(t, sizeof(t), "%s", vt);
                } else return NULL;
                kind = -1;
                c = fe;
                continue;
            }
            if (spanIs(fa, fe, "len") && (isList(t) || !strcmp(t, "Text"))) {
                char cur[ZB];
                snprintf(cur, sizeof(cur), "%s", pb_);
                binit(&p, pb_, sizeof(pb_));
                bputf(&p, "length(%s)", cur);
                snprintf(t, sizeof(t), "Int");
                cx->forms |= ZG_F_LEN;
                kind = ZG_N_VAL;
                c = fe;
                continue;
            }
            if (spanIs(fa, fe, "items") && isList(t)) {
                c = fe;
                continue;
            }
            ZStruct *st = findSt(cx, t, t + strlen(t));
            if (!st) return NULL;
            int fi = -1;
            for (int i = 0; i < st->nf && fi < 0; i++)
                if (spanIs(fa, fe, st->fname[i])) fi = i;
            if (fi < 0) return NULL;
            bputn(&p, ".", 1);
            bputn(&p, fa, (size_t)(fe - fa));
            snprintf(t, sizeof(t), "%s", st->fty[fi]);
            kind = ZG_N_VAL;
            c = fe;
            continue;
        }
        if (c < b && *c == '[') {
            const char *ie = matchClose(c, b);
            if (!ie) return NULL;
            char ib[ZB], it2[64];
            ZBuf io;
            binit(&io, ib, sizeof(ib));
            const char *ia = c + 1, *iz = ie - 1;
            const char *dots = NULL;
            int depth = 0;
            for (const char *z = ia; z + 1 < iz; z++) {
                if (*z == '(' || *z == '[') depth++;
                else if (*z == ')' || *z == ']') depth--;
                else if (!depth && z[0] == '.' && z[1] == '.') {
                    dots = z;
                    break;
                }
            }
            if (dots) {
                char lb[ZB], lt[64], rb[ZB], rt[64];
                ZBuf lo, ro;
                binit(&lo, lb, sizeof(lb));
                binit(&ro, rb, sizeof(rb));
                const char *la = ia, *le2 = dots, *ra = dots + 2, *re = iz;
                trim(&la, &le2);
                trim(&ra, &re);
                if ((la < le2 && !xExpr(cx, la, le2, &lo, lt)) || (ra < re && !xExpr(cx, ra, re, &ro, rt))) return NULL;
                bputf(&p, "[%s..%s]", lb, rb);
            } else {
                if (!xExpr(cx, ia, iz, &io, it2)) return NULL;
                bputf(&p, "[%s]", ib);
                char el[64];
                elemOf(t, el, sizeof(el));
                snprintf(t, sizeof(t), "%s", el);
            }
            kind = ZG_N_VAL;
            c = ie;
            continue;
        }
        break;
    }
    /* `m.get(k) orelse 0` */
    const char *q = skipSp(c, b);
    if (startsWord(q, b, "orelse")) {
        if (!getMap[0]) return NULL;
        q = skipSp(q + 6, b);
        char db[ZB], dt[64];
        ZBuf dd;
        binit(&dd, db, sizeof(db));
        const char *de = xPostfix(cx, q, b, &dd, dt);
        if (!de) return NULL;
        binit(&p, pb_, sizeof(pb_));
        bputf(&p, "get(%s, %s, ", getMap, getKey);
        if (!asType(&p, db, dt, t)) return NULL;
        bput(&p, ")");
        c = de;
    }
    if (!p.ok) return NULL;
    bput(o, pb_);
    snprintf(ty, 64, "%s", t);
    return o->ok ? c : NULL;
}

static const char *xUnary(ZCx *cx, const char *c, const char *b, ZBuf *o, char *ty) {
    if (pscalStackLow()) return NULL;
    c = skipSp(c, b);
    if (c < b && *c == '!' && !(c + 1 < b && c[1] == '=')) {
        bput(o, "!");
        const char *e = xUnary(cx, c + 1, b, o, ty);
        snprintf(ty, 64, "Bool");
        return e;
    }
    if (c < b && *c == '-' && !(c + 1 < b && c[1] == '=')) {
        bput(o, "-");
        return xUnary(cx, c + 1, b, o, ty);
    }
    if (startsWord(c, b, "try")) return xUnary(cx, c + 3, b, o, ty);
    /* `&students.items[i]`: a record is shared, not copied, in Aether */
    if (c + 1 < b && *c == '&' && identStart(c[1])) return xPostfix(cx, c + 1, b, o, ty);
    return xPostfix(cx, c, b, o, ty);
}

/* the operator at c and its precedence, or 0 */
static int opAt(const char *c, const char *b, const char **text, int *len) {
    static const struct {
        const char *z, *aeth;
        int prec;
    } ops[] = { { "or", "||", 1 }, { "||", "||", 1 }, { "and", "&&", 2 }, { "&&", "&&", 2 }, { "==", "==", 3 },
                { "!=", "!=", 3 }, { "<=", "<=", 3 }, { ">=", ">=", 3 }, { "<", "<", 3 },     { ">", ">", 3 },
                { "+", "+", 4 },   { "-", "-", 4 },   { "*", "*", 5 },   { "/", "/", 5 },     { "%", "%", 5 } };
    for (size_t i = 0; i < sizeof(ops) / sizeof(ops[0]); i++) {
        size_t n = strlen(ops[i].z);
        if ((size_t)(b - c) < n || memcmp(c, ops[i].z, n)) continue;
        if (isalpha((unsigned char)ops[i].z[0]) && (c + n < b && wordCh(c[n]))) continue;
        /* `+=` and `<<` are not these */
        if (n == 1 && c + 1 < b && (c[1] == '=' || c[1] == c[0] || (c[0] == '*' && c[1] == '*'))) continue;
        if (n == 1 && (c[0] == '+' || c[0] == '*') && c + 1 < b && c[1] == '%') return -1;
        *text = ops[i].aeth;
        *len = (int)n;
        return ops[i].prec;
    }
    return 0;
}

static const char *xBinary(ZCx *cx, const char *c, const char *b, int minPrec, ZBuf *o, char *ty) {
    if (pscalStackLow()) return NULL;
    char lb[ZB], lt[64];
    ZBuf lo;
    binit(&lo, lb, sizeof(lb));
    c = xUnary(cx, c, b, &lo, lt);
    if (!c) return NULL;
    for (;;) {
        const char *q = skipSp(c, b);
        const char *text;
        int len;
        int prec = opAt(q, b, &text, &len);
        if (prec < 0) return NULL;
        if (prec == 0 || prec < minPrec) break;
        char rb[ZB], rt[64];
        ZBuf ro;
        binit(&ro, rb, sizeof(rb));
        c = xBinary(cx, q + len, b, prec + 1, &ro, rt);
        if (!c) return NULL;
        char nb[ZB];
        ZBuf no;
        binit(&no, nb, sizeof(nb));
        bool num = prec >= 4 || (prec == 3 && (!strcmp(lt, "Real") || !strcmp(rt, "Real")));
        if (num && (!strcmp(lt, "Real") || !strcmp(rt, "Real"))) {
            if (!asType(&no, lb, lt, "Real")) return NULL;
            bputf(&no, " %s ", text);
            if (!asType(&no, rb, rt, "Real")) return NULL;
            snprintf(lt, sizeof(lt), "%s", prec >= 4 ? "Real" : "Bool");
        } else {
            bputf(&no, "%s %s %s", lb, text, rb);
            if (prec <= 3) snprintf(lt, sizeof(lt), "Bool");
            else if (!lt[0]) snprintf(lt, sizeof(lt), "%s", rt);
        }
        if (!no.ok) return NULL;
        binit(&lo, lb, sizeof(lb));
        bput(&lo, nb);
    }
    bput(o, lb);
    snprintf(ty, 64, "%s", lt);
    return o->ok ? c : NULL;
}

static bool xExpr(ZCx *cx, const char *a, const char *b, ZBuf *o, char *ty) {
    if (++cx->depthFail > 16) {
        cx->depthFail--;
        return false;
    }
    trim(&a, &b);
    const char *e = a < b ? xBinary(cx, a, b, 1, o, ty) : NULL;
    cx->depthFail--;
    return e && skipSp(e, b) == b;
}

/* `.{ .n = 0, .x = v }` or `{ .n = 0, ... }` as `new S { n: 0, x: v }` */
static bool xStructLit(ZCx *cx, const char *stName, const char *a, const char *b, ZBuf *o) {
    ZStruct *st = findSt(cx, stName, stName + strlen(stName));
    if (!st) return false;
    trim(&a, &b);
    if (a < b && *a == '.') a++;
    if (b - a < 2 || *a != '{' || b[-1] != '}') return false;
    const char *pa[16], *pb[16];
    int n = splitTop(a + 1, b - 1, ',', pa, pb, 16);
    if (n < 0) return false;
    bputf(o, "new %s { ", st->name);
    for (int i = 0; i < n; i++) {
        const char *f = pa[i];
        if (*f != '.') return false;
        const char *fe = wordEnd(f + 1, pb[i]);
        const char *eq = skipSp(fe, pb[i]);
        if (eq >= pb[i] || *eq != '=') return false;
        int fi = -1;
        for (int k = 0; k < st->nf && fi < 0; k++)
            if (spanIs(f + 1, fe, st->fname[k])) fi = k;
        if (fi < 0) return false;
        char vb[ZB], vt[64];
        ZBuf vo;
        binit(&vo, vb, sizeof(vb));
        if (!xExpr(cx, eq + 1, pb[i], &vo, vt)) return false;
        bputf(o, "%s%s: ", i ? ", " : "", st->fname[fi]);
        if (!asType(o, vb, vt, st->fty[fi])) return false;
    }
    bput(o, " }");
    cx->forms |= ZG_F_STRUCT;
    return o->ok;
}

/* ---- statements ---- */

static int xStmt(ZCx *cx, const char *a, const char *b, ZBuf *o, char *why, size_t wn);

/* `{ a; b; }` or one statement, as `{ a; b; }` */
static bool xBody(ZCx *cx, const char *a, const char *b, ZBuf *o) {
    trim(&a, &b);
    if (b - a >= 2 && *a == '{' && matchClose(a, b) == b) {
        a++;
        b--;
    }
    const char *pa[16], *pb[16];
    int n = splitTop(a, b, ';', pa, pb, 16);
    if (n < 0) return false;
    bput(o, "{");
    for (int i = 0; i < n; i++) {
        char sb[ZB], wb[220];
        ZBuf so;
        binit(&so, sb, sizeof(sb));
        int r = xStmt(cx, pa[i], pb[i], &so, wb, sizeof(wb));
        if (r == ZG_Z_FAIL || r == ZG_Z_DEL) return false;
        bputf(o, " %s", sb);
    }
    bput(o, " }");
    return o->ok;
}

/* `if (c)` / `while (c)`'s condition, its parentheses gone */
static bool xCond(ZCx *cx, const char *a, const char *b, ZBuf *o) {
    trim(&a, &b);
    /* `it.next() != null`: a field is left */
    const char *w = wordEnd(a, b);
    ZName *it = w > a ? findN(cx, a, w) : NULL;
    if (it && it->kind == ZG_N_SPLIT && startsWith(w, b, ".next()")) {
        const char *q = skipSp(w + 7, b);
        bool ne = startsWith(q, b, "!=");
        if ((ne || startsWith(q, b, "==")) && spanIs(skipSp(q + 2, b), b, "null")) {
            bputf(o, "length(%s) %s %d", it->name, ne ? ">" : "<=", it->nexts);
            it->nexts++;
            cx->forms |= ZG_F_SPLIT;
            return o->ok;
        }
        return false;
    }
    char ty[64];
    return xExpr(cx, a, b, o, ty);
}

/* `try stdout.print("{s}: {d:.1}\n", .{ a, b })`: `fa..fb` the format, `aa..ab` the `.{ ... }` */
static bool xPrint(ZCx *cx, const char *fa, const char *fb, const char *aa, const char *ab, ZBuf *o) {
    trim(&fa, &fb);
    trim(&aa, &ab);
    if (fb - fa < 2 || *fa != '"' || fb[-1] != '"') return false;
    const char *args[16], *argsE[16];
    int na = 0;
    if (aa < ab) {
        if (*aa != '.' || ab - aa < 3 || aa[1] != '{' || ab[-1] != '}') return false;
        na = splitTop(aa + 2, ab - 1, ',', args, argsE, 16);
        if (na < 0) return false;
    }
    const char *s = fa + 1, *e = fb - 1;
    bool line = e - s >= 2 && e[-2] == '\\' && e[-1] == 'n';
    if (line) e -= 2;
    char pieces[ZB];
    ZBuf po;
    binit(&po, pieces, sizeof(pieces));
    char lit[ZB];
    size_t ll = 0;
    int ai = 0, np = 0;
    for (const char *c = s; c <= e; c++) {
        bool flush = c == e || (*c == '{' && !(c + 1 < e && c[1] == '{'));
        if (flush && ll) {
            lit[ll] = '\0';
            bputf(&po, "%s\"%s\"", np++ ? ", " : "", lit);
            ll = 0;
        }
        if (c == e) break;
        if (*c == '\\') {
            if (ll + 3 >= sizeof(lit)) return false;
            lit[ll++] = *c++;
            lit[ll++] = *c;
            continue;
        }
        if ((*c == '{' && c[1] == '{') || (*c == '}' && c[1] == '}')) {
            lit[ll++] = *c++;
            continue;
        }
        if (*c == '}') return false;
        if (*c == '{') {
            const char *z = memchr(c, '}', (size_t)(e - c));
            if (!z || ai >= na) return false;
            const char *sa = c + 1, *sz = z;
            int places = -1;
            const char *colon = memchr(sa, ':', (size_t)(sz - sa));
            const char *spec = sa, *specE = colon ? colon : sz;
            if (colon) {
                const char *p = colon + 1;
                if (p + 1 < sz && *p == '.' && isdigit((unsigned char)p[1]) && p + 2 == sz) places = p[1] - '0';
                else return false;
            }
            if (!(spec == specE || spanIs(spec, specE, "s") || spanIs(spec, specE, "d") || spanIs(spec, specE, "any") ||
                  spanIs(spec, specE, "c")))
                return false;
            char vb[ZB], vt[64];
            ZBuf vo;
            binit(&vo, vb, sizeof(vb));
            if (!xExpr(cx, args[ai], argsE[ai], &vo, vt)) return false;
            ai++;
            bput(&po, np++ ? ", " : "");
            if (places >= 0) {
                if (!strcmp(vt, "Int")) bputf(&po, "format_float(real(%s), %d)", vb, places);
                else if (!strcmp(vt, "Real")) bputf(&po, "format_float(%s, %d)", vb, places);
                else return false;
            } else {
                if (isList(vt) || isMap(vt)) return false;
                bput(&po, vb);
            }
            c = z;
            continue;
        }
        if (ll + 2 >= sizeof(lit)) return false;
        lit[ll++] = *c;
    }
    if (ai != na) return false;
    bputf(o, "fx { %s(%s); }", line ? "println" : "print", np ? pieces : (line ? "" : "\"\""));
    cx->forms |= ZG_F_OUT;
    return o->ok && po.ok;
}

/* `std.fmt.parseInt(u32, s, 10) catch { ... }` and `parseFloat(f64, s) catch ...`, for `name` */
static int xParse(ZCx *cx, const char *name, const char *ia, const char *ib, ZBuf *o, char *nameTy) {
    const char *c = ia;
    if (startsWith(c, ib, "std.")) c += 4;
    bool isInt;
    if (startsWith(c, ib, "fmt.parseInt(") || startsWith(c, ib, "fmt.parseUnsigned(")) isInt = true;
    else if (startsWith(c, ib, "fmt.parseFloat(")) isInt = false;
    else return -1;
    const char *open = strchr(c, '(');
    const char *pa[4], *pb[4], *after;
    int n = callArgs(open, ib, pa, pb, 4, &after);
    if (n < 2) return ZG_Z_FAIL;
    char ty[64];
    if (!zigType(cx, pa[0], pb[0], ty, sizeof(ty))) return ZG_Z_FAIL;
    if (isInt && (n != 3 || !spanIs(pa[2], pb[2], "10"))) return ZG_Z_FAIL;
    if (strcmp(ty, isInt ? "Int" : "Real")) return ZG_Z_FAIL;
    bool unsig = isInt && (pa[0][0] == 'u' || startsWith(c, ib, "fmt.parseUnsigned("));
    char sb[ZB], st[64];
    ZBuf so;
    binit(&so, sb, sizeof(sb));
    if (!xExpr(cx, pa[1], pb[1], &so, st) || (st[0] && strcmp(st, "Text"))) return ZG_Z_FAIL;
    const char *q = skipSp(after, ib);
    if (!startsWord(q, ib, "catch")) return ZG_Z_FAIL;
    q = skipSp(q + 5, ib);
    if (q < ib && *q == '|') {
        const char *z = memchr(q + 1, '|', (size_t)(ib - q - 1));
        if (!z) return ZG_Z_FAIL;
        /* `catch |err|` whose name the block does not use */
        const char *na = skipSp(q + 1, z), *ne = wordEnd(na, z);
        const char *body = skipSp(z + 1, ib);
        if (findTopWord(body, ib, "err") && spanIs(na, ne, "err")) return ZG_Z_FAIL;
        q = body;
    }
    char ok[64];
    snprintf(ok, sizeof(ok), "%sOk", name);
    if (findN(cx, ok, ok + strlen(ok))) return ZG_Z_FAIL;
    bputf(o, "let (%s, %s) = %s(%s); ", name, ok, isInt ? "try_parse_int" : "try_parse_real", sb);
    char test[160];
    snprintf(test, sizeof(test), unsig ? "!%s || %s < 0" : "!%s", ok, name);
    if (*q == '{' || startsWord(q, ib, "continue") || startsWord(q, ib, "break") || startsWord(q, ib, "return")) {
        if (startsWord(q, ib, "return")) return ZG_Z_FAIL;
        bputf(o, "if %s ", test);
        if (!xBody(cx, q, ib, o)) return ZG_Z_FAIL;
    } else {
        char db[ZB], dt[64];
        ZBuf dd;
        binit(&dd, db, sizeof(db));
        if (!xExpr(cx, q, ib, &dd, dt)) return ZG_Z_FAIL;
        bputf(o, "if %s { %s = ", test, name);
        if (!asType(o, db, dt, ty)) return ZG_Z_FAIL;
        bput(o, "; }");
    }
    snprintf(nameTy, 64, "%s", ty);
    cx->forms |= ZG_F_PARSE;
    return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
}

/* `const|var name[: T] = init` */
static int xDecl(ZCx *cx, const char *a, const char *b, ZBuf *o, char *why, size_t wn) {
    const char *c = a;
    if (startsWord(c, b, "pub")) c = skipSp(c + 3, b);
    bool isConst = startsWord(c, b, "const");
    c = skipSp(c + (isConst ? 5 : 3), b);
    const char *na = c, *ne = wordEnd(c, b);
    if (ne == na || reserved(na, ne)) return ZG_Z_FAIL;
    c = skipSp(ne, b);
    char ann[64] = "";
    const char *eq = NULL;
    if (c < b && *c == ':') {
        const char *ta = c + 1;
        eq = ta;
        int depth = 0;
        for (; eq < b; eq++) {
            if (*eq == '(' || *eq == '[') depth++;
            else if (*eq == ')' || *eq == ']') depth--;
            else if (*eq == '=' && !depth) break;
        }
        if (eq >= b || !zigType(cx, ta, eq, ann, sizeof(ann))) return ZG_Z_FAIL;
    } else if (c < b && *c == '=') eq = c;
    else return ZG_Z_FAIL;
    const char *ia = skipSp(eq + 1, b), *ib = b;
    trim(&ia, &ib);
    if (ia >= ib) return ZG_Z_FAIL;
    char name[48];
    snprintf(name, sizeof(name), "%.*s", (int)(ne - na), na);
    /* what Aether does without */
    if (startsWith(ia, ib, "@import(")) {
        snprintf(why, wn, "Aether's builtins need no `@import`");
        cx->forms |= ZG_F_IMPORT;
        return ZG_Z_DEL;
    }
    if (strstr(ia, "getStdOut") || strstr(ia, "getStdErr") || strstr(ia, "stdout()") || strstr(ia, "bufferedWriter")) {
        addN(cx, na, ne, "", ZG_N_OUT);
        snprintf(why, wn, "`fx { println(...); }` prints");
        cx->forms |= ZG_F_OUT;
        return ZG_Z_DEL;
    }
    {
        const char *w = wordEnd(ia, ib);
        ZName *src = findN(cx, ia, w);
        if (src && (src->kind == ZG_N_OUT || src->kind == ZG_N_ALLOC) && startsWith(w, ib, ".")) {
            addN(cx, na, ne, "", src->kind);
            snprintf(why, wn, "%s", src->kind == ZG_N_OUT ? "`fx { println(...); }` prints" : "Aether frees memory itself");
            cx->forms |= src->kind == ZG_N_OUT ? ZG_F_OUT : ZG_F_ALLOC;
            return ZG_Z_DEL;
        }
    }
    if (startsWith(ia, ib, "std.heap.") || spanIs(ia, ib, "std.heap.page_allocator")) {
        addN(cx, na, ne, "", ZG_N_ALLOC);
        snprintf(why, wn, "Aether frees memory itself");
        cx->forms |= ZG_F_ALLOC;
        return ZG_Z_DEL;
    }
    /* `try m.getOrPut(k)` */
    {
        const char *x = ia;
        if (startsWord(x, ib, "try")) x = skipSp(x + 3, ib);
        const char *w = wordEnd(x, ib);
        ZName *m = findN(cx, x, w);
        if (m && isMap(m->ty) && startsWith(w, ib, ".getOrPut(")) {
            const char *pa[2], *pb[2], *after;
            int n = callArgs(w + 9, ib, pa, pb, 2, &after);
            if (n != 1 || skipSp(after, ib) != ib) return ZG_Z_FAIL;
            char kb[ZB], kt[64];
            ZBuf ko;
            binit(&ko, kb, sizeof(kb));
            if (!xExpr(cx, pa[0], pb[0], &ko, kt) || strlen(kb) >= 150) return ZG_Z_FAIL;
            ZName *v = addN(cx, na, ne, "", ZG_N_ENTRY);
            if (!v) return ZG_Z_FAIL;
            snprintf(v->map, sizeof(v->map), "%s", m->name);
            snprintf(v->key, sizeof(v->key), "%s", kb);
            snprintf(why, wn, "`%s[%s]` is its entry: `%s.found_existing` is `has(%s, %s)`, and `%s.value_ptr.*` is "
                              "`%s[%s]`",
                     m->name, kb, name, m->name, kb, name, m->name, kb);
            snprintf(cx->L[cx->line].defName, sizeof(cx->L[cx->line].defName), "%s", name);
            cx->forms |= ZG_F_ENTRY;
            return ZG_Z_DEL;
        }
        /* `const top = m.get(k);`, an optional: `top == null` and `top.?` below */
        if (m && isMap(m->ty) && startsWith(w, ib, ".get(") && x == ia && matchClose(w + 4, ib) == ib) {
            const char *pa[2], *pb[2], *after;
            if (callArgs(w + 4, ib, pa, pb, 2, &after) != 1) return ZG_Z_FAIL;
            char kb[ZB], kt[64];
            ZBuf ko;
            binit(&ko, kb, sizeof(kb));
            if (!xExpr(cx, pa[0], pb[0], &ko, kt) || strlen(kb) >= 150) return ZG_Z_FAIL;
            ZName *v = addN(cx, na, ne, "", ZG_N_OPT);
            if (!v) return ZG_Z_FAIL;
            snprintf(v->map, sizeof(v->map), "%s", m->name);
            snprintf(v->key, sizeof(v->key), "%s", kb);
            snprintf(why, wn, "`%s == null` is `!has(%s, %s)`, and `%s.?` is `%s[%s]`", name, m->name, kb, name, m->name,
                     kb);
            snprintf(cx->L[cx->line].defName, sizeof(cx->L[cx->line].defName), "%s", name);
            cx->forms |= ZG_F_OPT;
            return ZG_Z_DEL;
        }
        if (m && isMap(m->ty) && (spanIs(w, ib, ".keyIterator()") || spanIs(w, ib, ".iterator()"))) {
            ZName *v = addN(cx, na, ne, "", w[1] == 'k' ? ZG_N_KEYIT : ZG_N_MAPIT);
            if (!v) return ZG_Z_FAIL;
            snprintf(v->map, sizeof(v->map), "%s", m->name);
            snprintf(why, wn, "`loop k in keys(%s) {` reads its keys", m->name);
            snprintf(cx->L[cx->line].defName, sizeof(cx->L[cx->line].defName), "%s", name);
            cx->forms |= ZG_F_FOR;
            return ZG_Z_DEL;
        }
    }
    /* maps and lists */
    {
        const char *x = ia;
        if (startsWith(x, ib, "std.")) x += 4;
        const char *in = NULL;
        for (const char *z = x; z + 6 < ib; z++)
            if (!memcmp(z, ").init(", 7)) {
                in = z + 1;
                break;
            }
        char ty[64];
        if (in && matchClose(in + 5, ib) == ib && zigType(cx, ia, in, ty, sizeof(ty)) && (isMap(ty) || isList(ty))) {
            if (!addN(cx, na, ne, ty, ZG_N_VAL)) return ZG_Z_FAIL;
            bputf(o, "let %s: %s = %s;", name, ty, isMap(ty) ? "{}" : "[]");
            cx->forms |= isMap(ty) ? ZG_F_MAP : ZG_F_LIST;
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
        if ((isMap(ann) || isList(ann)) && (spanIs(ia, ib, ".empty") || spanIs(ia, ib, ".{}") || spanIs(ia, ib, ".init"))) {
            if (!addN(cx, na, ne, ann, ZG_N_VAL)) return ZG_Z_FAIL;
            bputf(o, "let %s: %s = %s;", name, ann, isMap(ann) ? "{}" : "[]");
            cx->forms |= isMap(ann) ? ZG_F_MAP : ZG_F_LIST;
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
    }
    /* `[_]T{ a, b }` and `[_]T{0} ** 8` */
    if (*ia == '[') {
        const char *br = NULL;
        int depth = 0;
        for (const char *z = ia; z < ib; z++) {
            if (*z == '"') break;
            if (*z == '(' || *z == '[') depth++;
            else if (*z == ')' || *z == ']') depth--;
            else if (*z == '{' && !depth) {
                br = z;
                break;
            }
        }
        if (!br) return ZG_Z_FAIL;
        char ty[64];
        if (!zigType(cx, ia, br, ty, sizeof(ty)) || !isList(ty)) return ZG_Z_FAIL;
        const char *be = matchClose(br, ib);
        if (!be) return ZG_Z_FAIL;
        char el[64];
        elemOf(ty, el, sizeof(el));
        const char *pa[64], *pb[64];
        int n = splitTop(br + 1, be - 1, ',', pa, pb, 64);
        if (n < 0) return ZG_Z_FAIL;
        int times = 1;
        const char *rest = skipSp(be, ib);
        if (rest < ib) {
            if (!startsWith(rest, ib, "**")) return ZG_Z_FAIL;
            const char *ta = skipSp(rest + 2, ib), *te = ta;
            while (te < ib && isdigit((unsigned char)*te)) te++;
            if (te != ib || te == ta) return ZG_Z_FAIL;
            times = atoi(ta);
            if (times < 1 || times > 32 || times * n > 32) return ZG_Z_FAIL;
        }
        char items[ZB];
        ZBuf io;
        binit(&io, items, sizeof(items));
        for (int i = 0; i < n; i++) {
            char vb[ZB], vt[64];
            ZBuf vo;
            binit(&vo, vb, sizeof(vb));
            if (findSt(cx, el, el + strlen(el)) && *pa[i] == '.') {
                if (!xStructLit(cx, el, pa[i], pb[i], &vo)) return ZG_Z_FAIL;
                snprintf(vt, sizeof(vt), "%s", el);
            } else if (!xExpr(cx, pa[i], pb[i], &vo, vt))
                return ZG_Z_FAIL;
            bput(&io, i ? ", " : "");
            if (!asType(&io, vb, vt, el)) return ZG_Z_FAIL;
        }
        if (!io.ok) return ZG_Z_FAIL;
        if (!addN(cx, na, ne, ty, ZG_N_VAL)) return ZG_Z_FAIL;
        bputf(o, "let %s: %s = [", name, ty);
        for (int t = 0; t < times; t++) bputf(o, "%s%s", t ? ", " : "", items);
        bput(o, "];");
        cx->forms |= ZG_F_ARRAY;
        return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
    }
    /* `std.mem.splitScalar(u8, line, ',')` */
    {
        const char *x = ia;
        if (startsWith(x, ib, "std.")) x += 4;
        /* `tokenizeScalar` skips empty fields where `split` keeps them: the task's tests on an empty field want `split` */
        const char *fns[] = { "mem.splitScalar(",    "mem.splitSequence(",    "mem.splitAny(",   "mem.split(",
                              "mem.tokenizeScalar(", "mem.tokenizeSequence(", "mem.tokenizeAny(", "mem.tokenize(" };
        for (size_t i = 0; i < sizeof(fns) / sizeof(fns[0]); i++) {
            if (!startsWith(x, ib, fns[i])) continue;
            const char *pa[3], *pb[3], *after;
            int n = callArgs(x + strlen(fns[i]) - 1, ib, pa, pb, 3, &after);
            if (n != 3 || after != ib || !spanIs(pa[0], pb[0], "u8")) return ZG_Z_FAIL;
            char sb[ZB], st[64], pb_[ZB], pt[64];
            ZBuf so, po;
            binit(&so, sb, sizeof(sb));
            binit(&po, pb_, sizeof(pb_));
            /* a name of no known type may be the line */
            if (!xExpr(cx, pa[1], pb[1], &so, st) || (st[0] && strcmp(st, "Text"))) return ZG_Z_FAIL;
            if (!xExpr(cx, pa[2], pb[2], &po, pt) || strcmp(pt, "Text")) return ZG_Z_FAIL;
            /* `splitAny` with one character only */
            if ((i == 2 || i == 6 || i == 7) && strlen(pb_) != 3) return ZG_Z_FAIL;
            ZName *v = addN(cx, na, ne, "Text[]", ZG_N_SPLIT);
            if (!v || strlen(pb_) >= sizeof(v->sep)) return ZG_Z_FAIL;
            snprintf(v->sep, sizeof(v->sep), "%s", pb_);
            bputf(o, "let %s: Text[] = split(%s, %s);", name, sb, pb_);
            cx->forms |= ZG_F_SPLIT;
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
    }
    /* `it.next() orelse { ... }` */
    {
        const char *w = wordEnd(ia, ib);
        ZName *it = findN(cx, ia, w);
        if (it && it->kind == ZG_N_SPLIT && startsWith(w, ib, ".next()")) {
            const char *q = skipSp(w + 7, ib);
            int k = it->nexts;
            if (startsWith(q, ib, ".?") && skipSp(q + 2, ib) == ib) {
                bputf(o, "let %s: Text = %s[%d];", name, it->name, k);
            } else if (startsWord(q, ib, "orelse")) {
                q = skipSp(q + 6, ib);
                if (startsWord(q, ib, "return")) return ZG_Z_FAIL;
                bputf(o, "if length(%s) < %d ", it->name, k + 1);
                if (!xBody(cx, q, ib, o)) return ZG_Z_FAIL;
                bputf(o, " let %s: Text = %s[%d];", name, it->name, k);
            } else return ZG_Z_FAIL;
            it->nexts++;
            if (!addN(cx, na, ne, "Text", ZG_N_VAL)) return ZG_Z_FAIL;
            cx->forms |= ZG_F_SPLIT;
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
        if (it && it->kind == ZG_N_SPLIT && spanIs(w, ib, ".rest()")) {
            if (!addN(cx, na, ne, "Text", ZG_N_VAL)) return ZG_Z_FAIL;
            bputf(o, "let %s: Text = join(%s[%d..], %s);", name, it->name, it->nexts, it->sep);
            cx->forms |= ZG_F_SPLIT;
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
    }
    /* `std.fmt.parseInt(...) catch ...` */
    {
        char ty[64];
        int r = xParse(cx, name, ia, ib, o, ty);
        if (r >= 0) {
            if (r == ZG_Z_OK && !addN(cx, na, ne, ty, ZG_N_VAL)) return ZG_Z_FAIL;
            return r;
        }
    }
    if (spanIs(ia, ib, "undefined")) return ZG_Z_FAIL;
    char vb[ZB], vt[64];
    ZBuf vo;
    binit(&vo, vb, sizeof(vb));
    const char *want = ann;
    if (*ia == '.' && findSt(cx, ann, ann + strlen(ann))) {
        if (!xStructLit(cx, ann, ia, ib, &vo)) return ZG_Z_FAIL;
        snprintf(vt, sizeof(vt), "%s", ann);
    } else if (!xExpr(cx, ia, ib, &vo, vt))
        return ZG_Z_FAIL;
    if (!want[0]) want = vt;
    if (!want[0]) return ZG_Z_FAIL;
    bputf(o, "let %s: %s = ", name, want);
    if (!asType(o, vb, vt, want)) return ZG_Z_FAIL;
    bput(o, ";");
    if (!addN(cx, na, ne, want, ZG_N_VAL)) return ZG_Z_FAIL;
    cx->forms |= ZG_F_DECL;
    return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
}

/* the left of an assignment */
static bool xLhs(ZCx *cx, const char *a, const char *b, ZBuf *o, char *ty) {
    trim(&a, &b);
    if (b - a > 2 && b[-1] == '*' && b[-2] == '.') {
        /* `entry.value_ptr.*` */
        const char *w = wordEnd(a, b);
        ZName *e = findN(cx, a, w);
        if (!e || (!spanIs(w, b, ".value_ptr.*") || (e->kind != ZG_N_ENTRY && e->kind != ZG_N_MAPENT))) return false;
        ZName *m = findN(cx, e->map, e->map + strlen(e->map));
        if (!m) return false;
        bputf(o, "%s[%s]", e->map, e->key);
        valueOf(m->ty, ty, 64);
        cx->forms |= ZG_F_ENTRY;
        return o->ok;
    }
    return xExpr(cx, a, b, o, ty);
}

/* `while (kit.next()) |k| {` and `for (xs) |x| {`: `head` is the loop's start, without its `{` */
static int xLoop(ZCx *cx, const char *a, const char *b, ZBuf *o, bool isFor, const char **bodyA) {
    const char *open = skipSp(a + (isFor ? 3 : 5), b);
    if (open >= b || *open != '(') return ZG_Z_FAIL;
    const char *ce = matchClose(open, b);
    if (!ce) return ZG_Z_FAIL;
    const char *q = skipSp(ce, b);
    const char *cap[2] = { NULL, NULL }, *capE[2] = { NULL, NULL };
    int ncap = 0;
    if (q < b && *q == '|') {
        const char *z = memchr(q + 1, '|', (size_t)(b - q - 1));
        if (!z) return ZG_Z_FAIL;
        const char *pa[3], *pb[3];
        ncap = splitTop(q + 1, z, ',', pa, pb, 2);
        if (ncap < 1) return ZG_Z_FAIL;
        for (int i = 0; i < ncap; i++) {
            /* `|*s|`: Aether's loop shares each record */
            if (*pa[i] == '*') pa[i] = skipSp(pa[i] + 1, pb[i]);
            cap[i] = pa[i];
            capE[i] = pb[i];
            if (wordEnd(cap[i], capE[i]) != capE[i] || reserved(cap[i], capE[i])) return ZG_Z_FAIL;
        }
        q = skipSp(z + 1, b);
    }
    *bodyA = q;
    if (isFor) {
        const char *pa[3], *pb[3];
        int n = splitTop(open + 1, ce - 1, ',', pa, pb, 2);
        if (n < 1 || ncap != n) return ZG_Z_FAIL;
        /* `for (0..n) |i|` */
        const char *dots = NULL;
        for (const char *z = pa[0]; z + 1 < pb[0]; z++)
            if (z[0] == '.' && z[1] == '.') dots = z;
        if (n == 1 && dots) {
            const char *la = pa[0], *le = dots, *ra = dots + 2, *re = pb[0];
            trim(&la, &le);
            trim(&ra, &re);
            char lb[ZB], lt[64], rb[ZB], rt[64];
            ZBuf lo, ro;
            binit(&lo, lb, sizeof(lb));
            binit(&ro, rb, sizeof(rb));
            if (ra >= re || !xExpr(cx, la, le, &lo, lt) || !xExpr(cx, ra, re, &ro, rt)) return ZG_Z_FAIL;
            if (!addN(cx, cap[0], capE[0], "Int", ZG_N_VAL)) return ZG_Z_FAIL;
            bputf(o, "loop %.*s in %s..%s {", (int)(capE[0] - cap[0]), cap[0], lb, rb);
            cx->forms |= ZG_F_FOR;
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
        char xb[ZB], xt[64], el[64];
        ZBuf xo;
        binit(&xo, xb, sizeof(xb));
        if (!xExpr(cx, pa[0], pb[0], &xo, xt)) return ZG_Z_FAIL;
        elemOf(xt, el, sizeof(el));
        if (!el[0]) return ZG_Z_FAIL;
        if (n == 2) {
            /* `for (xs, 0..) |x, i|` */
            if (!spanIs(pa[1], pb[1], "0..")) return ZG_Z_FAIL;
            if (!addN(cx, cap[0], capE[0], el, ZG_N_VAL) || !addN(cx, cap[1], capE[1], "Int", ZG_N_VAL)) return ZG_Z_FAIL;
            bputf(o, "loop %.*s in 0..length(%s) { let %.*s: %s = %s[%.*s];", (int)(capE[1] - cap[1]), cap[1], xb,
                  (int)(capE[0] - cap[0]), cap[0], el, xb, (int)(capE[1] - cap[1]), cap[1]);
        } else {
            if (!addN(cx, cap[0], capE[0], el, ZG_N_VAL)) return ZG_Z_FAIL;
            bputf(o, "loop %.*s in %s {", (int)(capE[0] - cap[0]), cap[0], xb);
        }
        cx->forms |= ZG_F_FOR;
        return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
    }
    /* `while (it.next()) |k|` */
    if (ncap == 1) {
        const char *ia = open + 1, *ib = ce - 1;
        trim(&ia, &ib);
        const char *w = wordEnd(ia, ib);
        ZName *it = findN(cx, ia, w);
        if (!it || !spanIs(w, ib, ".next()")) return ZG_Z_FAIL;
        if (it->kind == ZG_N_KEYIT) {
            ZName *k = addN(cx, cap[0], capE[0], "Text", ZG_N_KEYREF);
            if (!k) return ZG_Z_FAIL;
            bputf(o, "loop %.*s in keys(%s) {", (int)(capE[0] - cap[0]), cap[0], it->map);
        } else if (it->kind == ZG_N_MAPIT) {
            static const char *const kn[] = { "key", "k", "name" };
            const char *key = NULL;
            for (int i = 0; i < 3 && !key; i++)
                if (!findN(cx, kn[i], kn[i] + strlen(kn[i]))) key = kn[i];
            if (!key) return ZG_Z_FAIL;
            char map[48];
            snprintf(map, sizeof(map), "%s", it->map);
            ZName *e = addN(cx, cap[0], capE[0], "", ZG_N_MAPENT);
            if (!e) return ZG_Z_FAIL;
            snprintf(e->map, sizeof(e->map), "%s", map);
            snprintf(e->key, sizeof(e->key), "%s", key);
            if (!addN(cx, key, key + strlen(key), "Text", ZG_N_VAL)) return ZG_Z_FAIL;
            bputf(o, "loop %s in keys(%s) {", key, map);
        } else if (it->kind == ZG_N_SPLIT) {
            if (!addN(cx, cap[0], capE[0], "Text", ZG_N_VAL)) return ZG_Z_FAIL;
            bputf(o, "loop %.*s in %s[%d..] {", (int)(capE[0] - cap[0]), cap[0], it->name, it->nexts);
        } else return ZG_Z_FAIL;
        cx->forms |= ZG_F_FOR;
        return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
    }
    if (ncap) return ZG_Z_FAIL;
    char cb[ZB];
    ZBuf co;
    binit(&co, cb, sizeof(cb));
    if (!xCond(cx, open + 1, ce - 1, &co)) return ZG_Z_FAIL;
    bputf(o, "loop %s {", cb);
    cx->forms |= ZG_F_WHILE;
    return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
}

/* one comparison of a comparing function, spaces gone: `a.f<b.f`, `a>b`, `std.mem.lessThan(u8,a.f,b.f)`,
 * `std.mem.order(u8,a,b)==.lt`; its field ("" for the element) and its way */
static bool cmpOne(const char *r, const char *p1, const char *p2, char *field, size_t fn, bool *desc) {
    char x[96] = "", y[96] = "";
    bool swap = false;
    const char *pre[] = { "std.mem.lessThan(u8,", "std.mem.order(u8," };
    int form = -1;
    for (int i = 0; i < 2 && form < 0; i++)
        if (!strncmp(r, pre[i], strlen(pre[i]))) form = i;
    if (form >= 0) {
        const char *c = r + strlen(pre[form]);
        const char *comma = strchr(c, ',');
        const char *close = comma ? strchr(comma, ')') : NULL;
        if (!comma || !close || comma - c >= 96 || close - comma - 1 >= 96) return false;
        snprintf(x, sizeof(x), "%.*s", (int)(comma - c), c);
        snprintf(y, sizeof(y), "%.*s", (int)(close - comma - 1), comma + 1);
        const char *rest = close + 1;
        if (form == 0 && *rest) return false;
        if (form == 1) {
            if (!strcmp(rest, "==.lt")) swap = false;
            else if (!strcmp(rest, "==.gt")) swap = true;
            else return false;
        }
    } else {
        const char *op = strpbrk(r, "<>");
        if (!op || op[1] == '=' || op == r || op - r >= 96 || strlen(op + 1) >= 96) return false;
        snprintf(x, sizeof(x), "%.*s", (int)(op - r), r);
        snprintf(y, sizeof(y), "%s", op + 1);
        swap = *op == '>';
    }
    /* `a.f` and `b.f`, either way round */
    size_t l1 = strlen(p1), l2 = strlen(p2);
    const char *fx = NULL, *fy = NULL;
    bool rev = false;
    if (!strncmp(x, p1, l1) && !strncmp(y, p2, l2)) {
        fx = x + l1;
        fy = y + l2;
    } else if (!strncmp(x, p2, l2) && !strncmp(y, p1, l1)) {
        fx = x + l2;
        fy = y + l1;
        rev = true;
    } else return false;
    if (strcmp(fx, fy)) return false;
    if (*fx && (*fx != '.' || !identStart(fx[1]) || *wordEnd(fx + 1, fx + strlen(fx)))) return false;
    snprintf(field, fn, "%s", *fx ? fx + 1 : "");
    *desc = swap != rev;
    return true;
}

/* a comparing function's body, spaces gone, from after its `{`: its keys, primary first, or -1 (it computes) */
static int cmpKeys(const char *body, const char *p1, const char *p2, ZKey *k, int max) {
    char buf[900];
    snprintf(buf, sizeof(buf), "%s", body);
    size_t n = strlen(buf);
    while (n && (buf[n - 1] == '}' || buf[n - 1] == ';')) buf[--n] = '\0';
    int nk = 0;
    char *save = NULL;
    for (char *st = strtok_r(buf, ";", &save); st; st = strtok_r(NULL, ";", &save)) {
        if (nk >= max) return -1;
        if (!strncmp(st, "if(", 3)) {
            /* `if(a.f!=b.f)returna.f>b.f` */
            char *ne = strstr(st, "!=");
            char *ret = strstr(st, ")return");
            if (!ne || !ret || ne > ret) return -1;
            if (!cmpOne(ret + 7, p1, p2, k[nk].field, sizeof(k[nk].field), &k[nk].desc)) return -1;
            char want[80], want2[80];
            snprintf(want, sizeof(want), "if(%s%s%s!=", p1, k[nk].field[0] ? "." : "", k[nk].field);
            snprintf(want2, sizeof(want2), "if(%s%s%s!=", p2, k[nk].field[0] ? "." : "", k[nk].field);
            if (strncmp(st, want, strlen(want)) && strncmp(st, want2, strlen(want2))) return -1;
            nk++;
        } else if (!strncmp(st, "return", 6)) {
            if (!cmpOne(st + 6, p1, p2, k[nk].field, sizeof(k[nk].field), &k[nk].desc)) return -1;
            nk++;
            return nk;
        } else return -1;
    }
    return -1;
}

/* `fn lessThan(_: void, a: T, b: T) bool { ... }` at a, to b (its text whole): its keys */
static int fnKeys(const char *a, const char *b, ZKey *k, int max) {
    const char *op = memchr(a, '(', (size_t)(b - a));
    const char *qa[3], *qb[3], *after;
    if (!op || callArgs(op, b, qa, qb, 3, &after) != 3) return -1;
    const char *br = memchr(after, '{', (size_t)(b - after));
    const char *be = br ? matchClose(br, b) : NULL;
    if (!be) return -1;
    char p1[32], p2[32];
    snprintf(p1, sizeof(p1), "%.*s", (int)(wordEnd(qa[1], qb[1]) - qa[1]), qa[1]);
    snprintf(p2, sizeof(p2), "%.*s", (int)(wordEnd(qa[2], qb[2]) - qa[2]), qa[2]);
    char body[900];
    size_t bl = 0;
    for (const char *z = br + 1; z < be - 1 && bl + 2 < sizeof(body); z++)
        if (*z != ' ' && *z != '\t' && *z != '\n') body[bl++] = *z;
    body[bl] = '\0';
    return cmpKeys(body, p1, p2, k, max);
}

/* `std.mem.sort([]const u8, names.items, {}, lessThan);` */
static int xSort(ZCx *cx, const char *a, const char *b, ZBuf *o) {
    const char *open = strchr(a, '(');
    if (!open || open > b) return ZG_Z_FAIL;
    const char *pa[4], *pb[4], *after;
    int n = callArgs(open, b, pa, pb, 4, &after);
    if (n != 4 || skipSp(after, b) != b) return ZG_Z_FAIL;
    char xb[ZB], xt[64];
    ZBuf xo;
    binit(&xo, xb, sizeof(xb));
    if (!xExpr(cx, pa[1], pb[1], &xo, xt) || !isList(xt)) return ZG_Z_FAIL;
    char el[64];
    elemOf(xt, el, sizeof(el));
    ZStruct *st = findSt(cx, el, el + strlen(el));
    ZKey keys[4];
    int nk = 0;
    const char *ca = pa[3], *cb = pb[3];
    if (startsWord(ca, cb, "struct")) {
        /* `struct { fn lessThan(_: void, a: T, b: T) bool { ... } }.lessThan` */
        const char *br = skipSp(ca + 6, cb);
        const char *be = br < cb && *br == '{' ? matchClose(br, cb) : NULL;
        const char *fa = be ? skipSp(br + 1, be - 1) : NULL;
        if (!fa || !startsWord(fa, be - 1, "fn")) return ZG_Z_FAIL;
        nk = fnKeys(fa, be - 1, keys, 4);
    } else {
        ZFn *f = findFn(cx, ca, cb);
        if (f && f->nkeys > 0) {
            nk = f->nkeys;
            memcpy(keys, f->keys, sizeof(keys));
        } else if (f)
            nk = -1;
    }
    if (nk < 0) {
        /* it sorts by what it computes (a mean): Aether sorts by a field */
        cx->forms |= st ? ZG_F_SORTKEY : ZG_F_SORT;
        return ZG_Z_FAIL;
    }
    if (nk > 0 && keys[0].field[0]) {
        /* records, by their fields: the last key first, each sort stable */
        if (!st) return ZG_Z_FAIL;
        char e[ZB];
        snprintf(e, sizeof(e), "%s", xb);
        for (int i = nk - 1; i >= 0; i--) {
            int fi = -1;
            for (int j = 0; j < st->nf && fi < 0; j++)
                if (!strcmp(st->fname[j], keys[i].field)) fi = j;
            if (fi < 0 || (strcmp(st->fty[fi], "Int") && strcmp(st->fty[fi], "Real") && strcmp(st->fty[fi], "Text")))
                return ZG_Z_FAIL;
            char t[ZB];
            snprintf(t, sizeof(t), "%s(%s, \"%s\")", keys[i].desc ? "sorted_by_desc" : "sorted_by", e, keys[i].field);
            snprintf(e, sizeof(e), "%s", t);
        }
        bputf(o, "%s = %s;", xb, e);
        cx->forms |= ZG_F_SORT;
        return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
    }
    if (strcmp(el, "Text") && strcmp(el, "Int") && strcmp(el, "Real")) return ZG_Z_FAIL;
    bool desc;
    if (nk > 0) desc = keys[0].desc;
    else if (startsWith(pa[3], pb[3], "std.sort.asc(") || startsWith(pa[3], pb[3], "comptime std.sort.asc(")) desc = false;
    else if (startsWith(pa[3], pb[3], "std.sort.desc(") || startsWith(pa[3], pb[3], "comptime std.sort.desc("))
        desc = true;
    else {
        ZFn *f = findFn(cx, pa[3], pb[3]);
        if (f && !f->cmp) return ZG_Z_FAIL;
        if (f) desc = f->desc;
        else {
            /* a function no longer in the program: its name says which way */
            if (wordEnd(pa[3], pb[3]) != pb[3]) return ZG_Z_FAIL;
            char nm[64];
            size_t k = 0;
            for (const char *z = pa[3]; z < pb[3] && k + 1 < sizeof(nm); z++) nm[k++] = (char)tolower((unsigned char)*z);
            nm[k] = '\0';
            desc = strstr(nm, "desc") || strstr(nm, "greater") || strstr(nm, "more");
        }
    }
    bputf(o, "%s = %s(%s);", xb, desc ? "sorted_desc" : "sorted", xb);
    cx->forms |= ZG_F_SORT;
    return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
}

static int xStmt(ZCx *cx, const char *a, const char *b, ZBuf *o, char *why, size_t wn) {
    if (pscalStackLow()) return ZG_Z_FAIL;
    trim(&a, &b);
    while (b > a && b[-1] == ';') {
        b--;
        trim(&a, &b);
    }
    if (a >= b) return ZG_Z_SAME;
    if (startsWith(a, b, "_ =") || startsWith(a, b, "_=")) {
        snprintf(why, wn, "Aether needs no `_ = x;`");
        return ZG_Z_DEL;
    }
    if (startsWord(a, b, "defer") || startsWord(a, b, "errdefer")) {
        if (!strstr(a, "deinit") && !strstr(a, ".free(")) return ZG_Z_FAIL;
        for (const char *z = a; z < b; z++)
            if (*z == '\n') return ZG_Z_FAIL;
        snprintf(why, wn, "Aether frees memory itself");
        cx->forms |= ZG_F_ALLOC;
        return ZG_Z_DEL;
    }
    if (startsWord(a, b, "const") || startsWord(a, b, "var") ||
        (startsWord(a, b, "pub") && startsWord(skipSp(a + 3, b), b, "const")))
        return xDecl(cx, a, b, o, why, wn);
    if (startsWord(a, b, "continue") || startsWord(a, b, "break")) {
        if (wordEnd(a, b) != b) return ZG_Z_FAIL;
        bputn(o, a, (size_t)(b - a));
        bput(o, ";");
        return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
    }
    if (startsWord(a, b, "return")) {
        ZFn *f = NULL;
        for (int i = 0; i < cx->nf; i++)
            if (cx->line >= cx->f[i].line && cx->line <= cx->f[i].end) f = &cx->f[i];
        if (!f || f->isMain) return ZG_Z_FAIL;
        const char *ea = skipSp(a + 6, b);
        if (ea == b) {
            bput(o, "ret;");
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
        char eb[ZB], et[64];
        ZBuf eo;
        binit(&eo, eb, sizeof(eb));
        if (!xExpr(cx, ea, b, &eo, et)) return ZG_Z_FAIL;
        bputf(o, "ret %s;", eb);
        cx->forms |= ZG_F_FN;
        return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
    }
    if (startsWord(a, b, "if")) {
        const char *open = skipSp(a + 2, b);
        if (open >= b || *open != '(') return ZG_Z_FAIL;
        const char *ce = matchClose(open, b);
        if (!ce) return ZG_Z_FAIL;
        char cb[ZB];
        ZBuf co;
        binit(&co, cb, sizeof(cb));
        if (!xCond(cx, open + 1, ce - 1, &co)) return ZG_Z_FAIL;
        const char *q = skipSp(ce, b);
        char bind[ZB] = "";
        if (q < b && *q == '|') {
            /* `if (m.get(k)) |v| {`: `if has(m, k) { let v: V = m[k];` */
            const char *z = memchr(q + 1, '|', (size_t)(b - q - 1));
            if (!z) return ZG_Z_FAIL;
            const char *va = skipSp(q + 1, z), *ve = z;
            trim(&va, &ve);
            if (va < ve && *va == '*') va = skipSp(va + 1, ve);
            if (va >= ve || wordEnd(va, ve) != ve || reserved(va, ve)) return ZG_Z_FAIL;
            const char *ga = skipSp(open + 1, ce - 1), *gb = ce - 1;
            trim(&ga, &gb);
            const char *mw = wordEnd(ga, gb);
            ZName *m = findN(cx, ga, mw);
            char kb[ZB], kt[64], vt[64];
            ZBuf ko;
            binit(&ko, kb, sizeof(kb));
            if (m && m->kind == ZG_N_OPT && mw == gb) {
                /* `if (top) |t| {` */
                bput(&ko, m->key);
                m = findN(cx, m->map, m->map + strlen(m->map));
                if (!m) return ZG_Z_FAIL;
            } else {
                if (!m || !isMap(m->ty) || !startsWith(mw, gb, ".get(") || gb[-1] != ')') return ZG_Z_FAIL;
                if (!xExpr(cx, mw + 5, gb - 1, &ko, kt)) return ZG_Z_FAIL;
            }
            valueOf(m->ty, vt, sizeof(vt));
            if (!addN(cx, va, ve, vt, ZG_N_VAL)) return ZG_Z_FAIL;
            binit(&co, cb, sizeof(cb));
            bputf(&co, "has(%s, %s)", m->name, kb);
            snprintf(bind, sizeof(bind), " let %.*s: %s = %s[%s];", (int)(ve - va), va, vt, m->name, kb);
            cx->forms |= ZG_F_MAP;
            q = skipSp(z + 1, b);
        }
        bputf(o, "if %s ", cb);
        cx->forms |= ZG_F_IF;
        if (bind[0]) {
            if (q < b && *q == '{' && !matchClose(q, b)) {
                if (skipSp(q + 1, b) != b) return ZG_Z_FAIL;
                bputf(o, "{%s", bind);
                return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
            }
            const char *els = findTopWord(q, b, "else");
            char bb[ZB];
            ZBuf bo;
            binit(&bo, bb, sizeof(bb));
            if (!xBody(cx, q, els ? els : b, &bo)) return ZG_Z_FAIL;
            bputf(o, "{%s%s", bind, bb + 1);
            if (els) {
                bput(o, " else ");
                if (!xBody(cx, skipSp(els + 4, b), b, o)) return ZG_Z_FAIL;
            }
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
        if (q < b && *q == '{' && !matchClose(q, b)) {
            /* an opener */
            if (skipSp(q + 1, b) != b) return ZG_Z_FAIL;
            bput(o, "{");
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
        /* `if (c) a else b` on the line */
        const char *els = findTopWord(q, b, "else");
        if (!xBody(cx, q, els ? els : b, o)) return ZG_Z_FAIL;
        if (els) {
            const char *ea = skipSp(els + 4, b);
            if (startsWord(ea, b, "if")) {
                bput(o, " else ");
                char wb[220];
                if (xStmt(cx, ea, b, o, wb, sizeof(wb)) != ZG_Z_OK) return ZG_Z_FAIL;
            } else {
                bput(o, " else ");
                if (!xBody(cx, ea, b, o)) return ZG_Z_FAIL;
            }
        }
        return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
    }
    if (startsWord(a, b, "for") || startsWord(a, b, "while")) {
        bool isFor = a[0] == 'f';
        /* `while (c) : (i += 1) {` */
        const char *open = skipSp(a + (isFor ? 3 : 5), b);
        const char *ce = open < b && *open == '(' ? matchClose(open, b) : NULL;
        if (!ce) return ZG_Z_FAIL;
        const char *q = skipSp(ce, b);
        char step[ZB] = "";
        if (!isFor && q < b && *q == ':') {
            const char *so = skipSp(q + 1, b);
            const char *se = so < b && *so == '(' ? matchClose(so, b) : NULL;
            if (!se) return ZG_Z_FAIL;
            ZBuf sto;
            binit(&sto, step, sizeof(step));
            char wb[220];
            if (xStmt(cx, so + 1, se - 1, &sto, wb, sizeof(wb)) != ZG_Z_OK) return ZG_Z_FAIL;
            char head[ZB];
            snprintf(head, sizeof(head), "%.*s", (int)(ce - a), a);
            const char *bodyA;
            if (xLoop(cx, head, head + strlen(head), o, false, &bodyA) != ZG_Z_OK) return ZG_Z_FAIL;
            q = skipSp(se, b);
            if (q < b && *q == '{' && !matchClose(q, b) && skipSp(q + 1, b) == b) {
                ZLine *L = &cx->L[cx->line];
                /* a `continue` would skip the step Aether puts before the `}` */
                for (int k = cx->line + 1; k < L->closeLine; k++) {
                    ZLine *K = &cx->L[k];
                    if (K->kind == ZG_L_CODE && findTopWord(K->a, K->b, "continue")) return ZG_Z_FAIL;
                    for (const char *z = K->a; z + 8 <= K->b; z++)
                        if (!memcmp(z, "continue", 8) && (z == K->a || !wordCh(z[-1])) && !wordCh(z[8])) return ZG_Z_FAIL;
                }
                if (strlen(step) >= sizeof(L->step)) return ZG_Z_FAIL;
                snprintf(L->step, sizeof(L->step), "%s", step);
                return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
            }
            /* `while (c) : (i += 1) stmt;` */
            char bb[ZB];
            ZBuf bo;
            binit(&bo, bb, sizeof(bb));
            if (!xBody(cx, q, b, &bo) || bo.u < 2) return ZG_Z_FAIL;
            bb[bo.u - 2] = '\0';
            bputf(o, "%s %s }", bb + 1, step);
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
        const char *bodyA;
        if (xLoop(cx, a, b, o, isFor, &bodyA) != ZG_Z_OK) return ZG_Z_FAIL;
        q = bodyA;
        if (q < b && *q == '{' && !matchClose(q, b)) return skipSp(q + 1, b) == b && o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        /* `while (kit.next()) |k| try names.append(k.*);` */
        if (!o->u || o->s[o->u - 1] != '{') return ZG_Z_FAIL;
        o->u--;
        o->s[o->u] = '\0';
        if (!xBody(cx, q, b, o)) return ZG_Z_FAIL;
        return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
    }
    if (startsWord(a, b, "try")) return xStmt(cx, skipSp(a + 3, b), b, o, why, wn);
    if (startsWith(a, b, "std.mem.sort(") || startsWith(a, b, "std.sort.")) return xSort(cx, a, b, o);
    /* `stdout.print(...)`, `std.debug.print(...)` */
    {
        const char *w = a;
        while (w < b && (wordCh(*w) || *w == '.')) w++;
        const char *dot = w;
        while (dot > a && dot[-1] != '.') dot--;
        bool out = false;
        if (dot > a) {
            ZName *v = findN(cx, a, dot - 1);
            out = (v && v->kind == ZG_N_OUT) || spanIs(a, dot - 1, "std.debug") ||
                  spanIs(a, dot - 1, "std.io.getStdOut().writer()");
            /* `stdout.print("...", .{ ... })` after `const stdout = ...;` has gone */
            if (!v && !out && wordEnd(a, b) == dot - 1 && w < b && *w == '(') {
                const char *z = skipSp(w + 1, b);
                out = z < b && *z == '"' && (spanIs(dot, w, "print") || spanIs(dot, w, "writeAll"));
            }
        }
        if (out && w < b && *w == '(' && (spanIs(dot, w, "print") || spanIs(dot, w, "writeAll"))) {
            const char *pa[3], *pb[3], *after;
            int n = callArgs(w, b, pa, pb, 3, &after);
            if (n < 1 || skipSp(after, b) != b) return ZG_Z_FAIL;
            if (spanIs(dot, w, "print")) {
                if (n != 2) return ZG_Z_FAIL;
                return xPrint(cx, pa[0], pb[0], pa[1], pb[1], o) ? ZG_Z_OK : ZG_Z_FAIL;
            }
            if (n != 1 || *pa[0] != '"') return ZG_Z_FAIL;
            return xPrint(cx, pa[0], pb[0], pb[0], pb[0], o) ? ZG_Z_OK : ZG_Z_FAIL;
        }
        if (out && w < b && *w == '(' && spanIs(dot, w, "flush")) {
            snprintf(why, wn, "`fx { println(...); }` prints");
            cx->forms |= ZG_F_OUT;
            return ZG_Z_DEL;
        }
    }
    /* `xs.append(v)`, `m.put(k, v)` */
    {
        const char *w = wordEnd(a, b);
        ZName *v = findN(cx, a, w);
        if (v && v->kind == ZG_N_VAL && w < b && *w == '.') {
            const char *fa = w + 1, *fe = wordEnd(fa, b);
            if (fe < b && *fe == '(') {
                const char *pa[3], *pb[3], *after;
                int n = callArgs(fe, b, pa, pb, 3, &after);
                if (n < 1 || skipSp(after, b) != b) return ZG_Z_FAIL;
                /* Zig 0.15's `xs.append(allocator, v)` */
                int vi = n - 1;
                if (n == 2 && isList(v->ty)) {
                    ZName *al = findN(cx, pa[0], wordEnd(pa[0], pb[0]));
                    if (!al || al->kind != ZG_N_ALLOC) return ZG_Z_FAIL;
                }
                char vb[ZB], vt[64], el[64];
                ZBuf vo;
                binit(&vo, vb, sizeof(vb));
                if (isList(v->ty) && spanIs(fa, fe, "append") && n <= 2) {
                    elemOf(v->ty, el, sizeof(el));
                    if (*pa[vi] == '.' && findSt(cx, el, el + strlen(el))) {
                        if (!xStructLit(cx, el, pa[vi], pb[vi], &vo)) return ZG_Z_FAIL;
                        snprintf(vt, sizeof(vt), "%s", el);
                    } else if (!xExpr(cx, pa[vi], pb[vi], &vo, vt))
                        return ZG_Z_FAIL;
                    bputf(o, "%s = %s + [", v->name, v->name);
                    if (!asType(o, vb, vt, el)) return ZG_Z_FAIL;
                    bput(o, "];");
                    cx->forms |= ZG_F_LIST;
                    return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
                }
                if (isMap(v->ty) && spanIs(fa, fe, "put") && n == 2) {
                    char kb[ZB], kt[64];
                    ZBuf ko;
                    binit(&ko, kb, sizeof(kb));
                    valueOf(v->ty, el, sizeof(el));
                    if (!xExpr(cx, pa[0], pb[0], &ko, kt)) return ZG_Z_FAIL;
                    if (*pa[1] == '.' && findSt(cx, el, el + strlen(el))) {
                        if (!xStructLit(cx, el, pa[1], pb[1], &vo)) return ZG_Z_FAIL;
                        snprintf(vt, sizeof(vt), "%s", el);
                    } else if (!xExpr(cx, pa[1], pb[1], &vo, vt))
                        return ZG_Z_FAIL;
                    bputf(o, "%s[%s] = ", v->name, kb);
                    if (!asType(o, vb, vt, el)) return ZG_Z_FAIL;
                    bput(o, ";");
                    cx->forms |= ZG_F_MAP;
                    return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
                }
                return ZG_Z_FAIL;
            }
        }
    }
    /* an assignment */
    {
        int depth = 0;
        const char *eq = NULL;
        for (const char *z = a; z < b; z++) {
            if (*z == '"' || *z == '\'') {
                const char *e = strEnd(z, b);
                if (!e) return ZG_Z_FAIL;
                z = e - 1;
                continue;
            }
            if (*z == '(' || *z == '[' || *z == '{') depth++;
            else if (*z == ')' || *z == ']' || *z == '}') depth--;
            else if (*z == '=' && !depth && z + 1 < b && z[1] != '=' && z > a && !strchr("=!<>", z[-1])) {
                eq = z;
                break;
            }
        }
        if (eq) {
            const char *la = a, *le = eq;
            char op[4] = "=";
            if (le > la && strchr("+-*/%", le[-1])) {
                snprintf(op, sizeof(op), "%c=", le[-1]);
                le--;
            }
            char lb[ZB], lt[64], rb[ZB], rt[64];
            ZBuf lo, ro;
            binit(&lo, lb, sizeof(lb));
            binit(&ro, rb, sizeof(rb));
            if (!xLhs(cx, la, le, &lo, lt)) return ZG_Z_FAIL;
            const char *ra = skipSp(eq + 1, b);
            if (*ra == '.' && ra + 1 < b && ra[1] == '{') {
                if (!xStructLit(cx, lt, ra, b, &ro)) return ZG_Z_FAIL;
                snprintf(rt, sizeof(rt), "%s", lt);
            } else if (!xExpr(cx, ra, b, &ro, rt))
                return ZG_Z_FAIL;
            bputf(o, "%s %s ", lb, op);
            if (!asType(o, rb, rt, lt)) return ZG_Z_FAIL;
            bput(o, ";");
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
    }
    /* a call of the program's own function */
    {
        const char *w = wordEnd(a, b);
        if (findFn(cx, a, w) && w < b && *w == '(') {
            char eb[ZB], et[64];
            ZBuf eo;
            binit(&eo, eb, sizeof(eb));
            if (!xExpr(cx, a, b, &eo, et)) return ZG_Z_FAIL;
            bputf(o, "%s;", eb);
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
    }
    return ZG_Z_FAIL;
}

/* ---- the plan ---- */

/* `const S = struct { a: u32, b: f64 };` (its text whole): its fields */
static bool readStruct(ZCx *cx, const char *a, const char *b) {
    const char *c = a;
    if (startsWord(c, b, "pub")) c = skipSp(c + 3, b);
    if (!startsWord(c, b, "const")) return false;
    c = skipSp(c + 5, b);
    const char *na = c, *ne = wordEnd(c, b);
    c = skipSp(ne, b);
    if (ne == na || c >= b || *c != '=') return false;
    c = skipSp(c + 1, b);
    if (!startsWord(c, b, "struct")) return false;
    c = skipSp(c + 6, b);
    if (c >= b || *c != '{') return false;
    const char *e = matchClose(c, b);
    if (!e || cx->nst >= 16 || ne - na >= 48 || reserved(na, ne)) return false;
    ZStruct *st = &cx->st[cx->nst];
    memset(st, 0, sizeof(*st));
    memcpy(st->name, na, (size_t)(ne - na));
    cx->nst++;
    const char *pa[16], *pb[16];
    int n = splitTop(c + 1, e - 1, ',', pa, pb, 16);
    if (n < 1) {
        cx->nst--;
        return false;
    }
    for (int i = 0; i < n; i++) {
        const char *fa = pa[i], *fe = wordEnd(fa, pb[i]);
        const char *col = skipSp(fe, pb[i]);
        if (fe == fa || fe - fa >= 32 || col >= pb[i] || *col != ':' || memchr(col, '=', (size_t)(pb[i] - col))) {
            cx->nst--;
            return false;
        }
        char ty[48];
        if (!zigType(cx, col + 1, pb[i], ty, sizeof(ty))) {
            cx->nst--;
            return false;
        }
        memcpy(st->fname[i], fa, (size_t)(fe - fa));
        snprintf(st->fty[i], sizeof(st->fty[i]), "%s", ty);
    }
    st->nf = n;
    return true;
}

/* the struct's `type` line */
static bool xStruct(ZCx *cx, const char *a, const char *b, ZBuf *o) {
    const char *c = a;
    if (startsWord(c, b, "pub")) c = skipSp(c + 3, b);
    c = skipSp(c + 5, b);
    ZStruct *st = findSt(cx, c, wordEnd(c, b));
    if (!st) return false;
    bputf(o, "type %s {", st->name);
    for (int i = 0; i < st->nf; i++) bputf(o, " %s: %s;", st->fname[i], st->fty[i]);
    bput(o, " }");
    cx->forms |= ZG_F_STRUCT;
    return o->ok;
}

/* `fn f(a: u32, b: []const u8) bool {` */
static bool xFnHead(ZCx *cx, const char *a, const char *b, ZBuf *o) {
    const char *c = a;
    if (startsWord(c, b, "pub")) c = skipSp(c + 3, b);
    c = skipSp(c + 2, b);
    const char *na = c, *ne = wordEnd(c, b);
    if (ne == na || reserved(na, ne) || ne >= b || *ne != '(') return false;
    const char *pa[8], *pb[8], *after;
    int n = callArgs(ne, b, pa, pb, 8, &after);
    if (n < 0) return false;
    bputf(o, "fn %.*s(", (int)(ne - na), na);
    for (int i = 0; i < n; i++) {
        const char *pn = pa[i], *pe = wordEnd(pn, pb[i]);
        const char *col = skipSp(pe, pb[i]);
        if (pe == pn || spanIs(pn, pe, "_") || col >= pb[i] || *col != ':') return false;
        char ty[64];
        if (!zigType(cx, col + 1, pb[i], ty, sizeof(ty))) return false;
        if (!addN(cx, pn, pe, ty, ZG_N_VAL)) return false;
        bputf(o, "%s%.*s: %s", i ? ", " : "", (int)(pe - pn), pn, ty);
    }
    const char *r = skipSp(after, b), *re = b;
    if (re > r && re[-1] == '{') re--;
    trim(&r, &re);
    if (r < re && *r == '!') r++;
    char rt[64];
    if (spanIs(r, re, "void")) snprintf(rt, sizeof(rt), "Void");
    else if (!zigType(cx, r, re, rt, sizeof(rt))) return false;
    /* `fn grade(m: f64) u8 { ... return 'A'; }`: a letter is Text */
    if (spanIs(r, re, "u8")) {
        int end = cx->L[cx->line].closeLine;
        for (int k = cx->line; k <= end; k++)
            if (cx->L[k].kind == ZG_L_CODE && strstr(cx->L[k].a, "return '") && strstr(cx->L[k].a, "return '") < cx->L[k].b)
                snprintf(rt, sizeof(rt), "Text");
    }
    ZFn *self = findFn(cx, na, ne);
    if (self) snprintf(self->ret, sizeof(self->ret), "%s", rt);
    bputf(o, ") -> %s {", rt);
    cx->forms |= ZG_F_FN;
    return o->ok;
}

/* `let x: T = e` or `let (a, ok) = f(...)` at c, to b: its names */
static void aethLet(ZCx *cx, const char *c, const char *b) {
    c = skipSp(c + 3, b);
    if (c < b && *c == '(') {
        const char *e = matchClose(c, b);
        if (!e) return;
        const char *pa[2], *pb[2];
        if (splitTop(c + 1, e - 1, ',', pa, pb, 2) == 2) {
            bool real = false;
            for (const char *z = e; z + 14 <= b; z++)
                if (!memcmp(z, "try_parse_real", 14)) real = true;
            addN(cx, pa[0], pb[0], real ? "Real" : "Int", ZG_N_VAL);
            addN(cx, pa[1], pb[1], "Bool", ZG_N_VAL);
        }
        return;
    }
    const char *ne = wordEnd(c, b);
    const char *col = skipSp(ne, b);
    if (ne == c) return;
    if (col < b && *col == ':') {
        const char *ta = skipSp(col + 1, b), *te = ta;
        int depth = 0;
        while (te < b && (depth || *te != '=')) {
            if (*te == '[') depth++;
            else if (*te == ']') depth--;
            te++;
        }
        const char *tz = te;
        trim(&ta, &tz);
        char ty[64];
        snprintf(ty, sizeof(ty), "%.*s", (int)(tz - ta), ta);
        ZName *v = addN(cx, c, ne, ty, ZG_N_VAL);
        /* `let it: Text[] = split(line, ",");` with the Zig `it.next()` lines still below it */
        const char *va = te < b ? skipSp(te + 1, b) : b;
        if (v && !strcmp(ty, "Text[]") && startsWith(va, b, "split(")) {
            const char *pa[2], *pb[2], *after;
            if (callArgs(va + 5, b, pa, pb, 2, &after) == 2 && pb[1] - pa[1] < (long)sizeof(v->sep)) {
                v->kind = ZG_N_SPLIT;
                snprintf(v->sep, sizeof(v->sep), "%.*s", (int)(pb[1] - pa[1]), pa[1]);
            }
        }
    } else if (col < b && *col == '=') {
        /* `let x = e;`: e's type */
        const char *ea = col + 1, *eb = b;
        while (eb > ea && (eb[-1] == ';' || eb[-1] == ' ')) eb--;
        char xbuf[ZB], ty[64] = "";
        ZBuf xo;
        binit(&xo, xbuf, sizeof(xbuf));
        if (!xExpr(cx, ea, eb, &xo, ty)) ty[0] = '\0';
        addN(cx, c, ne, ty, ZG_N_VAL);
    }
}

/* `loop x in xs {`, `loop i in 0..n {`, `loop k in keys(m) {` at a, to b */
static void aethLoop(ZCx *cx, const char *a, const char *b) {
    const char *na = skipSp(a + 4, b), *ne = wordEnd(na, b);
    const char *in = skipSp(ne, b);
    if (ne == na || !startsWord(in, b, "in")) return;
    const char *xa = skipSp(in + 2, b), *xb = xa;
    while (xb < b && *xb != '{') xb++;
    trim(&xa, &xb);
    bool range = false;
    for (const char *z = xa; z + 1 < xb; z++)
        if (z[0] == '.' && z[1] == '.') range = true;
    char ty[64] = "", el[64] = "";
    if (range) snprintf(el, sizeof(el), "Int");
    else if (startsWith(xa, xb, "keys(")) snprintf(el, sizeof(el), "Text");
    else {
        char xbuf[ZB];
        ZBuf xo;
        binit(&xo, xbuf, sizeof(xbuf));
        if (xExpr(cx, xa, xb, &xo, ty)) elemOf(ty, el, sizeof(el));
    }
    addN(cx, na, ne, el, ZG_N_VAL);
}

/* the names an Aether line declares: each `let` and `loop` on it */
static void aethNames(ZCx *cx, const char *a, const char *b) {
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            const char *e = strEnd(c, b);
            if (!e) return;
            c = e - 1;
            continue;
        }
        if (c > a && wordCh(c[-1])) continue;
        if (startsWord(c, b, "let") || startsWord(c, b, "loop")) {
            /* to the statement's `;` or `{` */
            const char *e = c;
            int depth = 0;
            while (e < b) {
                if (*e == '"') {
                    const char *z = strEnd(e, b);
                    if (!z) break;
                    e = z;
                    continue;
                }
                if (*e == '(' || *e == '[') depth++;
                else if (*e == ')' || *e == ']') depth--;
                else if (!depth && (*e == ';' || (*e == '{' && c[1] == 'o'))) break;
                e++;
            }
            if (c[1] == 'e') aethLet(cx, c, e);
            else aethLoop(cx, c, e);
            c = e - 1;
        }
    }
}

/* `type S { a: Int; b: Real; }` (its text whole): its fields */
static bool readAethType(ZCx *cx, const char *a, const char *b) {
    const char *c = skipSp(a + 4, b);
    const char *na = c, *ne = wordEnd(c, b);
    const char *br = skipSp(ne, b);
    if (ne == na || ne - na >= 48 || br >= b || *br != '{' || cx->nst >= 16 || findSt(cx, na, ne)) return false;
    const char *e = matchClose(br, b);
    if (!e) return false;
    const char *pa[16], *pb[16];
    int n = splitTop(br + 1, e - 1, ';', pa, pb, 16);
    if (n < 1) return false;
    ZStruct *st = &cx->st[cx->nst];
    memset(st, 0, sizeof(*st));
    memcpy(st->name, na, (size_t)(ne - na));
    for (int i = 0; i < n; i++) {
        const char *fa = pa[i], *fe = wordEnd(fa, pb[i]);
        const char *col = skipSp(fe, pb[i]);
        if (fe == fa || fe - fa >= 32 || col >= pb[i] || *col != ':') return false;
        const char *ta = skipSp(col + 1, pb[i]), *tz = pb[i];
        trim(&ta, &tz);
        memcpy(st->fname[i], fa, (size_t)(fe - fa));
        snprintf(st->fty[i], sizeof(st->fty[i]), "%.*s", (int)(tz - ta), ta);
    }
    st->nf = n;
    cx->nst++;
    return true;
}

/* a line already in Aether: its names */
static bool aethLine(ZCx *cx, const char *a, const char *b) {
    aethNames(cx, a, b);
    if (startsWord(a, b, "let") || startsWord(a, b, "loop") || startsWord(a, b, "fx") || startsWord(a, b, "ret") ||
        startsWord(a, b, "type"))
        return true;
    if (startsWord(a, b, "fn") && strstr(a, "->") && strstr(a, "->") < b) {
        const char *op = memchr(a, '(', (size_t)(b - a));
        const char *pa[8], *pb[8], *after;
        int n = op ? callArgs(op, b, pa, pb, 8, &after) : -1;
        for (int i = 0; i < n; i++) {
            const char *pe = wordEnd(pa[i], pb[i]);
            const char *col = skipSp(pe, pb[i]);
            if (pe == pa[i] || col >= pb[i] || *col != ':') continue;
            const char *ta = skipSp(col + 1, pb[i]), *tz = pb[i];
            trim(&ta, &tz);
            char ty[64];
            snprintf(ty, sizeof(ty), "%.*s", (int)(tz - ta), ta);
            addN(cx, pa[i], pe, ty, ZG_N_VAL);
        }
        return true;
    }
    return false;
}

/* `std.mem.sort(...)`'s fourth argument, when it is a function of the program: asc or desc */
static void markCmp(ZCx *cx) {
    for (int l = 1; l <= cx->n; l++) {
        ZLine *L = &cx->L[l];
        if (L->kind != ZG_L_CODE) continue;
        const char *s = strstr(L->a, "std.mem.sort(");
        if (!s || s >= L->b) continue;
        const char *pa[4], *pb[4], *after;
        if (callArgs(s + 12, L->b, pa, pb, 4, &after) != 4) continue;
        ZFn *f = findFn(cx, pa[3], pb[3]);
        if (!f || f->isMain) continue;
        /* its text whole */
        char text[ZB * 2];
        ZBuf to;
        binit(&to, text, sizeof(text));
        for (int k = f->line; k <= f->end; k++) {
            if (cx->L[k].kind != ZG_L_CODE) continue;
            bputn(&to, " ", 1);
            bputn(&to, cx->L[k].a, (size_t)(cx->L[k].b - cx->L[k].a));
        }
        if (!to.ok) continue;
        f->nkeys = fnKeys(text, text + to.u, f->keys, 4);
        if (f->nkeys > 0) {
            f->cmp = true;
            f->desc = f->keys[0].desc;
        }
    }
}

/* a line with a mark only Zig has; one without is left alone when the module cannot read it */
static bool zigMarked(const char *a, const char *b) {
    /* not `const` (Aether has `const LIMIT: Int = 3;`) nor `.len` (accepted) */
    static const char *const marks[] = { "@", "std.", "orelse", "catch", "try ", "var ", ".{", "!void", "[_]",
                                         ".*", ".?", "defer ", ".items", ".append(", ".put(", ".value_ptr",
                                         ".found_existing", "getOrPut", " and ", " or ", "while (", "for (",
                                         ") : (", ") |", "pub fn", "[]const", "u8", "u32", "u64", "usize", "i32",
                                         "i64", "f64", "f32", "_ = ", "null" };
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            const char *e = strEnd(c, b);
            if (!e) return true;
            c = e - 1;
            continue;
        }
        for (size_t i = 0; i < sizeof(marks) / sizeof(marks[0]); i++) {
            size_t n = strlen(marks[i]);
            if ((size_t)(b - c) < n || memcmp(c, marks[i], n)) continue;
            /* a word mark is a whole word */
            if (wordCh(marks[i][0]) && c > a && wordCh(c[-1])) continue;
            if (wordCh(marks[i][n - 1]) && c + n < b && wordCh(c[n])) continue;
            /* `) ||` is Aether's or */
            if (!strcmp(marks[i], ") |") && c + n < b && c[n] == '|') continue;
            return true;
        }
    }
    /* `fn f(a: T) R {` without Aether's `->` */
    const char *c = a;
    if (startsWord(c, b, "fn") && !strstr(c, "->")) return true;
    return false;
}

static bool sameAsAeth(const char *src, const char *srcE, const char *xl) {
    /* the line already says what Aether says, but for spaces and parentheses */
    const char *x = xl;
    const char *s = src;
    for (;;) {
        while (s < srcE && (*s == ' ' || *s == '(' || *s == ')' || *s == '\t')) s++;
        while (*x && (*x == ' ' || *x == '(' || *x == ')')) x++;
        if (s >= srcE || !*x) return s >= srcE && !*x;
        if (*s != *x) return false;
        s++;
        x++;
    }
}

static const char kMainWhy[] = "an Aether program runs its lines from the top, so `pub fn main() !void {` and its `}` go";

static int xLine(ZCx *cx, int l, ZBuf *o) {
    ZLine *L = &cx->L[l];
    cx->forms = 0;
    cx->line = l;
    if (L->kind != ZG_L_CODE) return ZG_Z_SAME;
    if (L->inSpan) return ZG_Z_DEL;
    if (L->aeth) {
        aethLine(cx, L->a, L->b);
        return ZG_Z_SAME;
    }
    const char *a = L->a, *b = L->b;
    /* a statement over several lines, whole */
    char joined[ZB * 2];
    if (L->spanEnd > l) {
        ZBuf jo;
        binit(&jo, joined, sizeof(joined));
        for (int k = l; k <= L->spanEnd; k++) {
            if (cx->L[k].kind != ZG_L_CODE) continue;
            if (jo.u) bput(&jo, " ");
            bputn(&jo, cx->L[k].a, (size_t)(cx->L[k].b - cx->L[k].a));
        }
        if (!jo.ok) return ZG_Z_FAIL;
        a = joined;
        b = joined + jo.u;
    }
    /* the closers */
    if (*a == '}') {
        int op = L->openLine;
        const char *r = skipSp(a + 1, b);
        if (op > 0 && cx->L[op].open == ZG_B_MAIN) {
            if (r != b) return ZG_Z_FAIL;
            /* told with its opener: "Delete lines 6 and 71: ..." */
            snprintf(L->why, sizeof(L->why), "%s", kMainWhy);
            return ZG_Z_DEL;
        }
        if (op > 0 && cx->L[op].open == ZG_B_STEP) {
            if (r != b || !cx->L[op].step[0]) return ZG_Z_FAIL;
            bputf(o, "%s }", cx->L[op].step);
            cx->forms |= ZG_F_WHILE;
            L->forms = cx->forms;
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
        if (r == b || spanIs(r, b, ";")) return ZG_Z_SAME;
        if (startsWord(r, b, "else")) {
            const char *ea = skipSp(r + 4, b);
            if (spanIs(ea, b, "{")) return ZG_Z_SAME;
            if (!startsWord(ea, b, "if")) return ZG_Z_FAIL;
            char sb[ZB], wb[220];
            ZBuf so;
            binit(&so, sb, sizeof(sb));
            if (xStmt(cx, ea, b, &so, wb, sizeof(wb)) != ZG_Z_OK) return ZG_Z_FAIL;
            bputf(o, "} else %s", sb);
            L->forms = cx->forms;
            if (sameAsAeth(a, b, o->s)) return ZG_Z_SAME;
            return o->ok ? ZG_Z_OK : ZG_Z_FAIL;
        }
        return ZG_Z_FAIL;
    }
    if (L->open == ZG_B_MAIN) {
        snprintf(L->why, sizeof(L->why), "%s", kMainWhy);
        cx->forms |= ZG_F_MAIN;
        L->forms = cx->forms;
        return ZG_Z_DEL;
    }
    if (L->open == ZG_B_FN) {
        ZFn *f = NULL;
        for (int i = 0; i < cx->nf; i++)
            if (cx->f[i].line == l) f = &cx->f[i];
        if (f && f->cmp) {
            snprintf(L->why, sizeof(L->why), "%s",
                     f->nkeys > 0 && f->keys[0].field[0] ? "`sorted_by(rs, \"field\")` needs no comparing function"
                                                          : "`sorted(xs)` and `sorted_desc(xs)` need no comparing function");
            snprintf(L->defName, sizeof(L->defName), "%s", f->name);
            cx->forms |= ZG_F_SORT;
            L->forms = cx->forms;
            return ZG_Z_DEL;
        }
        if (!xFnHead(cx, a, b, o)) return ZG_Z_FAIL;
        L->forms = cx->forms;
        return ZG_Z_OK;
    }
    {
        const char *c = a;
        if (startsWord(c, b, "pub")) c = skipSp(c + 3, b);
        const char *sw = strstr(c, "= struct");
        if (startsWord(c, b, "const") && sw && sw < b) {
            if (!xStruct(cx, a, b, o)) return ZG_Z_FAIL;
            L->forms = cx->forms;
            return ZG_Z_OK;
        }
    }
    /* statements: `a; b;` on one line */
    const char *pa[8], *pb[8];
    int n = splitTop(a, b, ';', pa, pb, 8);
    if (n < 1) return ZG_Z_FAIL;
    int res = ZG_Z_SAME;
    for (int i = 0; i < n; i++) {
        char sb[ZB], wb[220] = "";
        ZBuf so;
        binit(&so, sb, sizeof(sb));
        int r = xStmt(cx, pa[i], pb[i], &so, wb, sizeof(wb));
        if (r == ZG_Z_FAIL) return ZG_Z_FAIL;
        if (r == ZG_Z_DEL) {
            if (n > 1) return ZG_Z_FAIL;
            snprintf(L->why, sizeof(L->why), "%s", wb);
            L->forms = cx->forms;
            return ZG_Z_DEL;
        }
        if (r == ZG_Z_OK) {
            if (o->u) bput(o, " ");
            bput(o, sb);
            res = ZG_Z_OK;
        }
    }
    if (L->cm && res == ZG_Z_OK) bputf(o, " //%.*s", (int)(L->le - L->cm), L->cm);
    L->forms = cx->forms;
    if (!o->ok) return ZG_Z_FAIL;
    if (res == ZG_Z_OK && sameAsAeth(L->a, L->b, o->s)) return ZG_Z_SAME;
    return res;
}

/* the forms a line the module cannot read shows */
static unsigned markForms(const char *a, const char *b) {
    static const struct {
        const char *m;
        unsigned bit;
    } fm[] = { { ".value_ptr", ZG_F_ENTRY },  { "found_existing", ZG_F_ENTRY }, { "getOrPut", ZG_F_ENTRY },
               { "@as(", ZG_F_CAST },         { "@floatFromInt", ZG_F_CAST },   { "@intCast", ZG_F_CAST },
               { "@min(", ZG_F_CAST },        { "@max(", ZG_F_CAST },           { "std.mem.split", ZG_F_SPLIT },
               { ".next()", ZG_F_SPLIT },     { "parseInt", ZG_F_PARSE },       { "parseFloat", ZG_F_PARSE },
               { ".append(", ZG_F_LIST },     { "ArrayList", ZG_F_LIST },       { "StringHashMap", ZG_F_MAP },
               { ".get(", ZG_F_MAP },         { ".put(", ZG_F_MAP },            { ".contains(", ZG_F_MAP },
               { "std.mem.sort", ZG_F_SORT }, { ".print(", ZG_F_OUT },          { ") : (", ZG_F_WHILE },
               { "for (", ZG_F_FOR },         { ") |", ZG_F_FOR },              { "var ", ZG_F_DECL },
               { ".len", ZG_F_LEN },          { "if (", ZG_F_IF },              { ".{", ZG_F_STRUCT },
               { "defer ", ZG_F_ALLOC },      { "@import", ZG_F_IMPORT },       { ".?", ZG_F_OPT },
               { "== null", ZG_F_OPT },       { "!= null", ZG_F_OPT } };
    unsigned f = 0;
    for (const char *c = a; c < b; c++)
        for (size_t i = 0; i < sizeof(fm) / sizeof(fm[0]); i++) {
            size_t n = strlen(fm[i].m);
            if ((size_t)(b - c) >= n && !memcmp(c, fm[i].m, n) &&
                !(fm[i].bit == ZG_F_FOR && fm[i].m[0] == ')' && c + n < b && c[n] == '|'))
                f |= fm[i].bit;
        }
    return f;
}

static int xLineOrSame(ZCx *cx, int l, ZBuf *o) {
    unsigned before = cx->forms;
    int r = xLine(cx, l, o);
    ZLine *L = &cx->L[l];
    /* the forms its attempt reached (a sort by a mean), and those its marks show */
    if (r == ZG_Z_FAIL) L->forms |= (cx->forms & ~before) | markForms(L->a, L->b);
    if (r == ZG_Z_FAIL && L->kind == ZG_L_CODE && !zigMarked(L->a, L->b)) {
        /* an Aether line, or one the module cannot read: its names, when it declares them */
        aethLine(cx, L->a, L->b);
        L->forms = 0;
        return ZG_Z_SAME;
    }
    return r;
}

/* ---- is it Zig ---- */

bool aetherLooksLikeZig(const char *src) {
    if (!src) return false;
    /* a Nim program's `try:` and `var n = 0` are not Zig's (nim_hints.c) */
    if (aetherLooksLikeNim(src)) return false;
    /* nor Kotlin's `getOrPut(k) { ... }` and `var n = 0` (round 1396); Zig's `fn` keeps it from looking like Kotlin */
    if (aetherLooksLikeKotlin(src)) return false;
    int marks = 0;
    if (strstr(src, "@import(\"std\")")) marks += 2;
    if (strstr(src, "pub fn main()")) marks += 2;
    /* marks no other language has count twice */
    if (strstr(src, " orelse ")) marks += 2;
    if (strstr(src, "@floatFromInt(") || strstr(src, "@intCast(") || strstr(src, "@as(") || strstr(src, "@min(") ||
        strstr(src, "@max(") || strstr(src, "@intFromFloat("))
        marks += 2;
    if (strstr(src, "std.mem.") || strstr(src, "std.fmt.") || strstr(src, "std.heap.") || strstr(src, "std.debug.print"))
        marks += 2;
    if (strstr(src, "[_]")) marks++;
    if (strstr(src, "!void")) marks += 2;
    if (strstr(src, "getOrPut(") || strstr(src, ".value_ptr")) marks += 2;
    /* `for (xs) |x|` */
    for (const char *c = strstr(src, ") |"); c; c = strstr(c + 1, ") |")) {
        const char *w = c + 3;
        while (wordCh(*w) || *w == ',' || *w == ' ') w++;
        if (*w == '|') {
            marks++;
            break;
        }
    }
    return marks >= 2;
}

/* ---- the plan ---- */

static ZCx *planFor(const char *src) {
    ZCx *cx = &g_zcx;
    freePlan(cx);
    memset(cx, 0, sizeof(*cx));
    cx->src = src;
    hintLinesReset();
    int n = 0;
    while (hintLineAt(src, n + 1)) n++;
    if (n == 0 || n > 3000) return NULL;
    cx->n = n;
    cx->L = (ZLine *)calloc((size_t)n + 2, sizeof(ZLine));
    if (!cx->L) return NULL;
    /* each line's code and comment */
    for (int l = 1; l <= n; l++) {
        ZLine *L = &cx->L[l];
        L->ls = hintLineAt(src, l);
        L->le = lineEnd(L->ls);
        L->spanEnd = -1;
        const char *a = L->ls, *b = L->le;
        for (const char *c = a; c < b; c++) {
            if (*c == '"' || *c == '\'') {
                const char *e = strEnd(c, b);
                if (!e) break;
                c = e - 1;
                continue;
            }
            if (c[0] == '/' && c + 1 < b && c[1] == '/') {
                L->cm = c + 2;
                b = c;
                break;
            }
        }
        trim(&a, &b);
        L->a = a;
        L->b = b;
        L->kind = a < b ? ZG_L_CODE : L->cm ? ZG_L_CMT : ZG_L_BLANK;
        if (L->kind == ZG_L_CODE && l == 1 && a[0] == '#' && a[1] == '!') L->kind = ZG_L_CMT;
        if (L->kind == ZG_L_CODE) L->aeth = aethLine(cx, a, b);
    }
    cx->nv = 0;
    /* the braces: which line each `}` closes, and what each opener is */
    int stk[128], sp = 0;
    for (int l = 1; l <= n; l++) {
        ZLine *L = &cx->L[l];
        if (L->kind != ZG_L_CODE) continue;
        for (const char *c = L->a; c < L->b; c++) {
            if (*c == '"' || *c == '\'') {
                const char *e = strEnd(c, L->b);
                if (!e) break;
                c = e - 1;
                continue;
            }
            if (*c == '{') {
                if (sp < 128) stk[sp] = l;
                sp++;
            } else if (*c == '}') {
                if (sp <= 0) continue;
                sp--;
                int op = sp < 128 ? stk[sp] : 0;
                if (op && op != l) {
                    ZLine *O = &cx->L[op];
                    O->closeLine = l;
                    if (!L->openLine) L->openLine = op;
                }
            }
        }
    }
    for (int l = 1; l <= n; l++) {
        ZLine *L = &cx->L[l];
        if (L->kind != ZG_L_CODE || !L->closeLine || L->aeth) continue;
        const char *a = L->a, *b = L->b;
        const char *c = a;
        if (startsWord(c, b, "pub")) c = skipSp(c + 3, b);
        if (startsWord(c, b, "fn")) {
            const char *na = skipSp(c + 2, b), *ne = wordEnd(na, b);
            L->open = spanIs(na, ne, "main") ? ZG_B_MAIN : ZG_B_FN;
        } else if (startsWord(c, b, "const") && strstr(c, "struct") && strstr(c, "struct") < b && b[-1] == '{')
            L->open = ZG_B_STRUCT;
        else if ((startsWord(c, b, "const") || startsWord(c, b, "var")) && b[-1] == '{' && memchr(c, '[', (size_t)(b - c)))
            L->open = ZG_B_ARRAY;
        else if (startsWord(c, b, "while") && strstr(c, ") : (") && strstr(c, ") : (") < b)
            L->open = ZG_B_STEP;
        else L->open = ZG_B_BLOCK;
    }
    /* functions, and one-line ones */
    for (int l = 1; l <= n; l++) {
        ZLine *L = &cx->L[l];
        if (L->kind != ZG_L_CODE || L->aeth) continue;
        const char *c = L->a, *b = L->b;
        if (startsWord(c, b, "pub")) c = skipSp(c + 3, b);
        if (!startsWord(c, b, "fn") || cx->nf >= 16) continue;
        const char *na = skipSp(c + 2, b), *ne = wordEnd(na, b);
        if (ne == na || ne - na >= 48) continue;
        ZFn *f = &cx->f[cx->nf++];
        memset(f, 0, sizeof(*f));
        memcpy(f->name, na, (size_t)(ne - na));
        f->line = l;
        f->end = L->closeLine ? L->closeLine : l;
        f->isMain = !strcmp(f->name, "main");
        if (!L->closeLine) L->open = ZG_B_FN;
    }
    markCmp(cx);
    /* spans: a struct or a list over several lines, a comparing function */
    for (int l = 1; l <= n; l++) {
        ZLine *L = &cx->L[l];
        bool cmpFn = false;
        if (L->open == ZG_B_FN)
            for (int i = 0; i < cx->nf; i++)
                if (cx->f[i].line == l && cx->f[i].cmp) cmpFn = true;
        /* `std.mem.sort(T, xs.items, {}, struct { ... }.lessThan);` over several lines */
        bool sortCall = L->kind == ZG_L_CODE && (startsWith(L->a, L->b, "std.mem.sort(") || startsWith(L->a, L->b, "std.sort."));
        if (!((L->open == ZG_B_STRUCT || L->open == ZG_B_ARRAY || cmpFn || sortCall) && L->closeLine > l)) continue;
        L->spanEnd = L->closeLine;
        for (int k = l + 1; k <= L->closeLine; k++) {
            ZLine *K = &cx->L[k];
            K->inSpan = true;
            K->quiet = true;
            K->aeth = false;
            snprintf(K->why, sizeof(K->why), "line %d holds the whole %s", l,
                     sortCall ? "sort" : L->open == ZG_B_STRUCT ? "struct" : L->open == ZG_B_ARRAY ? "list" : "function");
        }
    }
    /* structs first: a line may use one declared below it */
    for (int l = 1; l <= n; l++) {
        ZLine *L = &cx->L[l];
        if (L->kind == ZG_L_CODE && startsWord(L->a, L->b, "type")) {
            /* the tester's own `type S { ... }`, on one line or several */
            char joined[ZB * 2];
            ZBuf jo;
            binit(&jo, joined, sizeof(joined));
            int last = L->closeLine > l ? L->closeLine : l;
            for (int k = l; k <= last; k++) {
                if (cx->L[k].kind != ZG_L_CODE) continue;
                if (jo.u) bput(&jo, " ");
                bputn(&jo, cx->L[k].a, (size_t)(cx->L[k].b - cx->L[k].a));
            }
            if (jo.ok) readAethType(cx, joined, joined + jo.u);
            continue;
        }
        if (L->kind != ZG_L_CODE || L->inSpan || L->aeth) continue;
        const char *c = L->a;
        if (startsWord(c, L->b, "pub")) c = skipSp(c + 3, L->b);
        if (!startsWord(c, L->b, "const") || !strstr(c, "struct") || strstr(c, "struct") > L->b) continue;
        char joined[ZB * 2];
        ZBuf jo;
        binit(&jo, joined, sizeof(joined));
        int last = L->spanEnd > l ? L->spanEnd : l;
        for (int k = l; k <= last; k++) {
            if (cx->L[k].kind != ZG_L_CODE) continue;
            if (jo.u) bput(&jo, " ");
            bputn(&jo, cx->L[k].a, (size_t)(cx->L[k].b - cx->L[k].a));
        }
        if (jo.ok) readStruct(cx, joined, joined + jo.u);
    }
    /* each function's return type, for calls above it */
    for (int i = 0; i < cx->nf; i++) {
        ZFn *f = &cx->f[i];
        if (f->isMain) continue;
        ZLine *L = &cx->L[f->line];
        const char *op = memchr(L->a, '(', (size_t)(L->b - L->a));
        const char *ce = op ? matchClose(op, L->b) : NULL;
        if (!ce) continue;
        const char *r = skipSp(ce, L->b), *re = L->b;
        if (re > r && re[-1] == '{') re--;
        trim(&r, &re);
        if (r < re && *r == '!') r++;
        if (!zigType(cx, r, re, f->ret, sizeof(f->ret))) f->ret[0] = '\0';
        if (spanIs(r, re, "u8"))
            for (int k = f->line; k <= f->end; k++)
                if (cx->L[k].kind == ZG_L_CODE && strstr(cx->L[k].a, "return '") && strstr(cx->L[k].a, "return '") < cx->L[k].b)
                    snprintf(f->ret, sizeof(f->ret), "Text");
    }
    /* the lines, in order */
    cx->nv = 0;
    for (int l = 1; l <= n; l++) {
        ZLine *L = &cx->L[l];
        if (L->inSpan) {
            L->res = ZG_Z_DEL;
            continue;
        }
        char tb[ZB * 3];
        ZBuf o;
        binit(&o, tb, sizeof(tb));
        L->res = xLineOrSame(cx, l, &o);
        if (L->res == ZG_Z_OK) {
            L->xl = strdup(tb);
            if (!L->xl) L->res = ZG_Z_FAIL;
        }
    }
    /* the lines that use a deleted line's name */
    for (int l = 1; l <= n; l++) {
        ZLine *L = &cx->L[l];
        if (!L->defName[0]) continue;
        size_t k = strlen(L->defName);
        for (int u = 1; u <= n; u++) {
            ZLine *U = &cx->L[u];
            if (U->kind != ZG_L_CODE || (u >= l && u <= (L->spanEnd > l ? L->spanEnd : l))) continue;
            for (const char *z = U->a; z + k <= U->b; z++)
                if (!memcmp(z, L->defName, k) && (z == U->a || !wordCh(z[-1])) && (z + k == U->b || !wordCh(z[k]))) {
                    if (!L->usedFrom) L->usedFrom = u;
                    L->usedTo = u;
                    break;
                }
        }
    }
    return cx;
}

/* ---- the hint ---- */

static const struct {
    unsigned bit;
    const char *text;
} kForms[] = {
    { ZG_F_SPLIT, "`var it = std.mem.splitScalar(u8, line, ',');` is `let it: Text[] = split(line, \",\");`, and each "
               "`it.next() orelse { ... }` tests `length(it)` and then reads `it[0]`, `it[1]`, ..." },
    { ZG_F_PARSE, "`const n = std.fmt.parseInt(u32, s, 10) catch { ... };` is `let (n, nOk) = try_parse_int(s); if !nOk "
               "|| n < 0 { ... }`, and `parseFloat` is `try_parse_real`" },
    { ZG_F_ENTRY, "`const e = try m.getOrPut(k);` goes: `e.found_existing` is `has(m, k)` and `e.value_ptr.*` is `m[k]`" },
    { ZG_F_MAP, "`std.StringHashMap(V).init(allocator)` is `{}`, a `Map[Text, V]`; `m.get(k).?` is `m[k]` and "
             "`m.contains(k)` is `has(m, k)`" },
    { ZG_F_LIST, "`std.ArrayList(T).init(allocator)` is `[]`, a `T[]`, and `try xs.append(x);` is `xs = xs + [x];`" },
    { ZG_F_SORT, "`std.mem.sort([]const u8, xs.items, {}, lessThan);` is `xs = sorted(xs);`, with no `lessThan`; records "
              "sort by a field, `rs = sorted_by_desc(sorted_by(rs, \"name\"), \"score\");`, each sort stable, so names stay "
              "in order within a score" },
    { ZG_F_SORTKEY, "a sort by a computed value, such as a mean, is a sort by a field: add `mean: Real` to the type, set "
                 "it on each record, then `rs = sorted_by_desc(sorted_by(rs, \"name\"), \"mean\");`" },
    { ZG_F_OPT, "`const t = m.get(k);` goes: `t == null` is `!has(m, k)` and `t.?` is `m[k]`, and `if (m.get(k)) |v| {` "
             "is `if has(m, k) { let v: V = m[k];`" },
    { ZG_F_OUT, "`try stdout.print(\"{s}: {d:.1}\\n\", .{ name, x });` is `fx { println(name, \": \", format_float(x, "
             "1)); }`" },
    { ZG_F_CAST, "`@as(f64, @floatFromInt(n))` is `real(n)`, and `@min(a, b)` is `min(a, b)`" },
    { ZG_F_STRUCT, "`const S = struct { n: u32, x: f64 };` is `type S { n: Int; x: Real; }`, and `.{ .n = 0, .x = v }` "
                "is `new S { n: 0, x: v }`" },
    { ZG_F_ARRAY, "`[_][]const u8{ \"a\", \"b\" }` is `[\"a\", \"b\"]`, a `Text[]`" },
    { ZG_F_WHILE, "`while (c) : (i += 1) {` is `loop c {` with `i += 1;` before its `}`" },
    { ZG_F_FOR, "`for (xs) |x| {` is `loop x in xs {`, and `while (it.next()) |k|` over a map's keys is `loop k in "
             "keys(m) {`" },
    { ZG_F_FN, "`fn f(a: u32) u32 {` is `fn f(a: Int) -> Int {`, and `return x;` is `ret x;`" },
    { ZG_F_IMPORT, "Aether's builtins need no `@import`" },
    { ZG_F_MAIN, "an Aether program runs its lines from the top: `pub fn main() !void {` and its `}` go" },
    { ZG_F_ALLOC, "Aether frees memory itself: the allocator's lines and `defer x.deinit();` go" },
    { ZG_F_DECL, "`var n: u32 = 0;` is `let n: Int = 0;`, with `f64` as `Real`, `[]const u8` as `Text` and `bool` as "
              "`Bool`" },
    { ZG_F_LEN, "`x.len` is `length(x)`" },
    { ZG_F_IF, "`if (c) {` is `if c {`, and `and` and `or` are `&&` and `||`" },
};

typedef struct {
    int line;
    bool del;
} ZTold;

static void putLines(ZBuf *h, ZCx *cx, int l) {
    if (cx->L[l].spanEnd > l) bputf(h, "%d to %d", l, cx->L[l].spanEnd);
    else bputf(h, "%d", l);
}

static const char *zigHint(int line) {
    const char *src = aetherGetLastSource();
    if (!src || line < 1 || !aetherLooksLikeZig(src)) return NULL;
    if (src == g_zigLastSrc && strlen(src) == g_zigLastLen && line == g_zigLastLine) {
        snprintf(g_zigHint, sizeof(g_zigHint), "this is Zig: the hint above tells line %d.", line);
        return g_zigHint;
    }
    ZCx *cx = planFor(src);
    if (!cx || line > cx->n) return NULL;
    if (getenv("AETHER_ZIG_DEBUG"))
        for (int l = 1; l <= cx->n; l++)
            fprintf(stderr, "zig %3d %c %s\n", l, "SODF"[cx->L[l].res & 3],
                    cx->L[l].res == ZG_Z_OK ? cx->L[l].xl : cx->L[l].res == ZG_Z_DEL ? cx->L[l].why : "");
    int target = line;
    int delLead = 0;
    if (cx->L[line].res == ZG_Z_DEL) {
        int l = line;
        while (l > 1 && !(cx->L[l].spanEnd >= line)) l--;
        if (cx->L[l].spanEnd >= line && cx->L[l].res == ZG_Z_OK) target = l;
        else {
            /* a line Aether does without (`@import`, `main`): deleted first, then the lines it can tell */
            if (!cx->L[line].quiet) delLead = line;
            target = 0;
            for (int k = 1; k <= cx->n && !target; k++)
                if (cx->L[k].res == ZG_Z_OK) target = k;
            if (!target && !delLead) return NULL;
        }
    } else if (cx->L[line].res != ZG_Z_OK) {
        /* the parser can stop a line late: the code line before it */
        target = 0;
        for (int l = line - 1; l >= 1 && l >= line - 2; l--) {
            if (cx->L[l].kind == ZG_L_BLANK) continue;
            if (cx->L[l].res == ZG_Z_OK) target = l;
            break;
        }
        /* otherwise the program's first line the module can tell */
        if (!target)
            for (int l = 1; l <= cx->n && !target; l++)
                if (cx->L[l].res == ZG_Z_OK) target = l;
        /* nothing the module can write out: the forms of a Zig error line still help */
        if (!target && cx->L[line].res != ZG_Z_FAIL) return NULL;
    }
    bool *told = (bool *)calloc((size_t)cx->n + 2, sizeof(bool));
    if (!told) return NULL;
    /* a deleted function or struct goes whole */
    int delEnd = delLead && cx->L[delLead].spanEnd > delLead ? cx->L[delLead].spanEnd : delLead;
    for (int k = delLead; delLead && k <= delEnd; k++) told[k] = true;
    ZTold items[24];
    int ni = 0, nk = 0;
    size_t total = 0;
    if (target) {
        items[0].line = target;
        items[0].del = false;
        ni = nk = 1;
        total = strlen(cx->L[target].xl);
        told[target] = true;
        for (int k = target + 1; k <= cx->L[target].spanEnd; k++) told[k] = true;
    }
    /* a deleted error line's name: the lines that use it first */
    if (delLead && cx->L[delLead].usedTo)
        for (int l = cx->L[delLead].usedFrom; l <= cx->L[delLead].usedTo && nk < 8; l++) {
            ZLine *L = &cx->L[l];
            if (told[l] || L->res != ZG_Z_OK || total + strlen(L->xl) > 1100) continue;
            items[ni].line = l;
            items[ni].del = false;
            ni++;
            nk++;
            total += strlen(L->xl);
            told[l] = true;
        }
    for (int l = 1; l <= cx->n && ni < 22; l++) {
        ZLine *L = &cx->L[l];
        if (told[l] || L->res == ZG_Z_SAME || L->res == ZG_Z_FAIL) continue;
        if (L->res == ZG_Z_DEL) {
            /* `const entry = try m.getOrPut(k);` goes with the lines that use `entry` (below) */
            if (!L->quiet && !L->usedTo) {
                items[ni].line = l;
                items[ni].del = true;
                ni++;
                told[l] = true;
                for (int k = l + 1; k <= L->spanEnd; k++) told[k] = true;
            }
            continue;
        }
        if (nk >= 8 || total + strlen(L->xl) > 1100) continue;
        items[ni].line = l;
        items[ni].del = false;
        ni++;
        nk++;
        total += strlen(L->xl);
        told[l] = true;
        for (int k = l + 1; k <= L->spanEnd; k++) told[k] = true;
    }
    for (int l = 1; l <= cx->n && ni < 22; l++) {
        ZLine *L = &cx->L[l];
        if (told[l] || L->res != ZG_Z_DEL || L->quiet || !L->usedTo) continue;
        bool all = true;
        for (int u = L->usedFrom; u <= L->usedTo && all; u++)
            if (cx->L[u].res == ZG_Z_OK && !told[u] && (u < l || u > (L->spanEnd > l ? L->spanEnd : l))) all = false;
        if (!all) continue;
        items[ni].line = l;
        items[ni].del = true;
        ni++;
        told[l] = true;
    }
    /* `while (c) : (i += 1) {` and its `}` (`i += 1; }`) are told together: the step lives in the `}` */
    for (int i = 0; i < ni && ni < 24; i++) {
        if (items[i].del) continue;
        ZLine *L = &cx->L[items[i].line];
        int pair = 0;
        if (L->open == ZG_B_STEP && L->closeLine > items[i].line) pair = L->closeLine;
        else if (L->openLine > 0 && cx->L[L->openLine].open == ZG_B_STEP) pair = L->openLine;
        if (!pair || told[pair] || cx->L[pair].res != ZG_Z_OK) continue;
        items[ni].line = pair;
        items[ni].del = false;
        ni++;
        told[pair] = true;
    }
    ZBuf h;
    binit(&h, g_zigHint, sizeof(g_zigHint));
    ZLine *F = &cx->L[target];
    if (delLead && delEnd > delLead)
        bputf(&h, "this is Zig: delete lines %d to %d: %s.", delLead, delEnd, cx->L[delLead].why);
    else if (delLead) bputf(&h, "this is Zig: delete line %d: %s.", delLead, cx->L[delLead].why);
    else if (!target) bput(&h, "this is Zig:");
    else if (target == line && F->spanEnd < 0) bputf(&h, "this is Zig: in Aether the line is `%s`.", F->xl);
    else {
        bput(&h, "this is Zig: in Aether line");
        if (F->spanEnd > target) bput(&h, "s");
        bput(&h, " ");
        putLines(&h, cx, target);
        bputf(&h, " %s `%s`.", F->spanEnd > target ? "are" : "is", F->xl);
    }
    int rest[24], nr = 0;
    /* after a deleted line, the first line told is one of the rest */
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
        bputf(&h, " %s Zig %s: in Aether %s `%s`.", cx->L[l].spanEnd > l ? "are" : "is", delLead ? "as well" : "too",
              cx->L[l].spanEnd > l ? "they are" : "it is", cx->L[l].xl);
    } else if (nr > 1) {
        bput(&h, " Lines ");
        for (int i = 0; i < nr; i++) {
            bput(&h, i == 0 ? "" : i == nr - 1 ? " and " : ", ");
            putLines(&h, cx, items[rest[i]].line);
        }
        bputf(&h, " are Zig %s: in Aether they are ", delLead ? "as well" : "too");
        for (int i = 0; i < nr; i++)
            bputf(&h, "%s`%s`", i == 0 ? "" : i == nr - 1 ? " and " : ", ", cx->L[items[rest[i]].line].xl);
        bput(&h, ".");
    }
    /* the lines to delete, those of one reason together */
    bool done[24] = { false };
    for (int i = 0; i < ni; i++) {
        if (!items[i].del || done[i]) continue;
        const char *why = cx->L[items[i].line].why;
        int grp[24], ng = 0;
        for (int k = i; k < ni; k++)
            if (items[k].del && !done[k] && !strcmp(cx->L[items[k].line].why, why)) {
                grp[ng++] = k;
                done[k] = true;
            }
        bput(&h, ng > 1 || cx->L[items[i].line].spanEnd > items[i].line ? " Delete lines " : " Delete line ");
        for (int k = 0; k < ng; k++) {
            bput(&h, k == 0 ? "" : k == ng - 1 ? " and " : ", ");
            putLines(&h, cx, items[grp[k]].line);
        }
        bputf(&h, ": %s.", why);
    }
    /* the rest */
    int more = 0, firstMore = 0, lastMore = 0;
    unsigned toldForms = 0;
    for (int l = 1; l <= cx->n; l++) {
        ZLine *L = &cx->L[l];
        if (told[l]) {
            toldForms |= L->forms;
            continue;
        }
        if (L->kind != ZG_L_CODE || L->inSpan || (L->res != ZG_Z_OK && L->res != ZG_Z_FAIL)) continue;
        more++;
        if (!firstMore) firstMore = l;
        lastMore = l;
    }
    if (more) {
        bool only = !target && !delLead && !ni;
        if (more == 1 && cx->L[firstMore].spanEnd > firstMore)
            bputf(&h, only ? " lines %d to %d are still Zig" : " Lines %d to %d are Zig as well", firstMore,
                  cx->L[firstMore].spanEnd);
        else if (more == 1) bputf(&h, only ? " line %d is still Zig" : " Line %d is Zig as well", firstMore);
        else bputf(&h, only ? " %d lines, %d to %d, are still Zig" : " %d more lines, %d to %d, are still Zig", more,
                   firstMore, lastMore);
        /* five forms: those the told lines do not show, by the line they are on, then the rest */
        int nf = 0;
        unsigned shown = 0;
        for (int pass = 0; pass < 2 && nf < 5; pass++)
            for (int l = 1; l <= cx->n && nf < 5; l++) {
                ZLine *L = &cx->L[l];
                if (told[l] || L->kind != ZG_L_CODE || L->inSpan || (L->res != ZG_Z_OK && L->res != ZG_Z_FAIL)) continue;
                for (size_t i = 0; i < sizeof(kForms) / sizeof(kForms[0]) && nf < 5; i++) {
                    unsigned bit = kForms[i].bit;
                    if (!(L->forms & bit) || (shown & bit) || (pass == 0 && (toldForms & bit))) continue;
                    /* the hint stays under 1,600 characters: one caller keeps it in 1,700 */
                    if (h.u + strlen(kForms[i].text) + 60 > 1600) continue;
                    bputf(&h, "%s%s", nf == 0 ? ": in Aether, " : "; ", kForms[i].text);
                    shown |= bit;
                    nf++;
                }
            }
        bput(&h, nf ? "; and each statement ends with `;`." : ".");
    }
    free(told);
    if (!h.ok) return NULL;
    /* a muted pass (the forward-declaration pre-pass) prints nothing: its hint is no repeat */
    if (!aetherStderrMuted()) {
        g_zigLastSrc = src;
        g_zigLastLen = strlen(src);
        g_zigLastLine = line;
    }
    return g_zigHint;
}

const char *aetherZigLineHint(int line) { return zigHint(line); }
