/*
 * ast_checks.c -- front-end checks over the parsed Aether AST.
 *
 * Undefined `Type.method` calls (aetherCheckMemberCalls, SCOPE-001), the
 * FLOW-001 fallthrough helpers, the PAR-001 shared-record guard, the
 * ARR-002 rank check and the TOON-001/MS-001 handle-index check. Split out
 * of ast_parser.c; see ast_internal.h.
 */

#include "aether/ast_internal.h"
#include "common/name_index.h"
#include "aether/hint_lines.h"
#include "aether/scala_hints.h"
#include "aether/vb_hints.h"
#include "aether/ps_hints.h"
#include "aether/sh_hints.h"
#include "aether/zig_hints.h"
#include "aether/nim_hints.h"
#include "aether/fsharp_hints.h"
#include "aether/swift_hints.h"
#include "aether/cs_hints.h"
#include "aether/julia_hints.h"
#include "aether/js_hints.h"
#include "aether/elixir_hints.h"
#include "aether/ocaml_hints.h"
#include "aether/pascal_hints.h"
#include "aether/perl_hints.h"
#include "aether/dart_hints.h"
#include "aether/r_hints.h"
#include "aether/haskell_hints.h"
#include "aether/c_hints.h"
#include "aether/py_hints.h"

/* ARR-002: a second index applied to a variable declared with only
 * one `[]`. `let dp: Int[] = []; dp[i][j]` is the DP-table shape
 * models write when they want a 2-D table -- they declare the rank
 * wrong rather than the syntax. It used to compile and die at
 * runtime with an uncoded "Expected a pointer to an array for
 * element access.", which names neither the variable nor the rank,
 * so the reader has nothing to act on. Aether does have real nested
 * arrays, so the fix is a declaration change, not a redesign.
 *
 * Only fires when the base is a plain variable whose declared type
 * name is known and has exactly one `[]`. A slice (`xs[a..b][i]`)
 * lowers to a temp variable before reaching here, and a field base
 * (`self.rows[i][j]`) is not AST_VARIABLE, so neither is judged. A
 * `Text[]` is exempt: its second index is character access.
 *
 * Called from parsePostfix with `node` the array access about to be indexed
 * again. Reports the error, sets p->hadError and returns true when the index
 * is rejected; the caller frees the operands. */
bool aetherCheckArrayRankIndex(AetherParser *p, AST *node, int openLine) {
    if (node && node->type == AST_ARRAY_ACCESS && node->left &&
        node->left->type == AST_VARIABLE && node->left->token &&
        node->left->token->value && p->bindings) {
        const char *baseName = node->left->token->value;
        const char *declared = bindingTableGet(p->bindings, baseName,
                                               strlen(baseName));
        /* `lines[i][j]` on a `Text[]` is a character of element i, not a
         * second dimension. `String` is `Text`'s accepted alias. */
        bool textElems = declared && (strncasecmp(declared, "Text[", 5) == 0 ||
                                      strncmp(declared, "String[", 7) == 0);
        if (declared && !textElems && aetherTypeNameRank(declared) == 1) {
            char detail[256];
            char hint[256];
            snprintf(detail, sizeof(detail),
                     "'%s' is declared '%s', a one-dimensional array, but is "
                     "indexed twice here.", baseName, declared);
            snprintf(hint, sizeof(hint),
                     "declare it as '%s[]' for a real 2-D array (rows are "
                     "themselves arrays: `row = row + [v];` then "
                     "`%s = %s + [row];`), or index it once with a computed "
                     "offset such as `%s[r * width + c]`.",
                     declared, baseName, baseName, baseName);
            reportAetherAstError(aetherSemanticGetSourcePath(), openLine,
                                 "array-rank", detail, hint);
            p->hadError = true;
            return true;
        }
    }
    return false;
}

/* TOON-001 / MS-001: `[]` on an opaque handle (`ToonDoc`, `ToonNode`,
 * `MStream`). A handle is an Int slot on the VM, so `items[i]` on a TOON array
 * node compiled and died at run time with an uncoded "Pointer does not point
 * to an array for element access."; the slice form was coded TYPE-001 but its
 * hint ("index one element with `[i]`") led straight into that crash. A TOON
 * array is read with `toon_at(node, i)` and `toon_len(node)`; a stream's bytes
 * with `mstream_text(ms)`, which is an indexable Text.
 *
 * `base` is the value about to be indexed; any expression whose type
 * aetherInferSliceBaseTypeName can name is judged (a handle local or
 * parameter, a `toon_key(...)` call, a handle field such as `h.node`). A
 * `ToonNode[]` is a real array and indexes normally. Reports, sets
 * p->hadError and returns true when the index is rejected; the caller frees
 * the operands. */
bool aetherCheckHandleIndex(AetherParser *p, AST *base, int openLine, bool slice) {
    if (!base) return false;
    char *tn = aetherInferSliceBaseTypeName(p, base);
    if (!tn) return false;
    bool isDoc = strcasecmp(tn, "ToonDoc") == 0;
    bool isNode = strcasecmp(tn, "ToonNode") == 0;
    bool isStream = strcasecmp(tn, "MStream") == 0;
    free(tn);
    if (!isDoc && !isNode && !isStream) return false;

    const char *typeName = isDoc ? "ToonDoc" : isNode ? "ToonNode" : "MStream";
    const char *article = isStream ? "an" : "a";
    const char *family = isStream ? "MStream" : "TOON";
    const char *verb = slice ? "slice" : "index";
    const char *form = slice ? "[a..b]" : "[]";
    const char *baseName = (base->type == AST_VARIABLE && base->token && base->token->value)
                               ? base->token->value : NULL;
    const char *shown = baseName ? baseName : (isDoc ? "doc" : isNode ? "node" : "ms");
    char detail[256];
    char hint[512];
    if (baseName) {
        snprintf(detail, sizeof(detail),
                 "cannot %s '%.64s' with `%s`: it is %s %s, an opaque %s handle, "
                 "not an array.", verb, baseName, form, article, typeName, family);
    } else {
        snprintf(detail, sizeof(detail),
                 "cannot %s %s %s with `%s`: it is an opaque %s handle, not an array.",
                 verb, article, typeName, form, family);
    }
    if (isNode) {
        snprintf(hint, sizeof(hint),
                 "read element i of a TOON array with `toon_at(%.64s, i)` and its length "
                 "with `toon_len(%.64s)`: `loop i in 0..toon_len(%.64s) { let el: ToonNode = "
                 "toon_at(%.64s, i); ... }`.",
                 shown, shown, shown, shown);
    } else if (isDoc) {
        snprintf(hint, sizeof(hint),
                 "take the root node first: `let root: ToonNode = toon_root(%.64s);`, then "
                 "`toon_at(root, i)` for an array element (`toon_len(root)` for the length) "
                 "or `toon_key(root, \"name\")` for a field.",
                 shown);
    } else {
        snprintf(hint, sizeof(hint),
                 "copy the contents out first: `let text: Text = mstream_text(%.64s);`, then "
                 "index or slice `text`.",
                 shown);
    }
    reportAetherAstError(aetherSemanticGetSourcePath(), openLine, "type", detail, hint);
    p->hadError = true;
    return true;
}

/* FMT-001 (W6-04, D48): a placeholder in the first argument of a print call
 * that has more arguments. Aether's print/println concatenate their arguments,
 * so `println("{} items", n)` printed `{} items5` with exit 0 -- a silent wrong
 * answer that the stdout diff alone did not get models to repair. Placeholders
 * are `{}`, `{0}`, `{:spec}`, `{name}` / `{name:spec}` with `name` a binding in
 * scope, `${`, and a printf conversion `%[-+0#]*\d*(\.\d+)?[dsfixeg]`. A call
 * with only the literal (`println("{}")`) and JSON-ish `{"` text never fire.
 * Writes the placeholder found into `out` and returns true. */
static bool aetherFindPlaceholder(AetherParser *p, const char *s, char *out, size_t outLen) {
    for (const char *c = s; c && *c; c++) {
        const char *end = NULL;
        if (c[0] == '$' && c[1] == '{') {
            const char *close = strchr(c + 2, '}');
            end = (close && close - c <= 24) ? close + 1 : c + 2;
        } else if (c[0] == '{') {
            const char *q = c + 1;
            if (*q == '}') {
                end = q + 1;
            } else if (*q >= '0' && *q <= '9') {
                while (*q >= '0' && *q <= '9') q++;
                if (*q == '}' || *q == ':') end = strchr(q, '}');
                if (end) end++;
            } else if (*q == ':') {
                const char *close = strchr(q, '}');
                if (close && close - q <= 12) end = close + 1;
            } else if ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || *q == '_') {
                const char *n0 = q;
                while ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') ||
                       (*q >= '0' && *q <= '9') || *q == '_')
                    q++;
                if ((*q == '}' || *q == ':') && p && p->bindings &&
                    bindingTableGet(p->bindings, n0, (size_t)(q - n0))) {
                    const char *close = strchr(q, '}');
                    if (close) end = close + 1;
                }
            }
        } else if (c[0] == '%') {
            const char *q = c + 1;
            while (*q == '-' || *q == '+' || *q == '0' || *q == '#') q++;
            while (*q >= '0' && *q <= '9') q++;
            if (*q == '.') {
                q++;
                if (!(*q >= '0' && *q <= '9')) continue;
                while (*q >= '0' && *q <= '9') q++;
            }
            if (*q && strchr("dsfixeg", *q)) end = q + 1;
        }
        if (end) {
            size_t n = (size_t)(end - c);
            if (n >= outLen) n = outLen - 1;
            memcpy(out, c, n);
            out[n] = '\0';
            return true;
        }
    }
    return false;
}

/* An Aether expression in the braces of a text, `{n + 1}`, `{find(xs, 12)}`,
 * `{(a + b) * 2}`: every name must be in scope, a call must be of a function
 * of the file, a method of the record or a builtin, and the whole must read as
 * one arithmetic expression. So JSON, CSS, `{a, b}`, `{x: 1}`, `{user-name}`
 * over two texts and a comparison (`{lo <= hi}`, a rule in words) stay quiet.
 * `foreign` is set where the value has no spelling to copy into a hint:
 * Python's `**`, and a call Aether refuses with a hint of its own (`pos`). */
typedef struct {
    AetherParser *p;
    const char *c, *end;
    int depth;
    bool name;     /* a name in scope or a call was read */
    bool foreign;
} AetherBraceScan;

static bool aetherBraceSum(AetherBraceScan *b);
static bool aetherBraceExpr(AetherParser *p, const char *s, const char *end, int *places, bool *foreign);

static void aetherBraceSpaces(AetherBraceScan *b) {
    while (b->c < b->end && *b->c == ' ') b->c++;
}

/* `(` arguments `)`, with `b->c` on the `(`. */
static bool aetherBraceArgs(AetherBraceScan *b) {
    b->c++;
    aetherBraceSpaces(b);
    if (b->c < b->end && *b->c == ')') { b->c++; return true; }
    for (;;) {
        if (!aetherBraceSum(b)) return false;
        aetherBraceSpaces(b);
        if (b->c >= b->end) return false;
        char d = *b->c++;
        if (d == ')') return true;
        if (d != ',') return false;
    }
}

static bool aetherBraceKnownCall(AetherBraceScan *b, const char *n, size_t nl) {
    char fn[80];
    if (nl == 0 || nl >= sizeof(fn)) return false;
    memcpy(fn, n, nl);
    fn[nl] = '\0';
    if (aetherAstIsTopLevelUserFunction(fn)) return true;
    for (const char *c = fn; *c; c++)
        if (isupper((unsigned char)*c)) return false;
    if (aetherBuiltinNameRemoved(fn) || strcmp(fn, "str") == 0) b->foreign = true;
    return aetherRuntimeBuiltinAlias(fn) != NULL || getVmBuiltinID(fn) >= 0;
}

/* One operand. `text` is set for a bare name whose type is Text. */
static bool aetherBraceOperand(AetherBraceScan *b, bool *text) {
    *text = false;
    aetherBraceSpaces(b);
    if (b->c < b->end && *b->c == '-') { b->c++; aetherBraceSpaces(b); }
    if (b->c >= b->end) return false;
    const char *type = NULL;
    if (isdigit((unsigned char)*b->c)) {
        while (b->c < b->end && isdigit((unsigned char)*b->c)) b->c++;
        if (b->end - b->c > 1 && *b->c == '.' && isdigit((unsigned char)b->c[1])) {
            b->c++;
            while (b->c < b->end && isdigit((unsigned char)*b->c)) b->c++;
        }
        return b->c >= b->end || !(isalnum((unsigned char)*b->c) || *b->c == '_');
    }
    if (*b->c == '"') {
        for (b->c++; b->c < b->end && *b->c != '"'; b->c++)
            if (*b->c == '\\' || *b->c == '\n') return false;
        if (b->c >= b->end) return false;
        b->c++;
        return true;
    }
    if (*b->c == '(') {
        b->c++;
        if (!aetherBraceSum(b)) return false;
        aetherBraceSpaces(b);
        if (b->c >= b->end || *b->c != ')') return false;
        b->c++;
    } else if (isalpha((unsigned char)*b->c) || *b->c == '_') {
        const char *n = b->c;
        while (b->c < b->end && (isalnum((unsigned char)*b->c) || *b->c == '_')) b->c++;
        size_t nl = (size_t)(b->c - n);
        if (b->c < b->end && *b->c == '(') {
            if (!aetherBraceKnownCall(b, n, nl) || !aetherBraceArgs(b)) return false;
        } else {
            type = bindingTableGet(b->p->bindings, n, nl);
            if (!type) return false;
            *text = strcmp(type, "Text") == 0;
        }
        b->name = true;
    } else {
        return false;
    }
    while (b->c < b->end && (*b->c == '.' || *b->c == '[')) {
        *text = false;
        if (*b->c == '[') {
            b->c++;
            if (!aetherBraceSum(b)) return false;
            if (b->end - b->c > 2 && b->c[0] == '.' && b->c[1] == '.') {
                b->c += 2;
                if (!aetherBraceSum(b)) return false;
            }
            aetherBraceSpaces(b);
            if (b->c >= b->end || *b->c != ']') return false;
            b->c++;
        } else {
            if (b->end - b->c > 1 && b->c[1] == '.') break; /* a slice's `..` */
            const char *m = ++b->c;
            while (b->c < b->end && (isalnum((unsigned char)*b->c) || *b->c == '_')) b->c++;
            if (b->c == m || isdigit((unsigned char)*m)) return false;
            if (b->c < b->end && *b->c == '(') {
                /* a method, of a record's own type and by its name */
                char key[128];
                int kl = type ? snprintf(key, sizeof(key), "%s.%.*s", type, (int)(b->c - m), m) : -1;
                if (kl <= 0 || (size_t)kl >= sizeof(key) || !b->p->funcReturns ||
                    !bindingTableGet(b->p->funcReturns, key, (size_t)kl))
                    return false;
                if (!aetherBraceArgs(b)) return false;
            }
        }
        type = NULL;
    }
    return true;
}

static bool aetherBraceSum(AetherBraceScan *b) {
    if (++b->depth > 24) return false;
    bool text = false;
    if (!aetherBraceOperand(b, &text)) return false;
    for (;;) {
        const char *before = b->c;
        aetherBraceSpaces(b);
        size_t left = (size_t)(b->end - b->c);
        bool plus = false;
        if (left > 4 && (strncmp(b->c, "div ", 4) == 0 || strncmp(b->c, "mod ", 4) == 0) && before != b->c) {
            b->c += 4;
        } else if (left > 1 && strchr("+-*/%", *b->c)) {
            plus = *b->c == '+';
            if ((*b->c == '*' || *b->c == '/') && b->c[1] == *b->c) {
                if (*b->c == '*') b->foreign = true;
                b->c++;
            }
            b->c++;
        } else {
            b->c = before;
            break;
        }
        bool right = false;
        if (!aetherBraceOperand(b, &right)) return false;
        /* `{user-name}`, `{dir/file}`: words, no sum of two texts */
        if (!plus && (text || right)) return false;
        text = false;
    }
    b->depth--;
    return true;
}

/* `n`, `p.name`, `xs[i]`: the forms aetherFindTemplateName reads itself. */
static bool aetherBraceNameOnly(const char *s, const char *end) {
    int d = 0;
    if (!(isalpha((unsigned char)*s) || *s == '_')) return false;
    for (; s < end; s++) {
        if (*s == '[') d++;
        else if (*s == ']') d--;
        else if (d == 0 && !(isalnum((unsigned char)*s) || *s == '_' || *s == '.')) return false;
    }
    return true;
}

/* The value goes into the call as it is written: an Aether expression whose
 * `/` means what it means in the text's language (Kotlin's `${a / b}` and
 * Ruby's `#{a / b}` drop the fraction). */
static bool aetherBraceAsWritten(AetherParser *p, const char *open, const char *nm) {
    int places = -1;
    bool foreign = false;
    if (!aetherBraceExpr(p, nm, nm + strlen(nm), &places, &foreign) || foreign) return false;
    return *open == '{' || !strchr(nm, '/');
}

/* True when `s` up to `end` is such an expression, then a `:.2f` or nothing;
 * `*places` is the count of a `:.2f`, else -1. */
static bool aetherBraceExpr(AetherParser *p, const char *s, const char *end, int *places, bool *foreign) {
    AetherBraceScan b = { p, s, end, 0, false, false };
    *places = -1;
    if (s >= end || *s == ' ' || !aetherBraceSum(&b) || !b.name) return false;
    *foreign = b.foreign;
    if (b.c == end) return true;
    if (end - b.c == 4 && b.c[0] == ':' && b.c[1] == '.' && isdigit((unsigned char)b.c[2]) && b.c[3] == 'f') {
        *places = b.c[2] - '0';
        return true;
    }
    return false;
}

/* Kotlin's `"n=$n"` and `"${n}"`, Swift's `"\(n)"`, Python's `"{n}"` with no
 * `f`: with `n` a binding in scope, the text printed as written, `n=$n`, and
 * nothing said so (a model tester's Java series, Kotlin and Swift habits
 * checked ahead of round 516). The placeholder error above needs a second
 * argument; this is a warning, so the program runs as before. Finds the first
 * such template; `start`/`end` bound it in `s`, its name goes to `name`. */
static bool aetherFindTemplateName(AetherParser *p, const char *s, const char **start, const char **end,
                                   char *name, size_t nameLen, bool bareBrace) {
    if (!p || !p->bindings) return false;
    for (const char *c = s; c && *c; c++) {
        const char *q = NULL, *close = NULL;
        char closer = 0;
        /* Ruby's `"#{w}: #{c}"` was told `println("#", w, ": #", c)` (a
         * walk-ahead of a model tester's habits, Ruby's). */
        if ((c[0] == '$' || c[0] == '#') && c[1] == '{') { q = c + 2; closer = '}'; }
        else if (c[0] == '\\' && c[1] == '(') { q = c + 2; closer = ')'; }
        else if (c[0] == '$') q = c + 1;
        else if (bareBrace && c[0] == '{' && (c == s || (c[-1] != '$' && c[-1] != '#'))) { q = c + 1; closer = '}'; }
        /* `{n + 1}`, `{find(xs, 12)}` and `{avg:.2f}` printed as written with
         * nothing said, and the hint for `{n}` beside one left it in the text. */
        const char *shut = q && closer == '}' ? strchr(q, '}') : NULL;
        int places = -1;
        bool foreign = false;
        if (shut && !aetherBraceNameOnly(q, shut) && aetherBraceExpr(p, q, shut, &places, &foreign)) {
            const char *stop = places < 0 ? shut : shut - 4;
            size_t w = 0;
            /* Python's `{str(n)}`: `println` takes the value as it is */
            if (foreign && places < 0 && strncmp(q, "str(", 4) == 0 && stop[-1] == ')') {
                int sp = -1;
                bool sf = false;
                if (aetherBraceExpr(p, q + 4, stop - 1, &sp, &sf) && sp < 0 && !sf) { q += 4; stop--; }
            }
            if (places >= 0) w = (size_t)snprintf(name, nameLen, "format_float(");
            bool quoted = false;
            for (const char *r = q; r < stop && w + 12 < nameLen; r++) {
                if (*r == '"') quoted = !quoted;
                if (!quoted && r[0] == '/' && r[1] == '/') { /* Python's integer division */
                    w += (size_t)snprintf(name + w, nameLen - w, "%sdiv%s", r > q && r[-1] == ' ' ? "" : " ",
                                          r[2] == ' ' ? "" : " ");
                    r++;
                } else {
                    name[w++] = *r;
                }
            }
            if (w + 12 >= nameLen) continue;
            if (places >= 0) snprintf(name + w, nameLen - w, ", %d)", places);
            else name[w] = '\0';
            *start = c;
            *end = shut + 1;
            return true;
        }
        if (!q || !(isalpha((unsigned char)*q) || *q == '_')) continue;
        const char *n0 = q;
        while (isalnum((unsigned char)*q) || *q == '_') q++;
        size_t nl = (size_t)(q - n0);
        bool swiftTpl = closer == ')';
        if (!bindingTableGet(p->bindings, n0, nl) && !swiftTpl) continue;
        if (closer) {
            /* Fields and indexes: `#{e.key}`, `#{counts[w]}` (the index form
             * was left in the text by the hint, `w + ": #{counts[w]}"`, in a
             * model tester's round 550). */
            const char *r = q;
            for (;;) {
                if (*r == '.' && (isalpha((unsigned char)r[1]) || r[1] == '_')) {
                    r++;
                    while (isalnum((unsigned char)*r) || *r == '_') r++;
                    continue;
                }
                if (*r == '[') {
                    int d = 0;
                    const char *t = r;
                    for (; *t && *t != '\n' && *t != '"'; t++) {
                        if (*t == '[') d++;
                        else if (*t == ']' && --d == 0) break;
                    }
                    if (*t != ']') break;
                    r = t + 1;
                    continue;
                }
                break;
            }
            /* Swift's `\(sorted.filter { $0.avg > 70 }.count)`: an expression,
             * not a name, printed as written with nothing said (a model
             * tester's Swift series, walked ahead of round 603). Up to its
             * `)`; a `\(` names Swift whatever its first word. */
            if (*r != closer && swiftTpl) {
                int d = 0;
                const char *t = q;
                for (; *t && *t != '\n' && t - n0 < 80; t++) {
                    if (*t == '(') d++;
                    else if (*t == ')') { if (d == 0) break; d--; }
                }
                if (*t != ')') continue;
                r = t;
            } else if (swiftTpl && !bindingTableGet(p->bindings, n0, nl)) {
                continue;
            }
            if (*r != closer) continue;
            close = r + 1;
            nl = (size_t)(r - n0);
        } else {
            close = q;
        }
        if (nl + 1 > nameLen && swiftTpl && nameLen > 8) nl = nameLen - 1; /* an expression: its kind is enough */
        if (nl + 1 > nameLen) continue;
        memcpy(name, n0, nl);
        name[nl] = '\0';
        *start = c;
        *end = close;
        return true;
    }
    return false;
}

/* A template's inside that is an expression, not a name, a field or an
 * index (Swift's `\(xs.filter { $0 > 1 }.count)`): it has no Aether spelling
 * to copy into a hint. */
static bool aetherTemplateIsExpr(const char *nm) {
    for (const char *c = nm; *c; c++)
        if (!isalnum((unsigned char)*c) && *c != '_' && *c != '.' && *c != '[' && *c != ']') return true;
    return false;
}

/* `\(grade(s))`: a call with plain arguments goes into the call as it is;
 * the hint had it worked out on a line above (a Swift walk ahead of round
 * 624). No closures, texts or operators. */
static bool aetherTemplateIsPlainCall(const char *nm) {
    const char *c = nm;
    if (!(isalpha((unsigned char)*c) || *c == '_')) return false;
    while (isalnum((unsigned char)*c) || *c == '_' || *c == '.') c++;
    if (*c != '(') return false;
    int d = 0;
    for (; *c; c++) {
        if (*c == '(') d++;
        else if (*c == ')') { if (--d == 0) break; }
        else if (!(isalnum((unsigned char)*c) || *c == '_' || *c == '.' || *c == ',' || *c == ' ' ||
                   *c == '[' || *c == ']'))
            return false;
    }
    return *c == ')' && c[1] == '\0';
}

/* Swift's `items.filter { $0.qty > 0 }.map { $0.name }` and `items.map {
 * $0.name }`, named by a `let`: the list built in a loop, typed by the
 * record's field (a Swift walk ahead of round 616; the hint was a bare "write
 * a `loop`"). `body` is the first closure's body with `$0` as `x`, `after` the
 * text after its `}`. */
static bool aetherSwiftMapFieldHint(AetherParser *p, const char *method, const char *recvType, const char *rv,
                                    const char *name, const char *body, const char *after, char *buf,
                                    size_t n) {
    const char *field = NULL, *cond = NULL;
    /* `items.map { $0.name }.joined(separator: ", ")`: the texts, then `join`
     * (a Swift walk ahead of round 624) */
    char sep[48] = "";
    if (strcmp(method, "map") == 0) {
        if (strncmp(body, "x.", 2) != 0) return false;
        if (*after == '.') {
            if (strcmp(after, ".joined()") == 0) {
                snprintf(sep, sizeof(sep), "\"\"");
            } else if (strncmp(after, ".joined(separator:", 18) == 0) {
                const char *s0 = after + 18;
                while (*s0 == ' ') s0++;
                const char *s1 = s0;
                if (*s1 == '"') {
                    for (s1++; *s1 && *s1 != '"' && *s1 != '\n'; s1++)
                        if (*s1 == '\\' && s1[1]) s1++;
                    if (*s1 == '"' && s1[1] == ')' && s1 - s0 < 40)
                        snprintf(sep, sizeof(sep), "%.*s", (int)(s1 + 1 - s0), s0);
                }
            }
            if (!sep[0]) return false;
        }
        field = body + 2;
    } else if (strcmp(method, "filter") == 0 && strncmp(after, ".map", 4) == 0) {
        const char *b = after + 4;
        while (*b == ' ') b++;
        if (*b != '{') return false;
        b++;
        while (*b == ' ') b++;
        if (strncmp(b, "$0.", 3) != 0) return false;
        field = b + 3;
        cond = body;
    } else {
        return false;
    }
    int fl = 0;
    while (isalnum((unsigned char)field[fl]) || field[fl] == '_') fl++;
    if (fl == 0 || fl >= 40) return false;
    const char *rest = field + fl;
    /* `$0.name.uppercased()`: `upper(x.name)` */
    const char *wrap = NULL;
    if (!cond && strcmp(rest, ".uppercased()") == 0) { wrap = "upper"; rest += 13; }
    else if (!cond && strcmp(rest, ".lowercased()") == 0) { wrap = "lower"; rest += 13; }
    while (*rest == ' ') rest++;
    if (cond ? (*rest != '}' || rest[1] == '.') : *rest != '\0') return false;
    size_t rl = strlen(recvType);
    if (rl < 3 || strcmp(recvType + rl - 2, "[]") != 0 || !p || !p->fieldTypes) return false;
    char key[128];
    snprintf(key, sizeof(key), "%.*s.%.*s", (int)(rl - 2), recvType, fl, field);
    const char *ft = bindingTableGet(p->fieldTypes, key, strlen(key));
    if (!ft || !*ft || strlen(ft) > 40 || (wrap && strcmp(ft, "Text") != 0)) return false;
    if (sep[0] && !wrap) {
        bool isText = strcmp(ft, "Text") == 0, isInt = strcmp(ft, "Int") == 0;
        if (!isText && !isInt) return false;
        snprintf(buf, n, "there are no closures: build the texts in a loop, `let parts: Text[] = []; loop x in %s { "
                 "parts = parts + [%s%.*s%s]; }`, then `let %s = join(parts, %s);`", rv,
                 isText ? "x." : "int_to_text(x.", fl, field, isText ? "" : ")", name, sep);
    } else if (wrap)
        snprintf(buf, n, "there are no closures: build the list in a loop, `let %s: Text[] = []; loop x in %s { %s = "
                 "%s + [%s(x.%.*s)]; }`", name, rv, name, name, wrap, fl, field);
    else if (cond)
        snprintf(buf, n, "there are no closures: build the list in a loop, `let %s: %s[] = []; loop x in %s { if %s "
                 "{ %s = %s + [x.%.*s]; } }`", name, ft, rv, cond, name, name, fl, field);
    else
        snprintf(buf, n, "there are no closures: build the list in a loop, `let %s: %s[] = []; loop x in %s { %s = "
                 "%s + [x.%.*s]; }`", name, ft, rv, name, name, fl, field);
    return true;
}

/* `\(short.count)`, `${xs.size}`, `${s.length}`: the value in Aether's words,
 * `length(short)`; the hint passed `short.count` on, which fails next (a
 * Swift walk ahead of round 613). Rewrites `nm` in place. */
static void aetherTemplateLengthWords(AetherParser *p, char *nm, size_t n) {
    char *dot = strrchr(nm, '.');
    if (!dot || dot == nm) return;
    /* only a list's or a text's: `\(c.count)` on a record is its field */
    char bn[64];
    snprintf(bn, sizeof(bn), "%.*s", (int)(dot - nm), nm);
    for (const char *c = bn; *c; c++)
        if (!isalnum((unsigned char)*c) && *c != '_') return;
    const char *bt = p ? bindingTableGet(p->bindings, bn, strlen(bn)) : NULL;
    if (!bt || !(aetherTypeNameIsArray(bt) || strcmp(bt, "Text") == 0)) return;
    const char *suf = dot + 1;
    size_t sl = strlen(suf);
    if (sl > 2 && strcmp(suf + sl - 2, "()") == 0) sl -= 2;
    if (!((sl == 5 && strncmp(suf, "count", 5) == 0) || (sl == 4 && strncmp(suf, "size", 4) == 0) ||
          (sl == 6 && strncmp(suf, "length", 6) == 0)))
        return;
    if (suf[sl] != '\0' && strcmp(suf + sl, "()") != 0) return;
    char base[64];
    snprintf(base, sizeof(base), "%.*s", (int)(dot - nm), nm);
    for (const char *c = base; *c; c++)
        if (!isalnum((unsigned char)*c) && *c != '_' && *c != '.' && *c != '[' && *c != ']' && *c != '"') return;
    if (strlen(base) + 9 > n) return;
    snprintf(nm, n, "length(%s)", base);
}

static void aetherWarnTextTemplate(AetherParser *p, AST *call, const char *surface, int line) {
    /* After an error the text may be cut short, `"${xs[0]}: ${m["` at a quote
     * inside `${...}`: its error names the fix. */
    if (p->hadError) return;
    AST *first = call->children[0];
    if (!first || first->type != AST_STRING || !first->token || !first->token->value) return;
    const char *s = first->token->value, *t0 = NULL, *t1 = NULL;
    char name[128];
    if (!aetherFindTemplateName(p, s, &t0, &t1, name, sizeof(name), true)) return;
    if (!aetherTemplateIsExpr(name)) aetherTemplateLengthWords(p, name, sizeof(name));
    const char *fn = surface && *surface ? surface : (call->type == AST_WRITELN ? "println" : "print");
    /* Swift's `print("\(w): \(c)")` ends its line, and Aether's `print` does
     * not: the fix as written printed `the: 6and: 3cat: 2` (a walk-ahead of a
     * model tester's Swift habits). A `\(` template marks the text as Swift. */
    size_t sl = strlen(s);
    bool swiftPrint = call->type == AST_WRITE && t0 && t0[0] == '\\' && t0[1] == '(' && strcmp(fn, "print") == 0 &&
                      (sl == 0 || s[sl - 1] != '\n');
    if (swiftPrint) fn = "println";
    const char *endNote = swiftPrint ? "; `print` ends no line, so a line is `println`" : "";
    /* Every template in the text, not only the first: `"$w: $c"` was told
     * `println(w, ": $c")`, which still printed `$c` (a walk-ahead of a model
     * tester's Kotlin series). The text's parts as they are written in source,
     * `\n` and `\"`. */
    char args[300], countCond[96] = "", countList[48] = "";
    size_t k = 0;
    int nvals = 0, exprs = 0;
    bool ok = true;
    /* the name of a value worked out on a line above: not one in scope */
    const char *fresh = bindingTableGet(p->bindings, "n", 1) ? "value" : "n";
    const char *cur = s;
    for (int guard = 0; ok && guard < 12; guard++) {
        const char *a0 = NULL, *a1 = NULL;
        char nm[128];
        bool more = aetherFindTemplateName(p, cur, &a0, &a1, nm, sizeof(nm), true);
        const char *litEnd = more ? a0 : cur + strlen(cur);
        if (litEnd > cur) {
            if (k + 4 >= sizeof(args)) { ok = false; break; }
            if (k) { args[k++] = ','; args[k++] = ' '; }
            args[k++] = '"';
            for (const char *c = cur; c < litEnd && ok; c++) {
                const char *esc = *c == '\n' ? "\\n" : *c == '\t' ? "\\t" : *c == '"' ? "\\\"" : *c == '\\' ? "\\\\" : NULL;
                if (k + 4 >= sizeof(args)) ok = false;
                else if (esc) { args[k++] = esc[0]; args[k++] = esc[1]; }
                else args[k++] = *c;
            }
            if (k + 2 >= sizeof(args)) ok = false;
            else args[k++] = '"';
        }
        if (!more || !ok) break;
        if (aetherTemplateIsExpr(nm) &&
            !(a0[0] == '\\' ? aetherTemplateIsPlainCall(nm) : aetherBraceAsWritten(p, a0, nm))) {
            if (exprs++) { ok = false; break; }
            /* Swift's `\(xs.filter { $0.avg > 70 }.count)`: the count's
             * loop, `$0` as `x` (a walk ahead of round 621) */
            if (a0[0] == '\\' && a0[1] == '(' && a1 > a0 + 3) {
                const char *e0 = a0 + 2, *e1 = a1 - 1;
                const char *r1 = e0;
                while (r1 < e1 && (isalnum((unsigned char)*r1) || *r1 == '_')) r1++;
                const char *f = r1;
                if (r1 > e0 && r1 - e0 < 40 && e1 - f > 18 && strncmp(f, ".filter", 7) == 0) {
                    const char *b0 = f + 7;
                    while (*b0 == ' ') b0++;
                    const char *b1 = *b0 == '{' ? memchr(b0, '}', (size_t)(e1 - b0)) : NULL;
                    if (b1 && e1 - b1 == 7 && strncmp(b1, "}.count", 7) == 0) {
                        b0++;
                        while (*b0 == ' ') b0++;
                        while (b1 > b0 && b1[-1] == ' ') b1--;
                        size_t cu = 0;
                        bool okc = b1 > b0 && b1 - b0 < 80;
                        for (const char *q = b0; okc && q < b1 && cu + 2 < sizeof(countCond);) {
                            if (q[0] == '$' && q[1] == '0') { countCond[cu++] = 'x'; q += 2; }
                            else if (*q == '$' || *q == '"') okc = false;
                            else countCond[cu++] = *q++;
                        }
                        countCond[okc ? cu : 0] = '\0';
                        if (okc) snprintf(countList, sizeof(countList), "%.*s", (int)(r1 - e0), e0);
                    }
                }
            }
            snprintf(nm, sizeof(nm), "%s", fresh);
        } else
            aetherTemplateLengthWords(p, nm, sizeof(nm));
        size_t nl = strlen(nm);
        if (k + nl + 4 >= sizeof(args)) { ok = false; break; }
        if (k) { args[k++] = ','; args[k++] = ' '; }
        memcpy(args + k, nm, nl);
        k += nl;
        nvals++;
        cur = a1;
    }
    args[k < sizeof(args) ? k : sizeof(args) - 1] = '\0';
    char detail[640];
    if (ok && exprs == 1 && countCond[0] && countList[0])
        snprintf(detail, sizeof(detail),
                 "`%.*s` in a text prints as it is: Aether puts no values inside a text.\nhint: there are no closures: "
                 "count on the lines above, `let n = 0; loop x in %s { if %s { n = n + 1; } }`, and pass it as its own "
                 "argument: `%s(%s)`%s.", (int)(t1 - t0) < 60 ? (int)(t1 - t0) : 60, t0, countList, countCond, fn, args,
                 endNote);
    else if (ok && exprs)
        snprintf(detail, sizeof(detail),
                 "`%.*s` in a text prints as it is: Aether puts no values inside a text.\nhint: work the value out "
                 "on a line above, `let %s = ...;`, and pass it as its own argument: `%s(%s)`%s.",
                 (int)(t1 - t0) < 60 ? (int)(t1 - t0) : 60, t0, fresh, fn, args, endNote);
    else if (exprs)
        snprintf(detail, sizeof(detail),
                 "`%.*s` in a text prints as it is: Aether puts no values inside a text.\nhint: work each value out "
                 "on a line above, `let %s = ...;`, and pass it as its own argument: `%s(\"...\", %s)`%s.",
                 (int)(t1 - t0) < 60 ? (int)(t1 - t0) : 60, t0, fresh, fn, fresh, endNote);
    else if (ok && nvals > 1)
        snprintf(detail, sizeof(detail),
                 "`%.*s` in a text prints as it is: Aether puts no values inside a text.\nhint: pass each value as "
                 "its own argument: `%s(%s)`%s.", (int)(t1 - t0) < 40 ? (int)(t1 - t0) : 40, t0, fn, args, endNote);
    else if (ok)
        snprintf(detail, sizeof(detail),
                 "`%.*s` in a text prints as it is: Aether puts no values inside a text.\nhint: pass `%s` as its own "
                 "argument: `%s(%s)`%s.", (int)(t1 - t0) < 40 ? (int)(t1 - t0) : 40, t0, name, fn, args, endNote);
    else
        snprintf(detail, sizeof(detail),
                 "`%.*s` in a text prints as it is: Aether puts no values inside a text.\nhint: pass `%s` as its own "
                 "argument: `%s(\"...\", %s)`%s.", (int)(t1 - t0) < 40 ? (int)(t1 - t0) : 40, t0, name, fn, name, endNote);
    /* the call as told, whole only when the text was the call's one argument
     * and no value waits for a line above: FX-001 wraps it */
    if (call->child_count == 1) {
        char whole[340];
        bool told = ok && !exprs && (size_t)snprintf(whole, sizeof(whole), "%s(%s)", fn, args) < sizeof(whole);
        aetherNoteFmtFix(line, s, told ? whole : NULL);
    }
    /* a Dart line, `print('$n: ${avg.toStringAsFixed(1)}');`: the line in
     * Aether's words, as its error tells it (dart_hints.c) */
    const char *dart = aetherDartLineHintForWarning(line);
    if (dart) {
        char dd[3900];
        snprintf(dd, sizeof(dd), "`%.*s` in a text prints as it is: Aether puts no values inside a text.\nhint: %s",
                 (int)(t1 - t0) < 40 ? (int)(t1 - t0) : 40, t0, dart);
        aetherSemanticReportCoded("FMT-001", "format", line, dd, 0);
        return;
    }
    aetherSemanticReportCoded("FMT-001", "format", line, detail, 0);
}

/* A text kept with a Ruby `#{n}`, a Kotlin `${n}` or `$n`, or a Swift `\(n)`
 * in it, away from a print: `let line: Text = "#{name}: #{total}";` kept the
 * text as written and nothing said so (a walk-ahead of a model tester's Ruby
 * habits). `{n}` alone is left out here: it is the mark a `replace` fills.
 * Reads a literal, or each literal of a `+` chain. */
/* The type of a template's value when the file says it: a name, or one index
 * of a list (`xs[i]`, its item type) or a map (`counts[w]`, its value type). */
static const char *aetherTemplateValueType(AetherParser *p, const char *expr) {
    static PSCAL_THREAD_LOCAL char item[64];
    if (strchr(expr, '.')) return NULL;
    const char *br = strchr(expr, '[');
    if (!br) return bindingTableGet(p->bindings, expr, strlen(expr));
    if (strchr(br + 1, '[') || expr[strlen(expr) - 1] != ']') return NULL;
    const char *t = bindingTableGet(p->bindings, expr, (size_t)(br - expr));
    if (!t) return NULL;
    size_t tl = strlen(t);
    if (tl > 2 && strcmp(t + tl - 2, "[]") == 0 && tl - 2 < sizeof(item)) {
        snprintf(item, sizeof(item), "%.*s", (int)(tl - 2), t);
        return item;
    }
    if (strncmp(t, "Map[", 4) == 0 && t[tl - 1] == ']') {
        const char *comma = strrchr(t, ',');
        if (!comma) return NULL;
        comma++;
        while (*comma == ' ') comma++;
        int vl = (int)(t + tl - 1 - comma);
        if (vl <= 0 || (size_t)vl >= sizeof(item)) return NULL;
        snprintf(item, sizeof(item), "%.*s", vl, comma);
        return item;
    }
    return NULL;
}

static void aetherWarnTemplateLiteral(AetherParser *p, AST *lit, int line) {
    const char *s = lit->token->value, *t0 = NULL, *t1 = NULL;
    char name[128];
    if (!aetherFindTemplateName(p, s, &t0, &t1, name, sizeof(name), false)) return;
    char expr[300];
    size_t k = 0;
    bool ok = true, unknown = false;
    const char *cur = s;
    for (int guard = 0; ok && guard < 12; guard++) {
        const char *a0 = NULL, *a1 = NULL;
        char nm[128];
        bool more = aetherFindTemplateName(p, cur, &a0, &a1, nm, sizeof(nm), false);
        const char *litEnd = more ? a0 : cur + strlen(cur);
        if (litEnd > cur) {
            if (k + 6 >= sizeof(expr)) { ok = false; break; }
            if (k) { memcpy(expr + k, " + ", 3); k += 3; }
            expr[k++] = '"';
            for (const char *c = cur; c < litEnd && ok; c++) {
                const char *esc = *c == '\n' ? "\\n" : *c == '\t' ? "\\t" : *c == '"' ? "\\\"" : *c == '\\' ? "\\\\" : NULL;
                if (k + 4 >= sizeof(expr)) ok = false;
                else if (esc) { expr[k++] = esc[0]; expr[k++] = esc[1]; }
                else expr[k++] = *c;
            }
            if (k + 2 >= sizeof(expr)) ok = false;
            else expr[k++] = '"';
        }
        if (!more || !ok) break;
        if (aetherTemplateIsExpr(nm)) { ok = false; break; }
        const char *ty = aetherTemplateValueType(p, nm);
        const char *wrap = NULL;
        if (ty && strcmp(ty, "Int") == 0) wrap = "int_to_text";
        else if (ty && strcmp(ty, "Real") == 0) wrap = "real_to_text";
        else if (!ty || strcmp(ty, "Text") != 0) unknown = true;
        int w = snprintf(expr + k, sizeof(expr) - k, "%s%s%s%s%s", k ? " + " : "", wrap ? wrap : "",
                         wrap ? "(" : "", nm, wrap ? ")" : "");
        if (w < 0 || (size_t)w >= sizeof(expr) - k) { ok = false; break; }
        k += (size_t)w;
        cur = a1;
    }
    expr[k < sizeof(expr) ? k : sizeof(expr) - 1] = '\0';
    char detail[640];
    int tl = (int)(t1 - t0) < 40 ? (int)(t1 - t0) : 40;
    if (ok)
        snprintf(detail, sizeof(detail),
                 "`%.*s` in a text stays as it is: Aether puts no values inside a text.\nhint: join the parts "
                 "with `+`: `%s`%s.", tl, t0, expr, unknown ? "; a number goes in as `int_to_text(n)`" : "");
    else if (aetherTemplateIsExpr(name))
        snprintf(detail, sizeof(detail),
                 "`%.*s` in a text stays as it is: Aether puts no values inside a text.\nhint: work the value out "
                 "on a line above, `let n = ...;`, and join the parts with `+`: `\"...\" + n`; a number goes in as "
                 "`int_to_text(n)`.", tl, t0);
    else
        snprintf(detail, sizeof(detail),
                 "`%.*s` in a text stays as it is: Aether puts no values inside a text.\nhint: join the parts "
                 "with `+`: `\"...\" + %s`; a number goes in as `int_to_text(n)`.", tl, t0, name);
    aetherSemanticReportCoded("FMT-001", "format", line, detail, 0);
}

void aetherWarnTextTemplateValue(AetherParser *p, AST *value, int line) {
    if (!p || !value || p->forwardScan || p->detachedText || !p->bindings || p->hadError || astNoRoomFor(value))
        return;
    if (value->type == AST_STRING && value->token && value->token->value) {
        aetherWarnTemplateLiteral(p, value, line);
        return;
    }
    if (value->type == AST_BINARY_OP && value->token && value->token->type == TOKEN_PLUS) {
        aetherWarnTextTemplateValue(p, value->left, line);
        aetherWarnTextTemplateValue(p, value->right, line);
    }
}

bool aetherCheckPrintPlaceholders(AetherParser *p, AST *call, const char *surface, int line) {
    if (!call || (call->type != AST_WRITE && call->type != AST_WRITELN)) return false;
    if (call->child_count < 1) return false;
    if (call->child_count < 2) {
        if (!p->forwardScan && !p->detachedText) aetherWarnTextTemplate(p, call, surface, line);
        return false;
    }
    AST *first = call->children[0];
    if (!first || first->type != AST_STRING || !first->token || !first->token->value) return false;
    char found[32];
    if (!aetherFindPlaceholder(p, first->token->value, found, sizeof(found))) {
        if (!p->forwardScan && !p->detachedText) aetherWarnTextTemplate(p, call, surface, line);
        return false;
    }
    const char *name = surface && *surface ? surface
                       : (call->type == AST_WRITELN ? "println" : "print");
    char detail[256];
    snprintf(detail, sizeof(detail),
             "%s has no placeholders: \"%s\" prints literally and the values are appended.",
             name, found);
    reportAetherAstError(aetherSemanticGetSourcePath(), line, "format", detail,
                         "pass values as separate arguments: `println(\"n = \", n)`; "
                         "decimals: `format_float(x, 2)`");
    p->hadError = true;
    return true;
}

/* W6-05 (D7): a method call or property on a builtin-typed receiver. Aether's
 * builtin types have no methods, and models arrive with JS/Java/Python
 * spellings: `xs.push(4)` was a file-less "L3: Compiler error: Unknown field
 * Int[].push", `xs.size()` / `s.contains(t)` / `n.toString()` passed --strict
 * and died at run time ("Undefined global variable"), `s.toUpper()` printed
 * the first letter and `t.pos(",")` silently swapped its arguments through
 * UFCS. The receiver's type must be positively known (a binding, a call's
 * return type); a user record never reaches here. */

/* Int, Real, Text, Bool (and their accepted spellings) or any array. */
bool aetherIsBuiltinValueTypeName(const char *t) {
    if (!t || !*t) return false;
    if (aetherTypeNameIsArray(t) || aetherTypeNameIsMap(t)) return true;
    return strcmp(t, "Int") == 0 || strcmp(t, "Real") == 0 || strcmp(t, "Text") == 0 ||
           strcmp(t, "Bool") == 0 || strcmp(t, "Float") == 0 || strcmp(t, "String") == 0;
}

typedef struct {
    const char *names; /* space-separated, matched case-insensitively */
    const char *hint;  /* %s: the receiver type */
} AetherForeignMethod;

/* The receiver as written, `players` in `players.add(p)`, for hints that
 * write the line back (a model tester's Java series, round 511): set by the
 * method-call site around aetherCheckBuiltinMethod. */
static PSCAL_THREAD_LOCAL char g_builtinMethodRecv[96];

void aetherSetBuiltinMethodRecv(const char *text) {
    snprintf(g_builtinMethodRecv, sizeof(g_builtinMethodRecv), "%s", text ? text : "");
}

static const char *foreignMethodHint(const char *recvType, const char *m, char *buf, size_t n) {
    bool isArray = aetherTypeNameIsArray(recvType);
    bool isText = strcmp(recvType, "Text") == 0 || strcmp(recvType, "String") == 0;
    bool isInt = strcmp(recvType, "Int") == 0;
    bool isReal = strcmp(recvType, "Real") == 0 || strcmp(recvType, "Float") == 0;
    /* Array-only advice first; a scalar receiver falls through to the rest. The
     * modern surface (D56, D57) has a function for most of these: the hint
     * names it, since a method spelling stays SCOPE-001 (W6-05). */
    static const AetherForeignMethod arrayTable[] = {
        {" push append add push_back pushback extend ", "append with `xs = xs + [v];`"},
        {" pop remove clear insert splice shift unshift removeat delete ",
         "build the new array with a loop, or take a slice `xs[a..b]`"},
        {" sort ", "write `sorted(xs)` (a new array, ascending) or `sorted_desc(xs)`; "
                   "records: `sorted_by(xs, \"field\")`"},
        {" sorted ", "write `sorted(xs)` (a new array, ascending) or `sorted_desc(xs)`"},
        /* TypeScript's `entries.slice(0, 3)` was "only a `type` declares
         * methods" (a model tester's TypeScript series, walked ahead of round
         * 693). */
        {" slice sublist subarray ", "take a slice: `xs[a..b]`, from a up to but not including b"},
        {" sorteddescending ", "write `sorted_desc(xs)` (a new array, largest first)"},
        {" reverse reversed ", "write `reversed(xs)` (a new array)"},
        {" join jointostring mkstring joined ", "write `join(xs, sep)`"},
        {" sum ", "write `sum(xs)`"},
        {" min ", "write `min_of(xs)`"},
        {" max ", "write `max_of(xs)`"},
        {NULL, NULL}};
    static const AetherForeignMethod table[] = {
        /* Kotlin's `sortedByDescending { it.value }` was "missing operator or
         * `=` between `sortedByDescending` and `{`" (a walk-ahead of a model
         * tester's Kotlin series). */
        {" sortedby sortedbydescending sortedwith sortby sortbydescending sort_by ",
         "there are no closures: sort records by a field with `sorted_by(xs, \"field\")`, or "
         "`sorted_by_desc(xs, \"field\")` for the largest first; a list of Int or Text with `sorted(xs)` or "
         "`sorted_desc(xs)`"},
        {" map filter foreach each reduce any all none mapnotnull flatmap foreachindexed filternot "
         "takewhile dropwhile partition groupby associate associateby maxby minby maxbyornull minbyornull "
         "sumof sumby fold each_with_index each_pair select reject collect inject detect find_all flat_map "
         "each_slice group_by min_by max_by sum_by upto downto step compactmap ",
         "there are no closures: write a `loop x in xs { ... }`"},
        {NULL, NULL}};
    char key[72];
    snprintf(key, sizeof(key), " %s ", m);
    for (char *k = key; *k; k++) *k = (char)tolower((unsigned char)*k);
    /* D68 / D71: a map's operations are functions. */
    if (aetherTypeNameIsMap(recvType)) {
        if (strstr(" get getordefault get_or_default getor ", key))
            return "write `get(m, k, default)`, or `m[k]` when the key is surely there";
        if (strstr(" keys keyset key_set ", key)) return "write `keys(m)` (a Text[] in insertion order)";
        if (strstr(" values ", key)) return "write `values(m)`";
        if (strstr(" items entries iter iteritems each each_pair each_key ", key))
            return "loop over the keys: `loop k in m { ... m[k] ... }`";
        if (strstr(" each_value ", key)) return "loop over the values: `loop v in values(m) { ... }`";
        if (strstr(" pop remove delete del erase discard ", key))
            return "write `remove(m, k)` (read `m[k]` first if you need the value)";
        if (strstr(" has haskey has_key contains containskey contains_key includes exists include key member ", key))
            return "write `has(m, k)`";
        if (strstr(" size count len length ", key)) return "write `length(m)`";
        if (strstr(" set put insert add update setdefault set_default ", key))
            return "write `m[k] = v;` (it inserts or replaces)";
        if (strstr(" clear ", key)) return "assign an empty map: `m = {};`";
        if (strstr(" copy clone ", key)) return "assign it: `let m2 = m;` (maps are values)";
        return "a map has no methods: use `m[k]`, `has(m, k)`, `get(m, k, d)`, `remove(m, k)`, "
               "`keys(m)`, `values(m)` and `length(m)`";
    }
    if (isText || isArray) {
        const char *what = isText ? "s" : "xs";
        const char *arg = isText ? "x" : "v";
        if (strstr(" contains includes has include ", key)) {
            snprintf(buf, n, "write `contains(%s, %s)`", what, arg);
            return buf;
        }
        if (strstr(" indexof index find findindex pos ", key)) {
            snprintf(buf, n, "write `index_of(%s, %s)`: -1 when absent", what, arg);
            return buf;
        }
        if (strstr(" count ", key)) {
            snprintf(buf, n, "write `count(%s, %s)` for how many times %s occurs, `length(%s)` "
                     "for the size", what, arg, arg, what);
            return buf;
        }
    }
    /* Rust's `parts[0].to_string()` on a Text was told `int_to_text(n)` (a
     * model tester's round 487), and its iterator calls had no hint. */
    if (isText && strstr(" tostring to_string to_owned tostr to_str totext to_text as_str clone into ", key)) {
        snprintf(buf, n, "it is a Text already: leave out `.%s()`", m);
        return buf;
    }
    if (isArray && strstr(" collect to_vec into_iter iter clone ", key)) {
        snprintf(buf, n, "leave out `.%s()`: a list is used as it is, `loop x in xs { ... }`, "
                 "and `split(s, sep)` already gives a `Text[]`", m);
        return buf;
    }
    if (isArray && strstr(" enumerate ", key))
        return "loop over the positions: `loop i in 0..length(xs) { let x = xs[i]; ... }`";
    if (isText) {
        if (strstr(" parse ", key))
            return "write `parse_int(s)` (`parse_float(s)` for a Real), or check it: `let (n, ok) = try_parse_int(s);`";
        if (strstr(" to_uppercase to_ascii_uppercase ", key)) return "write `upper(s)`";
        if (strstr(" to_lowercase to_ascii_lowercase ", key)) return "write `lower(s)`";
        if (strstr(" startswith starts_with hasprefix ", key)) return "write `starts_with(s, p)`";
        if (strstr(" endswith ends_with hassuffix ", key)) return "write `ends_with(s, p)`";
        if (strstr(" lower tolower to_lower tolowercase lowercase lowercased downcase ", key)) return "write `lower(s)`";
        if (strstr(" upper toupper to_upper touppercase uppercase uppercased upcase ", key)) return "write `upper(s)`";
        if (strstr(" append push add concat insert ", key)) return "join texts with `s = s + t;`";
        if (strstr(" chars tochararray letters iter each_char ", key))
            return "loop over it, `loop c in s { ... }`, or read one character, `s[i]`";
        if (strstr(" charat char_at at get ", key)) return "write `s[i]`; the first character is `s[0]`";
        if (strstr(" isempty is_empty empty ", key)) return "write `s == \"\"`";
        /* Rust's (a model tester's Rust series, walked ahead of round 1131) */
        if (strstr(" split_whitespace splitwhitespace ", key))
            return "write `split(s, \" \")`, and skip the empty pieces that two spaces in a row make";
        if (strstr(" splitn split_once splitonce ", key))
            return "with `let i = index_of(s, sep);`, the part before the first `sep` is `s[..i]` and the rest "
                   "`s[i + length(sep)..]`, and `i` is -1 when there is none";
        /* Kotlin's tests (a walk-ahead of a model tester's Kotlin series). */
        if (strstr(" isnotempty ", key)) return "write `s != \"\"`";
        if (strstr(" isblank ", key)) return "write `trim(s) == \"\"`";
        if (strstr(" isnotblank ", key)) return "write `trim(s) != \"\"`";
        if (strstr(" capitalize ", key)) return "write `upper(s[..1]) + s[1..]`";
        /* D67: the character classes are functions, as upper(s) is. */
        if (strstr(" isdigit is_digit isnumeric is_numeric isdecimal ", key))
            return "write `is_digit(s)`";
        if (strstr(" isalpha is_alpha isletter is_letter ", key)) return "write `is_alpha(s)`";
        if (strstr(" isalnum is_alnum ", key)) return "write `is_alnum(s)`";
        if (strstr(" isspace is_space iswhitespace is_whitespace ", key))
            return "write `is_space(s)`";
        if (strstr(" isupper is_upper ", key)) return "write `is_upper(s)`";
        if (strstr(" islower is_lower ", key)) return "write `is_lower(s)`";
        if (strstr(" replace replaceall replace_all ", key)) return "write `replace(s, old, new)`";
        /* `s.trim()` and `s.split(sep)` stay UFCS calls of the builtins
         * (fixtures diag/ufcs_builtin_pass); only the foreign spelling is a
         * hint. */
        if (strstr(" strip trimmingcharacters trimmed chomp rstrip lstrip ", key)) return "write `trim(s)`";
        if (strstr(" repeat ", key)) return "write `repeat(s, n)`";
        if (strstr(" reverse reversed ", key)) return "write `reversed(s)`";
        if (strstr(" join joined ", key)) return "write `join(xs, sep)`: the Text[] comes first";
        if (strstr(" substring substr slice ", key)) return "take a slice: `s[a..b]`";
        /* Java's text comparisons (a model tester's Java series, checked
         * ahead of round 503). */
        if (strstr(" equals ", key)) return "compare with `==`: `s == t`";
        if (strstr(" equalsignorecase ", key)) return "compare `lower(s) == lower(t)`";
        if (strstr(" compareto ", key)) return "compare with `<`, `==` and `>`: texts compare in dictionary order";
    }
    if (strstr(" tostring to_string str tostr totext to_text to_s ", key)) {
        /* C++'s `out.str()` on the Text that stood for an `ostringstream` (a
         * C++ walk, 2026-12-06) */
        if (isText) return "the value is a Text already: drop the call";
        if (isInt) return "write `int_to_text(n)`";
        if (isReal) return "write `format_float(x, 2)`";
        return "write `int_to_text(n)` for an Int, `format_float(x, 2)` for a Real";
    }
    /* TypeScript's and JavaScript's `rev.toFixed(2)` was "only a `type`
     * declares methods" (a model tester's TypeScript series, walked ahead of
     * round 693). */
    if ((isReal || isInt) && strstr(" tofixed toprecision ", key))
        return isInt ? "write `format_float(Real(n), 2)` for `.toFixed(2)`: the digits after the point"
                     : "write `format_float(x, 2)` for `.toFixed(2)`: the digits after the point";
    if (strstr(" toint to_int parseint tointeger to_i ", key)) {
        return isText ? "write `parse_int(t)`, or `try_parse_int(t)` to check it"
                      : "write `trunc(x)` or `round(x)`";
    }
    if (strstr(" tofloat toreal parsefloat todouble to_f ", key))
        return isInt ? "write `Real(n)`" : "write `parse_float(t)`";
    if (strstr(" size ", key) && (isArray || isText))
        return isText ? "write `length(s)`" : "write `length(xs)`";
    if (isArray && strstr(" isempty is_empty empty ", key)) return "write `length(xs) == 0`";
    if (isArray && strstr(" isnotempty ", key)) return "write `length(xs) > 0`";
    if (isArray && strstr(" at get ", key)) return "write `xs[i]`; the first one is `xs[0]`";
    /* Kotlin's `xs.take(3)`, `xs.first()` (a walk-ahead of a model tester's
     * Kotlin habits): a slice must not pass the end. */
    if (isArray && strstr(" take limit prefix ", key))
        return "take the first ones with a slice, `xs[0..min(n, length(xs))]`: a slice's end must not pass the length";
    if (isArray && strstr(" drop skip dropfirst ", key)) return "take a slice: `xs[n..length(xs)]`";
    if (isArray && strstr(" suffix takelast ", key))
        return "take the last ones with a slice, `xs[max(0, length(xs) - n)..length(xs)]`";
    if (isInt && strstr(" times ", key)) return "write `loop i in 0..n { ... }`";
    if (isArray && strstr(" first ", key)) return "write `xs[0]`";
    if (isArray && strstr(" last ", key)) return "write `xs[length(xs) - 1]`";
    if (isArray && g_builtinMethodRecv[0] && strstr(" push append add push_back pushback extend ", key)) {
        /* a hoisted read's hidden name is never shown */
        const char *rv = strncmp(g_builtinMethodRecv, "__aether", 8) == 0 ? "xs" : g_builtinMethodRecv;
        snprintf(buf, n, "append with `%s = %s + [v];`", rv, rv);
        return buf;
    }
    if (isArray) {
        for (int i = 0; arrayTable[i].names; i++) {
            if (strstr(arrayTable[i].names, key)) return arrayTable[i].hint;
        }
    }
    for (int i = 0; table[i].names; i++) {
        if (strstr(table[i].names, key)) return table[i].hint;
    }
    return NULL;
}

/* `callFormHint` is set when `method` is a builtin known only by its alias
 * (round_to, index_of, ...): the UFCS call could not reach it, so it is
 * SCOPE-001 with that hint unless the foreign-method table has a better one. */
/* The hint with its placeholder for the receiver (`s` or `t` for a Text,
 * `xs` for a list, `m` for a map, in a code span) written as the receiver
 * is: `lower(line)` for `line.lowercase()` (a walk-ahead of a model
 * tester's Kotlin habits). */
static const char *aetherHintWithRecv(const char *hint, const char *recvType, char *out, size_t n) {
    const char *r = g_builtinMethodRecv;
    if (!hint || !r[0] || !recvType) return hint;
    bool isArray = aetherTypeNameIsArray(recvType), isMap = aetherTypeNameIsMap(recvType);
    bool isText = strcmp(recvType, "Text") == 0 || strcmp(recvType, "String") == 0;
    /* Ruby's `total.to_s` was told `int_to_text(n)` (a walk-ahead of a model
     * tester's habits, Ruby's). */
    bool isInt = strcmp(recvType, "Int") == 0, isReal = strcmp(recvType, "Real") == 0;
    if (!isArray && !isMap && !isText && !isInt && !isReal) return hint;
    size_t k = 0, rl = strlen(r);
    bool code = false, quoted = false;
    /* A Text's receiver is `s`; `t` is it only in a hint with no `s`, as in
     * `parse_int(t)`: in `s == t` it is the other Text. */
    bool hasS = false;
    if (isText) {
        bool cd = false;
        for (const char *c = hint; *c; c++) {
            if (*c == '`') cd = !cd;
            if (cd && *c == 's' && !(isalnum((unsigned char)c[1]) || c[1] == '_') &&
                (c == hint || !(isalnum((unsigned char)c[-1]) || c[-1] == '_' || c[-1] == '.' || c[-1] == '"')))
                hasS = true;
        }
    }
    for (const char *c = hint; *c;) {
        if (*c == '`') code = !code;
        if (code && *c == '"') quoted = !quoted;
        if (code && !quoted && (isalpha((unsigned char)*c) || *c == '_') &&
            (c == hint || !(isalnum((unsigned char)c[-1]) || c[-1] == '_' || c[-1] == '.'))) {
            const char *e = c;
            while (isalnum((unsigned char)*e) || *e == '_') e++;
            int wl = (int)(e - c);
            bool ph = (isText && wl == 1 && (*c == 's' || (*c == 't' && !hasS))) ||
                      (isArray && wl == 2 && strncmp(c, "xs", 2) == 0) || (isMap && wl == 1 && *c == 'm') ||
                      (isInt && wl == 1 && *c == 'n') || (isReal && wl == 1 && *c == 'x');
            const char *src = ph && *e != '(' ? r : c;
            size_t sl = ph && *e != '(' ? rl : (size_t)wl;
            if (k + sl + 1 >= n) return hint;
            memcpy(out + k, src, sl);
            k += sl;
            c = e;
            continue;
        }
        if (k + 2 >= n) return hint;
        out[k++] = *c++;
    }
    out[k] = '\0';
    return out;
}

/* Does line `line` of the source hold `word`? */
static bool aetherSourceLineHas(AetherParser *p, int line, const char *word) {
    const char *s = p->lexer.source;
    if (!s || line < 1) return false;
    for (int l = 1; l < line && *s; s++)
        if (*s == '\n') l++;
    size_t wl = strlen(word);
    for (; *s && *s != '\n'; s++)
        if (strncmp(s, word, wl) == 0) return true;
    return false;
}

/* The receiver of `.method` on line `line` as written, `line.split(" ")` in
 * `line.split(" ").each do |w|`, for a hint whose receiver is not a plain
 * name. False when it is not found. */
static bool aetherSourceReceiver(AetherParser *p, int line, const char *method, char *out, size_t n) {
    const char *src = p->lexer.source, *s = src;
    if (!s || line < 1 || !method) return false;
    for (int l = 1; l < line && *s; s++)
        if (*s == '\n') l++;
    size_t ml = strlen(method);
    for (; *s && *s != '\n'; s++) {
        if (*s != '.' || strncmp(s + 1, method, ml) != 0 || isalnum((unsigned char)s[1 + ml]) || s[1 + ml] == '_')
            continue;
        const char *re = s, *rs = s;
        int depth = 0;
        while (rs > src) {
            char c = rs[-1];
            if (c == '\n') break;
            if (c == ')' || c == ']') depth++;
            else if (c == '(' || c == '[') { if (depth == 0) break; depth--; }
            else if (c == '"' && depth > 0) { rs--; while (rs > src && rs[-1] != '"' && rs[-1] != '\n') rs--; }
            /* a text literal receiver, Swift's `"stressed".reversed()` (a
             * Swift walk ahead of round 626): the whole literal */
            else if (c == '"' && depth == 0 && rs == re) {
                rs--;
                while (rs > src && rs[-1] != '"' && rs[-1] != '\n') rs--;
                if (rs > src && rs[-1] == '"') rs--;
                break;
            }
            else if (depth == 0 && !(isalnum((unsigned char)c) || c == '_' || c == '.')) break;
            rs--;
        }
        if (depth != 0 || re - rs <= 0 || (size_t)(re - rs) >= n) return false;
        /* `(a / b).round_to(2)`: the call form needs no second pair */
        if (re - rs > 2 && rs[0] == '(' && re[-1] == ')') {
            int d = 0;
            const char *k = rs;
            for (; k < re; k++) {
                if (*k == '(') d++;
                else if (*k == ')' && --d == 0) break;
            }
            if (k == re - 1) { rs++; re--; }
        }
        snprintf(out, n, "%.*s", (int)(re - rs), rs);
        return true;
    }
    return false;
}

/* `recv.method(label: a, label: b)` on `line`, Swift's labelled library
 * calls: Aether's `fn(recv, a, b)` in the line's own words when the call has
 * `nargs` arguments, else `fn(generic)`. */
static const char *aetherLabeledMethodHint(AetherParser *p, int line, const char *method, int nargs,
                                           const char *fn, const char *generic, char *buf, size_t n) {
    snprintf(buf, n, "write `%s(%s)`", fn, generic);
    const char *s = p->lexer.source;
    for (int l = 1; s && l < line && *s; s++)
        if (*s == '\n') l++;
    size_t mlen = strlen(method);
    for (; s && *s && *s != '\n'; s++) {
        if (*s != '.' || strncmp(s + 1, method, mlen) != 0 || s[1 + mlen] != '(') continue;
        const char *a = s + 2 + mlen;
        char args[160] = "";
        size_t used = 0;
        int got = 0;
        for (;;) {
            while (*a == ' ') a++;
            const char *lab = a;
            while (isalnum((unsigned char)*lab) || *lab == '_') lab++;
            if (lab > a && *lab == ':') { a = lab + 1; while (*a == ' ') a++; }
            const char *e = a;
            int depth = 0;
            for (; *e && *e != '\n'; e++) {
                if (*e == '"') { for (e++; *e && *e != '"' && *e != '\n'; e++) if (*e == '\\' && e[1]) e++; if (*e != '"') return buf; continue; }
                if (*e == '(' || *e == '[') depth++;
                else if ((*e == ')' || *e == ']') && depth > 0) depth--;
                else if ((*e == ')' || *e == ',') && depth == 0) break;
            }
            if ((*e != ')' && *e != ',') || e - a <= 0 || e - a > 50) return buf;
            const char *ve = e;
            while (ve > a && ve[-1] == ' ') ve--;
            int w = snprintf(args + used, sizeof(args) - used, ", %.*s", (int)(ve - a), a);
            if (w < 0 || (size_t)w >= sizeof(args) - used) return buf;
            used += (size_t)w;
            got++;
            if (*e == ')') break;
            a = e + 1;
        }
        if (got != nargs) return buf;
        char written[96];
        const char *rv = g_builtinMethodRecv[0] ? g_builtinMethodRecv : NULL;
        if (aetherSourceReceiver(p, line, method, written, sizeof(written)) && strlen(written) < 60) rv = written;
        if (rv) snprintf(buf, n, "write `%s(%s%s)`", fn, rv, args);
        return buf;
    }
    return buf;
}


/* The argument of `.method(ARG)` on line `line` when it is short and plain:
 * `3`, `n`, `k + 1`. */
/* `r.find(":", a + 1)` on `line`, two arguments: the hint `a + 1 +
 * index_of(r[a + 1..], ":")` from the C++ rewriter, which searches the rest
 * and adds the start back (a C++ walk, 2026-12-06). */
static bool aetherFindFromHint(AetherParser *p, int line, const char *written, char *out, size_t n) {
    const char *s = p ? p->lexer.source : NULL;
    for (int l = 1; s && l < line && *s; s++)
        if (*s == '\n') l++;
    if (!s || !written[0]) return false;
    char pat[120];
    snprintf(pat, sizeof(pat), "%s.find(", written);
    const char *c0 = strstr(s, pat), *nl = strchr(s, '\n');
    if (!c0 || (nl && c0 > nl)) return false;
    const char *c1 = c0 + strlen(pat);
    int dd = 0;
    bool two = false;
    for (; *c1 && *c1 != '\n'; c1++) {
        if (*c1 == '"') { for (c1++; *c1 && *c1 != '"' && *c1 != '\n'; c1++) if (*c1 == '\\' && c1[1]) c1++; continue; }
        /* C's `','`, whose comma is not an argument's end */
        if (*c1 == '\'' && c1[1] && c1[2] == '\'') { c1 += 2; continue; }
        if (*c1 == '\'' && c1[1] == '\\' && c1[2] && c1[3] == '\'') { c1 += 3; continue; }
        if (*c1 == '(' || *c1 == '[') dd++;
        else if (*c1 == ']') dd--;
        else if (*c1 == ',' && dd == 0) two = true;
        else if (*c1 == ')') { if (dd == 0) break; dd--; }
    }
    char call[200];
    if (!two || *c1 != ')' || c1 - c0 >= (long)sizeof(call) - 1) return false;
    snprintf(call, sizeof(call), "%.*s", (int)(c1 + 1 - c0), c0);
    aetherCppAlgoCalls(call, sizeof(call));
    if (strstr(call, ".find(") || !strstr(call, "index_of(")) return false;
    snprintf(out, n, "`index_of` has no start: search the rest and add the start back, `%s`; when it is not there, "
             "the slice's `index_of` is -1, so test that first", call);
    return true;
}

static bool aetherSourceCallArg(AetherParser *p, int line, const char *method, char *out, size_t n) {
    const char *s = p->lexer.source;
    if (!s || line < 1 || !method) return false;
    for (int l = 1; l < line && *s; s++)
        if (*s == '\n') l++;
    size_t ml = strlen(method);
    for (; *s && *s != '\n'; s++) {
        if (*s != '.' || strncmp(s + 1, method, ml) != 0 || s[1 + ml] != '(') continue;
        const char *a = s + 2 + ml, *e = a;
        int depth = 0;
        for (; *e && *e != '\n'; e++) {
            if (*e == '"') return false;
            if (*e == '(') depth++;
            else if (*e == ')') { if (depth == 0) break; depth--; }
            else if (*e == ',' && depth == 0) return false;
        }
        if (*e != ')') return false;
        while (a < e && *a == ' ') a++;
        while (e > a && e[-1] == ' ') e--;
        if (e - a <= 0 || (size_t)(e - a) >= n || e - a > 30) return false;
        snprintf(out, n, "%.*s", (int)(e - a), a);
        return true;
    }
    return false;
}

/* The two arguments of `recv.method(a, b)` on line `line`, split at the
 * top-level comma: `a` into `a`, `b` into `b` (each trimmed). False when the
 * call is not there on one line or an argument is long. */
static bool aetherSourceTwoArgs(AetherParser *p, int line, const char *recv, const char *method, char *a, size_t an,
                                char *b, size_t bn) {
    const char *s = p->lexer.source;
    if (!s || line < 1 || !recv || !method) return false;
    for (int l = 1; l < line && *s; s++)
        if (*s == '\n') l++;
    char pat[120];
    snprintf(pat, sizeof(pat), "%s.%s(", recv, method);
    const char *q = strstr(s, pat);
    const char *nl = strchr(s, '\n');
    if (!q || (nl && q > nl)) return false;
    const char *a0 = q + strlen(pat), *comma = NULL, *e;
    int depth = 0;
    for (e = a0; *e && *e != '\n'; e++) {
        if (*e == '"') { for (e++; *e && *e != '"' && *e != '\n'; e++) if (*e == '\\' && e[1]) e++; if (*e != '"') return false; continue; }
        if (*e == '(' || *e == '[' || *e == '{') depth++;
        else if (*e == ']' || *e == '}') depth--;
        else if (*e == ')') { if (depth == 0) break; depth--; }
        else if (*e == ',' && depth == 0) { if (comma) return false; comma = e; }
    }
    if (*e != ')' || !comma) return false;
    const char *x0 = a0, *x1 = comma, *y0 = comma + 1, *y1 = e;
    while (x0 < x1 && *x0 == ' ') x0++;
    while (x1 > x0 && x1[-1] == ' ') x1--;
    while (y0 < y1 && *y0 == ' ') y0++;
    while (y1 > y0 && y1[-1] == ' ') y1--;
    if (x1 <= x0 || y1 <= y0 || (size_t)(x1 - x0) >= an || (size_t)(y1 - y0) >= bn || y1 - y0 > 100) return false;
    snprintf(a, an, "%.*s", (int)(x1 - x0), x0);
    snprintf(b, bn, "%.*s", (int)(y1 - y0), y0);
    return true;
}

/* Ruby's block parameters on line `line`, `|line|` or `|w, c|` after `do` or
 * `{`: their names, `b` empty when there is one. */
static bool aetherBlockParams(AetherParser *p, int line, char *a, size_t an, char *b, size_t bn) {
    const char *s = p->lexer.source;
    if (!s || line < 1) return false;
    for (int l = 1; l < line && *s; s++)
        if (*s == '\n') l++;
    a[0] = b[0] = '\0';
    for (; *s && *s != '\n'; s++) {
        if (*s == '"') { for (s++; *s && *s != '"' && *s != '\n'; s++) if (*s == '\\' && s[1]) s++; if (*s != '"') return false; continue; }
        if (*s != '|') continue;
        const char *q = s - 1;
        while (q > p->lexer.source && (*q == ' ' || *q == '\t')) q--;
        if (!(*q == '{' || (q - 1 > p->lexer.source && q[-1] == 'd' && q[0] == 'o' &&
                            (q - 2 < p->lexer.source || !(isalnum((unsigned char)q[-2]) || q[-2] == '_')))))
            continue;
        const char *n0 = s + 1;
        while (*n0 == ' ') n0++;
        const char *n1 = n0;
        while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
        if (n1 == n0 || (size_t)(n1 - n0) >= an) return false;
        snprintf(a, an, "%.*s", (int)(n1 - n0), n0);
        while (*n1 == ' ') n1++;
        if (*n1 == ',') {
            const char *m0 = n1 + 1;
            while (*m0 == ' ') m0++;
            const char *m1 = m0;
            while (isalnum((unsigned char)*m1) || *m1 == '_') m1++;
            if (m1 == m0 || (size_t)(m1 - m0) >= bn) return false;
            snprintf(b, bn, "%.*s", (int)(m1 - m0), m0);
            n1 = m1;
            while (*n1 == ' ') n1++;
        }
        return *n1 == '|';
    }
    return false;
}

/* Rust's closure chain over a map, `let rep: Vec<String> = word_count.iter()
 * .filter(|(_, &c)| c > 1).map(|(w, _)| w.clone()).collect();`: told "loop
 * over the keys" (a model tester's Rust series, walked ahead of round 1131).
 * The loop it stands for, in the line's own names: `pf`/`pm` are the
 * closures' key and value names, `cond` the filter's test and `expr` the
 * map's value. */
static bool rsClosurePair(const char **pp, char *k, char *v, size_t n) {
    const char *c = *pp;
    while (*c == ' ') c++;
    if (*c != '|') return false;
    c++;
    while (*c == ' ' || *c == '&') c++;
    bool tuple = *c == '(';
    if (tuple) c++;
    for (int part = 0; part < (tuple ? 2 : 1); part++) {
        while (*c == ' ' || *c == '&' || *c == '*') c++;
        const char *a = c;
        while (isalnum((unsigned char)*c) || *c == '_') c++;
        if (c == a || (size_t)(c - a) >= n) return false;
        snprintf(part ? v : k, n, "%.*s", (int)(c - a), a);
        while (*c == ' ') c++;
        if (tuple && part == 0) {
            if (*c != ',') return false;
            c++;
        }
    }
    if (!tuple) v[0] = '\0';
    if (tuple) {
        if (*c != ')') return false;
        c++;
    }
    while (*c == ' ') c++;
    if (*c != '|') return false;
    *pp = c + 1;
    return true;
}

static void rsSubst(const char *in, const char *const from[], const char *const to[], int nf, char *out, size_t n) {
    size_t o = 0;
    const char *c = in;
    while (*c && o + 1 < n) {
        if (*c == '*' || *c == '&') {
            const char *d = c + 1;
            while (*d == '*' || *d == '&') d++;
            bool hit = false;
            for (int i = 0; i < nf; i++)
                if (from[i][0] && !strncmp(d, from[i], strlen(from[i])) &&
                    !(isalnum((unsigned char)d[strlen(from[i])]) || d[strlen(from[i])] == '_'))
                    hit = true;
            bool after = c == in || !(isalnum((unsigned char)c[-1]) || c[-1] == '_' || c[-1] == ')');
            if (hit && after) { c = d; continue; }
        }
        bool done = false;
        if ((c == in || !(isalnum((unsigned char)c[-1]) || c[-1] == '_' || c[-1] == '.')) &&
            (isalpha((unsigned char)*c) || *c == '_')) {
            for (int i = 0; i < nf && !done; i++) {
                size_t fl = strlen(from[i]);
                if (fl && !strncmp(c, from[i], fl) && !(isalnum((unsigned char)c[fl]) || c[fl] == '_')) {
                    int w = snprintf(out + o, n - o, "%s", to[i]);
                    if (w < 0 || (size_t)w >= n - o) { out[o] = '\0'; return; }
                    o += (size_t)w;
                    c += fl;
                    done = true;
                }
            }
        }
        if (!done) out[o++] = *c++;
    }
    out[o] = '\0';
}

static bool aetherRustMapChainHint(AetherParser *p, int line, const char *recvType, const char *method, char *out,
                                   size_t n) {
    if (strcmp(method, "iter") != 0 && strcmp(method, "into_iter") != 0) return false;
    const char *s = p->lexer.source;
    for (int l = 1; s && l < line && *s; s++)
        if (*s == '\n') l++;
    if (!s) return false;
    const char *ls = s;
    while (*ls == ' ' || *ls == '\t') ls++;
    if (strncmp(ls, "let ", 4) != 0) return false;
    const char *nm = ls + 4;
    while (*nm == ' ') nm++;
    if (!strncmp(nm, "mut ", 4)) nm += 4;
    const char *ne = nm;
    while (isalnum((unsigned char)*ne) || *ne == '_') ne++;
    if (ne == nm || ne - nm >= 40) return false;
    char name[48], ty[48] = "";
    snprintf(name, sizeof(name), "%.*s", (int)(ne - nm), nm);
    const char *c = ne;
    while (*c == ' ') c++;
    if (*c == ':') {
        c++;
        while (*c == ' ') c++;
        const char *t0 = c;
        while (*c && *c != '=' && *c != '\n') c++;
        const char *t1 = c;
        while (t1 > t0 && t1[-1] == ' ') t1--;
        if (t1 - t0 >= 3 && t1 - t0 < 40 && t1[-1] == ']' && t1[-2] == '[') snprintf(ty, sizeof(ty), "%.*s", (int)(t1 - t0), t0);
    }
    if (*c != '=') return false;
    c++;
    while (*c == ' ') c++;
    const char *r0 = c;
    while (isalnum((unsigned char)*c) || *c == '_' || *c == '.') c++;
    char pat[24];
    snprintf(pat, sizeof(pat), ".%s()", method);
    size_t pl = strlen(pat);
    if (c - r0 <= (long)pl || strncmp(c - pl, pat, pl) != 0) {
        if (strncmp(c, "()", 2) != 0) return false;
        c += 2;
        if (c - r0 <= (long)pl || strncmp(c - pl, pat, pl) != 0) return false;
    }
    char recv[48];
    if ((size_t)(c - pl - r0) >= sizeof(recv)) return false;
    snprintf(recv, sizeof(recv), "%.*s", (int)(c - pl - r0), r0);
    char fk[40] = "", fv[40] = "", cond[160] = "", mk[40] = "", mv[40] = "", expr[120] = "";
    bool sawMap = false, sawCollect = false;
    for (int step = 0; step < 4 && !sawCollect; step++) {
        while (*c == ' ' || *c == '\n' || *c == '\t' || *c == '\r') c++;
        const char *body = NULL;
        bool isFilter = !strncmp(c, ".filter(", 8), isMap = !strncmp(c, ".map(", 5);
        if (isFilter || isMap) {
            c += isFilter ? 8 : 5;
            if (!rsClosurePair(&c, isFilter ? fk : mk, isFilter ? fv : mv, sizeof(fk))) return false;
            while (*c == ' ') c++;
            body = c;
            int d = 0;
            for (; *c && *c != '\n'; c++) {
                if (*c == '"') { for (c++; *c && *c != '"' && *c != '\n'; c++) {} continue; }
                if (*c == '(') d++;
                else if (*c == ')' && d-- == 0) break;
            }
            if (*c != ')' || c - body <= 0) return false;
            char *dst = isFilter ? cond : expr;
            size_t dn = isFilter ? sizeof(cond) : sizeof(expr);
            if ((size_t)(c - body) >= dn || (isFilter && cond[0]) || (isMap && sawMap)) return false;
            snprintf(dst, dn, "%.*s", (int)(c - body), body);
            if (isMap) sawMap = true;
            c++;
        } else if (!strncmp(c, ".collect", 8)) {
            sawCollect = true;
        } else {
            return false;
        }
    }
    if (!sawCollect || (!cond[0] && !sawMap)) return false;
    /* a macro in a closure, `format!(...)`: not Aether to copy */
    for (const char *q = expr; *q; q++)
        if (q > expr && q[0] == '!' && q[1] == '(' && (isalnum((unsigned char)q[-1]) || q[-1] == '_')) return false;
    for (const char *q = cond; *q; q++)
        if (q > cond && q[0] == '!' && q[1] == '(' && (isalnum((unsigned char)q[-1]) || q[-1] == '_')) return false;
    /* the loop's name: the closures' own key name */
    const char *kv = mk[0] && strcmp(mk, "_") ? mk : fk[0] && strcmp(fk, "_") ? fk : "k";
    char val[96];
    snprintf(val, sizeof(val), "%s[%s]", recv, kv);
    const char *from[4] = {fk, fv, mk, mv};
    const char *to[4] = {kv, val, kv, val};
    for (int i = 0; i < 4; i++)
        if (!strcmp(from[i], "_")) ((char *)from[i])[0] = '\0';
    char condA[200] = "", exprA[160] = "";
    if (cond[0]) rsSubst(cond, from, to, 4, condA, sizeof(condA));
    if (sawMap) {
        static const char *const kConv[] = {".clone()", ".to_string()", ".to_owned()", NULL};
        size_t el = strlen(expr);
        for (int i = 0; kConv[i]; i++) {
            size_t cl = strlen(kConv[i]);
            if (el > cl && !strcmp(expr + el - cl, kConv[i])) expr[el - cl] = '\0';
        }
        rsSubst(expr, from, to, 4, exprA, sizeof(exprA));
    } else {
        snprintf(exprA, sizeof(exprA), "%s", kv);
    }
    if (!ty[0]) {
        const char *comma = strchr(recvType, ',');
        if (strcmp(exprA, kv) != 0 || !comma) return false;
        snprintf(ty, sizeof(ty), "%.*s[]", (int)(comma - recvType - 4), recvType + 4);
    }
    if (condA[0])
        snprintf(out, n, "there are no closures: write the loop, `let %s: %s = []; loop %s in %s { if %s { %s = %s + "
                 "[%s]; } }`", name, ty, kv, recv, condA, name, name, exprA);
    else
        snprintf(out, n, "there are no closures: write the loop, `let %s: %s = []; loop %s in %s { %s = %s + [%s]; }`",
                 name, ty, kv, recv, name, name, exprA);
    return true;
}

bool aetherCheckBuiltinMethod(AetherParser *p, const char *recvType, const char *method,
                              bool isCall, bool knownCallable, const char *callFormHint,
                              int line) {
    if (!aetherIsBuiltinValueTypeName(recvType) || !method) return false;
    /* `cout << "words: " << words.size() << ...;`: the line's `cout` hint,
     * which writes every `.size()` as `length(...)`, not one method a round
     * (a C++ walk, 2026-12-06) */
    if (isCall && p->lexer.source) {
        char cdetail[200], chint[400];
        if (aetherCoutLineHint(p->lexer.source, line, cdetail, sizeof(cdetail), chint, sizeof(chint))) {
            reportAetherAstErrorWithCode(line, "SYN-001", cdetail, chint);
            p->hadError = true;
            return true;
        }
    }
    /* `t.parse::<i32>()` reaches here as a field read; the `::<` reporter
     * names it whole. */
    if (!isCall && strcmp(method, "parse") == 0) return false;
    char buf[160];
    const char *hint = foreignMethodHint(recvType, method, buf, sizeof(buf));
    /* C++'s `m.count(k)` tests a key; it was told `length(m)` (a walk-ahead of a
     * model tester's C++ habits). */
    if (isCall && aetherTypeNameIsMap(recvType) && strcasecmp(method, "count") == 0) {
        /* the key as written, `counts.count("mid")` (a C++ walk, 2026-12-06) */
        const char *mr = g_builtinMethodRecv[0] ? g_builtinMethodRecv : "m";
        char key[64] = "k";
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        char pat[96];
        snprintf(pat, sizeof(pat), "%s.%s(", mr, method);
        const char *q = s ? strstr(s, pat) : NULL;
        const char *nl = s ? strchr(s, '\n') : NULL;
        if (q && (!nl || q < nl)) {
            const char *a = q + strlen(pat), *e = a;
            while (*e && *e != ')' && *e != '\n' && *e != '(' && *e != ',') e++;
            if (*e == ')' && e > a && e - a < (long)sizeof(key)) snprintf(key, sizeof(key), "%.*s", (int)(e - a), a);
        }
        snprintf(buf, sizeof(buf), "`count(k)` on a map tests a key: write `has(%s, %s)`", mr, key);
        hint = buf;
    }
    /* Rust's `for line in logs.iter() {`: told `loop x in logs { ... }`, the
     * name and the line left to the model (a model tester's Rust series,
     * round 1140). The line whole. */
    char forIterBuf[240];
    forIterBuf[0] = '\0';
    if (isCall && aetherTypeNameIsArray(recvType) &&
        (!strcmp(method, "iter") || !strcmp(method, "into_iter") || !strcmp(method, "iter_mut"))) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        const char *q = s;
        while (q && (*q == ' ' || *q == '\t')) q++;
        if (q && !strncmp(q, "for ", 4)) {
            const char *v0 = q + 4;
            while (*v0 == ' ') v0++;
            if (*v0 == '&') v0++;
            const char *v1 = v0;
            while (isalnum((unsigned char)*v1) || *v1 == '_') v1++;
            const char *r0 = v1;
            while (*r0 == ' ') r0++;
            if (v1 > v0 && v1 - v0 < 40 && !strncmp(r0, "in ", 3)) {
                r0 += 3;
                while (*r0 == ' ' || *r0 == '&') r0++;
                const char *r1 = r0;
                while (isalnum((unsigned char)*r1) || *r1 == '_' || *r1 == '.' || *r1 == '[' || *r1 == ']') r1++;
                char tail[24];
                snprintf(tail, sizeof(tail), ".%s()", method);
                size_t tl = strlen(tail);
                const char *e = r1;
                if (!strncmp(e, "()", 2)) e += 2;
                const char *z = e;
                while (*z == ' ') z++;
                if (e - r0 > (long)tl && !strncmp(e - tl, tail, tl) && e - tl - r0 < 60 && *z == '{') {
                    const char *after = z + 1;
                    while (*after == ' ' || *after == '\t' || *after == '\r') after++;
                    if (*after == '\n' || *after == '\0')
                        snprintf(forIterBuf, sizeof(forIterBuf), "leave out `%s`: in Aether, line %d is `loop %.*s in "
                                 "%.*s {`", tail, line, (int)(v1 - v0), v0, (int)(e - tl - r0), r0);
                }
            }
        }
        if (forIterBuf[0]) hint = forIterBuf;
    }
    char rsChainBuf[480];
    if (isCall && aetherTypeNameIsMap(recvType) &&
        aetherRustMapChainHint(p, line, recvType, method, rsChainBuf, sizeof(rsChainBuf)))
        hint = rsChainBuf;
    /* Rust's `line.splitn(2, ' ').collect()` was "only a `type` declares
     * methods" (a model tester's Rust series, walked ahead of round 1131): the
     * line's own text and separator. */
    char splitBuf[360];
    if (isCall && (strcmp(method, "splitn") == 0 || strcmp(method, "split_once") == 0) &&
        g_builtinMethodRecv[0] && strlen(g_builtinMethodRecv) < 40 && strcmp(recvType, "Text") == 0) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        char pat[96];
        snprintf(pat, sizeof(pat), "%s.%s(", g_builtinMethodRecv, method);
        const char *q = s ? strstr(s, pat) : NULL;
        const char *nl = s ? strchr(s, '\n') : NULL;
        if (q && (!nl || q < nl)) {
            const char *a = q + strlen(pat);
            if (strcmp(method, "splitn") == 0) {
                while (*a && *a != ',' && *a != ')' && *a != '\n') a++;
                if (*a == ',') a++;
                while (*a == ' ') a++;
            }
            const char *e = NULL;
            if (*a == '\'' || *a == '"') {
                for (e = a + 1; *e && *e != *a && *e != '\n'; e++)
                    if (*e == '\\' && e[1]) e++;
                if (*e != *a) e = NULL;
            }
            if (e && e - a - 1 > 0 && e - a - 1 < 20) {
                int sl = (int)(e - a - 1);
                char sep[32];
                snprintf(sep, sizeof(sep), "\"%.*s\"", sl, a + 1);
                const char *r = g_builtinMethodRecv;
                snprintf(splitBuf, sizeof(splitBuf),
                         "Aether has no `%s`: with `let i = index_of(%s, %s);`, the part before the first %s is "
                         "`%s[..i]` and the rest is `%s[i + %d..]`, and `i` is -1 when there is none",
                         method, r, sep, sep, r, r, sl);
                hint = splitBuf;
            }
        }
    }
    /* `while (!stack.empty())` was told `length(stack) == 0`, the test
     * turned round (a C++ walk, 2026-12-06) */
    char emptyBuf[120];
    if (isCall && strcmp(method, "empty") == 0 && g_builtinMethodRecv[0] && strlen(g_builtinMethodRecv) < 60) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        char pat[96];
        snprintf(pat, sizeof(pat), "!%s.empty()", g_builtinMethodRecv);
        const char *q = s ? strstr(s, pat) : NULL;
        const char *nl = s ? strchr(s, '\n') : NULL;
        if (q && (!nl || q < nl)) {
            snprintf(emptyBuf, sizeof(emptyBuf), "write `length(%s) > 0`", g_builtinMethodRecv);
            hint = emptyBuf;
        }
    }
    /* Swift's `seen.insert(n)` on a map kept as a set, `Map[Text, Bool]`: the
     * key in Aether's words, `seen[int_to_text(n)] = true;` (a Swift walk
     * ahead of round 623; the hint was `seen[k] = v;`). */
    char setBuf[200];
    if (isCall && g_builtinMethodRecv[0] && strcmp(recvType, "Map[Text, Bool]") == 0 &&
        (strcasecmp(method, "insert") == 0 || strcasecmp(method, "add") == 0)) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        char pat[16];
        snprintf(pat, sizeof(pat), ".%s(", method);
        const char *nl = s ? strchr(s, '\n') : NULL;
        const char *at = s ? strstr(s, pat) : NULL;
        if (at && (!nl || at < nl)) {
            const char *a = at + strlen(pat), *e = a;
            while (*a == ' ') a++;
            int d = 0;
            for (e = a; *e && *e != '\n'; e++) {
                if (*e == '(' || *e == '[') d++;
                else if ((*e == ')' || *e == ']') && d > 0) d--;
                else if (*e == ')' || *e == ',') break;
            }
            int al = (int)(e - a);
            while (al > 0 && a[al - 1] == ' ') al--;
            if (*e == ')' && al > 0 && al < 60) {
                const char *t = NULL;
                const char *ie = a;
                while (isalnum((unsigned char)*ie) || *ie == '_') ie++;
                if (ie - a == al && !isdigit((unsigned char)*a) && p->bindings)
                    t = bindingTableGet(p->bindings, a, (size_t)al);
                /* `distinct.insert(s.score)`: a record's field, its type from
                 * the record's declaration (a C++ walk, 2026-12-06). */
                if (!t && *ie == '.' && ie > a && !isdigit((unsigned char)*a) && p->bindings && p->fieldTypes) {
                    const char *f0 = ie + 1, *f1 = f0;
                    while (isalnum((unsigned char)*f1) || *f1 == '_') f1++;
                    const char *rt = bindingTableGet(p->bindings, a, (size_t)(ie - a));
                    if (rt && f1 - a == al && f1 > f0 && strlen(rt) < 60) {
                        char fk[128];
                        snprintf(fk, sizeof(fk), "%s.%.*s", rt, (int)(f1 - f0), f0);
                        t = bindingTableGet(p->fieldTypes, fk, strlen(fk));
                    }
                }
                char key[96];
                if (*a == '"' || (t && strcmp(t, "Text") == 0))
                    snprintf(key, sizeof(key), "%.*s", al, a);
                else if (isdigit((unsigned char)*a) && al < 20)
                    snprintf(key, sizeof(key), "\"%.*s\"", al, a);
                else if (t && strcmp(t, "Int") == 0)
                    snprintf(key, sizeof(key), "int_to_text(%.*s)", al, a);
                else
                    key[0] = '\0';
                /* Rust's `if seen.insert(w) {`, true when `w` was new: told
                 * `seen[w] = true;`, the test was lost (a model tester's Rust
                 * series, walked ahead of round 1131) */
                const char *ls = s;
                while (*ls == ' ' || *ls == '\t') ls++;
                size_t rl = strlen(g_builtinMethodRecv);
                bool inIf = !strncmp(ls, "if ", 3);
                const char *rc = inIf ? ls + 3 : NULL;
                while (rc && (*rc == ' ' || *rc == '(')) rc++;
                bool negated = rc && *rc == '!';
                if (negated) rc++;
                if (rc && !(rc + rl == at && !strncmp(rc, g_builtinMethodRecv, rl))) inIf = false;
                if (key[0] && inIf && !negated) {
                    snprintf(setBuf, sizeof(setBuf), "Rust's `insert` is true when the key was new: write `if !has(%s, "
                             "%s) {`, and `%s[%s] = true;` first thing inside it", g_builtinMethodRecv, key,
                             g_builtinMethodRecv, key);
                    hint = setBuf;
                } else if (key[0] && inIf) {
                    snprintf(setBuf, sizeof(setBuf), "Rust's `!insert` is true when the key was there already: write "
                             "`if has(%s, %s) {`, and `%s[%s] = true;` after that `if`", g_builtinMethodRecv, key,
                             g_builtinMethodRecv, key);
                    hint = setBuf;
                } else if (key[0]) {
                    snprintf(setBuf, sizeof(setBuf), "write `%s[%s] = true;` (it adds the key; `has(%s, k)` "
                             "tests one)", g_builtinMethodRecv, key, g_builtinMethodRecv);
                    hint = setBuf;
                }
            }
        }
    }
    /* `counts.entries.sortedByDescending { it.value }`, Python's
     * `sorted(counts.items(), ...)`: "loop over the keys" said nothing of the
     * sort (a walk-ahead of a model tester's Kotlin habits). */
    char sortBuf[480];
    if (aetherTypeNameIsMap(recvType) && aetherSourceLineHas(p, line, "sort")) {
        char key[40];
        snprintf(key, sizeof(key), " %s ", method);
        for (char *k = key; *k; k++) *k = (char)tolower((unsigned char)*k);
        /* Swift's `counts.sorted { $0.value > $1.value }` too. */
        if (strstr(" entries items entryset tolist aslist sorted sortedby sortedbydescending sortedwith sort sort_by ", key)) {
            const char *m = g_builtinMethodRecv[0] ? g_builtinMethodRecv : "m";
            const char *comma = strchr(recvType, ',');
            char vt[32] = "Int";
            if (comma) {
                const char *b = comma + 1;
                while (*b == ' ') b++;
                size_t bl = strlen(b);
                if (bl > 1 && bl < sizeof(vt)) snprintf(vt, sizeof(vt), "%.*s", (int)bl - 1, b);
            }
            const char *f = strcmp(vt, "Int") == 0 ? "count" : "value";
            snprintf(sortBuf, sizeof(sortBuf),
                     "a map's entries sort as records: declare `type Entry { key: Text; %s: %s; }`, fill "
                     "`let es: Entry[] = [];` with `loop k in %s { es = es + [new Entry { key: k, %s: %s[k] }]; }`, "
                     "then `sorted_by_desc(es, \"%s\")`; for ties in key order, sort by \"key\" first, as the sort "
                     "is stable", f, vt, m, f, m, f);
            hint = sortBuf;
        }
    }
    /* Swift's `lines.count`, a property: the size, not `count(xs, v)` (a
     * walk-ahead of a model tester's Swift habits). */
    if (!isCall && strcasecmp(method, "count") == 0 && !aetherTypeNameIsMap(recvType))
        hint = aetherTypeNameIsArray(recvType) ? "write `length(xs)`" : "write `length(s)`";
    /* Swift's `if !orders.isEmpty {`: "write `length(orders) == 0`" read as
     * `!length(orders) == 0` once mended in place (a Swift walk ahead of a
     * model tester's round 831). */
    if (aetherTypeNameIsArray(recvType) && !aetherTypeNameIsMap(recvType) && strcasecmp(method, "isEmpty") == 0 &&
        g_builtinMethodRecv[0] && strlen(g_builtinMethodRecv) < 60) {
        char neg[80];
        snprintf(neg, sizeof(neg), "!%s.isEmpty", g_builtinMethodRecv);
        if (aetherSourceLineHas(p, line, neg))
            hint = "`!xs.isEmpty` is `length(xs) > 0`: write that in its place, the `!` left out";
    }
    /* C#'s `parts.Length`: the lower-case `.length` is allowed, this one was
     * "identifier 'Length' not in scope" (a walk-ahead of a model tester's C#
     * habits). */
    if (!isCall && strcmp(method, "Length") == 0 && !aetherTypeNameIsMap(recvType) &&
        (aetherTypeNameIsArray(recvType) || strcmp(recvType, "Text") == 0))
        hint = aetherTypeNameIsArray(recvType) ? "write `length(xs)`" : "write `length(s)`";
    /* Swift's `avgs.sorted { $0.avg > $1.avg || ($0.avg == $1.avg && $0.name <
     * $1.name) }` on a list of records was told `sorted(avgs)`, which compiles
     * and stops at run time, "sorted expects an Int[], Real[] or Text[]" (a
     * model tester's Swift series, walked ahead of round 603). The closure's
     * fields, as the stable two-step sort. */
    char recSortBuf[400];
    if (aetherTypeNameIsArray(recvType) && !aetherTypeNameIsMap(recvType) && g_builtinMethodRecv[0] &&
        !strchr(g_builtinMethodRecv, '.') && strlen(g_builtinMethodRecv) < 60) {
        char key[40];
        snprintf(key, sizeof(key), " %s ", method);
        for (char *k = key; *k; k++) *k = (char)tolower((unsigned char)*k);
        size_t rtl = strlen(recvType);
        char elem[64] = "";
        if (rtl > 2 && rtl - 2 < sizeof(elem)) snprintf(elem, sizeof(elem), "%.*s", (int)rtl - 2, recvType);
        bool record = elem[0] && !strchr(elem, '[') && strcmp(elem, "Int") != 0 && strcmp(elem, "Real") != 0 &&
                      strcmp(elem, "Text") != 0 && strcmp(elem, "Bool") != 0 && strcmp(elem, "String") != 0;
        if (record && strstr(" sorted sort sortedby sortedbydescending sortedwith sortby sort_by ", key)) {
            const char *s = p->lexer.source;
            for (int l = 1; s && l < line && *s; s++)
                if (*s == '\n') l++;
            /* The comparisons `$0.F op $1.F` (or `$1.F op $0.F`) with `<` or `>`. */
            char f1[40] = "", f2[40] = "";
            bool desc1 = false, desc2 = false;
            for (; s && *s && *s != '\n'; s++) {
                if (s[0] != '$' || (s[1] != '0' && s[1] != '1') || s[2] != '.') continue;
                const char *a0 = s + 3, *a1 = a0;
                while (isalnum((unsigned char)*a1) || *a1 == '_') a1++;
                const char *o = a1;
                while (*o == ' ') o++;
                if ((*o != '<' && *o != '>') || o[1] == '=' || a1 == a0 || a1 - a0 >= 40) continue;
                const char *b = o + 1;
                while (*b == ' ') b++;
                if (b[0] != '$' || (b[1] != '0' && b[1] != '1') || b[1] == s[1] || b[2] != '.') continue;
                bool d = (*o == '>') == (s[1] == '0');
                if (!f1[0]) { snprintf(f1, sizeof(f1), "%.*s", (int)(a1 - a0), a0); desc1 = d; }
                else if (!f2[0] && (strlen(f1) != (size_t)(a1 - a0) || strncmp(f1, a0, (size_t)(a1 - a0)) != 0)) {
                    snprintf(f2, sizeof(f2), "%.*s", (int)(a1 - a0), a0);
                    desc2 = d;
                }
                s = b + 2;
            }
            const char *r = g_builtinMethodRecv;
            if (f1[0] && f2[0])
                snprintf(recSortBuf, sizeof(recSortBuf),
                         "there are no closures: a list of records sorts by a field, and the sort is stable, so sort "
                         "by the tie's field first: `%s(%s(%s, \"%s\"), \"%s\")`",
                         desc1 ? "sorted_by_desc" : "sorted_by", desc2 ? "sorted_by_desc" : "sorted_by", r, f2, f1);
            else if (f1[0])
                snprintf(recSortBuf, sizeof(recSortBuf),
                         "there are no closures: a list of records sorts by a field, `%s(%s, \"%s\")`",
                         desc1 ? "sorted_by_desc" : "sorted_by", r, f1);
            else
                snprintf(recSortBuf, sizeof(recSortBuf),
                         "there are no closures: a list of records sorts by a field, `sorted_by(%s, \"field\")`, or "
                         "`sorted_by_desc(%s, \"field\")` for the largest first; for ties, sort by the tie's field "
                         "first, as the sort is stable", r, r);
            hint = recSortBuf;
        }
    }
    /* Swift's `list.reduce(0, +)` is a sum; it was told to write a loop (a
     * model tester's Swift series, walked ahead of round 603). */
    if (isCall && aetherTypeNameIsArray(recvType) && strcasecmp(method, "reduce") == 0 &&
        (aetherSourceLineHas(p, line, "reduce(0, +)") || aetherSourceLineHas(p, line, "reduce(0.0, +)") ||
         aetherSourceLineHas(p, line, "reduce(0,+)")))
        hint = "write `sum(xs)`";
    /* Swift's `row.components(separatedBy: ",")`: told only that a `type`
     * declares methods (a model tester's Swift series, walked ahead of round
     * 603); `xs.joined(separator: ", ")` and `s.replacingOccurrences(of: a,
     * with: b)` the same way (walked ahead of round 607). */
    char compBuf[200];
    if (isCall && strcmp(recvType, "Text") == 0 && strcmp(method, "components") == 0)
        hint = aetherLabeledMethodHint(p, line, method, 1, "split", "s, sep", compBuf, sizeof(compBuf));
    else if (isCall && strcmp(recvType, "Text") == 0 && strcmp(method, "replacingOccurrences") == 0)
        hint = aetherLabeledMethodHint(p, line, method, 2, "replace", "s, old, new", compBuf, sizeof(compBuf));
    else if (isCall && aetherTypeNameIsArray(recvType) && strcmp(method, "joined") == 0)
        hint = aetherLabeledMethodHint(p, line, method, 1, "join", "xs, sep", compBuf, sizeof(compBuf));
    else if (isCall && strcmp(recvType, "Text") == 0 &&
             (strcmp(method, "hasPrefix") == 0 || strcmp(method, "startsWith") == 0))
        hint = aetherLabeledMethodHint(p, line, method, 1, "starts_with", "s, p", compBuf, sizeof(compBuf));
    else if (isCall && strcmp(recvType, "Text") == 0 &&
             (strcmp(method, "hasSuffix") == 0 || strcmp(method, "endsWith") == 0))
        hint = aetherLabeledMethodHint(p, line, method, 1, "ends_with", "s, p", compBuf, sizeof(compBuf));
    /* C++'s string and vector members (a model tester's C++ series, walked
     * ahead of round 630): `word.substr(1, 3)` was told `word[a..b]` though
     * the 3 is a length; `word.find("LL") != string::npos` `index_of(word,
     * x)` with no word on `npos`; `.c_str()`, `nums.pop_back()`,
     * `nums.back()`, `.front()` and `.at(0)` only that a `type` declares
     * methods. */
    char cppBuf[260];
    {
        char written[96], arg[40];
        bool rv = aetherSourceReceiver(p, line, method, written, sizeof(written)) && strlen(written) < 60;
        bool isText = strcmp(recvType, "Text") == 0, isList = aetherTypeNameIsArray(recvType);
        if (rv && isCall && isText && strcmp(method, "substr") == 0) {
            const char *ls = p->lexer.source;
            for (int l = 1; ls && l < line && *ls; ls++)
                if (*ls == '\n') l++;
            char pat[120];
            snprintf(pat, sizeof(pat), "%s.substr(", written);
            const char *q = ls ? strstr(ls, pat) : NULL;
            const char *nl = ls ? strchr(ls, '\n') : NULL;
            long a = -1, b = -1;
            if (q && (!nl || q < nl)) {
                q += strlen(pat);
                char *e;
                a = strtol(q, &e, 10);
                if (e == q) a = -1;
                else {
                    while (*e == ' ') e++;
                    if (*e == ',') {
                        char *e2;
                        b = strtol(e + 1, &e2, 10);
                        while (*e2 == ' ') e2++;
                        if (e2 == e + 1 || *e2 != ')') b = -1;
                    } else if (*e != ')') a = -1;
                }
            }
            /* the call as written, `r.substr(0, a)` or `r.substr(b + 1)`,
             * through the C++ rewriter: `r.substr(0, a)` was told "a slice
             * to the end", its length not a number (a C++ walk, 2026-12-06) */
            char callBuf[200] = "";
            bool twoArgs = false;
            if (q && (!nl || q < nl)) {
                const char *c0 = q - strlen(pat), *c1 = q;
                int dd = 0;
                for (; *c1 && *c1 != '\n'; c1++) {
                    if (*c1 == '(' || *c1 == '[') dd++;
                    else if (*c1 == ']') dd--;
                    else if (*c1 == ',' && dd == 0) twoArgs = true;
                    else if (*c1 == ')') { if (dd == 0) break; dd--; }
                }
                if (*c1 == ')' && c1 - c0 < (long)sizeof(callBuf) - 1) {
                    snprintf(callBuf, sizeof(callBuf), "%.*s", (int)(c1 + 1 - c0), c0);
                    aetherCppAlgoCalls(callBuf, sizeof(callBuf));
                    if (strstr(callBuf, ".substr(")) callBuf[0] = '\0';
                }
            }
            if (a >= 0 && b >= 0)
                snprintf(cppBuf, sizeof(cppBuf), "take a slice, `%s[%ld..%ld]`: C++'s second argument is a length, "
                         "and a slice ends before its second number", written, a, hintPlus(a, b));
            else if (callBuf[0] && twoArgs)
                snprintf(cppBuf, sizeof(cppBuf), "take a slice, `%s`: C++'s second argument is a length, and a slice "
                         "ends before its second number", callBuf);
            else if (a >= 0 && b < 0 && !twoArgs)
                snprintf(cppBuf, sizeof(cppBuf), "take a slice to the end, `%s[%ld..length(%s)]`", written, a, written);
            else if (callBuf[0])
                snprintf(cppBuf, sizeof(cppBuf), "take a slice to the end, `%s`", callBuf);
            else
                snprintf(cppBuf, sizeof(cppBuf), "take a slice, `%s[a..a + n]` for C++'s `substr(a, n)`: a slice ends "
                         "before its second number", written);
            hint = cppBuf;
        } else if (rv && isCall && isText && strcmp(method, "find") == 0 && aetherFindFromHint(p, line, written,
                                                                                                    cppBuf, sizeof(cppBuf))) {
            /* `r.find(":", a + 1)`, a start: it was told `index_of(r, x)`,
             * which finds the first `:` again (a C++ walk, 2026-12-06) */
            hint = cppBuf;
        } else if (rv && isCall && isText && strcmp(method, "find") == 0 && aetherSourceLineHas(p, line, "npos")) {
            char ib[200];
            aetherLabeledMethodHint(p, line, method, 1, "index_of", "s, x", ib, sizeof(ib));
            /* the argument as `index_of(word, "LL")` wrote it */
            char pre[120], what[60] = "x";
            snprintf(pre, sizeof(pre), "index_of(%s, ", written);
            const char *wa = strstr(ib, pre);
            const char *we = wa ? strstr(wa, ")`") : NULL;
            if (wa && we && we - (wa + strlen(pre)) > 0 && we - (wa + strlen(pre)) < (long)sizeof(what))
                snprintf(what, sizeof(what), "%.*s", (int)(we - (wa + strlen(pre))), wa + strlen(pre));
            snprintf(cppBuf, sizeof(cppBuf), "%s: -1 when absent, where C++ gives `string::npos`; for a yes or no, "
                     "`contains(%s, %s)`", ib, written, what);
            hint = cppBuf;
        } else if (rv && isCall && isText && (strcmp(method, "c_str") == 0 || strcmp(method, "data") == 0)) {
            snprintf(cppBuf, sizeof(cppBuf), "drop `.%s()`: a Text is passed as it is, `%s`", method, written);
            hint = cppBuf;
        } else if (rv && isCall && isList && strcmp(method, "pop_back") == 0) {
            snprintf(cppBuf, sizeof(cppBuf), "drop the last element with a slice, `%s = %s[0..length(%s) - 1];`",
                     written, written, written);
            hint = cppBuf;
        } else if (rv && isCall && isList &&
                   (strcmp(method, "pop_front") == 0 || strcmp(method, "popleft") == 0 || strcmp(method, "poll") == 0 ||
                    strcmp(method, "shift") == 0 || strcmp(method, "removeFirst") == 0)) {
            /* a queue's front, `q.pop_front()` (a C++ walk, 2026-12-06: "build
             * the new array with a loop") */
            snprintf(cppBuf, sizeof(cppBuf), "read `%s[0]` first if you need it, then drop it with a slice, `%s = "
                     "%s[1..];`", written, written, written);
            hint = cppBuf;
        } else if (rv && isCall && isList && strcmp(method, "pop") == 0 && aetherSourceLineHas(p, line, ".pop()")) {
            /* C++'s `q.pop()` on a queue drops the first, on a stack the
             * last; Python's `xs.pop()` the last (a C++ walk, 2026-12-06) */
            snprintf(cppBuf, sizeof(cppBuf), "drop the first with a slice, `%s = %s[1..];` (a queue's `pop`), or the "
                     "last, `%s = %s[0..length(%s) - 1];` (a stack's); read the element first if you need it", written,
                     written, written, written, written);
            hint = cppBuf;
        } else if (rv && isCall && isList && strcmp(method, "slice") == 0 &&
                   aetherSourceTwoArgs(p, line, written, method, arg, sizeof(arg), cppBuf, sizeof(cppBuf)) &&
                   strlen(cppBuf) < 40) {
            /* TypeScript's `entries.slice(0, 3)` stops at the end; a slice
             * past it stops the program (ARR-003) (a model tester's
             * TypeScript series, walked ahead of round 696) */
            char hi[40];
            snprintf(hi, sizeof(hi), "%s", cppBuf);
            snprintf(cppBuf, sizeof(cppBuf), "take a slice, `%s[%s..min(%s, length(%s))]`: a slice past the end "
                     "stops the program, where `slice` stops at the end", written, arg, hi, written);
            hint = cppBuf;
        } else if (rv && isCall && aetherTypeNameIsMap(recvType) &&
                   (strcmp(method, "set") == 0 || strcmp(method, "put") == 0) &&
                   aetherSourceTwoArgs(p, line, written, method, arg, sizeof(arg), cppBuf, sizeof(cppBuf))) {
            /* `revenue.set(o.item, cur + o.qty * o.price);` was told `m[k] = v;`
             * (a model tester's TypeScript series, walked ahead of round 696) */
            char val[120];
            snprintf(val, sizeof(val), "%s", cppBuf);
            snprintf(cppBuf, sizeof(cppBuf), "write `%s[%s] = %s;` (it inserts or replaces)", written, arg, val);
            hint = cppBuf;
        } else if (rv && isCall && aetherTypeNameIsMap(recvType) && strcmp(method, "get") == 0 &&
                   aetherSourceCallArg(p, line, method, arg, sizeof(arg))) {
            /* TypeScript's `revenue.get(o.item) ?? 0`: the default as written
             * (a model tester's TypeScript series, walked ahead of round 696) */
            const char *ls = p->lexer.source;
            for (int l = 1; ls && l < line && *ls; ls++)
                if (*ls == '\n') l++;
            char pat[120], dflt[40] = "";
            bool rustDflt = false;
            snprintf(pat, sizeof(pat), "%s.get(", written);
            const char *q = ls ? strstr(ls, pat) : NULL;
            const char *nl = ls ? strchr(ls, '\n') : NULL;
            if (q && (!nl || q < nl)) q = strchr(q + strlen(pat), ')');
            else q = NULL;
            if (q) {
                q++;
                while (*q == ' ') q++;
                if (q[0] == '?' && q[1] == '?') {
                    const char *d0 = q + 2, *d1;
                    while (*d0 == ' ') d0++;
                    for (d1 = d0; *d1 && *d1 != ';' && *d1 != '\n' && *d1 != ')' && *d1 != ','; d1++) {}
                    while (d1 > d0 && d1[-1] == ' ') d1--;
                    if (d1 > d0 && d1 - d0 < (long)sizeof(dflt)) snprintf(dflt, sizeof(dflt), "%.*s", (int)(d1 - d0), d0);
                }
                /* Rust's `counts.get(lvl).unwrap_or(&0)` (a model tester's
                 * Rust series, walked ahead of round 1131) */
                if (!strncmp(q, ".copied()", 9) || !strncmp(q, ".cloned()", 9)) q += 9;
                if (!strncmp(q, ".unwrap_or(", 11)) {
                    const char *d0 = q + 11, *d1;
                    while (*d0 == ' ' || *d0 == '&') d0++;
                    for (d1 = d0; *d1 && *d1 != '\n' && *d1 != ')' && *d1 != '(' && *d1 != ','; d1++) {}
                    if (*d1 == ')' && d1 > d0 && d1 - d0 < (long)sizeof(dflt)) {
                        snprintf(dflt, sizeof(dflt), "%.*s", (int)(d1 - d0), d0);
                        rustDflt = true;
                    }
                }
            }
            const char *ka = arg;
            while (rustDflt && *ka == '&') ka++;
            if (rustDflt)
                snprintf(cppBuf, sizeof(cppBuf), "write `get(%s, %s, %s)`: the default comes third, for "
                         "`.unwrap_or(%s)`", written, ka, dflt, dflt);
            else if (dflt[0])
                snprintf(cppBuf, sizeof(cppBuf), "write `get(%s, %s, %s)`: the default comes third, for `?? %s`",
                         written, arg, dflt, dflt);
            else
                snprintf(cppBuf, sizeof(cppBuf), "write `get(%s, %s, default)`, or `%s[%s]` when the key is surely "
                         "there", written, arg, written, arg);
            hint = cppBuf;
        } else if (rv && isCall && (isList || isText) && strcmp(method, "back") == 0) {
            snprintf(cppBuf, sizeof(cppBuf), "write `%s[length(%s) - 1]`", written, written);
            hint = cppBuf;
        } else if (rv && isCall && isList && strcmp(method, "insert") == 0) {
            /* `nums.insert(nums.begin(), 0);` was told to build the array
             * with a loop (a C++ walk, 2026-12-06) */
            const char *ls = p->lexer.source;
            for (int l = 1; ls && l < line && *ls; ls++)
                if (*ls == '\n') l++;
            char pat[120];
            snprintf(pat, sizeof(pat), "%s.insert(%s.", written, written);
            const char *q = ls ? strstr(ls, pat) : NULL;
            const char *nl = ls ? strchr(ls, '\n') : NULL;
            hint = NULL;
            if (q && (!nl || q < nl)) {
                const char *w = q + strlen(pat);
                bool atBegin = strncmp(w, "begin()", 7) == 0, atEnd = strncmp(w, "end()", 5) == 0;
                const char *r = w + (atBegin ? 7 : atEnd ? 5 : 0);
                const char *k0 = NULL, *k1 = NULL;
                while (*r == ' ') r++;
                if (atBegin && *r == '+') {
                    k0 = r + 1;
                    while (*k0 == ' ') k0++;
                    k1 = k0;
                    while (*k1 && *k1 != ',' && *k1 != '\n' && *k1 != ')') k1++;
                    r = k1;
                    while (k1 > k0 && k1[-1] == ' ') k1--;
                }
                if ((atBegin || atEnd) && *r == ',') {
                    const char *v0 = r + 1, *v1;
                    while (*v0 == ' ') v0++;
                    int dd = 0;
                    for (v1 = v0; *v1 && *v1 != '\n'; v1++) {
                        if (*v1 == '(' || *v1 == '[') dd++;
                        else if (*v1 == ']') dd--;
                        else if (*v1 == ')') { if (dd == 0) break; dd--; }
                        else if (*v1 == ',' && dd == 0) break;
                    }
                    int vl = (int)(v1 - v0);
                    if (*v1 == ')' && vl > 0 && vl < 60) {
                        if (atEnd)
                            snprintf(cppBuf, sizeof(cppBuf), "write `%s = %s + [%.*s];`", written, written, vl, v0);
                        else if (k0 && k1 > k0 && k1 - k0 < 30)
                            snprintf(cppBuf, sizeof(cppBuf), "write `%s = %s[..%.*s] + [%.*s] + %s[%.*s..];`", written,
                                     written, (int)(k1 - k0), k0, vl, v0, written, (int)(k1 - k0), k0);
                        else
                            snprintf(cppBuf, sizeof(cppBuf), "write `%s = [%.*s] + %s;`", written, vl, v0, written);
                        hint = cppBuf;
                    }
                }
            }
            /* a set's `lens.insert(x);`, one argument: it adds the value (a
             * C++ walk, 2026-12-06: "build the new array with a loop") */
            char ipat[120];
            snprintf(ipat, sizeof(ipat), "%s.insert(", written);
            const char *iq = !hint && ls ? strstr(ls, ipat) : NULL;
            if (iq && (!nl || iq < nl)) {
                const char *v0 = iq + strlen(ipat), *v1;
                int dd = 0;
                bool two = false;
                for (v1 = v0; *v1 && *v1 != '\n'; v1++) {
                    if (*v1 == '"') { for (v1++; *v1 && *v1 != '"' && *v1 != '\n'; v1++) if (*v1 == '\\' && v1[1]) v1++; continue; }
                    if (*v1 == '(' || *v1 == '[') dd++;
                    else if (*v1 == ']') dd--;
                    else if (*v1 == ')') { if (dd == 0) break; dd--; }
                    else if (*v1 == ',' && dd == 0) two = true;
                }
                int vl = (int)(v1 - v0);
                if (*v1 == ')' && !two && vl > 0 && vl < 80) {
                    snprintf(cppBuf, sizeof(cppBuf), "a set's `insert` adds one: `%s = %s + [%.*s];`, and `%s = "
                             "unique(sorted(%s));` once they are in, for C++'s order with one of each", written, written,
                             vl, v0, written, written);
                    hint = cppBuf;
                }
            }
            if (!hint) hint = foreignMethodHint(recvType, method, buf, sizeof(buf));
        } else if (rv && isCall && (isList || isText) && strcmp(method, "front") == 0) {
            snprintf(cppBuf, sizeof(cppBuf), "write `%s[0]`", written);
            hint = cppBuf;
        } else if (rv && isCall && strcmp(method, "clear") == 0 &&
                   (isList || isText || aetherTypeNameIsMap(recvType))) {
            /* `word.clear();`, `xs.clear();`, `m.clear();` */
            snprintf(cppBuf, sizeof(cppBuf), "write `%s = %s;`", written,
                     isText ? "\"\"" : isList ? "[]" : "{}");
            hint = cppBuf;
        } else if (rv && isCall && (isList || isText) && strcmp(method, "at") == 0 &&
                   aetherSourceCallArg(p, line, method, arg, sizeof(arg))) {
            snprintf(cppBuf, sizeof(cppBuf), "write `%s[%s]`", written, arg);
            hint = cppBuf;
        }
    }
    /* Swift's and Python's `xs.sort()` as a statement sorts in place; the
     * hint `sorted(xs)` alone threw the result away (a model tester's Swift
     * series, walked ahead of round 611). */
    char sortStmtBuf[200];
    if (aetherTypeNameIsArray(recvType) && isCall && (strcmp(method, "sort") == 0 || strcmp(method, "reverse") == 0)) {
        const char *ls = p->lexer.source;
        for (int l = 1; ls && l < line && *ls; ls++)
            if (*ls == '\n') l++;
        while (ls && (*ls == ' ' || *ls == '\t')) ls++;
        char written[96];
        if (ls && aetherSourceReceiver(p, line, method, written, sizeof(written)) && strlen(written) < 60) {
            size_t wl = strlen(written), ml = strlen(method);
            const char *e = ls + wl + 1 + ml;
            if (strncmp(ls, written, wl) == 0 && ls[wl] == '.' && strncmp(ls + wl + 1, method, ml) == 0 &&
                strncmp(e, "()", 2) == 0) {
                e += 2;
                while (*e == ' ' || *e == ';' || *e == '\r') e++;
                if (*e == '\n' || *e == '\0') {
                    bool sortIt = strcmp(method, "sort") == 0;
                    snprintf(sortStmtBuf, sizeof(sortStmtBuf), "Aether sorts nothing in place: write `%s = %s(%s);`%s",
                             written, sortIt ? "sorted" : "reversed", written,
                             sortIt ? " (or `sorted_desc`, largest first)" : "");
                    hint = sortStmtBuf;
                }
            }
        }
    }
    /* Swift's `words.max(by: { $0.count < $1.count })`, the longest, was told
     * `max_of(words)`, the last in order (a model tester's Swift series,
     * walked ahead of round 611). */
    char bestBuf[320];
    bestBuf[0] = '\0';
    if (aetherTypeNameIsArray(recvType) && (strcmp(method, "max") == 0 || strcmp(method, "min") == 0) &&
        (aetherSourceLineHas(p, line, "(by:") || aetherSourceLineHas(p, line, "$0"))) {
        const char *src = p->lexer.source, *ls = src;
        for (int l = 1; ls && l < line && *ls; ls++)
            if (*ls == '\n') l++;
        const char *k0 = ls ? strstr(ls, "$0.") : NULL;
        const char *nl = ls ? strchr(ls, '\n') : NULL;
        char key[48] = "";
        if (k0 && (!nl || k0 < nl)) {
            k0 += 3;
            const char *k1 = k0;
            while (isalnum((unsigned char)*k1) || *k1 == '_') k1++;
            if (k1 - k0 > 0 && k1 - k0 < 30) snprintf(key, sizeof(key), "%.*s", (int)(k1 - k0), k0);
        }
        char written[96];
        const char *rv = g_builtinMethodRecv[0] ? g_builtinMethodRecv : "xs";
        if (aetherSourceReceiver(p, line, method, written, sizeof(written)) && strlen(written) < 40) rv = written;
        bool big = strcmp(method, "max") == 0;
        char kb[80], kx[80];
        if (strcmp(key, "count") == 0 || strcmp(key, "length") == 0) {
            snprintf(kx, sizeof(kx), "length(x)");
            snprintf(kb, sizeof(kb), "length(best)");
        } else if (key[0]) {
            snprintf(kx, sizeof(kx), "x.%s", key);
            snprintf(kb, sizeof(kb), "best.%s", key);
        } else {
            snprintf(kx, sizeof(kx), "key(x)");
            snprintf(kb, sizeof(kb), "key(best)");
        }
        snprintf(bestBuf, sizeof(bestBuf), "there are no closures, and `%s_of` compares the values themselves: keep "
                 "the best in a loop, `let best = %s[0]; loop x in %s { if %s %s %s { best = x; } }`",
                 method, rv, rv, kx, big ? ">" : "<", kb);
        hint = bestBuf;
    }
    /* Swift's `scores.max() ?? 0`: `max_of` on an empty list stops the
     * program, and the `??` failed next (a Swift walk ahead of round 624). */
    char mxBuf[240];
    if (isCall && g_builtinMethodRecv[0] && aetherTypeNameIsArray(recvType) &&
        (strcmp(method, "max") == 0 || strcmp(method, "min") == 0) && !bestBuf[0]) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        char pat[16];
        snprintf(pat, sizeof(pat), ".%s()", method);
        const char *nl = s ? strchr(s, '\n') : NULL;
        const char *at = s ? strstr(s, pat) : NULL;
        if (at && (!nl || at < nl)) {
            const char *q = at + strlen(pat);
            while (*q == ' ') q++;
            if (q[0] == '?' && q[1] == '?') {
                q += 2;
                while (*q == ' ') q++;
                const char *d1 = q;
                while (*d1 && *d1 != '\n' && *d1 != ';' && *d1 != ')' && *d1 != ',') d1++;
                while (d1 > q && (d1[-1] == ' ' || d1[-1] == '\r')) d1--;
                char written[96];
                const char *rv = g_builtinMethodRecv;
                if (aetherSourceReceiver(p, line, method, written, sizeof(written)) && strlen(written) < 40) rv = written;
                if (d1 > q && d1 - q < 30) {
                    snprintf(mxBuf, sizeof(mxBuf), "`%s_of` stops the program on an empty list, so test it first: "
                             "`if length(%s) > 0 { %s_of(%s) } else { %.*s }`", method, rv, method, rv, (int)(d1 - q), q);
                    hint = mxBuf;
                }
            }
        }
    }
    /* `avgs.append(StudentAvg(name: name, avg: avg))`: the call's own value,
     * and Swift's `append(contentsOf: ys)` a list (a model tester's Swift
     * series, walked ahead of round 610). */
    char appBuf[240];
    appBuf[0] = '\0';
    if (isCall && aetherTypeNameIsArray(recvType) &&
        (strcmp(method, "append") == 0 || strcmp(method, "push") == 0 || strcmp(method, "add") == 0 ||
         strcmp(method, "push_back") == 0 || strcmp(method, "emplace_back") == 0)) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        size_t ml = strlen(method);
        for (; s && *s && *s != '\n'; s++) {
            if (*s != '.' || strncmp(s + 1, method, ml) != 0 || s[1 + ml] != '(') continue;
            const char *a = s + 2 + ml;
            while (*a == ' ') a++;
            bool list = strncmp(a, "contentsOf:", 11) == 0;
            if (list) { a += 11; while (*a == ' ') a++; }
            const char *e = a;
            int depth = 0;
            bool ok = true;
            for (; *e && *e != '\n'; e++) {
                if (*e == '"') { for (e++; *e && *e != '"' && *e != '\n'; e++) if (*e == '\\' && e[1]) e++; if (*e != '"') { ok = false; break; } continue; }
                if (*e == '(' || *e == '[' || *e == '{') depth++;
                else if ((*e == ')' || *e == ']' || *e == '}') && depth > 0) depth--;
                else if (*e == ')' && depth == 0) break;
                /* `items.emplace_back("pen", 10, 1.5)`: the record's
                 * values, all of them (a C++ walk, 2026-12-06) */
                else if (*e == ',' && depth == 0 && strcmp(method, "emplace_back") != 0) break;
            }
            char written[96];
            const char *rv = g_builtinMethodRecv[0] ? g_builtinMethodRecv : NULL;
            if (aetherSourceReceiver(p, line, method, written, sizeof(written)) && strlen(written) < 60) rv = written;
            if (ok && rv && *e == ')' && e > a && e - a < 90) {
                /* `StudentAvg(name: name, avg: avg)` for the list's own record
                 * type is a Swift initializer: `new StudentAvg { name: name,
                 * avg: avg }`; the hint carried the call, which fails next (a
                 * walk ahead of round 614). */
                char val[160];
                snprintf(val, sizeof(val), "%.*s", (int)(e - a), a);
                /* `Account(tok.substr(0, comma), stoi(...))`: the values in
                 * Aether's words (a C++ walk, 2026-12-06) */
                aetherCppAlgoCalls(val, sizeof(val));
                size_t rl = strlen(recvType);
                size_t tl = 0;
                while (isalnum((unsigned char)val[tl]) || val[tl] == '_') tl++;
                if (!list && rl > 2 && tl == rl - 2 && strncmp(val, recvType, tl) == 0 && val[tl] == '(' &&
                    val[strlen(val) - 1] == ')') {
                    const char *in = val + tl + 1;
                    while (*in == ' ') in++;
                    const char *lab = in;
                    while (isalnum((unsigned char)*lab) || *lab == '_') lab++;
                    if (lab > in && *lab == ':') {
                        char rec[160];
                        snprintf(rec, sizeof(rec), "new %.*s { %.*s }", (int)tl, val, (int)(strlen(in) - 1), in);
                        snprintf(val, sizeof(val), "%s", rec);
                    }
                }
                /* C++'s `temps[city].push_back(t)` on a map of lists: the
                 * hint wrote a hidden name, `__aether_mr_1` (a model tester's
                 * C++ series, walked ahead of round 626); `[]` makes a missing
                 * key, which Aether's `m[k]` does not. */
                const char *mb = strchr(rv, '[');
                size_t rvl = strlen(rv);
                const char *mt = NULL;
                if (mb && mb > rv && rvl > 2 && rv[rvl - 1] == ']' && p->bindings)
                    mt = bindingTableGet(p->bindings, rv, (size_t)(mb - rv));
                if (mt && strncmp(mt, "Map[", 4) == 0 && !list)
                    snprintf(appBuf, sizeof(appBuf), "append with `%s = get(%.*s, %.*s, []) + [%s];`: a missing key "
                             "starts as `[]`", rv, (int)(mb - rv), rv, (int)(rvl - (size_t)(mb - rv) - 2), mb + 1, val);
                else if (list)
                    snprintf(appBuf, sizeof(appBuf), "append a list with `%s = %s + %.*s;`", rv, rv, (int)(e - a), a);
                else {
                    /* C++'s `rows.push_back({w, c})` on a list of records: the
                     * hint wrote `[{w, c}]`, which does not parse (a C++ walk,
                     * 2026-12-06) */
                    char made[300];
                    /* and `accounts.push_back(Account("ann", 100.0))`, a C++
                     * constructor's values in the fields' order */
                    size_t vl = strlen(val);
                    bool ctor = !list && rl > 2 && tl == rl - 2 && strncmp(val, recvType, tl) == 0 &&
                                val[tl] == '(' && vl > tl + 2 && val[vl - 1] == ')';
                    bool emplace = !list && strcmp(method, "emplace_back") == 0 && val[0] != '{' && !ctor;
                    if ((val[0] == '{' || ctor || emplace) && rl > 2 && rl < 60 && strcmp(recvType + rl - 2, "[]") == 0 &&
                        !strchr(recvType, ',')) {
                        char base[64], wrapped[200];
                        snprintf(base, sizeof(base), "%.*s", (int)(rl - 2), recvType);
                        if (ctor) snprintf(wrapped, sizeof(wrapped), "[{%.*s}]", (int)(vl - tl - 2), val + tl + 1);
                        else if (emplace) snprintf(wrapped, sizeof(wrapped), "[{%s}]", val);
                        else snprintf(wrapped, sizeof(wrapped), "[%s]", val);
                        if (!strchr(base, '[') && aetherRecordListLiteral(base, wrapped, made, sizeof(made)) &&
                            made[0] == '[') {
                            snprintf(appBuf, sizeof(appBuf), "append with `%s = %s + %s;`: a record is made with "
                                     "`new`, its fields named", rv, rv, made);
                            hint = appBuf;
                            break;
                        }
                    }
                    snprintf(appBuf, sizeof(appBuf), "append with `%s = %s + [%s];`", rv, rv, val);
                }
                hint = appBuf;
            }
            break;
        }
    }
    /* Ruby's `top.first(3)` takes three; it was told `xs[0]` (a walk-ahead of
     * a model tester's habits, Ruby's). */
    if (isCall && aetherTypeNameIsArray(recvType) &&
        (strcasecmp(method, "first") == 0 || strcasecmp(method, "last") == 0)) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        char pat[16];
        snprintf(pat, sizeof(pat), ".%s(", method);
        for (; s && *s && *s != '\n'; s++) {
            if (strncmp(s, pat, strlen(pat)) != 0) continue;
            const char *a = s + strlen(pat);
            while (*a == ' ') a++;
            if (*a && *a != ')')
                hint = tolower((unsigned char)method[0]) == 'f'
                           ? "take the first ones with a slice, `xs[0..min(n, length(xs))]`: a slice's end must not "
                             "pass the length"
                           : "take the last ones with a slice, `xs[max(0, length(xs) - n)..length(xs)]`";
            break;
        }
    }
    /* `top.take(3)`, `sorted_by_desc(es, "count").take(3)`: the slice with the
     * count written, and a call's list named first (a model tester's round
     * 534 put `.take(3)` on a call and was told `xs[0..min(n, length(xs))]`). */
    char sliceBuf[400];
    if (isCall && aetherTypeNameIsArray(recvType)) {
        char key[40], arg[40] = "", written[96] = "";
        snprintf(key, sizeof(key), " %s ", method);
        for (char *k = key; *k; k++) *k = (char)tolower((unsigned char)*k);
        int kind = strstr(" take limit prefix first ", key) ? 1
                   : strstr(" takelast suffix last ", key) ? 2
                   : strstr(" drop skip dropfirst ", key) ? 3 : 0;
        /* Swift's `words.dropFirst()` leaves out one (walked ahead of round 611) */
        bool dropOne = kind == 3 && !aetherSourceCallArg(p, line, method, arg, sizeof(arg)) &&
                       aetherSourceLineHas(p, line, ".dropFirst()");
        if (dropOne) snprintf(arg, sizeof(arg), "1");
        if (kind && (dropOne || aetherSourceCallArg(p, line, method, arg, sizeof(arg)))) {
            bool callRecv = aetherSourceReceiver(p, line, method, written, sizeof(written)) && strchr(written, '(');
            const char *nm = callRecv ? "all" : (g_builtinMethodRecv[0] ? g_builtinMethodRecv : "xs");
            char slice[200];
            if (kind == 1) snprintf(slice, sizeof(slice), "%s[0..min(%s, length(%s))]", nm, arg, nm);
            else if (kind == 2) snprintf(slice, sizeof(slice), "%s[max(0, length(%s) - %s)..length(%s)]", nm, nm, arg, nm);
            else snprintf(slice, sizeof(slice), "%s[min(%s, length(%s))..length(%s)]", nm, arg, nm, nm);
            const char *what = kind == 1 ? "take the first ones with a slice" : kind == 2 ? "take the last ones with a slice"
                                                                                  : "leave out the first ones with a slice";
            if (callRecv)
                snprintf(sliceBuf, sizeof(sliceBuf), "%s of the list, named first: `let all = %s;`, then `%s`; a slice's "
                         "end must not pass the length", what, written, slice);
            else
                snprintf(sliceBuf, sizeof(sliceBuf), "%s, `%s`: a slice's end must not pass the length", what, slice);
            hint = sliceBuf;
        }
    }
    /* Ruby's blocks, `lines.each do |line|` and `counts.each { |w, c| ... }`:
     * the loop in the block's own names (a walk-ahead of a model tester's
     * habits, Ruby's). */
    char blockBuf[320];
    {
        char a[40], b[40], key[40], written[96];
        const char *r = g_builtinMethodRecv;
        /* A receiver that is not a plain name came as a placeholder, `xs`. */
        if (r[0] && !strchr(r, '.') && aetherSourceReceiver(p, line, method, written, sizeof(written)) &&
            strcmp(written, r) != 0 && strlen(written) < 60)
            r = written;
        snprintf(key, sizeof(key), " %s ", method);
        for (char *k = key; *k; k++) *k = (char)tolower((unsigned char)*k);
        if (r[0] && strlen(r) < 60 && aetherBlockParams(p, line, a, sizeof(a), b, sizeof(b))) {
            bool isMap = aetherTypeNameIsMap(recvType), isArr = aetherTypeNameIsArray(recvType);
            if (isMap && strstr(" each each_pair ", key)) {
                if (b[0])
                    snprintf(blockBuf, sizeof(blockBuf), "loop over the keys: `loop %s in %s { let %s = %s[%s]; ... }`",
                             a, r, b, r, a);
                else
                    snprintf(blockBuf, sizeof(blockBuf), "loop over the keys: `loop %s in %s { ... %s[%s] ... }`", a, r, r, a);
                hint = blockBuf;
            } else if (isArr && strstr(" each ", key) && b[0] &&
                       aetherRecordLoopHintFor(recvType, r, a, b, blockBuf, sizeof(blockBuf))) {
                size_t bl = strlen(blockBuf);
                if (bl && blockBuf[bl - 1] == '.') blockBuf[bl - 1] = '\0';
                hint = blockBuf;
            } else if (isArr && strstr(" each_with_index ", key) && b[0]) {
                snprintf(blockBuf, sizeof(blockBuf), "there are no closures: write `loop %s in 0..length(%s) { let %s = %s[%s]; ... }`",
                         b, r, a, r, b);
                hint = blockBuf;
            } else if (isArr && !b[0] && strstr(" each map filter select reject collect foreach ", key)) {
                snprintf(blockBuf, sizeof(blockBuf), "there are no closures: write `loop %s in %s { ... }`", a, r);
                hint = blockBuf;
            } else if (strcmp(recvType, "Int") == 0 && !b[0] && strstr(" times ", key)) {
                snprintf(blockBuf, sizeof(blockBuf), "write `loop %s in 0..%s { ... }`", a, r);
                hint = blockBuf;
            }
        }
    }
    /* Ruby's `counts.keys.sort.each do |w|`: told one method at a time, it took
     * three steps, each right (a model tester's rounds 555 to 557). The whole
     * chain, as the loop's list. */
    char chainBuf[320];
    if (g_builtinMethodRecv[0] && !strchr(g_builtinMethodRecv, '.')) {
        char a[40], b[40];
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        const char *ls = s;
        size_t rl = strlen(g_builtinMethodRecv);
        for (; s && *s && *s != '\n' && s - ls < 2000; s++) {
            if (strncmp(s, ".each", 5) != 0 || isalnum((unsigned char)s[5]) || s[5] == '_') continue;
            const char *c = s;
            while (c > ls && (isalnum((unsigned char)c[-1]) || c[-1] == '_' || c[-1] == '.')) c--;
            char list[200];
            bool isList = false;
            if ((size_t)(s - c) > rl && strncmp(c, g_builtinMethodRecv, rl) == 0 && c[rl] == '.' &&
                aetherBlockParams(p, line, a, sizeof(a), b, sizeof(b)) && !b[0] &&
                aetherRubyChainCalls(c, (int)(s - c), list, sizeof(list), &isList) && isList) {
                snprintf(chainBuf, sizeof(chainBuf), "there are no closures: write `loop %s in %s { ... }`", a, list);
                hint = chainBuf;
            }
            break;
        }
    }
    /* Swift's `words.map { $0.count }.reduce(0, +)` and `xs.filter { $0 > 70
     * }.count`: the whole chain as one loop, in the line's own words (a
     * model tester's Swift series, walked ahead of round 611). */
    char swChainBuf[400];
    if (g_builtinMethodRecv[0] && aetherTypeNameIsArray(recvType) &&
        (strcmp(method, "map") == 0 || strcmp(method, "filter") == 0)) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        const char *ls = s;
        char written[96];
        const char *rv = g_builtinMethodRecv;
        if (aetherSourceReceiver(p, line, method, written, sizeof(written)) && strlen(written) < 40) rv = written;
        size_t ml = strlen(method);
        for (; s && *s && *s != '\n'; s++) {
            if (*s != '.' || strncmp(s + 1, method, ml) != 0) continue;
            const char *b = s + 1 + ml;
            while (*b == ' ') b++;
            if (*b != '{') break;
            const char *b0 = b + 1, *b1 = b0;
            int d = 0;
            for (; *b1 && *b1 != '\n'; b1++) {
                if (*b1 == '{') d++;
                else if (*b1 == '}') { if (d == 0) break; d--; }
            }
            if (*b1 != '}') break;
            while (b0 < b1 && *b0 == ' ') b0++;
            const char *be = b1;
            while (be > b0 && be[-1] == ' ') be--;
            /* the body with `$0` as `x`, and `x.count` as `length(x)` */
            char body[160];
            size_t bu = 0;
            bool okBody = be > b0 && be - b0 < 100;
            for (const char *q = b0; okBody && q < be && bu + 12 < sizeof(body); ) {
                if (strncmp(q, "$0.count", 8) == 0 && !isalnum((unsigned char)q[8])) {
                    bu += (size_t)snprintf(body + bu, sizeof(body) - bu, "length(x)");
                    q += 8;
                } else if (q[0] == '$' && q[1] == '0') {
                    body[bu++] = 'x';
                    q += 2;
                } else if (q[0] == '$') {
                    okBody = false;
                } else {
                    body[bu++] = *q++;
                }
            }
            body[bu] = '\0';
            if (!okBody) break;
            const char *after = b1 + 1;
            /* `let total = ...` names the result */
            const char *nm0 = ls;
            while (*nm0 == ' ' || *nm0 == '\t') nm0++;
            char name[40] = "n";
            if (strncmp(nm0, "let ", 4) == 0 || strncmp(nm0, "var ", 4) == 0) {
                const char *n0 = nm0 + 4, *n1 = n0;
                while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
                const char *eq = n1;
                while (*eq == ' ') eq++;
                if (n1 > n0 && n1 - n0 < 30 && *eq == '=') snprintf(name, sizeof(name), "%.*s", (int)(n1 - n0), n0);
            }
            if (strcmp(method, "map") == 0 &&
                (strncmp(after, ".reduce(0, +)", 13) == 0 || strncmp(after, ".reduce(0,+)", 12) == 0)) {
                snprintf(swChainBuf, sizeof(swChainBuf), "there are no closures: add up in a loop, `let %s = 0; "
                         "loop x in %s { %s = %s + %s; }`", name, rv, name, name, body);
                hint = swChainBuf;
            } else if (strcmp(method, "filter") == 0 && strncmp(after, ".count", 6) == 0 &&
                       !isalnum((unsigned char)after[6])) {
                snprintf(swChainBuf, sizeof(swChainBuf), "there are no closures: count in a loop, `let %s = 0; "
                         "loop x in %s { if %s { %s = %s + 1; } }`", name, rv, body, name, name);
                hint = swChainBuf;
            } else if (strcmp(method, "map") == 0 && strcmp(body, "String(x)") == 0 &&
                       (strcmp(recvType, "Int[]") == 0 || strcmp(recvType, "Real[]") == 0)) {
                /* `nums.map { String($0) }.joined(separator: "-")`: the texts
                 * in a loop, then `join` (a Swift walk ahead of round 620) */
                const char *tn = strcmp(name, "n") != 0 ? name : "texts";
                const char *conv = strcmp(recvType, "Int[]") == 0 ? "int_to_text" : "real_to_text";
                char sep[48] = "";
                if (strncmp(after, ".joined(separator:", 18) == 0) {
                    const char *s0 = after + 18;
                    while (*s0 == ' ') s0++;
                    const char *s1 = s0;
                    if (*s1 == '"') {
                        for (s1++; *s1 && *s1 != '"' && *s1 != '\n'; s1++)
                            if (*s1 == '\\' && s1[1]) s1++;
                        if (*s1 == '"' && s1[1] == ')' && s1 - s0 < 40) snprintf(sep, sizeof(sep), "%.*s", (int)(s1 + 1 - s0), s0);
                    }
                }
                if (sep[0])
                    snprintf(swChainBuf, sizeof(swChainBuf), "there are no closures: build the texts in a loop, `let %s: "
                             "Text[] = []; loop x in %s { %s = %s + [%s(x)]; }`, then `join(%s, %s)`", tn, rv, tn, tn,
                             conv, tn, sep);
                else
                    snprintf(swChainBuf, sizeof(swChainBuf), "there are no closures: build the texts in a loop, `let %s: "
                             "Text[] = []; loop x in %s { %s = %s + [%s(x)]; }`", tn, rv, tn, tn, conv);
                hint = swChainBuf;
            } else if (strcmp(name, "n") != 0 && aetherSwiftMapFieldHint(p, method, recvType, rv, name, body, after,
                                                                         swChainBuf, sizeof(swChainBuf))) {
                hint = swChainBuf;
            } else if (strcmp(method, "filter") == 0 && *after != '.' && strcmp(name, "n") != 0) {
                /* `let short = words.filter { $0.count <= 4 }`: a new list */
                snprintf(swChainBuf, sizeof(swChainBuf), "there are no closures: build the list in a loop, `let %s: "
                         "%s = []; loop x in %s { if %s { %s = %s + [x]; } }`", name, recvType, rv, body, name, name);
                hint = swChainBuf;
            }
            break;
        }
    }
    /* Swift's key path, `let totals = items.map(\.total)`: the list in a
     * loop, a method called (a Swift walk ahead of round 624). */
    char kpBuf[320];
    if (g_builtinMethodRecv[0] && aetherTypeNameIsArray(recvType) && strcmp(method, "map") == 0 &&
        aetherSourceLineHas(p, line, ".map(\\.")) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        const char *ls = s;
        const char *nl = s ? strchr(s, '\n') : NULL;
        const char *k = s ? strstr(s, ".map(\\.") : NULL;
        if (k && (!nl || k < nl)) {
            const char *f0 = k + 7, *f1 = f0;
            while (isalnum((unsigned char)*f1) || *f1 == '_') f1++;
            int fl = (int)(f1 - f0);
            size_t rl = strlen(recvType);
            char ty[48] = "";
            bool call = false;
            if (fl > 0 && fl < 40 && *f1 == ')' && rl > 2 && rl < 60) {
                char key[128];
                snprintf(key, sizeof(key), "%.*s.%.*s", (int)(rl - 2), recvType, fl, f0);
                const char *ft = p->fieldTypes ? bindingTableGet(p->fieldTypes, key, strlen(key)) : NULL;
                if (ft && *ft && strlen(ft) < 40 && !strchr(ft, ' ')) {
                    snprintf(ty, sizeof(ty), "%s", ft);
                } else {
                    /* a method: its declared return type, `fn total() -> Real` */
                    char pat[64];
                    snprintf(pat, sizeof(pat), "fn %.*s(", fl, f0);
                    const char *m = strstr(p->lexer.source, pat);
                    const char *mnl = m ? strchr(m, '\n') : NULL;
                    const char *ar = m ? strstr(m, "->") : NULL;
                    if (ar && (!mnl || ar < mnl)) {
                        ar += 2;
                        while (*ar == ' ') ar++;
                        const char *ae = ar;
                        while (isalnum((unsigned char)*ae) || *ae == '_' || *ae == '[' || *ae == ']') ae++;
                        if (ae > ar && ae - ar < 40) { snprintf(ty, sizeof(ty), "%.*s", (int)(ae - ar), ar); call = true; }
                    }
                }
            }
            char written[96];
            const char *rv = g_builtinMethodRecv;
            if (aetherSourceReceiver(p, line, method, written, sizeof(written)) && strlen(written) < 40) rv = written;
            const char *nm0 = ls;
            while (*nm0 == ' ' || *nm0 == '\t') nm0++;
            char name[40] = "";
            if (strncmp(nm0, "let ", 4) == 0 || strncmp(nm0, "var ", 4) == 0) {
                const char *n0 = nm0 + 4, *n1 = n0;
                while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
                const char *eq = n1;
                while (*eq == ' ') eq++;
                if (n1 > n0 && n1 - n0 < 30 && *eq == '=') snprintf(name, sizeof(name), "%.*s", (int)(n1 - n0), n0);
            }
            if (ty[0] && name[0]) {
                snprintf(kpBuf, sizeof(kpBuf), "there are no closures or key paths: build the list in a loop, `let %s: "
                         "%s[] = []; loop x in %s { %s = %s + [x.%.*s%s]; }`", name, ty, rv, name, name, fl, f0,
                         call ? "()" : "");
                hint = kpBuf;
            }
        }
    }
    /* C++'s algorithms over `xs.begin(), xs.end()`: `sort(...)` with or
     * without a comparator, `reverse`, `count`, `find`, `accumulate`,
     * `min_element`, `max_element`; "has no method 'begin'" with "call a
     * function" (a model tester's C++ series, walked ahead of round 629). */
    char beBuf[320];
    /* `reverse(rev.begin(), rev.end());` on a Text was "only a `type`
     * declares methods" (a C++ walk, 2026-12-06): `rev = reversed(rev);` */
    if (strcmp(recvType, "Text") == 0 && strcmp(method, "begin") == 0 && p->lexer.source) {
        const char *s = p->lexer.source;
        for (int l = 1; l < line && *s; s++)
            if (*s == '\n') l++;
        const char *nl = strchr(s, '\n');
        const char *r = strstr(s, "reverse(");
        if (r && (!nl || r < nl) && (r == s || !(isalnum((unsigned char)r[-1]) || r[-1] == '_'))) {
            const char *x0 = r + 8;
            while (*x0 == ' ') x0++;
            const char *x1 = x0;
            while (isalnum((unsigned char)*x1) || *x1 == '_' || (*x1 == '.' && strncmp(x1, ".begin()", 8) != 0)) x1++;
            int xl = (int)(x1 - x0);
            if (xl > 0 && xl < 40 && strncmp(x1, ".begin()", 8) == 0) {
                snprintf(beBuf, sizeof(beBuf), "write `%.*s = reversed(%.*s);`", xl, x0, xl, x0);
                hint = beBuf;
            }
        }
        /* `transform(up.begin(), up.end(), up.begin(), ::toupper);` was "only
         * a `type` declares methods" (a C++ walk, 2026-12-06) */
        const char *tr = strstr(s, "transform(");
        if (tr && (!nl || tr < nl) && (tr == s || !(isalnum((unsigned char)tr[-1]) || tr[-1] == '_'))) {
            const char *x0 = tr + 10;
            while (*x0 == ' ') x0++;
            const char *x1 = x0;
            while (isalnum((unsigned char)*x1) || *x1 == '_' || (*x1 == '.' && strncmp(x1, ".begin()", 8) != 0)) x1++;
            int xl = (int)(x1 - x0);
            const char *up = strstr(x1, "toupper"), *lo = strstr(x1, "tolower");
            if (up && nl && up > nl) up = NULL;
            if (lo && nl && lo > nl) lo = NULL;
            if (xl > 0 && xl < 40 && strncmp(x1, ".begin()", 8) == 0 && (up || lo)) {
                snprintf(beBuf, sizeof(beBuf), "write `%.*s = %s(%.*s);`", xl, x0, up ? "upper" : "lower", xl, x0);
                hint = beBuf;
            }
        }
        /* `replace(s.begin(), s.end(), ',', ';');` and `count(s.begin(),
         * s.end(), ';')` were "only a `type` declares methods" (a C++ walk,
         * 2026-12-06): `s = replace(s, ",", ";");` and `count(s, ";")` */
        static const char *const kTextAlgo[] = {"replace(", "count("};
        for (int k = 0; k < 2 && hint != beBuf; k++) {
            const char *w = kTextAlgo[k];
            size_t wl = strlen(w);
            for (const char *r = strstr(s, w); r && (!nl || r < nl) && hint != beBuf; r = strstr(r + 1, w)) {
                if (r > s && (isalnum((unsigned char)r[-1]) || r[-1] == '_' || r[-1] == '.')) continue;
                const char *x0 = r + wl;
                while (*x0 == ' ') x0++;
                const char *x1 = x0;
                while (isalnum((unsigned char)*x1) || *x1 == '_') x1++;
                int xl = (int)(x1 - x0);
                if (xl <= 0 || xl >= 40 || strncmp(x1, ".begin()", 8) != 0) continue;
                const char *e = r + wl;
                int d = 0;
                for (; *e && (!nl || e < nl); e++) {
                    if (*e == '"' || *e == '\'') {
                        char qc = *e;
                        for (e++; *e && *e != qc && *e != '\n'; e++) if (*e == '\\' && e[1]) e++;
                        if (*e != qc) break;
                        continue;
                    }
                    if (*e == '(' || *e == '[') d++;
                    else if (*e == ']') d--;
                    else if (*e == ')') { if (d == 0) break; d--; }
                }
                if (*e != ')' || e - r >= 180) continue;
                char call[200];
                snprintf(call, sizeof(call), "%.*s", (int)(e + 1 - r), r);
                aetherCppAlgoCalls(call, sizeof(call)); /* ',' as ",", and count's iterators */
                if (k == 0) {
                    /* replace(X.begin(), X.end(), a, b) */
                    char pat[100];
                    snprintf(pat, sizeof(pat), "replace(%.*s.begin(), %.*s.end(), ", xl, x0, xl, x0);
                    if (strncmp(call, pat, strlen(pat)) != 0) continue;
                    snprintf(beBuf, sizeof(beBuf), "write `%.*s = replace(%.*s, %s;`: `replace` gives a new Text", xl,
                             x0, xl, x0, call + strlen(pat));
                } else {
                    if (strstr(call, ".begin()")) continue;
                    snprintf(beBuf, sizeof(beBuf), "write `%s`: `count` takes the Text itself", call);
                }
                hint = beBuf;
            }
        }
    }
    if (aetherTypeNameIsArray(recvType) && (strcmp(method, "begin") == 0 || strcmp(method, "end") == 0)) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        const char *nl = s ? strchr(s, '\n') : NULL;
        const char *b = s ? strstr(s, ".begin()") : NULL;
        if (b && (!nl || b < nl)) {
            const char *x1 = b, *x0 = b;
            while (x0 > s && (isalnum((unsigned char)x0[-1]) || x0[-1] == '_' || x0[-1] == '.')) x0--;
            const char *op = x0;
            while (op > s && op[-1] == ' ') op--;
            const char *f1 = op > s && op[-1] == '(' ? op - 1 : NULL;
            const char *f0 = f1;
            while (f0 && f0 > s && (isalnum((unsigned char)f0[-1]) || f0[-1] == '_')) f0--;
            int fl = f1 ? (int)(f1 - f0) : 0, xl = (int)(x1 - x0);
            /* the third argument, after `xs.end()` */
            const char *e = x1 + 8;
            while (*e == ' ' || *e == ',') e++;
            char endPat[64];
            snprintf(endPat, sizeof(endPat), "%.*s.end()", xl, x0);
            const char *third = NULL;
            if (strncmp(e, endPat, strlen(endPat)) == 0) {
                third = e + strlen(endPat);
                while (*third == ' ') third++;
                if (*third == ',') { third++; while (*third == ' ') third++; } else third = NULL;
            }
#define AE_F(w) (fl == (int)strlen(w) && strncmp(f0, w, (size_t)fl) == 0)
            if (xl > 0 && xl < 40 && fl > 0) {
                if (AE_F("sort") && third && (*third == '[' || isalpha((unsigned char)*third) || *third == '_')) {
                    /* `[](const auto& a, const auto& b) { return a.second > b.second; }`;
                     * over several lines, `if (a.score != b.score) return a.score >
                     * b.score; return a.name < b.name;`, two keys (a C++ walk,
                     * 2026-12-06: it was "only a `type` declares methods"). The
                     * body is read to its closing `}`. */
                    char field[40] = "", field2[40] = "";
                    bool desc = false, desc2 = false, many = false, byMethod = false;
                    char fnKey[32] = "";
                    const char *body = *third == '[' ? strchr(third, '{') : NULL;
                    /* `sort(items.begin(), items.end(), byTotal);`, a named
                     * comparator: its body, C++'s `bool byTotal(...) {` or an
                     * Aether `fn byTotal(...) -> Bool {` (a C++ walk,
                     * 2026-12-06: it was "only a `type` declares methods") */
                    if (*third != '[') {
                        const char *n1 = third;
                        while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
                        size_t cnl = (size_t)(n1 - third);
                        const char *src = p->lexer.source;
                        char cname[48];
                        snprintf(cname, sizeof(cname), "%.*s", cnl < 40 ? (int)cnl : 0, third);
                        for (const char *q = src; cnl > 0 && cnl < 40 && *n1 == ')' && q && !body;
                             q = strstr(q + 1, cname)) {
                            q = strstr(q, cname);
                            if (!q) break;
                            if (q[cnl] != '(' || (q > src && (isalnum((unsigned char)q[-1]) || q[-1] == '_'))) continue;
                            const char *w = q;
                            while (w > src && w[-1] == ' ') w--;
                            bool decl = (w - src >= 4 && strncmp(w - 4, "bool", 4) == 0) ||
                                        (w - src >= 2 && strncmp(w - 2, "fn", 2) == 0);
                            const char *br = strchr(q, '{'), *sc = strchr(q, ';');
                            if (decl && br && (!sc || br < sc)) body = br;
                        }
                    }
                    int bd = 0;
                    const char *bodyEnd = NULL;
                    for (const char *q = body; q && *q && q - body < 900; q++) {
                        if (*q == '{') bd++;
                        else if (*q == '}' && --bd == 0) { bodyEnd = q; break; }
                    }
                    for (int kw = 0; kw < 2; kw++)
                    for (const char *r = body; bodyEnd && (r = strstr(r, kw ? "ret " : "return ")) != NULL && r < bodyEnd;
                         r += kw ? 4 : 7) {
                        if (r > body && (isalnum((unsigned char)r[-1]) || r[-1] == '_')) continue;
                        const char *q = r + (kw ? 4 : 7);
                        while (*q == ' ') q++;
                        const char *pa = q;
                        while (isalnum((unsigned char)*q) || *q == '_') q++;
                        /* `return lineTotal(x) > lineTotal(y);`, a function of
                         * each record (a C++ walk, 2026-12-06: "only a `type`
                         * declares methods") */
                        if (q > pa && q - pa < 30 && *q == '(' && !fnKey[0]) {
                            const char *a1 = q + 1;
                            while (isalnum((unsigned char)*a1) || *a1 == '_') a1++;
                            const char *c2 = a1;
                            if (*c2 == ')') {
                                c2++;
                                while (*c2 == ' ') c2++;
                                if ((*c2 == '>' || *c2 == '<') && c2[1] != '=') {
                                    const char *r2 = c2 + 1;
                                    while (*r2 == ' ') r2++;
                                    if (strncmp(r2, pa, (size_t)(q - pa)) == 0 && r2[q - pa] == '(') {
                                        snprintf(fnKey, sizeof(fnKey), "%.*s", (int)(q - pa), pa);
                                        desc = *c2 == '>';
                                        continue;
                                    }
                                }
                            }
                        }
                        if (q == pa || q - pa > 20 || *q != '.') { many = true; continue; }
                        const char *g0 = q + 1, *g1 = g0;
                        while (isalnum((unsigned char)*g1) || *g1 == '_') g1++;
                        const char *c = g1;
                        bool call = c[0] == '(' && c[1] == ')';
                        if (call) { c += 2; byMethod = true; }
                        while (*c == ' ') c++;
                        if (!((*c == '>' || *c == '<') && c[1] != '=' && g1 - g0 < 30)) { many = true; continue; }
                        const char *rest = c + 1;
                        while (*rest == ' ') rest++;
                        const char *pb = rest;
                        while (isalnum((unsigned char)*rest) || *rest == '_') rest++;
                        if (rest == pb || *rest != '.' || strncmp(rest + 1, g0, (size_t)(g1 - g0)) != 0) { many = true; continue; }
                        if (call && strncmp(rest + 1 + (g1 - g0), "()", 2) != 0) { many = true; continue; }
                        if (!field[0]) {
                            desc = *c == '>';
                            snprintf(field, sizeof(field), "%.*s", (int)(g1 - g0), g0);
                        } else if (!field2[0] && strncmp(field, g0, (size_t)(g1 - g0)) != 0) {
                            desc2 = *c == '>';
                            snprintf(field2, sizeof(field2), "%.*s", (int)(g1 - g0), g0);
                        } else if (strncmp(field, g0, (size_t)(g1 - g0)) != 0) {
                            many = true;
                        }
                    }
                    if (many) field[0] = field2[0] = '\0';
                    /* `.second` and `.first` of a pair turned record, in
                     * both keys (a C++ walk, 2026-12-06: the second key was
                     * left `"first"`, FIELD-002 once mended) */
                    size_t rl = strlen(recvType);
                    for (int fk = 0; fk < 2; fk++) {
                        char *fld = fk ? field2 : field;
                        if (!fld[0] || rl <= 2 || !p->fieldTypes) continue;
                        char key[128];
                        snprintf(key, sizeof(key), "%.*s.%s", (int)(rl - 2), recvType, fld);
                        if (!bindingTableGet(p->fieldTypes, key, strlen(key))) {
                            const char *alt = strcmp(fld, "second") == 0 ? "value" : strcmp(fld, "first") == 0 ? "key" : NULL;
                            snprintf(key, sizeof(key), "%.*s.%s", (int)(rl - 2), recvType, alt ? alt : "");
                            if (alt && bindingTableGet(p->fieldTypes, key, strlen(key))) snprintf(fld, 40, "%s", alt);
                        }
                    }
                    if (fnKey[0] && !field[0] && !many) {
                        snprintf(beBuf, sizeof(beBuf), "there are no lambdas, and a list of records sorts by a field: "
                                 "keep `%s(...)` of each record in a field, `sort_key: Real;`, set it on each, then `%.*s "
                                 "= %s(%.*s, \"sort_key\");`", fnKey, xl, x0, desc ? "sorted_by_desc" : "sorted_by", xl, x0);
                        hint = beBuf;
                    } else if (field[0] && byMethod && !field2[0]) {
                        /* `a.total() > b.total()`: a method, and `sorted_by`
                         * takes a field */
                        snprintf(beBuf, sizeof(beBuf), "there are no lambdas, and a list of records sorts by a field, not "
                                 "a method: keep `%s()` in a field, `sort_key: Real;`, set it on each record, then `%.*s "
                                 "= %s(%.*s, \"sort_key\");`", field, xl, x0, desc ? "sorted_by_desc" : "sorted_by", xl, x0);
                        hint = beBuf;
                    } else if (field[0] && field2[0]) {
                        /* the sorts are stable: the minor key first */
                        snprintf(beBuf, sizeof(beBuf), "there are no lambdas: sort by the second key first and then by "
                                 "the first, `%.*s = %s(%.*s, \"%s\"); %.*s = %s(%.*s, \"%s\");`: the sorts are stable, so "
                                 "equal `%s` values keep the `%s` order", xl, x0, desc2 ? "sorted_by_desc" : "sorted_by",
                                 xl, x0, field2, xl, x0, desc ? "sorted_by_desc" : "sorted_by", xl, x0, field, field,
                                 field2);
                        hint = beBuf;
                    } else if (field[0]) {
                        snprintf(beBuf, sizeof(beBuf), "there are no lambdas: a list of records sorts by a field, `%.*s "
                                 "= %s(%.*s, \"%s\");`, %s", xl, x0, desc ? "sorted_by_desc" : "sorted_by", xl, x0, field,
                                 desc ? "the largest first" : "the smallest first");
                        hint = beBuf;
                    }
                } else if (AE_F("sort") && !third) {
                    snprintf(beBuf, sizeof(beBuf), "write `%.*s = sorted(%.*s);` (`sorted_desc` for the largest first)",
                             xl, x0, xl, x0);
                    hint = beBuf;
                } else if (AE_F("unique") && !third) {
                    /* `nums.erase(unique(nums.begin(), nums.end()), nums.end());`
                     * (a C++ walk, 2026-12-06) */
                    snprintf(beBuf, sizeof(beBuf), "write `%.*s = unique(%.*s);`: it keeps each value's first "
                             "occurrence, sorted or not", xl, x0, xl, x0);
                    hint = beBuf;
                } else if (AE_F("reverse") && !third) {
                    snprintf(beBuf, sizeof(beBuf), "write `%.*s = reversed(%.*s);`", xl, x0, xl, x0);
                    hint = beBuf;
                } else if (AE_F("count") && third) {
                    const char *t1 = third;
                    while (*t1 && *t1 != ')' && *t1 != '\n') t1++;
                    if (t1 - third > 0 && t1 - third < 40) {
                        snprintf(beBuf, sizeof(beBuf), "count in a loop, `let n = 0; loop x in %.*s { if x == %.*s { "
                                 "n += 1; } }`", xl, x0, (int)(t1 - third), third);
                        hint = beBuf;
                    }
                } else if (AE_F("find") && third) {
                    const char *t1 = third;
                    while (*t1 && *t1 != ')' && *t1 != '\n') t1++;
                    if (t1 - third > 0 && t1 - third < 40) {
                        snprintf(beBuf, sizeof(beBuf), "write `index_of(%.*s, %.*s)`, -1 when it is not there", xl, x0,
                                 (int)(t1 - third), third);
                        hint = beBuf;
                    }
                } else if (AE_F("accumulate") && third && strstr(third, "[](") &&
                           (!strchr(third, '\n') || strstr(third, "[](") < strchr(third, '\n'))) {
                    /* a lambda that adds, `[](int s, const A& a) { return s +
                     * a.b; }`: not `sum` of the records (a C++ walk,
                     * 2026-12-06) */
                    snprintf(beBuf, sizeof(beBuf), "there are no lambdas: add in a loop, `let total = 0; loop a in %.*s "
                             "{ total = total + ...; }`", xl, x0);
                    hint = beBuf;
                } else if (AE_F("accumulate")) {
                    snprintf(beBuf, sizeof(beBuf), "write `sum(%.*s)`", xl, x0);
                    hint = beBuf;
                } else if ((AE_F("min_element") || AE_F("max_element")) && third) {
                    /* a comparator: the key is the records', not `max_of` */
                    snprintf(beBuf, sizeof(beBuf), "there are no lambdas: find the position of the %s in a loop, `let "
                             "best: Int = 0; loop i in 0..length(%.*s) { if ... { best = i; } }`, then `%.*s[best]`",
                             AE_F("min_element") ? "smallest" : "largest", xl, x0, xl, x0);
                    hint = beBuf;
                } else if (AE_F("min_element") || AE_F("max_element")) {
                    snprintf(beBuf, sizeof(beBuf), "write `%s(%.*s)`, which stops the program on an empty list",
                             AE_F("min_element") ? "min_of" : "max_of", xl, x0);
                    hint = beBuf;
                }
            }
#undef AE_F
        }
    }
    /* Swift's `counts.values.reduce(0, +)` (and `.values.sum()`): was told
     * `values(m)` alone, the add-up left to a second round (a Swift walk ahead
     * of round 627). */
    if (aetherTypeNameIsMap(recvType) && strcmp(method, "values") == 0 &&
        (aetherSourceLineHas(p, line, ".values.reduce(0, +)") || aetherSourceLineHas(p, line, ".values.reduce(0,+)") ||
         aetherSourceLineHas(p, line, ".values.sum()") || aetherSourceLineHas(p, line, ".values().sum()")))
        hint = "write `sum(values(m))`";
    /* Swift's `text.split(separator: ",").map(String.init)`: the values are
     * Text already (a Swift walk ahead of round 623; it was told the loop). */
    if (strcmp(recvType, "Text[]") == 0 && strcmp(method, "map") == 0 &&
        (aetherSourceLineHas(p, line, "map(String.init)") || aetherSourceLineHas(p, line, "map(String)") ||
         aetherSourceLineHas(p, line, "map { String($0) }") || aetherSourceLineHas(p, line, "map{String($0)}") ||
         aetherSourceLineHas(p, line, "map { it.toString() }") || aetherSourceLineHas(p, line, "map(str)")))
        hint = "the values are Text already: leave out the `.map(...)`; `split(s, sep)` gives a `Text[]`";
    /* Swift's `parts.compactMap { Int($0) }`, Kotlin's `mapNotNull {
     * it.toIntOrNull() }`: the numbers in a loop (a Swift walk ahead of round
     * 623; it was "missing operator or `=` between `compactMap` and `{`"). */
    char cmBuf[320];
    if (g_builtinMethodRecv[0] && strcmp(recvType, "Text[]") == 0 &&
        (strcmp(method, "compactMap") == 0 || strcmp(method, "mapNotNull") == 0)) {
        bool isInt = aetherSourceLineHas(p, line, "Int($0)") || aetherSourceLineHas(p, line, "toIntOrNull()");
        bool isReal = aetherSourceLineHas(p, line, "Double($0)") || aetherSourceLineHas(p, line, "toDoubleOrNull()");
        if (isInt || isReal) {
            const char *s = p->lexer.source;
            for (int l = 1; s && l < line && *s; s++)
                if (*s == '\n') l++;
            char written[96];
            const char *rv = g_builtinMethodRecv;
            if (aetherSourceReceiver(p, line, method, written, sizeof(written)) && strlen(written) < 40) rv = written;
            const char *nm0 = s;
            while (nm0 && (*nm0 == ' ' || *nm0 == '\t')) nm0++;
            char name[40] = "nums";
            if (nm0 && (strncmp(nm0, "let ", 4) == 0 || strncmp(nm0, "var ", 4) == 0 || strncmp(nm0, "val ", 4) == 0)) {
                const char *n0 = nm0 + 4, *n1 = n0;
                while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
                const char *eq = n1;
                while (*eq == ' ') eq++;
                if (n1 > n0 && n1 - n0 < 30 && (*eq == '=' || *eq == ':'))
                    snprintf(name, sizeof(name), "%.*s", (int)(n1 - n0), n0);
            }
            snprintf(cmBuf, sizeof(cmBuf), "there are no closures: keep the numbers in a loop, `let %s: %s = []; "
                     "loop x in %s { let (v, ok) = %s(x); if ok { %s = %s + [v]; } }`", name,
                     isInt ? "Int[]" : "Real[]", rv, isInt ? "try_parse_int" : "try_parse_real", name, name);
            hint = cmBuf;
        }
    }
    /* Swift's `let letters = "a1b2c3".filter { $0.isLetter }`: the kept
     * characters in a loop, Character's tests as Aether's `is_alpha(ch)` and
     * kin (a Swift walk ahead of round 626; it was the bare "write a loop"). */
    char tfBuf[320];
    if (strcmp(recvType, "Text") == 0 && strcmp(method, "filter") == 0) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        const char *ls = s;
        const char *nl = s ? strchr(s, '\n') : NULL;
        const char *f = s ? strstr(s, ".filter") : NULL;
        if (f && (!nl || f < nl)) {
            /* the receiver as written: a text literal or a name */
            const char *r1 = f, *r0 = f;
            if (r0 > ls && r0[-1] == '"') {
                r0--;
                while (r0 > ls && r0[-1] != '"') r0--;
                if (r0 > ls) r0--;
            } else {
                while (r0 > ls && (isalnum((unsigned char)r0[-1]) || r0[-1] == '_' || r0[-1] == '.')) r0--;
            }
            const char *b = f + 7;
            while (*b == ' ') b++;
            if (*b == '(') b++;
            while (*b == ' ') b++;
            const char *b0 = b + 1, *b1 = b0;
            if (*b == '{')
                for (; *b1 && *b1 != '\n' && *b1 != '}'; b1++) {}
            while (b0 < b1 && *b0 == ' ') b0++;
            while (b1 > b0 && b1[-1] == ' ') b1--;
            static const struct { const char *sw; const char *ae; } kChar[] = {
                {"$0.isLetter", "is_alpha(ch)"}, {"$0.isNumber", "is_digit(ch)"},
                {"$0.isWholeNumber", "is_digit(ch)"}, {"$0.isUppercase", "is_upper(ch)"},
                {"$0.isLowercase", "is_lower(ch)"}, {"$0.isWhitespace", "is_space(ch)"},
                {"$0.isLetterOrDigit", "is_alnum(ch)"}, {"it.isLetter()", "is_alpha(ch)"},
                {"it.isDigit()", "is_digit(ch)"}, {"it.isLetterOrDigit()", "is_alnum(ch)"},
                {"it.isWhitespace()", "is_space(ch)"}, {"it.isUpperCase()", "is_upper(ch)"},
                {"it.isLowerCase()", "is_lower(ch)"}};
            char test[120];
            size_t tu = 0;
            bool ok = *b == '{' && b1 > b0 && b1 - b0 < 90 && r1 > r0 && r1 - r0 < 40;
            for (const char *q = b0; ok && q < b1;) {
                bool hit = false;
                for (size_t k = 0; k < sizeof(kChar) / sizeof(kChar[0]); k++) {
                    size_t kl = strlen(kChar[k].sw);
                    if (strncmp(q, kChar[k].sw, kl) == 0 && !isalnum((unsigned char)q[kl])) {
                        size_t al = strlen(kChar[k].ae);
                        if (tu + al + 1 >= sizeof(test)) { ok = false; break; }
                        memcpy(test + tu, kChar[k].ae, al);
                        tu += al;
                        q += kl;
                        hit = true;
                        break;
                    }
                }
                if (!ok || hit) continue;
                if ((q[0] == '$' && q[1] == '0') || (strncmp(q, "it", 2) == 0 && (q == b0 || !isalnum((unsigned char)q[-1])) &&
                                                      !isalnum((unsigned char)q[2]))) {
                    if (q[2] == '.') { ok = false; break; }
                    if (tu + 3 >= sizeof(test)) { ok = false; break; }
                    memcpy(test + tu, "ch", 2);
                    tu += 2;
                    q += 2;
                } else if (*q == '$' || tu + 2 >= sizeof(test)) {
                    ok = false;
                } else {
                    test[tu++] = *q++;
                }
            }
            if (ok && tu > 0) {
                test[tu] = '\0';
                const char *nm0 = ls;
                while (*nm0 == ' ' || *nm0 == '\t') nm0++;
                char name[40] = "kept";
                if (strncmp(nm0, "let ", 4) == 0 || strncmp(nm0, "var ", 4) == 0 || strncmp(nm0, "val ", 4) == 0) {
                    const char *n0 = nm0 + 4, *n1 = n0;
                    while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
                    const char *eq = n1;
                    while (*eq == ' ') eq++;
                    if (n1 > n0 && n1 - n0 < 30 && (*eq == '=' || *eq == ':'))
                        snprintf(name, sizeof(name), "%.*s", (int)(n1 - n0), n0);
                }
                snprintf(tfBuf, sizeof(tfBuf), "there are no closures: keep the characters in a loop, `let %s = \"\"; "
                         "loop ch in %.*s { if %s { %s = %s + ch; } }`", name, (int)(r1 - r0), r0, test, name, name);
                hint = tfBuf;
            }
        }
    }
    /* Swift's `nums.forEach { print($0) }`: the loop with its body (a Swift
     * walk ahead of round 623). */
    char feBuf[240];
    if (g_builtinMethodRecv[0] && aetherTypeNameIsArray(recvType) && strcmp(method, "forEach") == 0) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        const char *nl = s ? strchr(s, '\n') : NULL;
        const char *b = s ? strstr(s, ".forEach") : NULL;
        if (b && (!nl || b < nl)) {
            b += 8;
            while (*b == ' ') b++;
            if (*b == '{') {
                const char *b0 = b + 1, *b1 = b0;
                for (; *b1 && *b1 != '\n' && *b1 != '}'; b1++) {}
                while (b0 < b1 && *b0 == ' ') b0++;
                while (b1 > b0 && b1[-1] == ' ') b1--;
                char body[120];
                size_t bu = 0;
                bool ok = b1 > b0 && b1 - b0 < 90;
                for (const char *q = b0; ok && q < b1 && bu + 8 < sizeof(body); ) {
                    if (q[0] == '$' && q[1] == '0') { body[bu++] = 'x'; q += 2; }
                    else if (q[0] == '$') ok = false;
                    /* the source as the parser reads it has `print` as
                     * `write`; Swift's `print` ends its line */
                    else if ((strncmp(q, "print(", 6) == 0 || strncmp(q, "write(", 6) == 0) &&
                             (q == b0 || !isalnum((unsigned char)q[-1]))) {
                        memcpy(body + bu, "println(", 8); bu += 8; q += 6;
                    } else if (strncmp(q, "writeln(", 8) == 0 && (q == b0 || !isalnum((unsigned char)q[-1]))) {
                        memcpy(body + bu, "println(", 8); bu += 8; q += 8;
                    } else body[bu++] = *q++;
                }
                body[bu] = '\0';
                char written[96];
                const char *rv = g_builtinMethodRecv;
                if (aetherSourceReceiver(p, line, method, written, sizeof(written)) && strlen(written) < 40) rv = written;
                if (ok && bu > 0) {
                    snprintf(feBuf, sizeof(feBuf), "there are no closures: write `loop x in %s { %s%s }`", rv, body,
                             body[bu - 1] == ';' || body[bu - 1] == '}' ? "" : ";");
                    hint = feBuf;
                }
            }
        }
    }
    /* Swift's `let total = items.reduce(0) { $0 + $1.qty }` (and `reduce(0, {
     * ... })`): the add-up loop (a Swift walk ahead of round 616; the hint
     * was a bare "write a `loop`"). */
    if (g_builtinMethodRecv[0] && aetherTypeNameIsArray(recvType) && strcmp(method, "reduce") == 0) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        const char *ls = s;
        const char *at = s ? strstr(s, ".reduce(") : NULL;
        const char *nl = s ? strchr(s, '\n') : NULL;
        if (at && (!nl || at < nl)) {
            const char *i0 = at + 8, *i1 = i0;
            while (*i1 && *i1 != ')' && *i1 != ',' && *i1 != '\n' && *i1 != '{') i1++;
            const char *b = i1;
            bool inner = *b == ',';
            if (*b == ')' || *b == ',') b++;
            while (*b == ' ') b++;
            const char *b0 = *b == '{' ? b + 1 : NULL, *b1 = b0;
            while (b1 && *b1 && *b1 != '}' && *b1 != '\n') b1++;
            const char *tail = b1 && *b1 == '}' ? b1 + 1 : NULL;
            while (tail && *tail == ' ') tail++;
            if (tail && inner) tail = *tail == ')' ? tail + 1 : NULL;
            while (tail && *tail == ' ') tail++;
            int il = (int)(i1 - i0);
            while (il > 0 && i0[il - 1] == ' ') il--;
            if (b0 && tail && (*tail == '\0' || *tail == '\n' || *tail == ';') && il > 0 && il < 20) {
                while (*b0 == ' ') b0++;
                const char *be = b1;
                while (be > b0 && be[-1] == ' ') be--;
                char add[64] = "";
                if (be - b0 == 7 && strncmp(b0, "$0 + $1", 7) == 0)
                    snprintf(add, sizeof(add), "x");
                else if (be - b0 > 8 && be - b0 < 48 && strncmp(b0, "$0 + $1.", 8) == 0) {
                    bool ident = true;
                    for (const char *q = b0 + 8; q < be; q++)
                        if (!isalnum((unsigned char)*q) && *q != '_') ident = false;
                    if (ident) snprintf(add, sizeof(add), "x.%.*s", (int)(be - b0 - 8), b0 + 8);
                }
                const char *nm0 = ls;
                while (*nm0 == ' ' || *nm0 == '\t') nm0++;
                char name[40] = "total";
                if (strncmp(nm0, "let ", 4) == 0 || strncmp(nm0, "var ", 4) == 0) {
                    const char *n0 = nm0 + 4, *n1 = n0;
                    while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
                    const char *eq = n1;
                    while (*eq == ' ') eq++;
                    if (n1 > n0 && n1 - n0 < 30 && *eq == '=') snprintf(name, sizeof(name), "%.*s", (int)(n1 - n0), n0);
                }
                char written[96];
                const char *rv = g_builtinMethodRecv;
                if (aetherSourceReceiver(p, line, method, written, sizeof(written)) && strlen(written) < 40) rv = written;
                if (strcmp(add, "x") == 0 && il == 1 && *i0 == '0' &&
                    (strcmp(recvType, "Int[]") == 0 || strcmp(recvType, "Real[]") == 0)) {
                    snprintf(swChainBuf, sizeof(swChainBuf), "write `sum(%s)`", rv);
                    hint = swChainBuf;
                } else if (add[0]) {
                    snprintf(swChainBuf, sizeof(swChainBuf), "there are no closures: add up in a loop, `let %s = %.*s; "
                             "loop x in %s { %s = %s + %s; }`", name, il, i0, rv, name, name, add);
                    hint = swChainBuf;
                }
            }
        }
    }
    if (!hint && isCall && callFormHint) hint = callFormHint;
    if (!hint && isCall && knownCallable) return false; /* UFCS: f(recv, args) */
    if (!hint && isCall)
        hint = "only a `type` declares methods: call a function with the value as an argument";
    if (!hint && !isCall) return false; /* a property: left to the field-access path */
    const char *path = aetherSemanticGetSourcePath();
    if (path && *path) aetherDiagf("%s:%d: ", path, line > 0 ? line : 1);
    aetherDiagf("[SCOPE-001] Aether method error: %s has no %s '%s'.\n", recvType,
                isCall ? "method" : "field", method);
    /* Ruby's `lines.include?("c")` and `counts.key?("a")`: the `?` hid the
     * argument, so the hint wrote `v` and `k` (a walk-ahead of a model
     * tester's habits, Ruby's). */
    char askBuf[240];
    /* C#'s `values.ContainsKey(parts[0])`, a call: the same, with its own
     * argument in place of `k` (a walk-ahead of a model tester's C# habits). */
    if (hint && (strncmp(hint, "write `contains(", 16) == 0 || strncmp(hint, "write `has(", 11) == 0)) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        char pat[48];
        snprintf(pat, sizeof(pat), isCall ? ".%s(" : ".%s?(", method);
        for (; s && *s && *s != '\n'; s++) {
            if (strncmp(s, pat, strlen(pat)) != 0) continue;
            const char *a = s + strlen(pat), *e = a;
            int depth = 0;
            for (; *e && *e != '\n'; e++) {
                if (*e == '"') { for (e++; *e && *e != '"' && *e != '\n'; e++) if (*e == '\\' && e[1]) e++; if (*e != '"') break; continue; }
                if (*e == '(') depth++;
                else if (*e == ')') { if (depth == 0) break; depth--; }
            }
            /* Swift's `items.contains(where: { $0.name == "nut" })`: a
             * closure, which the hint copied into `contains(...)` (a Swift
             * walk ahead of round 616). The test in a loop, `$0` as `x`. */
            const char *wh = a;
            while (*wh == ' ') wh++;
            if (*e == ')' && strncmp(wh, "where:", 6) == 0) {
                const char *b0 = wh + 6;
                while (*b0 == ' ') b0++;
                const char *b1 = e;
                while (b1 > b0 && b1[-1] == ' ') b1--;
                if (*b0 == '{' && b1 > b0 + 1 && b1[-1] == '}') {
                    b0++;
                    b1--;
                    while (*b0 == ' ') b0++;
                    while (b1 > b0 && b1[-1] == ' ') b1--;
                    char cond[120];
                    size_t cu = 0;
                    bool okc = b1 > b0 && b1 - b0 < 90;
                    for (const char *q = b0; okc && q < b1 && cu + 2 < sizeof(cond); ) {
                        if (q[0] == '$' && q[1] == '0') { cond[cu++] = 'x'; q += 2; }
                        else if (q[0] == '$') okc = false;
                        else cond[cu++] = *q++;
                    }
                    cond[cu] = '\0';
                    const char *r = g_builtinMethodRecv[0] ? g_builtinMethodRecv : "xs";
                    if (okc) {
                        snprintf(askBuf, sizeof(askBuf), "there are no closures: test in a loop, `let found = false; "
                                 "loop x in %s { if %s { found = true; } }`", r, cond);
                        hint = askBuf;
                    }
                }
                break;
            }
            if (*e == ')' && e > a && e - a < 60) {
                const char *r = g_builtinMethodRecv[0] ? g_builtinMethodRecv : "xs";
                snprintf(askBuf, sizeof(askBuf), "write `%s(%s, %.*s)`", hint[7] == 'c' ? "contains" : "has", r,
                         (int)(e - a), a);
                hint = askBuf;
            }
            break;
        }
    }
    /* Swift's `for key in freq.keys.sorted()`: the sort as well, which
     * `keys(freq)` left for another round (a Swift walk ahead of round 620). */
    char keysBuf[96];
    if (hint && strncmp(hint, "write `keys(m)`", 15) == 0) {
        const char *s = p->lexer.source;
        for (int l = 1; s && l < line && *s; s++)
            if (*s == '\n') l++;
        const char *nl = s ? strchr(s, '\n') : NULL;
        const char *ks = s ? strstr(s, ".keys.sorted(") : NULL;
        if (ks && (!nl || ks < nl)) {
            const char *a = ks + 13;
            while (*a == ' ') a++;
            if (*a == ')') {
                snprintf(keysBuf, sizeof(keysBuf), "write `sorted(keys(m))`");
                hint = keysBuf;
            } else if (strncmp(a, "by: >)", 6) == 0 || strncmp(a, "by:>)", 5) == 0) {
                snprintf(keysBuf, sizeof(keysBuf), "write `sorted_desc(keys(m))`");
                hint = keysBuf;
            }
        }
    }
    /* JavaScript's `xs.sort((a, b) => totals[b] - totals[a] || ...)`: told
     * `sorted(Object.keys(totals))`, the compare function lost (a model
     * tester's JavaScript series, walked ahead of round 1189). */
    char jsSortBuf[900];
    if (isCall && strcmp(method, "sort") == 0 && aetherTypeNameIsArray(recvType) &&
        aetherJsSortHint(p->lexer.source, line, recvType, jsSortBuf, sizeof(jsSortBuf)))
        hint = jsSortBuf;
    /* Ruby's `revenue.keys.sort_by { |i| [-revenue[i], i] }.each do |i|` and
     * `single = count.select { |_, c| c == 1 }.keys.sort`: told `keys(revenue)`
     * and "a map has no methods", the block lost (a model tester's Ruby series,
     * walked ahead of round 1211). */
    char rbBlockBuf[900], rbWord[48];
    snprintf(rbWord, sizeof(rbWord), " %s ", method);
    if (strstr(" keys values sort_by select reject each sort ", rbWord) &&
        (aetherRbSortByHint(p->lexer.source, line, rbBlockBuf, sizeof(rbBlockBuf)) ||
         aetherRbSelectHint(p->lexer.source, line, rbBlockBuf, sizeof(rbBlockBuf))))
        hint = rbBlockBuf;
    char withRecv[480];
    /* A receiver that is not a plain name came as a placeholder, `s` for
     * `parts[1].to_i`: write it as the source has it (a walk-ahead of a model
     * tester's habits, Ruby's). */
    char savedRecv[96], written[96];
    snprintf(savedRecv, sizeof(savedRecv), "%s", g_builtinMethodRecv);
    if (g_builtinMethodRecv[0] && strlen(g_builtinMethodRecv) <= 2 &&
        aetherSourceReceiver(p, line, method, written, sizeof(written)) && strpbrk(written, "[(.\"") &&
        strlen(written) < 60) {
        /* JavaScript's `Object.keys(totals)` is `keys(totals)` (the same
         * series). */
        char jsRecv[96];
        if (strstr(written, "Object.") &&
            aetherJsExprText(p->lexer.source, written, written + strlen(written), jsRecv, sizeof(jsRecv)))
            snprintf(written, sizeof(written), "%s", jsRecv);
        snprintf(g_builtinMethodRecv, sizeof(g_builtinMethodRecv), "%s", written);
    }
    /* a Scala program's line, `vs.foreach { v =>` (scala_hints.c) */
    const char *scala = aetherVbLineHint(line);
    if (!scala) scala = aetherPsLineHint(line);
    if (!scala) scala = aetherShLineHint(line);
    if (!scala) scala = aetherZigLineHint(line);
    if (!scala) scala = aetherNimLineHint(line);
    if (!scala) scala = aetherFSharpLineHint(line);
    if (!scala) scala = aetherSwiftLineHint(line);
    if (!scala) scala = aetherCsLineHint(line);
    if (!scala) scala = aetherPascalLineHint(line);
    if (!scala) scala = aetherPerlLineHint(line);
    if (!scala) scala = aetherDartLineHint(line);
    if (!scala) scala = aetherRLineHint(line);
    if (!scala) scala = aetherHaskellLineHint(line);
    if (!scala) scala = aetherCLineHint(line);
    if (!scala) scala = aetherPyLineHint(line);
    if (!scala) scala = aetherScalaLineHint(line);
    if (!scala) scala = aetherJuliaLineHint(line);
    if (!scala) scala = aetherElixirLineHint(line);
    if (!scala) scala = aetherOcamlLineHint(line);
    if (scala)
        aetherDiagf("hint: %s\n", scala);
    else
        aetherDiagf("hint: %s.\n", hint == sortBuf || hint == blockBuf || hint == sliceBuf || hint == askBuf ||
                                        hint == recSortBuf || hint == compBuf || hint == appBuf || hint == bestBuf ||
                                        hint == swChainBuf || hint == sortStmtBuf || hint == rsChainBuf || hint == forIterBuf ||
                                        hint == jsSortBuf || hint == rbBlockBuf
                                        ? hint : aetherHintWithRecv(hint, recvType, withRecv, sizeof(withRecv)));
    snprintf(g_builtinMethodRecv, sizeof(g_builtinMethodRecv), "%s", savedRecv);
    aetherReportGuideHelp("SCOPE-001");
    p->hadError = true;
    return true;
}

/* PAR-001: reject a record shared across par branches before it becomes a
 * concurrent double-free at runtime. Scan this call's argument variables
 * (children[0] is the receiver for a method call); a bare identifier whose
 * declared type is a user aggregate (record/array -- pointer-backed, so it
 * aliases across threads) is flagged if a *different* branch already passed
 * the same name. Scalars (Int/Real/Text/Bool/...) are value-copied per
 * thread, so they are never flagged.
 *
 * Called from parseParBlock once per branch call; `handle` is the branch
 * number. Reports the error, sets p->hadError and returns true when the call
 * is rejected; the caller frees the par block. */
bool aetherCheckParSharedRecords(AetherParser *p, AST *call, int handle, int callLine,
                                 AetherParSharedRec *sharedRecs, int *sharedRecCount,
                                 int sharedRecCap) {
    for (int ci = 0; ci < call->child_count; ci++) {
        AST *arg = call->children[ci];
        if (!arg || arg->type != AST_VARIABLE || !arg->token || !arg->token->value) continue;
        const char *an = arg->token->value;
        const char *aty = bindingTableGet(p->bindings, an, strlen(an));
        if (!aty) continue;
        VarType avt = TYPE_UNKNOWN; const char *arn = NULL;
        if (mapAetherType(aty, strlen(aty), &arn, &avt)) continue; /* scalar -> safe */
        int prior = -1;
        for (int si = 0; si < *sharedRecCount; si++) {
            if (sharedRecs[si].name && strcmp(sharedRecs[si].name, an) == 0) {
                prior = sharedRecs[si].branch;
                break;
            }
        }
        if (prior >= 0 && prior != handle) {
            const char *ppath = aetherSemanticGetSourcePath();
            if (ppath && *ppath) aetherDiagf("%s:%d: ", ppath, callLine);
            /* An array is rejected even when no branch writes it: say "array",
             * and do not claim a write. */
            size_t atyLen = strlen(aty);
            if (strncmp(aty, "Map[", 4) == 0) {
                /* a Map type ends in ']' too: it was called an array, with a
                 * slice hint that is itself TYPE-001 (the campaign, 2026-12-16) */
                aetherDiagf("[PAR-001] Aether par error: map '%s' is passed to more than one par "
                            "branch; the branches run at the same time.\n", an);
                aetherDiagf("hint: give each par branch its own map (`let m2: %s = {};`, filled for it), then "
                            "combine the results after the `par { ... }` block.\n", aty);
            } else if (atyLen > 0 && aty[atyLen - 1] == ']') {
                aetherDiagf("[PAR-001] Aether par error: array '%s' is shared by more than one par "
                            "branch; the branches run at the same time and share its storage, "
                            "which races (heap corruption).\n", an);
                aetherDiagf("hint: give each par branch its own copy (`let ys: %s = %s[0..];`), then "
                            "combine the results after the `par { ... }` block.\n", aty, an);
            } else {
                aetherDiagf("[PAR-001] Aether par error: record '%s' is shared by more than one par "
                            "branch; the spawned threads write it concurrently, which races (heap "
                            "corruption).\n", an);
                aetherDiagf("hint: give each par branch its own record, then combine the results "
                            "after the `par { ... }` block.\n");
            }
            aetherReportGuideHelp("PAR-001");
            p->hadError = true;
            return true;
        }
        if (prior < 0 && *sharedRecCount < sharedRecCap) {
            sharedRecs[*sharedRecCount].name = an;
            sharedRecs[*sharedRecCount].branch = handle;
            (*sharedRecCount)++;
        }
    }
    return false;
}

/* True if the subtree contains a value-bearing `ret <expr>` (AST_RETURN with a
 * non-NULL value in ->left). Does not descend into nested function/procedure
 * declarations, whose returns belong to them. Mirrors the rewriter's
 * "sawValueReturn" used for the FLOW-001 fallthrough check. */
bool astHasValueReturn(const AST *node) {
    if (!node || astNoRoomFor(node)) return false;
    if (node->type == AST_FUNCTION_DECL || node->type == AST_PROCEDURE_DECL) return false;
    if (node->type == AST_RETURN && node->left) return true;
    if (astHasValueReturn(astOwnLeft(node))) return true;
    if (astHasValueReturn(node->right)) return true;
    if (astHasValueReturn(node->extra)) return true;
    for (int i = 0; i < node->child_count; i++) {
        if (astHasValueReturn(node->children[i])) return true;
    }
    return false;
}

/* True if `n` holds a `break` that would leave the loop `n` sits in: nested
 * loops own their breaks, and nested function bodies are not this loop. */
static bool astHasLoopExitBreak(const AST *n) {
    if (!n || astNoRoomFor(n)) return false;
    if (n->type == AST_BREAK) return true;
    if (n->type == AST_WHILE || n->type == AST_REPEAT || n->type == AST_FOR_TO ||
        n->type == AST_FOR_DOWNTO || n->type == AST_FUNCTION_DECL ||
        n->type == AST_PROCEDURE_DECL)
        return false;
    if (astHasLoopExitBreak(astOwnLeft(n)) || astHasLoopExitBreak(n->right) ||
        astHasLoopExitBreak(n->extra))
        return true;
    for (int i = 0; i < n->child_count; i++) {
        if (astHasLoopExitBreak(n->children[i])) return true;
    }
    return false;
}

static bool astIsTrueLiteral(const AST *n) {
    return n && n->type == AST_BOOLEAN &&
           (n->i_val != 0 || (n->token && n->token->type == TOKEN_TRUE));
}

/* True if control never reaches the end of `s`: a `ret`, `halt`/`exit`, an
 * `if` whose branches all end that way, a block holding such a statement, or a
 * `loop { }` / `while true` that nothing breaks out of. */
bool astStmtNeverFallsThrough(const AST *s) {
    if (!s || astNoRoomFor(s)) return false;
    switch (s->type) {
        case AST_RETURN:
            return true;
        case AST_COMPOUND:
        case AST_BLOCK:
            for (int i = 0; i < s->child_count; i++) {
                if (astStmtNeverFallsThrough(s->children[i])) return true;
            }
            return false;
        case AST_IF:
            return s->extra && astStmtNeverFallsThrough(s->right) &&
                   astStmtNeverFallsThrough(s->extra);
        case AST_WHILE:
            return astIsTrueLiteral(s->left) && !astHasLoopExitBreak(s->right);
        case AST_EXPR_STMT:
            return astStmtNeverFallsThrough(astOwnLeft(s));
        case AST_PROCEDURE_CALL:
            return s->token && s->token->value &&
                   (strcasecmp(s->token->value, "halt") == 0 ||
                    strcasecmp(s->token->value, "exit") == 0);
        default:
            return false;
    }
}

/* True if the block has a top-level statement that "falls through": an
 * expression/assignment/call, not a declaration, control-flow construct, or
 * return. Mirrors the rewriter's sawFallthroughTopLevelStmt (translate.c ~8966,
 * which excludes if/else/loop/for/while/let/const/fn), so an all-declarations
 * body (e.g. a malformed unclosed `fn`) is not mistaken for a fallthrough. */
bool astBlockHasFallthroughStmt(const AST *block) {
    if (!block) return false;
    for (int i = 0; i < block->child_count; i++) {
        const AST *c = block->children[i];
        if (!c) continue;
        switch (c->type) {
            case AST_VAR_DECL:
            case AST_CONST_DECL:
            case AST_FUNCTION_DECL:
            case AST_PROCEDURE_DECL:
            case AST_IF:
            case AST_WHILE:
            case AST_RETURN:
                break; /* declaration / control-flow / return: not a fallthrough */
            default:
                return true;
        }
    }
    return false;
}

/* The names of the routines and of the types declared anywhere in a program, with no regard to case. */
typedef struct {
    const AST *decls;
    NameIndex index[2]; /* Routines, types */
    const char **names[2];
    int capacity[2];
} AetherDeclaredNames;

static void noteDeclaredName(AetherDeclaredNames *all, int which, const char *name) {
    if (all->index[which].count == all->capacity[which]) {
        int capacity = all->capacity[which] ? all->capacity[which] * 2 : 32;
        const char **grown = (const char **)realloc(all->names[which], (size_t)capacity * sizeof(*grown));
        if (!grown) {
            EXIT_FAILURE_HANDLER();
            return;
        }
        all->names[which] = grown;
        all->capacity[which] = capacity;
    }
    all->names[which][all->index[which].count] = name;
    if (!nameIndexAdd(&all->index[which], name, strlen(name))) EXIT_FAILURE_HANDLER();
}

static void noteDeclaredNames(AetherDeclaredNames *all, const AST *node) {
    if (!node || astNoRoomFor(node)) return;
    if (node->token && node->token->value) {
        if (node->type == AST_FUNCTION_DECL || node->type == AST_PROCEDURE_DECL) noteDeclaredName(all, 0, node->token->value);
        if (node->type == AST_TYPE_DECL) noteDeclaredName(all, 1, node->token->value);
    }
    const AST *c0 = node->child_count > 0 ? node->children[0] : NULL;
    if (node->left && node->left != c0) noteDeclaredNames(all, astOwnLeft(node));
    noteDeclaredNames(all, node->right);
    noteDeclaredNames(all, node->extra);
    for (int i = 0; i < node->child_count; i++) noteDeclaredNames(all, node->children[i]);
}

static bool nameIsDeclared(AetherDeclaredNames *all, int which, const char *name) {
    if (!all->names[0] && !all->names[1]) noteDeclaredNames(all, all->decls);
    const NameIndex *index = &all->index[which];
    for (int i = nameIndexNewest(index, name, strlen(name)); i >= 0; i = nameIndexOlder(index, i)) {
        if (strcasecmp(all->names[which][i], name) == 0) return true;
    }
    return false;
}

/* The line of the function `name` that has a body in `node`'s subtree, or 0. */
int aetherFuncBodyLine(const AST *node, const char *name) {
    if (!node || astNoRoomFor(node) || !name) return 0;
    if (((node->type == AST_FUNCTION_DECL && node->extra) || (node->type == AST_PROCEDURE_DECL && node->right)) &&
        node->token && node->token->value && strcmp(node->token->value, name) == 0)
        return node->token->line > 0 ? node->token->line : 0;
    const AST *c0 = node->child_count > 0 ? node->children[0] : NULL;
    int at = node->left && node->left != c0 ? aetherFuncBodyLine(astOwnLeft(node), name) : 0;
    if (!at) at = aetherFuncBodyLine(node->right, name);
    if (!at) at = aetherFuncBodyLine(node->extra, name);
    for (int i = 0; !at && i < node->child_count; i++) at = aetherFuncBodyLine(node->children[i], name);
    return at;
}

/* True if a module loaded before this file has the method `Type.member`. */
static bool aetherMethodRegistered(const char *name) {
    char lower[MAX_SYMBOL_LENGTH];
    snprintf(lower, sizeof(lower), "%s", name);
    toLowerString(lower);
    return lookupProcedure(lower) != NULL;
}

/* True if the AST_RECORD_TYPE `recordAst` declares a field named `field`
 * (case-insensitive). Only immediate fields -- callers that reach here have already
 * excluded types with a parent, so inherited fields cannot matter. */
static bool aetherRecordHasField(AST *recordAst, const char *field) {
    if (!recordAst || !field) return false;
    for (int i = 0; i < recordAst->child_count; i++) {
        AST *decl = recordAst->children[i];
        if (!decl || decl->type != AST_VAR_DECL) continue;
        for (int j = 0; j < decl->child_count; j++) {
            AST *v = decl->children[j];
            if (v && v->token && v->token->value &&
                strcasecmp(v->token->value, field) == 0) {
                return true;
            }
        }
    }
    return false;
}

/* `getName` / `isActive` / `setScore` on a record with a field `name` /
 * `active` / `score`: the field's name, and whether it was a setter. */
bool aetherAccessorField(AST *rec, const char *member, char *field, size_t n, bool *isSet) {
    if (!rec || !member || n < 2) return false;
    size_t skip = strncmp(member, "get", 3) == 0 || strncmp(member, "set", 3) == 0 ? 3
                : strncmp(member, "is", 2) == 0 ? 2 : 0;
    if (!skip || !isupper((unsigned char)member[skip]) || strlen(member + skip) >= n) return false;
    snprintf(field, n, "%s", member + skip);
    field[0] = (char)tolower((unsigned char)field[0]);
    if (!aetherRecordHasField(rec, field)) return false;
    *isSet = member[0] == 's';
    return true;
}

/* Walk the whole program; for every `Type.member(...)` call where the parser
 * mangled a record-receiver method, verify the method exists. Emits a compile-time
 * [SCOPE-001] for each undefined method and returns the count. Conservative by
 * construction so it never rejects a valid benchmark-corpus program:
 *   - the pre-dot segment must name a real user record type (lookupType), never a
 *     module/unit qualifier or a builtin;
 *   - the record must have NO parent type -- inheritance can define the method on
 *     an ancestor under a different mangling, so skip to stay safe;
 *   - a matching field is left alone (not our concern here);
 *   - only single-dot names (the `Type.method` mangling) are considered. */
static int checkMemberCalls(AST *node, AetherDeclaredNames *declared) {
    if (!node || astNoRoomFor(node)) return 0;
    int errs = 0;
    if (node->type == AST_PROCEDURE_CALL && node->token && node->token->value) {
        const char *name = node->token->value;
        const char *dot = strchr(name, '.');
        if (dot && dot != name && dot[1] != '\0' && strchr(dot + 1, '.') == NULL) {
            size_t tlen = (size_t)(dot - name);
            char typeName[128];
            if (tlen > 0 && tlen < sizeof(typeName)) {
                memcpy(typeName, name, tlen);
                typeName[tlen] = '\0';
                const char *member = dot + 1;
                AST *rec = lookupType(typeName);
                /* Resolved if EITHER a true method `Type.member` exists, OR a plain
                 * top-level `fn member(self: Type, ...)` extension method exists --
                 * those stay un-mangled in the AST (registered as `Type.member` only
                 * in funcReturns), and a `recv.member()` call site is still valid via
                 * UFCS. Checking the un-mangled `member` decl covers that without a
                 * false positive; missing an unrelated same-named fn only *under*-
                 * reports, which is the safe direction. */
                /* `use "shapes"; use "stock";`: stock's `r.area()` on shapes' Rect was
                 * "not defined on type 'Rect'", and ran with the two `use`s swapped. */
                if (rec && rec->type == AST_RECORD_TYPE && rec->extra == NULL &&
                    (nameIsDeclared(declared, 1, typeName) || !aetherMethodRegistered(name)) &&
                    !nameIsDeclared(declared, 0, name) &&
                    !nameIsDeclared(declared, 0, member) &&
                    !aetherRecordHasField(rec, member)) {
                    const char *path = aetherSemanticGetSourcePath();
                    int line = node->token->line > 0 ? node->token->line : 1;
                    if (path && *path) aetherDiagf("%s:%d: ", path, line);
                    aetherDiagf("[SCOPE-001] Aether method error: method '%s' is not defined on "
                                "type '%s'.\n", member, typeName);
                    /* Rust's Option on a record that may be nil (a model
                     * tester's Rust series, checked ahead of round 488). */
                    const AST *recv = node->child_count > 0 ? node->children[0] : NULL;
                    const char *rn = (recv && recv->type == AST_VARIABLE && recv->token && recv->token->value &&
                                      strlen(recv->token->value) < 40) ? recv->token->value : "x";
                    char accField[64];
                    bool accSet = false;
                    const char *fl = NULL;
                    if (strcmp(member, "is_none") == 0 || strcmp(member, "is_some") == 0) {
                        aetherDiagf("hint: Aether has no Option: a record that may be unset is `nil`, "
                                    "tested with `%s %s nil`.\n", rn, member[3] == 'n' ? "==" : "!=");
                    } else if (strcmp(member, "unwrap") == 0 || strcmp(member, "expect") == 0 ||
                               strcmp(member, "as_ref") == 0 || strcmp(member, "as_mut") == 0 ||
                               strcmp(member, "unwrap_or") == 0) {
                        aetherDiagf("hint: Aether has no Option: use `%s` itself, `%s.field`, once "
                                    "`%s != nil` has been tested.\n", rn, rn, rn);
                    } else if (aetherAccessorField(rec, member, accField, sizeof(accField), &accSet)) {
                        /* Java's `p.getName()` and `p.setScore(v)` (a model tester's
                         * Java series, checked ahead of round 512). */
                        if (accSet)
                            aetherDiagf("hint: Aether has no setters: write the field, `%s.%s = v;`.\n", rn, accField);
                        else
                            aetherDiagf("hint: Aether has no getters: read the field, `%s.%s`.\n", rn, accField);
                    } else if ((fl = aetherCsLineHint(line)) != NULL) {
                        /* Go's `a.Label()` of `func (a Acc) Label() string`, told as the function the
                         * hint gave it, `accLabel(a)` (a model tester's round 1384) */
                        aetherDiagf("hint: %s\n", fl);
                    } else {
                        aetherDiagf("hint: define `fn %s(...)` inside `type %s { ... }`, or fix the "
                                    "method name (methods do not capture outer locals -- METH-001).\n",
                                    member, typeName);
                    }
                    aetherReportGuideHelp("SCOPE-001");
                    errs++;
                }
                /* A builtin type name here fabricates a transient node (it
                 * fails the AST_RECORD_TYPE test above, so it never produces a
                 * false SCOPE-001) -- release it rather than leaking it once
                 * per `Type.member` call site. */
                releaseTransientTypeNode(rec);
            }
        }
    }
    AST *c0 = node->child_count > 0 ? node->children[0] : NULL;
    if (node->left && node->left != c0) errs += checkMemberCalls(astOwnLeft(node), declared);
    if (node->right) errs += checkMemberCalls(node->right, declared);
    if (node->extra) errs += checkMemberCalls(node->extra, declared);
    for (int i = 0; i < node->child_count; i++) {
        errs += checkMemberCalls(node->children[i], declared);
    }
    return errs;
}

int aetherCheckMemberCalls(AST *node, AST *decls) {
    AetherDeclaredNames declared = {.decls = decls};
    int errs = checkMemberCalls(node, &declared);
    for (int which = 0; which < 2; which++) {
        nameIndexFree(&declared.index[which]);
        free(declared.names[which]);
    }
    return errs;
}

/* ---- CON-001 at compile time: a literal argument that a @pre rejects ---- */

/* `half(0)` under `@pre n > 0` compiled without a word and stopped when the
 * call ran. The guard is evaluated with the call's literal arguments in place
 * of the parameters: numbers, Bools and texts, comparisons, `&&`, `||` and
 * `!`. Anything else is unknown, and an unknown condition says nothing. */
typedef enum { PRE_UNKNOWN, PRE_INT, PRE_REAL, PRE_BOOL, PRE_TEXT } AetherPreKind;
typedef struct {
    AetherPreKind kind;
    long long i; /* PRE_INT, PRE_BOOL */
    double r;    /* PRE_REAL */
    const AST *text;
} AetherPreValue;

/* The place of the parameter `name` in `func`, or -1. */
static int aetherParamPlace(const AST *func, const char *name) {
    for (int i = 0; i < func->child_count; i++) {
        const AST *d = func->children[i];
        const AST *v = d && d->child_count == 1 ? d->children[0] : NULL;
        if (v && v->token && v->token->value && strcmp(v->token->value, name) == 0) return i;
    }
    return -1;
}

/* The value of `e`; a parameter of `func` has the value of its argument in
 * `call`, and its bit is set in `*used`. With `func` NULL, literals only. */
static AetherPreValue aetherPreEval(const AST *e, const AST *func, const AST *call, unsigned *used) {
    AetherPreValue v = {PRE_UNKNOWN, 0, 0.0, NULL};
    if (!e || astNoRoomFor(e)) return v;
    if (e->type == AST_VARIABLE && func && e->token && e->token->value) {
        int at = aetherParamPlace(func, e->token->value);
        if (at < 0 || at >= 32) return v;
        v = aetherPreEval(call->children[at], NULL, NULL, NULL);
        if (v.kind != PRE_UNKNOWN) *used |= 1u << at;
        return v;
    }
    if (e->type == AST_NUMBER && e->token && e->token->value) {
        if (aetherIntKeyLiteralValue(e, &v.i)) {
            v.kind = PRE_INT;
        } else if (e->token->type == TOKEN_REAL_CONST) {
            v.r = strtod(e->token->value, NULL);
            v.kind = PRE_REAL;
        }
        return v;
    }
    if (e->type == AST_BOOLEAN) {
        v.i = astIsTrueLiteral(e);
        v.kind = PRE_BOOL;
        return v;
    }
    if (e->type == AST_STRING && e->token && e->token->value) {
        v.text = e;
        v.kind = PRE_TEXT;
        return v;
    }
    if (e->type == AST_UNARY_OP && e->token) {
        AetherPreValue a = aetherPreEval(e->left, func, call, used);
        if (e->token->type == TOKEN_NOT && a.kind == PRE_BOOL) {
            a.i = !a.i;
            return a;
        }
        if (e->token->type == TOKEN_MINUS && a.kind == PRE_REAL) {
            a.r = -a.r;
            return a;
        }
        if (e->token->type == TOKEN_MINUS && a.kind == PRE_INT && a.i != LLONG_MIN) {
            a.i = -a.i;
            return a;
        }
        return v;
    }
    if (e->type != AST_BINARY_OP || !e->token) return v;
    AetherPreValue a = aetherPreEval(e->left, func, call, used);
    AetherPreValue b = aetherPreEval(e->right, func, call, used);
    TokenType op = e->token->type;
    if (op == TOKEN_AND || op == TOKEN_OR) {
        /* `n > 0 && n <= limit`: one side decides when the other is unknown */
        long long decides = op == TOKEN_OR;
        bool aDecides = a.kind == PRE_BOOL && a.i == decides;
        bool bDecides = b.kind == PRE_BOOL && b.i == decides;
        if (!aDecides && !bDecides && (a.kind != PRE_BOOL || b.kind != PRE_BOOL)) return v;
        v.kind = PRE_BOOL;
        v.i = aDecides || bDecides ? decides : !decides;
        return v;
    }
    int order = 0; /* a against b: -1, 0 or 1 */
    bool equalityOnly = false;
    if (a.kind == PRE_INT && b.kind == PRE_INT) {
        order = a.i < b.i ? -1 : a.i > b.i;
    } else if ((a.kind == PRE_INT || a.kind == PRE_REAL) && (b.kind == PRE_INT || b.kind == PRE_REAL)) {
        double x = a.kind == PRE_REAL ? a.r : (double)a.i, y = b.kind == PRE_REAL ? b.r : (double)b.i;
        order = x < y ? -1 : x > y;
    } else if (a.kind == PRE_BOOL && b.kind == PRE_BOOL) {
        order = a.i != b.i;
        equalityOnly = true;
    } else if (a.kind == PRE_TEXT && b.kind == PRE_TEXT) {
        size_t n = a.text->token->length, m = b.text->token->length;
        order = n != m || memcmp(a.text->token->value, b.text->token->value, n) != 0;
        equalityOnly = true;
    } else {
        return v;
    }
    switch (op) {
        case TOKEN_EQUAL: v.i = order == 0; break;
        case TOKEN_NOT_EQUAL: v.i = order != 0; break;
        case TOKEN_LESS: v.i = order < 0; break;
        case TOKEN_LESS_EQUAL: v.i = order <= 0; break;
        case TOKEN_GREATER: v.i = order > 0; break;
        case TOKEN_GREATER_EQUAL: v.i = order >= 0; break;
        default: return v;
    }
    if (equalityOnly && op != TOKEN_EQUAL && op != TOKEN_NOT_EQUAL) return v;
    v.kind = PRE_BOOL;
    return v;
}

/* The @pre guard of `func` (buildContractGuard puts it first in the body): its
 * condition, and the message it stops with. NULL when there is none, or when
 * it has a quantifier, whose loop comes first. */
static const AST *aetherPreGuardOf(const AST *func, const char **message) {
    const AST *body = func->type == AST_PROCEDURE_DECL ? func->right : func->extra;
    const AST *guard = body && body->child_count > 0 ? body->children[0] : NULL;
    if (!guard || guard->type != AST_IF || !guard->left || guard->left->type != AST_UNARY_OP || !guard->right ||
        guard->right->child_count != 1)
        return NULL;
    const AST *stop = guard->right->children[0];
    const AST *text = stop && stop->type == AST_PROCEDURE_CALL && stop->child_count == 1 && stop->token &&
                              stop->token->value && strcmp(stop->token->value, "aether_guard_stop") == 0
                          ? stop->children[0] : NULL;
    if (!text || !text->token || !text->token->value ||
        strncmp(text->token->value, "[CON-001] Aether @pre", 21) != 0)
        return NULL;
    *message = text->token->value;
    return guard->left->left;
}

typedef struct {
    const AST **funcs; /* every function of the file */
    int count, cap;
    int lastLine; /* the last call reported, so a copied expression is not told twice */
    char lastDetail[512];
} AetherPreWalk;

static void aetherPreCollect(AetherPreWalk *w, const AST *n) {
    if (!n || astNoRoomFor(n)) return;
    /* The first pass leaves a prototype of each top-level function, which has no body. */
    if ((n->type == AST_FUNCTION_DECL && n->extra) || (n->type == AST_PROCEDURE_DECL && n->right)) {
        if (w->count == w->cap) {
            int cap = w->cap ? w->cap * 2 : 32;
            const AST **grown = (const AST **)realloc(w->funcs, (size_t)cap * sizeof(*grown));
            if (!grown) return;
            w->funcs = grown;
            w->cap = cap;
        }
        w->funcs[w->count++] = n;
    }
    const AST *c0 = n->child_count > 0 ? n->children[0] : NULL;
    if (n->left && n->left != c0) aetherPreCollect(w, astOwnLeft(n));
    aetherPreCollect(w, n->right);
    aetherPreCollect(w, n->extra);
    for (int i = 0; i < n->child_count; i++) aetherPreCollect(w, n->children[i]);
}

/* A literal argument as the message shows it. */
static void aetherShowPreValue(const AST *arg, char *out, size_t n) {
    AetherPreValue v = aetherPreEval(arg, NULL, NULL, NULL);
    if (v.kind == PRE_INT) snprintf(out, n, "%lld", v.i);
    else if (v.kind == PRE_REAL) snprintf(out, n, "%.15g", v.r);
    else if (v.kind == PRE_BOOL) snprintf(out, n, "%s", v.i ? "true" : "false");
    else if (v.text->token->length <= 24 && !strpbrk(v.text->token->value, "\n\r\t\"\\"))
        snprintf(out, n, "\"%s\"", v.text->token->value);
    else snprintf(out, n, "the text given");
}

static void aetherPreCheckCall(AetherPreWalk *w, const AST *call) {
    const char *name = call->token->value;
    const AST *func = NULL;
    for (int i = 0; i < w->count; i++) {
        const Token *t = w->funcs[i]->token;
        if (!t || !t->value || strcasecmp(t->value, name) != 0) continue;
        if (func) return; /* two of that name: which one is called is not decided here */
        func = w->funcs[i];
    }
    const char *message = NULL;
    const AST *cond = func && func->child_count == call->child_count ? aetherPreGuardOf(func, &message) : NULL;
    unsigned used = 0;
    if (!cond) return;
    AetherPreValue v = aetherPreEval(cond, func, call, &used);
    if (v.kind != PRE_BOOL || v.i || !used) return;

    /* "... failed in half: n > 0\nhint: ...": the function as the program names
     * it (a nested one is `__aether_main_g` in the tree), and its condition,
     * which is left out when it holds a compiler name. */
    const char *fn = strstr(message, "failed in "), *end = strchr(message, '\n');
    fn = fn ? fn + strlen("failed in ") : name;
    int fnLen = (int)strcspn(fn, ":\n");
    const char *shown = fn[fnLen] == ':' ? fn + fnLen + 2 : NULL;
    char when[240] = "";
    size_t k = 0;
    for (int i = 0; i < func->child_count && i < 32; i++) {
        if (!(used & (1u << i))) continue;
        char value[64];
        aetherShowPreValue(call->children[i], value, sizeof(value));
        int more = snprintf(when + k, sizeof(when) - k, "%s`%.40s` is %s", k ? " and " : "",
                            func->children[i]->children[0]->token->value, value);
        if (more < 0 || (size_t)more >= sizeof(when) - k) {
            when[k] = '\0';
            break;
        }
        k += (size_t)more;
    }
    char detail[512];
    if (shown && end && end > shown)
        snprintf(detail, sizeof(detail), "this call breaks the @pre of `%.*s`: `%.*s` is false when %s.",
                 fnLen > 60 ? 60 : fnLen, fn, (int)(end - shown), shown, when);
    else
        snprintf(detail, sizeof(detail), "this call breaks the @pre of `%.*s`, which is false when %s.",
                 fnLen > 60 ? 60 : fnLen, fn, when);
    size_t dl = strlen(detail);
    snprintf(detail + dl, sizeof(detail) - dl,
             "\nhint: the program stops here when the call runs: pass a value the @pre accepts, or fix the contract.");
    int line = call->token->line > 0 ? call->token->line : 1;
    if (line == w->lastLine && strcmp(detail, w->lastDetail) == 0) return;
    w->lastLine = line;
    snprintf(w->lastDetail, sizeof(w->lastDetail), "%s", detail);
    aetherSemanticReportCoded("CON-001", "contract", line, detail, 0);
}

static void aetherPreWalkCalls(AetherPreWalk *w, const AST *n) {
    if (!n || astNoRoomFor(n)) return;
    if (n->type == AST_PROCEDURE_CALL && n->token && n->token->value) aetherPreCheckCall(w, n);
    const AST *c0 = n->child_count > 0 ? n->children[0] : NULL;
    if (n->left && n->left != c0) aetherPreWalkCalls(w, astOwnLeft(n));
    aetherPreWalkCalls(w, n->right);
    aetherPreWalkCalls(w, n->extra);
    for (int i = 0; i < n->child_count; i++) aetherPreWalkCalls(w, n->children[i]);
}

/* Warns of each call in the file whose literal arguments make the @pre of the
 * function it calls false. A warning only: the call may never run. */
void aetherWarnLiteralBreaksPre(AST *program) {
    AetherPreWalk w = {0};
    aetherPreCollect(&w, program);
    bool any = false;
    const char *message = NULL;
    for (int i = 0; i < w.count && !any; i++) any = aetherPreGuardOf(w.funcs[i], &message) != NULL;
    if (any) aetherPreWalkCalls(&w, program);
    free(w.funcs);
}
