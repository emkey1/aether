#include "aether/semantic.h"
#include "aether/lua_hints.h"
#include "aether/matlab_hints.h"
#include "aether/fortran_hints.h"
#include "aether/vb_hints.h"
#include "aether/ps_hints.h"
#include "aether/sh_hints.h"
#include "aether/zig_hints.h"
#include "aether/nim_hints.h"
#include "aether/fsharp_hints.h"
#include "aether/swift_hints.h"
#include "aether/cs_hints.h"
#include "aether/scala_hints.h"
#include "aether/julia_hints.h"
#include "aether/elixir_hints.h"
#include "aether/ocaml_hints.h"
#include "aether/pascal_hints.h"
#include "aether/perl_hints.h"
#include "aether/dart_hints.h"
#include "aether/r_hints.h"
#include "aether/haskell_hints.h"
#include "aether/c_hints.h"
#include "aether/py_hints.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/name_index.h"
#include "core/globals.h"
#include "core/type_registry.h"
#include "backend_ast/builtin.h"
#include "aether/diagnostics.h"
#include "aether/ast_prepasses.h"   /* aetherAstCollectImportedTypes (NAME-001) */
#include "aether/parser.h"
#include "vm/vm_fx_policy.h"            /* the builtins_json listing (arity, D-arity fallback) */
#include "aether/experiment.h"
#include "aether/types.h"
#include "rea/semantic.h"

/* Opaque handle kinds tracked by the textual type-flow pass. The TOON pair
 * predates MStream; `kind` was formerly a boolean named isDoc. */
#define AETHER_HANDLE_NONE (-1)
#define AETHER_HANDLE_NODE 0
#define AETHER_HANDLE_DOC 1
#define AETHER_HANDLE_MSTREAM 2

typedef struct AetherOpaqueBinding {
    char *name;
    int kind;  /* an AETHER_HANDLE_* kind, or AETHER_HANDLE_NONE: not a handle here */
    int depth; /* the brace depth it is declared at */
    int elem;  /* of a list or a map: the kind of its values, or AETHER_HANDLE_NONE */
} AetherOpaqueBinding;

typedef struct AetherOpaqueBindingTable {
    AetherOpaqueBinding *items;
    size_t count;
    size_t cap;
} AetherOpaqueBindingTable;

typedef struct AetherScalarBinding {
    char *name;
    const char *typeName; /* NULL: not a scalar the scan knows, here */
    int depth;
} AetherScalarBinding;

typedef struct AetherScalarBindingTable {
    AetherScalarBinding *items;
    size_t count;
    size_t cap;
} AetherScalarBindingTable;

static PSCAL_THREAD_LOCAL const char *g_aether_source_path = NULL;
static void reportAetherError(const char *kind, int line, const char *detail);
static PSCAL_THREAD_LOCAL int g_fxHintGiven = 0;
static int expectedOpaqueReturnKind(const char *name, size_t len, int *returnsKind);

/* The call FMT-001 wrote for a print whose text holds a template, by line and
 * text, so FX-001's hint for that line wraps the call as told and not the
 * text as written: `fx { print("orders \(orders.count)"); }` kept Swift's
 * template (a model tester's round 848). A NULL call: the warning wrote none
 * whole (a value worked out on a line above). */
typedef struct {
    int line;
    char *text;
    char *call;
} AetherFmtFix;
static PSCAL_THREAD_LOCAL AetherFmtFix g_fmtFixes[32];
static PSCAL_THREAD_LOCAL int g_fmtFixCount = 0;

static void aetherFmtFixesClear(void) {
    for (int i = 0; i < g_fmtFixCount; i++) {
        free(g_fmtFixes[i].text);
        free(g_fmtFixes[i].call);
    }
    g_fmtFixCount = 0;
}

void aetherNoteFmtFix(int line, const char *text, const char *call) {
    if (!text || g_fmtFixCount >= (int)(sizeof(g_fmtFixes) / sizeof(g_fmtFixes[0]))) return;
    AetherFmtFix *f = &g_fmtFixes[g_fmtFixCount];
    f->line = line;
    f->text = strdup(text);
    f->call = call ? strdup(call) : NULL;
    if (!f->text) {
        free(f->call);
        return;
    }
    g_fmtFixCount++;
}

/* 1 when FMT-001 flagged this line's text; *call is its whole call or NULL. */
static int aetherFmtFixFor(int line, const char *text, const char **call) {
    for (int i = 0; text && i < g_fmtFixCount; i++)
        if (g_fmtFixes[i].line == line && strcmp(g_fmtFixes[i].text, text) == 0) {
            *call = g_fmtFixes[i].call;
            return 1;
        }
    return 0;
}

/* Aether source-level type name of an opaque handle kind. */
static const char *opaqueHandleTypeName(int kind) {
    switch (kind) {
        case AETHER_HANDLE_DOC: return "ToonDoc";
        case AETHER_HANDLE_MSTREAM: return "MStream";
        default: return "ToonNode";
    }
}

/* Diagnostic code for a handle-discipline error: the TOON pair keeps TOON-001;
 * memory streams point at the MS-001 guide section. */
static const char *opaqueHandleCode(int kind) {
    return kind == AETHER_HANDLE_MSTREAM ? "MS-001" : "TOON-001";
}
static const char *expectedScalarReturnTypeName(const char *name, size_t len);
static int scalarCallIsWholeRhs(const char *nameEnd, const char *lineEnd);
static const char *skipQuotedString(const char *cursor, int *line);
static int isArithmeticChar(char ch);
static const char *previousSignificantChar(const char *lineStart, const char *cursor);
static const char *pastMatchingBracket(const char *open, const char *end);

static void freeOpaqueBindingTable(AetherOpaqueBindingTable *table) {
    size_t i;

    if (!table) {
        return;
    }
    for (i = 0; i < table->count; i++) {
        free(table->items[i].name);
    }
    free(table->items);
    table->items = NULL;
    table->count = 0;
    table->cap = 0;
}

static void freeScalarBindingTable(AetherScalarBindingTable *table) {
    size_t i;

    if (!table) {
        return;
    }
    for (i = 0; i < table->count; i++) {
        free(table->items[i].name);
    }
    free(table->items);
    table->items = NULL;
    table->count = 0;
    table->cap = 0;
}

static int ensureOpaqueBindingTable(AetherOpaqueBindingTable *table, size_t extra) {
    AetherOpaqueBinding *resized;
    size_t need;
    size_t newCap;

    if (!table) {
        return 0;
    }
    need = table->count + extra;
    if (need <= table->cap) {
        return 1;
    }
    newCap = table->cap ? table->cap * 2 : 16;
    while (newCap < need) {
        newCap *= 2;
    }
    resized = (AetherOpaqueBinding *)realloc(table->items, newCap * sizeof(AetherOpaqueBinding));
    if (!resized) {
        return 0;
    }
    table->items = resized;
    table->cap = newCap;
    return 1;
}

static int ensureScalarBindingTable(AetherScalarBindingTable *table, size_t extra) {
    AetherScalarBinding *resized;
    size_t need;
    size_t newCap;

    if (!table) {
        return 0;
    }
    need = table->count + extra;
    if (need <= table->cap) {
        return 1;
    }
    newCap = table->cap ? table->cap * 2 : 16;
    while (newCap < need) {
        newCap *= 2;
    }
    resized = (AetherScalarBinding *)realloc(table->items, newCap * sizeof(AetherScalarBinding));
    if (!resized) {
        return 0;
    }
    table->items = resized;
    table->cap = newCap;
    return 1;
}

static char *dupRange(const char *start, const char *end) {
    char *copy;
    size_t len;

    if (!start || !end || end < start) {
        return NULL;
    }
    len = (size_t)(end - start);
    copy = (char *)malloc(len + 1);
    if (!copy) {
        return NULL;
    }
    memcpy(copy, start, len);
    copy[len] = '\0';
    return copy;
}

static const char *skipInlineSpaces(const char *cursor, const char *lineEnd) {
    /* `\r`: a CRLF line's end, so `@pure\r\n` takes no argument */
    while (cursor < lineEnd && (*cursor == ' ' || *cursor == '\t' || *cursor == '\r')) {
        cursor++;
    }
    return cursor;
}

static char *sanitizeAetherSourceForSemanticScan(const char *source) {
    size_t len;
    char *copy;
    size_t i = 0;
    int inLineComment = 0;
    int inBlockComment = 0;

    if (!source) {
        return NULL;
    }
    len = strlen(source);
    copy = (char *)malloc(len + 1);
    if (!copy) {
        return NULL;
    }
    memcpy(copy, source, len + 1);

    while (i < len) {
        if (inLineComment) {
            if (copy[i] == '\n') {
                inLineComment = 0;
            } else {
                copy[i] = ' ';
            }
            i++;
            continue;
        }
        if (inBlockComment) {
            if (copy[i] == '*' && i + 1 < len && copy[i + 1] == '/') {
                copy[i] = ' ';
                copy[i + 1] = ' ';
                inBlockComment = 0;
                i += 2;
                continue;
            }
            if (copy[i] != '\n') {
                copy[i] = ' ';
            }
            i++;
            continue;
        }
        if (copy[i] == '"' || copy[i] == '\'') {
            const char *after = skipQuotedString(copy + i, NULL);
            i += (size_t)(after - (copy + i));
            continue;
        }
        if (copy[i] == '/' && i + 1 < len && copy[i + 1] == '/') {
            copy[i] = ' ';
            copy[i + 1] = ' ';
            inLineComment = 1;
            i += 2;
            continue;
        }
        if (copy[i] == '/' && i + 1 < len && copy[i + 1] == '*') {
            copy[i] = ' ';
            copy[i + 1] = ' ';
            inBlockComment = 1;
            i += 2;
            continue;
        }
        i++;
    }

    return copy;
}

static const char *skipQuotedString(const char *cursor, int *line) {
    char quote = *cursor++;

    while (*cursor) {
        if (*cursor == '\n' && line) {
            (*line)++;
        }
        if (*cursor == '\\' && cursor[1] != '\0') {
            cursor += 2;
            continue;
        }
        if (*cursor == quote) {
            cursor++;
            break;
        }
        cursor++;
    }
    return cursor;
}

/* D90: where the statement that starts at `cursor` ends, within its line:
 * just past the first `;`, `{` or `}` that is outside a string and outside
 * any `(` or `[`, or at the newline. The handle-typing scans below read a
 * `let` only at the start of what they were given, and they were given whole
 * lines, so `let a: Int = 1; let n: ToonNode = toon_parse(s);` and a function
 * written on one line were never checked: the program compiled and its
 * getters returned their fallbacks. They are now given one statement at a
 * time, and a caller that does not stop on a newline stays on the same line
 * number. A `[v; n]` literal and a call's arguments are inside brackets, so
 * they are not split; an object or map literal is split at its braces, which
 * only shortens what follows a `let name = ` the scans have already read. */
static const char *statementEndInLine(const char *cursor) {
    int depth = 0;
    while (*cursor && *cursor != '\n') {
        char c = *cursor;
        if (c == '"' || c == '\'') {
            const char *after = skipQuotedString(cursor, NULL);
            /* A string cannot hold a newline; if this one is not closed, stop
             * at the end of the line rather than run on. */
            const char *nl = cursor;
            while (*nl && *nl != '\n') nl++;
            if (after > nl) return nl;
            cursor = after;
            continue;
        }
        if (c == '(' || c == '[') {
            depth++;
        } else if (c == ')' || c == ']') {
            if (depth > 0) depth--;
        } else if (depth == 0 && (c == ';' || c == '{' || c == '}')) {
            return cursor + 1;
        }
        cursor++;
    }
    return cursor;
}

static int startsWithWord(const char *body, const char *lineEnd, const char *word) {
    size_t len = word ? strlen(word) : 0;

    if (!body || !lineEnd || !word || len == 0) {
        return 0;
    }
    if ((size_t)(lineEnd - body) < len) {
        return 0;
    }
    if (strncmp(body, word, len) != 0) {
        return 0;
    }
    if ((size_t)(lineEnd - body) == len) {
        return 1;
    }
    return isspace((unsigned char)body[len]) || body[len] == '{' || body[len] == ';';
}

static int isSupportedCostUnit(const char *start, const char *end) {
    size_t len;

    if (!start || !end || end < start) {
        return 0;
    }
    len = (size_t)(end - start);
    return (len == 2 && strncmp(start, "ns", 2) == 0) ||
           (len == 2 && strncmp(start, "us", 2) == 0) ||
           (len == 2 && strncmp(start, "ms", 2) == 0) ||
           (len == 1 && strncmp(start, "s", 1) == 0) ||
           (len == 2 && strncmp(start, "op", 2) == 0) ||
           (len == 3 && strncmp(start, "ops", 3) == 0) ||
           (len == 4 && strncmp(start, "step", 4) == 0) ||
           (len == 5 && strncmp(start, "steps", 5) == 0);
}

static int validateCostAnnotationSyntax(const char *body,
                                        const char *lineEnd,
                                        char *detail,
                                        size_t detailSize) {
    const char *cursor;
    const char *digitsStart;
    const char *digitsEnd;
    const char *unitStart;
    const char *unitEnd;
    long budget = 0;

    if (!body || !lineEnd || !detail || detailSize == 0) {
        return 0;
    }
    detail[0] = '\0';
    if (!startsWithWord(body, lineEnd, "@cost")) {
        snprintf(detail, detailSize, "internal @cost validator mismatch.");
        return 0;
    }

    cursor = skipInlineSpaces(body + 5, lineEnd);
    if (cursor >= lineEnd) {
        snprintf(detail, detailSize, "@cost requires a positive integer budget.");
        return 0;
    }
    digitsStart = cursor;
    while (cursor < lineEnd && isdigit((unsigned char)*cursor)) {
        if (budget < 100000000000000000) budget = budget * 10 + (*cursor - '0');
        cursor++;
    }
    digitsEnd = cursor;
    if (digitsEnd == digitsStart) {
        snprintf(detail, detailSize, "@cost requires a positive integer budget.");
        return 0;
    }
    if (budget <= 0) {
        snprintf(detail, detailSize, "@cost budget must be greater than zero.");
        return 0;
    }

    unitStart = skipInlineSpaces(cursor, lineEnd);
    if (unitStart >= lineEnd) {
        return 1;
    }
    unitEnd = unitStart;
    while (unitEnd < lineEnd && isalpha((unsigned char)*unitEnd)) {
        unitEnd++;
    }
    if (unitEnd == unitStart) {
        snprintf(detail, detailSize, "@cost has invalid trailing syntax.");
        return 0;
    }
    if (!isSupportedCostUnit(unitStart, unitEnd)) {
        /* The units were only in the guide (an Aether contracts battery,
         * 2026-12-02). */
        snprintf(detail,
                 detailSize,
                 "unsupported @cost unit '%.*s'.\n"
                 "hint: the units are ns, us, ms, s, op, ops, step and steps, as in `@cost 5ms`.",
                 (int)(unitEnd - unitStart),
                 unitStart);
        return 0;
    }
    cursor = skipInlineSpaces(unitEnd, lineEnd);
    if (cursor < lineEnd) {
        snprintf(detail, detailSize, "@cost has invalid trailing syntax.");
        return 0;
    }
    return 1;
}

static const char *skipAnnotationTail(const char *cursor, const char *lineEnd) {
    const char *trimmed;

    trimmed = skipInlineSpaces(cursor, lineEnd);
    if (trimmed + 1 < lineEnd && trimmed[0] == '/' && trimmed[1] == '/') {
        return lineEnd;
    }
    return trimmed;
}

static int validateContractExprAnnotation(const char *body,
                                          const char *lineEnd,
                                          const char *directive,
                                          char *detail,
                                          size_t detailSize) {
    const char *cursor;

    if (!body || !lineEnd || !directive || !detail || detailSize == 0) {
        return 0;
    }
    detail[0] = '\0';
    if (!startsWithWord(body, lineEnd, directive)) {
        snprintf(detail, detailSize, "internal %s validator mismatch.", directive);
        return 0;
    }
    cursor = skipAnnotationTail(body + strlen(directive), lineEnd);
    if (cursor >= lineEnd) {
        snprintf(detail, detailSize, "%s requires an expression.", directive);
        return 0;
    }
    return 1;
}

static int validatePureAnnotationSyntax(const char *body,
                                        const char *lineEnd,
                                        char *detail,
                                        size_t detailSize) {
    const char *cursor;

    if (!body || !lineEnd || !detail || detailSize == 0) {
        return 0;
    }
    detail[0] = '\0';
    if (!startsWithWord(body, lineEnd, "@pure")) {
        snprintf(detail, detailSize, "internal @pure validator mismatch.");
        return 0;
    }
    cursor = skipAnnotationTail(body + 5, lineEnd);
    if (cursor < lineEnd) {
        snprintf(detail, detailSize, "@pure does not take arguments.");
        return 0;
    }
    return 1;
}

/* A name declared again at the depth it already has is the same entry (two
 * parameter lists, a top-level name seen by the first pass); one declared
 * deeper is an entry of its own, and is the one found until its block ends. */
static int addOpaqueBinding(AetherOpaqueBindingTable *table, const char *name, int kind,
                            int depth) {
    size_t i;
    char *copy;

    if (!table || !name) {
        return 0;
    }
    for (i = table->count; i > 0; i--) {
        AetherOpaqueBinding *seen = &table->items[i - 1];
        if (seen->depth == depth && strcmp(seen->name, name) == 0) {
            seen->kind = kind;
            seen->elem = AETHER_HANDLE_NONE;
            return 1;
        }
    }
    if (!ensureOpaqueBindingTable(table, 1)) {
        return 0;
    }
    copy = dupRange(name, name + strlen(name));
    if (!copy) {
        return 0;
    }
    table->items[table->count].name = copy;
    table->items[table->count].kind = kind;
    table->items[table->count].depth = depth;
    table->items[table->count].elem = AETHER_HANDLE_NONE;
    table->count++;
    return 1;
}

static int addScalarBinding(AetherScalarBindingTable *table,
                            const char *name,
                            const char *typeName,
                            int depth) {
    size_t i;
    char *copy;

    if (!table || !name) {
        return 0;
    }
    for (i = table->count; i > 0; i--) {
        AetherScalarBinding *seen = &table->items[i - 1];
        if (seen->depth == depth && strcmp(seen->name, name) == 0) {
            seen->typeName = typeName;
            return 1;
        }
    }
    if (!ensureScalarBindingTable(table, 1)) {
        return 0;
    }
    copy = dupRange(name, name + strlen(name));
    if (!copy) {
        return 0;
    }
    table->items[table->count].name = copy;
    table->items[table->count].typeName = typeName;
    table->items[table->count].depth = depth;
    table->count++;
    return 1;
}

static const AetherOpaqueBinding *findOpaqueBinding(const AetherOpaqueBindingTable *table,
                                                    const char *name,
                                                    size_t len) {
    size_t i;

    if (!table || !name) {
        return NULL;
    }
    for (i = table->count; i > 0; i--) {
        const AetherOpaqueBinding *seen = &table->items[i - 1];
        if (strlen(seen->name) == len && strncmp(seen->name, name, len) == 0) {
            return seen->kind == AETHER_HANDLE_NONE ? NULL : seen;
        }
    }
    return NULL;
}

/* The entry itself, also of a name that is not a handle: a list of handles. */
static AetherOpaqueBinding *findOpaqueEntry(const AetherOpaqueBindingTable *table,
                                            const char *name, size_t len) {
    if (!table || !name) return NULL;
    for (size_t i = table->count; i > 0; i--) {
        AetherOpaqueBinding *seen = &table->items[i - 1];
        if (strlen(seen->name) == len && strncmp(seen->name, name, len) == 0) return seen;
    }
    return NULL;
}

/* The handle kind that the type text [start, end) holds as its values:
 * `ToonNode[]`, `Map[Text, ToonDoc]`. */
static int opaqueElementKind(const char *start, const char *end) {
    while (end > start && isspace((unsigned char)end[-1])) end--;
    size_t len = (size_t)(end - start);
    const char *tail = NULL;
    size_t tailLen = 0;
    if (len > 2 && end[-1] == ']' && end[-2] == '[') {
        tail = start;
        tailLen = len - 2;
    } else if (len > 5 && strncmp(start, "Map[", 4) == 0 && end[-1] == ']') {
        const char *comma = end;
        while (comma > start && *comma != ',') comma--;
        if (comma == start) return AETHER_HANDLE_NONE;
        tail = comma + 1;
        while (tail < end && isspace((unsigned char)*tail)) tail++;
        tailLen = (size_t)(end - 1 - tail);
    }
    if (tail && tailLen == 7 && strncmp(tail, "ToonDoc", 7) == 0) return AETHER_HANDLE_DOC;
    if (tail && tailLen == 8 && strncmp(tail, "ToonNode", 8) == 0) return AETHER_HANDLE_NODE;
    if (tail && tailLen == 7 && strncmp(tail, "MStream", 7) == 0) return AETHER_HANDLE_MSTREAM;
    return AETHER_HANDLE_NONE;
}

static const AetherScalarBinding *findScalarBinding(const AetherScalarBindingTable *table,
                                                    const char *name,
                                                    size_t len) {
    size_t i;

    if (!table || !name) {
        return NULL;
    }
    for (i = table->count; i > 0; i--) {
        const AetherScalarBinding *seen = &table->items[i - 1];
        if (strlen(seen->name) == len && strncmp(seen->name, name, len) == 0) {
            return seen->typeName ? seen : NULL;
        }
    }
    return NULL;
}

/* A block of depth `depth + 1` has ended: its names go. */
static void dropBindingsAbove(AetherOpaqueBindingTable *opaque, AetherScalarBindingTable *scalar,
                              int depth) {
    size_t i;
    size_t kept = 0;

    for (i = 0; i < opaque->count; i++) {
        if (opaque->items[i].depth > depth) {
            free(opaque->items[i].name);
        } else {
            opaque->items[kept++] = opaque->items[i];
        }
    }
    opaque->count = kept;
    kept = 0;
    for (i = 0; i < scalar->count; i++) {
        if (scalar->items[i].depth > depth) {
            free(scalar->items[i].name);
        } else {
            scalar->items[kept++] = scalar->items[i];
        }
    }
    scalar->count = kept;
}

/* --------------------------------------------------------------------------
 * Block-scoped textual type-flow.
 *
 * The TOON-handle and scalar tables were first collected once over the whole
 * source, then (W4) once per function, so one function's `let v: Int` no
 * longer typed another's `v`. Both still had one type for a name in all of a
 * function: `if a { let k: Int = 4; j = k; } if b { let k: Text = "x"; }` was
 * TYPE-001 ("cannot assign Text binding 'k' to Int binding 'j'"), a loop
 * variable or parameter took the type of a later `let` of its name, and a
 * `let` inside the top-level `fx` block typed the same name in every function
 * (`fn f(d: Int) -> Int { ret d + 1; }` beside `fx { let d: ToonDoc = ...; }`
 * was TOON-001). The scan now walks the source once, statement by statement,
 * with the brace depth: a name is declared at its statement, hides an outer
 * one of its name, and goes when its block ends. Top-level names are declared
 * first, because a function may stand before them. A name the scan cannot
 * type (a loop variable, a record, a scalar parameter) is declared too, as
 * unknown, so that an outer name's type is not taken for it: the AST checks
 * own it.
 * -------------------------------------------------------------------------- */

static int isBoolLiteralRange(const char *start, const char *end) {
    size_t len;

    if (!start || !end || end <= start) {
        return 0;
    }
    while (start < end && isspace((unsigned char)*start)) {
        start++;
    }
    while (end > start && isspace((unsigned char)end[-1])) {
        end--;
    }
    len = (size_t)(end - start);
    return (len == 4 && strncmp(start, "true", 4) == 0) ||
           (len == 5 && strncmp(start, "false", 5) == 0);
}

static const char *inferNumericTypeName(const char *start, const char *end) {
    const char *cursor;
    int sawDigit = 0;
    int sawDot = 0;
    int sawExp = 0;

    if (!start || !end || end <= start) {
        return NULL;
    }
    while (start < end && isspace((unsigned char)*start)) {
        start++;
    }
    while (end > start && isspace((unsigned char)end[-1])) {
        end--;
    }
    if (start >= end) {
        return NULL;
    }
    cursor = start;
    if (*cursor == '+' || *cursor == '-') {
        cursor++;
    }
    while (cursor < end) {
        if (isdigit((unsigned char)*cursor)) {
            sawDigit = 1;
            cursor++;
            continue;
        }
        if (*cursor == '.' && !sawDot && !sawExp) {
            sawDot = 1;
            cursor++;
            continue;
        }
        if ((*cursor == 'e' || *cursor == 'E') && !sawExp && sawDigit) {
            sawExp = 1;
            sawDot = 1;
            cursor++;
            if (cursor < end && (*cursor == '+' || *cursor == '-')) {
                cursor++;
            }
            continue;
        }
        return NULL;
    }
    if (!sawDigit) {
        return NULL;
    }
    return sawDot ? "Real" : "Int";
}

static const char *mergeNumericOperandTypes(const char *currentType, const char *operandType) {
    if (!operandType) {
        return NULL;
    }
    if (strcmp(operandType, "Int") != 0 && strcmp(operandType, "Real") != 0) {
        return NULL;
    }
    if (!currentType) {
        return operandType;
    }
    if (strcmp(currentType, "Real") == 0 || strcmp(operandType, "Real") == 0) {
        return "Real";
    }
    return "Int";
}

static const char *inferScalarExpressionTypeName(const char *start,
                                                 const char *end,
                                                 const AetherScalarBindingTable *scalarBindings) {
    const char *trimmedStart = start;
    const char *trimmedEnd = end;
    const char *cursor;
    const char *mergedType = NULL;
    int sawArithmetic = 0;

    if (!start || !end || end <= start) {
        return NULL;
    }
    while (trimmedStart < trimmedEnd && isspace((unsigned char)*trimmedStart)) {
        trimmedStart++;
    }
    while (trimmedEnd > trimmedStart && isspace((unsigned char)trimmedEnd[-1])) {
        trimmedEnd--;
    }
    if (trimmedEnd > trimmedStart && trimmedEnd[-1] == ';') {
        trimmedEnd--;
    }
    while (trimmedEnd > trimmedStart && isspace((unsigned char)trimmedEnd[-1])) {
        trimmedEnd--;
    }
    if (trimmedStart >= trimmedEnd) {
        return NULL;
    }

    cursor = trimmedStart;
    while (cursor < trimmedEnd) {
        const char *tokenStart;
        const char *tokenEnd;
        const char *operandType;

        while (cursor < trimmedEnd && isspace((unsigned char)*cursor)) {
            cursor++;
        }
        if (cursor >= trimmedEnd) {
            break;
        }
        if (*cursor == '"' || *cursor == '\'') {
            return NULL;
        }
        if (isArithmeticChar(*cursor)) {
            sawArithmetic = 1;
            cursor++;
            continue;
        }
        if (*cursor == '(' || *cursor == ')' || *cursor == ',') {
            cursor++;
            continue;
        }

        tokenStart = cursor;
        if (isdigit((unsigned char)*cursor) ||
            ((*cursor == '+' || *cursor == '-') &&
             cursor + 1 < trimmedEnd &&
             isdigit((unsigned char)cursor[1]))) {
            cursor++;
            while (cursor < trimmedEnd &&
                   (isdigit((unsigned char)*cursor) || *cursor == '.' ||
                    *cursor == 'e' || *cursor == 'E' ||
                    *cursor == '+' || *cursor == '-')) {
                cursor++;
            }
            tokenEnd = cursor;
            operandType = inferNumericTypeName(tokenStart, tokenEnd);
        } else if (isalpha((unsigned char)*cursor) || *cursor == '_') {
            while (cursor < trimmedEnd &&
                   (isalnum((unsigned char)*cursor) || *cursor == '_')) {
                cursor++;
            }
            tokenEnd = cursor;
            cursor = skipInlineSpaces(cursor, trimmedEnd);
            if (cursor < trimmedEnd && *cursor == '(') {
                operandType = expectedScalarReturnTypeName(tokenStart,
                                                           (size_t)(tokenEnd - tokenStart));
            } else {
                const AetherScalarBinding *binding;

                binding = findScalarBinding(scalarBindings,
                                            tokenStart,
                                            (size_t)(tokenEnd - tokenStart));
                operandType = binding ? binding->typeName : NULL;
            }
        } else {
            return NULL;
        }

        mergedType = mergeNumericOperandTypes(mergedType, operandType);
        if (!mergedType) {
            return NULL;
        }
    }

    return sawArithmetic ? mergedType : NULL;
}

static const char *inferInitializerTypeName(const char *start,
                                            const char *end,
                                            const AetherOpaqueBindingTable *opaqueBindings,
                                            const AetherScalarBindingTable *scalarBindings,
                                            int *isOpaqueDoc) {
    const char *trimmedStart = start;
    const char *trimmedEnd = end;
    const char *nameEnd;
    const AetherOpaqueBinding *opaqueBinding;
    const AetherScalarBinding *scalarBinding;
    const char *numericType;
    int returnsDoc = 0;

    if (isOpaqueDoc) {
        *isOpaqueDoc = 0;
    }
    if (!start || !end || end < start) {
        return NULL;
    }
    while (trimmedStart < trimmedEnd && isspace((unsigned char)*trimmedStart)) {
        trimmedStart++;
    }
    while (trimmedEnd > trimmedStart && isspace((unsigned char)trimmedEnd[-1])) {
        trimmedEnd--;
    }
    if (trimmedEnd > trimmedStart && trimmedEnd[-1] == ';') {
        trimmedEnd--;
    }
    while (trimmedEnd > trimmedStart && isspace((unsigned char)trimmedEnd[-1])) {
        trimmedEnd--;
    }
    if (trimmedStart >= trimmedEnd) {
        return NULL;
    }
    if (*trimmedStart == '"' && trimmedEnd[-1] == '"') {
        return "Text";
    }
    if (isBoolLiteralRange(trimmedStart, trimmedEnd)) {
        return "Bool";
    }
    numericType = inferNumericTypeName(trimmedStart, trimmedEnd);
    if (numericType) {
        return numericType;
    }
    nameEnd = trimmedStart;
    if (!(isalpha((unsigned char)*nameEnd) || *nameEnd == '_')) {
        return NULL;
    }
    while (nameEnd < trimmedEnd && (isalnum((unsigned char)*nameEnd) || *nameEnd == '_')) {
        nameEnd++;
    }
    if (nameEnd == trimmedEnd) {
        opaqueBinding = findOpaqueBinding(opaqueBindings,
                                          trimmedStart,
                                          (size_t)(trimmedEnd - trimmedStart));
        if (opaqueBinding) {
            if (isOpaqueDoc) {
                *isOpaqueDoc = opaqueBinding->kind;
            }
            return opaqueHandleTypeName(opaqueBinding->kind);
        }
        scalarBinding = findScalarBinding(scalarBindings,
                                          trimmedStart,
                                          (size_t)(trimmedEnd - trimmedStart));
        if (scalarBinding) {
            return scalarBinding->typeName;
        }
        return NULL;
    }
    if (*skipInlineSpaces(nameEnd, trimmedEnd) != '(') {
        return NULL;
    }
    if (expectedOpaqueReturnKind(trimmedStart, (size_t)(nameEnd - trimmedStart), &returnsDoc)) {
        if (isOpaqueDoc) {
            *isOpaqueDoc = returnsDoc;
        }
        return opaqueHandleTypeName(returnsDoc);
    }
    if ((size_t)(nameEnd - trimmedStart) == 7 && strncmp(trimmedStart, "ai_chat", 7) == 0) {
        return "Text";
    }
    if ((size_t)(nameEnd - trimmedStart) == 13 && strncmp(trimmedStart, "builtins_json", 13) == 0) {
        return "Text";
    }
    if ((size_t)(nameEnd - trimmedStart) == 12 && strncmp(trimmedStart, "builtin_info", 12) == 0) {
        return "Text";
    }
    if ((size_t)(nameEnd - trimmedStart) == 8 && strncmp(trimmedStart, "has_toon", 8) == 0) {
        return "Bool";
    }
    if ((size_t)(nameEnd - trimmedStart) == 6 && strncmp(trimmedStart, "has_ai", 6) == 0) {
        return "Bool";
    }
    if ((size_t)(nameEnd - trimmedStart) == 11 && strncmp(trimmedStart, "has_builtin", 11) == 0) {
        return "Bool";
    }
    return expectedScalarReturnTypeName(trimmedStart, (size_t)(nameEnd - trimmedStart));
}

/* A function's parameters, declared at its body's depth. A handle parameter
 * (`fn f(node: ToonNode)`) is a handle as much as a `let node: ToonNode` is,
 * but only `let` lines were read, so `len(node)` on a parameter compiled and
 * stopped at run time uncoded. The handles are read from a header written on
 * one line; the names alone (unknown) from one broken over lines too. */
static void declareParams(const char *fnWord, const char *lineEnd, int bodyDepth,
                          AetherOpaqueBindingTable *opaque, AetherScalarBindingTable *scalar) {
    const char *scan = fnWord;
    int parens = 0;

    while (*scan && *scan != '(' && *scan != '{' && *scan != ';') {
        scan++;
    }
    if (*scan != '(') {
        return;
    }
    while (*scan) {
        if (*scan == '"' || *scan == '\'') {
            const char *after = skipQuotedString(scan, NULL);
            scan = after > scan ? after : scan + 1;
            continue;
        }
        if (*scan == '(' || *scan == '[') {
            parens++;
        } else if (*scan == ')' || *scan == ']') {
            if (--parens == 0) {
                return;
            }
        } else if (parens == 1 && (isalpha((unsigned char)*scan) || *scan == '_')) {
            const char *nameStart = scan;
            const char *nameEnd;
            const char *colon;
            int kind = AETHER_HANDLE_NONE;

            while (isalnum((unsigned char)*scan) || *scan == '_') {
                scan++;
            }
            nameEnd = scan;
            colon = nameEnd;
            while (isspace((unsigned char)*colon)) {
                colon++;
            }
            if (*colon != ':') {
                continue;
            }
            if (colon < lineEnd) {
                const char *typeStart = skipInlineSpaces(colon + 1, lineEnd);
                const char *typeEnd = typeStart;
                size_t len;
                while (typeEnd < lineEnd && (isalnum((unsigned char)*typeEnd) || *typeEnd == '_')) {
                    typeEnd++;
                }
                len = (size_t)(typeEnd - typeStart);
                if (typeEnd < lineEnd && *typeEnd != '[') {
                    if (len == 7 && strncmp(typeStart, "ToonDoc", 7) == 0) {
                        kind = AETHER_HANDLE_DOC;
                    } else if (len == 8 && strncmp(typeStart, "ToonNode", 8) == 0) {
                        kind = AETHER_HANDLE_NODE;
                    } else if (len == 7 && strncmp(typeStart, "MStream", 7) == 0) {
                        kind = AETHER_HANDLE_MSTREAM;
                    }
                }
            }
            {
                char *name = dupRange(nameStart, nameEnd);
                if (name) {
                    addOpaqueBinding(opaque, name, kind, bodyDepth);
                    addScalarBinding(scalar, name, NULL, bodyDepth);
                    if (colon < lineEnd) {
                        const char *ts = skipInlineSpaces(colon + 1, lineEnd);
                        const char *te = ts;
                        int square = 0;
                        while (te < lineEnd && (square > 0 || (*te != ',' && *te != ')' && *te != '='))) {
                            if (*te == '[') square++;
                            if (*te == ']') square--;
                            te++;
                        }
                        AetherOpaqueBinding *entry = findOpaqueEntry(opaque, name, strlen(name));
                        if (entry) entry->elem = opaqueElementKind(ts, te);
                    }
                    free(name);
                }
            }
            /* Past the type and any default value, to the next parameter. */
            scan = colon + 1;
            {
                int depth = 0;
                while (*scan) {
                    if (*scan == '"' || *scan == '\'') {
                        const char *after = skipQuotedString(scan, NULL);
                        scan = after > scan ? after : scan + 1;
                        continue;
                    }
                    if (*scan == '(' || *scan == '[') {
                        depth++;
                    } else if (*scan == ')' || *scan == ']') {
                        if (depth == 0) {
                            break;
                        }
                        depth--;
                    } else if (*scan == ',' && depth == 0) {
                        break;
                    }
                    scan++;
                }
            }
            continue;
        }
        scan++;
    }
}

/* `let name ...` / `const name ...`, `let (a, b) = ...`: each name with the
 * type the statement gives it, or as unknown. */
static void declareLet(const char *body, const char *lineEnd, int depth,
                       AetherOpaqueBindingTable *opaque, AetherScalarBindingTable *scalar) {
    const char *scan = skipInlineSpaces(body + (startsWithWord(body, lineEnd, "const") ? 5 : 3),
                                        lineEnd);
    const char *nameStart;
    const char *nameEnd;
    const char *after;
    const char *scalarType = NULL;
    int kind = AETHER_HANDLE_NONE;
    char *name;

    if (startsWithWord(scan, lineEnd, "mut")) {
        scan = skipInlineSpaces(scan + 3, lineEnd);
    }
    if (scan < lineEnd && *scan == '(') {
        for (scan++; scan < lineEnd && *scan != ')'; scan++) {
            if (isalpha((unsigned char)*scan) || *scan == '_') {
                nameStart = scan;
                while (scan < lineEnd && (isalnum((unsigned char)*scan) || *scan == '_')) {
                    scan++;
                }
                name = dupRange(nameStart, scan);
                if (name) {
                    addOpaqueBinding(opaque, name, AETHER_HANDLE_NONE, depth);
                    addScalarBinding(scalar, name, NULL, depth);
                    free(name);
                }
                scan--;
            }
        }
        return;
    }
    nameStart = scan;
    while (scan < lineEnd && (isalnum((unsigned char)*scan) || *scan == '_')) {
        scan++;
    }
    nameEnd = scan;
    if (nameEnd == nameStart) {
        return;
    }
    after = skipInlineSpaces(scan, lineEnd);
    if (after < lineEnd && *after == ':') {
        static const char *const scalars[] = {"Text", "TOON", "Int", "Real", "Bool"};
        const char *typeStart = skipInlineSpaces(after + 1, lineEnd);
        const char *typeEnd = typeStart;
        size_t len;
        size_t i;

        while (typeEnd < lineEnd && *typeEnd != '=' && *typeEnd != ';' &&
               !isspace((unsigned char)*typeEnd)) {
            typeEnd++;
        }
        len = (size_t)(typeEnd - typeStart);
        for (i = 0; i < sizeof(scalars) / sizeof(scalars[0]); i++) {
            if (len == strlen(scalars[i]) && strncmp(typeStart, scalars[i], len) == 0) {
                scalarType = scalars[i];
            }
        }
        if (len == 7 && strncmp(typeStart, "ToonDoc", 7) == 0) {
            kind = AETHER_HANDLE_DOC;
        } else if (len == 8 && strncmp(typeStart, "ToonNode", 8) == 0) {
            kind = AETHER_HANDLE_NODE;
        } else if (len == 7 && strncmp(typeStart, "MStream", 7) == 0) {
            kind = AETHER_HANDLE_MSTREAM;
        }
    } else if (after < lineEnd && *after == '=' && lineEnd[-1] == ';') {
        /* Only a whole initializer tells the type: `"a" == b` is not a Text
         * and `toon_int_value(n) > 3` is not an Int. */
        const char *init = skipInlineSpaces(after + 1, lineEnd);
        const char *word = init;
        int whole = 1;

        while (word < lineEnd && (isalnum((unsigned char)*word) || *word == '_')) {
            word++;
        }
        if (init < lineEnd && (*init == '"' || *init == '\'')) {
            const char *past = skipQuotedString(init, NULL);
            whole = past <= lineEnd && *skipInlineSpaces(past, lineEnd) == ';';
        } else if (word > init && *skipInlineSpaces(word, lineEnd) == '(') {
            whole = scalarCallIsWholeRhs(word, lineEnd);
        }
        if (whole) {
            int isDoc = 0;
            const char *typeName = inferInitializerTypeName(init, lineEnd, opaque, scalar, &isDoc);
            if (typeName && (strcmp(typeName, "ToonDoc") == 0 ||
                             strcmp(typeName, "ToonNode") == 0 ||
                             strcmp(typeName, "MStream") == 0)) {
                kind = isDoc;
            } else if (typeName && (strcmp(typeName, "Text") == 0 ||
                                    strcmp(typeName, "TOON") == 0 ||
                                    strcmp(typeName, "Int") == 0 ||
                                    strcmp(typeName, "Real") == 0 ||
                                    strcmp(typeName, "Bool") == 0)) {
                scalarType = typeName;
            }
        }
    }
    name = dupRange(nameStart, nameEnd);
    if (name) {
        addOpaqueBinding(opaque, name, kind, depth);
        addScalarBinding(scalar, name, scalarType, depth);
        if (after < lineEnd && *after == ':') {
            const char *ts = skipInlineSpaces(after + 1, lineEnd);
            const char *te = ts;
            while (te < lineEnd && *te != '=' && *te != ';') te++;
            AetherOpaqueBinding *entry = findOpaqueEntry(opaque, name, strlen(name));
            if (entry) entry->elem = opaqueElementKind(ts, te);
        }
        free(name);
    }
}

/* `loop name in ...`: its variable, unknown, at the body's depth. */
static void declareLoopVariable(const char *body, const char *lineEnd, int bodyDepth,
                                AetherOpaqueBindingTable *opaque,
                                AetherScalarBindingTable *scalar) {
    const char *nameStart = skipInlineSpaces(body + 4, lineEnd);
    const char *nameEnd = nameStart;
    char *name;

    while (nameEnd < lineEnd && (isalnum((unsigned char)*nameEnd) || *nameEnd == '_')) {
        nameEnd++;
    }
    if (nameEnd == nameStart ||
        !startsWithWord(skipInlineSpaces(nameEnd, lineEnd), lineEnd, "in")) {
        return;
    }
    name = dupRange(nameStart, nameEnd);
    if (name) {
        const char *in = skipInlineSpaces(skipInlineSpaces(nameEnd, lineEnd) + 2, lineEnd);
        const char *inEnd = in;
        while (inEnd < lineEnd && (isalnum((unsigned char)*inEnd) || *inEnd == '_')) inEnd++;
        const AetherOpaqueBinding *list = findOpaqueEntry(opaque, in, (size_t)(inEnd - in));
        const char *tail = skipInlineSpaces(inEnd, lineEnd);
        int kind = list && tail < lineEnd && *tail == '{' ? list->elem : AETHER_HANDLE_NONE;
        addOpaqueBinding(opaque, name, kind, bodyDepth);
        addScalarBinding(scalar, name, NULL, bodyDepth);
        free(name);
    }
}

/* The brace depth after [start, end), strings aside. */
static int braceDepthAfter(const char *start, const char *end, int depth, int *lowest) {
    *lowest = depth;
    while (start < end) {
        if (*start == '"' || *start == '\'') {
            const char *after = skipQuotedString(start, NULL);
            start = after > start ? after : start + 1;
            continue;
        }
        if (*start == '{') {
            depth++;
        } else if (*start == '}') {
            if (depth > 0) depth--;
            if (depth < *lowest) *lowest = depth;
        }
        start++;
    }
    return depth;
}

/* The names a statement declares, then the depth it leaves: called after the
 * statement itself has been checked. Returns the new depth. */
static int declareStatement(const char *body, const char *lineEnd, int depth,
                            AetherOpaqueBindingTable *opaque, AetherScalarBindingTable *scalar) {
    const char *word = body;
    int lowest = depth;
    int newDepth;

    if (startsWithWord(word, lineEnd, "export")) {
        word = skipInlineSpaces(word + 6, lineEnd);
    }
    if (startsWithWord(word, lineEnd, "let") || startsWithWord(word, lineEnd, "const")) {
        declareLet(word, lineEnd, depth, opaque, scalar);
    }
    newDepth = braceDepthAfter(body, lineEnd, depth, &lowest);
    if (lowest < depth) {
        dropBindingsAbove(opaque, scalar, lowest);
    }
    if (startsWithWord(word, lineEnd, "fn")) {
        declareParams(word + 2, lineEnd, depth + 1, opaque, scalar);
    } else if (startsWithWord(word, lineEnd, "loop")) {
        declareLoopVariable(word, lineEnd, depth + 1, opaque, scalar);
    }
    return newDepth;
}

/* The top-level `let`s and `const`s, which every function can read, also one
 * that stands before them. */
static void declareTopLevelNames(const char *source, AetherOpaqueBindingTable *opaque,
                                 AetherScalarBindingTable *scalar) {
    const char *cursor = source;
    int depth = 0;

    while (cursor && *cursor) {
        const char *lineEnd = statementEndInLine(cursor);
        const char *body = skipInlineSpaces(cursor, lineEnd);
        int lowest;

        if (depth == 0 &&
            (startsWithWord(body, lineEnd, "let") || startsWithWord(body, lineEnd, "const"))) {
            declareLet(body, lineEnd, 0, opaque, scalar);
        }
        depth = braceDepthAfter(body, lineEnd, depth, &lowest);
        cursor = *lineEnd == '\n' ? lineEnd + 1 : lineEnd;
    }
}

/* A line that opens with `@name` where name is none of the four directives. */
static int isUnknownAnnotationLine(const char *body, const char *lineEnd) {
    static const char *const known[] = {"pre", "post", "pure", "cost"};
    const char *name = body + 1;
    const char *end = name;
    size_t i;

    if (!body || lineEnd - body < 2 || body[0] != '@' ||
        !(isalpha((unsigned char)name[0]) || name[0] == '_')) {
        return 0;
    }
    while (end < lineEnd && (isalnum((unsigned char)*end) || *end == '_')) {
        end++;
    }
    for (i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
        if ((size_t)(end - name) == strlen(known[i]) && strncmp(name, known[i], strlen(known[i])) == 0) {
            return 0;
        }
    }
    return 1;
}

/* `@ pre ...`: one of the four directives with a space after its `@`. */
static int aetherSpacedAnnotation(const char *body, const char *lineEnd) {
    const char *name;
    if (lineEnd - body < 3 || body[0] != '@' || (body[1] != ' ' && body[1] != '\t')) return 0;
    name = skipInlineSpaces(body + 1, lineEnd);
    return startsWithWord(name, lineEnd, "pre") || startsWithWord(name, lineEnd, "post") ||
           startsWithWord(name, lineEnd, "pure") || startsWithWord(name, lineEnd, "cost");
}

static void reportDetachedAnnotation(const char *directive, int line) {
    char detail[256];

    snprintf(detail, sizeof(detail), "%s must annotate the next function declaration.", directive);
    reportAetherError("contract", line, detail);
}

static void validateContractAnnotations(const char *source) {
    const char *cursor = source;
    int line = 1;
    int pendingPreLine = 0;
    int pendingPostLine = 0;
    int pendingPureLine = 0;
    int pendingCostLine = 0;

    while (cursor && *cursor) {
        const char *lineStart = cursor;
        const char *lineEnd = cursor;
        const char *body;
        char detail[256];

        while (*lineEnd && *lineEnd != '\n') {
            lineEnd++;
        }
        body = skipInlineSpaces(lineStart, lineEnd);

        if (startsWithWord(body, lineEnd, "@pre")) {
            if (!validateContractExprAnnotation(body, lineEnd, "@pre", detail, sizeof(detail))) {
                /* a bare `@pre` above its `fn` (a 1.2 board program's `@post`)
                 * was told nothing */
                aetherSemanticSetNextHint("write the condition on the same line, over the parameters: "
                                          "`@pre n > 0`.");
                reportAetherError("contract", line, detail);
            }
            if (pendingPreLine == 0) {
                pendingPreLine = line;
            }
        } else if (startsWithWord(body, lineEnd, "@post")) {
            if (!validateContractExprAnnotation(body, lineEnd, "@post", detail, sizeof(detail))) {
                aetherSemanticSetNextHint("write the condition on the same line, with `result` for the value the "
                                          "function gives back: `@post result >= 0`, or `@post result.0 <= "
                                          "result.1` for a tuple.");
                reportAetherError("contract", line, detail);
            }
            if (pendingPostLine == 0) {
                pendingPostLine = line;
            }
        } else if (startsWithWord(body, lineEnd, "@pure")) {
            if (!validatePureAnnotationSyntax(body, lineEnd, detail, sizeof(detail))) {
                reportAetherError("contract", line, detail);
            }
            if (pendingPureLine != 0) {
                reportAetherError("contract",
                                  line,
                                  "duplicate @pure annotation before function declaration.");
            }
            pendingPureLine = line;
        } else if (lineEnd - body >= 6 && strncmp(body, "@cost(", 6) == 0) {
            /* `@cost("O(n)")` is not the annotation form, and nothing reads it, so it
             * used to be dropped without a word (W4-27). It compiled before 1.0, so it
             * warns rather than fails (D75); `@cost (...)`, with a space, stays an
             * error below. The line still sits in the annotation run before its `fn`. */
            aetherSemanticReportCoded("ANN-001", "contract", line,
                                      "`@cost(...)` is not an annotation form, so this line is ignored. "
                                      "Write the budget after a space, `@cost 100 steps` (units ns, us, "
                                      "ms, s, op, ops, step, steps), or delete the line.",
                                      0);
        } else if (aetherSpacedAnnotation(body, lineEnd)) {
            /* `@ pre a > 5` was dropped without a word, so nothing was checked.
             * It compiled before 1.0, so it warns (D75). */
            const char *name = skipInlineSpaces(body + 1, lineEnd);
            const char *nameEnd = name;
            while (nameEnd < lineEnd && isalpha((unsigned char)*nameEnd)) nameEnd++;
            snprintf(detail, sizeof(detail),
                     "`@ %.*s` is ignored, so nothing is checked: write `@%.*s`, with no space after "
                     "the `@`.",
                     (int)(nameEnd - name), name, (int)(nameEnd - name), name);
            aetherSemanticReportCoded("ANN-001", "contract", line, detail, 0);
        } else if (isUnknownAnnotationLine(body, lineEnd)) {
            /* `@inline`, `@test`: no directive of that name exists, and the parser
             * drops the line. Same history and the same warning as `@cost(...)`. */
            const char *nameEnd = body + 1;
            while (nameEnd < lineEnd && (isalnum((unsigned char)*nameEnd) || *nameEnd == '_')) {
                nameEnd++;
            }
            snprintf(detail, sizeof(detail),
                     "unknown annotation `@%.*s` is ignored: the annotations are `@pre`, `@post`, "
                     "`@pure` and `@cost`.",
                     (int)(nameEnd - body - 1), body + 1);
            aetherSemanticReportCoded("ANN-001", "contract", line, detail, 0);
        } else if (startsWithWord(body, lineEnd, "@cost")) {
            if (!validateCostAnnotationSyntax(body, lineEnd, detail, sizeof(detail))) {
                reportAetherError("contract", line, detail);
            }
            if (pendingCostLine != 0) {
                reportAetherError("contract",
                                  line,
                                  "duplicate @cost annotation before function declaration.");
            }
            pendingCostLine = line;
        } else if (startsWithWord(body, lineEnd, "fn") ||
                   (startsWithWord(body, lineEnd, "export") &&
                    startsWithWord(skipInlineSpaces(body + 6, lineEnd), lineEnd, "fn"))) {
            /* `export fn` is the guide-canonical form inside a module body
             * (`@pure` sits above `export fn`), so it satisfies the annotation
             * the same way a bare `fn` does. */
            pendingPreLine = 0;
            pendingPostLine = 0;
            pendingPureLine = 0;
            pendingCostLine = 0;
        } else if (body < lineEnd && !(body[0] == '/' && body + 1 < lineEnd && body[1] == '/')) {
            if (pendingPreLine != 0) {
                reportDetachedAnnotation("@pre", pendingPreLine);
                pendingPreLine = 0;
            }
            if (pendingPostLine != 0) {
                reportDetachedAnnotation("@post", pendingPostLine);
                pendingPostLine = 0;
            }
            if (pendingPureLine != 0) {
                reportDetachedAnnotation("@pure", pendingPureLine);
                pendingPureLine = 0;
            }
            if (pendingCostLine != 0) {
                reportDetachedAnnotation("@cost", pendingCostLine);
                pendingCostLine = 0;
            }
        }

        if (*lineEnd == '\n') {
            line++;
            cursor = lineEnd + 1;
        } else {
            cursor = lineEnd;
        }
    }

    if (pendingPreLine != 0) {
        reportDetachedAnnotation("@pre", pendingPreLine);
    }
    if (pendingPostLine != 0) {
        reportDetachedAnnotation("@post", pendingPostLine);
    }
    if (pendingPureLine != 0) {
        reportDetachedAnnotation("@pure", pendingPureLine);
    }
    if (pendingCostLine != 0) {
        reportDetachedAnnotation("@cost", pendingCostLine);
    }
}

/* ast_stdlib.c: a prelude fn (try_read_file, ...) injected into this compile
 * that performs effects (D73). */
bool aetherStdlibPreludeIsEffectful(const char *name);

static int aetherIsEffectfulBuiltin(const char *name, size_t len) {
    /* Effectfulness is single-sourced in pscal-core. Use the *live* check
     * (pscalBuiltinNameEffectMaskLive), not the static-table-only
     * pscalBuiltinNameIsEffectful: the static table can't know about a
     * builtin an ext_builtins category, or -- since VM 2.0 Phase 7 -- a
     * dlopen plugin, registers at runtime with its own explicit effect
     * mask. A --ext-loaded plugin's builtins are already registered by the
     * time semantic analysis runs (registerAllBuiltins() happens in
     * main() before parsing/semantic analysis), so the live registry has
     * the answer; the static table alone would silently treat a
     * plugin-provided effectful builtin as pure, letting it escape both
     * the FX-001 fx-block fence and the @pure/ANN-001 purity check. Copy
     * the possibly non-terminated slice and delegate. */
    char buf[128];
    if (!name || len == 0 || len >= sizeof(buf)) {
        return 0;
    }
    memcpy(buf, name, len);
    buf[len] = '\0';
    return pscalBuiltinNameEffectMaskLive(buf) != FX_PURE ? 1 : 0;
}

static int expectedOpaqueArgKind(const char *name, size_t len, int *expectsKind) {
    if (!name || !expectsKind) {
        return 0;
    }
    if ((len == 9 && strncmp(name, "toon_root", len) == 0) ||
        (len == 10 && strncmp(name, "toon_close", len) == 0)) {
        *expectsKind = AETHER_HANDLE_DOC;
        return 1;
    }
    /* Memory-stream consumers: first argument must be an MStream handle.
     * The snake_case names are the Aether surface (D61); the engine
     * spellings stay so a raw lowering is still checked. */
    if ((len == 12 && strncmp(name, "mstream_text", len) == 0) ||
        (len == 12 && strncmp(name, "mstream_free", len) == 0) ||
        (len == 12 && strncmp(name, "mstream_save", len) == 0) ||
        (len == 14 && strncmp(name, "mstream_length", len) == 0) ||
        (len == 18 && strncmp(name, "mstream_write_text", len) == 0) ||
        (len == 18 && strncmp(name, "mstream_write_byte", len) == 0) ||
        (len == 13 && strncasecmp(name, "mstreambuffer", len) == 0) ||
        (len == 11 && strncasecmp(name, "mstreamfree", len) == 0) ||
        (len == 17 && strncasecmp(name, "mstreamsavetofile", len) == 0) ||
        (len == 19 && strncasecmp(name, "mstreamloadfromfile", len) == 0)) {
        *expectsKind = AETHER_HANDLE_MSTREAM;
        return 1;
    }
    if ((len == 8 && strncmp(name, "toon_key", len) == 0) ||
        (len == 11 && strncmp(name, "toon_key_or", len) == 0) ||
        (len == 12 && strncmp(name, "toon_has_key", len) == 0) ||
        (len == 7 && strncmp(name, "toon_at", len) == 0) ||
        (len == 11 && strncmp(name, "toon_has_at", len) == 0) ||
        (len == 8 && strncmp(name, "toon_len", len) == 0) ||
        (len == 9 && strncmp(name, "toon_keys", len) == 0) ||
        (len == 9 && strncmp(name, "toon_type", len) == 0) ||
        (len == 9 && strncmp(name, "toon_free", len) == 0) ||
        (len == 12 && strncmp(name, "toon_is_text", len) == 0) ||
        (len == 11 && strncmp(name, "toon_is_int", len) == 0) ||
        (len == 12 && strncmp(name, "toon_is_real", len) == 0) ||
        (len == 12 && strncmp(name, "toon_is_bool", len) == 0) ||
        (len == 12 && strncmp(name, "toon_is_null", len) == 0) ||
        (len == 11 && strncmp(name, "toon_is_arr", len) == 0) ||
        (len == 11 && strncmp(name, "toon_is_obj", len) == 0) ||
        (len == 15 && strncmp(name, "toon_text_value", len) == 0) ||
        (len == 14 && strncmp(name, "toon_int_value", len) == 0) ||
        (len == 15 && strncmp(name, "toon_real_value", len) == 0) ||
        (len == 15 && strncmp(name, "toon_bool_value", len) == 0) ||
        (len == 15 && strncmp(name, "toon_null_value", len) == 0) ||
        (len == 13 && strncmp(name, "toon_get_text", len) == 0) ||
        (len == 16 && strncmp(name, "toon_get_text_or", len) == 0) ||
        (len == 12 && strncmp(name, "toon_get_int", len) == 0) ||
        (len == 15 && strncmp(name, "toon_get_int_or", len) == 0) ||
        (len == 13 && strncmp(name, "toon_get_real", len) == 0) ||
        (len == 16 && strncmp(name, "toon_get_real_or", len) == 0) ||
        (len == 13 && strncmp(name, "toon_get_bool", len) == 0) ||
        (len == 16 && strncmp(name, "toon_get_bool_or", len) == 0)) {
        *expectsKind = AETHER_HANDLE_NODE;
        return 1;
    }
    return 0;
}

static const char *expectedSecondaryArgTypeName(const char *name, size_t len) {
    if ((len == 8 && strncmp(name, "toon_key", len) == 0) ||
        (len == 11 && strncmp(name, "toon_key_or", len) == 0) ||
        (len == 12 && strncmp(name, "toon_has_key", len) == 0) ||
        (len == 13 && strncmp(name, "toon_get_text", len) == 0) ||
        (len == 16 && strncmp(name, "toon_get_text_or", len) == 0) ||
        (len == 12 && strncmp(name, "toon_get_int", len) == 0) ||
        (len == 15 && strncmp(name, "toon_get_int_or", len) == 0) ||
        (len == 13 && strncmp(name, "toon_get_real", len) == 0) ||
        (len == 16 && strncmp(name, "toon_get_real_or", len) == 0) ||
        (len == 13 && strncmp(name, "toon_get_bool", len) == 0) ||
        (len == 16 && strncmp(name, "toon_get_bool_or", len) == 0)) {
        return "Text";
    }
    if ((len == 7 && strncmp(name, "toon_at", len) == 0) ||
        (len == 11 && strncmp(name, "toon_has_at", len) == 0)) {
        return "Int";
    }
    return NULL;
}

static const char *expectedPrimaryArgTypeName(const char *name, size_t len) {
    if (len == 10 && strncmp(name, "toon_parse", len) == 0) {
        return "TextOrTOON";
    }
    if (len == 15 && strncmp(name, "toon_parse_file", len) == 0) {
        return "Text";
    }
    return NULL;
}

static int expectedOpaqueReturnKind(const char *name, size_t len, int *returnsKind) {
    if (!name || !returnsKind) {
        return 0;
    }
    if ((len == 10 && strncmp(name, "toon_parse", len) == 0) ||
        (len == 15 && strncmp(name, "toon_parse_file", len) == 0)) {
        *returnsKind = AETHER_HANDLE_DOC;
        return 1;
    }
    if ((len == 9 && strncmp(name, "toon_root", len) == 0) ||
        (len == 8 && strncmp(name, "toon_key", len) == 0) ||
        (len == 11 && strncmp(name, "toon_key_or", len) == 0) ||
        (len == 9 && strncmp(name, "toon_null", len) == 0) ||
        (len == 7 && strncmp(name, "toon_at", len) == 0)) {
        *returnsKind = AETHER_HANDLE_NODE;
        return 1;
    }
    /* Memory-stream constructors are the raw vm builtin names; VM lookup is
     * case-insensitive, so match them case-insensitively here too. */
    if ((len == 11 && strncmp(name, "mstream_new", len) == 0) ||
        (len == 17 && strncmp(name, "mstream_from_text", len) == 0) ||
        (len == 12 && strncmp(name, "mstream_load", len) == 0) ||
        (len == 13 && strncasecmp(name, "mstreamcreate", len) == 0) ||
        (len == 17 && strncasecmp(name, "mstreamfromstring", len) == 0) ||
        (len == 13 && strncasecmp(name, "socketreceive", len) == 0) ||
        (len == 14 && strncmp(name, "socket_receive", len) == 0)) {
        *returnsKind = AETHER_HANDLE_MSTREAM;
        return 1;
    }
    return 0;
}

static const char *expectedScalarReturnTypeName(const char *name, size_t len) {
    if ((len == 9 && strncmp(name, "toon_type", len) == 0) ||
        (len == 13 && strncmp(name, "toon_get_text", len) == 0) ||
        (len == 16 && strncmp(name, "toon_get_text_or", len) == 0) ||
        (len == 15 && strncmp(name, "toon_text_value", len) == 0)) {
        return "Text";
    }
    if ((len == 8 && strncmp(name, "toon_len", len) == 0) ||
        (len == 12 && strncmp(name, "toon_get_int", len) == 0) ||
        (len == 15 && strncmp(name, "toon_get_int_or", len) == 0) ||
        (len == 14 && strncmp(name, "toon_int_value", len) == 0)) {
        return "Int";
    }
    if ((len == 13 && strncmp(name, "toon_get_real", len) == 0) ||
        (len == 16 && strncmp(name, "toon_get_real_or", len) == 0) ||
        (len == 15 && strncmp(name, "toon_real_value", len) == 0)) {
        return "Real";
    }
    if ((len == 13 && strncmp(name, "toon_get_bool", len) == 0) ||
        (len == 16 && strncmp(name, "toon_get_bool_or", len) == 0) ||
        (len == 15 && strncmp(name, "toon_bool_value", len) == 0) ||
        (len == 12 && strncmp(name, "toon_is_text", len) == 0) ||
        (len == 11 && strncmp(name, "toon_is_int", len) == 0) ||
        (len == 12 && strncmp(name, "toon_is_real", len) == 0) ||
        (len == 12 && strncmp(name, "toon_is_bool", len) == 0) ||
        (len == 12 && strncmp(name, "toon_is_null", len) == 0) ||
        (len == 11 && strncmp(name, "toon_is_arr", len) == 0) ||
        (len == 11 && strncmp(name, "toon_is_obj", len) == 0) ||
        (len == 12 && strncmp(name, "toon_has_key", len) == 0) ||
        (len == 11 && strncmp(name, "toon_has_at", len) == 0) ||
        (len == 15 && strncmp(name, "toon_null_value", len) == 0)) {
        return "Bool";
    }
    return NULL;
}

/* A builtin whose result type the source-level handle and scalar checks
 * above read off its name, without looking for a user function of that name. */
int aetherIsNameTypedBuiltin(const char *name) {
    int kind = 0;
    if (!name) return 0;
    size_t len = strlen(name);
    return expectedOpaqueReturnKind(name, len, &kind) ||
           expectedScalarReturnTypeName(name, len) != NULL;
}

static const char *expectedTertiaryArgTypeName(const char *name, size_t len) {
    if (len == 16 && strncmp(name, "toon_get_text_or", len) == 0) {
        return "Text";
    }
    if (len == 15 && strncmp(name, "toon_get_int_or", len) == 0) {
        return "Int";
    }
    if (len == 16 && strncmp(name, "toon_get_real_or", len) == 0) {
        return "Real";
    }
    if (len == 16 && strncmp(name, "toon_get_bool_or", len) == 0) {
        return "Bool";
    }
    return NULL;
}

/* Like reportAetherError, but the caller names the diagnostic code explicitly
 * instead of relying on aetherInferDiagnosticCode's message-pattern table. Used
 * by the scalar/opaque type-checking family below so those diagnostics always
 * carry [TYPE-001]/[TOON-001] at the emission site (the inference table keeps
 * only narrow backstop patterns for them). */
/* A hint for the next reportAetherErrorCoded, printed under its line and then
 * cleared; most of this file's diagnostics have none. */
static PSCAL_THREAD_LOCAL const char *g_aetherNextErrorHint = NULL;

void aetherSemanticSetNextHint(const char *hint) {
    g_aetherNextErrorHint = hint;
}

static void reportAetherErrorCoded(const char *code, const char *kind, int line,
                                   const char *detail) {
    const char *hint = g_aetherNextErrorHint;
    g_aetherNextErrorHint = NULL;
    /* `helper(3) + helper(4)` in a @pure fn printed the same "pure function
     * cannot call non-pure function 'helper'" twice for one line, two records
     * under --diagnostics-json (a model tester, 2026-12-02). A report that
     * repeats the last one exactly is counted, not printed again. */
    static PSCAL_THREAD_LOCAL char lastReport[512];
    static PSCAL_THREAD_LOCAL int lastLine = -1;
    char thisReport[512];
    snprintf(thisReport, sizeof(thisReport), "%s|%s|%s|%s", code ? code : "", kind ? kind : "",
             detail ? detail : "", g_aether_source_path ? g_aether_source_path : "");
    if (line == lastLine && strcmp(thisReport, lastReport) == 0) {
        pascal_semantic_error_count++;
        return;
    }
    lastLine = line;
    snprintf(lastReport, sizeof(lastReport), "%s", thisReport);
    if (code) {
        fprintf(stderr,
                "%s:%d: [%s] Aether %s error: %s\n",
                g_aether_source_path ? g_aether_source_path : "<aether>",
                line,
                code,
                kind,
                detail ? detail : "unknown error");
    } else {
        fprintf(stderr,
                "%s:%d: Aether %s error: %s\n",
                g_aether_source_path ? g_aether_source_path : "<aether>",
                line,
                kind,
                detail ? detail : "unknown error");
    }
    if (hint && *hint) fprintf(stderr, "hint: %s\n", hint);
    aetherReportGuideHelp(code);
    pascal_semantic_error_count++;
}

static void reportAetherError(const char *kind, int line, const char *detail) {
    reportAetherErrorCoded(aetherInferDiagnosticCode(kind, detail), kind, line, detail);
}

/* Like reportAetherErrorCoded, but for diagnostics that should NOT fail
 * compilation -- deliberately does not touch pascal_semantic_error_count.
 * First user: ARR-001 (array-parameter mutation with no observable caller
 * effect), which is a strong "you probably meant something else" signal but
 * not something that should block a build the way a real error does (a
 * function may legitimately mutate an array parameter as pure internal
 * scratch space and never intend the caller to see it). */
static void reportAetherWarningCoded(const char *code, const char *kind, int line,
                                     const char *detail) {
    if (code) {
        fprintf(stderr,
                "%s:%d: warning: [%s] Aether %s warning: %s\n",
                g_aether_source_path ? g_aether_source_path : "<aether>",
                line,
                code,
                kind,
                detail ? detail : "unknown warning");
    } else {
        fprintf(stderr,
                "%s:%d: warning: Aether %s warning: %s\n",
                g_aether_source_path ? g_aether_source_path : "<aether>",
                line,
                kind,
                detail ? detail : "unknown warning");
    }
    aetherReportGuideHelp(code);
}

static int parseOpaqueTypeName(const char *start, const char *end, int *kind) {
    while (start < end && isspace((unsigned char)*start)) {
        start++;
    }
    while (end > start && isspace((unsigned char)end[-1])) {
        end--;
    }
    if ((size_t)(end - start) == 7 && strncmp(start, "ToonDoc", 7) == 0) {
        if (kind) {
            *kind = AETHER_HANDLE_DOC;
        }
        return 1;
    }
    if ((size_t)(end - start) == 8 && strncmp(start, "ToonNode", 8) == 0) {
        if (kind) {
            *kind = AETHER_HANDLE_NODE;
        }
        return 1;
    }
    if ((size_t)(end - start) == 7 && strncmp(start, "MStream", 7) == 0) {
        if (kind) {
            *kind = AETHER_HANDLE_MSTREAM;
        }
        return 1;
    }
    return 0;
}

static void validateOpaqueAssignmentLine(const char *body,
                                         const char *lineEnd,
                                         int line,
                                         const AetherOpaqueBindingTable *opaqueBindings) {
    const char *lhsStart;
    const char *lhsEnd;
    const char *rhsStart;
    const char *rhsEnd;
    const AetherOpaqueBinding *rhsBinding;
    int lhsIsDoc = 0;
    char detail[256];

    if (!body || !lineEnd || !opaqueBindings) {
        return;
    }

    if (startsWithWord(body, lineEnd, "let") || startsWithWord(body, lineEnd, "const")) {
        const char *scan = body + (startsWithWord(body, lineEnd, "const") ? 5 : 3);
        const char *colon;
        const char *typeStart;
        const char *typeEnd;
        const char *equals;

        scan = skipInlineSpaces(scan, lineEnd);
        lhsStart = scan;
        while (scan < lineEnd && (isalnum((unsigned char)*scan) || *scan == '_')) {
            scan++;
        }
        lhsEnd = scan;
        colon = skipInlineSpaces(scan, lineEnd);
        if (lhsEnd == lhsStart || colon >= lineEnd || *colon != ':') {
            return;
        }
        typeStart = skipInlineSpaces(colon + 1, lineEnd);
        equals = typeStart;
        while (equals < lineEnd && *equals != '=') {
            equals++;
        }
        if (equals >= lineEnd || *equals != '=') {
            return;
        }
        typeEnd = equals;
        if (!parseOpaqueTypeName(typeStart, typeEnd, &lhsIsDoc)) {
            return;
        }
        rhsStart = skipInlineSpaces(equals + 1, lineEnd);
    } else {
        const AetherOpaqueBinding *lhsBinding;
        const char *scan = body;
        const char *equals;
        int rhsReturnsDoc = 0;

        lhsStart = scan;
        while (scan < lineEnd && (isalnum((unsigned char)*scan) || *scan == '_')) {
            scan++;
        }
        lhsEnd = scan;
        equals = skipInlineSpaces(scan, lineEnd);
        if (lhsEnd == lhsStart || equals >= lineEnd || *equals != '=') {
            return;
        }
        lhsBinding = findOpaqueBinding(opaqueBindings, lhsStart, (size_t)(lhsEnd - lhsStart));
        if (!lhsBinding) {
            return;
        }
        lhsIsDoc = lhsBinding->kind;
        rhsStart = skipInlineSpaces(equals + 1, lineEnd);
        rhsEnd = rhsStart;
        while (rhsEnd < lineEnd && (isalnum((unsigned char)*rhsEnd) || *rhsEnd == '_')) {
            rhsEnd++;
        }
        if (rhsEnd > rhsStart &&
            expectedOpaqueReturnKind(rhsStart, (size_t)(rhsEnd - rhsStart), &rhsReturnsDoc)) {
            if (rhsReturnsDoc != lhsIsDoc) {
                snprintf(detail,
                         sizeof(detail),
                         "binding for '%.*s' must use %s when initialized from '%.*s'.",
                         (int)(lhsEnd - lhsStart),
                         lhsStart,
                         opaqueHandleTypeName(rhsReturnsDoc),
                         (int)(rhsEnd - rhsStart),
                         rhsStart);
                reportAetherErrorCoded(opaqueHandleCode(rhsReturnsDoc), "type", line, detail);
            }
            return;
        }
    }

    rhsEnd = rhsStart;
    while (rhsEnd < lineEnd && (isalnum((unsigned char)*rhsEnd) || *rhsEnd == '_')) {
        rhsEnd++;
    }
    if (rhsEnd == rhsStart) {
        return;
    }
    rhsBinding = findOpaqueBinding(opaqueBindings, rhsStart, (size_t)(rhsEnd - rhsStart));
    if (!rhsBinding) {
        return;
    }
    if (rhsBinding->kind != lhsIsDoc) {
        snprintf(detail,
                 sizeof(detail),
                 "cannot assign %s handle '%.*s' to %s binding.",
                 opaqueHandleTypeName(rhsBinding->kind),
                 (int)(rhsEnd - rhsStart),
                 rhsStart,
                 opaqueHandleTypeName(lhsIsDoc));
        reportAetherErrorCoded(opaqueHandleCode(rhsBinding->kind), "type", line, detail);
    }
}

static void validateOpaqueReturnBindingLine(const char *body, const char *lineEnd, int line) {
    const char *scan;
    const char *nameEnd;
    const char *colon;
    const char *typeStart;
    const char *typeEnd;
    const char *equals;
    const char *rhsStart;
    const char *rhsEnd;
    int lhsIsDoc = 0;
    int lhsIsOpaque = 0;
    int rhsIsDoc = 0;
    char detail[256];

    if (!body || !lineEnd) {
        return;
    }
    if (!(startsWithWord(body, lineEnd, "let") || startsWithWord(body, lineEnd, "const"))) {
        return;
    }

    scan = body + (startsWithWord(body, lineEnd, "const") ? 5 : 3);
    scan = skipInlineSpaces(scan, lineEnd);
    while (scan < lineEnd && (isalnum((unsigned char)*scan) || *scan == '_')) {
        scan++;
    }
    nameEnd = scan;
    colon = skipInlineSpaces(scan, lineEnd);
    if (colon >= lineEnd || *colon != ':') {
        return;
    }
    typeStart = skipInlineSpaces(colon + 1, lineEnd);
    equals = typeStart;
    while (equals < lineEnd && *equals != '=') {
        equals++;
    }
    if (equals >= lineEnd || *equals != '=') {
        return;
    }
    typeEnd = equals;
    lhsIsOpaque = parseOpaqueTypeName(typeStart, typeEnd, &lhsIsDoc);

    rhsStart = skipInlineSpaces(equals + 1, lineEnd);
    rhsEnd = rhsStart;
    while (rhsEnd < lineEnd && (isalnum((unsigned char)*rhsEnd) || *rhsEnd == '_')) {
        rhsEnd++;
    }
    if (rhsEnd == rhsStart) {
        return;
    }

    if (!expectedOpaqueReturnKind(rhsStart, (size_t)(rhsEnd - rhsStart), &rhsIsDoc)) {
        return;
    }

    if (!lhsIsOpaque) {
        snprintf(detail,
                 sizeof(detail),
                 "binding for '%.*s' must use %s when initialized from '%.*s'.",
                 (int)(nameEnd - skipInlineSpaces(body + (startsWithWord(body, lineEnd, "const") ? 5 : 3), lineEnd)),
                 skipInlineSpaces(body + (startsWithWord(body, lineEnd, "const") ? 5 : 3), lineEnd),
                 opaqueHandleTypeName(rhsIsDoc),
                 (int)(rhsEnd - rhsStart),
                 rhsStart);
        reportAetherErrorCoded(opaqueHandleCode(rhsIsDoc), "type", line, detail);
        return;
    }

    if (lhsIsDoc != rhsIsDoc) {
        snprintf(detail,
                 sizeof(detail),
                 "binding for '%.*s' must use %s when initialized from '%.*s'.",
                 (int)(nameEnd - skipInlineSpaces(body + (startsWithWord(body, lineEnd, "const") ? 5 : 3), lineEnd)),
                 skipInlineSpaces(body + (startsWithWord(body, lineEnd, "const") ? 5 : 3), lineEnd),
                 opaqueHandleTypeName(rhsIsDoc),
                 (int)(rhsEnd - rhsStart),
                 rhsStart);
        reportAetherErrorCoded(opaqueHandleCode(rhsIsDoc), "type", line, detail);
    }
}

/* True when the call that starts at `nameEnd` (a callee name, then its
 * argument list) is the whole right-hand side: a `;` follows it.
 * `toon_int_value(c) * 1.0` is not, and neither is a call at the end of its
 * line (`toon_len(r)`, and `== 1;` on the next one): the type is the
 * expression's, which this scan cannot know; the AST checks own it. */
static int scalarCallIsWholeRhs(const char *nameEnd, const char *lineEnd) {
    const char *scan = skipInlineSpaces(nameEnd, lineEnd);
    int depth = 0;

    if (scan < lineEnd && *scan == '(') {
        while (scan < lineEnd) {
            if (*scan == '"' || *scan == '\'') {
                int ignoredLine = 0;
                scan = skipQuotedString(scan, &ignoredLine);
                if (scan > lineEnd) {
                    return 0;
                }
                continue;
            }
            if (*scan == '(') {
                depth++;
            } else if (*scan == ')' && --depth == 0) {
                scan++;
                break;
            }
            scan++;
        }
        if (depth != 0) {
            return 0;
        }
        scan = skipInlineSpaces(scan, lineEnd);
    }
    return scan < lineEnd && *scan == ';';
}

static void validateScalarReturnBindingLine(const char *body,
                                            const char *lineEnd,
                                            int line,
                                            const AetherScalarBindingTable *scalarBindings) {
    const char *scan;
    const char *nameStart;
    const char *nameEnd;
    const char *colon;
    const char *typeStart;
    const char *typeEnd;
    const char *equals;
    const char *rhsStart;
    const char *rhsEnd;
    const char *expectedType;
    const AetherScalarBinding *lhsBinding = NULL;
    char detail[256];

    if (!body || !lineEnd) {
        return;
    }
    if (startsWithWord(body, lineEnd, "let") || startsWithWord(body, lineEnd, "const")) {
        scan = body + (startsWithWord(body, lineEnd, "const") ? 5 : 3);
        scan = skipInlineSpaces(scan, lineEnd);
        nameStart = scan;
        while (scan < lineEnd && (isalnum((unsigned char)*scan) || *scan == '_')) {
            scan++;
        }
        nameEnd = scan;
        colon = skipInlineSpaces(scan, lineEnd);
        if (nameEnd == nameStart || colon >= lineEnd || *colon != ':') {
            return;
        }
        typeStart = skipInlineSpaces(colon + 1, lineEnd);
        equals = typeStart;
        while (equals < lineEnd && *equals != '=') {
            equals++;
        }
        if (equals >= lineEnd || *equals != '=') {
            return;
        }
        typeEnd = equals;
        while (typeEnd > typeStart && isspace((unsigned char)typeEnd[-1])) {
            typeEnd--;
        }
    } else {
        const char *equals;

        scan = body;
        nameStart = scan;
        while (scan < lineEnd && (isalnum((unsigned char)*scan) || *scan == '_')) {
            scan++;
        }
        nameEnd = scan;
        equals = skipInlineSpaces(scan, lineEnd);
        if (nameEnd == nameStart || equals >= lineEnd || *equals != '=') {
            return;
        }
        lhsBinding = findScalarBinding(scalarBindings, nameStart, (size_t)(nameEnd - nameStart));
        if (!lhsBinding) {
            return;
        }
        typeStart = lhsBinding->typeName;
        typeEnd = lhsBinding->typeName + strlen(lhsBinding->typeName);
        equals = skipInlineSpaces(scan, lineEnd);
        rhsStart = skipInlineSpaces(equals + 1, lineEnd);
        goto check_rhs;
    }

    rhsStart = skipInlineSpaces(equals + 1, lineEnd);
check_rhs:
    rhsEnd = rhsStart;
    while (rhsEnd < lineEnd && (isalnum((unsigned char)*rhsEnd) || *rhsEnd == '_')) {
        rhsEnd++;
    }
    if (rhsEnd == rhsStart) {
        return;
    }
    expectedType = expectedScalarReturnTypeName(rhsStart, (size_t)(rhsEnd - rhsStart));
    if (!expectedType || !scalarCallIsWholeRhs(rhsEnd, lineEnd)) {
        return;
    }
    /* An Int result widens into a Real binding, as `let x: Real = n;` does. */
    if ((size_t)(typeEnd - typeStart) == 4 && strncmp(typeStart, "Real", 4) == 0 &&
        strcmp(expectedType, "Int") == 0) {
        return;
    }
    if ((size_t)(typeEnd - typeStart) != strlen(expectedType) ||
        strncmp(typeStart, expectedType, strlen(expectedType)) != 0) {
        snprintf(detail,
                 sizeof(detail),
                 "binding for '%.*s' must use %s when initialized from '%.*s'.",
                 (int)(nameEnd - nameStart),
                 nameStart,
                 expectedType,
                 (int)(rhsEnd - rhsStart),
                 rhsStart);
        reportAetherErrorCoded("TYPE-001", "type", line, detail);
    }
}

/* Int <- Real and Real <- Int are not type errors. Real -> Int truncates, and
 * the AST pass warns NARROW-001 on it (aetherWalkNarrowing), exactly as it does
 * for a Real literal or a Real-returning call; Int -> Real widens. Only an
 * incompatible pair (Text, Bool, ...) is TYPE-001. */
static int scalarAssignPairIsNumeric(const char *lhsType, const char *rhsType) {
    return lhsType && rhsType &&
           ((strcmp(lhsType, "Int") == 0 && strcmp(rhsType, "Real") == 0) ||
            (strcmp(lhsType, "Real") == 0 && strcmp(rhsType, "Int") == 0));
}

static void validateScalarAssignmentLine(const char *body,
                                         const char *lineEnd,
                                         int line,
                                         const AetherScalarBindingTable *scalarBindings) {
    const char *scan;
    const char *lhsStart;
    const char *lhsEnd;
    const char *equals;
    const char *rhsStart;
    const char *rhsEnd;
    const char *rhsTail;
    const AetherScalarBinding *lhsBinding;
    const AetherScalarBinding *rhsBinding;
    const char *rhsExprType;
    const char *advice;
    char detail[400];

    if (!body || !lineEnd || !scalarBindings) {
        return;
    }
    if (startsWithWord(body, lineEnd, "let") || startsWithWord(body, lineEnd, "const")) {
        return;
    }

    scan = body;
    lhsStart = scan;
    while (scan < lineEnd && (isalnum((unsigned char)*scan) || *scan == '_')) {
        scan++;
    }
    lhsEnd = scan;
    equals = skipInlineSpaces(scan, lineEnd);
    if (lhsEnd == lhsStart || equals >= lineEnd || *equals != '=') {
        return;
    }

    lhsBinding = findScalarBinding(scalarBindings, lhsStart, (size_t)(lhsEnd - lhsStart));
    if (!lhsBinding) {
        return;
    }

    rhsStart = skipInlineSpaces(equals + 1, lineEnd);
    rhsEnd = rhsStart;
    while (rhsEnd < lineEnd && (isalnum((unsigned char)*rhsEnd) || *rhsEnd == '_')) {
        rhsEnd++;
    }
    if (rhsEnd == rhsStart) {
        return;
    }

    /* `flag = a` at the end of its line goes on with `== b;` on the next. */
    if (lineEnd[-1] != ';') {
        return;
    }
    rhsTail = skipInlineSpaces(rhsEnd, lineEnd);
    if (rhsTail < lineEnd && *rhsTail != ';') {
        rhsExprType = inferScalarExpressionTypeName(rhsStart, lineEnd, scalarBindings);
        if (!rhsExprType) {
            return;
        }
        if (strcmp(lhsBinding->typeName, rhsExprType) == 0 ||
            scalarAssignPairIsNumeric(lhsBinding->typeName, rhsExprType)) {
            return;
        }

        advice = aetherScalarConversionAdvice(lhsBinding->typeName, rhsExprType);
        snprintf(detail,
                 sizeof(detail),
                 "cannot assign %s expression to %s binding '%.*s'.%s%s",
                 rhsExprType,
                 lhsBinding->typeName,
                 (int)(lhsEnd - lhsStart),
                 lhsStart,
                 advice ? " " : "", advice ? advice : "");
        reportAetherErrorCoded("TYPE-001", "type", line, detail);
        return;
    }

    rhsBinding = findScalarBinding(scalarBindings, rhsStart, (size_t)(rhsEnd - rhsStart));
    if (!rhsBinding) {
        rhsExprType = inferScalarExpressionTypeName(rhsStart, lineEnd, scalarBindings);
        if (!rhsExprType) {
            return;
        }
        if (strcmp(lhsBinding->typeName, rhsExprType) == 0 ||
            scalarAssignPairIsNumeric(lhsBinding->typeName, rhsExprType)) {
            return;
        }

        advice = aetherScalarConversionAdvice(lhsBinding->typeName, rhsExprType);
        snprintf(detail,
                 sizeof(detail),
                 "cannot assign %s expression to %s binding '%.*s'.%s%s",
                 rhsExprType,
                 lhsBinding->typeName,
                 (int)(lhsEnd - lhsStart),
                 lhsStart,
                 advice ? " " : "", advice ? advice : "");
        reportAetherErrorCoded("TYPE-001", "type", line, detail);
        return;
    }
    if (strcmp(lhsBinding->typeName, rhsBinding->typeName) == 0 ||
        scalarAssignPairIsNumeric(lhsBinding->typeName, rhsBinding->typeName)) {
        return;
    }

    advice = aetherScalarConversionAdvice(lhsBinding->typeName, rhsBinding->typeName);
    snprintf(detail,
             sizeof(detail),
             "cannot assign %s binding '%.*s' to %s binding '%.*s'.%s%s",
             rhsBinding->typeName,
             (int)(rhsEnd - rhsStart),
             rhsStart,
             lhsBinding->typeName,
             (int)(lhsEnd - lhsStart),
             lhsStart,
             advice ? " " : "", advice ? advice : "");
    reportAetherErrorCoded("TYPE-001", "type", line, detail);
}

static int isArithmeticChar(char ch) {
    return ch == '+' || ch == '-' || ch == '*' || ch == '/' || ch == '%';
}

static const char *previousSignificantChar(const char *lineStart, const char *cursor) {
    const char *scan = cursor;

    while (scan > lineStart) {
        scan--;
        if (!isspace((unsigned char)*scan)) {
            return scan;
        }
    }
    return NULL;
}

static const char *nextSignificantChar(const char *cursor, const char *lineEnd) {
    const char *scan = cursor;

    while (scan < lineEnd) {
        if (!isspace((unsigned char)*scan)) {
            return scan;
        }
        scan++;
    }
    return NULL;
}

/* `Int`, `Real`, `Text` or `Bool`, a scalar a TOON handle must not stand in for. */
static int scalarTypeWord(const char *s, size_t n) {
    return (n == 3 && strncmp(s, "Int", 3) == 0) ||
           (n == 4 && (strncmp(s, "Real", 4) == 0 || strncmp(s, "Text", 4) == 0 || strncmp(s, "Bool", 4) == 0));
}

/* D90: the handle parameters of the program's own functions, so a call can
 * be checked like a builtin's. `fn count(n: ToonNode)` called with a ToonDoc
 * compiled (both lower to Int) and returned the getter's fallback. */
#define AETHER_FN_HANDLE_PARAMS_MAX 8
typedef struct {
    char *name;
    int kinds[AETHER_FN_HANDLE_PARAMS_MAX]; /* an AETHER_HANDLE_* kind, or -1 */
    unsigned char scalar[AETHER_FN_HANDLE_PARAMS_MAX]; /* Int, Real, Text or Bool (D138) */
    int count;
    int ret;       /* the handle kind it returns, or AETHER_HANDLE_NONE */
    int ambiguous; /* two functions of this name (a method, a nested fn) disagree */
} AetherFnHandleSig;

typedef struct {
    AetherFnHandleSig *items;
    size_t count;
    size_t cap;
    NameIndex names;
} AetherFnHandleSigTable;

static void freeFnHandleSigTable(AetherFnHandleSigTable *table) {
    if (!table) return;
    for (size_t i = 0; i < table->count; i++) free(table->items[i].name);
    free(table->items);
    nameIndexFree(&table->names);
    table->items = NULL;
    table->count = table->cap = 0;
}

static AetherFnHandleSig *findFnHandleSig(const AetherFnHandleSigTable *table, const char *name,
                                          size_t len) {
    if (!table) return NULL;
    for (int i = nameIndexNewest(&table->names, name, len); i >= 0; i = nameIndexOlder(&table->names, i)) {
        if (strlen(table->items[i].name) == len && strncmp(table->items[i].name, name, len) == 0)
            return &table->items[i];
    }
    return NULL;
}

/* One `fn name(p: T, ...)` statement: record it when a parameter is a handle. */
static void collectFnHandleSig(const char *body, const char *end, AetherFnHandleSigTable *table) {
    AetherFnHandleSig sig;
    const char *scan = skipInlineSpaces(body + 2, end);
    const char *nameStart = scan;
    int any = 0;

    while (scan < end && (isalnum((unsigned char)*scan) || *scan == '_')) scan++;
    if (scan == nameStart) return;
    const char *nameEnd = scan;
    scan = skipInlineSpaces(scan, end);
    if (scan >= end || *scan != '(') return;
    memset(&sig, 0, sizeof(sig));
    sig.ret = AETHER_HANDLE_NONE;
    {
        /* `) -> ToonDoc {` on the header's line. */
        const char *c = scan;
        int parens = 0;
        while (c < end) {
            if (*c == '"' || *c == '\'') {
                const char *after = skipQuotedString(c, NULL);
                c = after > c ? after : c + 1;
                continue;
            }
            if (*c == '(' || *c == '[') parens++;
            if ((*c == ')' || *c == ']') && --parens == 0) break;
            c++;
        }
        c = c < end ? skipInlineSpaces(c + 1, end) : end;
        if (c + 1 < end && c[0] == '-' && c[1] == '>') {
            const char *ts = skipInlineSpaces(c + 2, end);
            const char *te = ts;
            while (te < end && (isalnum((unsigned char)*te) || *te == '_')) te++;
            if (te >= end || *te != '[') parseOpaqueTypeName(ts, te, &sig.ret);
        }
    }
    while (scan < end && *scan != ')') {
        int kind = -1;
        int depth = 0;
        const char *pStart = skipInlineSpaces(scan + 1, end);
        const char *pEnd = pStart;
        while (pEnd < end && (isalnum((unsigned char)*pEnd) || *pEnd == '_')) pEnd++;
        const char *colon = skipInlineSpaces(pEnd, end);
        if (pEnd == pStart || colon >= end || *colon != ':') break;
        const char *typeStart = skipInlineSpaces(colon + 1, end);
        const char *typeEnd = typeStart;
        while (typeEnd < end && (isalnum((unsigned char)*typeEnd) || *typeEnd == '_')) typeEnd++;
        int scalar = 0;
        if (typeEnd < end && *typeEnd != '[') {
            size_t tl = (size_t)(typeEnd - typeStart);
            if (tl == 7 && strncmp(typeStart, "ToonDoc", 7) == 0) kind = AETHER_HANDLE_DOC;
            else if (tl == 8 && strncmp(typeStart, "ToonNode", 8) == 0) kind = AETHER_HANDLE_NODE;
            else if (tl == 7 && strncmp(typeStart, "MStream", 7) == 0) kind = AETHER_HANDLE_MSTREAM;
            else scalar = scalarTypeWord(typeStart, tl);
        }
        if (sig.count < AETHER_FN_HANDLE_PARAMS_MAX) {
            sig.scalar[sig.count] = (unsigned char)scalar;
            sig.kinds[sig.count++] = kind;
        }
        if (kind >= 0) any = 1;
        for (scan = typeEnd; scan < end; scan++) {
            if (*scan == '"' || *scan == '\'') {
                const char *after = skipQuotedString(scan, NULL);
                scan = (after > scan && after <= end) ? after - 1 : end - 1;
            } else if (*scan == '(' || *scan == '[') {
                depth++;
            } else if (*scan == ')' || *scan == ']') {
                if (depth == 0) break;
                depth--;
            } else if (*scan == ',' && depth == 0) {
                break;
            }
        }
    }
    AetherFnHandleSig *seen = findFnHandleSig(table, nameStart, (size_t)(nameEnd - nameStart));
    if (seen) {
        if (seen->count != sig.count || seen->ret != sig.ret ||
            memcmp(seen->kinds, sig.kinds, sizeof(int) * (size_t)sig.count) != 0 ||
            memcmp(seen->scalar, sig.scalar, (size_t)sig.count) != 0)
            seen->ambiguous = 1;
        return;
    }
    /* A function with no handle parameter is remembered all the same: a
     * same-named one elsewhere (a method, a nested fn) that has them must not
     * be checked against this one's calls. */
    (void)any;
    if (table->count == table->cap) {
        size_t cap = table->cap ? table->cap * 2 : 16;
        AetherFnHandleSig *grown = (AetherFnHandleSig *)realloc(table->items, cap * sizeof(*grown));
        if (!grown) return;
        table->items = grown;
        table->cap = cap;
    }
    sig.name = dupRange(nameStart, nameEnd);
    if (!sig.name || !nameIndexAdd(&table->names, sig.name, strlen(sig.name))) {
        free(sig.name);
        return;
    }
    table->items[table->count++] = sig;
}

/* The `fn` of a statement that declares a function (`export fn f(`,
 * `@pure fn f(`), or NULL. */
static const char *functionWord(const char *body, const char *end, int *exported) {
    *exported = 0;
    while (body < end && *body == '@') {
        body++;
        while (body < end && (isalnum((unsigned char)*body) || *body == '_')) body++;
        if (body < end && *body == '(') {
            const char *past = pastMatchingBracket(body, end);
            if (!past) return NULL;
            body = past;
        }
        body = skipInlineSpaces(body, end);
    }
    if (startsWithWord(body, end, "export")) {
        *exported = 1;
        body = skipInlineSpaces(body + 6, end);
    }
    return startsWithWord(body, end, "fn") ? body : NULL;
}

/* The functions of a file, or only those it exports. A type's methods are not
 * called by a bare name, so they are not among them. */
static void collectFnHandleSigs(const char *source, AetherFnHandleSigTable *table, int exportedOnly) {
    const char *cursor = source;
    int depth = 0;
    int typeDepth = -1; /* the depth of the type body being read */
    while (cursor && *cursor) {
        const char *end = statementEndInLine(cursor);
        const char *body = skipInlineSpaces(cursor, end);
        const char *typeWord = startsWithWord(body, end, "export") ? skipInlineSpaces(body + 6, end) : body;
        int exported;
        const char *word = functionWord(body, end, &exported);
        int before = depth;
        int lowest = depth;
        depth = braceDepthAfter(cursor, end, depth, &lowest);
        if (typeDepth >= 0 && lowest < typeDepth) typeDepth = -1;
        if (startsWithWord(typeWord, end, "type") && depth > before) typeDepth = depth;
        if (word && typeDepth < 0 && (exported || !exportedOnly)) collectFnHandleSig(word, end, table);
        cursor = *end == '\n' ? end + 1 : end;
    }
}

/* The handle fields of the file's record types. A field name that two types
 * give different kinds is not judged. */
typedef struct {
    char name[64];
    int kind;
    int ambiguous;
} AetherHandleField;

typedef struct {
    AetherHandleField *items;
    size_t count, cap;
} AetherHandleFieldTable;

static void addHandleField(AetherHandleFieldTable *table, const char *name, size_t len, int kind) {
    if (len == 0 || len >= sizeof(table->items[0].name)) return;
    for (size_t i = 0; i < table->count; i++) {
        if (strlen(table->items[i].name) == len && strncmp(table->items[i].name, name, len) == 0) {
            if (table->items[i].kind != kind) table->items[i].ambiguous = 1;
            return;
        }
    }
    if (table->count == table->cap) {
        size_t cap = table->cap ? table->cap * 2 : 16;
        AetherHandleField *grown = (AetherHandleField *)realloc(table->items, cap * sizeof(*grown));
        if (!grown) return;
        table->items = grown;
        table->cap = cap;
    }
    memcpy(table->items[table->count].name, name, len);
    table->items[table->count].name[len] = '\0';
    table->items[table->count].kind = kind;
    table->items[table->count].ambiguous = 0;
    table->count++;
}

static int handleFieldKind(const AetherHandleFieldTable *table, const char *name, size_t len) {
    for (size_t i = 0; table && i < table->count; i++) {
        if (strlen(table->items[i].name) == len && strncmp(table->items[i].name, name, len) == 0) {
            return table->items[i].ambiguous ? AETHER_HANDLE_NONE : table->items[i].kind;
        }
    }
    return AETHER_HANDLE_NONE;
}

static void collectHandleFields(const char *source, AetherHandleFieldTable *table, int exportedOnly) {
    const char *cursor = source;
    int depth = 0;
    int typeDepth = -1; /* the depth of the type body being read */
    while (cursor && *cursor) {
        const char *end = statementEndInLine(cursor);
        const char *body = skipInlineSpaces(cursor, end);
        const char *word = startsWithWord(body, end, "export") ? skipInlineSpaces(body + 6, end) : body;
        int lowest = depth;
        int before = depth;
        depth = braceDepthAfter(cursor, end, depth, &lowest);
        if (typeDepth >= 0 && lowest < typeDepth) typeDepth = -1;
        if (startsWithWord(word, end, "type") && depth > before) {
            typeDepth = exportedOnly && word == body ? -1 : depth;
        } else if (typeDepth >= 0 && before == typeDepth) {
            const char *ne = body;
            while (ne < end && (isalnum((unsigned char)*ne) || *ne == '_')) ne++;
            const char *colon = skipInlineSpaces(ne, end);
            if (ne > body && colon < end && *colon == ':') {
                const char *ts = skipInlineSpaces(colon + 1, end);
                const char *te = ts;
                int kind = AETHER_HANDLE_NONE;
                while (te < end && (isalnum((unsigned char)*te) || *te == '_')) te++;
                if (te >= end || *te != '[') {
                    if (!parseOpaqueTypeName(ts, te, &kind)) kind = AETHER_HANDLE_NONE;
                }
                addHandleField(table, body, (size_t)(ne - body), kind);
            }
        }
        cursor = *end == '\n' ? end + 1 : end;
    }
}

/* Past the bracket that closes the one at `open`, or NULL before `end`. */
static const char *pastMatchingBracket(const char *open, const char *end) {
    int depth = 0;
    for (const char *c = open; c < end;) {
        if (*c == '"' || *c == '\'') {
            const char *after = skipQuotedString(c, NULL);
            c = after > c ? after : c + 1;
            continue;
        }
        if (*c == '(' || *c == '[' || *c == '{') depth++;
        if ((*c == ')' || *c == ']' || *c == '}') && --depth == 0) return c + 1;
        c++;
    }
    return NULL;
}

/* What the file's `use` lines bring: functions, and the modules' names. */
typedef struct {
    AetherFnHandleSigTable fns;
    char *mods[64];
    int modCount;
} AetherImportedHandles;

typedef struct {
    const AetherOpaqueBindingTable *names;
    const AetherFnHandleSigTable *sigs;
    const AetherHandleFieldTable *fields;
    const AetherImportedHandles *imports;
} AetherHandleScope;

static int isImportedModuleName(const AetherImportedHandles *imports, const char *name, size_t len) {
    for (int i = 0; imports && i < imports->modCount; i++) {
        if (strlen(imports->mods[i]) == len && strncmp(imports->mods[i], name, len) == 0) return 1;
    }
    return 0;
}

/* The function that a call by its bare name reaches: the file's own, or an
 * imported one. */
static const AetherFnHandleSig *calledFnSig(const AetherHandleScope *scope, const char *name,
                                            size_t len) {
    const AetherFnHandleSig *sig = findFnHandleSig(scope->sigs, name, len);
    return sig || !scope->imports ? sig : findFnHandleSig(&scope->imports->fns, name, len);
}

/* The handle kind of the expression at `start`, and where it ends, when the
 * scan knows it: a variable, a call of a builtin or of the program's own
 * function, a record's field, a list's or a map's value. `*after` is the first
 * character past it; a caller checks that nothing is joined to it. */
static int opaqueExprKind(const char *start, const char *end, const AetherHandleScope *scope,
                          const char **after) {
    const char *c = start;
    int kind = AETHER_HANDLE_NONE;
    *after = start;
    while (c < end && (isalnum((unsigned char)*c) || *c == '_')) c++;
    if (c == start || isdigit((unsigned char)*start)) return AETHER_HANDLE_NONE;
    size_t len = (size_t)(c - start);
    const char *next = skipInlineSpaces(c, end);
    const AetherOpaqueBinding *entry = findOpaqueEntry(scope->names, start, len);
    int elem = entry ? entry->elem : AETHER_HANDLE_NONE;
    if (next < end && *next == '(') {
        const char *past = pastMatchingBracket(next, end);
        const AetherFnHandleSig *sig = calledFnSig(scope, start, len);
        if (!past) return AETHER_HANDLE_NONE;
        if (sig) kind = sig->ambiguous ? AETHER_HANDLE_NONE : sig->ret;
        else if (!expectedOpaqueReturnKind(start, len, &kind)) kind = AETHER_HANDLE_NONE;
        elem = AETHER_HANDLE_NONE;
        c = past;
    } else {
        kind = entry ? entry->kind : AETHER_HANDLE_NONE;
    }
    for (;;) {
        next = skipInlineSpaces(c, end);
        if (next < end && *next == '[') {
            const char *past = pastMatchingBracket(next, end);
            if (!past) return AETHER_HANDLE_NONE;
            kind = elem;
            elem = AETHER_HANDLE_NONE;
            c = past;
        } else if (next + 1 < end && *next == '.' && (isalpha((unsigned char)next[1]) || next[1] == '_')) {
            const char *fs = next + 1;
            const char *fe = fs;
            while (fe < end && (isalnum((unsigned char)*fe) || *fe == '_')) fe++;
            const char *call = skipInlineSpaces(fe, end);
            if (call < end && *call == '(') {
                /* `geo.load()` is a module's function; else it is a method. */
                const char *past = pastMatchingBracket(call, end);
                if (!past || entry || c != start + len || !isImportedModuleName(scope->imports, start, len))
                    return AETHER_HANDLE_NONE;
                const AetherFnHandleSig *sig =
                    findFnHandleSig(&scope->imports->fns, fs, (size_t)(fe - fs));
                kind = sig && !sig->ambiguous ? sig->ret : AETHER_HANDLE_NONE;
                elem = AETHER_HANDLE_NONE;
                c = past;
                continue;
            }
            kind = handleFieldKind(scope->fields, fs, (size_t)(fe - fs));
            elem = AETHER_HANDLE_NONE;
            c = fe;
        } else {
            break;
        }
    }
    *after = c;
    return kind;
}

/* `what` says where `[start, end)` goes ("call to 'toon_len' expects"). */
/* What to write for a ToonDoc given where a ToonNode is wanted, or the other way
 * round: the end of the error's sentence. */
static void handleMixupAdvice(const char *call, size_t callLen, int want, int have,
                              const char *shown, size_t shownLen, char *out, size_t size) {
    int n = (int)(shownLen > 40 ? 40 : shownLen);
    if (want == AETHER_HANDLE_NODE && have == AETHER_HANDLE_DOC) {
        bool isFree = callLen == 9 && strncmp(call, "toon_free", 9) == 0;
        snprintf(out, size, isFree ? ": close the document with `toon_close(%.*s)`."
                                   : ": take its root first, `toon_root(%.*s)`.", n, shown);
    } else if (want == AETHER_HANDLE_DOC && have == AETHER_HANDLE_NODE && callLen == 10 &&
               strncmp(call, "toon_close", 10) == 0) {
        snprintf(out, size, ": close the ToonDoc it came from; `toon_free(%.*s)` releases one node.",
                 n, shown);
    } else {
        snprintf(out, size, ".");
    }
}

static void reportHandleMixup(const char *what, int want, int have, const char *start,
                              const char *end, int line) {
    char shown[40];
    char detail[320];
    size_t len = (size_t)(end - start);
    if (len < sizeof(shown)) {
        memcpy(shown, start, len);
        shown[len] = '\0';
    } else {
        const char *e = start;
        while (e < end && (isalnum((unsigned char)*e) || *e == '_' || *e == '.')) e++;
        snprintf(shown, sizeof(shown), "%.*s%s", (int)(e - start > 30 ? 30 : e - start), start,
                 e < end && *e == '(' ? "(...)" : "[...]");
    }
    if (want == AETHER_HANDLE_NODE && have == AETHER_HANDLE_DOC)
        snprintf(detail, sizeof(detail),
                 "%s a ToonNode handle, but `%s` is ToonDoc: take its root first, `toon_root(%s)`.",
                 what, shown, shown);
    else
        snprintf(detail, sizeof(detail), "%s a %s handle, but `%s` is %s.", what,
                 opaqueHandleTypeName(want), shown, opaqueHandleTypeName(have));
    reportAetherErrorCoded(opaqueHandleCode(want), "type", line, detail);
}

/* Is the expression that ends at `after` whole: a separator follows it? */
static bool handleExprIsWhole(const char *after, const char *end) {
    const char *c = skipInlineSpaces(after, end);
    return c < end && (*c == ',' || *c == ')' || *c == ']' || *c == '}' || *c == ';');
}

static bool isBareName(const char *start, const char *end) {
    for (const char *c = start; c < end; c++)
        if (!(isalnum((unsigned char)*c) || *c == '_')) return false;
    return end > start;
}

/* D109: a handle of the wrong kind, where the older checks read a variable
 * only: `n: toon_parse(t)` in a record, `h.n = ...`, `xs[0] = ...`, a list's
 * elements, `let n: ToonNode = h.d;` and `ret`. */
static void validateHandleStatement(const char *body, const char *end, int line,
                                    const AetherHandleScope *scope, int returns) {
    const char *after;
    const char *value;
    char what[160];

    if (startsWithWord(body, end, "ret")) {
        value = skipInlineSpaces(body + 3, end);
        int kind = returns == AETHER_HANDLE_NONE ? AETHER_HANDLE_NONE
                                                 : opaqueExprKind(value, end, scope, &after);
        if (kind != AETHER_HANDLE_NONE && kind != returns && handleExprIsWhole(after, end))
            reportHandleMixup("this function returns", returns, kind, value, after, line);
        return;
    }
    if (startsWithWord(body, end, "let") || startsWithWord(body, end, "const")) {
        const char *c = skipInlineSpaces(body + (startsWithWord(body, end, "const") ? 5 : 3), end);
        const char *ns = c;
        while (c < end && (isalnum((unsigned char)*c) || *c == '_')) c++;
        const char *ne = c;
        c = skipInlineSpaces(c, end);
        if (ne == ns || c >= end || *c != ':') return;
        const char *ts = skipInlineSpaces(c + 1, end);
        const char *te = ts;
        while (te < end && *te != '=' && *te != ';') te++;
        if (te >= end || *te != '=') return;
        value = skipInlineSpaces(te + 1, end);
        int want = AETHER_HANDLE_NONE;
        const char *typeEnd = te;
        while (typeEnd > ts && isspace((unsigned char)typeEnd[-1])) typeEnd--;
        snprintf(what, sizeof(what), "'%.*s' is declared as", (int)(ne - ns > 60 ? 60 : ne - ns), ns);
        if (parseOpaqueTypeName(ts, typeEnd, &want)) {
            int kind = opaqueExprKind(value, end, scope, &after);
            /* a variable and a builtin's call have their own checks above */
            int builtin = 0;
            const char *we = value;
            while (we < end && (isalnum((unsigned char)*we) || *we == '_')) we++;
            if (we == after || expectedOpaqueReturnKind(value, (size_t)(we - value), &builtin)) return;
            if (kind != AETHER_HANDLE_NONE && kind != want && handleExprIsWhole(after, end))
                reportHandleMixup(what, want, kind, value, after, line);
            return;
        }
        want = opaqueElementKind(ts, typeEnd);
        if (want != AETHER_HANDLE_NONE && value < end && *value == '[') {
            const char *past = pastMatchingBracket(value, end);
            snprintf(what, sizeof(what), "a value of '%.*s' is", (int)(ne - ns > 60 ? 60 : ne - ns), ns);
            for (c = value + 1; past && c < past;) {
                const char *es = skipInlineSpaces(c, past);
                int kind = opaqueExprKind(es, past, scope, &after);
                if (kind != AETHER_HANDLE_NONE && kind != want && handleExprIsWhole(after, past))
                    reportHandleMixup(what, want, kind, es, after, line);
                int depth = 0;
                for (c = es; c < past; c++) {
                    if (*c == '"' || *c == '\'') {
                        const char *q = skipQuotedString(c, NULL);
                        c = q > c ? q - 1 : c;
                    } else if (*c == '(' || *c == '[' || *c == '{') {
                        depth++;
                    } else if (*c == ')' || *c == ']' || *c == '}') {
                        if (depth-- == 0) break;
                    } else if (*c == ',' && depth == 0) {
                        break;
                    }
                }
                c++;
            }
        }
        return;
    }
    /* `h.n = value;`, `xs[0] = value;`, `m["a"] = value;` */
    {
        int want;
        const char *lhs = body;
        want = opaqueExprKind(lhs, end, scope, &after);
        const char *eq = skipInlineSpaces(after, end);
        if (after > lhs && eq < end && *eq == '=' && eq + 1 < end && eq[1] != '=' &&
            want != AETHER_HANDLE_NONE && !isBareName(lhs, after)) {
            value = skipInlineSpaces(eq + 1, end);
            const char *past;
            int kind = opaqueExprKind(value, end, scope, &past);
            snprintf(what, sizeof(what), "`%.*s` is", (int)(after - lhs > 60 ? 60 : after - lhs), lhs);
            if (kind != AETHER_HANDLE_NONE && kind != want && handleExprIsWhole(past, end))
                reportHandleMixup(what, want, kind, value, past, line);
        }
    }
    /* `n: value` in a record literal, split at its brace or inside a call. */
    for (const char *c = body; c < end; c++) {
        if (*c == '"' || *c == '\'') {
            const char *q = skipQuotedString(c, NULL);
            c = q > c ? q - 1 : c;
            continue;
        }
        if (!(isalpha((unsigned char)*c) || *c == '_')) continue;
        const char *ns = c;
        while (c < end && (isalnum((unsigned char)*c) || *c == '_')) c++;
        const char *colon = skipInlineSpaces(c, end);
        const char *prev = previousSignificantChar(body, ns);
        if (colon < end && *colon == ':' && (!prev || *prev == '{' || *prev == ',')) {
            int want = handleFieldKind(scope->fields, ns, (size_t)(c - ns));
            value = skipInlineSpaces(colon + 1, end);
            int kind = want == AETHER_HANDLE_NONE ? AETHER_HANDLE_NONE
                                                  : opaqueExprKind(value, end, scope, &after);
            snprintf(what, sizeof(what), "the field '%.*s' is", (int)(c - ns > 60 ? 60 : c - ns), ns);
            if (kind != AETHER_HANDLE_NONE && kind != want && handleExprIsWhole(after, end))
                reportHandleMixup(what, want, kind, value, after, line);
        }
        c--;
    }
}

/* A call to one of the program's functions: each argument that is a bare
 * handle variable must be the handle its parameter declares. */
/* D138: a ToonDoc or ToonNode where a scalar is meant compiled, a handle being
 * the Int it lowers to: it printed or stored the handle's number. TOON-001, as
 * `let n: Int = toon_root(doc);` already is (the typed pass sees a handle
 * variable as that Int, so the checks are here). */
static void reportHandleAsScalar(int kind, const char *value, const char *after, const char *where, int line) {
    char detail[480];
    while (after > value && isspace((unsigned char)after[-1])) after--;
    snprintf(detail, sizeof(detail),
             "%s, but `%.*s` is a %s, an opaque TOON handle: read a value through a getter, "
             "`toon_get_int(node, \"key\")` (or toon_get_text, toon_get_real, toon_get_bool).",
             where, (int)(after - value > 60 ? 60 : after - value), value, opaqueHandleTypeName(kind));
    reportAetherErrorCoded("TOON-001", "type", line, detail);
}

/* `count = root;`, `let n: Int = root;` and `let xs: Int[] = [root, 5];` */
static void validateHandleAsScalar(const char *body, const char *end, int line,
                                   const AetherHandleScope *scope,
                                   const AetherScalarBindingTable *scalars) {
    const char *after;
    char where[160];
    int isConst = startsWithWord(body, end, "const");
    int isLet = isConst || startsWithWord(body, end, "let");
    const char *c = body;
    if (isLet) {
        c = skipInlineSpaces(body + (isConst ? 5 : 3), end);
        if (startsWithWord(c, end, "mut")) c = skipInlineSpaces(c + 3, end);
    }
    const char *ns = c;
    while (c < end && (isalnum((unsigned char)*c) || *c == '_')) c++;
    const char *ne = c;
    if (ne == ns || !scope || !scope->names) return;
    c = skipInlineSpaces(c, end);
    const char *ts, *te;
    int list = 0;
    if (isLet) {
        if (c >= end || *c != ':') return; /* `let r = root;`: another name for the handle */
        ts = skipInlineSpaces(c + 1, end);
        te = ts;
        while (te < end && (isalnum((unsigned char)*te) || *te == '_')) te++;
        c = te;
        if (c + 1 < end && c[0] == '[' && c[1] == ']') {
            list = 1;
            c += 2;
        }
        c = skipInlineSpaces(c, end);
    } else {
        if (findOpaqueBinding(scope->names, ns, (size_t)(ne - ns))) return;
        const AetherScalarBinding *b = scalars ? findScalarBinding(scalars, ns, (size_t)(ne - ns)) : NULL;
        if (!b || !b->typeName) return;
        ts = b->typeName;
        te = ts + strlen(ts);
    }
    if (!scalarTypeWord(ts, (size_t)(te - ts))) return;
    if (c >= end || *c != '=' || (c + 1 < end && c[1] == '=')) return;
    const char *value = skipInlineSpaces(c + 1, end);
    snprintf(where, sizeof(where), "'%.*s' is %s%.*s%s", (int)(ne - ns > 60 ? 60 : ne - ns), ns,
             list ? "a list of " : "", (int)(te - ts), ts, list ? " values" : "");
    if (!list) {
        int kind = opaqueExprKind(value, end, scope, &after);
        if ((kind == AETHER_HANDLE_DOC || kind == AETHER_HANDLE_NODE) && handleExprIsWhole(after, end))
            reportHandleAsScalar(kind, value, after, where, line);
        return;
    }
    if (value >= end || *value != '[') return;
    const char *past = pastMatchingBracket(value, end);
    for (c = value + 1; past && c < past;) {
        const char *es = skipInlineSpaces(c, past);
        int kind = opaqueExprKind(es, past, scope, &after);
        if ((kind == AETHER_HANDLE_DOC || kind == AETHER_HANDLE_NODE) && handleExprIsWhole(after, end)) {
            reportHandleAsScalar(kind, es, after, where, line);
            return;
        }
        int depth = 0;
        for (c = es; c < past; c++) {
            if (*c == '"' || *c == '\'') {
                const char *q = skipQuotedString(c, NULL);
                c = q > c ? q - 1 : c;
            } else if (*c == '(' || *c == '[' || *c == '{') {
                depth++;
            } else if (*c == ')' || *c == ']' || *c == '}') {
                if (depth-- == 0) break;
            } else if (*c == ',' && depth == 0) {
                break;
            }
        }
        c++;
    }
}

static void validateUserCallHandleArgs(const char *callName, size_t callNameLen,
                                       const char *openParen, const char *lineEnd, int line,
                                       const AetherOpaqueBindingTable *opaqueBindings,
                                       const AetherFnHandleSig *sig,
                                       const AetherHandleScope *scope) {
    char detail[256];
    const char *scan;
    int index = 0;

    if (!sig || sig->ambiguous || sig->count <= 0 || !opaqueBindings) return;
    scan = openParen + 1;
    while (scan < lineEnd && index < sig->count) {
        const char *argStart = skipInlineSpaces(scan, lineEnd);
        const char *argEnd = argStart;
        int depth = 0;
        while (argEnd < lineEnd && (isalnum((unsigned char)*argEnd) || *argEnd == '_')) argEnd++;
        const char *after = skipInlineSpaces(argEnd, lineEnd);
        if (argEnd > argStart && after < lineEnd && (*after == ',' || *after == ')') &&
            sig->kinds[index] >= 0) {
            const AetherOpaqueBinding *binding =
                findOpaqueBinding(opaqueBindings, argStart, (size_t)(argEnd - argStart));
            if (binding && binding->kind != sig->kinds[index]) {
                char advice[160];
                handleMixupAdvice(callName, callNameLen, sig->kinds[index], binding->kind, argStart,
                                  (size_t)(argEnd - argStart), advice, sizeof(advice));
                snprintf(detail, sizeof(detail),
                         "call to '%.*s' expects a %s handle, but '%.*s' is %s%s",
                         (int)(callNameLen > 60 ? 60 : callNameLen), callName,
                         opaqueHandleTypeName(sig->kinds[index]),
                         (int)(argEnd - argStart > 40 ? 40 : argEnd - argStart), argStart,
                         opaqueHandleTypeName(binding->kind), advice);
                reportAetherErrorCoded(opaqueHandleCode(sig->kinds[index]), "type", line, detail);
            }
        } else if (sig->kinds[index] >= 0) {
            const char *past;
            int kind = opaqueExprKind(argStart, lineEnd, scope, &past);
            if (kind != AETHER_HANDLE_NONE && kind != sig->kinds[index] &&
                handleExprIsWhole(past, lineEnd)) {
                snprintf(detail, sizeof(detail), "call to '%.*s' expects",
                         (int)(callNameLen > 60 ? 60 : callNameLen), callName);
                reportHandleMixup(detail, sig->kinds[index], kind, argStart, past, line);
            }
        } else if (sig->scalar[index]) {
            /* D138: `count(root)` into `fn count(n: Int)` passed the handle's number. */
            const char *past;
            int kind = opaqueExprKind(argStart, lineEnd, scope, &past);
            if ((kind == AETHER_HANDLE_DOC || kind == AETHER_HANDLE_NODE) && handleExprIsWhole(past, lineEnd)) {
                snprintf(detail, sizeof(detail), "this parameter of '%.*s' is not a handle",
                         (int)(callNameLen > 60 ? 60 : callNameLen), callName);
                reportHandleAsScalar(kind, argStart, past, detail, line);
            }
        }
        /* On to the `,` that ends this argument, or the call's `)`. */
        for (scan = argStart; scan < lineEnd; scan++) {
            if (*scan == '"' || *scan == '\'') {
                const char *past = skipQuotedString(scan, NULL);
                scan = (past > scan && past <= lineEnd) ? past - 1 : lineEnd - 1;
            } else if (*scan == '(' || *scan == '[') {
                depth++;
            } else if (*scan == ')' || *scan == ']') {
                if (depth == 0) return;
                depth--;
            } else if (*scan == ',' && depth == 0) {
                break;
            }
        }
        scan++;
        index++;
    }
}

static void validateOpaqueCallKind(const char *callName,
                                   size_t callNameLen,
                                   const char *openParen,
                                   const char *lineEnd,
                                   int line,
                                   const AetherOpaqueBindingTable *opaqueBindings,
                                   const AetherHandleScope *scope) {
    const char *argStart;
    const char *argEnd;
    const AetherOpaqueBinding *binding;
    int expectsDoc = 0;
    char detail[256];

    if (!callName || !openParen || !lineEnd || !opaqueBindings) {
        return;
    }
    if (!expectedOpaqueArgKind(callName, callNameLen, &expectsDoc)) {
        return;
    }
    argStart = skipInlineSpaces(openParen + 1, lineEnd);
    argEnd = argStart;
    while (argEnd < lineEnd && (isalnum((unsigned char)*argEnd) || *argEnd == '_')) {
        argEnd++;
    }
    if (argEnd == argStart) {
        return;
    }
    {
        /* Not a bare variable: a call, a field, a value of a list or a map (D109). */
        const char *next = skipInlineSpaces(argEnd, lineEnd);
        if (next < lineEnd && (*next == '(' || *next == '.' || *next == '[')) {
            const char *past;
            int kind = opaqueExprKind(argStart, lineEnd, scope, &past);
            if (kind != AETHER_HANDLE_NONE && kind != expectsDoc && handleExprIsWhole(past, lineEnd)) {
                snprintf(detail, sizeof(detail), "call to '%.*s' expects",
                         (int)(callNameLen > 60 ? 60 : callNameLen), callName);
                reportHandleMixup(detail, expectsDoc, kind, argStart, past, line);
            }
            return;
        }
    }
    binding = findOpaqueBinding(opaqueBindings, argStart, (size_t)(argEnd - argStart));
    if (!binding) {
        return;
    }
    if (binding->kind != expectsDoc) {
        char advice[160];
        handleMixupAdvice(callName, callNameLen, expectsDoc, binding->kind, argStart,
                          (size_t)(argEnd - argStart), advice, sizeof(advice));
        snprintf(detail, sizeof(detail), "call to '%.*s' expects a %s handle, but '%.*s' is %s%s",
                 (int)(callNameLen > 60 ? 60 : callNameLen), callName,
                 opaqueHandleTypeName(expectsDoc),
                 (int)(argEnd - argStart > 40 ? 40 : argEnd - argStart), argStart,
                 opaqueHandleTypeName(binding->kind), advice);
        reportAetherErrorCoded(opaqueHandleCode(expectsDoc), "type", line, detail);
    }
}

/* LEN-001 at compile time: `len(n)` / `length(n)` on a variable declared as an
 * opaque handle. It compiled and stopped at run time with the engine's
 * uncoded "Length expects a string or array argument."; the type oracle sees
 * a handle variable only as the Int it is lowered to, so the check lives here
 * with the handle bindings. */
static void validateLengthOfHandle(const char *callName,
                                   size_t callNameLen,
                                   const char *openParen,
                                   const char *lineEnd,
                                   int line,
                                   const AetherOpaqueBindingTable *opaqueBindings) {
    const char *argStart;
    const char *argEnd;
    const char *after;
    const AetherOpaqueBinding *binding;
    char detail[320];

    if (!callName || !openParen || !lineEnd || !opaqueBindings) {
        return;
    }
    if (!((callNameLen == 3 && strncmp(callName, "len", 3) == 0) ||
          (callNameLen == 6 && strncmp(callName, "length", 6) == 0))) {
        return;
    }
    argStart = skipInlineSpaces(openParen + 1, lineEnd);
    argEnd = argStart;
    while (argEnd < lineEnd && (isalnum((unsigned char)*argEnd) || *argEnd == '_')) {
        argEnd++;
    }
    after = skipInlineSpaces(argEnd, lineEnd);
    if (argEnd == argStart || after >= lineEnd || *after != ')') {
        return;
    }
    binding = findOpaqueBinding(opaqueBindings, argStart, (size_t)(argEnd - argStart));
    if (!binding) {
        return;
    }
    if (binding->kind == AETHER_HANDLE_MSTREAM) {
        snprintf(detail, sizeof(detail),
                 "`%.*s` counts an array, a Text or a map, and '%.*s' is an MStream: its size "
                 "in bytes is `mstream_length(%.*s)`.",
                 (int)callNameLen, callName, (int)(argEnd - argStart), argStart,
                 (int)(argEnd - argStart), argStart);
    } else if (binding->kind == AETHER_HANDLE_DOC) {
        snprintf(detail, sizeof(detail),
                 "`%.*s` counts an array, a Text or a map, and '%.*s' is a ToonDoc: count its "
                 "root array with `toon_len(toon_root(%.*s))`.",
                 (int)callNameLen, callName, (int)(argEnd - argStart), argStart,
                 (int)(argEnd - argStart), argStart);
    } else {
        snprintf(detail, sizeof(detail),
                 "`%.*s` counts an array, a Text or a map, and '%.*s' is a ToonNode: count a "
                 "TOON array with `toon_len(%.*s)`.",
                 (int)callNameLen, callName, (int)(argEnd - argStart), argStart,
                 (int)(argEnd - argStart), argStart);
    }
    reportAetherErrorCoded(opaqueHandleCode(binding->kind), "type", line, detail);
}

static void validateSecondaryHelperArgType(const char *callName,
                                           size_t callNameLen,
                                           const char *openParen,
                                           const char *lineEnd,
                                           int line,
                                           const AetherScalarBindingTable *scalarBindings) {
    const char *expectedType;
    const char *cursor;
    const char *secondStart;
    const char *secondEnd;
    const AetherScalarBinding *binding;
    int depth = 0;
    char detail[256];

    if (!callName || !openParen || !lineEnd || !scalarBindings) {
        return;
    }
    expectedType = expectedSecondaryArgTypeName(callName, callNameLen);
    if (!expectedType) {
        return;
    }

    cursor = openParen + 1;
    while (cursor < lineEnd && *cursor) {
        if (*cursor == '"' || *cursor == '\'') {
            int ignoredLine = line;
            cursor = skipQuotedString(cursor, &ignoredLine);
            continue;
        }
        if (*cursor == '(') {
            depth++;
        } else if (*cursor == ')') {
            if (depth == 0) {
                return;
            }
            depth--;
        } else if (*cursor == ',' && depth == 0) {
            cursor++;
            break;
        }
        cursor++;
    }
    if (cursor >= lineEnd) {
        return;
    }

    secondStart = skipInlineSpaces(cursor, lineEnd);
    secondEnd = secondStart;
    while (secondEnd < lineEnd && (isalnum((unsigned char)*secondEnd) || *secondEnd == '_')) {
        secondEnd++;
    }
    if (secondEnd == secondStart) {
        return;
    }

    binding = findScalarBinding(scalarBindings, secondStart, (size_t)(secondEnd - secondStart));
    if (!binding) {
        return;
    }
    if (strcmp(binding->typeName, expectedType) == 0) {
        return;
    }

    snprintf(detail,
             sizeof(detail),
             "call to '%.*s' expects a %s second argument, but '%.*s' is %s.",
             (int)callNameLen,
             callName,
             expectedType,
             (int)(secondEnd - secondStart),
             secondStart,
             binding->typeName);
    reportAetherErrorCoded("TOON-001", "type", line, detail);
}

static void validateTertiaryHelperArgType(const char *callName,
                                          size_t callNameLen,
                                          const char *openParen,
                                          const char *lineEnd,
                                          int line,
                                          const AetherScalarBindingTable *scalarBindings) {
    const char *expectedType;
    const char *cursor;
    const char *thirdStart = NULL;
    const char *thirdEnd = NULL;
    const AetherScalarBinding *binding;
    int depth = 0;
    int commaCount = 0;
    char detail[256];

    if (!callName || !openParen || !lineEnd || !scalarBindings) {
        return;
    }
    expectedType = expectedTertiaryArgTypeName(callName, callNameLen);
    if (!expectedType) {
        return;
    }

    cursor = openParen + 1;
    while (cursor < lineEnd && *cursor) {
        if (*cursor == '"' || *cursor == '\'') {
            int ignoredLine = line;
            cursor = skipQuotedString(cursor, &ignoredLine);
            continue;
        }
        if (*cursor == '(') {
            depth++;
        } else if (*cursor == ')') {
            if (depth == 0) {
                if (thirdStart) {
                    thirdEnd = cursor;
                }
                break;
            }
            depth--;
        } else if (*cursor == ',' && depth == 0) {
            commaCount++;
            if (commaCount == 2) {
                thirdStart = skipInlineSpaces(cursor + 1, lineEnd);
            } else if (commaCount > 2) {
                break;
            }
        }
        cursor++;
    }
    if (!thirdStart || !thirdEnd || thirdStart >= thirdEnd) {
        return;
    }

    while (thirdEnd > thirdStart && isspace((unsigned char)thirdEnd[-1])) {
        thirdEnd--;
    }
    while (thirdStart < thirdEnd && isspace((unsigned char)*thirdStart)) {
        thirdStart++;
    }
    if (thirdEnd == thirdStart) {
        return;
    }

    {
        const char *identEnd = thirdStart;
        while (identEnd < thirdEnd && (isalnum((unsigned char)*identEnd) || *identEnd == '_')) {
            identEnd++;
        }
        if (identEnd != thirdEnd) {
            return;
        }
        binding = findScalarBinding(scalarBindings, thirdStart, (size_t)(thirdEnd - thirdStart));
    }
    if (!binding) {
        return;
    }
    if (strcmp(binding->typeName, expectedType) == 0) {
        return;
    }

    snprintf(detail,
             sizeof(detail),
             "call to '%.*s' expects a %s third argument, but '%.*s' is %s.",
             (int)callNameLen,
             callName,
             expectedType,
             (int)(thirdEnd - thirdStart),
             thirdStart,
             binding->typeName);
    reportAetherErrorCoded("TOON-001", "type", line, detail);
}

static void validatePrimaryHelperArgType(const char *callName,
                                         size_t callNameLen,
                                         const char *openParen,
                                         const char *lineEnd,
                                         int line,
                                         const AetherScalarBindingTable *scalarBindings) {
    const char *expectedType;
    const char *argStart;
    const char *argEnd;
    const AetherScalarBinding *binding;
    const char *expectedLabel;
    int matches = 0;
    char detail[256];

    if (!callName || !openParen || !lineEnd || !scalarBindings) {
        return;
    }
    expectedType = expectedPrimaryArgTypeName(callName, callNameLen);
    if (!expectedType) {
        return;
    }

    argStart = skipInlineSpaces(openParen + 1, lineEnd);
    argEnd = argStart;
    while (argEnd < lineEnd && (isalnum((unsigned char)*argEnd) || *argEnd == '_')) {
        argEnd++;
    }
    if (argEnd == argStart) {
        return;
    }

    binding = findScalarBinding(scalarBindings, argStart, (size_t)(argEnd - argStart));
    if (!binding) {
        return;
    }

    if (strcmp(expectedType, "TextOrTOON") == 0) {
        matches = strcmp(binding->typeName, "Text") == 0 || strcmp(binding->typeName, "TOON") == 0;
        expectedLabel = "Text or TOON";
    } else {
        matches = strcmp(binding->typeName, expectedType) == 0;
        expectedLabel = expectedType;
    }
    if (matches) {
        return;
    }

    snprintf(detail,
             sizeof(detail),
             "call to '%.*s' expects a %s first argument, but '%.*s' is %s.",
             (int)callNameLen,
             callName,
             expectedLabel,
             (int)(argEnd - argStart),
             argStart,
             binding->typeName);
    reportAetherErrorCoded("TOON-001", "type", line, detail);
}

/* D138: `root == 0` compared the handle's number, and `println(root)` printed it. */
static void validateHandleCompareOrPrint(const char *lineStart, const char *lineEnd, const char *name,
                                         size_t nameLen, const char *prevSig, const char *nextSig, int line,
                                         const AetherOpaqueBinding *binding) {
    if (!binding || (binding->kind != AETHER_HANDLE_DOC && binding->kind != AETHER_HANDLE_NODE)) return;
    char where[200];
    int number = 0;
    if (nextSig && nextSig + 1 < lineEnd && (nextSig[0] == '=' || nextSig[0] == '!') && nextSig[1] == '=') {
        const char *o = skipInlineSpaces(nextSig + 2, lineEnd);
        if (o < lineEnd && *o == '-') o++;
        number = o < lineEnd && isdigit((unsigned char)*o);
    } else if (prevSig && *prevSig == '=' && prevSig > lineStart && (prevSig[-1] == '=' || prevSig[-1] == '!')) {
        const char *o = prevSig - 2;
        while (o > lineStart && isspace((unsigned char)*o)) o--;
        number = o >= lineStart && isdigit((unsigned char)*o);
    }
    if (number) {
        reportHandleAsScalar(binding->kind, name, name + nameLen, "this compares with a number", line);
        return;
    }
    if (!prevSig || !nextSig || !(*prevSig == '(' || *prevSig == ',') || !(*nextSig == ')' || *nextSig == ','))
        return;
    /* the call around this argument */
    int depth = 0;
    const char *o = name;
    while (o > lineStart) {
        o--;
        if (*o == ')' || *o == ']') depth++;
        else if (*o == '(' || *o == '[') {
            if (depth == 0) break;
            depth--;
        }
    }
    if (o <= lineStart && *o != '(') return;
    if (*o != '(') return;
    const char *ce = o;
    while (ce > lineStart && isspace((unsigned char)ce[-1])) ce--;
    const char *cs = ce;
    while (cs > lineStart && (isalnum((unsigned char)cs[-1]) || cs[-1] == '_')) cs--;
    size_t cl = (size_t)(ce - cs);
    if (cs > lineStart && cs[-1] == '.') return;
    if (!((cl == 7 && strncmp(cs, "println", 7) == 0) || (cl == 5 && strncmp(cs, "print", 5) == 0))) return;
    snprintf(where, sizeof(where), "`%.*s` prints its arguments", (int)cl, cs);
    reportHandleAsScalar(binding->kind, name, name + nameLen, where, line);
}

typedef enum { AETHER_SCAN_HANDLES, AETHER_SCAN_REST } AetherScanWhat;

static void validateAetherSource(const char *source,
                                 AetherOpaqueBindingTable *opaqueBindings,
                                 AetherScalarBindingTable *scalarBindings,
                                 const AetherFnHandleSigTable *fnHandleSigs,
                                 const AetherHandleFieldTable *handleFields,
                                 const AetherImportedHandles *imports, AetherScanWhat what) {
    /* Textual TOON handle-typing / scalar-flow pass. The fx effect fence and
     * @pure purity checks that used to live in this line scan moved to the AST
     * walk (aetherValidateEffectsAndPurity); this scan keeps only the checks
     * that are still line-oriented by design. The tables hold the top-level
     * names when it starts, and the names in scope as it goes. A handle of the
     * wrong kind is looked for in the text whose split calls are joined, the
     * rest in the text as it is written, and not in a module. */
    const bool handlesOnly = what == AETHER_SCAN_HANDLES;
    const bool noHandles = what == AETHER_SCAN_REST;
    const char *cursor = source;
    int line = 1;
    int depth = 0;
    const AetherHandleScope handles = { opaqueBindings, fnHandleSigs, handleFields, imports };
    /* What the functions around the statement return, by their bodies' depth. */
    struct { int depth, kind; } returns[32];
    int returnsCount = 0;

    while (*cursor) {
        const char *lineStart = cursor;
        /* One statement, not one line (D90): see statementEndInLine. */
        const char *lineEnd = statementEndInLine(cursor);
        const char *body;
        const char *scan;
        const char *lastWord = NULL;
        size_t lastWordLen = 0;

        body = skipInlineSpaces(lineStart, lineEnd);
        if (!noHandles) {
            validateOpaqueAssignmentLine(body, lineEnd, line, opaqueBindings);
            validateOpaqueReturnBindingLine(body, lineEnd, line);
        }
        if (!handlesOnly) {
            validateScalarReturnBindingLine(body, lineEnd, line, scalarBindings);
            validateScalarAssignmentLine(body, lineEnd, line, scalarBindings);
            validateHandleAsScalar(body, lineEnd, line, &handles, scalarBindings);
        }
        if (!noHandles)
            validateHandleStatement(body, lineEnd, line, &handles,
                                returnsCount > 0 ? returns[returnsCount - 1].kind : AETHER_HANDLE_NONE);

        scan = lineStart;
        while (scan < lineEnd) {
            if (scan[0] == '/' && scan + 1 < lineEnd && scan[1] == '/') {
                break;
            }
            if (*scan == '"' || *scan == '\'') {
                int ignoredLine = line;
                scan = skipQuotedString(scan, &ignoredLine);
                continue;
            }
            if (*scan == '{' || *scan == '}') {
                lastWord = NULL;
                lastWordLen = 0;
                scan++;
                continue;
            }
            if (isalpha((unsigned char)*scan) || *scan == '_') {
                const char *start = scan;
                const char *afterName;
                size_t nameLen;

                scan++;
                while (scan < lineEnd && (isalnum((unsigned char)*scan) || *scan == '_')) {
                    scan++;
                }
                afterName = skipInlineSpaces(scan, lineEnd);
                nameLen = (size_t)(scan - start);

                if (*afterName == '(' &&
                    !(lastWordLen == 2 && strncmp(lastWord, "fn", 2) == 0)) {
                    /* The program's own `fn toon_len(...)` is not the builtin. */
                    if (!noHandles && !calledFnSig(&handles, start, nameLen))
                        validateOpaqueCallKind(start,
                                               nameLen,
                                               afterName,
                                               lineEnd,
                                               line,
                                               opaqueBindings,
                                               &handles);
                    {
                        /* `p.count(doc)` is a method, not the free fn `count`. */
                        const char *before = previousSignificantChar(lineStart, start);
                        const AetherFnHandleSig *sig = NULL;
                        if (!(before && *before == '.')) {
                            sig = calledFnSig(&handles, start, nameLen);
                        } else if (imports) {
                            /* `geo.load(doc)`: a module's function. */
                            const char *me = before;
                            while (me > lineStart && isspace((unsigned char)me[-1])) me--;
                            const char *ms = me;
                            while (ms > lineStart && (isalnum((unsigned char)ms[-1]) || ms[-1] == '_')) ms--;
                            if (ms < me && !(ms > lineStart && ms[-1] == '.') &&
                                isImportedModuleName(imports, ms, (size_t)(me - ms)) &&
                                !findOpaqueEntry(opaqueBindings, ms, (size_t)(me - ms)))
                                sig = findFnHandleSig(&imports->fns, start, nameLen);
                        }
                        if (!noHandles)
                            validateUserCallHandleArgs(start, nameLen, afterName, lineEnd, line,
                                                       opaqueBindings, sig, &handles);
                    }
                    if (!handlesOnly) {
                    validateLengthOfHandle(start,
                                           nameLen,
                                           afterName,
                                           lineEnd,
                                           line,
                                           opaqueBindings);
                    validatePrimaryHelperArgType(start,
                                                 nameLen,
                                                 afterName,
                                                 lineEnd,
                                                 line,
                                                 scalarBindings);
                    validateSecondaryHelperArgType(start,
                                                   nameLen,
                                                   afterName,
                                                   lineEnd,
                                                   line,
                                                   scalarBindings);
                    validateTertiaryHelperArgType(start,
                                                  nameLen,
                                                  afterName,
                                                  lineEnd,
                                                  line,
                                                  scalarBindings);
                    }
                }

                /* `b.orders` names a field, not the local handle `orders`;
                 * `0..orders` is a range bound and still checked. */
                const char *prevSig = previousSignificantChar(lineStart, start);
                int isFieldName = prevSig && *prevSig == '.' &&
                                  !(prevSig > lineStart && prevSig[-1] == '.');

                if (!handlesOnly && !isFieldName &&
                    findOpaqueBinding(opaqueBindings, start, nameLen) != NULL) {
                    const char *nextSig = nextSignificantChar(scan, lineEnd);
                    char detail[256];

                    if ((prevSig && isArithmeticChar(*prevSig) &&
                         !(prevSig > lineStart && prevSig[-1] == '=')) ||
                        (nextSig && isArithmeticChar(*nextSig))) {
                        const AetherOpaqueBinding *arith =
                            findOpaqueBinding(opaqueBindings, start, nameLen);
                        int arithKind = arith ? arith->kind : AETHER_HANDLE_NODE;
                        /* Keep the historical "TOON" label for the doc/node pair. */
                        snprintf(detail,
                                 sizeof(detail),
                                 "opaque %s handle '%.*s' cannot be used in arithmetic expressions.",
                                 arithKind == AETHER_HANDLE_MSTREAM ? "MStream" : "TOON",
                                 (int)nameLen,
                                 start);
                        reportAetherErrorCoded(opaqueHandleCode(arithKind), "type", line, detail);
                    }
                    validateHandleCompareOrPrint(lineStart, lineEnd, start, nameLen, prevSig, nextSig, line,
                                                 findOpaqueBinding(opaqueBindings, start, nameLen));
                }

                lastWord = start;
                lastWordLen = nameLen;
                continue;
            }

            if (!strchr(":@", *scan)) {
                lastWord = NULL;
                lastWordLen = 0;
            }
            scan++;
        }

        {
            int exported;
            const char *word = functionWord(body, lineEnd, &exported);
            int newDepth = declareStatement(body, lineEnd, depth, opaqueBindings, scalarBindings);
            while (returnsCount > 0 && newDepth < returns[returnsCount - 1].depth) returnsCount--;
            if (word && returnsCount < 32) {
                if (newDepth > depth) {
                    AetherFnHandleSigTable one = {0};
                    collectFnHandleSig(word, lineEnd, &one);
                    returns[returnsCount].depth = newDepth;
                    returns[returnsCount].kind = one.count == 1 ? one.items[0].ret : AETHER_HANDLE_NONE;
                    returnsCount++;
                    freeFnHandleSigTable(&one);
                }
            }
            depth = newDepth;
        }
        if (*lineEnd == '\n') {
            line++;
            cursor = lineEnd + 1;
        } else {
            cursor = lineEnd;
        }
    }
}

static void noteImportedModule(AetherImportedHandles *imports, const char *source) {
    const char *cursor = source;
    while (cursor && *cursor) {
        const char *end = statementEndInLine(cursor);
        const char *body = skipInlineSpaces(cursor, end);
        if (startsWithWord(body, end, "mod") && imports->modCount < 64) {
            const char *ns = skipInlineSpaces(body + 3, end);
            const char *ne = ns;
            while (ne < end && (isalnum((unsigned char)*ne) || *ne == '_')) ne++;
            char *name = ne > ns ? dupRange(ns, ne) : NULL;
            if (name) imports->mods[imports->modCount++] = name;
        }
        cursor = *end == '\n' ? end + 1 : end;
    }
}

typedef struct {
    AetherImportedHandles *imports;
    AetherHandleFieldTable *fields;
} AetherImportedHandlesSink;

/* The text that handles are looked for in: no comments, no split calls. */
static char *scanTextOf(const char *source) {
    char *sanitized = sanitizeAetherSourceForSemanticScan(source);
    char *joined = aetherAstJoinSplitCalls(sanitized ? sanitized : source, true);
    if (!joined) return sanitized;
    free(sanitized);
    return joined;
}

static void importedHandlesSink(void *ctx, const char *importPath, const char *filePath,
                                const char *moduleSource) {
    AetherImportedHandlesSink *into = (AetherImportedHandlesSink *)ctx;
    char *sanitized = scanTextOf(moduleSource);
    const char *text = sanitized ? sanitized : moduleSource;
    (void)importPath;
    (void)filePath;
    collectFnHandleSigs(text, &into->imports->fns, 1);
    collectHandleFields(text, into->fields, 1);
    noteImportedModule(into->imports, text);
    free(sanitized);
}

static void collectImportedHandles(const char *source, AetherImportedHandles *imports,
                                   AetherHandleFieldTable *fields) {
    AetherImportedHandlesSink into = { imports, fields };
    memset(imports, 0, sizeof(*imports));
    aetherAstForEachUsedModule(source, aetherSemanticGetSourcePath(), importedHandlesSink, &into);
}

static void freeImportedHandles(AetherImportedHandles *imports) {
    freeFnHandleSigTable(&imports->fns);
    for (int i = 0; i < imports->modCount; i++) free(imports->mods[i]);
    imports->modCount = 0;
}

typedef struct {
    char *paths[128];
    int count;
} AetherModulesSeen;

/* D109 in a module's own body, and in the modules it uses. */
static void validateModuleHandles(void *ctx, const char *importPath, const char *filePath,
                                  const char *moduleSource) {
    AetherModulesSeen *seen = (AetherModulesSeen *)ctx;
    (void)importPath;
    if (!filePath) return;
    for (int i = 0; i < seen->count; i++)
        if (strcmp(seen->paths[i], filePath) == 0) return;
    if (seen->count == 128 || !(seen->paths[seen->count] = strdup(filePath))) return;
    const char *here = seen->paths[seen->count++];
    const char *waiting = g_aether_source_path;
    g_aether_source_path = here;
    char *sanitized = scanTextOf(moduleSource);
    const char *text = sanitized ? sanitized : moduleSource;
    AetherOpaqueBindingTable opaque = {0};
    AetherScalarBindingTable scalar = {0};
    AetherFnHandleSigTable sigs = {0};
    AetherHandleFieldTable fields = {0};
    AetherImportedHandles imports;
    declareTopLevelNames(text, &opaque, &scalar);
    collectFnHandleSigs(text, &sigs, 0);
    collectHandleFields(text, &fields, 0);
    collectImportedHandles(moduleSource, &imports, &fields);
    validateAetherSource(text, &opaque, &scalar, &sigs, &fields, &imports, AETHER_SCAN_HANDLES);
    freeImportedHandles(&imports);
    free(fields.items);
    freeFnHandleSigTable(&sigs);
    freeScalarBindingTable(&scalar);
    freeOpaqueBindingTable(&opaque);
    free(sanitized);
    aetherAstForEachUsedModule(moduleSource, here, validateModuleHandles, seen);
    g_aether_source_path = waiting;
}

/* NAME-001 value-binding checks (W4-22, decision D17).
 *
 * Aether value names ignore case (the shared engine folds them), so a second
 * binding that differs only in case is the same variable: `let Count` in a
 * loop overwrote `count`, `fn check(limit: Int) { ret LIMIT; }` returned the
 * argument, and a top-level `let Total` beside `let total` only failed at run
 * time. A text scan over the sanitized source (comments neutralized; strings
 * are skipped here) tracks every value binding with its brace depth:
 *
 *   - a `let`/`const` that matches a binding of the same depth, in any case
 *     (a second top-level `let`, or a body-level re-`let` of a parameter);
 *   - a local, parameter or loop variable that matches a top-level const or
 *     `let`, or a const/let exported by a `use`d module, in any case;
 *   - a range/foreach loop variable that matches any visible local or
 *     parameter of the same function (`let i = 0; loop i in 0..3 {}` left i
 *     at 0);
 *   - interim, until the engine compiles an initializer before activating the
 *     new slot (W5): `let x = <expr reading x>` while an outer x exists, which
 *     reads the new, still-empty slot (`let n: Int = n * 2` gave 0).
 *
 * Shadowing in a nested block and reuse across sibling scopes stay legal, and
 * so do type/value pairs (`let board: Board`) and fn/value pairs: types and
 * functions are not value bindings. */
enum {
    AETHER_DECL_LOCAL,
    AETHER_DECL_PARAM,
    AETHER_DECL_LOOP,
    AETHER_DECL_GLOBAL,       /* top-level let */
    AETHER_DECL_GLOBAL_CONST, /* top-level const */
    AETHER_DECL_IMPORT        /* const/let exported by a `use`d module */
};

typedef struct {
    char *name;
    int depth;
    int line;
    int kind;
} AetherLocalDecl;

typedef struct {
    AetherLocalDecl *items;
    size_t count;
    size_t cap;
} AetherDeclList;

static int declListPush(AetherDeclList *list, const char *start, const char *end,
                        int depth, int line, int kind) {
    char *name = dupRange(start, end);
    if (!name) {
        return 0;
    }
    if (list->count == list->cap) {
        size_t newCap = list->cap ? list->cap * 2 : 16;
        AetherLocalDecl *grown =
            (AetherLocalDecl *)realloc(list->items, newCap * sizeof(*grown));
        if (!grown) {
            free(name);
            return 0;
        }
        list->items = grown;
        list->cap = newCap;
    }
    list->items[list->count].name = name;
    list->items[list->count].depth = depth;
    list->items[list->count].line = line;
    list->items[list->count].kind = kind;
    list->count++;
    return 1;
}

static void declListPopAbove(AetherDeclList *list, int depth) {
    while (list->count > 0 && list->items[list->count - 1].depth > depth) {
        free(list->items[list->count - 1].name);
        list->count--;
    }
}

static void declListFree(AetherDeclList *list) {
    size_t k;
    for (k = 0; k < list->count; k++) {
        free(list->items[k].name);
    }
    free(list->items);
    list->items = NULL;
    list->count = list->cap = 0;
}

/* Most recent binding named `name` (any case) with minDepth <= depth <=
 * maxDepth, or NULL. */
static const AetherLocalDecl *declListFind(const AetherDeclList *list, const char *name,
                                           int minDepth, int maxDepth) {
    size_t k = list->count;
    while (k > 0) {
        const AetherLocalDecl *d = &list->items[--k];
        if (d->depth >= minDepth && d->depth <= maxDepth && strcasecmp(d->name, name) == 0) {
            return d;
        }
    }
    return NULL;
}

static int isIdentStartChar(char c) {
    return isalpha((unsigned char)c) || c == '_';
}

static int isIdentChar(char c) {
    return isalnum((unsigned char)c) || c == '_';
}

/* Does [start, end) read the value `name` (any case)? A word preceded by `.`
 * (a field) or followed by `(` (a call) is not a value read. */
static int textReadsName(const char *start, const char *end, const char *name) {
    size_t len = strlen(name);
    const char *c = start;
    while (c < end) {
        if (*c == '"' || *c == '\'') {
            const char *after = skipQuotedString(c, NULL);
            c = (after > c && after <= end) ? after : end;
            continue;
        }
        if (isIdentStartChar(*c) && (c == start || !isIdentChar(c[-1]))) {
            const char *w = c;
            while (c < end && isIdentChar(*c)) {
                c++;
            }
            if ((size_t)(c - w) == len && strncasecmp(w, name, len) == 0 &&
                !(w > start && w[-1] == '.')) {
                const char *after = c;
                while (after < end && (*after == ' ' || *after == '\t')) {
                    after++;
                }
                if (after >= end || *after != '(') {
                    return 1;
                }
            }
            continue;
        }
        c++;
    }
    return 0;
}

static PSCAL_THREAD_LOCAL int g_nameCollisionReports = 0;

/* D5: keep a run's diagnostics short. The first three collisions are reported
 * in full. The rest used to be dropped, so a model fixed three, compiled again
 * and met more (eight `let _` lines drew three NAME-001s; a model tester,
 * 2026-12-01). Up to ten are now one line each, and a last line says that
 * more follow. */
#define AETHER_NAME_COLLISION_FULL 3
#define AETHER_NAME_COLLISION_LINES 10

static void reportNameCollision(int line, const char *detail, const char *hint) {
    pascal_semantic_error_count++;
    g_nameCollisionReports++;
    if (g_nameCollisionReports == AETHER_NAME_COLLISION_LINES + 1) {
        fprintf(stderr,
                "%s:%d: [NAME-001] Aether redeclaration error: more names are declared twice "
                "from this line on, and they are not listed.\n",
                g_aether_source_path ? g_aether_source_path : "<aether>", line);
    }
    if (g_nameCollisionReports > AETHER_NAME_COLLISION_LINES) {
        return;
    }
    fprintf(stderr, "%s:%d: [NAME-001] Aether redeclaration error: %s\n",
            g_aether_source_path ? g_aether_source_path : "<aether>", line, detail);
    if (g_nameCollisionReports > AETHER_NAME_COLLISION_FULL) {
        return;
    }
    if (hint && *hint) {
        fprintf(stderr, "hint: %s\n", hint);
    }
    aetherReportGuideHelp("NAME-001");
}

static void collectImportedValueName(void *ctx, const char *name, const char *aetherType,
                                     int isFunction) {
    AetherDeclList *list = (AetherDeclList *)ctx;
    (void)aetherType;
    if (isFunction || !name || !*name || strchr(name, '.')) {
        return;
    }
    declListPush(list, name, name + strlen(name), 0, 0, AETHER_DECL_IMPORT);
}

/* Top-level `let`/`const` names (brace depth 0), with their lines, so a local
 * is checked against a global declared later in the file too. */
static void collectTopLevelValueNames(const char *source, AetherDeclList *globals) {
    const char *cursor = source;
    int line = 1;
    int depth = 0;
    int atStmtStart = 1;
    while (*cursor) {
        char c = *cursor;
        if (c == '\n') {
            line++;
            cursor++;
            atStmtStart = 1;
            continue;
        }
        if (c == '"' || c == '\'') {
            const char *after = skipQuotedString(cursor, NULL);
            cursor = (after > cursor) ? after : cursor + 1;
            atStmtStart = 0;
            continue;
        }
        if (c == '{' || c == '}' || c == ';') {
            if (c == '{') depth++;
            if (c == '}' && depth > 0) depth--;
            cursor++;
            atStmtStart = 1;
            continue;
        }
        if (isspace((unsigned char)c)) {
            cursor++;
            continue;
        }
        if (atStmtStart && depth == 0) {
            const char *lineEnd = cursor;
            while (*lineEnd && *lineEnd != '\n') lineEnd++;
            int isConst = startsWithWord(cursor, lineEnd, "const");
            if (isConst || startsWithWord(cursor, lineEnd, "let")) {
                const char *scan = skipInlineSpaces(cursor + (isConst ? 5 : 3), lineEnd);
                if (startsWithWord(scan, lineEnd, "mut")) {
                    scan = skipInlineSpaces(scan + 3, lineEnd);
                }
                const char *nameStart = scan;
                while (scan < lineEnd && isIdentChar(*scan)) scan++;
                if (scan > nameStart) {
                    declListPush(globals, nameStart, scan, 0, line,
                                 isConst ? AETHER_DECL_GLOBAL_CONST : AETHER_DECL_GLOBAL);
                }
                cursor = scan;
                atStmtStart = 0;
                continue;
            }
        }
        atStmtStart = 0;
        cursor++;
    }
}

/* The top-level const/let, or imported const, that `name` collides with. */
static const AetherLocalDecl *findGlobalValue(const AetherDeclList *globals, const char *name,
                                              int line) {
    size_t k;
    for (k = 0; k < globals->count; k++) {
        const AetherLocalDecl *g = &globals->items[k];
        if (g->line != line && strcasecmp(g->name, name) == 0) {
            return g;
        }
    }
    return NULL;
}

static void describeGlobal(const AetherLocalDecl *g, char *out, size_t outSize) {
    if (g->kind == AETHER_DECL_IMPORT) {
        snprintf(out, outSize, "the imported const '%s'", g->name);
    } else {
        snprintf(out, outSize, "the top-level %s '%s' (line %d)",
                 g->kind == AETHER_DECL_GLOBAL_CONST ? "const" : "let", g->name, g->line);
    }
}

/* The source validateNoDuplicateLocals reads, for the hints that name lines. */
static PSCAL_THREAD_LOCAL const char *g_dupLocalsSource = NULL;
static bool aetherWordInSource(const char *src, const char *name);

/* The last line of the block that `from` (on line `fromLine`) opens or is in:
 * where the depth, counted from 0 at `from`, falls to `closeAt` (0 for a
 * header that opens the block, -1 for a statement in it). A `}` alone on its
 * line closes the block and is not in it. 0 when there is none. */
static int aetherBlockLastLine(const char *from, int fromLine, int closeAt) {
    int depth = 0, cur = fromLine;
    for (const char *c = from; c && *c; c++) {
        if (*c == '\n') { cur++; continue; }
        if (*c == '"') {
            for (c++; *c && *c != '"' && *c != '\n'; c++)
                if (*c == '\\' && c[1]) c++;
            if (*c != '"') return 0;
            continue;
        }
        if (c[0] == '/' && c[1] == '/') {
            while (c[1] && c[1] != '\n') c++;
            continue;
        }
        if (*c == '{') depth++;
        else if (*c == '}' && --depth == closeAt) {
            const char *b = c;
            while (b > from && (b[-1] == ' ' || b[-1] == '\t')) b--;
            return (b > from && b[-1] == '\n') ? cur - 1 : cur;
        }
    }
    return 0;
}

/* `let n: Int = 0;` or `fn greet(name: Text) -> Text {` beside `const N` or
 * `const Name` (seven real failures of the benchmark, 2026-12-08, told "pick a
 * new name"): the declaring line with a name the program does not use, and
 * the lines to write it in. `ns` is the name in the line `line`; `last` is the
 * last line of the name's block (0: unknown). */
static bool aetherConstRenameHint(const char *ns, const char *name, int line, int last, bool param,
                                  const char *what, char *out, size_t n) {
    const char *src = g_dupLocalsSource;
    size_t nl = strlen(name);
    if (!src || !ns || ns <= src || nl > 30 || strncmp(ns, name, nl) != 0) return false;
    const char *ls = ns, *le = ns;
    while (ls > src && ls[-1] != '\n') ls--;
    while (*le && *le != '\n') le++;
    while (ls < ns && (*ls == ' ' || *ls == '\t')) ls++;
    while (le > ns + nl && (le[-1] == ' ' || le[-1] == '\t' || le[-1] == '\r')) le--;
    if (le - ls > 160) return false;
    if (param && le[-1] != '{') return false;
    char fresh[40];
    int k = 2;
    do snprintf(fresh, sizeof(fresh), "%s%d", name, k++);
    while (aetherWordInSource(src, fresh) && k < 10);
    if (aetherWordInSource(src, fresh)) return false;
    int len = snprintf(out, n, "name the %s apart from %s, `%.*s%s%.*s`", param ? "parameter" : "local", what,
                       (int)(ns - ls), ls, fresh, (int)(le - (ns + nl)), ns + nl);
    if (len < 0 || (size_t)len >= n) return false;
    const char *where = param ? "in its body" : "after it";
    if (last > line + 1)
        snprintf(out + len, n - (size_t)len, ", and write `%s` for `%s` %s, lines %d to %d.", fresh, name, where,
                 line + 1, last);
    else if (last == line + 1)
        snprintf(out + len, n - (size_t)len, ", and write `%s` for `%s` %s, line %d.", fresh, name, where, last);
    else
        snprintf(out + len, n - (size_t)len, ".");
    return true;
}

/* One name a `let` declares, `let name = ...;` or one of `let (a, b) = ...;`
 * (whose names were not checked at all: `let (v, pos) = pair(pos);` in a fn
 * taking `pos` passed a new, empty `pos` to `pair`, a model's parser,
 * 2026-12-05). `after` is the end of the name, or of the tuple's `)`. */
/* `not` as a parameter or `let` name compiled, and only reading it failed
 * ("expected an expression after 'not'"), where `xor`, `div` and `mod` are
 * SYN-001: SYN-001 too (D135). */
static void aetherWarnOperatorWordName(const char *name, int line, const char *what) {
    if (!name || strcmp(name, "not") != 0) return;
    char detail[200];
    snprintf(detail, sizeof(detail),
             "'not' is an operator word, so a %s named 'not' cannot be read: `not` starts a negation. "
             "Rename it (e.g. `notValue`).", what);
    aetherSemanticReportCoded("SYN-001", "declaration", line, detail, 1);
}

static void checkLetName(const char *name, const char *after, const char *lineEnd, int line,
                         int depth, bool inTuple, AetherDeclList *decls,
                         const AetherDeclList *globalsList) {
    aetherWarnOperatorWordName(name, line, "variable");
    /* The initializer, up to the statement's `;` on this line. */
    const char *init = NULL;
    const char *initEnd = lineEnd;
    const char *q = after;
    while (q < lineEnd) {
        if (*q == '"' || *q == '\'') {
            const char *past = skipQuotedString(q, NULL);
            q = (past > q) ? past : q + 1;
            continue;
        }
        if (!init && *q == '=' && q[1] != '=' &&
            (q == after || (q[-1] != '!' && q[-1] != '<' && q[-1] != '>' &&
                           q[-1] != '='))) {
            init = q + 1;
        } else if (init && *q == ';') {
            initEnd = q;
            break;
        }
        q++;
    }
    int selfRef = init && textReadsName(init, initEnd, name);
    char assignHint[200];
    if (inTuple) {
        snprintf(assignHint, sizeof(assignHint),
                 "destructure into a new name, `%s2`, then assign `%s = %s2;`.", name, name, name);
    } else if (init) {
        const char *is = skipInlineSpaces(init, initEnd);
        int n = (int)(initEnd - is);
        while (n > 0 && isspace((unsigned char)is[n - 1])) n--;
        if (n > 48) n = 48;
        snprintf(assignHint, sizeof(assignHint),
                 "assign instead: `%s = %.*s;` (for arrays, pick a new "
                 "name).", name, n, is);
    } else {
        snprintf(assignHint, sizeof(assignHint),
                 "assign to the existing '%s' instead, or pick a new name.",
                 name);
    }

    const AetherLocalDecl *same = declListFind(decls, name, depth, depth);
    const AetherLocalDecl *g = NULL;
    const AetherLocalDecl *outer = NULL;
    /* A tuple's names ran on 1.0 when they shadow a parameter the value does
     * not read, a global, or an outer local (its value is read first): only
     * the shapes that failed are refused (D75). */
    if (inTuple && same && same->kind == AETHER_DECL_PARAM && !selfRef) same = NULL;
    if (!same && !inTuple) {
        g = findGlobalValue(globalsList, name, line);
        if (g && depth == 0 && g->kind != AETHER_DECL_IMPORT) {
            g = NULL; /* depth 0 is checked as `same` */
        }
    }
    if (!same && !g && selfRef && depth > 0 && !inTuple) {
        outer = declListFind(decls, name, 0, depth - 1);
    }
    char detail[320];
    if (same && same->kind == AETHER_DECL_PARAM) {
        snprintf(detail, sizeof(detail),
                 "'%s' is already the parameter '%s' of this function "
                 "(line %d); this `let` makes a second, empty '%s'.",
                 name, same->name, same->line, name);
        reportNameCollision(line, detail, assignHint);
    } else if (same && strcmp(same->name, name) == 0 && inTuple && strcmp(name, "_") == 0) {
        /* `let (_, a) = f(); let (_, b) = g();` (a model's semver parser). */
        snprintf(detail, sizeof(detail),
                 "local '_' is already declared in this scope: `_` is an ordinary name in Aether, "
                 "not a placeholder, so each `let` that uses it declares it again.");
        reportNameCollision(line, detail, "give each value you do not use a name of its own: `_a`, `_b`.");
    } else if (same && strcmp(same->name, name) == 0) {
        snprintf(detail, sizeof(detail),
                 "local '%s' is already declared in this scope.", name);
        /* `let total_rounded = current_total;` a second time (five real
         * failures of the benchmark, 2026-12-08, with no hint): the line of
         * the first, and the assignment with this one's value */
        char againHint[400];
        const char *ai = init ? skipInlineSpaces(init, initEnd) : NULL;
        int an = ai ? (int)(initEnd - ai) : 0;
        while (an > 0 && (isspace((unsigned char)ai[an - 1]) || ai[an - 1] == ';')) an--;
        if (!inTuple && ai && an > 0 && an <= 160 && same->line > 0 && same->line != line) {
            snprintf(againHint, sizeof(againHint),
                     "'%s' is declared on line %d: to change it, assign, `%s = %.*s;`; for a second value, give "
                     "this one a name of its own.", name, same->line, name, an, ai);
            reportNameCollision(line, detail, againHint);
        } else
        reportNameCollision(line, detail, inTuple ? assignHint : NULL);
    } else if (same) {
        snprintf(detail, sizeof(detail),
                 "'%s' differs from '%s' (line %d) only by case: two names "
                 "may not differ only by case.", name, same->name, same->line);
        reportNameCollision(line, detail, "rename one of them.");
    } else if (g) {
        char what[160];
        describeGlobal(g, what, sizeof(what));
        snprintf(detail, sizeof(detail),
                 "'%s' is the same name as %s: %sa local must not "
                 "reuse a const or global name.", name, what,
                 strcmp(name, g->name) ? "two names may not differ only by "
                                         "case, and "
                                       : "");
        char renameHint[480];
        if (aetherConstRenameHint(after - strlen(name), name, line, aetherBlockLastLine(lineEnd, line, -1), false,
                                  what, renameHint, sizeof(renameHint)))
            reportNameCollision(line, detail, renameHint);
        else
        reportNameCollision(line, detail, "pick a new name for the local.");
    } else if (outer) {
        snprintf(detail, sizeof(detail),
                 "'%s' is read in its own initializer, where it already "
                 "names the new, still-empty '%s' (the outer one is on "
                 "line %d).", name, name, outer->line);
        reportNameCollision(line, detail, assignHint);
    }
}

/* `fn name(a: T, b: U)`: push each parameter at the body's depth. `open`
 * points just past `fn`. A parameter matching a global is reported here. */
static void scanFnParams(const char *open, int bodyDepth, int line,
                         AetherDeclList *decls, const AetherDeclList *globals) {
    const char *c = open;
    while (*c && *c != '(' && *c != '{' && *c != ';') c++;
    if (*c != '(') {
        return;
    }
    c++;
    int parens = 1;
    while (*c && parens > 0) {
        if (*c == '"' || *c == '\'') {
            const char *after = skipQuotedString(c, NULL);
            c = (after > c) ? after : c + 1;
            continue;
        }
        if (*c == '(' || *c == '[') { parens++; c++; continue; }
        if (*c == ')' || *c == ']') { parens--; c++; continue; }
        if (parens == 1 && isIdentStartChar(*c) && !isIdentChar(c[-1])) {
            const char *w = c;
            while (*c && isIdentChar(*c)) c++;
            const char *after = c;
            while (*after == ' ' || *after == '\t' || *after == '\n' || *after == '\r') after++;
            if (*after == ':' && after[1] != ':') {
                char *name = dupRange(w, c);
                if (name) aetherWarnOperatorWordName(name, line, "parameter");
                if (name) {
                    const AetherLocalDecl *g = findGlobalValue(globals, name, -1);
                    if (g) {
                        char what[160], detail[320];
                        describeGlobal(g, what, sizeof(what));
                        snprintf(detail, sizeof(detail),
                                 "parameter '%s' is the same name as %s: %sa parameter "
                                 "must not reuse a const or global name.", name, what,
                                 strcmp(name, g->name) ? "two names may not differ only by case, and " : "");
                        /* the header on one line with its `{`: the body's lines */
                        char renameHint[480];
                        const char *ls = open;
                        bool oneLine = true;
                        for (const char *q = open; q < w; q++)
                            if (*q == '\n') oneLine = false;
                        while (g_dupLocalsSource && ls > g_dupLocalsSource && ls[-1] != '\n') ls--;
                        if (oneLine &&
                            aetherConstRenameHint(w, name, line, aetherBlockLastLine(ls, line, 0), true, what,
                                                  renameHint, sizeof(renameHint)))
                            reportNameCollision(line, detail, renameHint);
                        else
                        reportNameCollision(line, detail, "rename the parameter.");
                    }
                    free(name);
                }
                declListPush(decls, w, c, bodyDepth, line, AETHER_DECL_PARAM);
            }
            continue;
        }
        c++;
    }
}

/* A quantifier's bound name (D58) against the visible locals, parameters and
 * globals: the range/foreach loop-variable rule. Not pushed: it is visible
 * only in its condition. */
static void checkQuantifierName(const char *start, const char *end, int line, int depth,
                                const AetherDeclList *decls, const AetherDeclList *globals) {
    char *name = dupRange(start, end);
    if (!name) return;
    const AetherLocalDecl *outer = declListFind(decls, name, 0, depth);
    const AetherLocalDecl *g = outer ? NULL : findGlobalValue(globals, name, line);
    char detail[320];
    if (outer) {
        snprintf(detail, sizeof(detail),
                 "the `all`/`any` variable '%s' reuses the name of '%s' (line %d); the "
                 "quantifier gets its own '%s'.", name, outer->name, outer->line, name);
        reportNameCollision(line, detail, "pick a new name for the quantifier variable.");
    } else if (g) {
        char what[160];
        describeGlobal(g, what, sizeof(what));
        snprintf(detail, sizeof(detail),
                 "the `all`/`any` variable '%s' is the same name as %s.", name, what);
        reportNameCollision(line, detail, "pick a new name for the quantifier variable.");
    }
    free(name);
}

/* Whether `name` is a whole word anywhere in `src` outside texts and notes. */
static bool aetherWordInSource(const char *src, const char *name) {
    size_t nl = strlen(name);
    for (const char *c = src; c && *c; c++) {
        if (*c == '"') {
            for (c++; *c && *c != '"' && *c != '\n'; c++)
                if (*c == '\\' && c[1]) c++;
            if (!*c) break;
            continue;
        }
        if (c[0] == '/' && c[1] == '/') {
            while (c[1] && c[1] != '\n') c++;
            continue;
        }
        if (strncmp(c, name, nl) == 0 && (c == src || !(isalnum((unsigned char)c[-1]) || c[-1] == '_')) &&
            !(isalnum((unsigned char)c[nl]) || c[nl] == '_'))
            return true;
    }
    return false;
}

/* `let i: Int = 0;` above `loop i in 0..len {`: the loop's own variable
 * renamed in its header and body, a name the program does not use (eleven
 * real failures of the benchmark, 2026-12-08, told "pick a new loop variable
 * name"). `hdr` starts the `loop` line, `hdrEnd` ends it. */
static bool aetherLoopRenameHint(const char *src, const char *hdr, const char *hdrEnd, int line, const char *name,
                                 int outerLine, char *out, size_t n) {
    if (!src || !hdr || strlen(name) > 30 || hdrEnd - hdr > 160 || hdrEnd <= hdr || hdrEnd[-1] != '{') return false;
    char fresh[40];
    int k = 2;
    do snprintf(fresh, sizeof(fresh), "%s%d", name, k++);
    while (aetherWordInSource(src, fresh) && k < 10);
    if (aetherWordInSource(src, fresh)) return false;
    /* the body's last line: where the header's `{` closes */
    int depth = 0, cur = line, last = 0;
    for (const char *c = hdr; *c && !last; c++) {
        if (*c == '\n') { cur++; continue; }
        if (*c == '"') {
            for (c++; *c && *c != '"' && *c != '\n'; c++)
                if (*c == '\\' && c[1]) c++;
            if (*c != '"') return false;
            continue;
        }
        if (c[0] == '/' && c[1] == '/') {
            while (c[1] && c[1] != '\n') c++;
            continue;
        }
        if (*c == '{') depth++;
        else if (*c == '}' && --depth == 0) {
            last = cur;
            /* a `}` alone on its line closes the body; it is not in it */
            const char *b = c;
            while (b > hdr && (b[-1] == ' ' || b[-1] == '\t')) b--;
            if (b > hdr && b[-1] == '\n') last--;
        }
    }
    if (!last) return false;
    /* the header with the new name */
    const char *nm = hdr + 4;
    while (*nm == ' ') nm++;
    size_t nl = strlen(name);
    if (strncmp(nm, name, nl) != 0) return false;
    if (last > line + 1)
        snprintf(out, n, "name the loop's own variable apart, `loop %s%.*s`, and write `%s` for `%s` in its body, "
                 "lines %d to %d; the `%s` of line %d is left as it is.", fresh, (int)(hdrEnd - (nm + nl)), nm + nl,
                 fresh, name, line + 1, last, name, outerLine);
    else if (last == line + 1)
        snprintf(out, n, "name the loop's own variable apart, `loop %s%.*s`, and write `%s` for `%s` in its body, "
                 "line %d; the `%s` of line %d is left as it is.", fresh, (int)(hdrEnd - (nm + nl)), nm + nl,
                 fresh, name, last, name, outerLine);
    else
        return false;
    return true;
}

static void validateNoDuplicateLocals(const char *source) {
    const char *cursor = source;
    int line = 1;
    int depth = 0;
    int atStmtStart = 1;
    AetherDeclList decls = {0};
    AetherDeclList globals = {0};
    AetherDeclList contractQuants = {0}; /* quantifier names in @pre/@post */

    if (!source) {
        return;
    }
    g_nameCollisionReports = 0;
    g_dupLocalsSource = source;
    collectTopLevelValueNames(source, &globals);
    aetherAstCollectImportedTypes(source, g_aether_source_path, collectImportedValueName,
                                  &globals);

    while (*cursor) {
        char c = *cursor;

        if (c == '\n') {
            line++;
            cursor++;
            atStmtStart = 1;
            continue;
        }
        if (c == '"' || c == '\'') {
            const char *after = skipQuotedString(cursor, NULL);
            cursor = (after > cursor) ? after : cursor + 1;
            atStmtStart = 0;
            continue;
        }
        if (c == '{') {
            depth++;
            cursor++;
            atStmtStart = 1;
            continue;
        }
        if (c == '}') {
            if (depth > 0) {
                depth--;
            }
            declListPopAbove(&decls, depth);
            cursor++;
            atStmtStart = 1;
            continue;
        }
        if (c == ';') {
            cursor++;
            atStmtStart = 1;
            continue;
        }
        if (isspace((unsigned char)c)) {
            cursor++;
            continue;
        }

        if (atStmtStart) {
            const char *lineEnd = cursor;
            const char *word = cursor;
            int isConst;

            while (*lineEnd && *lineEnd != '\n') {
                lineEnd++;
            }
            if (startsWithWord(word, lineEnd, "export")) {
                word = skipInlineSpaces(word + 6, lineEnd);
            }
            if (startsWithWord(word, lineEnd, "fn")) {
                scanFnParams(word + 2, depth + 1, line, &decls, &globals);
                for (size_t q = 0; q < contractQuants.count; q++) {
                    const char *qn = contractQuants.items[q].name;
                    checkQuantifierName(qn, qn + strlen(qn), contractQuants.items[q].line,
                                        depth + 1, &decls, &globals);
                }
                declListPopAbove(&contractQuants, -1);
                cursor = word + 2;
                atStmtStart = 0;
                continue;
            }
            /* `for` is `loop` written another way (spec), but this scan knew
             * only `loop`: `for Count in 0..3` beside a `count` compiled, and
             * `count` read the loop's `Count` inside it: `for` is checked as
             * `loop` is (D134). */
            bool isFor = startsWithWord(word, lineEnd, "for");
            if (isFor || startsWithWord(word, lineEnd, "loop")) {
                const char *scan = skipInlineSpaces(word + (isFor ? 3 : 4), lineEnd);
                const char *nameStart = scan;
                while (scan < lineEnd && isIdentChar(*scan)) scan++;
                const char *inWord = skipInlineSpaces(scan, lineEnd);
                if (scan > nameStart && isIdentStartChar(*nameStart) &&
                    startsWithWord(inWord, lineEnd, "in")) {
                    char *name = dupRange(nameStart, scan);
                    if (name) {
                        const AetherLocalDecl *outer = declListFind(&decls, name, 0, depth);
                        const AetherLocalDecl *g = outer ? NULL
                                                         : findGlobalValue(&globals, name, line);
                        char detail[320];
                        if (outer) {
                            if (strcmp(outer->name, name) != 0)
                                snprintf(detail, sizeof(detail),
                                         "loop variable '%s' reuses the name of '%s' (line %d): names that "
                                         "differ only in case are one name.", name, outer->name, outer->line);
                            else
                                snprintf(detail, sizeof(detail),
                                         "loop variable '%s' reuses the name of '%s' (line %d); the "
                                         "loop gets its own '%s', so the outer one is left "
                                         "unchanged.", name, outer->name, outer->line, name);
                            char rhint[2400];
                            reportNameCollision(line, detail,
                                                aetherFortranSearchLoopHint(line, rhint, sizeof(rhint)) ||
                                                        aetherLoopRenameHint(source, word, lineEnd, line, name,
                                                                             outer->line, rhint, sizeof(rhint))
                                                    ? rhint
                                                    : "pick a new loop variable name, and assign the "
                                                      "outer variable inside the loop if it must "
                                                      "change.");
                        } else if (g) {
                            char what[160];
                            describeGlobal(g, what, sizeof(what));
                            snprintf(detail, sizeof(detail),
                                     "loop variable '%s' is the same name as %s; the loop "
                                     "gets its own '%s'.", name, what, name);
                            reportNameCollision(line, detail, "pick a new loop variable name.");
                        }
                        free(name);
                    }
                    declListPush(&decls, nameStart, scan, depth + 1, line, AETHER_DECL_LOOP);
                }
                cursor = scan > word ? scan : word + (isFor ? 3 : 4);
                atStmtStart = 0;
                continue;
            }
            isConst = startsWithWord(word, lineEnd, "const");
            if (isConst || startsWithWord(word, lineEnd, "let")) {
                const char *scan = skipInlineSpaces(word + (isConst ? 5 : 3), lineEnd);
                const char *nameStart;

                if (startsWithWord(scan, lineEnd, "mut")) {
                    scan = skipInlineSpaces(scan + 3, lineEnd);
                }
                nameStart = scan;
                while (scan < lineEnd && isIdentChar(*scan)) {
                    scan++;
                }
                if (scan > nameStart) {
                    char *name = dupRange(nameStart, scan);
                    if (name) {
                        checkLetName(name, scan, lineEnd, line, depth, false, &decls, &globals);
                        free(name);
                    }
                    declListPush(&decls, nameStart, scan, depth, line, AETHER_DECL_LOCAL);
                } else if (scan < lineEnd && *scan == '(') {
                    /* `let (a, b) = f();`: each name, as a `let` of its own. */
                    const char *t = scan + 1;
                    const char *ns[16], *ne[16];
                    int count = 0;
                    for (;;) {
                        t = skipInlineSpaces(t, lineEnd);
                        const char *n0 = t;
                        while (t < lineEnd && isIdentChar(*t)) t++;
                        if (t == n0 || count == 16) break;
                        ns[count] = n0; ne[count] = t; count++;
                        t = skipInlineSpaces(t, lineEnd);
                        if (t < lineEnd && *t == ',') { t++; continue; }
                        break;
                    }
                    if (count >= 1 && t < lineEnd && *t == ')') {
                        for (int k = 0; k < count; k++) {
                            char *name = dupRange(ns[k], ne[k]);
                            if (name) {
                                checkLetName(name, t + 1, lineEnd, line, depth, true, &decls, &globals);
                                free(name);
                            }
                        }
                        for (int k = 0; k < count; k++)
                            declListPush(&decls, ns[k], ne[k], depth, line, AETHER_DECL_LOCAL);
                        scan = t + 1;
                    }
                }
                cursor = scan;
                atStmtStart = 0;
                continue;
            }
        }

        /* `all NAME in` / `any NAME in` (D58): NAME is a loop variable of
         * the quantifier's condition and follows the loop-variable rule. In a
         * `@pre`/`@post` clause the parameters are not pushed yet: the name
         * waits for the next `fn`. */
        if (isIdentStartChar(c) && (cursor == source || (!isIdentChar(cursor[-1]) &&
                                                         cursor[-1] != '.'))) {
            const char *lineEnd = cursor;
            while (*lineEnd && *lineEnd != '\n') lineEnd++;
            if (startsWithWord(cursor, lineEnd, "all") || startsWithWord(cursor, lineEnd, "any")) {
                const char *scan = skipInlineSpaces(cursor + 3, lineEnd);
                const char *nameStart = scan;
                while (scan < lineEnd && isIdentChar(*scan)) scan++;
                const char *inWord = skipInlineSpaces(scan, lineEnd);
                if (scan > nameStart && isIdentStartChar(*nameStart) &&
                    startsWithWord(inWord, lineEnd, "in")) {
                    const char *ls = cursor;
                    while (ls > source && ls[-1] != '\n') ls--;
                    ls = skipInlineSpaces(ls, lineEnd);
                    if (*ls == '@') {
                        declListPush(&contractQuants, nameStart, scan, 0, line,
                                     AETHER_DECL_LOOP);
                    } else {
                        checkQuantifierName(nameStart, scan, line, depth, &decls, &globals);
                    }
                    cursor = scan;
                    atStmtStart = 0;
                    continue;
                }
            }
            while (*cursor && isIdentChar(*cursor)) cursor++;
            atStmtStart = 0;
            continue;
        }
        atStmtStart = 0;
        cursor++;
    }

    declListFree(&decls);
    declListFree(&globals);
    declListFree(&contractQuants);
}

/* --------------------------------------------------------------------------
 * AST-based effect fence (FX-001) and purity (ANN-001) checks.
 *
 * These replace the old physical-line source scan, which had three verified
 * defects: a call split across lines escaped the fence entirely, `fx` with its
 * `{` on the next line drew a spurious FX-001, and an fx block inside a @pure
 * function was not rejected. The parser registers the erased facts (fx blocks,
 * @pure decls, alias surface spellings) in side registries -- see parser.h --
 * and this walk enforces the rules on the real AST, so token layout is
 * irrelevant and node tokens supply true line numbers.
 * -------------------------------------------------------------------------- */

/* Line for a diagnostic at `node`: its own token, else the first line found in
 * its immediate operands (mirrors the compiler's getLine, then goes deeper). */
static int aetherAstNodeLine(const AST *node) {
    int i;

    if (!node || astNoRoomFor(node)) {
        return 0;
    }
    if (node->token && node->token->line > 0) {
        return node->token->line;
    }
    if (node->left) {
        int line = aetherAstNodeLine(astOwnLeft(node));
        if (line > 0) {
            return line;
        }
    }
    for (i = 0; i < node->child_count; i++) {
        int line = aetherAstNodeLine(node->children[i]);
        if (line > 0) {
            return line;
        }
    }
    return 0;
}

/* Display name for a function: methods are declared under the mangled
 * `Type.method` name, but diagnostics quote the bare method name (matching
 * the wording the old source scan produced from the `fn` line). */
static const char *aetherBareFunctionName(const char *name) {
    name = aetherAstFunctionDisplayName(name);
    const char *dot = name ? strrchr(name, '.') : NULL;
    return (dot && dot[1]) ? dot + 1 : name;
}

/* Compile-time arity guard for a small, hand-verified set of fixed-arity
 * builtins (BUILT-002).
 *
 * These all previously reached the VM and failed at *runtime*, so a wrong-arity
 * call sailed past `--no-run` and only died once that line executed -- a
 * generated program could pass a compile-only gate and then blow up on its
 * first formatted number. `format_float` is the motivating case: the guide's
 * Real->Text row lists canonical `format_float(r, prec)` beside the forbidden,
 * println-only `r:0:prec`, and models splice the width slot out of the second
 * into the first, producing `format_float(r, 0, prec)` (see the 2026-07-26
 * transcript findings in docs/ideas_and_todo.md).
 *
 * Every min/max pair below is read off the corresponding `arg_count` guard in
 * pscal-core (builtin.c / ext_builtins/strings/parse.c) -- do NOT add an entry
 * from a doc signature alone. `format_float`'s published signature says two
 * parameters, but the VM accepts one or two; guessing from the signature would
 * have rejected the valid one-argument call. Builtins with genuinely variadic
 * or overloaded arity (length, println, write) are deliberately absent. */
typedef struct {
    const char *name;
    size_t nameLen;
    int minArgs;
    int maxArgs;
} AetherBuiltinArity;

static const AetherBuiltinArity kAetherBuiltinArity[] = {
    {"formatfloat", 11, 1, 2},
    {"realtostr",    9, 1, 1},
    {"clamp",        5, 3, 3},
    {"min",          3, 2, 2},
    {"max",          3, 2, 2},
    {"ord",          3, 1, 1},
    {"chr",          3, 1, 1},
    {"copy",         4, 3, 3},
    {"pos",          3, 2, 2},
    {"trim",         4, 1, 1},
    {"parse_int",    9, 1, 1},
    {"parse_float", 11, 1, 1},
    {"parse_bool",  10, 1, 1},
    {"split",        5, 2, 2},
    /* D96: the one-argument math helpers and power, each read off its
     * `arg_count` guard in pscal-core's builtin.c. `round(1.567, 2)`,
     * `abs(1, 2)` and `pow(2)` compiled, ran when the line was never reached,
     * and otherwise stopped with the engine's uncoded "Round expects 1
     * argument."; the guides call a wrong argument count BUILT-002. */
    {"round",        5, 1, 1},
    {"abs",          3, 1, 1},
    {"sqrt",         4, 1, 1},
    {"sqr",          3, 1, 1},
    {"floor",        5, 1, 1},
    {"ceil",         4, 1, 1},
    {"trunc",        5, 1, 1},
    {"sin",          3, 1, 1},
    {"cos",          3, 1, 1},
    {"tan",          3, 1, 1},
    {"exp",          3, 1, 1},
    {"ln",           2, 1, 1},
    {"log10",        5, 1, 1},
    {"power",        5, 2, 2},
    {"pow",          3, 2, 2},
    /* The modern standard surface (D56-D61): arities of pscal-core's
     * ext_builtins/strings/stdlib.c and of the aliased mstream/file builtins. */
    {"aether_repeat_array", 19, 2, 2},
    {"aether_upper", 12, 1, 1},
    {"aether_lower", 12, 1, 1},
    {"aether_replace", 14, 3, 3},
    {"aether_contains", 15, 2, 2},
    {"aether_starts_with", 18, 2, 2},
    {"aether_ends_with", 16, 2, 2},
    {"aether_index_of", 15, 2, 2},
    {"aether_repeat", 13, 2, 2},
    {"aether_join", 11, 2, 2},
    {"aether_same", 11, 2, 2},
    {"aether_is_digit", 15, 1, 1},
    {"aether_is_alpha", 15, 1, 1},
    {"aether_is_alnum", 15, 1, 1},
    {"aether_is_space", 15, 1, 1},
    {"aether_is_upper", 15, 1, 1},
    {"aether_is_lower", 15, 1, 1},
    {"aether_sum", 10, 1, 1},
    {"aether_min_of", 13, 1, 1},
    {"aether_max_of", 13, 1, 1},
    {"aether_sorted", 13, 1, 1},
    {"aether_sorted_desc", 18, 1, 1},
    {"aether_reversed", 15, 1, 1},
    {"aether_count", 12, 2, 2},
    {"aether_sorted_by", 16, 2, 2},
    {"aether_sorted_by_desc", 21, 2, 2},
    {"aether_round_to", 15, 2, 2},
    {"aether_read_file", 16, 1, 1},
    {"aether_read_lines", 17, 1, 1},
    {"aether_write_file", 17, 2, 2},
    {"aether_append_file", 18, 2, 2},
    {"aether_delete_file", 18, 1, 1},
    {"aether_rename_file", 18, 2, 2},
    {"aether_mstream_byte_at", 22, 2, 2},
    {"aether_mstream_bytes", 20, 1, 1},
    {"aether_mstream_write_bytes", 26, 2, 2},
    {"aether_try_mstream_save", 23, 2, 2},
    {"aether_json_escape", 18, 1, 1},
    {"aether_toon_encode", 18, 1, 1},
    {"aether_try_write_file", 21, 2, 2},
    {"aether_try_append_file", 22, 2, 2},
    {"aether_binary_search", 20, 2, 2},
    {"aether_lower_bound", 18, 2, 2},
    {"aether_unique", 13, 1, 1},
    {"fileexists", 10, 1, 1},
    {"aether_read_line", 16, 0, 0},
    {"aether_read_all_stdin", 21, 0, 0},
    {"aether_args", 11, 0, 0},
    {"aether_clock_ms", 15, 0, 0},
    {"aether_monotonic_ms", 19, 0, 0},
    {"aether_int_to_hex", 17, 1, 2},
    {"aether_int_to_bin", 17, 1, 2},
    {"aether_bit_count", 16, 1, 1},
    {"aether_now_text", 15, 0, 0},
    {"mstreamcreate", 13, 0, 0},
    {"mstreamfromstring", 17, 1, 1},
    {"mstreambuffer", 13, 1, 1},
    {"mstreamappendbyte", 17, 2, 2},
    {"mstreamsavetofile", 17, 2, 2},
    {"mstreamfree", 11, 1, 1},
    {"aether_mstream_append_text", 26, 2, 2},
    {"aether_mstream_length", 21, 1, 1},
    {"aether_mstream_load", 19, 1, 1},
    /* The environment, working-directory, DNS, HTTP and socket builtins
     * (1.0-beta2): each guard is pscal-core's arg_count check (builtin.c,
     * builtin_network_api.c, ext_builtins/system/getcurrentdir.c). */
    {"getenv", 6, 1, 1},
    {"getenvint", 9, 2, 2},
    {"getcurrentdir", 13, 0, 0},
    {"systeminfo", 10, 0, 1},
    {"dnslookup", 9, 1, 1},
    {"httpsession", 11, 0, 0},
    {"httpclose", 9, 1, 1},
    {"httpsetheader", 13, 3, 3},
    {"httprequest", 11, 5, 5},
    {"httperrorcode", 13, 1, 1},
    {"httplasterror", 13, 1, 1},
    {"httpgetheader", 13, 2, 2},
    {"httpgetlastheaders", 18, 1, 1},
    {"httpclearheaders", 16, 1, 1},
    {"httpsetoption", 13, 3, 3},
    {"httprequesttofile", 17, 5, 5},
    {"httprequestasync", 16, 4, 4},
    {"httpisdone", 10, 1, 1},
    {"httpcancel", 10, 1, 1},
    {"httpawait", 9, 2, 2},
    {"httptryawait", 12, 2, 2},
    {"httprequestasynctofile", 22, 5, 5},
    {"httpgetasyncprogress", 20, 1, 1},
    {"httpgetasynctotal", 17, 1, 1},
    {"socketcreate", 12, 1, 2},
    {"socketconnect", 13, 3, 3},
    {"socketbind", 10, 2, 2},
    {"socketbindaddr", 14, 3, 3},
    {"socketlisten", 12, 2, 2},
    {"socketaccept", 12, 1, 1},
    {"socketpeeraddr", 14, 1, 1},
    {"socketsend", 10, 2, 2},
    {"socketreceive", 13, 2, 2},
    {"socketsetblocking", 17, 2, 2},
    {"socketpoll", 10, 3, 3},
    {"socketclose", 11, 1, 1},
    {"socketlasterror", 15, 0, 0},
    /* SQLite (ext_builtins/sqlite/sqlite_builtins.c guards); a statement
     * builtin with no guard of its own takes the handle alone. */
    {"sqliteopen", 10, 1, 1},
    {"sqliteclose", 11, 1, 1},
    {"sqliteexec", 10, 2, 2},
    {"sqliteprepare", 13, 2, 2},
    {"sqlitefinalize", 14, 1, 1},
    {"sqlitestep", 10, 1, 1},
    {"sqlitereset", 11, 1, 1},
    {"sqliteclearbindings", 19, 1, 1},
    {"sqlitecolumncount", 17, 1, 1},
    {"sqlitecolumntype", 16, 2, 2},
    {"sqlitecolumnname", 16, 2, 2},
    {"sqlitecolumnint", 15, 2, 2},
    {"sqlitecolumndouble", 18, 2, 2},
    {"sqlitecolumntext", 16, 2, 2},
    {"sqlitebindint", 13, 3, 3},
    {"sqlitebinddouble", 16, 3, 3},
    {"sqlitebindtext", 14, 3, 3},
    {"sqlitebindnull", 14, 2, 2},
    {"sqlitechanges", 13, 1, 1},
    {"sqlitelastinsertrowid", 21, 1, 1},
    {"sqliteerrmsg", 12, 1, 1},
    /* Maps (D68). */
    {"aether_map_has", 14, 2, 2},
    {"aether_map_get_or", 17, 3, 3},
    {"aether_map_remove", 17, 2, 2},
    {"aether_map_keys", 15, 1, 1},
    {"aether_map_int_keys", 19, 1, 1},
    {"aether_map_values", 17, 1, 1},
    {"aether_map_length", 17, 1, 1},
};

/* The argument counts the builtins_json listing documents, for a builtin the
 * table above does not list (`task_stats_json(h)` reached the engine, which
 * stopped with its own "ThreadStatsJson expects no arguments."). Built once
 * from each signature: `name(a: T, b: T = d) -> R`, overloads joined by `;`;
 * a parameter with a default is optional, `...` makes the count open. */
typedef struct {
    char name[64];
    int minArgs;
    int maxArgs;
    char ret[32]; /* the documented return type when every overload names the same
                   * concrete one (Int, Text[], ToonNode, ...); "" otherwise */
    bool isVoid;  /* every overload is documented `-> Void` (kept out of `ret`, which
                   * let-inference reads) */
    const char *sig; /* the documented signature (the builtin table's own string), for
                      * BUILT-002's hint */
} AetherSigArity;

/* Made once from the builtin table and only read after that, so every run shares it. */
static AetherSigArity *g_sigArity = NULL;
static int g_sigArityCount = 0;
static int g_sigArityCap = 0;
static pthread_once_t g_sigArityOnce = PTHREAD_ONCE_INIT;

/* One overload's parameter counts; false when it does not parse. */
static bool parseOneSignatureArity(const char *sig, const char *end, int *required, int *total) {
    const char *open = memchr(sig, '(', (size_t)(end - sig));
    if (!open) return false;
    int depth = 0, params = 0, optional = 0;
    bool any = false, variadic = false, hasDefault = false, paramVariadic = false;
    const char *p = open + 1;
    for (; p < end; p++) {
        char c = *p;
        if (c == '(' || c == '[') depth++;
        else if ((c == ')' || c == ']') && depth > 0) depth--;
        else if (c == ')' && depth == 0) break;
        else if (c == ',' && depth == 0) {
            if (any) { params++; if (hasDefault || paramVariadic) optional++; }
            any = false; hasDefault = false; paramVariadic = false;
            continue;
        } else if (c == '=' && depth == 0) hasDefault = true;
        else if (c == '.' && p + 2 < end && p[1] == '.' && p[2] == '.') variadic = paramVariadic = true;
        if (!isspace((unsigned char)c)) any = true;
    }
    if (p >= end) return false;
    /* `...` is zero or more: `println()` prints an empty line. */
    if (any) { params++; if (hasDefault || paramVariadic) optional++; }
    *required = params - optional;
    *total = variadic ? 255 : params;
    return true;
}

/* An overload's return type, when it is one an inferred `let` can carry:
 * a scalar, a TOON/stream handle, or an array of those. */
static bool signatureReturnType(const char *seg, const char *end, char *out, size_t cap) {
    const char *arrow = NULL;
    for (const char *s = seg; s + 1 < end; s++) {
        if (s[0] == '-' && s[1] == '>') arrow = s + 2;
    }
    if (!arrow) return false;
    while (arrow < end && isspace((unsigned char)*arrow)) arrow++;
    const char *stop = end;
    while (stop > arrow && isspace((unsigned char)stop[-1])) stop--;
    size_t n = (size_t)(stop - arrow);
    if (n == 0 || n >= cap) return false;
    size_t base = n;
    while (base >= 2 && arrow[base - 2] == '[' && arrow[base - 1] == ']') base -= 2;
    static const char *const kConcrete[] = {"Int", "Real", "Text", "Bool", "ToonDoc", "ToonNode",
                                            "MStream"};
    bool ok = false;
    for (size_t i = 0; i < sizeof(kConcrete) / sizeof(kConcrete[0]); i++) {
        if (strlen(kConcrete[i]) == base && strncmp(arrow, kConcrete[i], base) == 0) ok = true;
    }
    if (!ok) return false;
    memcpy(out, arrow, n);
    out[n] = '\0';
    return true;
}

static void aetherSigArityVisit(const char *name, const char *signature, void *ctx) {
    (void)ctx;
    if (!name || !signature || strlen(name) >= sizeof(g_sigArity[0].name)) return;
    int minArgs = 255, maxArgs = -1;
    char ret[32] = "";
    bool retAgreed = true;
    bool allVoid = true;
    const char *seg = signature;
    while (*seg) {
        const char *end = strchr(seg, ';');
        if (!end) end = seg + strlen(seg);
        int req = 0, tot = 0;
        if (!parseOneSignatureArity(seg, end, &req, &tot)) return;
        if (req < minArgs) minArgs = req;
        if (tot > maxArgs) maxArgs = tot;
        char r[32];
        {
            const char *arrow = NULL;
            for (const char *s = seg; s + 1 < end; s++)
                if (s[0] == '-' && s[1] == '>') arrow = s + 2;
            while (arrow && arrow < end && isspace((unsigned char)*arrow)) arrow++;
            const char *stop = end;
            while (arrow && stop > arrow && isspace((unsigned char)stop[-1])) stop--;
            if (!arrow || stop - arrow != 4 || strncmp(arrow, "Void", 4) != 0) allVoid = false;
        }
        if (!signatureReturnType(seg, end, r, sizeof(r))) retAgreed = false;
        else if (!ret[0]) snprintf(ret, sizeof(ret), "%s", r);
        else if (strcmp(ret, r) != 0) retAgreed = false;
        seg = *end ? end + 1 : end;
        while (*seg == ' ') seg++;
    }
    if (maxArgs < 0) return;
    if (!retAgreed) ret[0] = '\0';
    for (int i = 0; i < g_sigArityCount; i++) {
        if (strcmp(g_sigArity[i].name, name) == 0) {
            if (minArgs < g_sigArity[i].minArgs) g_sigArity[i].minArgs = minArgs;
            if (maxArgs > g_sigArity[i].maxArgs) g_sigArity[i].maxArgs = maxArgs;
            if (strcmp(g_sigArity[i].ret, ret) != 0) g_sigArity[i].ret[0] = '\0';
            if (!allVoid) g_sigArity[i].isVoid = false;
            if (!g_sigArity[i].sig) g_sigArity[i].sig = signature;
            return;
        }
    }
    if (g_sigArityCount == g_sigArityCap) {
        int ncap = g_sigArityCap ? g_sigArityCap * 2 : 128;
        AetherSigArity *g = (AetherSigArity *)realloc(g_sigArity, (size_t)ncap * sizeof(*g));
        if (!g) return;
        g_sigArity = g;
        g_sigArityCap = ncap;
    }
    AetherSigArity *e = &g_sigArity[g_sigArityCount++];
    snprintf(e->name, sizeof(e->name), "%s", name);
    e->minArgs = minArgs;
    e->maxArgs = maxArgs;
    snprintf(e->ret, sizeof(e->ret), "%s", ret);
    e->isVoid = allVoid;
    e->sig = signature;
}

static void aetherSigArityLoad(void) {
    pscalAetherForEachBuiltinName(aetherSigArityVisit, NULL);
}

static const AetherSigArity *aetherSignatureArity(const char *aetherName) {
    if (!aetherName) return NULL;
    pthread_once(&g_sigArityOnce, aetherSigArityLoad);
    for (int i = 0; i < g_sigArityCount; i++) {
        if (strcmp(g_sigArity[i].name, aetherName) == 0) return &g_sigArity[i];
    }
    return NULL;
}

int aetherBuiltinDocumentedVoid(const char *name) {
    if (!name) return 0;
    const char *aetherName = pscalAetherNameForBuiltin(name);
    /* Documented `-> Void`, but the engine returns an Int (1/0 or 0/-1), and a
     * program that stores it has always run (tests/fx/builtins/
     * http_async_progress_pass): leave them out until the documentation and
     * the engine agree (an owner question, 2026-12-02). */
    static const char *const kValuedDespiteDoc[] = {"http_cancel", "socket_close",
                                                    "socket_set_blocking"};
    for (size_t i = 0; i < sizeof(kValuedDespiteDoc) / sizeof(kValuedDespiteDoc[0]); i++) {
        if (strcmp(aetherName ? aetherName : name, kValuedDespiteDoc[i]) == 0) return 0;
    }
    const AetherSigArity *sa = aetherSignatureArity(aetherName ? aetherName : name);
    return sa && sa->isVoid;
}

const char *aetherBuiltinDocumentedReturnType(const char *name) {
    if (!name) return NULL;
    const char *aetherName = pscalAetherNameForBuiltin(name);
    const AetherSigArity *sa = aetherSignatureArity(aetherName ? aetherName : name);
    return (sa && sa->ret[0]) ? sa->ret : NULL;
}

/* `index_of(s, x, start)`, Python's `find` and JavaScript's `indexOf` with a
 * start: six benchmark failures stopped on the signatures alone (a walk over
 * the board's failing programs, 2026-12-08). The line is told searching the
 * rest and adding the start back, which keeps `-1` for none:
 * `let end: Int = index_of(text[start..], "\""); if end >= 0 { end = end + start; }`.
 * Only a `let NAME... =` or `NAME =` line whose whole value is the call is told. */
static bool aetherIndexOfFromHint(int line, char *out, size_t n) {
    const char *src = aetherGetLastSource();
    for (int l = 1; src && l < line && *src; src++)
        if (*src == '\n') l++;
    if (!src || !*src) return false;
    const char *eol = strchr(src, '\n');
    size_t len = eol ? (size_t)(eol - src) : strlen(src);
    if (len >= 400) return false;
    char buf[400];
    memcpy(buf, src, len);
    buf[len] = '\0';
    const char *p = buf;
    while (*p == ' ' || *p == '\t') p++;
    const char *stmt = p;
    if (strncmp(p, "let ", 4) == 0) {
        p += 4;
        while (*p == ' ') p++;
        if (strncmp(p, "mut ", 4) == 0) p += 4;
    }
    const char *name = p;
    while (isalnum((unsigned char)*p) || *p == '_') p++;
    int nameLen = (int)(p - name);
    if (nameLen == 0 || nameLen > 40) return false;
    const char *call = strstr(p, "index_of(");
    if (!call) return false;
    for (const char *q = p; q < call; q++)
        if (*q == '=' && (q[1] == '=' || (q > p && strchr("!<>=", q[-1])))) return false;
    const char *eq = strchr(p, '=');
    if (!eq || eq > call) return false;
    for (const char *q = eq + 1; q < call; q++)
        if (*q != ' ') return false;
    /* the three arguments, split at the top level */
    const char *a[3], *e[3];
    int k = 0, d = 0;
    const char *q = call + 9;
    a[0] = q;
    for (; *q; q++) {
        if (*q == '"') {
            for (q++; *q && *q != '"'; q++)
                if (*q == '\\' && q[1]) q++;
            if (!*q) return false;
            continue;
        }
        if (*q == '(' || *q == '[' || *q == '{') d++;
        else if ((*q == ']' || *q == '}') && d > 0) d--;
        else if (*q == ')') {
            if (d == 0) break;
            d--;
        } else if (*q == ',' && d == 0) {
            if (k >= 2) return false;
            e[k++] = q;
            a[k] = q + 1;
        }
    }
    if (*q != ')' || k != 2) return false;
    e[2] = q;
    /* the call is the whole value: only `;` and a comment may follow */
    const char *tail = q + 1;
    while (*tail == ' ') tail++;
    if (*tail == ';') tail++;
    while (*tail == ' ' || *tail == '\t') tail++;
    if (*tail && strncmp(tail, "//", 2) != 0) return false;
    for (int i = 0; i < 3; i++) {
        while (*a[i] == ' ') a[i]++;
        while (e[i] > a[i] && e[i][-1] == ' ') e[i]--;
        if (e[i] <= a[i]) return false;
    }
    /* the searched value is a name or a field path */
    for (const char *c = a[0]; c < e[0]; c++)
        if (!(isalnum((unsigned char)*c) || *c == '_' || *c == '.')) return false;
    bool simpleStart = true;
    for (const char *c = a[2]; c < e[2]; c++)
        if (!(isalnum((unsigned char)*c) || *c == '_' || *c == '.')) simpleStart = false;
    int al = (int)(e[0] - a[0]), bl = (int)(e[1] - a[1]), cl = (int)(e[2] - a[2]);
    snprintf(out, n,
             "`index_of` takes no start: search the rest and add the start back, which keeps `-1` "
             "for none: line %d is `%.*sindex_of(%.*s[%.*s..], %.*s); if %.*s >= 0 { %.*s = %.*s + %s%.*s%s; }`.",
             line, (int)(call - stmt), stmt, al, a[0], cl, a[2], bl, a[1], nameLen, name, nameLen, name,
             nameLen, name, simpleStart ? "" : "(", cl, a[2], simpleStart ? "" : ")");
    return true;
}

/* `round(x, 2)`, the places other languages give `round` (Python's,
 * PowerShell's `[math]::Round`, C#'s `Math.Round`): Aether's `round` takes
 * one argument, and `round_to(x, digits)` the places. A model tester's
 * PowerShell series mended `[math]::Round(b / 1024, 2)` to `round(b / 1024,
 * 2)` (round 1305), and a mended program got BUILT-002 with no hint. The
 * line's call, in Aether's form. */
static bool aetherRoundPlacesHint(int line, char *out, size_t n) {
    const char *src = aetherGetLastSource();
    for (int l = 1; src && l < line && *src; src++)
        if (*src == '\n') l++;
    if (!src) return false;
    const char *at = NULL;
    for (const char *q = src; *q && *q != '\n'; q++)
        if (strncmp(q, "round(", 6) == 0 &&
            (q == src || !(isalnum((unsigned char)q[-1]) || q[-1] == '_' || q[-1] == '.'))) {
            at = q;
            break;
        }
    const char *a = at ? at + 6 : NULL, *close = NULL;
    int d = 0;
    for (const char *q = a; q && *q && *q != '\n' && !close; q++) {
        if (*q == '"') {
            for (q++; *q && *q != '"' && *q != '\n'; q++)
                if (*q == '\\' && q[1]) q++;
            if (*q != '"') return false;
        } else if (*q == '(' || *q == '[' || *q == '{') d++;
        else if (*q == ')' || *q == ']' || *q == '}') {
            if (d-- == 0) close = q;
        }
    }
    if (close && close - a < 200)
        snprintf(out, n, "`round(%.*s)` is `round_to(%.*s)` in Aether: `round` takes one argument and rounds to a "
                         "whole number, and `round_to(x, digits)` keeps the places.",
                 (int)(close - a), a, (int)(close - a), a);
    else
        snprintf(out, n, "`round` takes one argument and rounds to a whole number: `round_to(x, 2)` keeps two "
                         "places.");
    return true;
}

/* BUILT-002 for a builtin called with the wrong number of arguments. When the
 * name is also a shorter guess at a function the program declares or imports
 * (`clamp(141)` with `clampScore` exported), the arity was never the point:
 * the hint names that function. */
static void aetherReportBuiltinArityError(const char *display, int line, const char *detail) {
    /* an R line's `round(x, 2)`: the line in Aether's words (r_hints.c) */
    const char *near = aetherRLineHint(line);
    if (!near) near = aetherHaskellLineHint(line);
    if (!near) near = aetherCLineHint(line);
    if (!near) near = aetherPyLineHint(line);
    if (!near) near = aetherNearFunctionHint(display, 1);
    static PSCAL_THREAD_LOCAL char roundHint[600];
    if (!near && detail && strcmp(display, "round") == 0 && strstr(detail, "but 2 were") &&
        aetherRoundPlacesHint(line, roundHint, sizeof(roundHint)))
        near = roundHint;
    if (!near && detail && (strcmp(display, "max") == 0 || strcmp(display, "min") == 0)) {
        int isMax = display[1] == 'a';
        if (strstr(detail, "but 1 was"))
            near = isMax ? "for the largest value of a list, write `max_of(xs)`."
                         : "for the smallest value of a list, write `min_of(xs)`.";
        else if (!strstr(detail, "but 0 were"))
            near = isMax ? "for three values write `max(max(a, b), c)`, or `max_of(xs)` for a list."
                         : "for three values write `min(min(a, b), c)`, or `min_of(xs)` for a list.";
    }
    /* PHP's `count($parts)` is the length (a model tester's PHP series,
     * walked ahead of round 728: the signatures alone left it). */
    if (!near && detail && strcmp(display, "count") == 0 && strstr(detail, "but 1 was"))
        near = "the number of items is `length(xs)`; `count(xs, v)` counts how many items are `v`.";
    static PSCAL_THREAD_LOCAL char idxHint[600];
    if (!near && detail && strcmp(display, "index_of") == 0 && strstr(detail, "but 3 were")) {
        if (aetherIndexOfFromHint(line, idxHint, sizeof(idxHint)))
            near = idxHint;
        else
            near = "`index_of` takes no start: search the rest, `index_of(s[start..], x)`, and add `start` "
                   "to a found index, which keeps `-1` for none.";
    }
    /* Otherwise the documented signature, which the count alone does not
     * give: `sqlite_bind_null(ins, 3, 3)` was told only "takes 2 arguments"
     * (another model's 1.2 probe, 2026-12-06). Overloads are joined by `;`. */
    char sigHint[512];
    if (!near) {
        const char *an = pscalAetherNameForBuiltin(display);
        const AetherSigArity *sa = aetherSignatureArity(an ? an : display);
        if (sa && sa->sig && strlen(sa->sig) < 300) {
            int forms = 1;
            for (const char *s = sa->sig; *s; s++)
                if (*s == ';') forms++;
            size_t k = (size_t)snprintf(sigHint, sizeof(sigHint), "%s `",
                                        forms > 1 ? "its signatures are" : "its signature is");
            int seen = 1;
            for (const char *s = sa->sig; *s && k + 8 < sizeof(sigHint); s++) {
                if (*s == ';') {
                    seen++;
                    k += (size_t)snprintf(sigHint + k, sizeof(sigHint) - k, "%s",
                                          seen == forms ? "` and `" : "`, `");
                    while (s[1] == ' ') s++;
                } else {
                    sigHint[k++] = *s;
                }
            }
            if (k + 3 < sizeof(sigHint)) {
                snprintf(sigHint + k, sizeof(sigHint) - k, "`.");
                near = sigHint;
            }
        }
    }
    if (!near) {
        reportAetherErrorCoded("BUILT-002", "builtin", line, detail);
        return;
    }
    fprintf(stderr, "%s:%d: [BUILT-002] Aether builtin error: %s\n",
            g_aether_source_path ? g_aether_source_path : "<aether>", line,
            detail ? detail : "unknown error");
    fprintf(stderr, "hint: %s\n", near);
    aetherReportGuideHelp("BUILT-002");
    pascal_semantic_error_count++;
}

static void aetherReportArity(const char *display, int minArgs, int maxArgs, int given, int line) {
    char detail[256];
    if (minArgs == maxArgs) {
        snprintf(detail, sizeof(detail), "'%s' takes %d argument%s, but %d %s given.", display,
                 minArgs, minArgs == 1 ? "" : "s", given, given == 1 ? "was" : "were");
    } else if (maxArgs >= 255 && given > maxArgs) {
        /* `println` with 256 values said it "takes at least 0 arguments, but
         * 256 were given" (the campaign, 2026-12-16): the ceiling is the one
         * every call has. */
        snprintf(detail, sizeof(detail),
                 "a call takes at most %d arguments, and this '%s' has %d: join the pieces into a Text "
                 "first, or print them in two calls.", maxArgs, display, given);
    } else if (maxArgs >= 255) {
        snprintf(detail, sizeof(detail), "'%s' takes at least %d argument%s, but %d %s given.",
                 display, minArgs, minArgs == 1 ? "" : "s", given, given == 1 ? "was" : "were");
    } else {
        snprintf(detail, sizeof(detail), "'%s' takes %d to %d arguments, but %d %s given.", display,
                 minArgs, maxArgs, given, given == 1 ? "was" : "were");
    }
    aetherReportBuiltinArityError(display, line, detail);
}

/* An imported module's export may share a builtin's name (`export fn
 * clamp(x: Int)`), and modules load only after the effects walk, so a call
 * with the export's arity was judged against the builtin's: `clamp(5)` was
 * "[BUILT-002] 'clamp' takes 3 arguments" (a model tester, 2026-11-30). In a
 * program that imports, the check waits until the modules are in
 * (aetherValidateModuleEffects) and skips a name a module declares. */
typedef struct {
    const AST *node;
    char *canonical;
    char *display;
    int line;
} AetherDeferredArity;

static PSCAL_THREAD_LOCAL AetherDeferredArity *g_aether_deferred_arity = NULL;
static PSCAL_THREAD_LOCAL size_t g_aether_deferred_arity_count = 0;
static PSCAL_THREAD_LOCAL size_t g_aether_deferred_arity_cap = 0;
static PSCAL_THREAD_LOCAL int g_aether_root_has_imports = 0;
static PSCAL_THREAD_LOCAL int g_aether_arity_deferring = 0;

static int aetherSubtreeHasImport(const AST *n, int depth) {
    if (!n || astNoRoomFor(n) || depth > 4) return 0;
    if (n->type == AST_USES_CLAUSE || n->type == AST_IMPORT) return 1;
    if (aetherSubtreeHasImport(astOwnLeft(n), depth + 1) || aetherSubtreeHasImport(n->right, depth + 1))
        return 1;
    for (int i = 0; i < n->child_count; i++)
        if (aetherSubtreeHasImport(n->children[i], depth + 1)) return 1;
    return 0;
}

static void aetherFreeDeferredArity(void) {
    for (size_t i = 0; i < g_aether_deferred_arity_count; i++) {
        free(g_aether_deferred_arity[i].canonical);
        free(g_aether_deferred_arity[i].display);
    }
    free(g_aether_deferred_arity);
    g_aether_deferred_arity = NULL;
    g_aether_deferred_arity_count = 0;
    g_aether_deferred_arity_cap = 0;
}

static void aetherDeferArity(const AST *node, const char *canonical, const char *display,
                             int line) {
    if (g_aether_deferred_arity_count == g_aether_deferred_arity_cap) {
        size_t cap = g_aether_deferred_arity_cap ? g_aether_deferred_arity_cap * 2 : 8;
        AetherDeferredArity *grown = (AetherDeferredArity *)realloc(
            g_aether_deferred_arity, cap * sizeof(*grown));
        if (!grown) return;
        g_aether_deferred_arity = grown;
        g_aether_deferred_arity_cap = cap;
    }
    AetherDeferredArity *d = &g_aether_deferred_arity[g_aether_deferred_arity_count];
    d->node = node;
    d->canonical = strdup(canonical);
    d->display = display ? strdup(display) : NULL;
    d->line = line;
    if (!d->canonical) {
        free(d->display);
        return;
    }
    g_aether_deferred_arity_count++;
}

static void aetherCheckBuiltinArity(const AST *node,
                                    const char *canonical,
                                    const char *display,
                                    int line) {
    size_t len;
    size_t i;

    if (!node || !canonical) {
        return;
    }
    /* A user's own top-level `fn max(a, b, c)` shadows the builtin; judge the
     * call against the declaration, not this table. Method calls carry a
     * receiver in ->left and are resolved by the field/method checker, so a
     * `type` with its own `min` method is not our business either. */
    if (node->left || aetherAstIsTopLevelUserFunction(canonical)) {
        return;
    }
    if (g_aether_arity_deferring && g_aether_root_has_imports) {
        aetherDeferArity(node, canonical, display, line);
        return;
    }
    /* `swap(a, b)`: the engine's `swap` writes through VAR parameters, which
     * an Aether call never passes (an argument is a copy), so every call
     * stopped at run time with the uncoded "Arguments to Swap must be
     * variables (VAR parameters)." (a C++ walk, 2026-12-06). A program's own
     * `fn swap` returned above, and a module's waits for the modules. */
    if (strcasecmp(canonical, "swap") == 0) {
        static PSCAL_THREAD_LOCAL char swapHint[300];
        snprintf(swapHint, sizeof(swapHint), "swap through a temporary: `let t = a; a = b; b = t;`.");
        const char *src = aetherGetLastSource();
        for (int l = 1; src && l < line && *src; src++)
            if (*src == '\n') l++;
        const char *at = NULL;
        for (const char *q = src; q && *q && *q != '\n'; q++) {
            if (strncmp(q, "swap(", 5) == 0 && (q == src || !(isalnum((unsigned char)q[-1]) || q[-1] == '_' ||
                                                              q[-1] == '.'))) { at = q; break; }
        }
        if (at && node->child_count == 2) {
            const char *a0 = at + 5, *comma = NULL, *e = a0;
            int d = 0;
            for (; *e && *e != '\n'; e++) {
                if (*e == '"') break;
                if (*e == '(' || *e == '[') d++;
                else if (*e == ']') d--;
                else if (*e == ')') { if (d == 0) break; d--; }
                else if (*e == ',' && d == 0) { if (comma) break; comma = e; }
            }
            if (*e == ')' && comma) {
                const char *x0 = a0, *x1 = comma, *y0 = comma + 1, *y1 = e;
                while (*x0 == ' ') x0++;
                while (x1 > x0 && x1[-1] == ' ') x1--;
                while (*y0 == ' ') y0++;
                while (y1 > y0 && y1[-1] == ' ') y1--;
                int xl = (int)(x1 - x0), yl = (int)(y1 - y0);
                if (xl > 0 && yl > 0 && xl < 50 && yl < 50)
                    snprintf(swapHint, sizeof(swapHint), "swap through a temporary: `let t = %.*s; %.*s = %.*s; %.*s "
                             "= t;`.", xl, x0, xl, x0, yl, y0, yl, y0);
            }
        }
        g_aetherNextErrorHint = swapHint;
        reportAetherErrorCoded("PARAM-001", "builtin", line,
                               "`swap(a, b)` cannot change its arguments: an argument is a copy, so the "
                               "caller's values stay where they are.");
        return;
    }
    len = strlen(canonical);
    for (i = 0; i < sizeof(kAetherBuiltinArity) / sizeof(kAetherBuiltinArity[0]); ++i) {
        const AetherBuiltinArity *entry = &kAetherBuiltinArity[i];
        char detail[256];
        int given;

        if (len != entry->nameLen || strncmp(canonical, entry->name, len) != 0) {
            continue;
        }
        given = node->child_count;
        /* D118: the field-name schema ast_stdlib.c gives toon_encode */
        if (given == 2 && strcmp(entry->name, "aether_toon_encode") == 0 && node->children[1] &&
            node->children[1]->type == AST_STRING && node->children[1]->token &&
            node->children[1]->token->value &&
            strncmp(node->children[1]->token->value, "@toon-schema\n", 13) == 0) {
            given = 1;
        }
        if (given >= entry->minArgs && given <= entry->maxArgs) {
            return;
        }
        if (entry->minArgs == entry->maxArgs) {
            snprintf(detail,
                     sizeof(detail),
                     "'%s' takes %d argument%s, but %d %s given.",
                     display,
                     entry->minArgs,
                     entry->minArgs == 1 ? "" : "s",
                     given,
                     given == 1 ? "was" : "were");
        } else {
            snprintf(detail,
                     sizeof(detail),
                     "'%s' takes %d to %d arguments, but %d %s given.",
                     display,
                     entry->minArgs,
                     entry->maxArgs,
                     given,
                     given == 1 ? "was" : "were");
        }
        aetherReportBuiltinArityError(display, line, detail);
        return;
    }
    /* The rest of the fixed-arity math helpers, each read off its
     * `arg_count != N` guard in pscal-core (builtin.c, ext_builtins/math):
     * `atan2(y)` and `odd(1, 2)` compiled and stopped only when reached:
     * BUILT-002, as D96's fourteen are (D137). */
    {
        static const AetherBuiltinArity kArityWarn[] = {
            {"atan2", 5, 2, 2},   {"arctan", 6, 1, 1}, {"arcsin", 6, 1, 1}, {"arccos", 6, 1, 1},
            {"cotan", 5, 1, 1},   {"sinh", 4, 1, 1},   {"cosh", 4, 1, 1},   {"tanh", 4, 1, 1},
            {"odd", 3, 1, 1},     {"factorial", 9, 1, 1}, {"fibonacci", 9, 1, 1},
        };
        for (i = 0; i < sizeof(kArityWarn) / sizeof(kArityWarn[0]); ++i) {
            if (len != kArityWarn[i].nameLen || strncmp(canonical, kArityWarn[i].name, len) != 0) continue;
            int given = node->child_count;
            if (given != kArityWarn[i].minArgs) {
                char detail[256];
                snprintf(detail, sizeof(detail),
                         "'%s' takes %d argument%s, but %d %s given.",
                         display, kArityWarn[i].minArgs, kArityWarn[i].minArgs == 1 ? "" : "s", given,
                         given == 1 ? "was" : "were");
                aetherReportBuiltinArityError(display, line, detail);
            }
            return;
        }
    }
    /* Not in the table: the signature builtins_json documents, for a call
     * written with the Aether name (an engine name such as threadpoolsubmit
     * takes the engine's own arguments) that the prepass has not already
     * judged (the TOON getters). */
    const char *aetherName = pscalAetherNameForBuiltin(canonical);
    if (!aetherName) aetherName = canonical;
    /* `has_builtin(...)` arrives as the engine's hasextbuiltin (a prepass
     * rewrites the name as text), so the check below skipped it and
     * `has_builtin("println")` stopped at run time with the engine's uncoded
     * "has_builtin expects exactly 2 arguments." (an Aether battery,
     * 2026-12-02). Aether source reaches that name only through the rewrite. */
    if (strcasecmp(canonical, "hasextbuiltin") == 0) {
        aetherName = "has_builtin";
        display = "has_builtin";
    }
    if (!display || strcmp(display, aetherName) != 0 || aetherAstPrepassReportedArity(aetherName)) {
        return;
    }
    const AetherSigArity *sa = aetherSignatureArity(aetherName);
    if (sa) {
        int given = node->child_count;
        if (given < sa->minArgs || given > sa->maxArgs) {
            aetherReportArity(display ? display : sa->name, sa->minArgs, sa->maxArgs, given, line);
        }
    }
}

/* D69: a call inside a @pure function whose callee is not declared in this
 * file may name an imported module's export, and modules load only after this
 * walk (reaPerformSemanticAnalysis). Such calls wait here and are judged once
 * the modules are in (aetherValidateModuleEffects). */
typedef struct {
    char *canonical;
    char *display;
    char *pureFn;
    int line;
} AetherDeferredPurityCall;

static PSCAL_THREAD_LOCAL AetherDeferredPurityCall *g_aether_deferred_purity = NULL;
static PSCAL_THREAD_LOCAL size_t g_aether_deferred_purity_count = 0;
static PSCAL_THREAD_LOCAL size_t g_aether_deferred_purity_cap = 0;
static PSCAL_THREAD_LOCAL int g_aether_defer_unknown_callees = 0;

static void aetherDeferPurityCall(const char *canonical, const char *display,
                                  const char *pureFn, int line) {
    if (g_aether_deferred_purity_count == g_aether_deferred_purity_cap) {
        size_t cap = g_aether_deferred_purity_cap ? g_aether_deferred_purity_cap * 2 : 8;
        AetherDeferredPurityCall *grown = (AetherDeferredPurityCall *)realloc(
            g_aether_deferred_purity, cap * sizeof(*grown));
        if (!grown) return;
        g_aether_deferred_purity = grown;
        g_aether_deferred_purity_cap = cap;
    }
    AetherDeferredPurityCall *d = &g_aether_deferred_purity[g_aether_deferred_purity_count];
    d->canonical = strdup(canonical);
    d->display = strdup(display ? display : canonical);
    d->pureFn = strdup(pureFn);
    d->line = line;
    if (!d->canonical || !d->display || !d->pureFn) {
        free(d->canonical);
        free(d->display);
        free(d->pureFn);
        return;
    }
    g_aether_deferred_purity_count++;
}

static void aetherFreeDeferredPurityCalls(void) {
    for (size_t i = 0; i < g_aether_deferred_purity_count; i++) {
        free(g_aether_deferred_purity[i].canonical);
        free(g_aether_deferred_purity[i].display);
        free(g_aether_deferred_purity[i].pureFn);
    }
    free(g_aether_deferred_purity);
    g_aether_deferred_purity = NULL;
    g_aether_deferred_purity_count = 0;
    g_aether_deferred_purity_cap = 0;
}

/* True when no function or method holds `node`: a top-level statement. */
static bool aetherNodeOutsideRoutine(const AST *node) {
    for (const AST *a = node ? node->parent : NULL; a; a = a->parent)
        if (a->type == AST_FUNCTION_DECL || a->type == AST_PROCEDURE_DECL) return false;
    return node != NULL;
}

/* The line of `fn NAME(` in the source (a method `Type.name` inside `type
 * Type { ... }`), else 0. */
static int aetherFnLineByName(const char *src, const char *display) {
    if (!src || !display) return 0;
    const char *dot = strchr(display, '.');
    char want[80], typeName[80] = "";
    if (dot) {
        if ((size_t)(dot - display) >= sizeof(typeName)) return 0;
        snprintf(typeName, sizeof(typeName), "%.*s", (int)(dot - display), display);
        snprintf(want, sizeof(want), "%s", dot + 1);
    } else
        snprintf(want, sizeof(want), "%s", display);
    size_t wl = strlen(want), tl = strlen(typeName);
    bool inType = !dot;
    int line = 1;
    for (const char *ls = src; ls && *ls; line++) {
        const char *c = ls;
        while (*c == ' ' || *c == '\t') c++;
        if (dot && strncmp(c, "type ", 5) == 0) {
            const char *q = c + 5;
            while (*q == ' ') q++;
            inType = strncmp(q, typeName, tl) == 0 && !(isalnum((unsigned char)q[tl]) || q[tl] == '_');
        }
        if (strncmp(c, "export ", 7) == 0) c += 7;
        if (strncmp(c, "@pure ", 6) == 0) c += 6;
        if (inType && strncmp(c, "fn ", 3) == 0) {
            const char *q = c + 3;
            while (*q == ' ') q++;
            if (strncmp(q, want, wl) == 0) {
                q += wl;
                while (*q == ' ') q++;
                if (*q == '(') return line;
            }
        }
        ls = strchr(ls, '\n');
        if (ls) ls++;
    }
    return 0;
}

/* The line holding the `@pure` of the function declared at `fnLine`: the
 * annotations above it, or its own line. */
static int aetherPureLineAbove(const char *src, int fnLine) {
    for (int l = fnLine; src && l >= 1 && l > fnLine - 6; l--) {
        const char *ls = src;
        for (int k = 1; ls && k < l; k++) {
            ls = strchr(ls, '\n');
            if (ls) ls++;
        }
        if (!ls) return 0;
        while (*ls == ' ' || *ls == '\t') ls++;
        if (strncmp(ls, "@pure", 5) == 0 && !(isalnum((unsigned char)ls[5]) || ls[5] == '_')) return l;
        if (l != fnLine && *ls != '@') return 0;
    }
    return 0;
}

/* ANN-001 with lines: mark the helper `@pure` (the guide's remedy), or drop
 * the caller's `@pure` when the helper has effects (ten real failures of the
 * benchmark, 2026-12-08, told "remove @pure from 'solve'" with no line). */
static bool fnDeclSpan(const char *src, int line, int *from, int *to);

/* Whether the function declared at `line` has an `fx` block of its own. */
static bool aetherFnHasFx(const char *src, int line) {
    int from = 0, to = 0;
    if (!src || !fnDeclSpan(src, line, &from, &to)) return false;
    const char *ls = src;
    for (int l = 1; ls && l < line; l++) {
        ls = strchr(ls, '\n');
        if (ls) ls++;
    }
    for (int l = line; ls && *ls && l <= to; l++) {
        for (const char *c = ls; *c && *c != '\n'; c++) {
            if (*c == '"') {
                for (c++; *c && *c != '"' && *c != '\n'; c++)
                    if (*c == '\\' && c[1]) c++;
                if (*c != '"') break;
                continue;
            }
            if (c[0] == '/' && c[1] == '/') break;
            if (c[0] == 'f' && c[1] == 'x' && (c == ls || !(isalnum((unsigned char)c[-1]) || c[-1] == '_'))) {
                const char *q = c + 2;
                while (*q == ' ') q++;
                if (*q == '{') return true;
            }
        }
        ls = strchr(ls, '\n');
        if (ls) ls++;
    }
    return false;
}

static void aetherPurityCallDetail(char *detail, size_t n, const char *pureFn, const char *callee) {
    const char *src = aetherGetLastSource();
    int calleeLine = aetherFnLineByName(src, callee);
    int callerLine = aetherFnLineByName(src, pureFn);
    int pureLine = callerLine > 0 ? aetherPureLineAbove(src, callerLine) : 0;
    const char *cs = strchr(callee, '.') ? strchr(callee, '.') + 1 : callee;
    const char *ps = strchr(pureFn, '.') ? strchr(pureFn, '.') + 1 : pureFn;
    if (calleeLine > 0 && pureLine > 0 && pureLine != callerLine && aetherFnHasFx(src, calleeLine))
        /* the helper prints: the caller cannot be pure */
        snprintf(detail, n,
                 "pure function '%s' cannot call non-pure function '%s'.\n"
                 "hint: `fn %s` (line %d) has an `fx` block, so `%s` cannot be `@pure`: delete line %d, "
                 "its `@pure`.",
                 pureFn, callee, cs, calleeLine, ps, pureLine);
    else if (calleeLine > 0 && pureLine > 0 && pureLine != callerLine)
        snprintf(detail, n,
                 "pure function '%s' cannot call non-pure function '%s'.\n"
                 "hint: a `@pure` function calls only `@pure` ones: add `@pure` as the line above line %d, "
                 "`fn %s`. If `%s` has effects, delete line %d, the `@pure` of `fn %s`, instead.",
                 pureFn, callee, calleeLine, cs, cs, pureLine, ps);
    else
        snprintf(detail, n,
                 "pure function '%s' cannot call non-pure function '%s'.\n"
                 "hint: remove @pure from '%s', or make the call where effects are allowed.",
                 pureFn, callee, pureFn);
}

static void aetherCheckCallNode(const AST *node,
                                const char *canonical,
                                int fxDepth,
                                const char *pureFnName) {
    char detail[2048];
    const char *display;
    int isEffectful;
    int line;

    if (!node || !canonical || !*canonical) {
        return;
    }
    /* Diagnostics quote the surface spelling the user wrote (println, sleep,
     * task_spawn, ai_chat, ...), not the canonical builtin the AST carries.
     * Two alias layers exist: parsePrimary's aliasBuiltinName records per call
     * NODE; the text pre-pass (which rewrites same-line `name(` spans before
     * the lexer runs) records per (line, canonical). */
    line = aetherAstNodeLine(node);
    display = aetherAstCallSurfaceName(node);
    if (!display) {
        display = aetherAstAliasSurfaceAtLine(line, canonical);
    }
    if (!display) {
        display = aetherAstFunctionDisplayName(canonical);
    }
    aetherCheckBuiltinArity(node, canonical, display, line);
    isEffectful = aetherIsEffectfulBuiltin(canonical, strlen(canonical));
    if (isEffectful && aetherAstIsTopLevelUserFunction(canonical)) {
        /* A user-declared top-level function shadows a same-named vm_builtin
         * for effect purposes: the call targets the user's own declaration,
         * not the builtin, so it is judged by aetherAstLookupFunctionPurity
         * below instead (see the `swap` collision writeup in
         * docs/ideas_and_todo.md). A same-named builtin with no user
         * declaration still falls through to the check unchanged. */
        isEffectful = 0;
    }
    /* The checked-I/O helpers (D73) are declared fns over hidden builtins, but
     * they read files exactly as read_file does, so a call needs `fx` too. */
    if (aetherStdlibPreludeIsEffectful(canonical)) isEffectful = 1;

    /* In a @pure function an effect is one fault, reported once as ANN-001:
     * not FX-001 too, whose `fx` repair is itself an ANN-001, and inside an
     * fx block not again per call (the block's ANN-001 names the first). */
    /* `let a: Text = read_line(); let b: Text = read_line();` is one fault on its
     * line: the hint made the first message differ from the next, so the
     * de-duplication of equal messages printed it twice (a model tester's three
     * hundred and fifty-sixth round, 2026-12-04). */
    static PSCAL_THREAD_LOCAL int lastFxLine = -1;
    static PSCAL_THREAD_LOCAL char lastFxName[64];
    bool sameFxAsLast = line == lastFxLine && strncmp(lastFxName, display, sizeof(lastFxName) - 1) == 0;
    if (isEffectful && fxDepth == 0 && !pureFnName && !sameFxAsLast) {
        lastFxLine = line;
        snprintf(lastFxName, sizeof(lastFxName), "%s", display);
        /* A printing helper called inside `fx { show(); }` got the bare message, and a
         * model tester could not tell where the block goes (its two hundred and
         * sixth round, 2026-12-03). Once per program: the next ones are the same. */
        /* `fmt.Println(...)`, Go's print, reaches this check as 'Println': the
         * `fx` advice alone left `fmt.` in place (a model tester's Go series). */
        bool goPrint = strcmp(display, "Println") == 0 || strcmp(display, "Printf") == 0 ||
                       strcmp(display, "Print") == 0;
        /* Go's Println puts a space between its values and Aether's println
         * none: `println("best:", best.name, "avg:", avg)` printed
         * `best:avg:0.0` (a model tester's round 483). */
        bool goPrintln = strcmp(display, "Println") == 0;
        /* `System.out.println(...)` outside `fx` was told only to add the block;
         * the next call then named `System` (a model tester's Java series,
         * 2026-12-05): both in one message. */
        const AST *recv = node->left;
        bool javaOut = recv && recv->type == AST_FIELD_ACCESS && recv->left &&
                       recv->left->type == AST_VARIABLE && recv->left->token && recv->left->token->value &&
                       strcmp(recv->left->token->value, "System") == 0;
        bool javaPrintln = javaOut && strcmp(display, "println") == 0;
        /* `System.out.printf("%s %.2f%n", ...)`, told to drop `System.out`, then
         * warned that `%n` prints as it is: both in one hint (a model tester's
         * Java series, checked ahead of round 520). */
        char fmtFix[256];
        fmtFix[0] = '\0';
        const AST *fmtArg = NULL;
        for (int fi = 0; javaOut && fi < node->child_count && !fmtArg; fi++) {
            const AST *ch = node->children[fi];
            if (ch && ch->type == AST_STRING && ch->token && ch->token->value) fmtArg = ch;
        }
        if (javaOut && strcmp(display, "printf") == 0 && fmtArg && strstr(fmtArg->token->value, "%n")) {
            char f[96];
            size_t k = 0;
            for (const char *c = fmtArg->token->value; *c && k + 3 < sizeof(f); c++) {
                if (c[0] == '%' && c[1] == 'n') { f[k++] = '\\'; f[k++] = 'n'; c++; }
                else if (*c == '"' || *c == '\\') { f[k++] = '\\'; f[k++] = *c; }
                else if (*c == '\n') { f[k++] = '\\'; f[k++] = 'n'; }
                else f[k++] = *c;
            }
            f[k] = '\0';
            snprintf(fmtFix, sizeof(fmtFix), "\nhint: Aether has no `System.out`: drop it, and write the call inside "
                     "`fx { ... }`; `%%n` prints as it is, so end the format with `\\n`: `printf(\"%s\", ...)`.", f);
        }
        if (javaOut) {
            snprintf(detail, sizeof(detail), "call to '%s' requires an fx block.%s", display,
                     fmtFix[0] ? fmtFix : javaPrintln ? "\nhint: Aether has no `System.out`: write `println(...)` inside `fx { ... }`, "
                                   "with the values as separate arguments; it puts no space between them, so write "
                                   "the spaces into the text: `println(name, \" \", score)`."
                                 : "\nhint: Aether has no `System.out`: drop it, and write the call inside "
                                   "`fx { ... }`.");
            reportAetherError("effect", line, detail);
        } else {
        char topFx[200];
        /* Swift's `print` ends its line and Aether's does not: a file with no
         * `println` and no "\n" ran its lines together once the `fx` blocks
         * were in (a Swift walk ahead of round 613). */
        const char *src = aetherGetLastSource();
        bool lineless = src && strcmp(display, "print") == 0 && !strstr(src, "println(") &&
                        !strstr(src, "writeln(") && !strstr(src, "\\n");
        /* Swift's `print(lo, hi)` puts a space between its values and
         * Aether's puts none: `19` for `1 9` (a Swift walk ahead of round
         * 620). Two values side by side, neither a text: the call with
         * `" "` between them. */
        char spaced[120] = "";
        bool adjacent = false, simple = node && node->child_count >= 2 && node->child_count <= 4;
        size_t su = 0;
        for (int ci = 0; node && ci < node->child_count; ci++) {
            const AST *a = node->children[ci];
            const AST *b = ci + 1 < node->child_count ? node->children[ci + 1] : NULL;
            if (a && b && a->type != AST_STRING && b->type != AST_STRING) adjacent = true;
            if (!a || !(a->type == AST_VARIABLE || a->type == AST_NUMBER) || !a->token || !a->token->value ||
                strlen(a->token->value) > 24)
                simple = false;
            else if (simple)
                su += (size_t)snprintf(spaced + su, sizeof(spaced) - su, "%s%s", ci ? ", \" \", " : "",
                                       a->token->value);
            if (su >= sizeof(spaced)) simple = false;
        }
        if (adjacent && simple && (strcmp(display, "print") == 0 || strcmp(display, "println") == 0))
            snprintf(topFx, sizeof(topFx), "\nhint: put it in an `fx { ... }` block: `fx { println(%s); }`; the "
                     "values print with nothing between them, and `print` ends no line", spaced);
        else if (lineless)
            snprintf(topFx, sizeof(topFx), "\nhint: put it in an `fx { ... }` block: `fx { println(...); }`; "
                     "`print` ends no line, so a line is `println`");
        else
            snprintf(topFx, sizeof(topFx), "\nhint: put it in an `fx { ... }` block: `fx { %.40s(...); }`", display);
        /* the line's own call (a Go walk, 2026-12-06) */
        char goLine[1700] = "";
        if (goPrint) {
            char gh[560];
            if (aetherGoPrintLineHint(aetherGetLastSource(), line, gh, sizeof(gh)))
                snprintf(goLine, sizeof(goLine), "\nhint: %s", gh);
        } else {
            /* Lua's `print(string.format("%s: %d", name, n))` (a model
             * tester's Lua series, walked ahead of round 759) */
            const char *lua = aetherVbLineHint(line);
            if (!lua) lua = aetherPsLineHint(line);
            if (!lua) lua = aetherShLineHint(line);
            if (!lua) lua = aetherZigLineHint(line);
            if (!lua) lua = aetherNimLineHint(line);
            if (!lua) lua = aetherFSharpLineHint(line);
            if (!lua) lua = aetherSwiftLineHint(line);
            if (!lua) lua = aetherCsLineHint(line);
            if (!lua) lua = aetherPascalLineHint(line);
            if (!lua) lua = aetherFortranLineHint(line);
            if (!lua) lua = aetherMatlabLineHint(line);
            if (!lua) lua = aetherPerlLineHint(line);
            if (!lua) lua = aetherDartLineHint(line);
            if (!lua) lua = aetherRLineHint(line);
            if (!lua) lua = aetherHaskellLineHint(line);
            if (!lua) lua = aetherCLineHint(line);
            if (!lua) lua = aetherPyLineHint(line);
            if (!lua) lua = aetherLuaLineHint(line);
            if (!lua) lua = aetherScalaLineHint(line);
            if (!lua) lua = aetherJuliaLineHint(line);
            if (!lua) lua = aetherElixirLineHint(line);
            if (!lua) lua = aetherOcamlLineHint(line);
            if (lua) snprintf(goLine, sizeof(goLine), "\nhint: %s", lua);
        }
        /* A print on a line of its own inside a function: that line in an
         * `fx` block, which the generic hint did not write (a model tester's
         * round 817: the Julia hint was gone with the program's last `$`). */
        char ownLine[760] = "", topLine[760] = "";
        if (!goLine[0] && !goPrint && !goPrintln && src &&
            (strcmp(display, "println") == 0 || strcmp(display, "print") == 0 || strcmp(display, "printf") == 0)) {
            const char *ls = src;
            for (int l = 1; ls && l < line; l++) {
                ls = strchr(ls, '\n');
                if (ls) ls++;
            }
            if (ls) {
                while (*ls == ' ' || *ls == '\t') ls++;
                const char *le = strchr(ls, '\n');
                if (!le) le = ls + strlen(ls);
                while (le > ls && (le[-1] == ' ' || le[-1] == '\t' || le[-1] == '\r')) le--;
                if (le > ls && le[-1] == ';') le--;
                size_t dl = strlen(display);
                bool whole = le - ls > (long)dl + 1 && le - ls < 600 && strncmp(ls, display, dl) == 0 &&
                             ls[dl] == '(' && le[-1] == ')';
                /* the call's own `)` ends the line: nothing after it */
                int depth = 0;
                for (const char *c = ls + dl; whole && c < le; c++) {
                    if (*c == '"') {
                        for (c++; c < le && *c != '"'; c++)
                            if (*c == '\\' && c + 1 < le) c++;
                        if (c >= le) whole = false;
                    } else if (*c == '(') depth++;
                    else if (*c == ')' && --depth == 0 && c + 1 != le) whole = false;
                }
                /* a text FMT-001 flagged: the call it wrote, or none when it
                 * wrote no whole call (its warning tells the line) */
                const char *told = NULL;
                const AST *lit = node && node->child_count == 1 ? node->children[0] : NULL;
                bool flagged = lit && lit->type == AST_STRING && lit->token && lit->token->value &&
                               aetherFmtFixFor(line, lit->token->value, &told);
                const char *wc = told ? told : ls;
                int wl = told ? (int)strlen(told) : (int)(le - ls);
                /* a top-level `printf(...);` alone on its line: that line in
                 * an `fx` block (a model tester's C series, round 953) */
                if (whole && depth == 0 && !flagged && strcmp(display, "printf") == 0 &&
                    aetherNodeOutsideRoutine(node))
                    snprintf(topLine, sizeof(topLine), "\nhint: put it in an `fx { ... }` block: line %d is "
                             "`fx { %.*s; }`.", line, wl, wc);
                if (flagged && !told)
                    ;
                else if (whole && depth == 0 && g_fxHintGiven)
                    snprintf(ownLine, sizeof(ownLine), "\nhint: `fx { %.*s; }`", wl, wc);
                else if (whole && depth == 0)
                    snprintf(ownLine, sizeof(ownLine), "\nhint: put it in an `fx { ... }` block in this function's own "
                             "body: an `fx` block around a call of this function does not count; here, `fx { %.*s; }`",
                             wl, wc);
            }
        }
        /* `let doc: ToonDoc = toon_parse_file(p);` and `lines = read_lines(p);` on a
         * line of their own: the line the guide writes, `let doc: ToonDoc; fx { doc =
         * toon_parse_file(p); }`. Eleven archived first attempts in the boards of
         * 2026-12-02 and 2026-12-07 got the generic hint and kept the line through
         * every repair (2026-12-08). */
        char letLine[900] = "";
        if (!goLine[0] && !ownLine[0] && !goPrint && !goPrintln && src) {
            const char *ls = src;
            for (int l = 1; ls && l < line; l++) {
                ls = strchr(ls, '\n');
                if (ls) ls++;
            }
            if (ls) {
                while (*ls == ' ' || *ls == '\t') ls++;
                const char *le = strchr(ls, '\n');
                if (!le) le = ls + strlen(ls);
                while (le > ls && (le[-1] == ' ' || le[-1] == '\t' || le[-1] == '\r')) le--;
                /* a trailing `// note` is not part of the statement (a real
                 * failure's `let doc: ToonDoc = toon_parse_file(p); // ...`,
                 * 2026-12-08) */
                for (const char *c = ls; c + 1 < le; c++) {
                    if (*c == '"') {
                        for (c++; c < le && *c != '"'; c++)
                            if (*c == '\\' && c + 1 < le) c++;
                        if (c >= le) break;
                        continue;
                    }
                    if (c[0] == '/' && c[1] == '/') {
                        le = c;
                        while (le > ls && (le[-1] == ' ' || le[-1] == '\t')) le--;
                        break;
                    }
                }
                const char *eq = NULL;
                bool ended = le > ls && le[-1] == ';';
                if (ended) le--;
                for (const char *c = ls; ended && c < le; c++) {
                    if (*c == '"') {
                        for (c++; c < le && *c != '"'; c++)
                            if (*c == '\\' && c + 1 < le) c++;
                        continue;
                    }
                    if (*c == '(' || *c == '{') break;
                    if (*c == '=' && c[1] != '=' && c > ls && !strchr("=!<>+-*/", c[-1])) {
                        eq = c;
                        break;
                    }
                }
                const char *r = eq ? eq + 1 : NULL;
                while (r && r < le && *r == ' ') r++;
                const char *t1 = eq;
                while (t1 && t1 > ls && t1[-1] == ' ') t1--;
                bool isLet = eq && t1 - ls > 4 && strncmp(ls, "let ", 4) == 0;
                const char *n0 = isLet ? ls + 4 : ls, *n1 = n0;
                while (n0 < t1 && *n0 == ' ') n0++, n1++;
                while (n1 < (t1 ? t1 : ls) && (isalnum((unsigned char)*n1) || *n1 == '_')) n1++;
                size_t dl = strlen(display);
                bool callHere = false;
                for (const char *c = r; c && c + dl < le && !callHere; c++)
                    callHere = strncmp(c, display, dl) == 0 && c[dl] == '(' &&
                               (c == r || !(isalnum((unsigned char)c[-1]) || c[-1] == '_'));
                bool fxInside = false;
                for (const char *c = r; c && c + 2 < le && !fxInside; c++)
                    fxInside = c[0] == 'f' && c[1] == 'x' && (c[2] == ' ' || c[2] == '{');
                if (eq && r < le && callHere && !fxInside && n1 > n0 && n1 - n0 < 40 && le - ls < 400) {
                    if (isLet && (*n1 == ':' || *n1 == ' '))
                        snprintf(letLine, sizeof(letLine), g_fxHintGiven ? "\nhint: `%.*s; fx { %.*s = %.*s; }`"
                                 : "\nhint: declare the name, then set it in an `fx` block: `%.*s; fx { %.*s = %.*s; }`",
                                 (int)(t1 - ls), ls, (int)(n1 - n0), n0, (int)(le - r), r);
                    else if (!isLet && n1 == t1)
                        snprintf(letLine, sizeof(letLine), g_fxHintGiven ? "\nhint: `fx { %.*s = %.*s; }`"
                                 : "\nhint: set it in an `fx` block: `fx { %.*s = %.*s; }`",
                                 (int)(n1 - n0), n0, (int)(le - r), r);
                }
            }
        }
        /* `if !file_exists(p) {` and `loop line in read_lines(p) {`: the value taken
         * in an `fx` block first, then the header with it (six archived first
         * attempts on `file_exists`, 2026-12-08) */
        /* `loop line in read_all_stdin() {` loops over characters: its lines
         * are `split(read_all_stdin(), "\n")`, the guide's form (four real
         * failures, 2026-12-08) */
        static const struct { const char *fn, *var, *type, *pre, *post; } headerCalls[] = {
            {"file_exists", "found", "Bool", "", ""}, {"read_lines", "lines", "Text[]", "", ""},
            {"read_file", "text", "Text", "", ""}, {"read_line", "input", "Text", "", ""},
            {"toon_parse_file", "doc", "ToonDoc", "", ""},
            {"read_all_stdin", "lines", "Text[]", "split(", ", \"\\n\")"},
        };
        if (!letLine[0] && !goLine[0] && !ownLine[0] && !goPrint && !goPrintln && src) {
            int hc = -1;
            for (int i = 0; i < (int)(sizeof(headerCalls) / sizeof(headerCalls[0])); i++)
                if (strcmp(display, headerCalls[i].fn) == 0) hc = i;
            const char *ls = src;
            for (int l = 1; hc >= 0 && ls && l < line; l++) {
                ls = strchr(ls, '\n');
                if (ls) ls++;
            }
            if (hc >= 0 && ls) {
                while (*ls == ' ' || *ls == '\t') ls++;
                const char *le = strchr(ls, '\n');
                if (!le) le = ls + strlen(ls);
                while (le > ls && (le[-1] == ' ' || le[-1] == '\t' || le[-1] == '\r')) le--;
                bool header = le > ls && le[-1] == '{' && (strncmp(ls, "if ", 3) == 0 || strncmp(ls, "loop ", 5) == 0 ||
                                                         strncmp(ls, "while ", 6) == 0);
                size_t dl = strlen(display);
                const char *c0 = NULL, *c1 = NULL;
                for (const char *c = ls; header && c + dl < le && !c0; c++)
                    if (strncmp(c, display, dl) == 0 && c[dl] == '(' &&
                        (c == ls || !(isalnum((unsigned char)c[-1]) || c[-1] == '_')))
                        c0 = c;
                int depth = 0;
                for (const char *c = c0 ? c0 + dl : NULL; c && c < le && !c1; c++) {
                    if (*c == '"') {
                        for (c++; c < le && *c != '"'; c++)
                            if (*c == '\\' && c + 1 < le) c++;
                    } else if (*c == '(') depth++;
                    else if (*c == ')' && --depth == 0) c1 = c + 1;
                }
                if (c0 && c1 && le - ls < 300) {
                    char var[24];
                    snprintf(var, sizeof(var), "%s", headerCalls[hc].var);
                    size_t vl = strlen(var);
                    /* a name the program already uses anywhere (`let lines: Int = 0;`
                     * above `loop line in read_all_stdin()`) gets a `2` */
                    for (const char *c = src; *c; c++)
                        if (*c == '"') {
                            for (c++; *c && *c != '"' && *c != '\n'; c++)
                                if (*c == '\\' && c[1]) c++;
                            if (!*c) break;
                        } else if (c[0] == '/' && c[1] == '/') {
                            while (c[1] && c[1] != '\n') c++;
                        } else if (strncmp(c, var, vl) == 0 && (c == src || !(isalnum((unsigned char)c[-1]) || c[-1] == '_')) &&
                            !(isalnum((unsigned char)c[vl]) || c[vl] == '_')) {
                            snprintf(var, sizeof(var), "%s2", headerCalls[hc].var);
                            break;
                        }
                    bool split = headerCalls[hc].pre[0] != '\0';
                    if (split && *ls != 'l')
                        ; /* `if read_all_stdin() == ""`: no lines to take */
                    else
                    snprintf(letLine, sizeof(letLine), "\nhint: take the value in an `fx` block first, `let %s: %s; "
                             "fx { %s = %s%.*s%s; }`, then %s: `%.*s%s%.*s`", var, headerCalls[hc].type, var,
                             headerCalls[hc].pre, (int)(c1 - c0), c0, headerCalls[hc].post,
                             *ls == 'l' ? (split ? "loop over its lines" : "loop over it") : "test it",
                             (int)(c0 - ls), ls, var, (int)(le - c1), c1);
                }
            }
        }
        snprintf(detail, sizeof(detail), "call to '%s' requires an fx block.%s", display,
                 goLine[0] ? goLine
                 : letLine[0] ? letLine
                 : goPrintln ? "\nhint: Aether has no `fmt` package: write `println(...)` inside `fx { ... }`, with "
                             "the values as separate arguments; it puts no space between them, so write the "
                             "spaces into the text: `println(\"best: \", name, \" avg: \", avg)`."
                 : goPrint ? "\nhint: Aether has no `fmt` package: write `println(...)` (or `print(...)`) inside "
                           "`fx { ... }`, with the values as separate arguments."
                 : ownLine[0] && !aetherNodeOutsideRoutine(node) ? ownLine
                 : topLine[0] ? topLine
                 : g_fxHintGiven ? ""
                 : aetherNodeOutsideRoutine(node)
                               /* a top-level statement has no function around it (a model tester's
                                * Swift series, walked ahead of round 610) */
                               ? topFx
                               : "\nhint: put it in an `fx { ... }` block in this function's own body: "
                                 "an `fx` block around a call of this function does not count");
        if (!goPrint) g_fxHintGiven = 1;
        reportAetherError("effect", line, detail);
        }
    }
    if (pureFnName) {
        if (isEffectful && fxDepth > 0) {
            /* Reported with the enclosing fx block. */
        } else if (isEffectful) {
            snprintf(detail,
                     sizeof(detail),
                     "pure function '%s' cannot call effectful builtin '%s'.",
                     pureFnName,
                     display);
            reportAetherError("purity", line, detail);
        } else {
            int calleePure = 0;
            if (aetherAstLookupFunctionPurity(canonical, &calleePure)) {
                if (!calleePure) {
                    /* A nested fn (lifted as __aether_<host>_<name>) that
                     * shadows a top-level fn of the same name: the reader sees
                     * a @pure `helper` and is told `helper` is not pure (a
                     * model tester, 2026-12-01). Say which one is meant. */
                    size_t hostLen = 0;
                    const char *nestedHost = NULL;
                    if (display && strncmp(canonical, "__aether_", 9) == 0 &&
                        aetherAstIsTopLevelUserFunction(display)) {
                        size_t cl = strlen(canonical), dl = strlen(display);
                        if (cl > 9 + dl + 1 && canonical[cl - dl - 1] == '_' &&
                            strcmp(canonical + cl - dl, display) == 0) {
                            nestedHost = canonical + 9;
                            hostLen = cl - dl - 1 - 9;
                        }
                    }
                    if (nestedHost)
                        snprintf(detail, sizeof(detail),
                                 "pure function '%s' cannot call non-pure function '%s': this "
                                 "'%s' is the nested fn declared inside '%.*s', which shadows the "
                                 "top-level '%s'. Mark the nested fn @pure, or rename it.",
                                 pureFnName, display, display, (int)hostLen, nestedHost, display);
                    else
                        /* The bare rule gave no next step (a model tester,
                         * 2026-12-02, on a method that changes self). */
                        aetherPurityCallDetail(detail, sizeof(detail), pureFnName, display);
                    reportAetherError("purity", line, detail);
                }
            } else if (g_aether_defer_unknown_callees) {
                aetherDeferPurityCall(canonical, display, pureFnName, line);
            }
        }
    }
}

static void aetherWalkEffectsAndPurity(const AST *node, int fxDepth, const char *pureFnName);

/* The first call to an effectful builtin in this subtree, judged as
 * aetherCheckCallNode judges one (not crossing into a nested declaration),
 * with its canonical name; NULL when there is none. */
static const AST *aetherFirstEffectfulCall(const AST *node, const char **canonicalOut) {
    const char *name = NULL;
    const AST *found;
    int i;

    if (!node || astNoRoomFor(node) || aetherAstNodeIsSynthesizedSubtree(node)) {
        return NULL;
    }
    if (node->type == AST_FUNCTION_DECL || node->type == AST_PROCEDURE_DECL) {
        return NULL;
    }
    if (node->type == AST_WRITELN || node->type == AST_WRITE) {
        *canonicalOut = node->type == AST_WRITELN ? "writeln" : "write";
        return node;
    }
    if (node->type == AST_PROCEDURE_CALL && node->token) {
        name = node->token->value;
    }
    if (name && *name &&
        ((aetherIsEffectfulBuiltin(name, strlen(name)) && !aetherAstIsTopLevelUserFunction(name)) ||
         aetherStdlibPreludeIsEffectful(name))) {
        *canonicalOut = name;
        return node;
    }
    if ((found = aetherFirstEffectfulCall(astOwnLeft(node), canonicalOut)) ||
        (found = aetherFirstEffectfulCall(node->right, canonicalOut)) ||
        (found = aetherFirstEffectfulCall(node->extra, canonicalOut))) {
        return found;
    }
    for (i = 0; i < node->child_count; i++) {
        if ((found = aetherFirstEffectfulCall(node->children[i], canonicalOut))) {
            return found;
        }
    }
    return NULL;
}

static void aetherWalkEffectsAndPurityOperands(const AST *node,
                                               int fxDepth,
                                               const char *pureFnName) {
    int i;

    aetherWalkEffectsAndPurity(astOwnLeft(node), fxDepth, pureFnName);
    aetherWalkEffectsAndPurity(node->right, fxDepth, pureFnName);
    aetherWalkEffectsAndPurity(node->extra, fxDepth, pureFnName);
    for (i = 0; i < node->child_count; i++) {
        aetherWalkEffectsAndPurity(node->children[i], fxDepth, pureFnName);
    }
}

static void aetherWalkEffectsAndPurity(const AST *node, int fxDepth, const char *pureFnName) {
    if (!node || astNoRoomFor(node)) {
        return;
    }
    if (aetherAstNodeIsSynthesizedSubtree(node)) {
        /* Compiler-injected machinery (contract-guard failure paths call
         * writeln/halt); not user code, so not subject to the fence. */
        return;
    }

    switch (node->type) {
        case AST_FUNCTION_DECL:
        case AST_PROCEDURE_DECL: {
            /* Function boundary: neither the effect fence nor the purity
             * context crosses into a declaration's subtree. */
            const char *declName =
                (node->token && node->token->value) ? node->token->value : NULL;
            const char *innerPure = NULL;
            int isPure = 0;

            if (declName && aetherAstLookupFunctionPurity(declName, &isPure) && isPure) {
                innerPure = aetherBareFunctionName(declName);
            }
            aetherWalkEffectsAndPurityOperands(node, 0, innerPure);
            return;
        }
        case AST_PROCEDURE_CALL:
            if (node->token && node->token->value) {
                aetherCheckCallNode(node, node->token->value, fxDepth, pureFnName);
            }
            break;
        case AST_WRITELN:
            aetherCheckCallNode(node, "writeln", fxDepth, pureFnName);
            break;
        case AST_WRITE:
            aetherCheckCallNode(node, "write", fxDepth, pureFnName);
            break;
        default:
            break;
    }

    if (aetherAstNodeIsFxBlock(node)) {
        /* The guide's exclusion: @pure functions may not contain fx blocks
         * (an effect region inside a purity contract is a contradiction even
         * when the block is empty today). */
        if (pureFnName) {
            char detail[512];
            const char *canonical = NULL;
            const AST *call = aetherFirstEffectfulCall(node, &canonical);
            int fxLine = aetherAstFxBlockLine(node);
            if (fxLine <= 0) {
                fxLine = aetherAstNodeLine(node);
            }
            if (call) {
                int callLine = aetherAstNodeLine(call);
                const char *display = aetherAstCallSurfaceName(call);
                if (!display) display = aetherAstAliasSurfaceAtLine(callLine, canonical);
                if (!display) display = aetherAstFunctionDisplayName(canonical);
                int fnL = aetherFnLineByName(aetherGetLastSource(), pureFnName);
                int pureL = fnL > 0 ? aetherPureLineAbove(aetherGetLastSource(), fnL) : 0;
                if (pureL > 0 && pureL != fnL)
                    /* `@pure fn main()` printing its results (two real
                     * failures, 2026-12-08, with no hint) */
                    snprintf(detail, sizeof(detail),
                             "pure function '%s' contains an fx block calling effectful builtin '%s'.\n"
                             "hint: a `@pure` function has no effects: delete line %d, its `@pure`.",
                             pureFnName, display ? display : canonical, pureL);
                else
                    snprintf(detail, sizeof(detail),
                             "pure function '%s' contains an fx block calling effectful builtin '%s'.",
                             pureFnName, display ? display : canonical);
            } else {
                snprintf(detail, sizeof(detail),
                         "pure function '%s' contains an fx block.", pureFnName);
            }
            reportAetherError("purity", fxLine, detail);
        }
        fxDepth++;
    }
    aetherWalkEffectsAndPurityOperands(node, fxDepth, pureFnName);
}

static void aetherValidateEffectsAndPurity(const AST *root) {
    aetherFreeDeferredPurityCalls();
    aetherFreeDeferredArity();
    g_aether_root_has_imports = aetherSubtreeHasImport(root, 0);
    g_aether_defer_unknown_callees = 1;
    g_aether_arity_deferring = 1;
    aetherWalkEffectsAndPurity(root, 0, NULL);
    g_aether_arity_deferring = 0;
    g_aether_defer_unknown_callees = 0;
}

/* D69: an imported module follows the same effect rules as the importer. Its
 * AST is separate and loads only during reaPerformSemanticAnalysis, so the
 * walk above never saw it: a module function could call `println` with no
 * `fx`, a module's @pure export could call an effectful helper, and a @pure
 * function could call an effectful export, all silently. Each module is walked
 * under its own path (as aetherValidateTypeNames does), then the importer's
 * deferred @pure calls are judged against the now-registered module
 * functions. */
static void aetherValidateModuleEffects(const AST *root) {
    int moduleCount = aetherGetLoadedModuleCount();
    for (int i = 0; i < moduleCount; i++) {
        const AST *m = aetherGetModuleAST(i);
        if (!m || m == root) continue;
        const char *savedPath = g_aether_source_path;
        const char *path = aetherGetModulePath(i);
        if (path) g_aether_source_path = path;
        aetherWalkEffectsAndPurity(m, 0, NULL);
        g_aether_source_path = savedPath;
    }
    for (size_t i = 0; i < g_aether_deferred_purity_count; i++) {
        const AetherDeferredPurityCall *d = &g_aether_deferred_purity[i];
        int calleePure = 0;
        if (aetherAstLookupFunctionPurity(d->canonical, &calleePure) && !calleePure) {
            char detail[512];
            aetherPurityCallDetail(detail, sizeof(detail), d->pureFn, d->display);
            reportAetherError("purity", d->line, detail);
        }
    }
    aetherFreeDeferredPurityCalls();
    /* The arity checks that waited for the modules: a name a module declares
     * is that module's function, judged by rea against its own signature. */
    for (size_t i = 0; i < g_aether_deferred_arity_count; i++) {
        const AetherDeferredArity *d = &g_aether_deferred_arity[i];
        if (aetherAstLookupFunctionPurity(d->canonical, NULL)) continue;
        aetherCheckBuiltinArity(d->node, d->canonical, d->display, d->line);
    }
    aetherFreeDeferredArity();
    aetherReplayDeferredCaseChecks();
}

/* NARROW-001 (warning): a Real-valued expression stored into an Int target.
 *
 * Every implicit Real -> Int narrowing used to be completely silent, in every
 * position -- `let n: Int = 3.7;` quietly became 3 even though the literal and
 * the declared type sit on the same line. The worst instance is `random()`,
 * whose no-argument form returns a Real in [0, 1): assigned to an Int it
 * truncates to a constant 0, so every "random" choice in the program becomes
 * the same choice and nothing ever says so.
 *
 * This is a warning, not an error: truncation is sometimes exactly what the
 * author meant. `int(expr)` is the explicit spelling and is never flagged --
 * `int` returns Int, so it simply fails the Real test below.
 *
 * The node's own resolved `var_type` is NOT trustworthy for this decision, and
 * that is the whole reason for the curated table. Sampling the annotations:
 * `min(3, 5)` is annotated REAL though it returns Int (min/max/clamp/abs
 * preserve their operand type), `7 / 2` is annotated REAL though Int / Int
 * evaluates to Int, `sqr(3)` comes through as VOID, and zero-argument
 * `random()` is annotated INTEGER even though that arity is the Real one.
 * Trusting the annotation would fire on `min` and on every integer division.
 *
 * So a value counts as Real only when it is one of:
 *   - a literal carrying a decimal point,
 *   - a call to a builtin verified to always return Real (table below),
 *   - `random` at arity 0 specifically,
 *   - a call to a user function whose *declared* return type is Real (the
 *     annotation is reliable here -- it comes from the signature),
 *   - a variable declared Real,
 *   - an arithmetic expression with a Real operand by these same rules.
 * Anything else is left alone here, which is why Int / Int and min/max/clamp/abs
 * stay quiet; types.c (typedRealReason) adds the values only the typed pass knows.
 */
static const char *const kAetherAlwaysRealBuiltins[] = {
    "sqrt", "pow", "power", "exp", "ln", "log10",
    "sin", "cos", "tan", "arcsin", "arccos", "arctan", "atan2", "cotan",
    "sinh", "cosh", "tanh",
    "parse_float", "toon_get_real", "toon_get_real_or", "toon_real_value",
};

int aetherIsAlwaysRealBuiltin(const char *name) {
    size_t i;
    if (!name) {
        return 0;
    }
    for (i = 0; i < sizeof(kAetherAlwaysRealBuiltins) / sizeof(kAetherAlwaysRealBuiltins[0]); ++i) {
        if (strcmp(name, kAetherAlwaysRealBuiltins[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

static int aetherTypeIsIntegral(VarType t) {
    return t == TYPE_INTEGER || t == TYPE_INT64 || t == TYPE_INT32 ||
           t == TYPE_INT16 || t == TYPE_INT8 || t == TYPE_BYTE || t == TYPE_WORD;
}

static int aetherTypeIsReal(VarType t) {
    return t == TYPE_REAL || t == TYPE_DOUBLE || t == TYPE_FLOAT ||
           t == TYPE_LONG_DOUBLE;
}

/* Returns a short description of why the value is Real (for the message), or
 * NULL when it is not provably Real. */
static const char *aetherRealValuedReason(const AST *node, int depth) {
    if (!node || astNoRoomFor(node) || depth > 6) {
        return NULL;
    }
    switch (node->type) {
        case AST_NUMBER:
            if (aetherTypeIsReal(node->var_type)) {
                return "a Real literal";
            }
            return NULL;
        case AST_VARIABLE:
            if (aetherTypeIsReal(node->var_type)) {
                return "a Real value";
            }
            return NULL;
        case AST_PROCEDURE_CALL: {
            const char *name = (node->token && node->token->value) ? node->token->value : NULL;
            if (!name) {
                return NULL;
            }
            /* random() is Real; random(n) is Int. The annotation does not
             * distinguish them, so key off the argument count directly. */
            if (strcmp(name, "random") == 0) {
                return node->child_count == 0 ? "random() -- the no-argument form returns a Real in [0, 1)" : NULL;
            }
            {
                /* The call node's own var_type is still 0 here, so consult the
                 * declared return type recorded when the function was parsed.
                 * A user function wins over a builtin of the same name: `fn
                 * pow(b: Int, e: Int) -> Int` is Int, not "a Real-returning
                 * builtin". */
                int returnsReal = 0;
                if (aetherAstLookupFunctionReturnsReal(name, &returnsReal)) {
                    return returnsReal ? "a function declared to return Real" : NULL;
                }
            }
            if (aetherIsAlwaysRealBuiltin(name)) {
                return "a Real-returning builtin";
            }
            return NULL;
        }
        case AST_BINARY_OP: {
            const char *op = (node->token && node->token->value) ? node->token->value : NULL;
            const char *reason;
            if (!op || !(strcmp(op, "+") == 0 || strcmp(op, "-") == 0 ||
                         strcmp(op, "*") == 0 || strcmp(op, "/") == 0)) {
                return NULL;
            }
            reason = aetherRealValuedReason(node->left, depth + 1);
            if (reason) {
                return reason;
            }
            return aetherRealValuedReason(node->right, depth + 1);
        }
        case AST_UNARY_OP:
            return aetherRealValuedReason(node->left, depth + 1);
        case AST_TERNARY:
            /* `takeInt(if c { 1 } else { 2.5 })`: the if-expression is a Real when
             * either branch is, and an Int parameter, return, field or variable
             * truncated it to 2 with no warning (a mixed-type battery,
             * 2026-12-01). */
            if (aetherRealValuedReason(node->right, depth + 1) ||
                aetherRealValuedReason(node->extra, depth + 1))
                return "an if-expression with a Real branch";
            return NULL;
        default:
            return NULL;
    }
}

/* The same test for types.c's sinks (arguments, returns, fields, elements, map
 * values), so they warn exactly when a `let` would: Int / Int stays quiet. */
const char *aetherNarrowingRealReason(const AST *node) {
    return aetherRealValuedReason(node, 0);
}

/* The target as the program wrote it. A `ret` in a function with a @post is
 * staged into `__aether_post_N`, and `xs = xs + [v]` into `__aether_app_N`, and
 * the warning named those temps (a mixed-type battery, 2026-12-02). */
void aetherNarrowingTargetName(const char *name, char *buf, size_t n) {
    if (!name) {
        snprintf(buf, n, "the assignment target");
    } else if (strncmp(name, "__aether_post", 13) == 0 || strncmp(name, "__aether_ret", 12) == 0) {
        snprintf(buf, n, "the function's result");
    } else if (strncmp(name, "__aether_app", 12) == 0) {
        snprintf(buf, n, "the array's new element");
    } else if (strncmp(name, "__aether", 8) == 0) {
        snprintf(buf, n, "the target");
    } else {
        snprintf(buf, n, "'%s'", name);
    }
}

/* JavaScript's `let bestAvg = 0;` and then `bestAvg = avg;` with a Real `avg`:
 * told only "Write int(...)", and the program printed `chess 13.00` for 13.75
 * (a model tester's JavaScript series, walked ahead of round 1189). The line
 * that made it Int, `let NAME = 0;` (or `: Int`) before `line`, and its Real
 * form. */
static bool aetherNarrowDeclNote(const char *name, int line, char *out, size_t n) {
    const char *src = aetherGetLastSource();
    if (!src || !name || line < 2 || strlen(name) > 40) return false;
    size_t nl = strlen(name);
    const char *s = src;
    int found = 0;
    char lit[32] = "";
    for (int l = 1; l < line && s && *s; l++) {
        const char *le = strchr(s, '\n');
        if (!le) le = s + strlen(s);
        const char *c = s;
        while (c < le && (*c == ' ' || *c == '\t')) c++;
        if (le - c > 4 && strncmp(c, "let ", 4) == 0 && (size_t)(le - c) > 4 + nl &&
            strncmp(c + 4, name, nl) == 0) {
            const char *d = c + 4 + nl;
            if (strncmp(d, ": Int", 5) == 0) d += 5;
            while (d < le && *d == ' ') d++;
            if (d < le && *d == '=' && d[1] != '=') {
                d++;
                while (d < le && *d == ' ') d++;
                const char *v = d;
                if (v < le && *v == '-') v++;
                const char *ve = v;
                while (ve < le && isdigit((unsigned char)*ve)) ve++;
                const char *z = ve;
                while (z < le && *z == ' ') z++;
                if (ve > v && ve - d < 20 && z < le && *z == ';') {
                    found = l;
                    snprintf(lit, sizeof(lit), "%.*s", (int)(ve - d), d);
                }
            }
        }
        s = *le ? le + 1 : NULL;
    }
    if (!found) return false;
    snprintf(out, n, " To keep the fraction, declare it Real where it is made: line %d is `let %s: Real = %s.0;`.",
             found, name, lit);
    return true;
}

static void aetherReportNarrowing(const AST *site, const char *target, const char *reason) {
    char detail[480], note[200] = "";
    if (site && site->type == AST_ASSIGN && site->left && site->left->type == AST_VARIABLE && site->left->token &&
        site->left->token->value)
        aetherNarrowDeclNote(site->left->token->value, aetherAstNodeLine(site), note, sizeof(note));
    snprintf(detail, sizeof(detail),
             "%s is Int, but the value assigned is %s; the fractional part is "
             "discarded silently.%s Write int(...) if the truncation is intended.",
             target, reason, note);
    reportAetherWarningCoded("NARROW-001", "narrowing", aetherAstNodeLine(site), detail);
}

static void aetherWalkNarrowing(const AST *node) {
    int i;
    if (!node || astNoRoomFor(node)) {
        return;
    }
    /* Only an explicitly written `: Int` can contradict its initializer. An
     * inferred `let x = a * realVal;` still reads as integral here (its type
     * resolves after this pass), and warning on it would be plain wrong -- the
     * binding becomes Real. tests/numeric_expr_inference_pass.aether is exactly
     * that shape and caught this during the corpus sweep. */
    if (node->type == AST_VAR_DECL && aetherAstDeclHasExplicitType(node) &&
        aetherTypeIsIntegral(node->var_type) && node->left) {
        const char *reason = aetherRealValuedReason(node->left, 0);
        if (reason) {
            const char *name = NULL;
            for (i = 0; i < node->child_count; i++) {
                const AST *c = node->children[i];
                if (c && c->type == AST_VARIABLE && c->token && c->token->value) {
                    name = c->token->value;
                    break;
                }
            }
            if (name) {
                char target[96];
                aetherNarrowingTargetName(name, target, sizeof(target));
                aetherReportNarrowing(node, target, reason);
            } else {
                aetherReportNarrowing(node, "this binding", reason);
            }
        }
    }
    if (node->type == AST_ASSIGN && node->left && node->right &&
        node->left->type == AST_VARIABLE &&
        aetherTypeIsIntegral(node->left->var_type)) {
        const char *reason = aetherRealValuedReason(node->right, 0);
        if (reason) {
            char target[96];
            const char *name = (node->left->token && node->left->token->value)
                                   ? node->left->token->value : NULL;
            aetherNarrowingTargetName(name, target, sizeof(target));
            aetherReportNarrowing(node, target, reason);
        }
    }
    aetherWalkNarrowing(astOwnLeft(node));
    aetherWalkNarrowing(node->right);
    aetherWalkNarrowing(node->extra);
    for (i = 0; i < node->child_count; i++) {
        aetherWalkNarrowing(node->children[i]);
    }
}


/* --------------------------------------------------------------------------
 * PAR-001, whole program: races the parse-time check cannot see.
 *
 * parseParBlock rejects the same record *name* handed to two branches, but it
 * runs before the callees are parsed and compares names only. Three shapes got
 * through, and each raced: lost updates on an Int global (332962 of 400000),
 * and on a shared Text or record, a refcount double-release that killed the VM
 * (exit 133/134/138):
 *   - a global one branch's call graph writes and another branch's uses;
 *   - one record under two names (`let b: S = a; par { f(a); f(b); }`);
 *   - the same field or element expression in two branches (`f(h.c)` twice),
 *     or a record in one branch and a part of it in another (`f(h); g(h.c)`).
 * Distinct elements (`f(ts[0]); f(ts[1])`) stay legal: they are the taught
 * "each branch its own record" shape.
 * -------------------------------------------------------------------------- */

typedef struct {
    const char **items;
    int count, cap;
} ParNameSet;

static bool parSetHas(const ParNameSet *s, const char *name) {
    for (int i = 0; i < s->count; i++)
        if (strcasecmp(s->items[i], name) == 0) return true;
    return false;
}

static void parSetAdd(ParNameSet *s, const char *name) {
    if (!name || parSetHas(s, name)) return;
    if (s->count == s->cap) {
        int ncap = s->cap ? s->cap * 2 : 16;
        const char **n = (const char **)realloc(s->items, (size_t)ncap * sizeof(*n));
        if (!n) return;
        s->items = n;
        s->cap = ncap;
    }
    s->items[s->count++] = name;
}

static void parSetFree(ParNameSet *s) {
    free(s->items);
    memset(s, 0, sizeof(*s));
}

typedef struct {
    ParNameSet globals;       /* top-level `let` names */
    const AST **fns;          /* every function / procedure declaration */
    int fnCount, fnCap;
} ParIndex;

static void parIndexProgram(ParIndex *ix, const AST *n, bool topLevel) {
    if (!n || astNoRoomFor(n)) return;
    if (n->type == AST_FUNCTION_DECL || n->type == AST_PROCEDURE_DECL) {
        if (ix->fnCount == ix->fnCap) {
            int ncap = ix->fnCap ? ix->fnCap * 2 : 32;
            const AST **f = (const AST **)realloc(ix->fns, (size_t)ncap * sizeof(*f));
            if (!f) return;
            ix->fns = f;
            ix->fnCap = ncap;
        }
        ix->fns[ix->fnCount++] = n;
        topLevel = false;
    } else if (n->type == AST_VAR_DECL) {
        if (topLevel) {
            for (int i = 0; i < n->child_count; i++) {
                const AST *v = n->children[i];
                if (v && v->type == AST_VARIABLE && v->token && v->token->value)
                    parSetAdd(&ix->globals, v->token->value);
            }
        }
        return;
    } else if (n->type == AST_TYPE_DECL) {
        topLevel = false; /* a record's field is not a global */
    }
    parIndexProgram(ix, astOwnLeft(n), topLevel);
    parIndexProgram(ix, n->right, topLevel);
    parIndexProgram(ix, n->extra, topLevel);
    for (int i = 0; i < n->child_count; i++) parIndexProgram(ix, n->children[i], topLevel);
}

/* The declarations a call can reach: an exact (case-insensitive) name, or for
 * `recv.method` / `Type.method`, every method of that name. */
static bool parCallMatches(const char *callName, const AST *fn) {
    const char *fname = fn->token ? fn->token->value : NULL;
    if (!fname || !callName) return false;
    if (strcasecmp(callName, fname) == 0) return true;
    const char *cdot = strrchr(callName, '.');
    const char *fdot = strrchr(fname, '.');
    return cdot && fdot && strcasecmp(cdot + 1, fdot + 1) == 0;
}

/* The variable an lvalue chain is rooted at (`g`, `g.f`, `g[i].f`), or NULL. */
static const AST *parLValueRoot(const AST *n) {
    while (n && (n->type == AST_FIELD_ACCESS || n->type == AST_ARRAY_ACCESS)) n = n->left;
    return (n && n->type == AST_VARIABLE && n->token && n->token->value) ? n : NULL;
}

typedef struct {
    const ParIndex *ix;
    ParNameSet locals;   /* params and lets of the function being scanned */
    ParNameSet written;  /* globals written */
    ParNameSet used;     /* globals read or written */
    const AST **seen;    /* functions already scanned (recursion guard) */
    int seenCount, seenCap;
} ParAccess;

static void parScanFunction(ParAccess *a, const AST *fn);

static bool parIsGlobal(const ParAccess *a, const char *name) {
    return name && parSetHas(&a->ix->globals, name) && !parSetHas(&a->locals, name);
}

static void parScan(ParAccess *a, const AST *n) {
    if (!n || astNoRoomFor(n)) return;
    switch (n->type) {
        case AST_FUNCTION_DECL:
        case AST_PROCEDURE_DECL:
            return; /* a nested declaration is scanned when it is called */
        case AST_VAR_DECL:
            for (int i = 0; i < n->child_count; i++) {
                const AST *v = n->children[i];
                if (v && v->type == AST_VARIABLE && v->token && v->token->value)
                    parSetAdd(&a->locals, v->token->value);
            }
            parScan(a, astOwnLeft(n));
            return;
        case AST_ASSIGN: {
            const AST *root = parLValueRoot(n->left);
            if (root && parIsGlobal(a, root->token->value)) {
                parSetAdd(&a->written, root->token->value);
                parSetAdd(&a->used, root->token->value);
            }
            break;
        }
        case AST_VARIABLE:
            if (n->token && parIsGlobal(a, n->token->value)) parSetAdd(&a->used, n->token->value);
            return;
        case AST_FIELD_ACCESS:
            /* `x.n` uses `x`: `n` is a field, whatever a global is called. */
            parScan(a, astOwnLeft(n));
            if (n->right && n->right->type != AST_VARIABLE) parScan(a, n->right);
            return;
        case AST_NEW:
            /* `new Net { n: count }` sets a field of the new record; it was taken
             * for a write of a global `n` (Carbon's max-flow program, 2026-12-03). */
            if (n->extra && n->extra->type == AST_COMPOUND) {
                for (int i = 0; i < n->extra->child_count; i++) {
                    const AST *set = n->extra->children[i];
                    if (set && set->type == AST_ASSIGN && set->left && set->left->type == AST_VARIABLE)
                        parScan(a, set->right);
                    else
                        parScan(a, set);
                }
                parScan(a, astOwnLeft(n));
                parScan(a, n->right);
                for (int i = 0; i < n->child_count; i++) parScan(a, n->children[i]);
                return;
            }
            break;
        case AST_PROCEDURE_CALL:
            if (n->token && n->token->value) {
                for (int i = 0; i < a->ix->fnCount; i++) {
                    const AST *fn = a->ix->fns[i];
                    if (!parCallMatches(n->token->value, fn)) continue;
                    /* D122: a global passed to an array parameter the callee
                     * writes is written by this branch. */
                    int arg = 0;
                    for (int k = 0; k < fn->child_count; k++) {
                        const AST *pd = fn->children[k];
                        if (!pd || pd->type != AST_VAR_DECL) continue;
                        for (int v = 0; v < pd->child_count; v++, arg++) {
                            if (!pd->by_ref || arg >= n->child_count) continue;
                            const AST *root = parLValueRoot(n->children[arg]);
                            if (root && parIsGlobal(a, root->token->value)) {
                                parSetAdd(&a->written, root->token->value);
                                parSetAdd(&a->used, root->token->value);
                            }
                        }
                    }
                    parScanFunction(a, fn);
                }
            }
            break;
        default:
            break;
    }
    parScan(a, astOwnLeft(n));
    parScan(a, n->right);
    parScan(a, n->extra);
    for (int i = 0; i < n->child_count; i++) parScan(a, n->children[i]);
}

static void parScanFunction(ParAccess *a, const AST *fn) {
    for (int i = 0; i < a->seenCount; i++)
        if (a->seen[i] == fn) return;
    if (a->seenCount == a->seenCap) {
        int ncap = a->seenCap ? a->seenCap * 2 : 16;
        const AST **s = (const AST **)realloc(a->seen, (size_t)ncap * sizeof(*s));
        if (!s) return;
        a->seen = s;
        a->seenCap = ncap;
    }
    a->seen[a->seenCount++] = fn;
    /* Locals are per function: a callee's `let x` must not hide the caller's
     * view of a global `x`, nor the other way round. */
    ParNameSet saved = a->locals;
    memset(&a->locals, 0, sizeof(a->locals));
    for (int i = 0; i < fn->child_count; i++) {
        const AST *prm = fn->children[i];
        if (!prm || prm->type != AST_VAR_DECL) continue;
        for (int j = 0; j < prm->child_count; j++) {
            const AST *v = prm->children[j];
            if (v && v->type == AST_VARIABLE && v->token && v->token->value)
                parSetAdd(&a->locals, v->token->value);
        }
    }
    parScan(a, fn->type == AST_FUNCTION_DECL ? fn->extra : fn->right);
    parScan(a, fn->type == AST_FUNCTION_DECL ? fn->right : fn->extra);
    parSetFree(&a->locals);
    a->locals = saved;
}

/* A record-ish argument expression, printed for comparison (`h.c`, `ts[1]`). */
static bool parExprText(const AST *n, char *buf, size_t cap, size_t *len) {
    if (!n || astNoRoomFor(n)) return false;
    if (n->type == AST_VARIABLE && n->token && n->token->value) {
        int w = snprintf(buf + *len, cap - *len, "%s", n->token->value);
        if (w < 0 || (size_t)w >= cap - *len) return false;
        *len += (size_t)w;
        return true;
    }
    if (n->type == AST_NUMBER && n->token && n->token->value) {
        int w = snprintf(buf + *len, cap - *len, "%s", n->token->value);
        if (w < 0 || (size_t)w >= cap - *len) return false;
        *len += (size_t)w;
        return true;
    }
    if (n->type == AST_FIELD_ACCESS && n->right && n->right->token && n->right->token->value) {
        if (!parExprText(n->left, buf, cap, len)) return false;
        int w = snprintf(buf + *len, cap - *len, ".%s", n->right->token->value);
        if (w < 0 || (size_t)w >= cap - *len) return false;
        *len += (size_t)w;
        return true;
    }
    if (n->type == AST_ARRAY_ACCESS && n->child_count == 1) {
        if (!parExprText(n->left, buf, cap, len)) return false;
        if (*len + 1 >= cap) return false;
        buf[(*len)++] = '[';
        if (!parExprText(n->children[0], buf, cap, len)) return false;
        if (*len + 1 >= cap) return false;
        buf[(*len)++] = ']';
        buf[*len] = '\0';
        return true;
    }
    return false;
}

static bool parIsAggregate(const AST *n) {
    return n && (n->var_type == TYPE_POINTER || n->var_type == TYPE_RECORD ||
                 n->var_type == TYPE_ARRAY);
}

/* Record aliases in the function around a par block: `let b: S = a;` and
 * `b = a;` put a and b in one class. A tiny union-find over names. */
typedef struct {
    const char *name[128];
    int parent[128];
    int count;
} ParAliases;

static int parAliasFind(ParAliases *al, const char *name) {
    int idx = -1;
    for (int i = 0; i < al->count; i++)
        if (strcasecmp(al->name[i], name) == 0) { idx = i; break; }
    if (idx < 0) {
        if (al->count >= 128) return -1;
        idx = al->count++;
        al->name[idx] = name;
        al->parent[idx] = idx;
    }
    while (al->parent[idx] != idx) idx = al->parent[idx];
    return idx;
}

static void parAliasUnion(ParAliases *al, const char *a, const char *b) {
    int ra = parAliasFind(al, a), rb = parAliasFind(al, b);
    if (ra >= 0 && rb >= 0 && ra != rb) al->parent[ra] = rb;
}

static void parReport(int line, const char *detail) {
    char msg[512];
    snprintf(msg, sizeof(msg),
             "%s The par branches run at the same time, so they race on it (lost updates, "
             "or a crash on a Text or record). Give each branch its own record and combine "
             "the results after the `par { ... }` block.",
             detail);
    aetherSemanticReportCoded("PAR-001", "par", line > 0 ? line : 1, msg, 1);
}

static const AST *parSpawnCall(const AST *stmt) {
    if (stmt && stmt->type == AST_VAR_DECL && stmt->left &&
        stmt->left->type == AST_THREAD_SPAWN && stmt->left->left &&
        stmt->left->left->type == AST_PROCEDURE_CALL)
        return stmt->left->left;
    return NULL;
}

static void parCheckBlock(const ParIndex *ix, ParAliases *al, const AST *block) {
    const AST *calls[64];
    int n = 0;
    for (int i = 0; i < block->child_count && n < 64; i++) {
        const AST *c = parSpawnCall(block->children[i]);
        if (c) calls[n++] = c;
    }
    if (n < 2) return;
    int line = calls[0]->token ? calls[0]->token->line : 0;

    /* Globals. */
    ParAccess acc[64];
    memset(acc, 0, sizeof(acc));
    for (int b = 0; b < n; b++) {
        acc[b].ix = ix;
        for (int i = 0; i < calls[b]->child_count; i++) parScan(&acc[b], calls[b]->children[i]);
        parScan(&acc[b], calls[b]);
    }
    bool reported = false;
    for (int b = 0; b < n && !reported; b++) {
        for (int w = 0; w < acc[b].written.count && !reported; w++) {
            const char *g = acc[b].written.items[w];
            for (int o = 0; o < n && !reported; o++) {
                if (o == b || !parSetHas(&acc[o].used, g)) continue;
                char detail[256];
                snprintf(detail, sizeof(detail),
                         "the global '%s' is written by par branch %d (%s) and used by "
                         "branch %d (%s).",
                         g, b + 1, calls[b]->token ? calls[b]->token->value : "?", o + 1,
                         calls[o]->token ? calls[o]->token->value : "?");
                parReport(line, detail);
                reported = true;
            }
        }
    }
    for (int b = 0; b < n; b++) {
        parSetFree(&acc[b].written);
        parSetFree(&acc[b].used);
        parSetFree(&acc[b].locals);
        free(acc[b].seen);
    }
    if (reported) return;

    /* Aliased or overlapping aggregate arguments. */
    for (int b = 0; b < n; b++) {
        for (int i = 0; i < calls[b]->child_count; i++) {
            const AST *x = calls[b]->children[i];
            if (!parIsAggregate(x)) continue;
            for (int o = b + 1; o < n; o++) {
                for (int j = 0; j < calls[o]->child_count; j++) {
                    const AST *y = calls[o]->children[j];
                    if (!parIsAggregate(y)) continue;
                    char tx[160], ty[160];
                    size_t lx = 0, ly = 0;
                    tx[0] = ty[0] = '\0';
                    if (!parExprText(x, tx, sizeof(tx), &lx) ||
                        !parExprText(y, ty, sizeof(ty), &ly))
                        continue;
                    const AST *rx = parLValueRoot(x), *ry = parLValueRoot(y);
                    bool same = strcasecmp(tx, ty) == 0;
                    bool whole = rx && ry && strcasecmp(rx->token->value, ry->token->value) == 0 &&
                                 (x->type == AST_VARIABLE || y->type == AST_VARIABLE);
                    bool alias = x->type == AST_VARIABLE && y->type == AST_VARIABLE && !same &&
                                 parAliasFind(al, x->token->value) >= 0 && /* it keeps the name */
                                 parAliasFind(al, x->token->value) == parAliasFind(al, y->token->value);
                    if (!same && !whole && !alias) continue;
                    char detail[320];
                    if (alias && x->var_type == TYPE_ARRAY && y->var_type == TYPE_ARRAY) {
                        /* Called a record, with no way out, for an array
                         * (2026-12-02). A slice is the accepted copy. */
                        char msg[640];
                        snprintf(msg, sizeof(msg),
                                 "'%s' (branch %d) and '%s' (branch %d) are the same array: one was "
                                 "assigned from the other, and par branches may not share an array. "
                                 "Copy it with a slice, `%s = %s[0..];`, before the `par { ... }` block.",
                                 tx, b + 1, ty, o + 1, ty, tx);
                        aetherSemanticReportCoded("PAR-001", "par", line > 0 ? line : 1, msg, 1);
                        return;
                    }
                    if (alias)
                        snprintf(detail, sizeof(detail),
                                 "'%s' (branch %d) and '%s' (branch %d) are the same record: "
                                 "one was assigned from the other.",
                                 tx, b + 1, ty, o + 1);
                    else if (same)
                        snprintf(detail, sizeof(detail),
                                 "'%s' is passed to par branches %d and %d.", tx, b + 1, o + 1);
                    else
                        snprintf(detail, sizeof(detail),
                                 "'%s' (branch %d) and '%s' (branch %d) overlap: one is "
                                 "part of the other.",
                                 tx, b + 1, ty, o + 1);
                    parReport(line, detail);
                    return;
                }
            }
        }
    }
}

/* Walk statements in source order, collecting record aliases as they are made,
 * and check each par block with the aliases made before it. */
static void parWalk(const ParIndex *ix, ParAliases *al, const AST *n);

static void parWalkParts(const ParIndex *ix, ParAliases *al, const AST *n) {
    parWalk(ix, al, astOwnLeft(n));
    parWalk(ix, al, n->right);
    parWalk(ix, al, n->extra);
    for (int i = 0; i < n->child_count; i++) parWalk(ix, al, n->children[i]);
}

/* Its own function, like the next one, to keep the names' 6 KB out of parWalk's frame, of which
 * there is one for every level of the program. */
__attribute__((noinline)) static void parWalkRoutine(const ParIndex *ix, const AST *n) {
    ParAliases fresh;
    memset(&fresh, 0, sizeof(fresh));
    parWalkParts(ix, &fresh, n);
}

/* A par loop's workers, `h[k] = spawn __aether_parloop_N(...)`: a global
 * the body writes was not checked, where a `par { }` block's is PAR-001.
 * 8 workers adding to one Int lost most updates, and appending to a
 * global list stopped with a spurious ARR-003: PAR-001 (D136). */
__attribute__((noinline)) static void parCheckLoopWorkers(const ParIndex *ix, const AST *call) {
    ParAccess acc;
    memset(&acc, 0, sizeof(acc));
    acc.ix = ix;
    for (int i = 0; i < call->child_count; i++) parScan(&acc, call->children[i]);
    parScan(&acc, call);
    if (acc.written.count > 0) {
        char msg[512];
        snprintf(msg, sizeof(msg),
                 "the global '%s' is written by the body of this par loop, and its workers run at the "
                 "same time, so they race on it (lost updates, or a crash on a list). Give each index its "
                 "own slot, `out[i] = ...` of a list the loop passes, and combine after the loop.",
                 acc.written.items[0]);
        int line = call->token->line;
        aetherSemanticReportCoded("PAR-001", "par", line > 0 ? line : 1, msg, 1);
    }
    parSetFree(&acc.written);
    parSetFree(&acc.used);
    parSetFree(&acc.locals);
    free(acc.seen);
}

static void parWalk(const ParIndex *ix, ParAliases *al, const AST *n) {
    if (!n || astNoRoomFor(n)) return;
    if (n->type == AST_FUNCTION_DECL || n->type == AST_PROCEDURE_DECL) {
        parWalkRoutine(ix, n);
        return;
    }
    if (n->type == AST_VAR_DECL && n->left && n->left->type == AST_VARIABLE &&
        n->left->token && n->left->token->value && parIsAggregate(n->left)) {
        for (int i = 0; i < n->child_count; i++) {
            const AST *v = n->children[i];
            if (v && v->type == AST_VARIABLE && v->token && v->token->value)
                parAliasUnion(al, v->token->value, n->left->token->value);
        }
    }
    if (n->type == AST_ASSIGN && n->left && n->right && n->left->type == AST_VARIABLE &&
        n->right->type == AST_VARIABLE && n->left->token && n->right->token &&
        n->left->token->value && n->right->token->value && parIsAggregate(n->right)) {
        parAliasUnion(al, n->left->token->value, n->right->token->value);
    }
    if (n->type == AST_COMPOUND) {
        bool isPar = false;
        for (int i = 0; i < n->child_count && !isPar; i++) isPar = parSpawnCall(n->children[i]) != NULL;
        if (isPar) parCheckBlock(ix, al, n);
    }
    if (n->type == AST_ASSIGN && n->right && n->right->type == AST_THREAD_SPAWN && n->right->left &&
        n->right->left->type == AST_PROCEDURE_CALL && n->right->left->token &&
        n->right->left->token->value &&
        strncmp(n->right->left->token->value, "__aether_parloop_", 17) == 0) {
        parCheckLoopWorkers(ix, n->right->left);
    }
    parWalkParts(ix, al, n);
}

/* `break` / `continue` outside a loop reached the backend, which reported it
 * with no code and line 0: "L0: Compiler error: 'break' statement outside of
 * a loop." */
/* --------------------------------------------------------------------------
 * D70: names are case-sensitive.
 *
 * The shared engine resolves names ignoring case, so `total` reached a `let
 * Total`, `Println(x)` printed and `new point()` built a `Point`. A reference
 * must now be spelled exactly as its declaration: a name that matches a
 * declared one only up to case is SCOPE-001 "did you mean `Total`?". Two
 * declarations that differ only by case stay NAME-001 (the engine cannot keep
 * them apart). The pass runs on the parsed program, before rea folds names;
 * a name declared nowhere in it (an import, a builtin) is left to the passes
 * that know those, and builtin calls are checked where they are parsed.
 * -------------------------------------------------------------------------- */

typedef struct {
    const char **names;
    int count, cap;
    NameIndex index;
} CaseNameSet;

static void caseSetFree(CaseNameSet *s) {
    free(s->names);
    nameIndexFree(&s->index);
    s->names = NULL;
    s->count = s->cap = 0;
}

static void caseSetAdd(CaseNameSet *s, const char *name) {
    if (!name || !*name) return;
    size_t len = strlen(name);
    for (int i = nameIndexNewest(&s->index, name, len); i >= 0; i = nameIndexOlder(&s->index, i))
        if (strcmp(s->names[i], name) == 0) return;
    if (s->count == s->cap) {
        int ncap = s->cap ? s->cap * 2 : 64;
        const char **n = (const char **)realloc(s->names, (size_t)ncap * sizeof(*n));
        if (!n) return;
        s->names = n;
        s->cap = ncap;
    }
    if (nameIndexAdd(&s->index, name, len)) s->names[s->count++] = name;
}

/* 1: declared exactly; 0: declared only in another case (*declared set);
 * -1: not declared here at all. */
static int caseLookup(const CaseNameSet *s, const char *name, size_t len, const char **declared) {
    int found = -1;
    for (int i = nameIndexNewest(&s->index, name, len); i >= 0; i = nameIndexOlder(&s->index, i)) {
        const char *d = s->names[i];
        if (strlen(d) != len || strncasecmp(d, name, len) != 0) continue;
        if (strncmp(d, name, len) == 0) return 1;
        if (found < 0) *declared = d; /* The last one declared */
        found = 0;
    }
    return found;
}

static bool caseNameIsInternal(const char *name) {
    return !name || name[0] == '_' || strcmp(name, "myself") == 0 ||
           strcmp(name, "self") == 0 || strchr(name, '@') != NULL;
}

/* Types and values are separate namespaces (`let board: Board` is legal), so
 * each reference is compared with its own kind of declaration. A record's
 * fields are neither: FIELD-002 checks them. */
typedef struct {
    CaseNameSet values; /* lets, params, consts, functions, methods */
    CaseNameSet funcs;  /* the functions and methods of those */
    CaseNameSet types;
} CaseDecls;

static void caseCollect(CaseDecls *d, const AST *n) {
    if (!n || astNoRoomFor(n)) return;
    switch (n->type) {
        case AST_RECORD_TYPE:
            /* fields: skip the declarations, but methods inside still count */
            for (int i = 0; i < n->child_count; i++)
                if (n->children[i] && n->children[i]->type != AST_VAR_DECL)
                    caseCollect(d, n->children[i]);
            return;
        case AST_VAR_DECL:
            for (int i = 0; i < n->child_count; i++) {
                const AST *v = n->children[i];
                if (v && v->type == AST_VARIABLE && v->token && v->token->value)
                    caseSetAdd(&d->values, v->token->value);
            }
            break;
        case AST_CONST_DECL:
            if (n->token && n->token->value) caseSetAdd(&d->values, n->token->value);
            break;
        case AST_TYPE_DECL:
            if (n->token && n->token->value) caseSetAdd(&d->types, n->token->value);
            break;
        case AST_FUNCTION_DECL:
        case AST_PROCEDURE_DECL:
            if (n->token && n->token->value) {
                const char *dot = strrchr(n->token->value, '.');
                caseSetAdd(&d->values, dot ? dot + 1 : n->token->value);
                caseSetAdd(&d->funcs, dot ? dot + 1 : n->token->value);
            }
            break;
        default:
            break;
    }
    caseCollect(d, astOwnLeft(n));
    caseCollect(d, n->right);
    caseCollect(d, n->extra);
    for (int i = 0; i < n->child_count; i++) caseCollect(d, n->children[i]);
}

static void caseReport(const AST *at, const char *written, size_t len, const char *declared) {
    char detail[256];
    snprintf(detail, sizeof(detail),
             "identifier '%.*s' not in scope: names are case-sensitive, and the one declared "
             "is '%s'. Did you mean `%s`?",
             (int)len, written, declared, declared);
    int line = at && at->token ? at->token->line : 0;
    reportAetherErrorCoded("SCOPE-001", "scope", line > 0 ? line : 1, detail);
}

static void caseCheckName(const CaseNameSet *s, const AST *at, const char *name) {
    if (!name || caseNameIsInternal(name)) return;
    const char *declared = NULL;
    size_t len = strlen(name);
    if (caseLookup(s, name, len, &declared) == 0) caseReport(at, name, len, declared);
}

/* `max(a, b)` beside a `const MAX`: a builtin's call, and a variable is not called. A
 * function that differs by case stays refused, since the engine folds case. */
static bool caseIsBuiltinCall(const CaseDecls *d, const char *name) {
    const char *spelled = NULL;
    for (const char *c = name; *c; c++)
        if (isupper((unsigned char)*c)) return false;
    if (caseLookup(&d->funcs, name, strlen(name), &spelled) >= 0) return false;
    return !aetherBuiltinNameRemoved(name) &&
           (aetherRuntimeBuiltinAlias(name) != NULL || getVmBuiltinID(name) >= 0);
}

static void caseCheckRefs(const CaseDecls *d, const AST *n) {
    if (!n || astNoRoomFor(n)) return;
    switch (n->type) {
        case AST_VAR_DECL:
            /* the declared names are not references; the type node and the
             * initializer are */
            caseCheckRefs(d, astOwnLeft(n));
            caseCheckRefs(d, n->right);
            return;
        case AST_VARIABLE:
            if (n->token) caseCheckName(&d->values, n, n->token->value);
            return;
        case AST_FIELD_ACCESS:
            caseCheckRefs(d, astOwnLeft(n)); /* the field name is FIELD-002's */
            return;
        case AST_PROCEDURE_CALL:
            if (n->token && n->token->value) {
                const char *dot = strrchr(n->token->value, '.');
                const char *name = dot ? dot + 1 : n->token->value;
                const char *spelled = NULL;
                /* `P(3, "x")` with a `p` in the program: not that variable. */
                if (!caseNameIsInternal(name) && caseLookup(&d->types, name, strlen(name), &spelled) == 1 &&
                    caseLookup(&d->values, name, strlen(name), &spelled) == 0) {
                    char detail[256];
                    snprintf(detail, sizeof(detail),
                             "identifier '%.60s' not in scope: `%.60s` is a type, and a type is not "
                             "called. Write `new %.60s { field: value }`.", name, name, name);
                    reportAetherErrorCoded("SCOPE-001", "scope",
                                           n->token->line > 0 ? n->token->line : 1, detail);
                } else if (dot || !caseIsBuiltinCall(d, name)) {
                    caseCheckName(&d->values, n, name);
                }
            }
            break;
        case AST_NEW:
            if (n->token) caseCheckName(&d->types, n, n->token->value);
            /* `new P { n: 7 }` beside a `const N`: `n` is a field, not a name that is
             * spelled wrongly. The values are references. */
            if (n->extra && n->extra->type == AST_COMPOUND) {
                for (int i = 0; i < n->extra->child_count; i++) {
                    const AST *set = n->extra->children[i];
                    if (set && set->type == AST_ASSIGN && set->left && set->left->type == AST_VARIABLE)
                        caseCheckRefs(d, set->right);
                    else
                        caseCheckRefs(d, set);
                }
                caseCheckRefs(d, astOwnLeft(n));
                caseCheckRefs(d, n->right);
                for (int i = 0; i < n->child_count; i++) caseCheckRefs(d, n->children[i]);
                return;
            }
            break;
        case AST_TYPE_IDENTIFIER:
        case AST_TYPE_REFERENCE:
            if (n->token) caseCheckName(&d->types, n, n->token->value);
            break;
        default:
            break;
    }
    caseCheckRefs(d, astOwnLeft(n));
    caseCheckRefs(d, n->right);
    caseCheckRefs(d, n->extra);
    for (int i = 0; i < n->child_count; i++) caseCheckRefs(d, n->children[i]);
}

/* The value names of the program being compiled, kept for aetherUnknownIdentifierHint's
 * close-spelling pass. Copies: a later pass renames the methods in the AST. */
static PSCAL_THREAD_LOCAL CaseNameSet g_declaredValues;

static void aetherForgetDeclaredValues(void) {
    for (int i = 0; i < g_declaredValues.count; i++) free((char *)g_declaredValues.names[i]);
    caseSetFree(&g_declaredValues);
    memset(&g_declaredValues, 0, sizeof(g_declaredValues));
}

size_t aetherSemanticDeclaredValueCount(void) {
    return (size_t)g_declaredValues.count;
}

const char *aetherSemanticDeclaredValueAt(size_t i) {
    return i < (size_t)g_declaredValues.count ? g_declaredValues.names[i] : NULL;
}

static void aetherValidateNameCase(const AST *root) {
    CaseDecls d;
    memset(&d, 0, sizeof(d));
    caseCollect(&d, root);
    caseCheckRefs(&d, root);
    aetherForgetDeclaredValues();
    int copied = 0;
    for (int i = 0; i < d.values.count; i++) {
        char *copy = strdup(d.values.names[i]);
        if (copy) d.values.names[copied++] = copy;
    }
    d.values.count = copied;
    nameIndexFree(&d.values.index); /* Read as a list from here on */
    g_declaredValues = d.values;
    caseSetFree(&d.types);
    caseSetFree(&d.funcs);
}

/* --------------------------------------------------------------------------
 * Members are not implicit: inside a method a field is `self.v`, never `v`.
 *
 * The shared engine gives a bare name in a method Pascal's meaning, a field
 * of the hidden global `myself`, which Aether never sets (its receiver is a
 * parameter). So `ret v + 1;` compiled and stopped at run time with the
 * uncoded "Cannot access field on a non-record/non-pointer type", `v = x;`
 * failed with an uncoded "Undefined variable 'v'", and a top-level let named
 * like a field was shadowed by the same crash. A bare name that is a field of
 * the method's type, and not one of its parameters or locals, is SCOPE-001
 * naming `self.v`. Contract clauses are scoped by the parser (`@pre v > 0`
 * reads `self.v`) and never reach here as a bare name.
 * -------------------------------------------------------------------------- */

typedef struct {
    const char *name;            /* the type's name */
    CaseNameSet fields;
} BareFieldType;

typedef struct {
    BareFieldType *types;
    int count, cap;
    CaseNameSet globals;         /* top-level lets and consts */
    const AST *globalDecls[256]; /* their declarations, for the line */
    int globalCount;
} BareFieldIndex;

static void bareFieldCollect(BareFieldIndex *ix, const AST *n, bool inRoutine) {
    if (!n || astNoRoomFor(n)) return;
    switch (n->type) {
        case AST_TYPE_DECL:
            if (n->token && n->token->value && n->left && n->left->type == AST_RECORD_TYPE) {
                if (ix->count == ix->cap) {
                    int ncap = ix->cap ? ix->cap * 2 : 16;
                    BareFieldType *g = (BareFieldType *)realloc(ix->types, (size_t)ncap * sizeof(*g));
                    if (!g) return;
                    ix->types = g;
                    ix->cap = ncap;
                }
                BareFieldType *t = &ix->types[ix->count++];
                memset(t, 0, sizeof(*t));
                t->name = n->token->value;
                const AST *rec = n->left;
                for (int i = 0; i < rec->child_count; i++) {
                    const AST *f = rec->children[i];
                    if (!f || f->type != AST_VAR_DECL) continue;
                    for (int k = 0; k < f->child_count; k++) {
                        const AST *v = f->children[k];
                        if (v && v->type == AST_VARIABLE && v->token && v->token->value &&
                            !caseNameIsInternal(v->token->value))
                            caseSetAdd(&t->fields, v->token->value);
                    }
                }
            }
            return;
        case AST_FUNCTION_DECL:
        case AST_PROCEDURE_DECL:
            inRoutine = true;
            break;
        case AST_VAR_DECL:
        case AST_CONST_DECL:
            if (!inRoutine) {
                const AST *v = n->type == AST_CONST_DECL ? n : (n->child_count > 0 ? n->children[0] : NULL);
                const char *name = v && v->token ? v->token->value : NULL;
                if (name && !caseNameIsInternal(name)) {
                    caseSetAdd(&ix->globals, name);
                    if (ix->globalCount < (int)(sizeof(ix->globalDecls) / sizeof(ix->globalDecls[0])))
                        ix->globalDecls[ix->globalCount++] = n;
                }
            }
            break;
        default:
            break;
    }
    bareFieldCollect(ix, astOwnLeft(n), inRoutine);
    bareFieldCollect(ix, n->right, inRoutine);
    bareFieldCollect(ix, n->extra, inRoutine);
    for (int i = 0; i < n->child_count; i++) bareFieldCollect(ix, n->children[i], inRoutine);
}

/* Every name a routine declares (parameters, lets, loop and quantifier
 * variables, hidden temps): Aether's function scope is flat. */
static void bareFieldLocals(CaseNameSet *locals, const AST *n) {
    if (!n || astNoRoomFor(n)) return;
    if (n->type == AST_VAR_DECL) {
        for (int i = 0; i < n->child_count; i++) {
            const AST *v = n->children[i];
            if (v && v->type == AST_VARIABLE && v->token && v->token->value)
                caseSetAdd(locals, v->token->value);
        }
    }
    bareFieldLocals(locals, astOwnLeft(n));
    bareFieldLocals(locals, n->right);
    bareFieldLocals(locals, n->extra);
    for (int i = 0; i < n->child_count; i++) bareFieldLocals(locals, n->children[i]);
}

static int bareFieldGlobalLine(const BareFieldIndex *ix, const char *name) {
    for (int i = 0; i < ix->globalCount; i++) {
        const AST *d = ix->globalDecls[i];
        const AST *v = d->type == AST_CONST_DECL ? d : (d->child_count > 0 ? d->children[0] : NULL);
        if (v && v->token && v->token->value && strcmp(v->token->value, name) == 0)
            return v->token->line;
    }
    return 0;
}

/* The line with every bare field of the type written `self.f`: "write
 * `self.qty`" named one of `ret qty * unitPrice;`'s two (the benchmark's own
 * failures, a seventh batch, 2026-12-08). Strings, `x.f`, a literal's
 * `f: value` and the method's own names stay as written. */
static bool bareFieldLineHint(const BareFieldType *t, const CaseNameSet *locals, int line,
                              const char *name, char *out, size_t n) {
    const char *src = aetherGetLastSource();
    if (!src || line <= 0) return false;
    const char *ls = src;
    for (int l = 1; l < line && ls; l++) {
        ls = strchr(ls, '\n');
        if (ls) ls++;
    }
    if (!ls) return false;
    const char *le = strchr(ls, '\n');
    if (!le) le = ls + strlen(ls);
    while (ls < le && (*ls == ' ' || *ls == '\t')) ls++;
    for (const char *c = ls; c + 1 < le; c++) {
        if (*c == '"') {
            for (c++; c < le && *c != '"'; c++)
                if (*c == '\\' && c + 1 < le) c++;
        } else if (c[0] == '/' && c[1] == '/') {
            le = c;
            break;
        }
    }
    while (le > ls && (le[-1] == ' ' || le[-1] == '\t' || le[-1] == '\r')) le--;
    if (le <= ls || le - ls > 220) return false;
    char buf[400];
    size_t k = 0;
    int changed = 0;
    for (const char *c = ls; c < le;) {
        if (*c == '"') {
            const char *e = c + 1;
            while (e < le && *e != '"') {
                if (*e == '\\' && e + 1 < le) e++;
                e++;
            }
            if (e < le) e++;
            if (k + (size_t)(e - c) + 1 >= sizeof(buf)) return false;
            memcpy(buf + k, c, (size_t)(e - c));
            k += (size_t)(e - c);
            c = e;
            continue;
        }
        if (isalpha((unsigned char)*c) || *c == '_') {
            const char *e = c;
            while (e < le && (isalnum((unsigned char)*e) || *e == '_')) e++;
            size_t wl = (size_t)(e - c);
            const char *nx = e;
            while (nx < le && *nx == ' ') nx++;
            bool afterDot = c > ls && c[-1] == '.';
            bool fieldInit = nx < le && *nx == ':' && !(nx + 1 < le && nx[1] == ':');
            const char *unused = NULL;
            bool field = !afterDot && !fieldInit && caseLookup(&t->fields, c, wl, &unused) == 1 &&
                         caseLookup(locals, c, wl, &unused) != 1;
            if (k + wl + 6 >= sizeof(buf)) return false;
            if (field) {
                memcpy(buf + k, "self.", 5);
                k += 5;
                changed++;
            }
            memcpy(buf + k, c, wl);
            k += wl;
            c = e;
            continue;
        }
        if (k + 2 >= sizeof(buf)) return false;
        buf[k++] = *c++;
    }
    buf[k] = '\0';
    if (!changed) return false;
    snprintf(out, n, "write `self.%s`: line %d is `%s`.", name, line, buf);
    return true;
}

static void bareFieldCheckRefs(const BareFieldIndex *ix, const BareFieldType *t,
                               const CaseNameSet *locals, CaseNameSet *reported, const AST *n) {
    if (!n || astNoRoomFor(n)) return;
    switch (n->type) {
        case AST_VAR_DECL:
            /* the declared names are not references; the initializer is */
            bareFieldCheckRefs(ix, t, locals, reported, astOwnLeft(n));
            return;
        case AST_FIELD_ACCESS:
            bareFieldCheckRefs(ix, t, locals, reported, astOwnLeft(n)); /* `x.v`: v is a field name */
            return;
        case AST_ASSIGN:
            /* A record literal's `v: value` (`new T { v: self.v + 1 }`) names
             * the field on its left: only the value is a reference. */
            if (n->token && n->token->value && strcmp(n->token->value, ":") == 0) {
                bareFieldCheckRefs(ix, t, locals, reported, n->right);
                return;
            }
            break;
        case AST_VARIABLE: {
            const char *name = n->token ? n->token->value : NULL;
            const char *unused = NULL;
            if (!name || caseNameIsInternal(name)) return;
            size_t len = strlen(name);
            if (caseLookup(&t->fields, name, len, &unused) != 1 ||
                caseLookup(locals, name, len, &unused) == 1 ||
                caseLookup(reported, name, len, &unused) == 1)
                return;
            caseSetAdd(reported, name);
            int line = n->token->line > 0 ? n->token->line : 1;
            char detail[320], hint[560];
            if (caseLookup(&ix->globals, name, len, &unused) == 1) {
                snprintf(detail, sizeof(detail),
                         "'%s' is both a field of %s and a top-level name (line %d), and "
                         "inside a method a bare '%s' cannot reach the top-level one.",
                         name, t->name, bareFieldGlobalLine(ix, name), name);
                snprintf(hint, sizeof(hint),
                         "write `self.%s` for the field; to use the top-level '%s' in a "
                         "method, rename the field or the top-level name.", name, name);
            } else {
                snprintf(detail, sizeof(detail),
                         "identifier '%s' not in scope: '%s' is a field of %s, and members are "
                         "not implicit inside a method.", name, name, t->name);
                if (!bareFieldLineHint(t, locals, line, name, hint, sizeof(hint)))
                    snprintf(hint, sizeof(hint), "write `self.%s`.", name);
            }
            fprintf(stderr, "%s:%d: [SCOPE-001] Aether scope error: %s\n",
                    g_aether_source_path ? g_aether_source_path : "<aether>", line, detail);
            fprintf(stderr, "hint: %s\n", hint);
            aetherReportGuideHelp("SCOPE-001");
            pascal_semantic_error_count++;
            return;
        }
        default:
            break;
    }
    bareFieldCheckRefs(ix, t, locals, reported, astOwnLeft(n));
    bareFieldCheckRefs(ix, t, locals, reported, n->right);
    bareFieldCheckRefs(ix, t, locals, reported, n->extra);
    for (int i = 0; i < n->child_count; i++)
        bareFieldCheckRefs(ix, t, locals, reported, n->children[i]);
}

static void bareFieldCheckMethods(const BareFieldIndex *ix, const AST *n) {
    if (!n || astNoRoomFor(n)) return;
    if ((n->type == AST_FUNCTION_DECL || n->type == AST_PROCEDURE_DECL) && n->token &&
        n->token->value) {
        const char *dot = strrchr(n->token->value, '.');
        if (dot) {
            size_t tlen = (size_t)(dot - n->token->value);
            for (int i = 0; i < ix->count; i++) {
                const BareFieldType *t = &ix->types[i];
                if (t->fields.count == 0 || strlen(t->name) != tlen ||
                    strncmp(t->name, n->token->value, tlen) != 0)
                    continue;
                CaseNameSet locals = {0}, reported = {0};
                bareFieldLocals(&locals, n);
                bareFieldCheckRefs(ix, t, &locals, &reported,
                                   n->type == AST_FUNCTION_DECL ? n->extra : n->right);
                caseSetFree(&locals);
                caseSetFree(&reported);
                break;
            }
        }
        return; /* methods are top-level; nothing nests inside one */
    }
    bareFieldCheckMethods(ix, astOwnLeft(n));
    bareFieldCheckMethods(ix, n->right);
    bareFieldCheckMethods(ix, n->extra);
    for (int i = 0; i < n->child_count; i++) bareFieldCheckMethods(ix, n->children[i]);
}

/* --------------------------------------------------------------------------
 * D86: a `loop x in xs` body may not change xs (LOOP-001).
 *
 * A variable, field or index path is walked in place: the loop re-reads its
 * length and element on every pass. So an append in the body kept the loop
 * going for ever, a shrink stopped it early, `xs = [7, 8, 9]` switched it to
 * the new array mid-walk, and changing `r` in `loop x in rows[r]` switched
 * rows. Python reads the same text differently by case, Swift and Go never
 * see the change, and no program in the tree relied on any of it. Rejecting
 * the write keeps both meanings open for later. A write is an assignment or
 * an append rooted at the collection (or a path above or below it), an
 * assignment to a variable in its index, or a call to a nested function that
 * writes the collection (D64: its by-reference capture parameter). A method
 * call that changes a field through the record is not seen here.
 * -------------------------------------------------------------------------- */

#define FE_MAX_STEPS 16

typedef struct {
    const char *root;                /* `xs`, `myself`, `rows` */
    const char *steps[FE_MAX_STEPS]; /* a field name, or NULL for an index */
    int stepCount;
} FePath;

static bool fePath(const AST *n, FePath *out) {
    const char *rev[FE_MAX_STEPS];
    int count = 0;
    while (n && (n->type == AST_FIELD_ACCESS || n->type == AST_ARRAY_ACCESS)) {
        if (n->type == AST_FIELD_ACCESS) {
            if (count >= FE_MAX_STEPS || !n->token || !n->token->value) return false;
            rev[count++] = n->token->value;
        } else {
            for (int i = 0; i < n->child_count; i++) {
                if (count >= FE_MAX_STEPS) return false;
                rev[count++] = NULL;
            }
        }
        n = n->left;
    }
    if (!n || n->type != AST_VARIABLE || !n->token || !n->token->value) return false;
    out->root = n->token->value;
    out->stepCount = count;
    for (int i = 0; i < count; i++) out->steps[i] = rev[count - 1 - i];
    return true;
}

/* One path is a prefix of the other, an index matching any index. */
static bool fePathsOverlap(const FePath *a, const FePath *b) {
    if (strcmp(a->root, b->root) != 0) return false;
    int n = a->stepCount < b->stepCount ? a->stepCount : b->stepCount;
    for (int i = 0; i < n; i++) {
        if (!a->steps[i] != !b->steps[i]) return false;
        if (a->steps[i] && strcmp(a->steps[i], b->steps[i]) != 0) return false;
    }
    return true;
}

static void feIndexVars(const AST *n, CaseNameSet *out, bool inIndex) {
    if (!n || astNoRoomFor(n)) return;
    if (n->type == AST_VARIABLE && inIndex && n->token && n->token->value)
        caseSetAdd(out, n->token->value);
    if (n->type == AST_ARRAY_ACCESS) {
        feIndexVars(astOwnLeft(n), out, inIndex);
        for (int i = 0; i < n->child_count; i++) feIndexVars(n->children[i], out, true);
        return;
    }
    feIndexVars(astOwnLeft(n), out, inIndex);
    feIndexVars(n->right, out, inIndex);
    feIndexVars(n->extra, out, inIndex);
    for (int i = 0; i < n->child_count; i++) feIndexVars(n->children[i], out, inIndex);
}

/* The collection as the user wrote it: `self.items`, `rows[r]`. */
static void feRender(const AST *n, char *buf, size_t cap) {
    if (!n || astNoRoomFor(n) || cap == 0) return;
    size_t len = strlen(buf);
    if (n->type == AST_VARIABLE && n->token && n->token->value) {
        const char *name = strcmp(n->token->value, "myself") == 0 ? "self" : n->token->value;
        snprintf(buf + len, cap - len, "%s", name);
    } else if (n->type == AST_FIELD_ACCESS && n->token && n->token->value) {
        feRender(n->left, buf, cap);
        len = strlen(buf);
        snprintf(buf + len, cap - len, ".%s", n->token->value);
    } else if (n->type == AST_ARRAY_ACCESS) {
        feRender(n->left, buf, cap);
        for (int i = 0; i < n->child_count; i++) {
            const AST *ix = n->children[i];
            len = strlen(buf);
            const char *text = (ix && (ix->type == AST_VARIABLE || ix->type == AST_NUMBER) &&
                                ix->token && ix->token->value) ? ix->token->value : "i";
            snprintf(buf + len, cap - len, "[%s]", text);
        }
    }
}

typedef enum { FE_WRITE, FE_INDEX, FE_NESTED } FeWriteKind;

typedef struct {
    const AetherForeachSite *site;
    FePath coll;
    CaseNameSet indexVars;
    const AST **fns;
    int fnCount;
    bool reported;
    bool nestedCallee;
} FeCtx;

static const AST *feFindFn(const FeCtx *c, const char *name) {
    for (int i = 0; i < c->fnCount; i++)
        if (c->fns[i]->token && c->fns[i]->token->value && strcmp(c->fns[i]->token->value, name) == 0)
            return c->fns[i];
    return NULL;
}

static void feReport(FeCtx *c, const AST *at, FeWriteKind kind, const char *what) {
    const AetherForeachSite *s = c->site;
    char coll[160] = "";
    feRender(s->coll, coll, sizeof(coll));
    const char *x = s->loopVar ? s->loopVar : "x";
    char detail[480], hint[640];
    if (kind == FE_INDEX) {
        snprintf(detail, sizeof(detail),
                 "`loop %s in %s` walks `%s`, and its body changes `%s` here, which picks the "
                 "collection: a loop may not change the collection it walks.",
                 x, coll, coll, what);
        snprintf(hint, sizeof(hint),
                 "copy it first, `let snapshot: %s = %s; loop %s in snapshot { ... }`, and the "
                 "body may then change `%s`.",
                 s->collType ? s->collType : "T[]", coll, x, what);
    } else {
        if (kind == FE_NESTED) {
            snprintf(detail, sizeof(detail),
                     "`loop %s in %s` walks `%s`, and its body calls `%s` here, %s "
                     "that changes it: a loop may not change the collection it walks.",
                     x, coll, coll, what, c->nestedCallee ? "a nested function" : "a function");
        } else {
            snprintf(detail, sizeof(detail),
                     "`loop %s in %s` walks `%s`, and its body changes it here: a loop may not "
                     "change the collection it walks.",
                     x, coll, coll);
        }
        bool toon = s->collType && strcmp(s->collType, "ToonNode") == 0;
        char lenExpr[200], elemExpr[200];
        snprintf(lenExpr, sizeof(lenExpr), toon ? "toon_len(%s)" : "len(%s)", coll);
        if (toon) snprintf(elemExpr, sizeof(elemExpr), "toon_at(%s, i)", coll);
        else snprintf(elemExpr, sizeof(elemExpr), "%s[i]", coll);
        snprintf(hint, sizeof(hint),
                 "to walk it as the body changes it (a worklist, or updating elements), index "
                 "it: `let i: Int = 0; "
                 "loop i < %s { let %s: %s = %s; ... i = i + 1; }`; to go over the contents as "
                 "they were, copy them first: `let snapshot: %s = %s; loop %s in snapshot { ... }`.",
                 lenExpr, x, s->elemType ? s->elemType : "T", elemExpr,
                 s->collType ? s->collType : "T[]", coll, x);
    }
    int line = aetherAstNodeLine(at);
    fprintf(stderr, "%s:%d: [LOOP-001] Aether loop error: %s\n",
            g_aether_source_path ? g_aether_source_path : "<aether>", line > 0 ? line : s->line,
            detail);
    fprintf(stderr, "hint: %s\n", hint);
    aetherReportGuideHelp("LOOP-001");
    pascal_semantic_error_count++;
    c->reported = true;
}

static bool feTouches(const FeCtx *c, const AST *target) {
    FePath t;
    return fePath(target, &t) && fePathsOverlap(&t, &c->coll);
}

static const char *feIndexVarWritten(const FeCtx *c, const AST *target) {
    const char *unused = NULL;
    if (!target || target->type != AST_VARIABLE || !target->token || !target->token->value) return NULL;
    const char *name = target->token->value;
    return caseLookup(&c->indexVars, name, strlen(name), &unused) == 1 ? name : NULL;
}

static void feScan(FeCtx *c, const AST *n) {
    if (!n || astNoRoomFor(n) || c->reported) return;
    /* A record literal's `items: value` names a field, not a variable. */
    if (n->type == AST_ASSIGN && n->token && n->token->value && strcmp(n->token->value, ":") == 0) {
        feScan(c, n->right);
        return;
    }
    if (n->type == AST_ASSIGN && n->left) {
        const char *ix = NULL;
        if (feTouches(c, n->left)) { feReport(c, n, FE_WRITE, NULL); return; }
        if ((ix = feIndexVarWritten(c, n->left)) != NULL) { feReport(c, n, FE_INDEX, ix); return; }
    } else if (n->type == AST_PROCEDURE_CALL && n->token && n->token->value) {
        const char *name = n->token->value;
        if (strcasecmp(name, "setlength") == 0 && n->child_count > 0 && feTouches(c, n->children[0])) {
            feReport(c, n, FE_WRITE, NULL);
            return;
        }
        /* a lifted nested fn's by-reference capture (D64), or since D122 an
         * array parameter the function writes and never returns */
        const AST *fn = feFindFn(c, name);
        c->nestedCallee = strncmp(name, "__aether_", 9) == 0;
        int arg = 0;
        for (int i = 0; fn && i < fn->child_count; i++) {
            const AST *pd = fn->children[i];
            if (!pd || pd->type != AST_VAR_DECL) continue;
            for (int k = 0; k < pd->child_count; k++, arg++) {
                if (!pd->by_ref || arg >= n->child_count) continue;
                const AST *a = n->children[arg];
                if (feTouches(c, a) || feIndexVarWritten(c, a)) {
                    feReport(c, n, FE_NESTED, aetherAstFunctionDisplayName(name));
                    return;
                }
            }
        }
    }
    feScan(c, astOwnLeft(n));
    feScan(c, n->right);
    feScan(c, n->extra);
    for (int i = 0; i < n->child_count; i++) feScan(c, n->children[i]);
}

static bool feHasByRefParam(const AST *fn) {
    for (int i = 0; i < fn->child_count; i++)
        if (fn->children[i] && fn->children[i]->type == AST_VAR_DECL && fn->children[i]->by_ref) return true;
    return false;
}

static void feCollectFns(const AST *n, const AST ***fns, int *count, int *cap) {
    if (!n || astNoRoomFor(n)) return;
    if ((n->type == AST_FUNCTION_DECL || n->type == AST_PROCEDURE_DECL) && n->token &&
        n->token->value && (n->right || n->extra) && feHasByRefParam(n)) {
        if (*count == *cap) {
            int ncap = *cap ? *cap * 2 : 16;
            const AST **g = (const AST **)realloc((void *)*fns, (size_t)ncap * sizeof(*g));
            if (!g) return;
            *fns = g;
            *cap = ncap;
        }
        (*fns)[(*count)++] = n;
    }
    feCollectFns(astOwnLeft(n), fns, count, cap);
    feCollectFns(n->right, fns, count, cap);
    feCollectFns(n->extra, fns, count, cap);
    for (int i = 0; i < n->child_count; i++) feCollectFns(n->children[i], fns, count, cap);
}

static void feWalkProgram(const AST *n, const AST **fns, int fnCount) {
    if (!n || astNoRoomFor(n)) return;
    const AetherForeachSite *site = aetherAstForeachSiteFor(n);
    if (site && site->coll) {
        FeCtx c;
        memset(&c, 0, sizeof(c));
        c.site = site;
        c.fns = fns;
        c.fnCount = fnCount;
        if (fePath(site->coll, &c.coll)) {
            feIndexVars(site->coll, &c.indexVars, false);
            feScan(&c, n);
        }
        caseSetFree(&c.indexVars);
        /* LOOP-002: an assignment to the loop variable that is never read
         * again changes nothing in the collection (see experiment.c). */
        int dead = !c.reported && site->loopVar && strncmp(site->loopVar, "__aether", 8) != 0
                       ? aetherForeachDeadStoreLine(n, site->loopVar) : 0;
        if (dead > 0) {
            char coll[160] = "";
            feRender(site->coll, coll, sizeof(coll));
            const char *x = site->loopVar;
            bool text = site->collType && strcmp(site->collType, "Text") == 0;
            char detail[900];
            if (text)
                snprintf(detail, sizeof(detail),
                         "`%s` is a copy of each character of `%s`, made afresh at each pass: this assignment "
                         "is never read again and changes nothing in `%s`. To change the text, build a new "
                         "one and assign it after the loop: `let out: Text = \"\"; loop %s in %s { out = out + "
                         "...; } %s = out;`.", x, coll, coll, x, coll, coll);
            else
                snprintf(detail, sizeof(detail),
                         "`%s` is a copy of each element of `%s`, made afresh at each pass: this assignment "
                         "is never read again and changes nothing in `%s`. To change the elements, walk the "
                         "positions: `loop i in 0..length(%s) { %s[i] = ...; }`.", x, coll, coll, coll, coll);
            aetherSemanticReportCoded("LOOP-002", "loop", dead, detail, 0);
        }
    }
    feWalkProgram(astOwnLeft(n), fns, fnCount);
    feWalkProgram(n->right, fns, fnCount);
    feWalkProgram(n->extra, fns, fnCount);
    for (int i = 0; i < n->child_count; i++) feWalkProgram(n->children[i], fns, fnCount);
}

/* PAR-001 (D122): each worker of `par i in a..b` gets its own slice of every
 * `xs[i]` it passes (ast_lower.c), so a call that writes an array parameter
 * -- since D122 the caller's array -- would write the worker's copy of
 * `grid[i]` and the caller would never see it. A record's field (`rows[i]`
 * passed to a function that writes `r.cells`) is shared and reaches it. */
static bool plPartElement(const AST *a) {
    if (!a || a->type != AST_ARRAY_ACCESS) return false;
    while (a && a->type == AST_ARRAY_ACCESS) a = a->left;
    return a && a->type == AST_VARIABLE && a->token && a->token->value &&
           strncmp(a->token->value, "__aether_pl_part", 16) == 0;
}

static bool plScan(const AST *n, const AST **fns, int fnCount) {
    if (!n || astNoRoomFor(n) || n->type == AST_FUNCTION_DECL || n->type == AST_PROCEDURE_DECL) return false;
    if (n->type == AST_PROCEDURE_CALL && n->token && n->token->value) {
        const char *name = n->token->value;
        for (int f = 0; f < fnCount; f++) {
            const AST *fn = fns[f];
            if (!fn->token || !fn->token->value || strcmp(fn->token->value, name) != 0) continue;
            int arg = 0;
            for (int i = 0; i < fn->child_count; i++) {
                const AST *pd = fn->children[i];
                if (!pd || pd->type != AST_VAR_DECL) continue;
                for (int k = 0; k < pd->child_count; k++, arg++) {
                    if (!pd->by_ref || pd->var_type != TYPE_ARRAY || arg >= n->child_count ||
                        !plPartElement(n->children[arg]))
                        continue;
                    const AST *pv = pd->children[k];
                    const char *pname = pv && pv->token && pv->token->value ? pv->token->value : "?";
                    const char *shown = aetherAstFunctionDisplayName(name);
                    int line = aetherAstNodeLine(n);
                    fprintf(stderr,
                            "%s:%d: [PAR-001] Aether par error: '%s' writes its array parameter '%s', "
                            "which is the caller's array, but each worker of a par loop works on its "
                            "own copy of the `xs[i]` it passes, so the write would never reach the "
                            "caller.\n",
                            g_aether_source_path ? g_aether_source_path : "<aether>", line > 0 ? line : 1,
                            shown, pname);
                    fprintf(stderr,
                            "hint: keep each row in a record (`type Row { cells: Int[]; }`, an array "
                            "`rows: Row[]`) and pass `rows[i]` to a function that writes "
                            "`r.cells[j]`, which the caller sees; or fill them in a plain "
                            "`loop i in ...`.\n");
                    aetherReportGuideHelp("PAR-001");
                    pascal_semantic_error_count++;
                    return true;
                }
            }
        }
    }
    if (plScan(astOwnLeft(n), fns, fnCount) || plScan(n->right, fns, fnCount) || plScan(n->extra, fns, fnCount))
        return true;
    for (int i = 0; i < n->child_count; i++)
        if (plScan(n->children[i], fns, fnCount)) return true;
    return false;
}

static void plWalk(const AST *n, const AST **fns, int fnCount) {
    if (!n || astNoRoomFor(n)) return;
    if ((n->type == AST_FUNCTION_DECL || n->type == AST_PROCEDURE_DECL) && n->token && n->token->value &&
        strncmp(n->token->value, "__aether_parloop_", 17) == 0) {
        plScan(n->type == AST_FUNCTION_DECL ? n->extra : n->right, fns, fnCount);
        return;
    }
    plWalk(astOwnLeft(n), fns, fnCount);
    plWalk(n->right, fns, fnCount);
    plWalk(n->extra, fns, fnCount);
    for (int i = 0; i < n->child_count; i++) plWalk(n->children[i], fns, fnCount);
}

static void aetherValidateForeachWrites(const AST *root) {
    const AST **fns = NULL;
    int fnCount = 0, fnCap = 0;
    feCollectFns(root, &fns, &fnCount, &fnCap);
    feWalkProgram(root, fns, fnCount);
    plWalk(root, fns, fnCount);
    free((void *)fns);
}

/* MAP-001 (warning; the owner, 2026-12-07): `if !has(balances, parts[0]) {
 * balances[parts[1]] = 0; }`, a test of one key guarding a write under
 * another. A model tester's Lua series (round 771) mended every Lua line but
 * the two that still counted `parts` from 1; the program compiled and printed
 * each amount as a name, and this test-and-write was the one place the slip
 * showed. Narrow on purpose: the same list, two different literal indexes,
 * and a written value that does not read the tested key, so that `if
 * has(parent, a) { parent[b] = parent[a]; }` stays the program's business. */
static bool mapKeyLit(const AST *k, const char **base, const char **idx) {
    if (!k || k->type != AST_ARRAY_ACCESS || k->child_count != 1) return false;
    const AST *b = k->left, *i = k->children[0];
    if (!b || b->type != AST_VARIABLE || !b->token || !b->token->value) return false;
    if (!i || i->type != AST_NUMBER || !i->token || !i->token->value) return false;
    *base = b->token->value;
    *idx = i->token->value;
    return true;
}

static bool mapReadsKey(const AST *n, const char *base, const char *idx) {
    if (!n || astNoRoomFor(n)) return false;
    const char *b, *i;
    if (mapKeyLit(n, &b, &i) && strcmp(b, base) == 0 && strcmp(i, idx) == 0) return true;
    if (mapReadsKey(astOwnLeft(n), base, idx) || mapReadsKey(n->right, base, idx) || mapReadsKey(n->extra, base, idx))
        return true;
    for (int c = 0; c < n->child_count; c++)
        if (mapReadsKey(n->children[c], base, idx)) return true;
    return false;
}

/* The first `map[base[j]] = v` under `n` with j != idx whose `v` does not read
 * `base[idx]`; NULL when none. */
static const AST *mapOtherKeyWrite(const AST *n, const char *map, const char *base, const char *idx) {
    if (!n || astNoRoomFor(n) || n->type == AST_FUNCTION_DECL || n->type == AST_PROCEDURE_DECL) return NULL;
    if (n->type == AST_PROCEDURE_CALL && n->token && n->token->value &&
        strcmp(n->token->value, "aether_map_set") == 0 && n->child_count == 3) {
        char m[160] = "";
        const char *b, *i;
        feRender(n->children[0], m, sizeof(m));
        if (m[0] && strcmp(m, map) == 0 && mapKeyLit(n->children[1], &b, &i) && strcmp(b, base) == 0 &&
            strcmp(i, idx) != 0 && !mapReadsKey(n->children[2], base, idx))
            return n;
    }
    const AST *w;
    if ((w = mapOtherKeyWrite(astOwnLeft(n), map, base, idx)) || (w = mapOtherKeyWrite(n->right, map, base, idx)) ||
        (w = mapOtherKeyWrite(n->extra, map, base, idx)))
        return w;
    for (int c = 0; c < n->child_count; c++)
        if ((w = mapOtherKeyWrite(n->children[c], map, base, idx))) return w;
    return NULL;
}

static void aetherValidateMapHasGuards(const AST *n) {
    if (!n || astNoRoomFor(n)) return;
    if (n->type == AST_IF && n->left) {
        const AST *c = n->left;
        if (c->type == AST_UNARY_OP && c->token && c->token->type == TOKEN_NOT && c->left) c = c->left;
        const char *base, *idx;
        if (c->type == AST_PROCEDURE_CALL && c->token && c->token->value &&
            strcmp(c->token->value, "aether_map_has") == 0 && c->child_count == 2 &&
            mapKeyLit(c->children[1], &base, &idx)) {
            char map[160] = "";
            feRender(c->children[0], map, sizeof(map));
            const AST *w = map[0] ? mapOtherKeyWrite(n->right, map, base, idx) : NULL;
            if (!w && map[0]) w = mapOtherKeyWrite(n->extra, map, base, idx);
            if (w) {
                const char *wb, *wi;
                (void)mapKeyLit(w->children[1], &wb, &wi);
                int testLine = aetherAstNodeLine(c), line = aetherAstNodeLine(w);
                char detail[700];
                snprintf(detail, sizeof(detail),
                         "line %d tests `has(%s, %s[%s])`, and this line writes `%s[%s[%s]]`, another key, so the "
                         "test does not guard it. Use one key in both: write `%s[%s[%s]] = ...;`, or test "
                         "`has(%s, %s[%s])`.",
                         testLine > 0 ? testLine : line, map, base, idx, map, base, wi, map, base, idx, map, base, wi);
                aetherSemanticReportCoded("MAP-001", "map", line > 0 ? line : 1, detail, 0);
            }
        }
    }
    aetherValidateMapHasGuards(astOwnLeft(n));
    aetherValidateMapHasGuards(n->right);
    aetherValidateMapHasGuards(n->extra);
    for (int i = 0; i < n->child_count; i++) aetherValidateMapHasGuards(n->children[i]);
}

static void aetherValidateBareFieldNames(const AST *root) {
    BareFieldIndex ix;
    memset(&ix, 0, sizeof(ix));
    bareFieldCollect(&ix, root, false);
    if (ix.count > 0) bareFieldCheckMethods(&ix, root);
    for (int i = 0; i < ix.count; i++) caseSetFree(&ix.types[i].fields);
    free(ix.types);
    caseSetFree(&ix.globals);
}

/* Two functions (or two methods of a type) with one name, or names that
 * differ only by case. The engine keeps one routine per name, ignoring case,
 * so the later body silently replaced the earlier one for every call: with
 * `fn foo` and `fn Foo` both calls ran Foo. A prototype the forward scan
 * emits has no body and is not a declaration here. */
typedef struct {
    const char *name;
    int line;
} FnDeclSeen;

/* The lines of the declaration whose `fn` header is on `line`: its `@`
 * annotations above it, through the line of the `}` that closes its body. */
static bool fnDeclSpan(const char *src, int line, int *from, int *to) {
    const char *ls = src;
    for (int l = 1; ls && l < line; l++) {
        ls = strchr(ls, '\n');
        if (ls) ls++;
    }
    if (!ls) return false;
    *from = line;
    /* annotations: walk back over `@pure` lines */
    for (int l = line - 1; l >= 1; l--) {
        const char *a = src;
        for (int k = 1; a && k < l; k++) {
            a = strchr(a, '\n');
            if (a) a++;
        }
        if (!a) break;
        while (*a == ' ' || *a == '\t') a++;
        if (*a != '@') break;
        *from = l;
    }
    int depth = 0, cur = line;
    bool opened = false;
    for (const char *c = ls; *c; c++) {
        if (*c == '\n') {
            cur++;
            continue;
        }
        if (c[0] == '/' && c[1] == '/') {
            while (c[1] && c[1] != '\n') c++;
            continue;
        }
        if (*c == '"') {
            for (c++; *c && *c != '"' && *c != '\n'; c++)
                if (*c == '\\' && c[1]) c++;
            if (*c != '"') return false;
            continue;
        }
        if (*c == '{') {
            depth++;
            opened = true;
        } else if (*c == '}' && opened && --depth == 0) {
            *to = cur;
            return true;
        }
    }
    return false;
}

/* The header line as written, from `fn` to its `{`. */
static bool fnHeaderText(const char *src, int line, char *out, size_t n) {
    const char *ls = src;
    for (int l = 1; ls && l < line; l++) {
        ls = strchr(ls, '\n');
        if (ls) ls++;
    }
    if (!ls) return false;
    while (*ls == ' ' || *ls == '\t') ls++;
    const char *e = ls;
    while (*e && *e != '\n' && *e != '{') e++;
    while (e > ls && e[-1] == ' ') e--;
    if (e == ls || (size_t)(e - ls) >= n) return false;
    snprintf(out, n, "%.*s", (int)(e - ls), ls);
    return true;
}

static void dupFnCollect(const AST *n, FnDeclSeen **seen, int *count, int *cap, NameIndex *names) {
    if (!n || astNoRoomFor(n)) return;
    if ((n->type == AST_FUNCTION_DECL || n->type == AST_PROCEDURE_DECL) && n->token &&
        n->token->value) {
        const AST *body = n->type == AST_FUNCTION_DECL ? n->extra : n->right;
        if (body) {
            const char *name = n->token->value;
            int line = n->token->line > 0 ? n->token->line : 1;
            int first_seen = -1;
            for (int i = nameIndexNewest(names, name, strlen(name)); i >= 0; i = nameIndexOlder(names, i))
                if (strcasecmp((*seen)[i].name, name) == 0) first_seen = i;
            if (first_seen >= 0) {
                const int i = first_seen;
                const char *dot = strrchr(name, '.');
                const char *kind = dot ? "method" : "function";
                const char *shown = dot ? dot + 1 : name;
                const char *first = strrchr((*seen)[i].name, '.');
                first = first ? first + 1 : (*seen)[i].name;
                char detail[320];
                if (strcmp((*seen)[i].name, name) == 0) {
                    snprintf(detail, sizeof(detail),
                             "%s '%s' is declared twice (first on line %d): every call would "
                             "reach only the last one.",
                             kind, shown, (*seen)[i].line);
                } else {
                    snprintf(detail, sizeof(detail),
                             "%s '%s' and '%s' (line %d) differ only by case: two names may "
                             "not differ only by case, and every call would reach only one.",
                             kind, shown, first, (*seen)[i].line);
                }
                /* A reply that holds the program twice, or a function written
                 * again further down (the benchmark's archived first attempts,
                 * walked on 2026-12-08: twelve walks stopped on "rename one of
                 * them", most of them a second `fn main`). */
                char hint[400];
                snprintf(hint, sizeof(hint), "rename one of them.");
                const char *src = aetherGetLastSource();
                int f0, f1, s0, s1;
                char h0[200], h1[200];
                if (strcmp((*seen)[i].name, name) == 0 && !dot && strncmp(name, "__aether_", 9) != 0 && src && fnDeclSpan(src, (*seen)[i].line, &f0, &f1) &&
                    fnDeclSpan(src, line, &s0, &s1) && f1 < s0 && fnHeaderText(src, (*seen)[i].line, h0, sizeof(h0)) &&
                    fnHeaderText(src, line, h1, sizeof(h1))) {
                    if (strcmp(shown, "main") == 0)
                        snprintf(hint, sizeof(hint),
                                 "the source holds more than one try at the program: keep one. Delete lines %d to %d, "
                                 "the earlier `fn main`, and keep the later one, lines %d to %d.",
                                 f0, f1, s0, s1);
                    else if (strcmp(h0, h1) == 0)
                        snprintf(hint, sizeof(hint),
                                 "it is the same function written again: delete lines %d to %d, the earlier one, and "
                                 "keep the later one, lines %d to %d.",
                                 f0, f1, s0, s1);
                    else
                        snprintf(hint, sizeof(hint),
                                 "rename one of them, or, if the later one (lines %d to %d) replaces the earlier, "
                                 "delete lines %d to %d.",
                                 s0, s1, f0, f1);
                }
                reportNameCollision(line, detail, hint);
            }
            if (*count == *cap) {
                int ncap = *cap ? *cap * 2 : 32;
                FnDeclSeen *grown = (FnDeclSeen *)realloc(*seen, (size_t)ncap * sizeof(**seen));
                if (!grown) return;
                *seen = grown;
                *cap = ncap;
            }
            if (!nameIndexAdd(names, name, strlen(name))) return;
            (*seen)[*count].name = name;
            (*seen)[*count].line = line;
            (*count)++;
        }
    }
    dupFnCollect(astOwnLeft(n), seen, count, cap, names);
    dupFnCollect(n->right, seen, count, cap, names);
    dupFnCollect(n->extra, seen, count, cap, names);
    for (int i = 0; i < n->child_count; i++) dupFnCollect(n->children[i], seen, count, cap, names);
}

static void aetherValidateDuplicateFunctions(const AST *root) {
    FnDeclSeen *seen = NULL;
    int count = 0, cap = 0;
    NameIndex names = {0};
    dupFnCollect(root, &seen, &count, &cap, &names);
    nameIndexFree(&names);
    free(seen);
}

static void aetherWalkLoopExits(const AST *n, int loopDepth) {
    if (!n || astNoRoomFor(n)) return;
    switch (n->type) {
        case AST_FUNCTION_DECL:
        case AST_PROCEDURE_DECL:
            loopDepth = 0;
            break;
        case AST_WHILE:
        case AST_REPEAT:
        case AST_FOR_TO:
        case AST_FOR_DOWNTO:
            aetherWalkLoopExits(astOwnLeft(n), loopDepth);
            aetherWalkLoopExits(n->right, loopDepth + 1);
            aetherWalkLoopExits(n->extra, loopDepth + 1);
            for (int i = 0; i < n->child_count; i++) aetherWalkLoopExits(n->children[i], loopDepth + 1);
            return;
        case AST_BREAK:
        case AST_CONTINUE:
            if (loopDepth == 0) {
                const char *word = n->type == AST_BREAK ? "break" : "continue";
                char detail[256];
                snprintf(detail, sizeof(detail),
                         "`%s` is outside any loop: it only works inside `loop { }` (or "
                         "`while`/`for`). To leave a function early, use `ret`.",
                         word);
                aetherSemanticReportCoded("SYN-001", "parser",
                                          n->token && n->token->line > 0 ? n->token->line : 1,
                                          detail, 1);
            }
            return;
        default:
            break;
    }
    aetherWalkLoopExits(astOwnLeft(n), loopDepth);
    aetherWalkLoopExits(n->right, loopDepth);
    aetherWalkLoopExits(n->extra, loopDepth);
    for (int i = 0; i < n->child_count; i++) aetherWalkLoopExits(n->children[i], loopDepth);
}

static void aetherValidateParRaces(const AST *root) {
    ParIndex ix;
    memset(&ix, 0, sizeof(ix));
    parIndexProgram(&ix, root, true);
    ParAliases al;
    memset(&al, 0, sizeof(al));
    parWalk(&ix, &al, root);
    parSetFree(&ix.globals);
    free(ix.fns);
}

/* --------------------------------------------------------------------------
 * TYPE-002: a type name in a declaration that never resolved.
 *
 * buildTypeNode() emits a bare AST_TYPE_REFERENCE at TYPE_UNKNOWN for any type
 * name that is neither a builtin nor an already-registered `type`. That
 * fallback is load bearing: a signature may legitimately name a record
 * declared further down the file, or one exported by a module that has not
 * been loaded yet. What was missing is anything that later went back and asked
 * whether the name ever did resolve.
 *
 * An unresolved annotation is not inert. It lowers to a slot built by
 * makeValueForType(TYPE_UNKNOWN), which accepts whatever value it is handed,
 * so the declared type does no checking at all -- `fn f() -> Strng { ret 1; }`
 * compiles, runs, and returns an Int. A misspelled or foreign type name
 * therefore produced a working program and not one diagnostic, which is the
 * one failure shape the coded-error loop cannot help a reader recover from.
 *
 * Runs after reaPerformSemanticAnalysis so every imported module's types are
 * registered: a name still unresolved at this point is unresolvable, not
 * merely early. It still runs before the bytecode compiler -- main() re-checks
 * the error count in between -- which is also what stops the backend's
 * "makeValueForType called with unhandled type 0" note from reaching the user
 * on this path, since the program no longer gets that far.
 * -------------------------------------------------------------------------- */

/* The Aether spelling to suggest for a type name imported wholesale from
 * another language. NULL when there is no single obvious replacement. */
static const char *aetherSuggestedTypeName(const char *name) {
    static const struct { const char *wrong; const char *right; } table[] = {
        { "Str",       "Text" },
        { "Character", "Text" },
        { "Char",      "Text" },
        { "Double",    "Real" },
        { "Float64",   "Real" },
        { "Number",    "Real" },
        { "Num",       "Real" },
        { "Single",    "Real" },
        { "Integer",   "Int" },
        { "Int32",     "Int" },
        { "Int64",     "Int" },
        { "Long",      "Int" },
        { "Boolean",   "Bool" },
        { "Unit",      "Void" },
        { "None",      "Void" },
        { "Nothing",   "Void" },
        /* Rea/Pascal scalar keywords. rea's own type resolver accepts these
         * case-insensitively, which is exactly why they need naming here:
         * without a TYPE-002 they used to slip through to codegen. */
        { "Word",      "Int" },
        { "Byte",      "Int" },
        { "Short",     "Int" },
        { "Int8",      "Int" },
        { "Int16",     "Int" },
        { "UInt8",     "Int" },
        { "UInt16",    "Int" },
        { "UInt32",    "Int" },
        { "UInt64",    "Int" },
        { "Float32",   "Real" },
        /* Rust's and Go's number types: `let total: i32 = 0;` had no
         * suggestion (a model tester's Rust series, checked ahead of round
         * 488). */
        { "i8",        "Int" },
        { "i16",       "Int" },
        { "i32",       "Int" },
        { "i64",       "Int" },
        { "i128",      "Int" },
        { "isize",     "Int" },
        { "u8",        "Int" },
        { "u16",       "Int" },
        { "u32",       "Int" },
        { "u64",       "Int" },
        { "u128",      "Int" },
        { "usize",     "Int" },
        { "int8",      "Int" },
        { "int16",     "Int" },
        { "int32",     "Int" },
        { "int64",     "Int" },
        { "uint",      "Int" },
        { "uint8",     "Int" },
        { "uint16",    "Int" },
        { "uint32",    "Int" },
        { "uint64",    "Int" },
        { "f32",       "Real" },
        { "f64",       "Real" },
        { "float32",   "Real" },
        { "float64",   "Real" },
        { "double",    "Real" },
        { "long",      "Int" },
        { "boolean",   "Bool" },
        /* Lowercase spellings of Aether's own names (the canonical, capitalized
         * spelling never reaches this table). */
        { "int",       "Int" },
        { "real",      "Real" },
        { "float",     "Real" },
        { "text",      "Text" },
        { "string",    "Text" },
        { "bool",      "Bool" },
        { "void",      "Void" },
        { "mstream",   "MStream" },
        { "toondoc",   "ToonDoc" },
        { "toonnode",  "ToonNode" },
    };
    size_t i;
    for (i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
        if (strcasecmp(name, table[i].wrong) == 0) {
            return table[i].right;
        }
    }
    return NULL;
}

/* Container type names have no one-word replacement: an array is spelled `T[]`
 * and there is no map/dict/set type at all, so the fix is a different shape
 * rather than a different word. NULL when the name is not a container. */
static const char *aetherCollectionTypeAdvice(const char *name) {
    static const char *const arrayNames[] = { "List", "Array", "Vec", "Vector", "Seq", "Slice" };
    static const char *const mapNames[]   = { "Map", "Dict", "Dictionary", "HashMap", "Set" };
    static const char *const fnNames[]    = { "Func", "Function", "Callable", "Lambda", "Closure" };
    size_t i;
    for (i = 0; i < sizeof(arrayNames) / sizeof(arrayNames[0]); i++) {
        if (strcasecmp(name, arrayNames[i]) == 0) {
            return "an array is spelled with the element type, e.g. `Int[]` or `Text[]`.";
        }
    }
    /* D55/D60: the File handle type is gone with assign/reset/readln(f). */
    if (strcasecmp(name, "File") == 0 || strcasecmp(name, "Text_File") == 0 ||
        strcasecmp(name, "TextFile") == 0) {
        return "Aether has no file handles: read a whole file with `read_file(path)` (Text) "
               "or `read_lines(path)` (Text[]); write with `write_file(path, text)` or "
               "`append_file(path, text)`.";
    }
    for (i = 0; i < sizeof(fnNames) / sizeof(fnNames[0]); i++) {
        if (strcasecmp(name, fnNames[i]) == 0) {
            return "a function is not a value (FUNC-001): pass a value that says which one to "
                   "use, such as a `Bool` or a `Text`, and branch with `if` to call each by its "
                   "name.";
        }
    }
    for (i = 0; i < sizeof(mapNames) / sizeof(mapNames[0]); i++) {
        if (strcasecmp(name, mapNames[i]) == 0) {
            return "a map is spelled `Map[Text, T]` (Text keys), e.g. `Map[Text, Int]`; "
                   "for a set of Text, use `Map[Text, Bool]`.";
        }
    }
    /* Go's `(int, error)` and the like (a model tester's Go series). */
    if (strcasecmp(name, "error") == 0 || strcasecmp(name, "Exception") == 0 ||
        strcasecmp(name, "Result") == 0) {
        return "Aether has no error type: return a status with the value, e.g. `-> (Int, Bool)` "
               "and `ret (n, true);`, as `try_parse_int(t)` does.";
    }
    return NULL;
}

/* Every function declaration reaches this pass twice -- the parser emits a
 * bodiless prototype alongside the definition, and both carry the same
 * signature nodes -- so a bad parameter or return type would otherwise be
 * reported twice for one mistake. Keyed on line + name + context rather than
 * on the AST node so the two copies collapse while genuinely distinct sites
 * survive: two parameters of the same bad type differ by context, and a
 * hand-written forward declaration differs by line and is worth flagging
 * separately, since both spellings do need fixing. */
typedef struct AetherReportedTypeTable {
    char **keys;
    size_t count;
    size_t cap;
} AetherReportedTypeTable;

static PSCAL_THREAD_LOCAL AetherReportedTypeTable g_aether_reported_types = {0};

static int aetherMarkTypeReported(const char *key) {
    size_t i;
    char *copy;
    for (i = 0; i < g_aether_reported_types.count; i++) {
        if (strcmp(g_aether_reported_types.keys[i], key) == 0) {
            return 0;
        }
    }
    if (g_aether_reported_types.count == g_aether_reported_types.cap) {
        size_t cap = g_aether_reported_types.cap ? g_aether_reported_types.cap * 2 : 8;
        char **grown = realloc(g_aether_reported_types.keys, cap * sizeof(char *));
        if (!grown) {
            return 1;  /* out of memory: report rather than swallow the error */
        }
        g_aether_reported_types.keys = grown;
        g_aether_reported_types.cap = cap;
    }
    copy = strdup(key);
    if (!copy) {
        return 1;
    }
    g_aether_reported_types.keys[g_aether_reported_types.count++] = copy;
    return 1;
}

static void aetherFreeReportedTypeTable(void) {
    size_t i;
    for (i = 0; i < g_aether_reported_types.count; i++) {
        free(g_aether_reported_types.keys[i]);
    }
    free(g_aether_reported_types.keys);
    g_aether_reported_types.keys = NULL;
    g_aether_reported_types.count = 0;
    g_aether_reported_types.cap = 0;
}

/* The record field whose type slot is being checked, for the swapped-order
 * hint below; NULL outside a record field. */
static PSCAL_THREAD_LOCAL const char *g_aetherCheckedFieldName = NULL;

/* Set while the held-back inferred declarations are checked: a name already
 * reported is left out (see aetherWalkTypesHoldingInferred). */
static PSCAL_THREAD_LOCAL int g_aetherSkipReportedTypeNames = 0;

static void aetherReportUnknownType(const AST *node, const char *ctx) {
    const char *name = (node && node->token) ? node->token->value : NULL;
    const char *suggestion;
    const char *advice;
    char detail[384];
    char key[448];
    if (!name) {
        return;
    }
    snprintf(key, sizeof(key), "%d|%s|%s", aetherAstNodeLine(node), name, ctx ? ctx : "");
    if (!aetherMarkTypeReported(key)) {
        return;
    }
    /* `let t = pairOf(3);` with pairOf exported from a module: a tuple's
     * record type is made per file, so the importer met '(Int, Int)' as an
     * unknown type (a model tester, 2026-11-30). */
    if (name[0] == '(') {
        snprintf(detail, sizeof(detail),
                 "%s takes the tuple type %s from another module, and a tuple does not cross "
                 "`use`: each file makes its own tuple types. Have the module export a `type` "
                 "(a record) and return that, or read the tuple inside the module.",
                 ctx, name);
        reportAetherErrorCoded("TUP-001", "tuple", aetherAstNodeLine(node), detail);
        return;
    }
    suggestion = aetherSuggestedTypeName(name);
    advice = suggestion ? NULL : aetherCollectionTypeAdvice(name);
    if (suggestion) {
        snprintf(detail, sizeof(detail),
                 "unknown type '%s' in %s; did you mean '%s'?", name, ctx, suggestion);
    } else if (advice) {
        snprintf(detail, sizeof(detail),
                 "unknown type '%s' in %s; %s", name, ctx, advice);
    } else {
        snprintf(detail, sizeof(detail),
                 "unknown type '%s' in %s; it is neither a builtin type (Int, Real, "
                 "Text, Bool, Void) nor a `type` declared in this program or an "
                 "imported module.", name, ctx);
    }
    /* `fn Player(...) -> Player { ret { name: ..., score: ... }; }`: a
     * JavaScript factory function stands in for a record type, and the message
     * did not say how to declare one (a model tester's JavaScript series,
     * checked ahead of round 450). */
    /* One missing type, eight messages with the same hint (a model tester's
     * round 452): the first carries the hint, later ones point back at it. */
    static PSCAL_THREAD_LOCAL char seenTypes[16][64];
    static PSCAL_THREAD_LOCAL int seenLines[16];
    static PSCAL_THREAD_LOCAL int seenCount = 0;
    int firstLine = 0;
    for (int i = 0; i < seenCount; i++)
        if (strcmp(seenTypes[i], name) == 0) { firstLine = seenLines[i]; break; }
    if (firstLine && g_aetherSkipReportedTypeNames) {
        return;
    }
    if (!firstLine && seenCount < 16 && strlen(name) < 64) {
        snprintf(seenTypes[seenCount], sizeof(seenTypes[0]), "%s", name);
        seenLines[seenCount++] = aetherAstNodeLine(node);
    }
    if (firstLine && !suggestion && !advice) {
        snprintf(detail, sizeof(detail), "unknown type '%s' in %s, as on line %d.", name, ctx, firstLine);
        reportAetherErrorCoded("TYPE-002", "unknown-type", aetherAstNodeLine(node), detail);
        return;
    }
    char typeHint[360];
    /* `type Player { string: name; int: score }`: Go's or C's words put into
     * Aether's slots the wrong way round, a field named `string` of a type
     * `name` (a model tester's round 460, checked ahead of round 472). */
    const char *fieldAsType = g_aetherCheckedFieldName ? aetherSuggestedTypeName(g_aetherCheckedFieldName) : NULL;
    if (!suggestion && !advice && fieldAsType && islower((unsigned char)name[0])) {
        snprintf(typeHint, sizeof(typeHint), "the field's name comes first, then its type: `%.60s: %s`.",
                 name, fieldAsType);
        g_aetherNextErrorHint = typeHint;
    } else if (!suggestion && !advice && isupper((unsigned char)name[0])) {
        snprintf(typeHint, sizeof(typeHint),
                 "declare it: `type %.60s { field: Type; ... }`, and make one with `new %.60s { field: value }`%s.",
                 name, name,
                 aetherAstIsTopLevelUserFunction(name) ? "; a function of the same name is not a type" : "");
        g_aetherNextErrorHint = typeHint;
    }
    reportAetherErrorCoded("TYPE-002", "unknown-type", aetherAstNodeLine(node), detail);
}

/* Descends one declaration's type slot -- through the AST_ARRAY_TYPE and
 * AST_POINTER_TYPE wrappers that `T[]` and record types build -- reporting
 * every name in it that never resolved. Deliberately refuses to walk anything
 * that is not itself a type node, so an array type's bounds expression cannot
 * drag the scan into ordinary code. */
/* How a declaration's type name resolves:
 *   0 -- unknown: not an Aether builtin, and nothing registered under it (yet)
 *   1 -- a real type: an Aether builtin spelling, or a `type` registered by this
 *        program or an imported module
 *   2 -- one of rea's scalar keywords (`char`, `byte`, `word`, `str`, ...): the
 *        shared resolver accepts these case-insensitively by handing back a
 *        transient stub instead of NULL, which is how `Char` used to slip past
 *        this check and reach codegen as an untyped slot. Never a valid Aether
 *        type name, and decidable before module loading.
 * lookupType is rea's resolver here; its stub is a token-less AST_VARIABLE
 * allocated for the caller, so it is freed on the spot. A registered type is
 * table-owned and must not be. */
static int aetherTypeNameKind(const char *name) {
    AST *resolved;
    if (aetherAstIsBuiltinTypeName(name)) {
        return 1;
    }
    resolved = lookupType(name);
    if (!resolved) {
        return 0;
    }
    if (resolved->type == AST_VARIABLE && !resolved->token) {
        freeAST(resolved);
        return 2;
    }
    return 1;
}

/* When set, aetherCheckTypeSlot reports only what is decidable before module
 * loading: the rea-scalar stubs (kind 2) and case variants of Aether's own
 * type names (`string`, `INT`, `text`, ...), which no module could sensibly
 * export. Any other unknown name may still be an import that has not been
 * registered yet and waits for the second stage. */
static PSCAL_THREAD_LOCAL int g_aether_type_check_stubs_only = 0;

static int aetherIsCaseVariantOfBuiltinType(const char *name) {
    static const char *const builtins[] = {
        "Int", "Real", "Text", "Bool", "Void", "Float", "String", "TOON",
        "ToonDoc", "ToonNode", "MStream", "File"
    };
    size_t i;
    for (i = 0; i < sizeof(builtins) / sizeof(builtins[0]); i++) {
        if (strcasecmp(name, builtins[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Another language's scalar type words, never an Aether type: reported in
 * the first stage with `string`, not one round later. A TypeScript record's
 * `item: string; qty: number;` was told `string` four times, and `number`
 * only once those were mended (a model tester's TypeScript series, walked
 * ahead of round 696). */
static int aetherIsForeignScalarTypeWord(const char *name) {
    static const char *const words[] = {
        "number", "boolean", "i32", "i64", "u32", "u64", "f32", "f64", "usize", "isize",
        "float64", "float32", "int64", "int32", "double", "long"
    };
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++)
        if (strcmp(name, words[i]) == 0) return 1;
    return 0;
}

static void aetherCheckTypeSlot(const AST *node, const char *ctx) {
    int i;
    if (!node || astNoRoomFor(node)) {
        return;
    }
    if (node->type == AST_TYPE_REFERENCE) {
        if (node->token && node->token->value) {
            int kind = aetherTypeNameKind(node->token->value);
            if (kind == 2 ||
                (kind == 0 && (!g_aether_type_check_stubs_only ||
                               aetherIsCaseVariantOfBuiltinType(node->token->value) ||
                               aetherIsForeignScalarTypeWord(node->token->value)))) {
                aetherReportUnknownType(node, ctx);
            }
        }
        return;
    }
    if (node->type != AST_ARRAY_TYPE && node->type != AST_POINTER_TYPE) {
        return;
    }
    aetherCheckTypeSlot(astOwnLeft(node), ctx);
    aetherCheckTypeSlot(node->right, ctx);
    aetherCheckTypeSlot(node->extra, ctx);
    for (i = 0; i < node->child_count; i++) {
        aetherCheckTypeSlot(node->children[i], ctx);
    }
}

#define AETHER_TYPE002_CTX_MAX 192

/* An inferred `let` type repeats whatever its source declared: with
 * `fn parse(line: Text) -> (int, error)`, `int` was reported on the signature
 * and again for `let (s, err) = parse(x);`, a line that writes no type (a
 * model tester's round 476, checked ahead). A local declaration the parser did
 * not record as typed by hand (aetherAstDeclHasExplicitType) is checked after
 * the rest of the file, and a name already reported is left out; one whose
 * name was reported nowhere else still is. */
#define AETHER_HELD_INFERRED_MAX 64
static PSCAL_THREAD_LOCAL struct {
    const AST *slot[AETHER_HELD_INFERRED_MAX];
    char ctx[AETHER_HELD_INFERRED_MAX][AETHER_TYPE002_CTX_MAX];
    int count;
    int active;
} g_aetherHeldInferred;

/* `fnName` is the enclosing function, carried down purely so a bad type on a
 * local binding can say which function it is in. */
static void aetherWalkUnknownTypes(const AST *node, const char *fnName) {
    char ctx[AETHER_TYPE002_CTX_MAX];
    int i;
    if (!node || astNoRoomFor(node)) {
        return;
    }

    if (node->type == AST_FUNCTION_DECL || node->type == AST_PROCEDURE_DECL) {
        /* Signature slots differ by kind: a value-returning function keeps its
         * return type on `right` and its body on `extra`, a Void one has no
         * return type and puts the body on `right`. Parameters are AST_VAR_DECL
         * children in both, each with the parameter name as children[0] and its
         * type on `right`. */
        const char *name = (node->token && node->token->value) ? node->token->value : NULL;
        for (i = 0; i < node->child_count; i++) {
            const AST *param = node->children[i];
            const char *pname = NULL;
            if (!param || param->type != AST_VAR_DECL) {
                continue;
            }
            if (param->child_count > 0 && param->children[0] && param->children[0]->token) {
                pname = param->children[0]->token->value;
            }
            if (pname && name) {
                snprintf(ctx, sizeof(ctx), "parameter '%s' of '%s'", pname, name);
            } else if (pname) {
                snprintf(ctx, sizeof(ctx), "parameter '%s'", pname);
            } else {
                snprintf(ctx, sizeof(ctx), "a parameter");
            }
            aetherCheckTypeSlot(param->right, ctx);
        }
        if (node->type == AST_FUNCTION_DECL) {
            if (name) {
                snprintf(ctx, sizeof(ctx), "the return type of '%s'", name);
            } else {
                snprintf(ctx, sizeof(ctx), "a return type");
            }
            aetherCheckTypeSlot(node->right, ctx);
            aetherWalkUnknownTypes(node->extra, name);
        } else {
            aetherWalkUnknownTypes(node->right, name);
        }
        aetherWalkUnknownTypes(astOwnLeft(node), name);
        return;
    }

    if (node->type == AST_VAR_DECL || node->type == AST_CONST_DECL) {
        /* A `let`/`const` binding or a record field. AST_CONST_DECL carries its
         * type on `left`; everything else on `right`. */
        const AST *typeSlot = (node->type == AST_CONST_DECL) ? node->left : node->right;
        const char *vname = NULL;
        if (node->child_count > 0 && node->children[0] && node->children[0]->token) {
            vname = node->children[0]->token->value;
        } else if (node->token) {
            vname = node->token->value;
        }
        /* A tuple return type's synthesized record field, `item0`: the message
         * named an internal name (a model tester's Go series, `(int, error)`). */
        bool tupleItem = vname && !fnName && strncmp(vname, "item", 4) == 0 && vname[4] &&
                         strspn(vname + 4, "0123456789") == strlen(vname + 4);
        if (tupleItem) {
            snprintf(ctx, sizeof(ctx), "item %s of a tuple return type", vname + 4);
        } else if (vname && fnName) {
            snprintf(ctx, sizeof(ctx), "the declaration of '%s' in '%s'", vname, fnName);
        } else if (vname) {
            snprintf(ctx, sizeof(ctx), "the declaration of '%s'", vname);
        } else {
            snprintf(ctx, sizeof(ctx), "a declaration");
        }
        g_aetherCheckedFieldName = (vname && !fnName && !tupleItem) ? vname : NULL;
        if (fnName && !tupleItem && node->type == AST_VAR_DECL && g_aetherHeldInferred.active &&
            g_aetherHeldInferred.count < AETHER_HELD_INFERRED_MAX && typeSlot &&
            /* `loop line in lines {` with `lines: string[]` was a second
             * TYPE-002 for `string` on a line that writes no type (a model
             * tester's round 721): the element's type is the collection's,
             * held like an inferred one. */
            (!aetherAstDeclHasExplicitType(node) || aetherAstIsLoopElemDecl(node))) {
            int k = g_aetherHeldInferred.count++;
            g_aetherHeldInferred.slot[k] = typeSlot;
            snprintf(g_aetherHeldInferred.ctx[k], sizeof(g_aetherHeldInferred.ctx[k]), "%s", ctx);
        } else {
            aetherCheckTypeSlot(typeSlot, ctx);
        }
        g_aetherCheckedFieldName = NULL;
        /* Falls through to the generic recursion below for the initializer;
         * re-reaching the type slot there is harmless, since only
         * aetherCheckTypeSlot reports. */
    }

    aetherWalkUnknownTypes(astOwnLeft(node), fnName);
    aetherWalkUnknownTypes(node->right, fnName);
    aetherWalkUnknownTypes(node->extra, fnName);
    for (i = 0; i < node->child_count; i++) {
        aetherWalkUnknownTypes(node->children[i], fnName);
    }
}

/* One file's walk, with its inferred local declarations checked last. */
static void aetherWalkTypesHoldingInferred(const AST *root) {
    int i;
    g_aetherHeldInferred.count = 0;
    g_aetherHeldInferred.active = 1;
    aetherWalkUnknownTypes(root, NULL);
    g_aetherHeldInferred.active = 0;
    g_aetherSkipReportedTypeNames = 1;
    for (i = 0; i < g_aetherHeldInferred.count; i++) {
        aetherCheckTypeSlot(g_aetherHeldInferred.slot[i], g_aetherHeldInferred.ctx[i]);
    }
    g_aetherSkipReportedTypeNames = 0;
    g_aetherHeldInferred.count = 0;
}

static void aetherValidateTypeNames(const AST *root) {
    int moduleCount;
    int i;
    aetherWalkTypesHoldingInferred(root);
    aetherFreeReportedTypeTable();
    /* An imported module is a separate AST the main walk never reaches, so a
     * typo'd annotation inside `mod M { export type T { x: Bogus[]; } }` would
     * otherwise stay silent -- the same hole this check exists to close, one
     * file over. Reachable here only because this stage runs after
     * reaPerformSemanticAnalysis, which is what loads them. Each module is
     * attributed to its own path so the diagnostic points at the module file,
     * not the importer, and the duplicate table is per file so the same
     * (line, name) in two files cannot mask one another. The count covers
     * transitive imports (loadModuleRecursive). */
    moduleCount = aetherGetLoadedModuleCount();
    for (i = 0; i < moduleCount; i++) {
        const char *savedPath = g_aether_source_path;
        const char *path = aetherGetModulePath(i);
        if (path) {
            g_aether_source_path = path;
        }
        aetherWalkTypesHoldingInferred(aetherGetModuleAST(i));
        g_aether_source_path = savedPath;
        aetherFreeReportedTypeTable();
    }
}

/* TYPE-002, first stage: the names rea's resolver would otherwise accept as
 * scalars (`Char`, `Byte`, `Word`, `Str`, `int`, ...). These are never valid
 * Aether types, so they are reported BEFORE reaPerformSemanticAnalysis runs --
 * that pass would emit its own uncoded "identifier 'Char' not in scope" (or,
 * for a parameter, let the declaration reach codegen and print an internal
 * makeValueForType warning), and the coded diagnostic must be the one the
 * reader sees. Everything else waits for the second stage, after modules are
 * loaded, where an unresolved name is known to be wrong rather than early. */
static void aetherValidateReaScalarTypeNames(const AST *root) {
    g_aether_type_check_stubs_only = 1;
    aetherWalkTypesHoldingInferred(root);
    g_aether_type_check_stubs_only = 0;
    aetherFreeReportedTypeTable();
}

void aetherPerformSemanticAnalysis(AST *root) {
    const char *source = aetherGetLastSource();
    int errorCountBefore = pascal_semantic_error_count;

    if (source) {
        char *sanitized = sanitizeAetherSourceForSemanticScan(source);
        const char *scanSource = sanitized ? sanitized : source;
        char *joinedScan = scanTextOf(source);
        const char *handleSource = joinedScan ? joinedScan : scanSource;
        AetherOpaqueBindingTable opaqueBindings = {0};
        AetherScalarBindingTable scalarBindings = {0};
        AetherFnHandleSigTable fnHandleSigs = {0};
        validateContractAnnotations(scanSource);
        declareTopLevelNames(scanSource, &opaqueBindings, &scalarBindings);
        collectFnHandleSigs(handleSource, &fnHandleSigs, 0);
        AetherHandleFieldTable handleFields = {0};
        AetherImportedHandles imports;
        collectHandleFields(handleSource, &handleFields, 0);
        collectImportedHandles(source, &imports, &handleFields);
        validateAetherSource(handleSource, &opaqueBindings, &scalarBindings, &fnHandleSigs,
                             &handleFields, &imports, AETHER_SCAN_HANDLES);
        freeOpaqueBindingTable(&opaqueBindings);
        freeScalarBindingTable(&scalarBindings);
        declareTopLevelNames(scanSource, &opaqueBindings, &scalarBindings);
        validateAetherSource(scanSource, &opaqueBindings, &scalarBindings, &fnHandleSigs,
                             &handleFields, &imports, AETHER_SCAN_REST);
        free(joinedScan);
        freeImportedHandles(&imports);
        free(handleFields.items);
        {
            AetherModulesSeen seen = {0};
            aetherAstForEachUsedModule(source, aetherSemanticGetSourcePath(), validateModuleHandles, &seen);
            for (int i = 0; i < seen.count; i++) free(seen.paths[i]);
        }
        validateNoDuplicateLocals(scanSource);
        freeFnHandleSigTable(&fnHandleSigs);
        freeScalarBindingTable(&scalarBindings);
        freeOpaqueBindingTable(&opaqueBindings);
        free(sanitized);
    }
    /* Effect fence + purity run on the AST (not the source text), so they see
     * the program the compiler will actually build. */
    aetherValidateEffectsAndPurity(root);
    /* D70: a reference spelled differently from its declaration. */
    aetherValidateNameCase(root);
    aetherValidateBareFieldNames(root);
    /* D122: before the foreach check, which reads the by-reference marks */
    aetherMarkWrittenArrayParamsByRef(root);
    aetherValidateForeachWrites(root);
    aetherValidateMapHasGuards(root);
    aetherValidateDuplicateFunctions(root);
    if (pascal_semantic_error_count > errorCountBefore) {
        return;
    }
    if (astTooDeepLine(NULL)) { /* one of the walks above had no stack left for the whole of it */
        aetherReportNestedTooDeeply(astTooDeepLine(NULL));
        pascal_semantic_error_count++;
        return;
    }
    /* TYPE-002, stage 1: rea's scalar keywords used as Aether type names. Must
     * precede reaPerformSemanticAnalysis (see aetherValidateReaScalarTypeNames)
     * and gates it, so the coded diagnostic is the only one printed. */
    aetherValidateReaScalarTypeNames(root);
    if (pascal_semantic_error_count > errorCountBefore) {
        return;
    }
    aetherRunExperimentsBeforeRea(root);
    reaPerformSemanticAnalysis(root);
    /* TYPE-002, stage 2, runs here and not with the source-text passes above:
     * imported modules are loaded by the pass that just ran, so this is the
     * first point at which any other unresolved type name is known to be wrong
     * rather than early. */
    aetherValidateTypeNames(root);
    /* D69: imported modules are in now; check their effects and the
     * importer's @pure calls into them. */
    aetherValidateModuleEffects(root);
    /* NARROW-001 is likewise a warning and never touches the error counter.
     * It must run AFTER reaPerformSemanticAnalysis: a bare AST_VARIABLE
     * reference and a call to a user function both still carry TYPE_UNKNOWN
     * until that pass resolves them, so running earlier saw every assignment
     * target as untyped and fired only on `let` declarations, whose type comes
     * straight off the parsed declaration. */
    aetherWalkNarrowing(root);
    /* AETHER_EXPERIMENT arms (experiment.c); a no-op with the variable unset. */
    aetherRunExperiments(root);
    /* Coded errors hosted on the type oracle (types.c aetherTypedRules), on a
     * program the passes above accepted. */
    if (pascal_semantic_error_count == errorCountBefore) {
        aetherValidateArrayParamWrites(root);
        aetherValidateDroppedArrayResults(root);
        /* D69: an imported module's functions follow ARR-001 too, reported
         * under the module's own path. */
        int moduleCount = aetherGetLoadedModuleCount();
        for (int i = 0; i < moduleCount; i++) {
            AST *m = aetherGetModuleAST(i);
            if (!m || m == root) continue;
            const char *savedPath = g_aether_source_path;
            const char *path = aetherGetModulePath(i);
            if (path) g_aether_source_path = path;
            aetherValidateArrayParamWrites(m);
            g_aether_source_path = savedPath;
        }
    }
    if (pascal_semantic_error_count == errorCountBefore) aetherValidateParamCursor(root);
    if (pascal_semantic_error_count == errorCountBefore) aetherWalkLoopExits(root, 0);
    if (pascal_semantic_error_count == errorCountBefore) aetherValidateParRaces(root);
    if (pascal_semantic_error_count == errorCountBefore) aetherTypedRules(root);
    if (pascal_semantic_error_count == errorCountBefore && astTooDeepLine(NULL)) {
        aetherReportNestedTooDeeply(astTooDeepLine(NULL));
        pascal_semantic_error_count++;
    }
    /* The type oracle's pass (types.c). It runs only when AETHER_DUMP_TYPES is
     * set and reports no diagnostics: W7-24a ships the oracle with no rules. */
    aetherTypedPass(root);
}

void aetherAsWrittenInPlace(char *buf); /* ast_parser.c */

void aetherSemanticReportCoded(const char *code, const char *kind, int line,
                               const char *detail, int isError) {
    char asWritten[2048];
    if (detail && strstr(detail, "hasextbuiltin(") && strlen(detail) < sizeof(asWritten)) {
        snprintf(asWritten, sizeof(asWritten), "%s", detail);
        aetherAsWrittenInPlace(asWritten);
        detail = asWritten;
    }
    if (isError) reportAetherErrorCoded(code, kind, line, detail);
    else reportAetherWarningCoded(code, kind, line, detail);
}

void aetherSemanticSetSourcePath(const char *path) {
    g_aether_source_path = path;
    reaSemanticSetSourcePath(path);
}

const char *aetherSemanticGetSourcePath(void) {
    return g_aether_source_path;
}

const char *aetherSemanticSwapReportPath(const char *path) {
    const char *previous = g_aether_source_path;
    g_aether_source_path = path;
    return previous;
}

int aetherGetLoadedModuleCount(void) {
    return reaGetLoadedModuleCount();
}

AST *aetherGetModuleAST(int index) {
    return reaGetModuleAST(index);
}

const char *aetherGetModulePath(int index) {
    return reaGetModulePath(index);
}

const char *aetherGetModuleName(int index) {
    return reaGetModuleName(index);
}

char *aetherResolveImportPath(const char *path) {
    return reaResolveImportPath(path);
}

void aetherSemanticResetState(void) {
    g_aether_source_path = NULL;
    g_fxHintGiven = 0;
    aetherFmtFixesClear();
    aetherForgetDeclaredValues();
    reaSemanticResetState();
}
