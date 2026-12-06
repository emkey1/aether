/*
 * ast_parser.c -- the Aether recursive-descent parser.
 *
 * This is the only Aether frontend. It replaced the line-based text rewriter
 * (translate.c), which was retired on 2026-07-01 after the P7 cutover; see
 * docs/parser_roadmap.md for the history.
 *
 * The parser tokenizes Aether source with Rea's lexer and emits the *shared
 * pscal AST* directly -- the same node shapes Rea's own parser builds -- so
 * semantic analysis, codegen and the VM are untouched. Every node carries the
 * true source line (taken straight from the lexer token), which is the whole
 * point of this rewrite: diagnostics report the real line, not a rewrite-offset
 * line.
 *
 * Node shapes are mirrored from rea's src/rea/parser.c (the canonical AST
 * producer). Aether's surface syntax differs from Rea's, but the AST it lowers
 * to has the same shapes, so we reproduce rea's node construction and only
 * change how the tokens are recognized:
 *
 *   - Aether keywords (fn, ret, fx, loop, let, const) are NOT Rea keywords, so
 *     the lexer hands them back as REA_TOKEN_IDENTIFIER; we match them by text.
 *   - Aether type names (Int/Real/Text/Bool/Void) arrive as identifiers too;
 *     we map them to the Rea keyword-name + VarType (Int->"int"/INT64,
 *     Real->"float"/DOUBLE, Text->"str"/UNICODE_STRING, Bool->"bool"/BOOLEAN,
 *     Void->VOID).
 *
 * The desugarings live in ast_lower.c, type-name inference in ast_types.c and
 * the post-parse checks in ast_checks.c; ast_internal.h holds the shared
 * AetherParser state and prototypes.
 *
 * There is no grammar in this file. The grammar is docs/aether_spec.md, whose
 * examples run in CI (CTest aether_spec), together with the fixtures in tests/
 * and the guide snippet gates; a comment here that disagrees with them is the
 * thing that is wrong.
 */

#include "aether/parser.h"

#include "aether/types.h"         /* aetherHintTypeName (W6-06) */
#include "backend_ast/builtin.h"   /* getVmBuiltinID: does this builtin exist at all? */

#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <fcntl.h>
#include <unistd.h>

#include "ast/ast.h"
#include "core/types.h"
#include "core/utils.h"
#include "core/globals.h"
#include "core/type_registry.h"
#include "symbol/symbol.h"
#include "rea/lexer.h"
#include "rea/frontend_hooks.h"
#include "aether/parser.h"
#include "aether/semantic.h"
#include "aether/diagnostics.h"
#include "aether/ast_prepasses.h"
#include "aether/experiment.h"
#include "aether/ast_internal.h"
#include "core/build_info.h"
#include "vm/vm_fx_policy.h"   /* pscalAetherNameForBuiltin */

/* Count of user-facing diagnostics written to stderr during the current parse.
 * Every parser diagnostic funnels through aetherDiagf (all `fprintf(stderr, ...)`
 * sites in this file were mechanically routed to it), so a nonzero count means the
 * user already has something to react to. parseAetherAst resets this to 0 just
 * before the authoritative parse loop (the muted forward-declaration pre-pass runs
 * first and its increments must not count), then, if it bails with p.hadError but
 * this count is still 0, emits a backstop [SYN-001] so a parse failure is NEVER
 * silent (exit 1 with empty stderr + empty --diagnostics-json was the worst case
 * for both humans and the LLM repair loop -- nothing to react to). */
/* Set while a `mod` block's member is parsed, for hints that differ there. */
static PSCAL_THREAD_LOCAL bool g_aetherParsingModMember = false;
static void aetherTupleRecordHint(const char *ts, const char *then, char *buf, size_t n);
/* Set by parseIfStmt just before it parses an `if` (or `else if`) body with
 * parseBlock, which reads and clears it: an `else` inside that body means the
 * body's `}` is missing, not a second `else`. */
static PSCAL_THREAD_LOCAL bool g_aetherNextBlockIsIfBody = false;
/* The lines of the blocks parseBlock has open, outermost first, and the first
 * `fn` found at the left margin inside them: for "expected '}' to close block"
 * at the end of the file, which named only the innermost one while a Python
 * writer's whole file sat inside three (a model tester's round 413). */
#define AETHER_OPEN_BLOCKS_MAX 32
static PSCAL_THREAD_LOCAL int g_aetherOpenBlockLines[AETHER_OPEN_BLOCKS_MAX];
static PSCAL_THREAD_LOCAL int g_aetherOpenBlockDepth = 0;
static PSCAL_THREAD_LOCAL int g_aetherMarginFnLine = 0;
static PSCAL_THREAD_LOCAL char g_aetherMarginFnName[48];

/* The first indentation slip in the current top-level function: a statement on
 * line `slipLine` indented back to (or past) the line that opened a block, on
 * line `slipOpenLine`, after that block's body had been indented deeper; and
 * the line of the `}` that did close the block (0 while it is open). A writer
 * who left out `}` and went by indentation, as in Python, meant the block to
 * end above `slipLine` (a model tester's rounds 404 to 429). */
static PSCAL_THREAD_LOCAL int g_aetherSlipLine = 0;
static PSCAL_THREAD_LOCAL int g_aetherSlipOpenLine = 0;
static PSCAL_THREAD_LOCAL int g_aetherSlipCloseLine = 0;

/* The column of the first non-blank character of the line holding `at`. */
static int aetherLineIndent(const char *source, const char *at) {
    if (!source || !at) return -1;
    const char *s = at;
    while (s > source && s[-1] != '\n') s--;
    int col = 0;
    while (*s == ' ' || *s == '\t') { col += *s == '\t' ? 4 : 1; s++; }
    return col;
}

/* Whether `at` is the first non-blank token of its line, and its column. */
static int aetherTokenStartsLine(const char *source, const char *at) {
    if (!source || !at) return -1;
    const char *s = at;
    while (s > source && (s[-1] == ' ' || s[-1] == '\t')) s--;
    if (s > source && s[-1] != '\n') return -1;
    return aetherLineIndent(source, at);
}

/* " Line 10 is indented back to the level of line 8, yet the block opened
 * there runs on to line 11: its `}` likely belongs above line 10." or "". */
static const char *aetherIndentSlipNote(void) {
    static PSCAL_THREAD_LOCAL char note[240];
    note[0] = '\0';
    if (!g_aetherSlipLine || !g_aetherSlipOpenLine) return note;
    if (g_aetherSlipCloseLine)
        snprintf(note, sizeof(note),
                 " Line %d is indented back to the level of line %d, yet the block opened there runs on to the "
                 "`}` on line %d: its `}` likely belongs above line %d.",
                 g_aetherSlipLine, g_aetherSlipOpenLine, g_aetherSlipCloseLine, g_aetherSlipLine);
    else
        snprintf(note, sizeof(note),
                 " Line %d is indented back to the level of line %d, whose block is still open: its `}` likely "
                 "belongs above line %d.",
                 g_aetherSlipLine, g_aetherSlipOpenLine, g_aetherSlipLine);
    return note;
}

/* "lines 1, 3 and 6" (or "line 1") for the blocks parseBlock has open. */
static int aetherOpenBlocksList(char *buf, size_t n) {
    int depth = g_aetherOpenBlockDepth < AETHER_OPEN_BLOCKS_MAX ? g_aetherOpenBlockDepth
                                                                : AETHER_OPEN_BLOCKS_MAX;
    size_t used = (size_t)snprintf(buf, n, "%s", depth == 1 ? "line " : "lines ");
    for (int i = 0; i < depth && used < n; i++)
        used += (size_t)snprintf(buf + used, n - used, "%s%d",
                                 i == 0 ? "" : (i == depth - 1 ? " and " : ", "),
                                 g_aetherOpenBlockLines[i]);
    return depth;
}

static PSCAL_THREAD_LOCAL int g_aetherAstDiagCount = 0;
/* `t.0` on a variable whose tuple type came from another module lowers to a
 * field `item0` that no record in this file has, and rea reported
 * "identifier 'item0' not in scope", the compiler's own name (a model tester,
 * 2026-12-01). Semantic's TUP-001 on the declaration names the real problem,
 * so the unknown-identifier hint hook silences that SCOPE-001. */
static PSCAL_THREAD_LOCAL bool g_aetherForeignTupleSlot = false;
bool aetherParserLoweredForeignTupleSlot(void) { return g_aetherForeignTupleSlot; }

/* D70's case check (`Sqrt(5)` is SCOPE-001, "builtins are lowercase") ran
 * before any module loaded, so a module's `export fn Sqrt` or `export fn
 * Double` could not be called after `use` (a model tester, 2026-11-30). In an
 * entry file with a `use`, the check waits until the modules are known
 * (aetherReplayDeferredCaseChecks, from semantic analysis) and reports only a
 * name no module declares. */
typedef struct {
    char *name;
    char *lower;
    int line;
    bool reported; /* rea's own SCOPE-001 named it (aetherDeferredCaseHint) */
} AetherDeferredCaseCheck;
static PSCAL_THREAD_LOCAL AetherDeferredCaseCheck *g_aetherDeferredCase = NULL;
static PSCAL_THREAD_LOCAL size_t g_aetherDeferredCaseCount = 0;
static PSCAL_THREAD_LOCAL size_t g_aetherDeferredCaseCap = 0;
static PSCAL_THREAD_LOCAL bool g_aetherEntryHasUse = false;

static void aetherFreeDeferredCaseChecks(void) {
    for (size_t i = 0; i < g_aetherDeferredCaseCount; i++) {
        free(g_aetherDeferredCase[i].name);
        free(g_aetherDeferredCase[i].lower);
    }
    free(g_aetherDeferredCase);
    g_aetherDeferredCase = NULL;
    g_aetherDeferredCaseCount = 0;
    g_aetherDeferredCaseCap = 0;
}

static bool aetherDeferCaseCheck(const char *name, const char *lower, int line) {
    if (g_aetherDeferredCaseCount == g_aetherDeferredCaseCap) {
        size_t cap = g_aetherDeferredCaseCap ? g_aetherDeferredCaseCap * 2 : 8;
        AetherDeferredCaseCheck *grown = (AetherDeferredCaseCheck *)realloc(
            g_aetherDeferredCase, cap * sizeof(*grown));
        if (!grown) return false;
        g_aetherDeferredCase = grown;
        g_aetherDeferredCaseCap = cap;
    }
    AetherDeferredCaseCheck *d = &g_aetherDeferredCase[g_aetherDeferredCaseCount];
    d->name = strdup(name);
    d->lower = strdup(lower);
    d->line = line;
    d->reported = false;
    if (!d->name || !d->lower) {
        free(d->name);
        free(d->lower);
        return false;
    }
    g_aetherDeferredCaseCount++;
    return true;
}

/* rea reports a name it cannot resolve itself; its hint hook asks here, so
 * that SCOPE-001 carries the case hint and the replay does not repeat it. */
const char *aetherDeferredCaseHint(const char *ident) {
    static PSCAL_THREAD_LOCAL char hint[200];
    if (!ident) return NULL;
    for (size_t i = 0; i < g_aetherDeferredCaseCount; i++) {
        AetherDeferredCaseCheck *d = &g_aetherDeferredCase[i];
        if (strcmp(d->name, ident) != 0) continue;
        d->reported = true;
        snprintf(hint, sizeof(hint),
                 "names are case-sensitive and builtins are lowercase: did you mean `%s`? (no "
                 "module this file uses exports '%.64s')", d->lower, d->name);
        return hint;
    }
    return NULL;
}

/* `mod TupMod { ... }` written in the entry file, then `TupMod.pairIt(7)`:
 * a `mod` lives in its own file and comes in through `use`, and the call drew
 * a bare "identifier 'TupMod' not in scope." (a model tester, 2026-12-01). The
 * names are kept for the unknown-identifier hint. */
#define AETHER_ENTRY_MODS_MAX 8
static PSCAL_THREAD_LOCAL char g_aetherEntryMods[AETHER_ENTRY_MODS_MAX][64];
static PSCAL_THREAD_LOCAL int g_aetherEntryModCount = 0;

const char *aetherEntryFileModHint(const char *ident) {
    static PSCAL_THREAD_LOCAL char hint[320];
    if (!ident) return NULL;
    for (int i = 0; i < g_aetherEntryModCount; i++) {
        if (strcmp(g_aetherEntryMods[i], ident) != 0) continue;
        /* PascalCase -> snake_case, as the guide's file-naming rule spells it. */
        char file[96];
        size_t n = 0;
        for (const char *c = ident; *c && n + 2 < sizeof(file); c++) {
            if (c != ident && isupper((unsigned char)*c) && isalpha((unsigned char)c[-1]) &&
                c[1] && islower((unsigned char)c[1]))
                file[n++] = '_';
            else if (c != ident && isupper((unsigned char)*c) && islower((unsigned char)c[-1]))
                file[n++] = '_';
            file[n++] = (char)tolower((unsigned char)*c);
        }
        file[n] = '\0';
        snprintf(hint, sizeof(hint),
                 "'%s' is a `mod` in this file, but a module lives in a file of its own: move "
                 "`mod %s { ... }` into %s.aether and write `use \"%s\";` here, then call "
                 "`%s.f(...)` or `f(...)`.", ident, ident, file, file, ident);
        return hint;
    }
    return NULL;
}

int aetherReplayDeferredCaseChecks(void) {
    int reported = 0;
    for (size_t i = 0; i < g_aetherDeferredCaseCount; i++) {
        const AetherDeferredCaseCheck *d = &g_aetherDeferredCase[i];
        if (d->reported) continue;                                   /* rea named it */
        if (aetherAstLookupFunctionPurity(d->name, NULL)) continue; /* a module declares it */
        bool repeat = false;
        for (size_t j = 0; j < i; j++) {
            if (strcmp(g_aetherDeferredCase[j].name, d->name) == 0 &&
                g_aetherDeferredCase[j].line == d->line) { repeat = true; break; }
        }
        if (repeat) continue;
        const char *path = aetherSemanticGetSourcePath();
        fprintf(stderr, "%s:%d: [SCOPE-001] Aether scope error: identifier '%.64s' not in scope.\n",
                path && *path ? path : "<aether>", d->line, d->name);
        fprintf(stderr, "hint: names are case-sensitive and builtins are lowercase: did you mean "
                        "`%s`? (no module this file uses exports '%.64s')\n", d->lower, d->name);
        fprintf(stderr, "help: see SCOPE-001 in the Aether guide\n");
        pascal_semantic_error_count++;
        reported++;
    }
    aetherFreeDeferredCaseChecks();
    return reported;
}
/* W4-15: the `not`/`!` node and the relational node the expression parser
 * built last without parentheses (see parseComparison). Each is either NULL or
 * the node parseComparison just returned, so a stale pointer never matches. */
static PSCAL_THREAD_LOCAL const AST *g_aetherBareNot = NULL;
static PSCAL_THREAD_LOCAL const AST *g_aetherBareRel = NULL;
/* D88: the expression the last `( ... )` held, so `7 & (3 != 0)` is not
 * reported as a precedence slip (its grouping is written out). */
static PSCAL_THREAD_LOCAL const AST *g_aetherParenExpr = NULL;

/* Text a hint copies from the source is the pre-passes' text: write their
 * capability calls back as the program has them (`if !has_toon() {`, not
 * `hasextbuiltin("yyjson", "YyjsonRead")`, found by the diagnostics census
 * of 2026-12-05-27). In place; the result is never longer. */
void aetherAsWrittenInPlace(char *buf) {
    static const char *const kAsWritten[][2] = {
        { "hasextbuiltin(\"yyjson\", \"YyjsonRead\")", "has_toon()" },
        { "hasextbuiltin(\"openai\", \"OpenAIChatCompletions\")", "has_ai()" },
    };
    if (!buf || !strstr(buf, "hasextbuiltin(")) return;
    for (size_t i = 0; i < sizeof(kAsWritten) / sizeof(kAsWritten[0]); i++) {
        size_t fl = strlen(kAsWritten[i][0]), tl = strlen(kAsWritten[i][1]);
        for (char *at = strstr(buf, kAsWritten[i][0]); at; at = strstr(at + tl, kAsWritten[i][0])) {
            memmove(at + tl, at + fl, strlen(at + fl) + 1);
            memcpy(at, kAsWritten[i][1], tl);
        }
    }
}

/* stderr diagnostic sink: fprintf(stderr, ...) with the pre-passes'
 * text written as the program has it, and it bumps the
 * emitted-diagnostic counter so the silent-failure backstop can tell whether the
 * real parse pass said anything. Muting (aetherMuteStderr) still discards the text
 * of the forward-declaration pre-pass; the count from that pass is discarded by the
 * reset in parseAetherAst. */
int aetherDiagf(const char *fmt, ...) {
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (r < 0 || (size_t)r >= sizeof(buf)) {
        va_start(ap, fmt);
        r = vfprintf(stderr, fmt, ap);
        va_end(ap);
    } else {
        aetherAsWrittenInPlace(buf);
        r = fputs(buf, stderr) < 0 ? -1 : (int)strlen(buf);
    }
    g_aetherAstDiagCount++;
    return r;
}

/* ------------------------------------------------------------------ */
/* Semantic side-registries (see parser.h)                             */
/*                                                                     */
/* The parser lowers `fx { ... }` to a plain AST_COMPOUND, drops @pure */
/* (annotation with no codegen), and canonicalizes builtin aliases     */
/* (println -> writeln). These registries retain those three facts so  */
/* the semantic pass can enforce the effect fence (FX-001) and purity  */
/* (ANN-001) on the real AST. Entries accumulate across parses (main   */
/* program + imported modules) and are cleared only via                */
/* aetherAstClearSemanticRegistries() from aetherInvalidateGlobalState.*/
/* ------------------------------------------------------------------ */

typedef struct {
    const AST *node;
    int line; /* line of the `fx` keyword, for diagnostics */
} AetherFxBlockEntry;

typedef struct {
    AetherFxBlockEntry *items;
    size_t count;
    size_t cap;
} AetherNodePtrSet;

typedef struct {
    char *name;
    int isPure;
    /* Declared return type is a Real flavour. Recorded here rather than read
     * off the call node because an AST_PROCEDURE_CALL still carries
     * var_type 0 through semantic analysis -- the JSON dump's type
     * annotations are produced by a later stage. Used by NARROW-001. */
    int returnsReal;
    /* A lifted nested fn (D62): the name it was declared with, which
     * diagnostics quote instead of `__aether_<host>_<name>`. */
    char *displayName;
} AetherFnPurityEntry;

typedef struct {
    const AST *node;
    char *surface;
} AetherCallSurfaceEntry;

static PSCAL_THREAD_LOCAL AetherNodePtrSet g_aetherFxBlocks;
static PSCAL_THREAD_LOCAL struct { AetherFnPurityEntry *items; size_t count; size_t cap; } g_aetherFnPurity;
typedef struct { char **items; size_t count; size_t cap; } AetherNameList;
static PSCAL_THREAD_LOCAL AetherNameList g_aetherTopLevelFns; /* of every file parsed */
/* Those of the file being parsed, and the functions it imports (D110). Another
 * file's `fn upper` does not take the builtin away from this one. */
static PSCAL_THREAD_LOCAL AetherNameList g_aetherFileFns;
static PSCAL_THREAD_LOCAL AetherNameList g_aetherFileImports;
static PSCAL_THREAD_LOCAL int g_aetherParsingFile = 0;
static PSCAL_THREAD_LOCAL struct { AetherCallSurfaceEntry *items; size_t count; size_t cap; } g_aetherCallSurfaces;
static PSCAL_THREAD_LOCAL struct { const AST **items; size_t count; size_t cap; } g_aetherSynthesized;
/* AST_VAR_DECL nodes whose type the author actually wrote (`let x: Int = ...`),
 * as opposed to an inferred `let x = ...`. NARROW-001 needs the distinction and
 * cannot get it from the node: an inferred binding whose initializer mentions
 * variables still carries the wrong var_type during semantic analysis, so it
 * looks Int-declared when it will in fact resolve to Real. Only a declaration
 * the author typed can contradict its initializer. */
static PSCAL_THREAD_LOCAL struct { const AST **items; size_t count; size_t cap; } g_aetherExplicitTypedDecls;
/* Upper-bound expressions of `loop i in a..b`. Lowering turns the bound into
 * the right operand of the loop's `i < b` test, where it reads like any other
 * comparison; the type oracle (types.c) needs to tell the two apart. */
static PSCAL_THREAD_LOCAL struct { const AST **items; size_t count; size_t cap; } g_aetherRangeBounds;
/* `loop x in COLL` walked in place (LOOP-001, D86). */
static PSCAL_THREAD_LOCAL struct { AetherForeachSite *items; size_t count; size_t cap; } g_aetherForeachSites;

void aetherAstRegisterFxBlock(const AST *block, int line) {
    if (!block) return;
    if (aetherAstNodeIsFxBlock(block)) return;
    if (g_aetherFxBlocks.count == g_aetherFxBlocks.cap) {
        size_t newCap = g_aetherFxBlocks.cap ? g_aetherFxBlocks.cap * 2 : 16;
        AetherFxBlockEntry *grown = (AetherFxBlockEntry *)realloc(
            g_aetherFxBlocks.items, newCap * sizeof(*grown));
        if (!grown) return;
        g_aetherFxBlocks.items = grown;
        g_aetherFxBlocks.cap = newCap;
    }
    g_aetherFxBlocks.items[g_aetherFxBlocks.count].node = block;
    g_aetherFxBlocks.items[g_aetherFxBlocks.count].line = line;
    g_aetherFxBlocks.count++;
}

int aetherAstNodeIsFxBlock(const AST *node) {
    if (!node) return 0;
    for (size_t i = 0; i < g_aetherFxBlocks.count; i++) {
        if (g_aetherFxBlocks.items[i].node == node) return 1;
    }
    return 0;
}

int aetherAstFxBlockLine(const AST *node) {
    if (!node) return 0;
    for (size_t i = 0; i < g_aetherFxBlocks.count; i++) {
        if (g_aetherFxBlocks.items[i].node == node) return g_aetherFxBlocks.items[i].line;
    }
    return 0;
}

void aetherAstRegisterFunctionPurity(const char *name, int isPure) {
    if (!name || !*name) return;
    for (size_t i = 0; i < g_aetherFnPurity.count; i++) {
        if (strcmp(g_aetherFnPurity.items[i].name, name) == 0) {
            /* Re-registration (forward-scan pre-pass + real pass): keep the
             * latest annotation state. */
            g_aetherFnPurity.items[i].isPure = isPure;
            return;
        }
    }
    if (g_aetherFnPurity.count == g_aetherFnPurity.cap) {
        size_t newCap = g_aetherFnPurity.cap ? g_aetherFnPurity.cap * 2 : 16;
        AetherFnPurityEntry *grown = (AetherFnPurityEntry *)realloc(
            g_aetherFnPurity.items, newCap * sizeof(*grown));
        if (!grown) return;
        g_aetherFnPurity.items = grown;
        g_aetherFnPurity.cap = newCap;
    }
    {
        char *copy = strdup(name);
        if (!copy) return;
        g_aetherFnPurity.items[g_aetherFnPurity.count].name = copy;
        g_aetherFnPurity.items[g_aetherFnPurity.count].isPure = isPure;
        g_aetherFnPurity.items[g_aetherFnPurity.count].returnsReal = 0;
        g_aetherFnPurity.items[g_aetherFnPurity.count].displayName = NULL;
        g_aetherFnPurity.count++;
    }
}

/* Kept separate from aetherAstRegisterFunctionPurity so that function's two
 * existing call sites (mangled `Type.method` and bare method name) keep their
 * signature; this reuses whichever entry they just created. */
void aetherAstRegisterFunctionReturnsReal(const char *name, int returnsReal) {
    if (!name || !*name) return;
    for (size_t i = 0; i < g_aetherFnPurity.count; i++) {
        if (strcmp(g_aetherFnPurity.items[i].name, name) == 0) {
            g_aetherFnPurity.items[i].returnsReal = returnsReal;
            return;
        }
    }
    aetherAstRegisterFunctionPurity(name, 0);
    for (size_t i = 0; i < g_aetherFnPurity.count; i++) {
        if (strcmp(g_aetherFnPurity.items[i].name, name) == 0) {
            g_aetherFnPurity.items[i].returnsReal = returnsReal;
            return;
        }
    }
}

int aetherAstLookupFunctionReturnsReal(const char *name, int *returnsReal) {
    if (!name) return 0;
    for (size_t i = 0; i < g_aetherFnPurity.count; i++) {
        if (strcmp(g_aetherFnPurity.items[i].name, name) == 0) {
            if (returnsReal) *returnsReal = g_aetherFnPurity.items[i].returnsReal;
            return 1;
        }
    }
    return 0;
}

void aetherAstRegisterFunctionDisplayName(const char *name, const char *displayName) {
    if (!name || !displayName) return;
    for (size_t i = 0; i < g_aetherFnPurity.count; i++) {
        if (strcmp(g_aetherFnPurity.items[i].name, name) == 0) {
            free(g_aetherFnPurity.items[i].displayName);
            g_aetherFnPurity.items[i].displayName = strdup(displayName);
            return;
        }
    }
}

const char *aetherAstFunctionDisplayName(const char *name) {
    if (!name) return name;
    for (size_t i = 0; i < g_aetherFnPurity.count; i++) {
        if (strcmp(g_aetherFnPurity.items[i].name, name) == 0) {
            return g_aetherFnPurity.items[i].displayName ? g_aetherFnPurity.items[i].displayName
                                                         : name;
        }
    }
    return name;
}

int aetherAstLookupFunctionPurity(const char *name, int *isPure) {
    if (!name) return 0;
    for (size_t i = 0; i < g_aetherFnPurity.count; i++) {
        if (strcmp(g_aetherFnPurity.items[i].name, name) == 0) {
            if (isPure) *isPure = g_aetherFnPurity.items[i].isPure;
            return 1;
        }
    }
    return 0;
}

static int nameListHas(const AetherNameList *list, const char *name) {
    for (size_t i = 0; i < list->count; i++) {
        if (strcmp(list->items[i], name) == 0) return 1;
    }
    return 0;
}

static void nameListAdd(AetherNameList *list, const char *name) {
    if (nameListHas(list, name)) return;
    if (list->count == list->cap) {
        size_t newCap = list->cap ? list->cap * 2 : 16;
        char **grown = (char **)realloc(list->items, newCap * sizeof(*grown));
        if (!grown) return;
        list->items = grown;
        list->cap = newCap;
    }
    {
        char *copy = strdup(name);
        if (!copy) return;
        list->items[list->count++] = copy;
    }
}

static void nameListFree(AetherNameList *list) {
    for (size_t i = 0; i < list->count; i++) free(list->items[i]);
    free(list->items);
    list->items = NULL;
    list->count = list->cap = 0;
}

void aetherAstRegisterTopLevelFunction(const char *name) {
    if (!name || !*name) return;
    nameListAdd(&g_aetherTopLevelFns, name);
    if (g_aetherParsingFile) nameListAdd(&g_aetherFileFns, name);
}

int aetherAstIsTopLevelUserFunction(const char *name) {
    if (!name) return 0;
    if (!g_aetherParsingFile) return nameListHas(&g_aetherTopLevelFns, name);
    return nameListHas(&g_aetherFileFns, name) || nameListHas(&g_aetherFileImports, name);
}

/* Declared in the file itself, not imported. */
int aetherAstIsOwnTopLevelFunction(const char *name) {
    if (!name) return 0;
    return nameListHas(g_aetherParsingFile ? &g_aetherFileFns : &g_aetherTopLevelFns, name);
}

/* A function that this file imports: it stands before a builtin of its name. */
static void aetherNoteImportedFileFn(void *ctx, const char *name, const char *module) {
    (void)ctx;
    (void)module;
    if (name && *name && g_aetherParsingFile) nameListAdd(&g_aetherFileImports, name);
}

size_t aetherAstTopLevelUserFunctionCount(void) {
    return g_aetherTopLevelFns.count;
}

const char *aetherAstTopLevelUserFunctionAt(size_t i) {
    return i < g_aetherTopLevelFns.count ? g_aetherTopLevelFns.items[i] : NULL;
}

/* Has `type` a method? They are registered as "Type.method" (parseFnDecl). */
int aetherAstTypeHasMethods(const char *type) {
    size_t len = type ? strlen(type) : 0;
    for (size_t i = 0; len && i < g_aetherFnPurity.count; i++) {
        const char *name = g_aetherFnPurity.items[i].name;
        if (name && strncmp(name, type, len) == 0 && name[len] == '.') return 1;
    }
    return 0;
}

/* Methods are registered as "Type.method" (parseFnDecl). */
const char *aetherAstSoleMethodOwner(const char *method, char *buf, size_t n) {
    if (!method || !*method || !buf || n == 0 || aetherAstIsTopLevelUserFunction(method))
        return NULL;
    size_t mlen = strlen(method);
    const char *owner = NULL;
    size_t ownerLen = 0;
    for (size_t i = 0; i < g_aetherFnPurity.count; i++) {
        const char *name = g_aetherFnPurity.items[i].name;
        const char *dot = name ? strrchr(name, '.') : NULL;
        if (!dot || dot == name || strcmp(dot + 1, method) != 0 || strlen(dot + 1) != mlen)
            continue;
        size_t len = (size_t)(dot - name);
        if (owner && (len != ownerLen || strncmp(owner, name, len) != 0))
            return NULL; /* two types declare it */
        owner = name;
        ownerLen = len;
    }
    if (!owner || ownerLen + 1 > n) return NULL;
    memcpy(buf, owner, ownerLen);
    buf[ownerLen] = '\0';
    return buf;
}

void aetherAstRegisterCallSurfaceName(const AST *call, const char *surfaceName) {
    if (!call || !surfaceName || !*surfaceName) return;
    if (g_aetherCallSurfaces.count == g_aetherCallSurfaces.cap) {
        size_t newCap = g_aetherCallSurfaces.cap ? g_aetherCallSurfaces.cap * 2 : 16;
        AetherCallSurfaceEntry *grown = (AetherCallSurfaceEntry *)realloc(
            g_aetherCallSurfaces.items, newCap * sizeof(*grown));
        if (!grown) return;
        g_aetherCallSurfaces.items = grown;
        g_aetherCallSurfaces.cap = newCap;
    }
    {
        char *copy = strdup(surfaceName);
        if (!copy) return;
        g_aetherCallSurfaces.items[g_aetherCallSurfaces.count].node = call;
        g_aetherCallSurfaces.items[g_aetherCallSurfaces.count].surface = copy;
        g_aetherCallSurfaces.count++;
    }
}

const char *aetherAstCallSurfaceName(const AST *call) {
    if (!call) return NULL;
    for (size_t i = 0; i < g_aetherCallSurfaces.count; i++) {
        if (g_aetherCallSurfaces.items[i].node == call) {
            return g_aetherCallSurfaces.items[i].surface;
        }
    }
    return NULL;
}

typedef struct {
    int line;
    char *canonical;
    char *surface;
} AetherLineAliasEntry;

static PSCAL_THREAD_LOCAL struct { AetherLineAliasEntry *items; size_t count; size_t cap; } g_aetherLineAliases;

void aetherAstRegisterAliasAtLine(int line, const char *canonical, const char *surface) {
    if (line <= 0 || !canonical || !*canonical || !surface || !*surface) return;
    if (g_aetherLineAliases.count == g_aetherLineAliases.cap) {
        size_t newCap = g_aetherLineAliases.cap ? g_aetherLineAliases.cap * 2 : 16;
        AetherLineAliasEntry *grown = (AetherLineAliasEntry *)realloc(
            g_aetherLineAliases.items, newCap * sizeof(*grown));
        if (!grown) return;
        g_aetherLineAliases.items = grown;
        g_aetherLineAliases.cap = newCap;
    }
    {
        char *canonCopy = strdup(canonical);
        char *surfCopy = strdup(surface);
        if (!canonCopy || !surfCopy) {
            free(canonCopy);
            free(surfCopy);
            return;
        }
        g_aetherLineAliases.items[g_aetherLineAliases.count].line = line;
        g_aetherLineAliases.items[g_aetherLineAliases.count].canonical = canonCopy;
        g_aetherLineAliases.items[g_aetherLineAliases.count].surface = surfCopy;
        g_aetherLineAliases.count++;
    }
}

const char *aetherAstAliasSurfaceAtLine(int line, const char *canonical) {
    if (line <= 0 || !canonical) return NULL;
    for (size_t i = 0; i < g_aetherLineAliases.count; i++) {
        if (g_aetherLineAliases.items[i].line == line &&
            strcasecmp(g_aetherLineAliases.items[i].canonical, canonical) == 0) {
            return g_aetherLineAliases.items[i].surface;
        }
    }
    return NULL;
}

void aetherAstRegisterSynthesizedSubtree(const AST *node) {
    if (!node) return;
    if (aetherAstNodeIsSynthesizedSubtree(node)) return;
    if (g_aetherSynthesized.count == g_aetherSynthesized.cap) {
        size_t newCap = g_aetherSynthesized.cap ? g_aetherSynthesized.cap * 2 : 16;
        const AST **grown = (const AST **)realloc((void *)g_aetherSynthesized.items,
                                                  newCap * sizeof(*grown));
        if (!grown) return;
        g_aetherSynthesized.items = grown;
        g_aetherSynthesized.cap = newCap;
    }
    g_aetherSynthesized.items[g_aetherSynthesized.count++] = node;
}

void aetherAstRegisterExplicitTypedDecl(const AST *node) {
    if (!node) return;
    if (aetherAstDeclHasExplicitType(node)) return;
    if (g_aetherExplicitTypedDecls.count == g_aetherExplicitTypedDecls.cap) {
        size_t newCap = g_aetherExplicitTypedDecls.cap ? g_aetherExplicitTypedDecls.cap * 2 : 16;
        const AST **grown = (const AST **)realloc((void *)g_aetherExplicitTypedDecls.items,
                                                  newCap * sizeof(*grown));
        if (!grown) return;
        g_aetherExplicitTypedDecls.items = grown;
        g_aetherExplicitTypedDecls.cap = newCap;
    }
    g_aetherExplicitTypedDecls.items[g_aetherExplicitTypedDecls.count++] = node;
}

int aetherAstDeclHasExplicitType(const AST *node) {
    if (!node) return 0;
    for (size_t i = 0; i < g_aetherExplicitTypedDecls.count; i++) {
        if (g_aetherExplicitTypedDecls.items[i] == node) return 1;
    }
    return 0;
}

void aetherAstRegisterRangeBound(const AST *node) {
    if (!node) return;
    if (g_aetherRangeBounds.count == g_aetherRangeBounds.cap) {
        size_t newCap = g_aetherRangeBounds.cap ? g_aetherRangeBounds.cap * 2 : 16;
        const AST **grown = (const AST **)realloc((void *)g_aetherRangeBounds.items,
                                                  newCap * sizeof(*grown));
        if (!grown) return;
        g_aetherRangeBounds.items = grown;
        g_aetherRangeBounds.cap = newCap;
    }
    g_aetherRangeBounds.items[g_aetherRangeBounds.count++] = node;
}

int aetherAstIsRangeBound(const AST *node) {
    if (!node) return 0;
    for (size_t i = 0; i < g_aetherRangeBounds.count; i++) {
        if (g_aetherRangeBounds.items[i] == node) return 1;
    }
    return 0;
}

void aetherAstRegisterForeach(const AST *body, const AST *coll, const char *loopVar,
                              const char *collType, const char *elemType, int line) {
    if (!body || !coll) return;
    if (g_aetherForeachSites.count == g_aetherForeachSites.cap) {
        size_t newCap = g_aetherForeachSites.cap ? g_aetherForeachSites.cap * 2 : 16;
        AetherForeachSite *grown = (AetherForeachSite *)realloc(g_aetherForeachSites.items,
                                                              newCap * sizeof(*grown));
        if (!grown) return;
        g_aetherForeachSites.items = grown;
        g_aetherForeachSites.cap = newCap;
    }
    AetherForeachSite *s = &g_aetherForeachSites.items[g_aetherForeachSites.count++];
    s->body = body;
    s->coll = copyAST((AST *)coll);
    s->loopVar = loopVar ? strdup(loopVar) : NULL;
    s->collType = collType ? strdup(collType) : NULL;
    s->elemType = elemType ? strdup(elemType) : NULL;
    s->line = line;
}

const AetherForeachSite *aetherAstForeachSiteFor(const AST *body) {
    if (!body) return NULL;
    for (size_t i = 0; i < g_aetherForeachSites.count; i++) {
        if (g_aetherForeachSites.items[i].body == body) return &g_aetherForeachSites.items[i];
    }
    return NULL;
}

int aetherAstNodeIsSynthesizedSubtree(const AST *node) {
    if (!node) return 0;
    for (size_t i = 0; i < g_aetherSynthesized.count; i++) {
        if (g_aetherSynthesized.items[i] == node) return 1;
    }
    return 0;
}

void aetherAstClearSemanticRegistries(void) {
    g_aetherForeignTupleSlot = false;
    free((void *)g_aetherFxBlocks.items);
    g_aetherFxBlocks.items = NULL;
    g_aetherFxBlocks.count = 0;
    g_aetherFxBlocks.cap = 0;

    for (size_t i = 0; i < g_aetherFnPurity.count; i++) {
        free(g_aetherFnPurity.items[i].name);
        free(g_aetherFnPurity.items[i].displayName);
    }
    free(g_aetherFnPurity.items);
    g_aetherFnPurity.items = NULL;
    g_aetherFnPurity.count = 0;
    g_aetherFnPurity.cap = 0;

    nameListFree(&g_aetherTopLevelFns);
    nameListFree(&g_aetherFileFns);
    nameListFree(&g_aetherFileImports);
    g_aetherParsingFile = 0;

    for (size_t i = 0; i < g_aetherCallSurfaces.count; i++) {
        free(g_aetherCallSurfaces.items[i].surface);
    }
    free(g_aetherCallSurfaces.items);
    g_aetherCallSurfaces.items = NULL;
    g_aetherCallSurfaces.count = 0;
    g_aetherCallSurfaces.cap = 0;

    free((void *)g_aetherSynthesized.items);
    free((void *)g_aetherRangeBounds.items);
    g_aetherRangeBounds.items = NULL;
    g_aetherRangeBounds.count = 0;
    g_aetherRangeBounds.cap = 0;
    for (size_t i = 0; i < g_aetherForeachSites.count; i++) {
        AetherForeachSite *s = &g_aetherForeachSites.items[i];
        if (s->coll) freeAST(s->coll);
        free(s->loopVar);
        free(s->collType);
        free(s->elemType);
    }
    free(g_aetherForeachSites.items);
    g_aetherForeachSites.items = NULL;
    g_aetherForeachSites.count = 0;
    g_aetherForeachSites.cap = 0;
    free((void *)g_aetherExplicitTypedDecls.items);
    g_aetherExplicitTypedDecls.items = NULL;
    g_aetherExplicitTypedDecls.count = 0;
    g_aetherExplicitTypedDecls.cap = 0;
    g_aetherSynthesized.items = NULL;
    g_aetherSynthesized.count = 0;
    g_aetherSynthesized.cap = 0;

    for (size_t i = 0; i < g_aetherLineAliases.count; i++) {
        free(g_aetherLineAliases.items[i].canonical);
        free(g_aetherLineAliases.items[i].surface);
    }
    free(g_aetherLineAliases.items);
    g_aetherLineAliases.items = NULL;
    g_aetherLineAliases.count = 0;
    g_aetherLineAliases.cap = 0;
}

/* Emit a diagnostic for an AST-parser-detected error. Reuses the shared
 * diagnostics helpers (aetherInferDiagnosticCode / aetherReportGuideHelp). */
/* Each parse error reported, so a later step can tell that one it depends on
 * already failed (`let best = Player{a, b};`: the literal's error, then "cannot
 * infer the type of 'best'" with a `Real` hint). */
static int g_aetherAstErrorSerial = 0;

void reportAetherAstError(const char *path, int line, const char *kind,
                          const char *detail, const char *hint) {
    g_aetherAstErrorSerial++;
    const char *code = aetherInferDiagnosticCode(kind, detail);
    const char *label = (kind && strcmp(kind, "parser") != 0) ? kind : NULL;
    if (code) {
        if (label) {
            aetherDiagf( "%s:%d: [%s] Aether %s parser error: %s\n",
                    path ? path : "<aether>", line > 0 ? line : 1, code,
                    label, detail ? detail : "unknown parser error.");
        } else {
            aetherDiagf( "%s:%d: [%s] Aether parser error: %s\n",
                    path ? path : "<aether>", line > 0 ? line : 1, code,
                    detail ? detail : "unknown parser error.");
        }
    } else {
        if (label) {
            aetherDiagf( "%s:%d: Aether %s parser error: %s\n",
                    path ? path : "<aether>", line > 0 ? line : 1,
                    label, detail ? detail : "unknown parser error.");
        } else {
            aetherDiagf( "%s:%d: Aether parser error: %s\n",
                    path ? path : "<aether>", line > 0 ? line : 1,
                    detail ? detail : "unknown parser error.");
        }
    }
    if (hint && *hint) {
        aetherDiagf( "hint: %s\n", hint);
    }
    aetherReportGuideHelp(code);
}

/* Parse-time warning. Mirrors reportAetherAstError's formatting but never sets
 * p->hadError and never increments an error counter -- a warning must not fail
 * a build. First user: PREC-001. Note the forward-declaration pre-pass mutes
 * stderr (see below), so a warning emitted from an expression it re-parses is
 * printed once, by the authoritative pass. */
static void reportAetherAstWarning(const char *path, int line, const char *kind,
                                   const char *detail, const char *hint) {
    const char *code = aetherInferDiagnosticCode(kind, detail);
    if (code) {
        aetherDiagf("%s:%d: warning: [%s] Aether %s warning: %s\n",
                path ? path : "<aether>", line > 0 ? line : 1, code,
                kind ? kind : "parser", detail ? detail : "unknown warning.");
    } else {
        aetherDiagf("%s:%d: warning: Aether %s warning: %s\n",
                path ? path : "<aether>", line > 0 ? line : 1,
                kind ? kind : "parser", detail ? detail : "unknown warning.");
    }
    if (hint && *hint) {
        aetherDiagf("hint: %s\n", hint);
    }
    aetherReportGuideHelp(code);
}

/* Temporarily mute stderr. Returns a saved descriptor to pass to
 * aetherUnmuteStderr, or -1 if muting could not be set up (in which case
 * restoration is a no-op). Used to silence the throwaway forward-declaration
 * pre-pass: it re-parses the same top-level signatures the authoritative real
 * pass parses, so every diagnostic it could emit (SYN-001, parameter/return-type
 * syntax errors, etc.) is re-emitted with the correct line number by the real
 * pass. Without this the pre-pass prints each such diagnostic a second time. */
static int aetherMuteStderr(void) {
    fflush(stderr);
    int saved = dup(STDERR_FILENO);
    if (saved < 0) return -1;
    int devnull = open("/dev/null", O_WRONLY);
    if (devnull < 0) { close(saved); return -1; }
    if (dup2(devnull, STDERR_FILENO) < 0) { close(devnull); close(saved); return -1; }
    close(devnull);
    return saved;
}

static void aetherUnmuteStderr(int saved) {
    if (saved < 0) return;
    fflush(stderr);
    dup2(saved, STDERR_FILENO);
    close(saved);
}

/* ------------------------------------------------------------------ */
/* Binding table (the types are in ast_internal.h)                    */
/* ------------------------------------------------------------------ */

static void bindingTableInit(AetherBindingTable *t) {
    t->items = NULL; t->count = 0; t->cap = 0;
    t->scopeDepth = 0; t->scopeMark = 0;
    t->shadowed = NULL; t->shadowedCount = 0; t->shadowedCap = 0;
}

static void bindingTableFree(AetherBindingTable *t) {
    for (size_t i = 0; i < t->count; i++) {
        free(t->items[i].name);
        free(t->items[i].typeName);
    }
    free(t->items);
    t->items = NULL;
    t->count = 0;
    t->cap = 0;
    for (size_t i = 0; i < t->shadowedCount; i++) {
        free(t->shadowed[i].name);
        free(t->shadowed[i].typeName);
    }
    free(t->shadowed);
    t->shadowed = NULL;
    t->shadowedCount = 0;
    t->shadowedCap = 0;
    t->scopeDepth = 0;
    t->scopeMark = 0;
}

/* Record that pre-scope entry `name` (whose current type string ownership is
 * transferred in as `oldTypeName`) was overwritten inside the active function
 * scope, so bindingScopeLeave can restore it. On allocation failure the old
 * type is freed and the restore is silently skipped (OOM-only degradation). */
static void bindingTableSaveShadowed(AetherBindingTable *t, const char *name,
                                     char *oldTypeName) {
    if (t->shadowedCount == t->shadowedCap) {
        size_t newCap = t->shadowedCap ? t->shadowedCap * 2 : 4;
        AetherBinding *grown =
            (AetherBinding *)realloc(t->shadowed, newCap * sizeof(*grown));
        if (!grown) { free(oldTypeName); return; }
        t->shadowed = grown;
        t->shadowedCap = newCap;
    }
    char *nameDup = strdup(name);
    if (!nameDup) { free(oldTypeName); return; }
    t->shadowed[t->shadowedCount].name = nameDup;
    t->shadowed[t->shadowedCount].typeName = oldTypeName;
    t->shadowedCount++;
}

void bindingTableSet(AetherBindingTable *t, const char *name, const char *typeName) {
    if (!name || !typeName) return;
    for (size_t i = 0; i < t->count; i++) {
        if (strcmp(t->items[i].name, name) == 0) {
            char *dup = strdup(typeName);
            if (dup) {
                if (t->scopeDepth > 0 && i < t->scopeMark) {
                    /* Shadowing a global (pre-scope) entry: keep its original
                     * type for restoration when the function scope closes. */
                    bindingTableSaveShadowed(t, name, t->items[i].typeName);
                } else {
                    free(t->items[i].typeName);
                }
                t->items[i].typeName = dup;
            }
            return;
        }
    }
    if (t->count == t->cap) {
        size_t newCap = t->cap ? t->cap * 2 : 8;
        AetherBinding *items = (AetherBinding *)realloc(t->items, newCap * sizeof(*items));
        if (!items) return;
        t->items = items;
        t->cap = newCap;
    }
    t->items[t->count].name = strdup(name);
    t->items[t->count].typeName = strdup(typeName);
    if (t->items[t->count].name && t->items[t->count].typeName) t->count++;
    else { free(t->items[t->count].name); free(t->items[t->count].typeName); }
}

const char *bindingTableGet(const AetherBindingTable *t, const char *name, size_t len) {
    if (!t || !name) return NULL;
    for (size_t i = 0; i < t->count; i++) {
        if (strlen(t->items[i].name) == len && strncmp(t->items[i].name, name, len) == 0) {
            return t->items[i].typeName;
        }
    }
    return NULL;
}

/* Open a function scope: everything set from here until the matching
 * bindingScopeLeave (parameters, body lets, temps) is function-local.
 * Re-entrant as a counter so an accidental nested enter/leave pair is
 * harmless; only the outermost pair marks/truncates. */
static void bindingScopeEnter(AetherBindingTable *t) {
    if (!t) return;
    if (t->scopeDepth++ == 0) t->scopeMark = t->count;
}

/* Close a function scope: drop the function's local entries and restore any
 * shadowed pre-scope (global/imported) bindings to their original types.
 * Restoration runs in reverse save order so the value from before the scope
 * is the one that survives even if a global was overwritten repeatedly. */
static void bindingScopeLeave(AetherBindingTable *t) {
    if (!t || t->scopeDepth == 0) return;
    if (--t->scopeDepth > 0) return;
    for (size_t i = t->scopeMark; i < t->count; i++) {
        free(t->items[i].name);
        free(t->items[i].typeName);
    }
    t->count = t->scopeMark;
    while (t->shadowedCount > 0) {
        AetherBinding *s = &t->shadowed[--t->shadowedCount];
        for (size_t i = 0; i < t->count; i++) {
            if (strcmp(t->items[i].name, s->name) == 0) {
                free(t->items[i].typeName);
                t->items[i].typeName = s->typeName;
                s->typeName = NULL;
                break;
            }
        }
        free(s->name);
        free(s->typeName); /* NULL when restored; frees only if entry vanished */
    }
    t->scopeMark = 0;
}

/* ------------------------------------------------------------------ */
/* Contract + tuple support tables (types in ast_internal.h)          */
/* ------------------------------------------------------------------ */

static void tupleTableInit(AetherTupleTable *t) { t->items = NULL; t->count = 0; t->cap = 0; }

static void tupleSigFree(AetherTupleSig *s) {
    if (!s) return;
    free(s->functionName);
    for (size_t i = 0; i < s->itemCount; i++) free(s->itemTypes[i]);
    free(s->itemTypes);
    s->functionName = NULL;
    s->itemTypes = NULL;
    s->itemCount = 0;
}

static void tupleTableFree(AetherTupleTable *t) {
    if (!t) return;
    for (size_t i = 0; i < t->count; i++) tupleSigFree(&t->items[i]);
    free(t->items);
    t->items = NULL;
    t->count = 0;
    t->cap = 0;
}

/* Record (or replace) a tuple signature for `name`. itemTypes are deep-copied. */
static bool tupleTableSet(AetherTupleTable *t, const char *name, int typeId,
                          char **itemTypes, size_t itemCount) {
    if (!t || !name || !itemTypes || itemCount == 0) return false;
    AetherTupleSig *slot = NULL;
    for (size_t i = 0; i < t->count; i++) {
        if (strcmp(t->items[i].functionName, name) == 0) { slot = &t->items[i]; break; }
    }
    if (!slot) {
        if (t->count == t->cap) {
            size_t newCap = t->cap ? t->cap * 2 : 4;
            AetherTupleSig *items = (AetherTupleSig *)realloc(t->items, newCap * sizeof(*items));
            if (!items) return false;
            t->items = items;
            t->cap = newCap;
        }
        slot = &t->items[t->count];
        memset(slot, 0, sizeof(*slot));
        slot->functionName = strdup(name);
        if (!slot->functionName) return false;
        t->count++;
    } else {
        for (size_t i = 0; i < slot->itemCount; i++) free(slot->itemTypes[i]);
        free(slot->itemTypes);
        slot->itemTypes = NULL;
        slot->itemCount = 0;
    }
    slot->typeId = typeId;
    slot->itemTypes = (char **)calloc(itemCount, sizeof(char *));
    if (!slot->itemTypes) return false;
    for (size_t i = 0; i < itemCount; i++) {
        slot->itemTypes[i] = strdup(itemTypes[i] ? itemTypes[i] : "");
        if (!slot->itemTypes[i]) return false;
    }
    slot->itemCount = itemCount;
    return true;
}

const AetherTupleSig *tupleTableGet(const AetherTupleTable *t, const char *name, size_t len) {
    if (!t || !name) return NULL;
    for (size_t i = 0; i < t->count; i++) {
        if (strlen(t->items[i].functionName) == len &&
            strncmp(t->items[i].functionName, name, len) == 0) {
            return &t->items[i];
        }
    }
    return NULL;
}

/* Look up a tuple signature by its synthesized record type's id (the N in
 * "__AetherTupleN") rather than by owning-function name. Used to recover a
 * tuple's arity from a receiver's *type name* alone (e.g. a `let`-bound
 * variable's recorded binding type, or a call's recorded return type), which
 * is all `t.0`/`pair().0` field-index parsing has to work with -- neither
 * necessarily still has the original function name in scope. Every
 * registered signature has a distinct typeId (assigned once per tuple-return
 * `fn`, see nextTupleTypeId in aetherRegisterTupleGlobals), so this is a
 * simple linear scan, not a name collision hazard. */
static const AetherTupleSig *tupleTableGetByTypeId(const AetherTupleTable *t, int typeId) {
    if (!t) return NULL;
    for (size_t i = 0; i < t->count; i++) {
        if (t->items[i].typeId == typeId) return &t->items[i];
    }
    return NULL;
}

/* True if `name` is a synthesized tuple record type name ("__AetherTupleN"),
 * and if so, extracts N into *outTypeId. Mirrors the naming convention from
 * aetherTupleSyntheticTypeName (the inverse operation). */
static bool aetherParseSyntheticTupleTypeId(const char *name, int *outTypeId) {
    static const char kPrefix[] = "__AetherTuple";
    static const size_t kPrefixLen = sizeof(kPrefix) - 1;
    if (!name || strncmp(name, kPrefix, kPrefixLen) != 0) return false;
    const char *digits = name + kPrefixLen;
    if (!*digits) return false;
    for (const char *c = digits; *c; c++) {
        if (!isdigit((unsigned char)*c)) return false;
    }
    if (outTypeId) *outTypeId = atoi(digits);
    return true;
}

/* Deterministic synthetic type name for a tuple signature's record lowering,
 * e.g. "__AetherTuple3" for typeId 3. Written into a caller-supplied buffer
 * (no storage needed on AetherTupleSig -- every use site can re-derive it from
 * typeId alone). */
void aetherTupleSyntheticTypeName(char *buf, size_t bufSize, int typeId) {
    snprintf(buf, bufSize, "__AetherTuple%d", typeId);
}

/* A tuple-return function calling itself (directly or indirectly), or two
 * `par` branches calling the same tuple-returning function, used to be
 * tracked and rejected here (TUP-001 call-cycle check / PAR-003) because
 * tuple returns lowered to shared per-function globals that raced under
 * reentrancy. Tuple returns now lower to a record returned by value (see
 * buildSyntheticTupleRecordType, parseTupleReturn, parseLetTupleDestructure);
 * the VM deep-copies a record on every return (returnFromCall/pscalRecordObjCopy
 * in pscal-core), so each call -- recursive or concurrent -- gets its own
 * independent result. There is no shared state left for a call-graph tracker
 * to protect, so it was removed rather than left as dead bookkeeping.
 */

static void fieldNameListInit(AetherFieldNameList *l) { l->names = NULL; l->count = 0; l->cap = 0; }

static void fieldNameListFree(AetherFieldNameList *l) {
    if (!l) return;
    for (size_t i = 0; i < l->count; i++) free(l->names[i]);
    free(l->names);
    l->names = NULL;
    l->count = 0;
    l->cap = 0;
}

static void fieldNameListAdd(AetherFieldNameList *l, const char *name, size_t len) {
    if (!l || !name) return;
    if (l->count == l->cap) {
        size_t newCap = l->cap ? l->cap * 2 : 8;
        char **names = (char **)realloc(l->names, newCap * sizeof(char *));
        if (!names) return;
        l->names = names;
        l->cap = newCap;
    }
    char *dup = (char *)malloc(len + 1);
    if (!dup) return;
    memcpy(dup, name, len);
    dup[len] = '\0';
    l->names[l->count++] = dup;
}

static bool fieldNameListHas(const AetherFieldNameList *l, const char *name, size_t len) {
    if (!l || !name) return false;
    for (size_t i = 0; i < l->count; i++) {
        if (strlen(l->names[i]) == len && strncmp(l->names[i], name, len) == 0) return true;
    }
    return false;
}

/* Combine a fresh contract expression onto an existing one with `&&`, wrapping
 * each operand in parentheses -- byte for byte as translate.c appendContractExpr
 * (which yields `(a) && (b)` style: actually `((a) && (b))`-free combination).
 * The rewriter emits `(A) && (B)` then later wraps the whole in `!( ... )`; for
 * three it nests `((A && B)) && C` -> we reproduce its exact left-folded shape
 * `(prev) && (next)`. */
static char *appendContractExprText(char *existing, const char *expr) {
    if (!expr || !*expr) return existing;
    if (!existing) return strdup(expr);
    size_t need = strlen(existing) + strlen(expr) + 16;
    char *combined = (char *)malloc(need);
    if (!combined) return existing;
    snprintf(combined, need, "(%s) && (%s)", existing, expr);
    free(existing);
    return combined;
}

/* ------------------------------------------------------------------ */
/* Parser state (AetherParser is in ast_internal.h)                   */
/* ------------------------------------------------------------------ */

/* Raw next token straight from the rea lexer (no `..` synthesis), honoring the
 * small FIFO buffer used to queue synthesized/look-ahead tokens. */
/* The shared Rea lexer reserves about 48 words. Aether uses fewer than half
 * of them; the rest -- Rea's class, exception, module and thread syntax, and
 * its lowercase type-name words -- have no meaning in Aether, yet leaked in as
 * keyword tokens: `let join: Int` failed with a bare "expected name", a field
 * named `word` or `text` was rejected, and the operator word `mul` silently
 * meant `*`. Demote every word Aether has no use for to an ordinary
 * identifier at the token boundary, so the parser only ever sees Aether's own
 * reserved set. The foreign statement keywords (`return`, `class`, `import`,
 * ...) are still caught -- by text, at statement start
 * (aetherForeignStatementKeyword) -- so the guide's SYN-001 hints survive. */
static void aetherDemoteForeignKeyword(ReaToken *t) {
    switch (t->type) {
        case REA_TOKEN_ALIAS: case REA_TOKEN_CASE: case REA_TOKEN_CATCH:
        case REA_TOKEN_CLASS: case REA_TOKEN_DEFAULT: case REA_TOKEN_DO:
        case REA_TOKEN_EXTENDS: case REA_TOKEN_IMPORT: case REA_TOKEN_JOIN:
        case REA_TOKEN_MATCH: case REA_TOKEN_MODULE: case REA_TOKEN_RETURN:
        case REA_TOKEN_SPAWN: case REA_TOKEN_SUPER: case REA_TOKEN_SWITCH:
        case REA_TOKEN_THROW: case REA_TOKEN_TRY:
        /* Lowercase type-name words: Aether spells its types capitalized
         * (Int/Real/Text/Bool), so these are plain names in Aether source. */
        case REA_TOKEN_INT: case REA_TOKEN_INT64: case REA_TOKEN_INT32:
        case REA_TOKEN_INT16: case REA_TOKEN_INT8:
        case REA_TOKEN_UINT64: case REA_TOKEN_UINT32: case REA_TOKEN_UINT16:
        case REA_TOKEN_UINT8:
        case REA_TOKEN_FLOAT: case REA_TOKEN_FLOAT32: case REA_TOKEN_LONG_DOUBLE:
        case REA_TOKEN_CHAR: case REA_TOKEN_BYTE: case REA_TOKEN_WORD:
        case REA_TOKEN_STR: case REA_TOKEN_TEXT: case REA_TOKEN_MSTREAM:
        case REA_TOKEN_VOID: case REA_TOKEN_BOOL:
            t->type = REA_TOKEN_IDENTIFIER;
            break;
        case REA_TOKEN_STAR:
            /* `mul` lexes as `*`; Aether's multiplication is only ever `*`. */
            if (t->length == 3 && strncmp(t->start, "mul", 3) == 0) t->type = REA_TOKEN_IDENTIFIER;
            break;
        case REA_TOKEN_MYSELF:
            /* `my` is Rea's short receiver; Aether's is `self`. Keep `myself`,
             * which the lowering itself emits. */
            if (t->length == 2) t->type = REA_TOKEN_IDENTIFIER;
            break;
        default:
            break;
    }
}

/* DIV-002 (W8-14, D45): `//` is always a comment in Aether. The shared rea
 * lexer reads `//` after an expression as integer division when the rest of
 * the line looks like an expression, so `x // 2;` divided while `x // 2` with
 * no `;` was a comment, and a comma in a trailing comment flipped it. Aether
 * now skips every `//` to the end of the line, and judges a comment that
 * directly follows an expression on the same line: expression-shaped text
 * (rea's restLooksLikeExpression rule: no two adjacent bare words, no final
 * '.') starting with a digit or `(` is an error, other expression-shaped text
 * (`sum // total`) a warning. Prose (`x; // 3 items`) is never judged. */
static bool aetherSlashTextLooksLikeExpression(const char *s) {
    char first = *s;
    if (!(isalnum((unsigned char)first) || first == '_' || first == '(' || first == '-' ||
          first == '+' || first == '!' || first == '~'))
        return false;
    bool prevWasWord = false;
    char last = '\0';
    while (*s && *s != '\n') {
        char c = *s;
        if (c == ' ' || c == '\t' || c == '\r') { s++; continue; }
        if (c == ';') return true;
        /* A second `//`: prose that quotes `//` ("the // inside") is not an
         * expression; only the digit/`(` class survives it. */
        if (c == '/' && s[1] == '/') return isdigit((unsigned char)first) || first == '(';
        if (isalnum((unsigned char)c) || c == '_') {
            if (prevWasWord) return false;
            prevWasWord = true;
            while (isalnum((unsigned char)*s) || *s == '_') s++;
            last = s[-1];
            continue;
        }
        prevWasWord = false;
        last = c;
        s++;
    }
    return last != '.';
}

/* `at` is the first '/' of a comment that follows an expression tail. */
static void aetherJudgeSlashComment(AetherParser *p, const char *at, int line) {
    if (!at || p->forwardScan || p->detachedText) return;
    if (p->slashJudgedAt && at <= p->slashJudgedAt) return;
    p->slashJudgedAt = at;
    const char *text = at + 2;
    while (*text == ' ' || *text == '\t') text++;
    if (!aetherSlashTextLooksLikeExpression(text)) return;
    const char *end = text;
    while (*end && *end != '\n' && *end != ';' && end - text < 24) end++;
    while (end > text && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) end--;
    char detail[200];
    snprintf(detail, sizeof(detail),
             "`// %.*s` is a comment in Aether, not integer division.", (int)(end - text), text);
    const char *hint = "integer division is `div`: write `a div b`; end the statement with `;` "
                       "before a comment";
    if (isdigit((unsigned char)*text) || *text == '(') {
        reportAetherAstError(aetherSemanticGetSourcePath(), line, "slash-comment", detail, hint);
        p->hadError = true;
    } else {
        reportAetherAstWarning(aetherSemanticGetSourcePath(), line, "slash-comment", detail, hint);
    }
}

/* Does this raw token end an expression (so a `//` right after it on the same
 * line reads as Python floor division)? Identifiers that are Aether keywords
 * do not. */
static bool aetherRawTokenIsTail(const ReaToken *t) {
    switch (t->type) {
        case REA_TOKEN_NUMBER:
        case REA_TOKEN_RIGHT_PAREN:
        case REA_TOKEN_RIGHT_BRACKET:
            return true;
        case REA_TOKEN_IDENTIFIER: {
            static const char *const kw[] = {"let", "fn", "loop", "ret", "fx", "par", "in",
                                             "type", "use", "mod", "const", "else", "if",
                                             "and", "or", "not", "xor", "div", "mut", "var",
                                             "return", "while", "for", "break", "continue"};
            for (size_t i = 0; i < sizeof(kw) / sizeof(kw[0]); i++) {
                if (t->length == strlen(kw[i]) && strncmp(t->start, kw[i], t->length) == 0)
                    return false;
            }
            return true;
        }
        default:
            return false;
    }
}

static ReaToken aetherRawNext(AetherParser *p) {
    if (p->queueCount > 0) {
        ReaToken t = p->queue[p->queueHead];
        p->queueHead = (p->queueHead + 1) % 3;
        p->queueCount--;
        return t;
    }
    const char *src = p->lexer.source;
    size_t before = p->lexer.pos;
    int beforeLine = p->lexer.line;
    ReaToken t = reaNextToken(&p->lexer);
    while (t.type == REA_TOKEN_INT_DIV && t.length == 2 && t.start && t.start[0] == '/') {
        /* The lexer took this `//` for division: it is a comment. */
        if (p->rawPrevIsTail) aetherJudgeSlashComment(p, t.start, t.line);
        const char *nl = t.start;
        while (*nl && *nl != '\n') nl++;
        p->lexer.pos = (size_t)(nl - src);
        before = p->lexer.pos;
        beforeLine = p->lexer.line;
        p->rawPrevIsTail = false;
        t = reaNextToken(&p->lexer);
    }
    /* A `//` the lexer skipped as a comment, on the line of an expression tail. */
    if (p->rawPrevIsTail && src && t.start) {
        const char *c = src + before;
        while (c < t.start && (*c == ' ' || *c == '\t' || *c == '\r')) c++;
        if (c + 1 < t.start && c[0] == '/' && c[1] == '/') aetherJudgeSlashComment(p, c, beforeLine);
    }
    p->rawPrevIsTail = aetherRawTokenIsTail(&t);
    aetherDemoteForeignKeyword(&t);
    return t;
}

/* Append a token to the tail of the FIFO so it is returned (in order) before the
 * lexer is consulted again. */
static void aetherRawEnqueue(AetherParser *p, ReaToken t) {
    if (p->queueCount >= 3) return; /* never exceeded by the `..` logic below */
    int tail = (p->queueHead + p->queueCount) % 3;
    p->queue[tail] = t;
    p->queueCount++;
}

/* True if a NUMBER token's lexeme ends in a literal '.', i.e. the lexer folded
 * the first dot of a `..` into it (e.g. `0..5` -> NUMBER "0."). */
static bool numberFoldsTrailingDot(const ReaToken *t) {
    return t->type == REA_TOKEN_NUMBER && t->length > 0 && t->start[t->length - 1] == '.';
}

/* True if a NUMBER token's lexeme begins with a literal '.', i.e. the lexer
 * produced the high bound of a `<id>..N` range as NUMBER ".5". */
static bool numberFoldsLeadingDot(const ReaToken *t) {
    return t->type == REA_TOKEN_NUMBER && t->length > 0 && t->start[0] == '.';
}

/* True if a NUMBER token is exactly '.' followed by one or more digits and
 * nothing else (no second '.', no exponent) -- i.e. the rea lexer folded a
 * tuple field index like `t.0` into a single NUMBER(".0") token instead of
 * DOT + NUMBER("0") (there is no whitespace-independent way to tell the
 * lexer "digits after a dot on a receiver are a field index, not a real
 * literal" -- it has no lookback, see numberFoldsLeadingDot). parsePostfix
 * treats this token the same as DOT + identifier-like("N"), synthesizing a
 * `.itemN` field access. Deliberately narrower than numberFoldsLeadingDot:
 * `.0e5` or `.0.5` fall through to ordinary number-literal handling instead
 * of being misread as an index. */
static bool aetherIsTupleIndexToken(const ReaToken *t) {
    if (!t || t->type != REA_TOKEN_NUMBER || t->length < 2 || t->start[0] != '.') return false;
    for (size_t i = 1; i < t->length; i++) {
        if (!isdigit((unsigned char)t->start[i])) return false;
    }
    return true;
}

static ReaToken makeDotDot(const char *at, int line) {
    ReaToken d;
    d.type = AE_TOKEN_DOTDOT;
    d.start = at;
    d.length = 2;
    d.line = line;
    return d;
}

/* Aether tokenizer: recognize the `..` range operator the rea lexer cannot.
 *
 * The rea lexer destroys `..` in four shapes; we reconstruct a single
 * AE_TOKEN_DOTDOT token (queued so it surfaces between the trimmed bounds) so
 * the loop parser sees a clean  low  DOTDOT  high  stream:
 *   a..b : IDENT DOT DOT IDENT       -> DOTDOT replaces the two DOTs
 *   0..5 : NUMBER("0.") NUMBER(".5") -> trim trailing/leading dots, inject DOTDOT
 *   0..b : NUMBER("0.") DOT IDENT    -> trim trailing dot, inject DOTDOT
 *   a..5 : IDENT DOT NUMBER(".5")    -> trim leading dot, inject DOTDOT
 * Every other token passes through untouched. */
void aetherAdvance(AetherParser *p) {
    p->prevLine = p->current.line;
    p->prevStart = p->current.start;
    p->prevLength = p->current.length;
    ReaToken t = aetherRawNext(p);

    /* `<num>..` : current NUMBER folded a trailing '.'. */
    if (numberFoldsTrailingDot(&t)) {
        ReaToken next = aetherRawNext(p);
        if (next.type == REA_TOKEN_DOT) {                 /* 0..b */
            t.length -= 1;                                /* drop folded '.'      */
            aetherRawEnqueue(p, makeDotDot(t.start + t.length, t.line));
            p->current = t;
            return;
        }
        if (numberFoldsLeadingDot(&next)) {               /* 0..5 */
            t.length -= 1;                                /* low bound: "0"       */
            next.start += 1; next.length -= 1;            /* high bound: "5"      */
            aetherRawEnqueue(p, makeDotDot(t.start + t.length, t.line));
            aetherRawEnqueue(p, next);
            p->current = t;
            return;
        }
        aetherRawEnqueue(p, next);                        /* plain real literal   */
        p->current = t;
        return;
    }

    /* `<id>..` : current DOT is the first range dot. */
    if (t.type == REA_TOKEN_DOT) {
        ReaToken next = aetherRawNext(p);
        if (next.type == REA_TOKEN_DOT) {                 /* a..b */
            p->current = makeDotDot(t.start, t.line);
            return;
        }
        if (numberFoldsLeadingDot(&next)) {               /* a..5 */
            next.start += 1; next.length -= 1;
            aetherRawEnqueue(p, next);
            p->current = makeDotDot(t.start, t.line);
            return;
        }
        aetherRawEnqueue(p, next);                        /* plain member dot     */
        p->current = t;
        return;
    }

    p->current = t;
}

/* Initialize a parser over `source`, clearing the token FIFO and class context.
 * Does NOT prime `current` -- callers invoke aetherAdvance() once afterward. */
static void aetherParserInit(AetherParser *p, const char *source,
                             AetherBindingTable *bindings) {
    /* Every field, so a new one cannot start as whatever the stack held: the
     * sub-parser of a `@post { ... }` read an unset prevStart and crashed. */
    memset(p, 0, sizeof(*p));
    reaInitLexer(&p->lexer, source);
    p->queueHead = 0;
    p->queueCount = 0;
    p->currentFunctionType = TYPE_VOID;
    p->functionDepth = 0;
    p->hadError = false;
    p->foreignReportedAt = NULL;
    p->currentClassName = NULL;
    p->currentMethodIndex = 0;
    p->currentModuleName = NULL;
    p->bindings = bindings;
    p->funcReturns = NULL;
    p->fieldTypes = NULL;
    p->tuples = NULL;
    p->nextTupleTypeId = NULL;
    p->classFields = NULL;
    p->currentTupleSig = NULL;
    p->currentPostExpr = NULL;
    p->currentFunctionName = NULL;
    p->currentReturnTypeName = NULL;
    p->currentFunctionIsMethod = false;
    p->inMethodContract = false;
    p->forwardScan = false;
    p->lastFnWasExtension = false;
    p->rawPrevIsTail = false;
    p->slashJudgedAt = NULL;
    p->pending.preExpr = NULL;
    p->pending.postExpr = NULL;
    p->pending.isPure = 0;
    p->pending.costLine = 0;
    p->pendingAnnotCount = 0;
    p->pendingAnnotName[0] = '\0';
    p->pendingAnnotLine = 0;
    p->pendingObjLits = NULL;
    p->expectedMapType = NULL;
    p->pendingObjLitCount = 0;
    p->pendingObjLitCapacity = 0;
    p->nextObjLitId = 0;
    p->nextLoopId = 0;
    p->exprAfterOpText = NULL;
    p->exprAfterOpLen = 0;
    p->exprAfterOpAt = NULL;
    p->exprAfterOpLine = 0;
    p->stmtStartAt = NULL;
    p->detachedText = false;
    p->contractHoists = false;
    p->detachedLine = 0;
    p->nestedHost = false;
    p->inNestedFn = false;
    p->nestedFns = NULL;
    p->nestedFnCount = 0;
    p->nestedFnCap = 0;
    p->nextNestedFnId = 0;
    p->liftedDecls = NULL;
}

/* Record that the operator token `op` was just consumed, so a missing right
 * operand can name it (aetherReportMissingExpr). Keyed on the start of the
 * token after the operator, so a stale record never matches. */
void aetherNoteOperator(AetherParser *p, const ReaToken *op) {
    p->exprAfterOpText = op->start;
    p->exprAfterOpLen = (int)op->length;
    p->exprAfterOpAt = p->current.start;
    p->exprAfterOpLine = op->line;
}

/* SYN-001 for an expression that is not there: `if x == {`, `ret x + ;`,
 * `println(x + )`, `f(a, , b)`. These used to return a NULL operand with no
 * diagnostic, and callers built a NULL AST child from it, so the program ran
 * with a missing branch, a nil return or a dropped argument and exit 0.
 * Reports once (no-op when an error is already recorded) and always sets
 * hadError. `context` (e.g. "after 'ret'") overrides the operator wording. */
/* C#'s `$"{w}: {c:F2}"` at `at`, in Aether's words: the values passed one by
 * one, `{x:F2}` as `format_float(x, 2)`. On a `Console.WriteLine(` line the
 * whole call: `fx { println(w, ": ", format_float(c, 2)); }`. */
static bool aetherCsInterpHint(const char *at, char *hint, size_t n) {
    if (!at || at[0] != '$' || at[1] != '"') return false;
    const char *s = at + 2, *end = s;
    while (*end && *end != '"' && *end != '\n') {
        if (*end == '\\' && end[1]) end++;
        else if (*end == '{') {
            if (end[1] == '{') return false;
            while (*end && *end != '}' && *end != '"' && *end != '\n') end++;
            if (*end != '}') return false;
        } else if (*end == '}') return false;
        end++;
    }
    if (*end != '"') return false;
    char args[240];
    size_t k = 0;
    while (s < end) {
        const char *h = s;
        while (h < end && *h != '{') { if (*h == '\\' && h + 1 < end) h++; h++; }
        if (h > s) {
            int w = snprintf(args + k, sizeof(args) - k, "%s\"%.*s\"", k ? ", " : "", (int)(h - s), s);
            if (w < 0 || (size_t)w >= sizeof(args) - k) return false;
            k += (size_t)w;
        }
        if (h >= end) break;
        const char *v = h + 1, *ve = v;
        while (ve < end && *ve != '}') ve++;
        /* `expr:F2` / `expr,8`: the format after the last top-level `:` or `,`. */
        const char *fmt = NULL, *xe = ve;
        int depth = 0;
        for (const char *c = v; c < ve; c++) {
            if (*c == '(' || *c == '[') depth++;
            else if (*c == ')' || *c == ']') depth--;
            else if (depth == 0 && (*c == ':' || *c == ',')) { if (*c == ',') return false; fmt = c + 1; xe = c; break; }
        }
        while (v < xe && *v == ' ') v++;
        while (xe > v && xe[-1] == ' ') xe--;
        if (xe == v) return false;
        /* C#'s `values.Values.Sum()` as Ruby's `values.values.sum`, then
         * Aether's `sum(values(values))`; a field such as `kv.Key` stays. */
        char lc[160], chain[200];
        size_t ll = 0;
        bool csChain = xe - v < (int)sizeof(lc) && !isdigit((unsigned char)*v);
        for (const char *c = v; csChain && c < xe;) {
            if (*c == '.' && c + 1 < xe && isupper((unsigned char)c[1])) {
                lc[ll++] = '.';
                lc[ll++] = (char)tolower((unsigned char)c[1]);
                c += 2;
                while (c < xe && (isalnum((unsigned char)*c) || *c == '_')) lc[ll++] = *c++;
                if (c + 1 < xe && c[0] == '(' && c[1] == ')') c += 2;
            } else if (isalnum((unsigned char)*c) || *c == '_') {
                lc[ll++] = *c++;
            } else {
                csChain = false;
            }
        }
        if (csChain) {
            lc[ll] = '\0';
            if (aetherRubyChainCalls(lc, (int)ll, chain, sizeof(chain), NULL)) {
                v = chain;
                xe = chain + strlen(chain);
            }
        }
        int w;
        if (fmt) {
            if ((*fmt != 'F' && *fmt != 'f') || ve - fmt > 3) return false;
            int prec = 2;
            if (ve - fmt >= 2) {
                if (!isdigit((unsigned char)fmt[1]) || (ve - fmt == 3 && !isdigit((unsigned char)fmt[2]))) return false;
                prec = atoi(fmt + 1);
            }
            w = snprintf(args + k, sizeof(args) - k, "%sformat_float(%.*s, %d)", k ? ", " : "", (int)(xe - v), v, prec);
        } else {
            w = snprintf(args + k, sizeof(args) - k, "%s%.*s", k ? ", " : "", (int)(xe - v), v);
        }
        if (w < 0 || (size_t)w >= sizeof(args) - k) return false;
        k += (size_t)w;
        s = ve + 1;
    }
    if (!k) return false;
    /* `Console.WriteLine(` or `Console.Write(` just before, on this line. */
    const char *b = at;
    while (b > at - 40 && (b[-1] == ' ' || b[-1] == '\t')) b--;
    const char *call = NULL;
    if (b[-1] == '(') {
        if (b - 18 >= at - 60 && strncmp(b - 18, "Console.WriteLine(", 18) == 0) call = "println";
        else if (b - 14 >= at - 60 && strncmp(b - 14, "Console.Write(", 14) == 0) call = "print";
    }
    if (call) {
        bool inFx = false;
        for (const char *c = b; !inFx && c > at - 200 && c[-1] && c[-1] != '\n'; c--)
            if (c[-1] == 'f' && c[0] == 'x' && (c[1] == ' ' || c[1] == '{')) inFx = true;
        snprintf(hint, n, "Aether has no `Console` and puts no values inside a text: pass them one by one, %s%s(%s);%s",
                 inFx ? "`" : "`fx { ", call, args, inFx ? "`." : " }`.");
    } else {
        snprintf(hint, n, "Aether puts no values inside a text. To print them, pass them one by one: "
                          "`println(%s)`; to build a text, join with `+`, turning numbers into text with "
                          "`int_to_text(n)` or `format_float(r, 2)`.", args);
    }
    return true;
}

static const char *aetherParallelForHint(const char *at, const char *source);

void aetherReportMissingExpr(AetherParser *p, const char *context) {
    if (p->hadError) return;
    p->hadError = true;
    if (p->detachedText) return; /* parseExprFromText's caller reports */
    char found[48];
    if (p->current.type == REA_TOKEN_EOF || !p->current.start || p->current.length <= 0) {
        snprintf(found, sizeof(found), "end of input");
    } else {
        int n = p->current.length > 32 ? 32 : (int)p->current.length;
        snprintf(found, sizeof(found), "'%.*s'", n, p->current.start);
    }
    char msg[160];
    int line = p->current.line;
    if (context) {
        snprintf(msg, sizeof(msg), "expected an expression %s, found %s.", context, found);
    } else if (p->exprAfterOpText && p->exprAfterOpAt == p->current.start) {
        int on = p->exprAfterOpLen > 8 ? 8 : p->exprAfterOpLen;
        snprintf(msg, sizeof(msg), "expected an expression after '%.*s', found %s.",
                 on, p->exprAfterOpText, found);
        if (p->exprAfterOpLine > 0) line = p->exprAfterOpLine;
    } else {
        snprintf(msg, sizeof(msg), "expected an expression, found %s.", found);
    }
    /* An operator word where a value should start is nearly always written as a
     * call, `mod(a, b)`: the message alone did not say what the word is. */
    static const struct { const char *word; const char *hint; } kOperatorWords[] = {
        {"mod", "`mod` is an operator, not a function: write `a % b` (or `a mod b`)."},
        {"div", "`div` is an operator, not a function: write `a div b` for the integer quotient (`a / b` is a Real)."},
        {"xor", "`xor` is an operator, not a function: write `a ^ b` (or `a xor b`)."},
    };
    const char *hint = NULL;
    /* `n === 7`, `n <> 7`, `n => 7`. */
    if (p->current.start && p->exprAfterOpText && p->exprAfterOpAt == p->current.start) {
        char op0 = *p->exprAfterOpText, now = *p->current.start;
        if ((p->exprAfterOpLen == 2 && now == '=' && p->exprAfterOpText[1] == '=') && (op0 == '=' || op0 == '!'))
            hint = "write `==` or `!=`: Aether has one kind of equality.";
        else if (p->exprAfterOpLen == 1 && op0 == '<' && now == '>')
            hint = "not equal is written `!=`.";
        else if (p->exprAfterOpLen == 1 && op0 == '*' && now == '*')
            hint = "Aether has no `**`: multiply, or write `pow(x, 3.0)` for a Real.";
        else if (p->exprAfterOpLen == 1 && op0 == '=' && now == '<')
            hint = "less or equal is written `<=`.";
        /* Ruby's and Perl's `s =~ /\d+/` (a walk-ahead of a model tester's
         * habits, Ruby's). */
        else if (p->exprAfterOpLen == 1 && op0 == '=' && now == '~') {
            /* The operand before `=~`, `parts[1]`, written into the hint. */
            static PSCAL_THREAD_LOCAL char reHint[360];
            const char *oe = p->exprAfterOpText, *os = oe;
            while (os > p->lexer.source && (os[-1] == ' ' || os[-1] == '\t')) os--;
            oe = os;
            int depth = 0;
            while (os > p->lexer.source) {
                char c = os[-1];
                if (c == ']' || c == ')') depth++;
                else if (c == '[' || c == '(') { if (depth == 0) break; depth--; }
                else if (depth == 0 && !(isalnum((unsigned char)c) || c == '_' || c == '.')) break;
                os--;
            }
            int ol = (int)(oe - os);
            snprintf(msg, sizeof(msg), "`=~` is not Aether syntax.");
            /* In a test, `unless parts[1] =~ /\d+/`: the hint's one statement
             * was copied in place of the test, the `if` lost with it, and the
             * skip ran for every entry (a model tester's round 545). The test
             * is written as well. */
            const char *ls = os;
            while (ls > p->lexer.source && ls[-1] != '\n') ls--;
            while (ls < os && (*ls == ' ' || *ls == '\t' || *ls == '}')) ls++;
            int cond = 0; /* 1: a test, 2: a negated one */
            if (strncmp(ls, "unless ", 7) == 0 || strncmp(ls, "elsif !", 7) == 0) cond = 2;
            else if (strncmp(ls, "if ", 3) == 0 || strncmp(ls, "elsif ", 6) == 0 || strncmp(ls, "else if ", 8) == 0) {
                const char *q = strchr(ls, ' ');
                while (q && q < os && (*q == ' ' || *q == '(')) q++;
                cond = (q && q < os && *q == '!') ? 2 : 1;
            }
            if (cond && ol > 0 && ol < 60 && depth == 0)
                snprintf(reHint, sizeof(reHint), "Aether has no regular expressions: to check that a Text is a number, "
                         "parse it on the line before the test, `let (n, ok) = try_parse_int(%.*s);`, then test "
                         "`if %sok { ... }`; to look for a text in it, `if %scontains(%.*s, t) { ... }`.",
                         ol, os, cond == 2 ? "!" : "", cond == 2 ? "!" : "", ol, os);
            else if (ol > 0 && ol < 60 && depth == 0)
                snprintf(reHint, sizeof(reHint), "Aether has no regular expressions: to check that a Text is a number, "
                         "`let (n, ok) = try_parse_int(%.*s);`; to look for a text in it, `contains(%.*s, t)`.",
                         ol, os, ol, os);
            else
                snprintf(reHint, sizeof(reHint), "Aether has no regular expressions: to check that a Text is a number, "
                         "`let (n, ok) = try_parse_int(s);`; to look for a text in it, `contains(s, t)`.");
            hint = reHint;
        }
        /* Ruby's `n ||= 0` and `h[k] ||= []` (a walk-ahead of a model tester's
         * habits, Ruby's): "expected an expression after '||', found '='". */
        else if (p->exprAfterOpLen == 2 && now == '=' &&
                 ((op0 == '|' && p->exprAfterOpText[1] == '|') || (op0 == '&' && p->exprAfterOpText[1] == '&'))) {
            static PSCAL_THREAD_LOCAL char orHint[360];
            const char *oe = p->exprAfterOpText, *os = oe;
            while (os > p->lexer.source && (os[-1] == ' ' || os[-1] == '\t')) os--;
            oe = os;
            int depth = 0;
            while (os > p->lexer.source) {
                char c = os[-1];
                if (c == ']' || c == ')') depth++;
                else if (c == '[' || c == '(') { if (depth == 0) break; depth--; }
                else if (depth == 0 && !(isalnum((unsigned char)c) || c == '_' || c == '.')) break;
                os--;
            }
            int ol = (int)(oe - os);
            snprintf(msg, sizeof(msg), "`%c%c=` is not Aether syntax.", op0, op0);
            const char *br = ol > 0 ? memchr(os, '[', (size_t)ol) : NULL;
            const char *bType = (!br && ol > 0 && p->bindings) ? bindingTableGet(p->bindings, os, (size_t)ol) : NULL;
            if (op0 == '|' && br && br > os && oe[-1] == ']' && ol < 60 && depth == 0)
                snprintf(orHint, sizeof(orHint), "to set a map key only when it is missing, "
                         "`if !has(%.*s, %.*s) { %.*s = ...; }`.",
                         (int)(br - os), os, (int)(oe - br - 2), br + 1, ol, os);
            else if (bType && strcmp(bType, "Bool") == 0)
                snprintf(orHint, sizeof(orHint), "write `%.*s = %.*s %c%c ...;`.", ol, os, ol, os, op0, op0);
            else if (!br && !bType && op0 == '|' && ol > 0 && ol < 60 && depth == 0 &&
                     !memchr(os, '.', (size_t)ol)) {
                /* `count ||= 0` with no `let` before it: the first value it is given. */
                const char *v = p->current.start + 1, *ve;
                while (*v == ' ' || *v == '\t') v++;
                ve = v;
                const char *ty = "Type";
                if (*v == '"') {
                    ve++;
                    while (*ve && *ve != '"' && *ve != '\n') ve += (*ve == '\\' && ve[1]) ? 2 : 1;
                    if (*ve == '"') { ve++; ty = "Text"; }
                } else if (isdigit((unsigned char)*v) || (*v == '-' && isdigit((unsigned char)v[1]))) {
                    ve++;
                    bool dot = false;
                    while (isdigit((unsigned char)*ve) || (*ve == '.' && !dot && isdigit((unsigned char)ve[1]))) dot |= *ve++ == '.';
                    ty = dot ? "Real" : "Int";
                } else if (strncmp(v, "true", 4) == 0 || strncmp(v, "false", 5) == 0) {
                    ve = v + (*v == 't' ? 4 : 5);
                    ty = "Bool";
                }
                if (strcmp(ty, "Type") != 0 && ve - v < 40)
                    snprintf(orHint, sizeof(orHint), "declare it with its first value: `let %.*s: %s = %.*s;`.",
                             ol, os, ty, (int)(ve - v), v);
                else
                    snprintf(orHint, sizeof(orHint), "declare it with its first value: `let %.*s: Type = ...;`.",
                             ol, os);
            }
            else if (ol > 0 && ol < 60 && depth == 0)
                snprintf(orHint, sizeof(orHint), "an Aether binding has its value from its `let` on, so there "
                         "is nothing to fill: give it its first value there, or set it with `%.*s = ...;`.", ol, os);
            else
                snprintf(orHint, sizeof(orHint), "an Aether binding has its value from its `let` on; a map key "
                         "that may be missing is set with `if !has(m, k) { m[k] = ...; }`.");
            hint = orHint;
        }
    }
    /* `= { |name, total| ... }`: a Ruby block where a value should start (a
     * model tester's round 549, after "missing operator" on the block). */
    if (p->current.start && *p->current.start == '{') {
        const char *c = p->current.start + 1;
        while (*c == ' ' || *c == '\t') c++;
        if (*c == '|') {
            snprintf(msg, sizeof(msg), "a `{ |...| }` block is not Aether syntax.");
            hint = "there are no closures: loop over the list with `loop x in xs { ... }`, or name a function with "
                   "`fn`.";
        }
    }
    /* `{"a" = 1}`, `{"a" => 1}`, `{"a", 1}`: a map whose pairs have no `:`. */
    if (p->current.start && *p->current.start == '{') {
        const char *c = p->current.start + 1;
        while (*c == ' ' || *c == '\t' || *c == '\n' || *c == '\r') c++;
        if (*c == '"') {
            c++;
            while (*c && *c != '"' && *c != '\n') c += (*c == '\\' && c[1]) ? 2 : 1;
            if (*c == '"') c++;
            while (*c == ' ' || *c == '\t') c++;
            if (*c == '=' || *c == ',' || *c == '}')
                hint = "a map pairs a key and a value with `:`: `{\"a\": 1}`; a list is `[\"a\", \"b\"]`.";
        }
    }
    if (hint) {
        /* found above */
    } else if (p->current.start && *p->current.start == '>' && p->exprAfterOpText &&
               p->exprAfterOpAt == p->current.start && *p->exprAfterOpText == '=' &&
               aetherParallelForHint(p->current.start, p->lexer.source)) {
        snprintf(msg, sizeof(msg), "C#'s `Parallel.For` and its `=>` are not Aether syntax.");
        hint = aetherParallelForHint(p->current.start, p->lexer.source);
    }
    else if (p->current.start && *p->current.start == '>' && p->exprAfterOpText &&
        p->exprAfterOpAt == p->current.start && *p->exprAfterOpText == '=')
        hint = "Aether has no `=>`: greater or equal is `>=`, and a function is `fn name(a: Int) -> Int { ... }`.";
    else if (p->current.start && *p->current.start == '`') {
        /* `${...}` inside: a template literal (a model tester's JavaScript series). */
        const char *e = p->current.start + 1;
        while (*e && *e != '`' && *e != '\n' && !(e[0] == '$' && e[1] == '{')) e++;
        hint = (e[0] == '$' && e[1] == '{')
                   ? "a text is written in `\"` quotes, and Aether puts no values inside one: pass them one by "
                     "one, `println(\"top: \", name)`."
                   : "a text is written in `\"` quotes, on one line.";
    }
    else if (p->current.start && p->current.start[0] == '$' && p->current.start[1] == '"') {
        static PSCAL_THREAD_LOCAL char csHint[400];
        hint = aetherCsInterpHint(p->current.start, csHint, sizeof(csHint))
                   ? csHint
                   : "Aether puts no values inside a text: pass them one by one, `println(\"n = \", n)`.";
    }
    else if (p->current.start && *p->current.start == '=' && p->exprAfterOpText &&
             p->exprAfterOpAt == p->current.start && strncmp(p->exprAfterOpText, "..", 2) == 0)
        hint = "`a..b` leaves out b; to include it, write `a..b + 1`.";
    for (size_t i = 0; p->current.start && i < sizeof(kOperatorWords) / sizeof(kOperatorWords[0]); i++) {
        size_t n = strlen(kOperatorWords[i].word);
        if ((size_t)p->current.length == n && strncmp(p->current.start, kOperatorWords[i].word, n) == 0) {
            hint = kOperatorWords[i].hint;
            break;
        }
    }
    reportAetherAstError(aetherSemanticGetSourcePath(), line, "parser", msg, hint);
}

/* Queue a hoisted object-literal declaration (an i_val==1 AST_COMPOUND from
 * buildObjectInitDecl) for splice into the statement currently being parsed.
 * See the parseStatement wrapper below for where these get flushed. */
void pushPendingObjLit(AetherParser *p, AST *hoisted) {
    if (!hoisted) return;
    if (p->pendingObjLitCount == p->pendingObjLitCapacity) {
        int newCap = p->pendingObjLitCapacity ? p->pendingObjLitCapacity * 2 : 4;
        AST **grown = (AST **)realloc(p->pendingObjLits, sizeof(AST *) * (size_t)newCap);
        if (!grown) {
            freeAST(hoisted); /* can't queue it; drop rather than crash */
            return;
        }
        p->pendingObjLits = grown;
        p->pendingObjLitCapacity = newCap;
    }
    p->pendingObjLits[p->pendingObjLitCount++] = hoisted;
}

/* The hoists queued since `mark`, taken off the pending list and flattened (an
 * i_val==1 splice contributes its children, in order) into a new plain
 * AST_COMPOUND; NULL when nothing was queued after `mark`.
 *
 * A hoist runs once, ahead of the statement its expression belongs to. That is
 * right for an expression the statement evaluates exactly once, and wrong for
 * one it evaluates on every pass (a loop condition, a range loop's upper
 * bound) or only sometimes (the right of `&&`/`||`, a branch of `?:` or of an
 * if-expression, an `else if` condition): a slice there was copied once before
 * the loop, so `loop total(xs[i..n]) > 5 { i = i + 1; }` never saw `i` change,
 * and a guarded slice was copied even when its guard was false. Those callers
 * mark the pending count before parsing the sub-expression, take its hoists
 * here, and put them where the sub-expression is evaluated. */
AST *aetherTakePendingHoists(AetherParser *p, int mark) {
    if (!p || mark < 0 || p->pendingObjLitCount <= mark) return NULL;
    AST *list = newASTNode(AST_COMPOUND, NULL);
    for (int i = mark; i < p->pendingObjLitCount; i++) {
        AST *hoisted = p->pendingObjLits[i];
        p->pendingObjLits[i] = NULL;
        if (!hoisted) continue;
        if (hoisted->type == AST_COMPOUND && hoisted->i_val == 1) {
            for (int j = 0; j < hoisted->child_count; j++) {
                if (hoisted->children[j]) addChild(list, hoisted->children[j]);
                hoisted->children[j] = NULL;
            }
            hoisted->child_count = 0;
            freeAST(hoisted);
        } else {
            addChild(list, hoisted);
        }
    }
    p->pendingObjLitCount = mark;
    return list;
}

/* True if the current token's text equals `kw` exactly. Aether keywords come
 * through the Rea lexer as identifiers, so we compare the lexeme span. */
static bool tokTextIs(const ReaToken *t, const char *kw) {
    size_t klen = strlen(kw);
    return t->length == klen && strncmp(t->start, kw, klen) == 0;
}

bool isAetherKeyword(const ReaToken *t, const char *kw) {
    return t->type == REA_TOKEN_IDENTIFIER && tokTextIs(t, kw);
}

/* Aether's name positions accept exactly REA_TOKEN_IDENTIFIER. The shared Rea
 * lexer's foreign keywords (`join`, `match`, `class`, ...) and its lowercase
 * type-name words (`int`, `text`, `word`, ...) are demoted to plain
 * identifiers before the parser sees them (aetherDemoteForeignKeyword), so a
 * field named `word`, a local named `match` or a parameter named `text` is
 * just a name. Kept as a predicate so every name position reads the same. */
bool aetherTokenIsIdentifierLike(const ReaToken *t) {
    return t && t->type == REA_TOKEN_IDENTIFIER;
}

/* Aether keywords that reach the parser as identifiers (the Rea lexer does not
 * know them). A member or function named after one would parse, then shadow
 * the statement keyword inside every method body, so member-name positions
 * reject them with a reserved-word diagnostic. `in` and `step` are keywords
 * only inside a loop header and stay usable as ordinary names. */
static bool aetherIsAetherTextKeyword(const ReaToken *t) {
    static const char *const kws[] = {
        "fn", "let", "ret", "loop", "fx", "par", "self", "use", "and", "or", "not"
    };
    if (!t || t->type != REA_TOKEN_IDENTIFIER) return false;
    for (size_t i = 0; i < sizeof(kws) / sizeof(kws[0]); i++) {
        if (tokTextIs(t, kws[i])) return true;
    }
    return false;
}

/* Classify a token that turned up where an Aether *member name* (a `type` field
 * or a `fn` name) was expected but is a reserved word -- so the diagnostic can
 * name the collision instead of a bare "unexpected token" / "expected function
 * name". Returns a short human category, or NULL when the token is an ordinary
 * identifier (or punctuation / a literal / EOF) and the caller should keep its
 * generic message. Since the foreign-keyword demotion, the only reserved words
 * left are Aether's own: the keyword tokens the lexer shares with Aether
 * (new/for/if/while/...), Aether's text-level keywords (fn/let/ret/loop/...)
 * and the operator words div/mod/xor. */
static const char *aetherReservedWordCategory(const ReaToken *t) {
    if (!t || t->length == 0 || !t->start) return NULL;
    unsigned char c0 = (unsigned char)t->start[0];
    if (!(isalpha(c0) || c0 == '_')) return NULL; /* only word-shaped lexemes collide */
    switch (t->type) {
        case REA_TOKEN_IDENTIFIER:
            return aetherIsAetherTextKeyword(t) ? "reserved keyword" : NULL;
        /* word forms of arithmetic operators: div, mod(%), xor */
        case REA_TOKEN_INT_DIV: case REA_TOKEN_PERCENT: case REA_TOKEN_XOR:
            return "reserved operator word";
        default:
            return "reserved keyword";
    }
}

/* C#'s `Parallel.For(lo, hi, i => work(i));` on the line of the `=>` at `at`:
 * the par loop (D118) in the line's own words, `par i in lo..hi { work(i); }`,
 * or NULL. */
static const char *aetherParallelForHint(const char *at, const char *source) {
    static PSCAL_THREAD_LOCAL char out[360];
    if (!at || !source) return NULL;
    const char *ls = at;
    while (ls > source && ls[-1] != '\n') ls--;
    const char *le = at;
    while (*le && *le != '\n') le++;
    const char *pf = NULL;
    for (const char *q = ls; q + 13 <= at; q++)
        if (strncmp(q, "Parallel.For(", 13) == 0) { pf = q; break; }
    if (!pf) return NULL;
    const char *a = pf + 13;
    const char *c1 = a;
    int d = 0;
    while (c1 < at && !(*c1 == ',' && d == 0)) { if (*c1 == '(') d++; else if (*c1 == ')') d--; c1++; }
    if (c1 >= at) return NULL;
    const char *b = c1 + 1;
    const char *c2 = b;
    d = 0;
    while (c2 < at && !(*c2 == ',' && d == 0)) { if (*c2 == '(') d++; else if (*c2 == ')') d--; c2++; }
    if (c2 >= at) return NULL;
    /* the loop variable: `i`, or `(i)`, before the `=>` */
    const char *v = c2 + 1, *ve = at - 1; /* at is the '>' of `=>` */
    while (v < ve && (*v == ' ' || *v == '\t' || *v == '(')) v++;
    while (ve > v && (ve[-1] == ' ' || ve[-1] == '\t' || ve[-1] == ')')) ve--;
    while (a < c1 && (*a == ' ' || *a == '\t')) a++;
    const char *ae = c1;
    while (ae > a && (ae[-1] == ' ' || ae[-1] == '\t')) ae--;
    while (b < c2 && (*b == ' ' || *b == '\t')) b++;
    const char *be = c2;
    while (be > b && (be[-1] == ' ' || be[-1] == '\t')) be--;
    int vl = (int)(ve - v), al = (int)(ae - a), bl = (int)(be - b);
    if (vl <= 0 || vl > 30 || al <= 0 || al > 40 || bl <= 0 || bl > 40) return NULL;
    for (const char *q = v; q < ve; q++)
        if (!isalnum((unsigned char)*q) && *q != '_') return NULL;
    /* the body: a call up to the `)` that closes Parallel.For, when one line holds it */
    const char *body = at + 1;
    while (*body == ' ' || *body == '\t') body++;
    const char *bodyEnd = le;
    while (bodyEnd > body && (bodyEnd[-1] == ' ' || bodyEnd[-1] == '\t' || bodyEnd[-1] == '\r')) bodyEnd--;
    if (bodyEnd > body && bodyEnd[-1] == ';') bodyEnd--;
    if (bodyEnd > body && bodyEnd[-1] == ')') bodyEnd--;
    int bodyLen = (int)(bodyEnd - body);
    bool simple = bodyLen > 0 && bodyLen < 80 && *body != '{' && memchr(body, '{', (size_t)bodyLen) == NULL;
    if (simple)
        snprintf(out, sizeof(out),
                 "Aether's parallel loop is `par %.*s in %.*s..%.*s { %.*s; }`: one worker per core runs the "
                 "calls for its share of the indexes; its body holds calls only.",
                 vl, v, al, a, bl, b, bodyLen, body);
    else
        snprintf(out, sizeof(out),
                 "Aether's parallel loop is `par %.*s in %.*s..%.*s { work(%.*s); }`: one worker per core runs "
                 "the calls for its share of the indexes; its body holds calls only, so put the lambda's "
                 "statements in a `fn`.",
                 vl, v, al, a, bl, b, vl, v);
    return out;
}

/* A line holding only `{` right under a line that already ends with `{` (C#'s
 * brace under a head Aether wants it on, round 586): writes the note into
 * `hint` and returns true, or leaves `hint` alone. */
static bool aetherDoubledBraceNote(const char *source, char *hint, size_t n) {
    if (!source || !hint || n == 0) return false;
    int ln = 1, headLine = 0;
    bool headOpen = false;
    for (const char *ls = source; *ls; ln++) {
        const char *le = ls;
        while (*le && *le != '\n') le++;
        const char *a = ls, *b = le;
        while (a < b && (*a == ' ' || *a == '\t')) a++;
        while (b > a && (b[-1] == ' ' || b[-1] == '\t' || b[-1] == '\r')) b--;
        if (b > a && !(a[0] == '/' && a + 1 < b && a[1] == '/')) {
            if (headOpen && b - a == 1 && *a == '{') {
                snprintf(hint, n, "line %d's `{` opens a second block right under line %d, "
                         "which already ends with `{`: leave one of the two out.", ln, headLine);
                return true;
            }
            headOpen = b - a > 1 && b[-1] == '{';
            headLine = ln;
        }
        ls = *le ? le + 1 : le;
    }
    return false;
}

/* Emit a diagnostic that names a reserved-word/member-name collision -- the
 * broadest gap generative model testing found (a field or method named after a
 * reserved word or operator word, e.g. `word`, `mul`, `new`). `member` is
 * "field", "method", or "function". Returns true if `t` was a reserved word and
 * a naming diagnostic was printed; false if the token is not a reserved word and
 * the caller should fall back to its generic parse error. */
static bool reportReservedMemberName(const ReaToken *t, const char *member) {
    const char *cat = aetherReservedWordCategory(t);
    if (!cat) return false;

    char name[64];
    size_t n = (size_t)t->length;
    if (n >= sizeof(name)) n = sizeof(name) - 1;
    memcpy(name, t->start, n);
    name[n] = '\0';

    char detail[256];
    char hint[320];
    if (t->type == REA_TOKEN_NEW) {
        /* `new` is the object allocator; point at the (missing) constructor idiom. */
        snprintf(detail, sizeof(detail),
                 "'%s' is a reserved keyword (the object allocator) and cannot be used "
                 "as a %s name.", name, member);
        snprintf(hint, sizeof(hint),
                 "Aether has no constructor methods -- allocate with `new T()` then set "
                 "fields, or write a top-level factory `fn` with a non-reserved name.");
    } else {
        snprintf(detail, sizeof(detail),
                 "'%s' is a %s and cannot be used as a %s name.", name, cat, member);
        snprintf(hint, sizeof(hint),
                 "rename it (e.g. `%sValue`); Aether keywords (new/for/if/loop/ret/...) "
                 "and operator words (div/mod/xor/and/or/not) are not valid names here.", name);
    }
    reportAetherAstError(aetherSemanticGetSourcePath(), t->line, "declaration", detail, hint);
    return true;
}

/* Map an Aether stdlib builtin name to its canonical Rea/pscal builtin (the
 * table began as a port of the retired rewriter's appendAetherBuiltinAlias()).
 * Returns the canonical name, or `name` unchanged if there is no alias
 * (e.g. println -> writeln -> AST_WRITELN). */
static const char *aliasBuiltinName(const char *name) {
    static const struct { const char *from; const char *to; } aliases[] = {
        { "task_spawn",      "thread_spawn_named" },
        { "task_queue",      "thread_pool_submit" },
        { "task_set_name",   "thread_set_name" },
        { "task_pause",      "thread_pause" },
        { "task_resume",     "thread_resume" },
        { "task_cancel",     "thread_cancel" },
        { "task_lookup",     "thread_lookup" },
        { "task_wait",       "WaitForThread" },
        { "task_status",     "thread_get_status" },
        { "task_result",     "thread_get_result" },
        { "task_stats",      "thread_stats" },
        { "task_stats_json", "ThreadStatsJson" },
        { "ai_chat",         "openaichatcompletions" },
        { "builtins_json",   "aetherbuiltinsjson" },
        { "builtin_info",    "aetherbuiltininfo" },
        { "println",         "writeln" },
        { "int_to_text",     "IntToStr" },
        { "sleep",           "delay" },
        { "print",           "write" },
        { "string_len",      "length" },
        { "len",             "length" },
        /* `exit(n)` ends the program with status n. Unaliased it is pscal's
         * Exit(value), which returns n from the enclosing function and lets
         * the program carry on (exit 0). */
        { "exit",            "halt" },
        /* The modern surface (D56, D60, D61, D66): snake_case names over the
         * engine's existing builtins. The engine spellings themselves are
         * removed from Aether (ast_stdlib.c). `upcase`/`toupper` (D21) are
         * whole-string now: they changed only the first character. */
        { "file_exists",         "fileexists" },
        /* D72: every builtin name is snake_case; the run-together engine
         * spellings are removed from Aether (ast_stdlib.c). */
        { "format_float", "formatfloat" },
        { "get_current_dir", "getcurrentdir" },
        { "get_env", "getenv" },
        { "get_env_int", "getenvint" },
        { "real_to_text", "realtostr" },
        { "dns_lookup", "dnslookup" },
        { "http_session", "httpsession" },
        { "http_close", "httpclose" },
        { "http_set_header", "httpsetheader" },
        { "http_request", "httprequest" },
        { "http_await", "httpawait" },
        { "http_cancel", "httpcancel" },
        { "http_clear_headers", "httpclearheaders" },
        { "http_error_code", "httperrorcode" },
        { "http_get_async_progress", "httpgetasyncprogress" },
        { "http_get_async_total", "httpgetasynctotal" },
        { "http_get_header", "httpgetheader" },
        { "http_get_last_headers", "httpgetlastheaders" },
        { "http_is_done", "httpisdone" },
        { "http_last_error", "httplasterror" },
        { "http_request_async", "httprequestasync" },
        { "http_request_async_to_file", "httprequestasynctofile" },
        { "http_request_to_file", "httprequesttofile" },
        { "http_set_option", "httpsetoption" },
        { "http_try_await", "httptryawait" },
        { "socket_create", "socketcreate" },
        { "socket_connect", "socketconnect" },
        { "socket_bind", "socketbind" },
        { "socket_bind_addr", "socketbindaddr" },
        { "socket_listen", "socketlisten" },
        { "socket_accept", "socketaccept" },
        { "socket_send", "socketsend" },
        { "socket_receive", "socketreceive" },
        { "socket_close", "socketclose" },
        { "socket_peer_addr", "socketpeeraddr" },
        { "socket_last_error", "socketlasterror" },
        { "socket_set_blocking", "socketsetblocking" },
        { "socket_poll", "socketpoll" },
        { "sqlite_open", "sqliteopen" },
        { "sqlite_close", "sqliteclose" },
        { "sqlite_exec", "sqliteexec" },
        { "sqlite_prepare", "sqliteprepare" },
        { "sqlite_step", "sqlitestep" },
        { "sqlite_finalize", "sqlitefinalize" },
        { "sqlite_reset", "sqlitereset" },
        { "sqlite_clear_bindings", "sqliteclearbindings" },
        { "sqlite_bind_int", "sqlitebindint" },
        { "sqlite_bind_double", "sqlitebinddouble" },
        { "sqlite_bind_text", "sqlitebindtext" },
        { "sqlite_bind_null", "sqlitebindnull" },
        { "sqlite_column_count", "sqlitecolumncount" },
        { "sqlite_column_type", "sqlitecolumntype" },
        { "sqlite_column_name", "sqlitecolumnname" },
        { "sqlite_column_int", "sqlitecolumnint" },
        { "sqlite_column_double", "sqlitecolumndouble" },
        { "sqlite_column_text", "sqlitecolumntext" },
        { "sqlite_changes", "sqlitechanges" },
        { "sqlite_last_insert_rowid", "sqlitelastinsertrowid" },
        { "sqlite_errmsg", "sqliteerrmsg" },
        { "mstream_new",         "mstreamcreate" },
        { "mstream_from_text",   "mstreamfromstring" },
        { "mstream_text",        "mstreambuffer" },
        { "mstream_write_byte",  "mstreamappendbyte" },
        { "mstream_save",        "mstreamsavetofile" },
        { "mstream_free",        "mstreamfree" },
        /* D118: the Carbon model's 1.2 list (pscal-core ext_builtins/strings/stdlib.c) */
        { "mstream_byte_at",     "aether_mstream_byte_at" },
        { "mstream_bytes",       "aether_mstream_bytes" },
        { "mstream_write_bytes", "aether_mstream_write_bytes" },
        { "try_mstream_save",    "aether_try_mstream_save" },
        { "json_escape",         "aether_json_escape" },
        { "toon_encode",         "aether_toon_encode" },
        { "try_write_file",      "aether_try_write_file" },
        { "try_append_file",     "aether_try_append_file" },
        { "binary_search",       "aether_binary_search" },
        { "lower_bound",         "aether_lower_bound" },
        { "unique",              "aether_unique" },
        { "upcase",              "aether_upper" },
        { "toupper",             "aether_upper" },
        /* The helpers of pscal-core ext_builtins/strings/stdlib.c, registered
         * under Aether-private engine names so no other front end sees them. */
        { "upper", "aether_upper" },
        { "lower", "aether_lower" },
        { "replace", "aether_replace" },
        { "starts_with", "aether_starts_with" },
        { "ends_with", "aether_ends_with" },
        { "repeat", "aether_repeat" },
        { "join", "aether_join" },
        /* D67: ASCII character classes, true when the Text is non-empty and
         * every character is in the class (`is_digit(s[i])`, `is_digit("42")`). */
        { "is_digit", "aether_is_digit" },
        { "is_alpha", "aether_is_alpha" },
        { "is_alnum", "aether_is_alnum" },
        { "is_space", "aether_is_space" },
        { "is_upper", "aether_is_upper" },
        { "is_lower", "aether_is_lower" },
        { "contains", "aether_contains" },
        { "index_of", "aether_index_of" },
        { "count", "aether_count" },
        { "same", "aether_same" },
        { "reversed", "aether_reversed" },
        { "sum", "aether_sum" },
        { "min_of", "aether_min_of" },
        { "max_of", "aether_max_of" },
        { "sorted", "aether_sorted" },
        { "sorted_desc", "aether_sorted_desc" },
        { "sorted_by", "aether_sorted_by" },
        { "sorted_by_desc", "aether_sorted_by_desc" },
        { "round_to", "aether_round_to" },
        { "read_file", "aether_read_file" },
        { "read_lines", "aether_read_lines" },
        { "write_file", "aether_write_file" },
        { "append_file", "aether_append_file" },
        { "delete_file", "aether_delete_file" },
        { "rename_file", "aether_rename_file" },
        { "args", "aether_args" },
        { "clock_ms", "aether_clock_ms" },
        { "now_text", "aether_now_text" },
        /* D66: the surface verb is write; the engine-private name keeps
         * "append" so a build of either age pairs with the other engine. */
        { "mstream_write_text", "aether_mstream_append_text" },
        { "mstream_length", "aether_mstream_length" },
        { "mstream_load", "aether_mstream_load" },
        { "read_line", "aether_read_line" },
        { "read_all_stdin", "aether_read_all_stdin" },
        /* D68: the map functions. `length(m)` stays `length` here and is
         * retargeted by argument type (aetherLowerStdlibCall). */
        { "has", "aether_map_has" },
        { "get", "aether_map_get_or" },
        { "remove", "aether_map_remove" },
        { "keys", "aether_map_keys" },
        { "values", "aether_map_values" },
    };
    if (!name) return name;
    for (size_t i = 0; i < sizeof(aliases) / sizeof(aliases[0]); i++) {
        if (strcmp(name, aliases[i].from) == 0) {
            return aliases[i].to;
        }
    }
    return name;
}

/* The alias table above for builtin names that arrive at run time, as data
 * (task_spawn targets, has_builtin): the engine name, or NULL for a name with
 * no alias. Registered with the engine by aetherInstallFrontendHooks. */
const char *aetherRuntimeBuiltinAlias(const char *name) {
    const char *canonical = aliasBuiltinName(name);
    return (canonical && canonical != name && strcmp(canonical, name) != 0) ? canonical : NULL;
}

/* Copy the current token's lexeme into a freshly allocated pscal identifier
 * Token (mirrors rea copyCurrentTokenAsIdentifier). */

static Token *currentAsIdentifier(AetherParser *p) {
    size_t len = (size_t)p->current.length;
    char *lex = (char *)malloc(len + 1);
    if (!lex) return NULL;
    memcpy(lex, p->current.start, len);
    lex[len] = '\0';
    /* W4-12: names starting with `__` belong to the compiler's temps
     * (`__aether_slice_0`, `__aether_tupdest_3`, ...), which user code could
     * otherwise read and overwrite. Synthesized contract text is parsed
     * detached and is exempt; `fn __init__` keeps its own constructor
     * diagnostic (W4-10). */
    if (len >= 2 && lex[0] == '_' && lex[1] == '_' && strcmp(lex, "__init__") != 0 &&
        !p->detachedText && !p->forwardScan && !p->hadError) {
        char detail[160];
        snprintf(detail, sizeof(detail),
                 "'%.64s' starts with `__`, which is reserved for compiler-generated names.",
                 lex);
        reportAetherAstErrorWithCode(p->current.line, "NAME-001", detail,
                                     "drop the leading underscores, for example `tmp` or `_tmp`.");
        p->hadError = true;
    }
    Token *tok = newToken(TOKEN_IDENTIFIER, lex, p->current.line, 0);
    free(lex);
    return tok;
}

/* ------------------------------------------------------------------ */
/* Type-name mapping                                                   */
/* ------------------------------------------------------------------ */

/* Map an Aether type name (the lexeme span) to the Rea keyword-name the
 * rewriter would emit, plus the resulting VarType. Returns false if the name
 * is not a known builtin Aether type. This reproduces translate.c mapTypeName()
 * followed by rea mapType(), which is the output contract: the type node
 * token value and var_type must equal what the rewriter+parseRea produce. */
bool mapAetherType(const char *name, size_t len,
                   const char **outReaName, VarType *outType) {
    struct { const char *aether; const char *rea; VarType vt; } table[] = {
        { "Int",     "int",   TYPE_INT64 },
        { "Real",    "float", TYPE_DOUBLE },
        { "Text",    "str",   TYPE_UNICODE_STRING },
        { "Bool",    "bool",  TYPE_BOOLEAN },
        /* Accepted alternate spellings for the two scalars whose canonical
         * Aether name differs from what most languages call them. A model
         * writing without the guide in its prompt reaches for `Float` and
         * `String` constantly; both lower identically to Real/Text, so the
         * choice is between accepting them and spending a repair round on a
         * name that costs nothing to support. Kept adjacent to the canonical
         * rows so the two never drift apart. TYPE-002 catches the spellings
         * that are NOT accepted (`Double`, `Integer`, `Boolean`, ...) and
         * names the canonical type in the diagnostic. */
        { "Float",   "float", TYPE_DOUBLE },
        { "String",  "str",   TYPE_UNICODE_STRING },
        { "Void",    "void",  TYPE_VOID },
        /* TOON surface types lower exactly as translate.c mapTypeName: the TOON
         * literal is a string; doc/node handles are opaque integer handles. The
         * TOON handle/scalar *type* discipline is enforced by semantic.c on the
         * source text, so here we only need the codegen-compatible lowering. */
        { "TOON",    "str",   TYPE_UNICODE_STRING },
        { "ToonDoc", "int",   TYPE_INT64 },
        { "ToonNode","int",   TYPE_INT64 },
        /* Memory-stream handle (HTTP response bodies, SocketReceive, mstream*
         * builtins). Unlike the TOON handles this is NOT an integer in the VM:
         * it lowers to rea's `mstream` keyword / TYPE_MEMORYSTREAM so the
         * backend assigns the real MEMORY_STREAM value. */
        { "MStream", "mstream", TYPE_MEMORYSTREAM },
        /* No `File`: the Pascal file-handle sequence is not Aether (D55);
         * semantic.c's TYPE-002 names read_file/write_file. */
    };
    for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
        size_t alen = strlen(table[i].aether);
        if (len == alen && strncmp(name, table[i].aether, alen) == 0) {
            *outReaName = table[i].rea;
            *outType = table[i].vt;
            return true;
        }
    }
    return false;
}

/* Release a node returned by lookupType, iff it is ours to release.
 *
 * lookupType is `rea_lookupType` here (FRONTEND_REA aliases it via
 * common/frontend_symbol_aliases.h), and that function has SPLIT OWNERSHIP:
 *   - a type-table hit returns the registry's own AST -- BORROWED. Freeing it
 *     would leave `TypeEntry.typeAST` dangling for every later lookup and for
 *     the table's teardown.
 *   - a miss on a builtin rea type name (int64, char, str, word, ... matched
 *     case-insensitively) fabricates a transient token-less AST_VARIABLE --
 *     OWNED by us, and leaked if we do not free it.
 *
 * The discriminator must therefore test BOTH the absent token and the node
 * type. "No token" alone is not sufficient in Aether: rea builds its record
 * entries as newASTNode(AST_RECORD_TYPE, classNameTok) specifically so its
 * table entries are token-bearing (see rea parser.c parseClassDecl), but
 * Aether registers its record types token-less -- both the user `type` path
 * and the synthetic tuple records. A `!token`-only check therefore matches
 * exactly Aether's own class/tuple entries and tries to free the live table
 * node.
 *
 * This discriminator is load-bearing, not merely tidy. It used to be that a
 * misfire here was inert: `freeAST` bailed out on isNodeInTypeTable() before
 * releasing anything, so the worst case was a poisoned `freed` flag. That is no
 * longer true. pscal-core's freeTypeTableASTNodes() now unlinks each entry
 * before freeing it, so type-table nodes are genuinely released at teardown --
 * which means a stray free of a live table entry is a real double-free/UAF, not
 * a no-op. Keep the type check. Mirrors the idiom in rea's parseVarDecl /
 * reaRefResolvesToClass. */
void releaseTransientTypeNode(AST *resolved) {
    if (resolved && !resolved->token && resolved->type == AST_VARIABLE) {
        freeAST(resolved);
    }
}

/* For semantic.c's TYPE-002 check: is `name` one of Aether's own builtin type
 * spellings (Int/Real/Text/Bool/Void, the accepted Float/String aliases, the
 * opaque handle types)? Case-sensitive, exactly like a declaration. */
int aetherAstIsBuiltinTypeName(const char *name) {
    const char *reaName = NULL;
    VarType vt = TYPE_VOID;
    return name && mapAetherType(name, strlen(name), &reaName, &vt);
}

/* Build the type node for a value-bearing type (non-Void), mirroring how rea's
 * parseVarDecl builds the type node:
 *   - builtin keyword type -> AST_TYPE_IDENTIFIER with the mapped VarType.
 *   - user type that resolves (via lookupType) to a record/class -> a POINTER:
 *     AST_POINTER_TYPE -> AST_TYPE_REFERENCE(TYPE_RECORD), var_type POINTER
 *     (object variables are pointers; this is what makes `c.method()` type-check
 *     and matches the rewriter's `Counter c = ...;` lowering byte for byte).
 *   - otherwise an AST_TYPE_REFERENCE with TYPE_UNKNOWN. */
AST *buildTypeNode(const char *name, size_t len, int line, VarType *outType) {
    const char *reaName = NULL;
    VarType vt = TYPE_VOID;
    if (mapAetherType(name, len, &reaName, &vt)) {
        Token *tok = newToken(TOKEN_IDENTIFIER, reaName, line, 0);
        AST *node = newASTNode(AST_TYPE_IDENTIFIER, tok);
        setTypeAST(node, vt);
        *outType = vt;
        return node;
    }
    char *lex = (char *)malloc(len + 1);
    if (!lex) return NULL;
    memcpy(lex, name, len);
    lex[len] = '\0';

    /* Resolve user-defined types: a record/class becomes a pointer. */
    AST *resolved = lookupType(lex);
    bool treatAsPointer = false;
    if (resolved) {
        if (resolved->type == AST_RECORD_TYPE ||
            resolved->var_type == TYPE_RECORD ||
            resolved->var_type == TYPE_POINTER) {
            treatAsPointer = true;
        }
        releaseTransientTypeNode(resolved);
    }

    Token *tok = newToken(TOKEN_IDENTIFIER, lex, line, 0);
    free(lex);
    if (treatAsPointer) {
        AST *refNode = newASTNode(AST_TYPE_REFERENCE, tok);
        setTypeAST(refNode, TYPE_RECORD);
        AST *ptrNode = newASTNode(AST_POINTER_TYPE, NULL);
        setTypeAST(ptrNode, TYPE_POINTER);
        setRight(ptrNode, refNode);
        *outType = TYPE_POINTER;
        return ptrNode;
    }
    AST *node = newASTNode(AST_TYPE_REFERENCE, tok);
    setTypeAST(node, TYPE_UNKNOWN);
    *outType = TYPE_UNKNOWN;
    return node;
}

/* Like buildTypeNode, but for an Aether type *name* that may carry trailing
 * `[]` array-suffix markers (e.g. "Int[]", the binding-table convention
 * parseTypeWithArraySuffix produces for an explicit `: Int[]` annotation --
 * see its comment). buildTypeNode itself has no notion of this suffix; called
 * directly on a name like "Int[]" it does a literal (and failing) `lookupType
 * ("Int[]")`, surfacing as "identifier 'Int[]' not in scope" -- the bug this
 * function exists to close. Strips one trailing "[]" at a time, recursing on
 * the base name and wrapping each level in an AST_ARRAY_TYPE, exactly the way
 * parseTypeWithArraySuffix wraps each `[` it consumes from the token stream.
 * This is the path `let`'s *inferred*-type case needs: inferLetTypeName can
 * only hand back a type *name* string (there's no token stream to walk for an
 * inferred type), so the explicit path's incremental token-stream wrapping
 * doesn't apply -- this reconstructs the same AST shape from the name alone. */
AST *buildTypeNodeFromName(const char *name, size_t len, int line, VarType *outType) {
    if (len >= 2 && name[len - 2] == '[' && name[len - 1] == ']') {
        AST *baseNode = buildTypeNodeFromName(name, len - 2, line, outType);
        if (!baseNode) return NULL;
        AST *arrType = newASTNode(AST_ARRAY_TYPE, NULL);
        setTypeAST(arrType, TYPE_ARRAY);
        setRight(arrType, baseNode);
        *outType = TYPE_ARRAY;
        return arrType;
    }
    /* `Map[Text, T]` (D68). */
    if (len > 5 && strncmp(name, "Map[", 4) == 0 && name[len - 1] == ']') {
        AST *mapNode = aetherBuildMapTypeNodeFromName(name, len, line, outType);
        if (mapNode) return mapNode;
    }
    return buildTypeNode(name, len, line, outType);
}

/* Parse a type-name token plus any trailing `[]` array suffixes, mirroring how
 * rea's parseVarDecl builds an open array type: each `[]` wraps the base type in
 * an AST_ARRAY_TYPE (var_type TYPE_ARRAY, right = base, no AST_SUBRANGE children
 * for the open dimension, exactly as rea parseArrayType does with allowOpen).
 * The current token must be the (already-current) base type name; on return the
 * lexer is positioned just past the last `]`. *outType is the resulting VarType
 * (TYPE_ARRAY when any suffix was seen). If `outAetherName` is non-NULL it is set
 * to a malloc'd Aether type-name string with `[]` appended per dimension (e.g.
 * "Int[]"), matching the rewriter's binding-table convention so `.len`/array
 * inference resolve. Returns NULL on allocation failure. */
static AST *parseTypeWithArraySuffix(AetherParser *p, VarType *outType,
                                     char **outAetherName);
static bool aetherRejectForeignListType(AetherParser *p);
static const char *aetherIfBodyHint(AetherParser *p);
static bool aetherRejectFunctionTypeHere(AetherParser *p, const char *what);

/* A rewind point for a speculative look ahead (D68's `{` and `in`). */
typedef struct {
    ReaToken current;
    ReaToken queue[3];
    int queueHead, queueCount;
    ReaLexer lexer;
    int prevLine;
    const char *prevStart;
    int prevLength;
    bool rawPrevIsTail;
} AetherParseMark;

static AetherParseMark aetherMarkSave(const AetherParser *p) {
    AetherParseMark m;
    m.current = p->current;
    m.queue[0] = p->queue[0]; m.queue[1] = p->queue[1]; m.queue[2] = p->queue[2];
    m.queueHead = p->queueHead;
    m.queueCount = p->queueCount;
    m.lexer = p->lexer;
    m.prevLine = p->prevLine;
    m.prevStart = p->prevStart;
    m.prevLength = p->prevLength;
    m.rawPrevIsTail = p->rawPrevIsTail;
    return m;
}

static void aetherMarkRestore(AetherParser *p, const AetherParseMark *m) {
    p->current = m->current;
    p->queue[0] = m->queue[0]; p->queue[1] = m->queue[1]; p->queue[2] = m->queue[2];
    p->queueHead = m->queueHead;
    p->queueCount = m->queueCount;
    p->lexer = m->lexer;
    p->prevLine = m->prevLine;
    p->prevStart = m->prevStart;
    p->prevLength = m->prevLength;
    p->rawPrevIsTail = m->rawPrevIsTail;
}

/* The token `ahead` places after `current`, without consuming anything. */
static ReaToken aetherPeekTokenAt(AetherParser *p, int ahead) {
    AetherParseMark mark = aetherMarkSave(p);
    for (int i = 0; i < ahead; i++) aetherAdvance(p);
    ReaToken next = p->current;
    aetherMarkRestore(p, &mark);
    return next;
}

static ReaToken aetherPeekToken(AetherParser *p) { return aetherPeekTokenAt(p, 1); }

static bool aetherCurrentLexemeIs(const AetherParser *p, const char *word) {
    size_t n = strlen(word);
    return p->current.type == REA_TOKEN_IDENTIFIER && (size_t)p->current.length == n &&
           strncmp(p->current.start, word, n) == 0;
}

/* `Map` followed by `[`: the D68 map type. */
static bool aetherAtMapTypeName(AetherParser *p) {
    if (!aetherCurrentLexemeIs(p, "Map")) return false;
    /* `Map[]` is an array of a user type named Map. */
    return aetherPeekToken(p).type == REA_TOKEN_LEFT_BRACKET &&
           aetherPeekTokenAt(p, 2).type != REA_TOKEN_RIGHT_BRACKET;
}

/* Another language's map type (`Dict[str, int]`, `HashMap<..>`, `Map<..>`,
 * `dict[...]`): TYPE-002 naming `Map[Text, T]`. */
static bool aetherRejectForeignMapType(AetherParser *p) {
    static const char *const names[] = { "Map", "map", "Dict", "dict", "Dictionary",
                                         "HashMap", "Hashmap", "hashmap", "TreeMap",
                                         "Record", "Object", "Set", "set", "HashSet" };
    bool known = false;
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (aetherCurrentLexemeIs(p, names[i])) { known = true; break; }
    }
    if (!known) return false;
    ReaToken next = aetherPeekToken(p);
    bool generic = next.type == REA_TOKEN_LESS ||
                   (next.type == REA_TOKEN_LEFT_BRACKET &&
                    aetherPeekTokenAt(p, 2).type != REA_TOKEN_RIGHT_BRACKET);
    if (!generic) return false;
    if ((aetherCurrentLexemeIs(p, "Record") || aetherCurrentLexemeIs(p, "Object")) &&
        next.type != REA_TOKEN_LESS)
        return false;
    char detail[200];
    bool isSet = aetherCurrentLexemeIs(p, "Set") || aetherCurrentLexemeIs(p, "set") ||
                 aetherCurrentLexemeIs(p, "HashSet");
    snprintf(detail, sizeof(detail), "unknown type '%.*s%s...'; %s",
             (int)p->current.length, p->current.start,
             next.type == REA_TOKEN_LESS ? "<" : "[",
             isSet ? "there is no set type: a set of Text is `Map[Text, Bool]`."
                   : "a map is spelled `Map[Text, T]`.");
    reportAetherAstErrorWithCode(p->current.line, "TYPE-002", detail,
                                 isSet ? "for example `let seen: Map[Text, Bool] = {};`, then "
                                         "`seen[k] = true;` and `has(seen, k)`."
                                       : "for example `let counts: Map[Text, Int] = {};` "
                                         "(keys are Text).");
    p->hadError = true;
    /* Skip the rest of the type so the declaration's own errors do not cascade. */
    int depth = 0;
    aetherAdvance(p);
    while (p->current.type != REA_TOKEN_EOF) {
        if (p->current.type == REA_TOKEN_LEFT_BRACKET || p->current.type == REA_TOKEN_LESS) depth++;
        else if (p->current.type == REA_TOKEN_RIGHT_BRACKET || p->current.type == REA_TOKEN_GREATER) {
            depth--;
            if (depth <= 0) { aetherAdvance(p); break; }
        } else if (p->current.type == REA_TOKEN_SEMICOLON || p->current.type == REA_TOKEN_EQUAL) {
            break;
        }
        aetherAdvance(p);
    }
    return true;
}

/* `Map[KEY, VALUE]`; current is `Map`. Key must be Text in this release. */
static AST *aetherParseMapType(AetherParser *p, char **outName) {
    int line = p->current.line;
    *outName = NULL;
    aetherAdvance(p); /* Map */
    aetherAdvance(p); /* [ */
    if (!aetherTokenIsIdentifierLike(&p->current)) {
        reportAetherAstErrorWithCode(line, "SYN-001", "expected `Map[Text, T]`.",
                                     "for example `Map[Text, Int]`.");
        p->hadError = true;
        return NULL;
    }
    VarType kvt = TYPE_UNKNOWN;
    char *keyName = NULL;
    AST *keyNode = parseTypeWithArraySuffix(p, &kvt, &keyName);
    if (!keyNode) { free(keyName); return NULL; }
    freeAST(keyNode);
    if (!keyName || (strcmp(keyName, "Text") != 0 && strcmp(keyName, "String") != 0)) {
        char detail[200];
        snprintf(detail, sizeof(detail),
                 "a map's keys are Text in this release, so `Map[%s, ...]` is not a type; "
                 "write `Map[Text, T]`.", keyName ? keyName : "?");
        reportAetherAstErrorWithCode(line, "TYPE-001", detail,
                                     keyName && strcmp(keyName, "Int") == 0
                                         ? "use Text keys: `m[int_to_text(k)]`, or an array "
                                           "indexed by the Int."
                                         : "use Text keys: `Map[Text, T]`.");
        p->hadError = true;
        free(keyName);
        return NULL;
    }
    free(keyName);
    if (p->current.type != REA_TOKEN_COMMA) {
        reportAetherAstErrorWithCode(p->current.line, "SYN-001",
                                     "expected `,` and the value type in `Map[Text, T]`.",
                                     "for example `Map[Text, Int]`.");
        p->hadError = true;
        return NULL;
    }
    aetherAdvance(p); /* , */
    if (!aetherTokenIsIdentifierLike(&p->current)) {
        reportAetherAstErrorWithCode(p->current.line, "SYN-001",
                                     "expected the value type in `Map[Text, T]`.",
                                     "for example `Map[Text, Int]`.");
        p->hadError = true;
        return NULL;
    }
    VarType vvt = TYPE_UNKNOWN;
    char *valueName = NULL;
    AST *valueNode = parseTypeWithArraySuffix(p, &vvt, &valueName);
    if (!valueNode) { free(valueName); return NULL; }
    if (vvt == TYPE_VOID) {
        reportAetherAstErrorWithCode(line, "TYPE-001", "a map cannot hold Void values.",
                                     "for a set of keys, use `Map[Text, Bool]`.");
        p->hadError = true;
        freeAST(valueNode);
        free(valueName);
        return NULL;
    }
    if (p->current.type != REA_TOKEN_RIGHT_BRACKET) {
        reportAetherAstErrorWithCode(p->current.line, "SYN-001",
                                     "expected `]` to close `Map[Text, T]`.", NULL);
        p->hadError = true;
        freeAST(valueNode);
        free(valueName);
        return NULL;
    }
    aetherAdvance(p); /* ] */
    char *full = aetherMapTypeNameOf(valueName);
    free(valueName);
    if (!full) { freeAST(valueNode); return NULL; }
    AST *node = aetherBuildMapTypeNode(full, valueNode, line);
    *outName = full;
    return node;
}

static const char *aetherForeignTypeWord(const char *w, int len);

/* Swift's `[Int]` and `[String: Int]` where a type goes (a walk-ahead of a model
 * tester's Kotlin and Swift habits): "missing operator or `=` between `[` and
 * `Int`?" or "this `]` closes no `[`" until now. */
static bool aetherReportBracketType(AetherParser *p) {
    if (p->current.type != REA_TOKEN_LEFT_BRACKET || !p->current.start || p->forwardScan || p->hadError)
        return false;
    const char *c = p->current.start + 1;
    while (*c == ' ' || *c == '\t') c++;
    const char *a = c;
    while (c - a < 40 && (isalnum((unsigned char)*c) || *c == '_')) c++;
    int al = (int)(c - a);
    if (al == 0 || !isalpha((unsigned char)*a)) return false;
    while (*c == ' ' || *c == '\t') c++;
    const char *b = NULL;
    int bl = 0;
    if (*c == ':') {
        c++;
        while (*c == ' ' || *c == '\t') c++;
        b = c;
        while (c - b < 40 && (isalnum((unsigned char)*c) || *c == '_')) c++;
        bl = (int)(c - b);
        if (bl == 0 || !isalpha((unsigned char)*b)) return false;
        while (*c == ' ' || *c == '\t') c++;
    }
    if (*c != ']') return false;
    const char *at = aetherForeignTypeWord(a, al);
    char detail[200], hint[200];
    if (!b) {
        char ty[48];
        snprintf(ty, sizeof(ty), "%.*s", at ? (int)strlen(at) : al, at ? at : a);
        snprintf(detail, sizeof(detail), "`[%.*s]` is not an Aether type: a list of %s is `%s[]`.", al, a, ty, ty);
        snprintf(hint, sizeof(hint), "write `%s[]` where the type goes, for example `let xs: %s[] = [];`.", ty, ty);
    } else {
        const char *bt = aetherForeignTypeWord(b, bl);
        char vty[48];
        snprintf(vty, sizeof(vty), "%.*s", bt ? (int)strlen(bt) : bl, bt ? bt : b);
        snprintf(detail, sizeof(detail), "`[%.*s: %.*s]` is not an Aether type: a map is `Map[Text, %s]`.",
                 al, a, bl, b, vty);
        snprintf(hint, sizeof(hint), "for example `let counts: Map[Text, %s] = {};` (keys are Text).", vty);
    }
    reportAetherAstErrorWithCode(p->current.line, "TYPE-002", detail, hint);
    p->hadError = true;
    return true;
}

static AST *parseTypeWithArraySuffix(AetherParser *p, VarType *outType,
                                     char **outAetherName) {
    if (aetherReportBracketType(p)) {
        if (outAetherName) *outAetherName = NULL;
        return NULL;
    }
    /* Capture the base Aether type name for the binding form. */
    size_t baseLen = (size_t)p->current.length;
    char *aetherName = (char *)malloc(baseLen + 1);
    if (!aetherName) { if (outAetherName) *outAetherName = NULL; return NULL; }
    memcpy(aetherName, p->current.start, baseLen);
    aetherName[baseLen] = '\0';

    VarType vt = TYPE_UNKNOWN;
    AST *typeNode = NULL;
    if (aetherRejectForeignListType(p)) {
        free(aetherName);
        if (outAetherName) *outAetherName = NULL;
        return NULL;
    }
    if (aetherAtMapTypeName(p)) {
        /* `Map[Text, T]` (D68), with its own trailing `[]` suffixes below. */
        free(aetherName);
        typeNode = aetherParseMapType(p, &aetherName);
        if (!typeNode) { if (outAetherName) *outAetherName = NULL; return NULL; }
        vt = TYPE_MAP;
    } else {
        if (aetherRejectForeignMapType(p)) {
            free(aetherName);
            if (outAetherName) *outAetherName = NULL;
            return NULL;
        }
        typeNode = buildTypeNode(p->current.start, p->current.length, p->current.line, &vt);
        if (!typeNode) { free(aetherName); if (outAetherName) *outAetherName = NULL; return NULL; }
        aetherAdvance(p); /* consume the base type name */
    }

    while (p->current.type == REA_TOKEN_LEFT_BRACKET) {
        aetherAdvance(p); /* consume '[' */
        /* Only the open dimension `[]` is part of Aether's surface type syntax.
         * A `[N]` fixed-size suffix (e.g. `Int[3]`) is a hard error: the `[` is
         * already consumed and cannot be pushed back, so silently bailing here
         * used to leave the stream misaligned and surface an unrelated
         * downstream diagnostic. Report SYN-001 and consume through the
         * matching `]` so this is the only error the user sees. */
        if (p->current.type != REA_TOKEN_RIGHT_BRACKET) {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "fixed-size array types are not supported.",
                    "use `Int[]` (dynamic array) and size it at runtime.");
            p->hadError = true;
            while (p->current.type != REA_TOKEN_RIGHT_BRACKET &&
                   p->current.type != REA_TOKEN_EOF) {
                aetherAdvance(p);
            }
            if (p->current.type == REA_TOKEN_RIGHT_BRACKET) aetherAdvance(p);
            break;
        }
        aetherAdvance(p); /* consume ']' */
        AST *arrType = newASTNode(AST_ARRAY_TYPE, NULL);
        setTypeAST(arrType, TYPE_ARRAY);
        setRight(arrType, typeNode);
        typeNode = arrType;
        vt = TYPE_ARRAY;
        /* Extend the Aether name with "[]". */
        size_t nlen = strlen(aetherName);
        char *grown = (char *)realloc(aetherName, nlen + 3);
        if (!grown) { free(aetherName); freeAST(typeNode); if (outAetherName) *outAetherName = NULL; return NULL; }
        aetherName = grown;
        aetherName[nlen] = '[';
        aetherName[nlen + 1] = ']';
        aetherName[nlen + 2] = '\0';
    }

    if (outType) *outType = vt;
    if (outAetherName) *outAetherName = aetherName; else free(aetherName);
    return typeNode;
}

/* ------------------------------------------------------------------ */
/* String unescaping (from rea parser.c reaUnescapeString, plus \u/\U) */
/* ------------------------------------------------------------------ */

/* The value of exactly `count` hex digits at src[at..]; false if the text
 * ends first or any of them is not a hex digit. */
static bool aetherHexRun(const char *src, size_t len, size_t at, size_t count,
                         unsigned long *out) {
    if (at > len || len - at < count) return false;
    unsigned long val = 0;
    for (size_t k = 0; k < count; k++) {
        char h = src[at + k];
        int d;
        if (h >= '0' && h <= '9') d = h - '0';
        else if (h >= 'a' && h <= 'f') d = h - 'a' + 10;
        else if (h >= 'A' && h <= 'F') d = h - 'A' + 10;
        else return false;
        val = val * 16 + (unsigned long)d;
    }
    *out = val;
    return true;
}

/* `{H..H}` at src[at..]: one or more hex digits closed by `}`, the body of a
 * `\u{1F600}` escape (D79). Any digit count is taken (`\u{0001F600}`, Swift's
 * leading zeros); the value stops growing once it is past U+10FFFF, so it
 * cannot overflow. Returns the index of the `}`, or 0 when the text at src[at]
 * is not that shape. */
static size_t aetherBraceHex(const char *src, size_t len, size_t at,
                             unsigned long *out) {
    if (at >= len || src[at] != '{') return 0;
    unsigned long val = 0;
    size_t k = at + 1;
    for (; k < len; k++) {
        char h = src[k];
        int d;
        if (h >= '0' && h <= '9') d = h - '0';
        else if (h >= 'a' && h <= 'f') d = h - 'a' + 10;
        else if (h >= 'A' && h <= 'F') d = h - 'A' + 10;
        else break;
        if (val <= 0x10FFFF) val = val * 16 + (unsigned long)d;
    }
    if (k == at + 1 || k >= len || src[k] != '}') return 0;
    *out = val;
    return k;
}

/* UTF-8 encode a Unicode scalar value (at most 4 bytes); returns the length. */
static size_t aetherPutUtf8(char *out, unsigned long cp) {
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | (cp >> 18));
    out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}

/* `\uXXXX` and `\UXXXXXXXX` become UTF-8 (D78); a high surrogate followed by
 * a `\u` low surrogate joins into one character, the JSON spelling of an
 * emoji. `\u{1F600}`, the Rust / JavaScript / Swift spelling, does the same
 * with any number of hex digits in the braces (D79). With fewer hex digits,
 * or braces that hold no hex run or never close, the escape is unknown and
 * kept as written (`"C:\users"`). A lone surrogate or a value past U+10FFFF is
 * kept as written too, and the first one's offset and length come back in
 * *bad_at / *bad_len (left 0 when there is none) for the caller's SYN-001. */
static char *aetherUnescapeString(const char *src, size_t len, size_t *out_len,
                                  size_t *bad_at, size_t *bad_len) {
    if (bad_at) *bad_at = 0;
    if (bad_len) *bad_len = 0;
    /* No decoded escape is longer than its source text. */
    char *buf = (char *)malloc(len + 1);
    if (!buf) return NULL;
    size_t j = 0;
    for (size_t i = 0; i < len; i++) {
        char c = src[i];
        if (c == '\\' && i + 1 < len) {
            char n = src[++i];
            switch (n) {
                case 'n': buf[j++] = '\n'; break;
                case 'r': buf[j++] = '\r'; break;
                case 't': buf[j++] = '\t'; break;
                case '\\': buf[j++] = '\\'; break;
                case 0x27: buf[j++] = 0x27; break;
                case '"': buf[j++] = '"'; break;
                case 'x':
                case 'X': {
                    int val = 0;
                    size_t digits = 0;
                    while (i + 1 < len && digits < 2) {
                        char h = src[i + 1];
                        if ((h >= '0' && h <= '9') || (h >= 'a' && h <= 'f') || (h >= 'A' && h <= 'F')) {
                            i++;
                            digits++;
                            val = val * 16 + (h >= '0' && h <= '9' ? h - '0' : (h & 0x5f) - 'A' + 10);
                        } else {
                            break;
                        }
                    }
                    if (digits > 0) {
                        /* D92: `\xNN` names the code point U+00NN, as
                         * `chr(0xNN)` does (D85). At 0x80 and above it used
                         * to be one raw byte: not a character, not equal to
                         * `chr`, and a decode error when indexed. */
                        if (val >= 0x80) j += aetherPutUtf8(buf + j, (unsigned long)val);
                        else buf[j++] = (char)val;
                    } else {
                        buf[j++] = '\\';
                        buf[j++] = n;
                    }
                    break;
                }
                case 'u':
                case 'U': {
                    size_t esc = i - 1;
                    size_t digits = (n == 'u') ? 4 : 8;
                    unsigned long cp = 0;
                    size_t close = (n == 'u') ? aetherBraceHex(src, len, i + 1, &cp) : 0;
                    if (close > 0) {
                        /* A braced value is the whole code point: no surrogate
                         * pair joins (Rust and Swift reject `\u{D83D}` too). */
                        i = close;
                    } else if (!aetherHexRun(src, len, i + 1, digits, &cp)) {
                        buf[j++] = '\\';
                        buf[j++] = n;
                        break;
                    } else {
                        i += digits;
                        unsigned long lo = 0;
                        if (n == 'u' && cp >= 0xD800 && cp <= 0xDBFF && i + 2 < len &&
                            src[i + 1] == '\\' && src[i + 2] == 'u' &&
                            aetherHexRun(src, len, i + 3, 4, &lo) && lo >= 0xDC00 &&
                            lo <= 0xDFFF) {
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                            i += 6;
                        }
                    }
                    if ((cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF) {
                        if (bad_len && *bad_len == 0) {
                            if (bad_at) *bad_at = esc;
                            *bad_len = i + 1 - esc;
                        }
                        memcpy(buf + j, src + esc, i + 1 - esc);
                        j += i + 1 - esc;
                        break;
                    }
                    j += aetherPutUtf8(buf + j, cp);
                    break;
                }
                default:
                    if (n >= '0' && n <= '7') {
                        int val = n - '0';
                        size_t digits = 1;
                        while (i + 1 < len && digits < 3 && src[i + 1] >= '0' && src[i + 1] <= '7') {
                            val = (val << 3) + (src[++i] - '0');
                            digits++;
                        }
                        /* D92: an octal escape is a code point too (`\351`
                         * is `\xE9`); above 0x7F it was a raw byte. */
                        if (val >= 0x80) j += aetherPutUtf8(buf + j, (unsigned long)val);
                        else buf[j++] = (char)val;
                    } else {
                        buf[j++] = '\\';
                        buf[j++] = n;
                    }
                    break;
            }
        } else {
            buf[j++] = c;
        }
    }
    buf[j] = '\0';
    if (out_len) *out_len = j;
    return buf;
}

/* ------------------------------------------------------------------ */
/* Procedure-table registration (mirrors rea parseFunctionDecl tail)   */
/* ------------------------------------------------------------------ */

static HashTable *aetherEnsureProcedureTable(void) {
    if (!procedure_table) {
        procedure_table = createHashTable();
    }
    if (!current_procedure_table) {
        current_procedure_table = procedure_table;
    }
    return current_procedure_table ? current_procedure_table : procedure_table;
}

/* Register a parsed function/procedure declaration so that calls resolve and
 * semantic analysis can find it -- exactly as rea's parseFunctionDecl does
 * (minus the class/module machinery, which Milestone 1 does not cover). */
static void registerFunctionSymbol(AST *func, const char *name, VarType vtype, bool hasBody,
                                    bool isMethod) {
    char lower_name[MAX_SYMBOL_LENGTH];
    strncpy(lower_name, name, sizeof(lower_name) - 1);
    lower_name[sizeof(lower_name) - 1] = '\0';
    for (int i = 0; lower_name[i]; i++) {
        lower_name[i] = (char)tolower((unsigned char)lower_name[i]);
    }

    HashTable *target_table = current_procedure_table ? current_procedure_table : procedure_table;
    if (!target_table) {
        target_table = aetherEnsureProcedureTable();
    }

    Symbol *sym = target_table ? hashTableLookup(target_table, lower_name) : NULL;
    if (sym && sym->is_alias && sym->real_symbol) {
        sym = sym->real_symbol;
    }
    if (!sym) {
        sym = (Symbol *)calloc(1, sizeof(Symbol));
        if (sym) {
            sym->name = strdup(lower_name);
            if (target_table) {
                hashTableInsert(target_table, sym);
            }
        }
    }
    if (sym) {
        sym->type = vtype;
        if (sym->type_def) {
            freeAST(sym->type_def);
        }
        sym->type_def = copyAST(func);
        if (!hasBody) {
            sym->is_defined = false;
        }
    }

    /* No bare-name alias for a method (W4-12). Rea registers `method` beside
     * `Class.method`, and pscal-core resolves user procedures before builtins,
     * so `type Box { fn max() }` turned every `max(3, 5)` into "Function box.max
     * expects 1 arguments", a method named abs/round/trim broke those builtins,
     * and a later free `fn describe(c: Circle)` was registered onto the alias's
     * target and silently replaced the method. Receiver calls resolve through
     * the receiver's type, which does not need the alias. */
    (void)isMethod;
}

/* ------------------------------------------------------------------ */
/* Forward declarations                                                */
/* ------------------------------------------------------------------ */

static AST *parseFnDecl(AetherParser *p);
static AST *parseConditional(AetherParser *p);
static AST *aetherParseNestedFn(AetherParser *p);
static void collectPendingAnnotations(AetherParser *p);
static void aetherFreePending(AetherPendingContracts *pending);
static int nestedFnIndex(const AetherParser *p, const char *name);
static bool aetherLiftNestedFns(AetherParser *p, AST *params, AST *block, const char *hostName);
static void aetherNoteNestedFnNames(AetherParser *p, const char *hostName);
static void aetherFreeNestedFns(AetherParser *p);
static AST *parseTypeDecl(AetherParser *p);
static AST *parseConstDeclTop(AetherParser *p);

static AST *parseExprFromText(AetherParser *p, const char *text, int line,
                             bool inMethodContract, AST **outHoists);

/* ------------------------------------------------------------------ */
/* Primary / call expressions (mirrors rea parseFactor primary cases)  */
/* ------------------------------------------------------------------ */

/* Is the current string token closed by its own quote? The shared lexer ends a
 * `"` or `'` literal at a newline (or end of input) when no closing quote comes,
 * and its token then has no closing quote, so stripping one byte from each end
 * used to eat the last character (`"abc` gave ab) or a `;` and a backslash
 * (`"C:\data\";`). The last byte must be the opening quote, preceded by an even
 * number of backslashes (an odd number escapes it). */
static bool aetherStringTokenIsTerminated(const ReaToken *t) {
    if (!t || !t->start || t->length < 2) return false;
    char quote = t->start[0];
    if (t->start[t->length - 1] != quote) return false;
    size_t backslashes = 0;
    for (size_t i = t->length - 1; i > 1 && t->start[i - 1] == '\\'; i--) backslashes++;
    return (backslashes % 2) == 0;
}

static AST *parseStringLiteral(AetherParser *p) {
    int startLine = p->current.line;
    size_t totalLen = 0;
    size_t capacity = 0;
    char *buffer = NULL;
    bool haveSegment = false;
    bool charCandidate = false;

    while (p->current.type == REA_TOKEN_STRING) {
        size_t tokenLen = p->current.length;
        if (!aetherStringTokenIsTerminated(&p->current)) {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "unterminated string literal: no closing quote on this line.",
                    "Text literals cannot span lines; write \\n for a newline, and "
                    "\\\\ for a literal backslash (`\\\"` escapes the quote).");
            p->hadError = true;
            free(buffer);
            return NULL;
        }
        size_t innerLen = tokenLen - 2;
        size_t unescapedLen = 0;
        size_t badAt = 0, badLen = 0;
        char *segment = aetherUnescapeString(p->current.start + 1, innerLen, &unescapedLen,
                                             &badAt, &badLen);
        if (!segment) { free(buffer); return NULL; }
        if (badLen > 0) {
            /* A `\u` / `\U` / `\u{...}` escape with all its hex digits that
             * names no character. Reported here; the literal keeps it as
             * written so parsing goes on without a follow-on error. */
            const char *esc = p->current.start + 1 + badAt;
            bool braced = esc[1] == 'u' && esc[2] == '{';
            unsigned long cp = 0;
            if (braced) aetherBraceHex(esc, badLen, 2, &cp);
            else aetherHexRun(esc, badLen, 2, esc[1] == 'u' ? 4 : 8, &cp);
            char detail[192];
            if (cp > 0x10FFFF) {
                snprintf(detail, sizeof(detail),
                         "`%.*s` is past U+10FFFF, the last Unicode code point.",
                         (int)badLen, esc);
                reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail,
                        braced ? "`\\u{...}` takes hex digits naming a code point: "
                                 "`\\u{1F600}`, up to `\\u{10FFFF}`."
                               : "`\\U` takes 8 hex digits naming a code point: "
                                 "`\\U0001F600`, up to `\\U0010FFFF`.");
            } else {
                snprintf(detail, sizeof(detail),
                         "`%.*s` is half of a UTF-16 surrogate pair, not a character.",
                         (int)badLen, esc);
                reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail,
                        braced ? "write the code point (`\\u{1F600}`) or the character "
                                 "itself; braces hold a whole code point, not half a pair."
                               : "write the whole pair (`\\uD83D\\uDE00`), the code point "
                                 "(`\\U0001F600`), or the character itself.");
            }
            p->hadError = true;
        }

        size_t required = totalLen + unescapedLen + 1;
        if (required > capacity) {
            size_t newCap = capacity ? capacity : 16;
            while (required > newCap) newCap *= 2;
            char *resized = (char *)realloc(buffer, newCap);
            if (!resized) { free(buffer); free(segment); return NULL; }
            buffer = resized;
            capacity = newCap;
        }
        if (unescapedLen > 0) memcpy(buffer + totalLen, segment, unescapedLen);
        totalLen += unescapedLen;
        free(segment);

        if (!haveSegment) {
            charCandidate = (p->current.start[0] == '\'' && unescapedLen == 1);
            haveSegment = true;
        } else {
            charCandidate = false;
        }
        aetherAdvance(p);
    }

    if (!haveSegment) { free(buffer); return NULL; }
    if (capacity == 0) {
        buffer = (char *)malloc(1);
        if (!buffer) return NULL;
        capacity = 1;
    }
    buffer[totalLen] = '\0';
    if (totalLen != 1) charCandidate = false;

    Token *tok = (Token *)malloc(sizeof(Token));
    if (!tok) { free(buffer); return NULL; }
    tok->type = TOKEN_STRING_CONST;
    tok->value = buffer;
    tok->length = totalLen;
    tok->line = startLine;
    tok->column = 0;
    tok->is_char_code = false;
    tok->char_code_value = 0;

    AST *node = newASTNode(AST_STRING, tok);
    node->i_val = (int)totalLen;
    setTypeAST(node, charCandidate ? TYPE_CHAR : inferStringLiteralType(buffer, totalLen));
    return node;
}

static bool aetherReportDoubleColon(AetherParser *p);
static bool aetherReportArrowField(AetherParser *p);

/* Parse one expression optionally followed by Pascal-style write formatting
 * specifiers `:width[:precision]`, mirroring rea parseWriteArgument: the result
 * is wrapped in AST_FORMATTED_EXPR(token=STRING "width,prec", left=expr). Only
 * valid as a write-builtin argument (println/print -> writeln/write). The token
 * line is the expression's start line, matching rea. */
static bool aetherSwiftLabeledCallHint(const char *colonAt, const char *src, char *buf, size_t n);
static void aetherSwiftParenRangeHint(const char *open, const char *src, char *out, size_t n);

static AST *parseWriteArg(AetherParser *p) {
    int expr_line = p->current.line;
    int serial0 = g_aetherAstErrorSerial;
    AST *expr = parseExpr(p);
    if (!expr) return NULL;
    if (p->current.type != REA_TOKEN_COLON) return expr;
    /* the value failed already, `print(String(format: "%.2f", x))`: its
     * `:` is the inner call's, not a format spec (a Swift walk ahead of
     * round 623 printed both) */
    if (g_aetherAstErrorSerial != serial0) { p->hadError = true; return expr; }
    if (aetherReportDoubleColon(p)) return expr;
    const char *colonAt = p->current.start;
    aetherAdvance(p); /* consume ':' */
    if (p->current.type != REA_TOKEN_NUMBER) {
        /* The ':' has been consumed; silently returning here used to leave the
         * stream misaligned and produce an unrelated downstream error. Swift's
         * `print(x, terminator: "")` was told of a format spec (a walk-ahead of
         * a model tester's Swift habits). */
        const char *nm = expr->type == AST_VARIABLE && expr->token ? expr->token->value : NULL;
        char named[160];
        const char *detail = "expected a number after ':' in print format spec.";
        const char *hint = "write value:width or value:width:precision (e.g. println(x:8:2)).";
        if (nm && (strcmp(nm, "terminator") == 0 || strcmp(nm, "end") == 0)) {
            snprintf(named, sizeof(named), "Aether has no `%s:`: `print` writes no new line, and `println` writes one.", nm);
            detail = named;
            hint = "write `print(...)` with the values only.";
            /* the call's own values, `print(i, " ")` (a model tester's Swift
             * series, walked ahead of round 608) */
            const char *src = p->lexer.source;
            const char *w = colonAt;
            while (w > src && w[-1] == ' ') w--;
            w -= strlen(nm);
            const char *open = w;
            for (int d = 0; open > src && open[-1] != '\n'; open--) {
                if (open[-1] == ')') d++;
                else if (open[-1] == '(') { if (d == 0) break; d--; }
            }
            const char *ae = w;
            while (ae > open && (ae[-1] == ' ' || ae[-1] == ',')) ae--;
            const char *v = colonAt + 1;
            while (*v == ' ') v++;
            const char *ve = v;
            if (*ve == '"') { for (ve++; *ve && *ve != '"' && *ve != '\n'; ve++) if (*ve == '\\' && ve[1]) ve++; if (*ve == '"') ve++; }
            static char termHint[200];
            if (w > src && open > src && open[-1] == '(' && ae - open > 0 && ae - open < 60 && ve > v && ve[-1] == '"' &&
                ve - v < 20) {
                if (ve - v == 2)
                    snprintf(termHint, sizeof(termHint), "write `print(%.*s)`.", (int)(ae - open), open);
                else if (strncmp(v, "\"\\n\"", 4) == 0 && ve - v == 4)
                    snprintf(termHint, sizeof(termHint), "write `println(%.*s)`.", (int)(ae - open), open);
                else
                    snprintf(termHint, sizeof(termHint), "write `print(%.*s, %.*s)`.", (int)(ae - open), open,
                             (int)(ve - v), v);
                hint = termHint;
            }
        } else if (nm && (strcmp(nm, "separator") == 0 || strcmp(nm, "sep") == 0)) {
            snprintf(named, sizeof(named), "Aether has no `%s:`: `println` puts no space between values.", nm);
            detail = named;
            hint = "write the spaces into the text: `println(a, \" \", b)`.";
        } else if (colonAt && aetherSwiftLabeledCallHint(colonAt, p->lexer.source, named, sizeof(named))) {
            /* `print(String(repeating: "-", count: 10))` (a model tester's
             * Swift series, walked ahead of round 607) */
            static const char kNamed[] = "Aether has no named values in a call: ";
            if (strncmp(named, kNamed, sizeof(kNamed) - 1) == 0) {
                detail = "Aether has no named values in a call.";
                hint = named + sizeof(kNamed) - 1;
            } else {
                detail = "Aether has no named values in a call.";
                hint = named;
            }
        } else if (nm && p->current.type == REA_TOKEN_STRING) {
            detail = "Aether has no named values in a call.";
            hint = "give the values in order, without names.";
        }
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser", detail, hint);
        p->hadError = true;
        return expr;
    }
    char *wlex = (char *)malloc(p->current.length + 1);
    if (!wlex) return expr;
    memcpy(wlex, p->current.start, p->current.length);
    wlex[p->current.length] = '\0';
    int width = atoi(wlex);
    int prec = -1;
    /* D7: `x:.2` means two decimals, as `x:0:2` does. The lexer reads `.2` as
     * one number, which atoi took for a width of 0, and with no precision a
     * Real printed in exponent form, 3.141590E+00. */
    if (wlex[0] == '.' && wlex[1] >= '0' && wlex[1] <= '9') {
        const char *d = wlex + 1;
        while (*d >= '0' && *d <= '9') d++;
        if (*d == '\0') {
            width = 0;
            prec = atoi(wlex + 1);
        }
    }
    free(wlex);
    aetherAdvance(p);
    if (prec < 0 && p->current.type == REA_TOKEN_COLON) {
        aetherAdvance(p);
        if (p->current.type == REA_TOKEN_NUMBER) {
            char *plex = (char *)malloc(p->current.length + 1);
            if (plex) {
                memcpy(plex, p->current.start, p->current.length);
                plex[p->current.length] = '\0';
                prec = atoi(plex);
                free(plex);
            }
            aetherAdvance(p);
        } else {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected a number after ':' in print format spec.",
                    "write value:width or value:width:precision (e.g. println(x:8:2)).");
            p->hadError = true;
        }
    }
    char fmtbuf[32];
    snprintf(fmtbuf, sizeof(fmtbuf), "%d,%d", width, prec);
    Token *fmtTok = newToken(TOKEN_STRING_CONST, fmtbuf, expr_line, 0);
    AST *fmtNode = newASTNode(AST_FORMATTED_EXPR, fmtTok);
    setLeft(fmtNode, expr);
    setTypeAST(fmtNode, TYPE_UNKNOWN);
    return fmtNode;
}

/* Parse an argument list assuming '(' is the current token. Returns an
 * AST_COMPOUND whose children are the argument expressions (caller moves them
 * onto the call node, matching rea). When `isWrite` is set, each argument is
 * parsed as a write argument so `expr:w:p` format specifiers are honored (the
 * caller passes this for the write builtins, matching rea's isWriteBuiltin). */
/* aether_version() (D75, a 1.0-beta addition): the compiler's version as
 * `aether --version` prints it after "Version: ", the language version and
 * the release label: "2026-10-20-14 (1.0-beta3)". It is constant for a build,
 * so the call becomes a string literal. */
static void aetherVersionText(char *out, size_t n) {
#ifdef PSCAL_RELEASE_LABEL
    snprintf(out, n, "%s (%s)", pscal_program_version_string(), PSCAL_RELEASE_LABEL);
#else
    snprintf(out, n, "%s", pscal_program_version_string());
#endif
}

/* `a if c else b`, Python's conditional, after a value. */
#define AETHER_IF_VALUE_HINT "a value picked by a test is written `if c { a } else { b }`."

/* The hint for `f(a: 3)`. With a record's name in front, `new G(m: 1)` or `G(m: 1)`,
 * "give them in order, without names" led to a second error (a model tester's hundred
 * and eighty-first round, 2026-12-03): a record is made with braces. */
/* Swift's labelled library calls, `text.split(separator: " ")`,
 * `xs.joined(separator: ",")`, `s.replacingOccurrences(of: a, with: b)`,
 * `String(repeating: "-", count: 10)`: Aether's builtin in the call's own
 * words (a model tester's Swift series, walked ahead of round 607). `colonAt`
 * is a `:` inside the call. */
static bool aetherSwiftLabeledCallHint(const char *colonAt, const char *src, char *buf, size_t n) {
    const char *o = colonAt;
    int d = 0;
    for (; o > src && o[-1] != '\n'; o--) {
        if (o[-1] == ')' || o[-1] == ']') d++;
        else if (o[-1] == '[') d--;
        else if (o[-1] == '(') { if (d == 0) break; d--; }
    }
    if (!(o > src && o[-1] == '(')) return false;
    const char *open = o - 1;
    const char *m1 = open, *m0 = open;
    while (m0 > src && (isalnum((unsigned char)m0[-1]) || m0[-1] == '_')) m0--;
    if (m1 - m0 <= 0) return false;
    const char *recv0 = NULL, *recv1 = NULL;
    if (m0 > src && m0[-1] == '.') {
        recv1 = m0 - 1;
        recv0 = recv1;
        /* a list written in place, `[3, 1, 2].sorted(by: >)` */
        if (recv0 > src && recv0[-1] == ']') {
            int bd = 0;
            for (const char *q = recv0 - 1; q > src && q > recv0 - 80 && *q != '\n'; q--) {
                if (*q == ']') bd++;
                else if (*q == '[' && --bd == 0) { recv0 = q; break; }
            }
        }
        while (recv0 > src && (isalnum((unsigned char)recv0[-1]) || recv0[-1] == '_' || recv0[-1] == '.')) recv0--;
        if (recv1 - recv0 <= 0 || recv1 - recv0 > 60) return false;
    }
    /* the arguments, each without its label */
    const char *av[4];
    int al[4], ac = 0;
    const char *a = o;
    for (;;) {
        while (*a == ' ') a++;
        const char *l = a;
        while (isalnum((unsigned char)*l) || *l == '_') l++;
        const char *v = a;
        if (l > a && *l == ':') { v = l + 1; while (*v == ' ') v++; }
        const char *e = v;
        d = 0;
        for (; *e && *e != '\n'; e++) {
            if (*e == '"') { for (e++; *e && *e != '"' && *e != '\n'; e++) if (*e == '\\' && e[1]) e++; if (*e != '"') return false; continue; }
            if (*e == '(' || *e == '[') d++;
            else if ((*e == ')' || *e == ']') && d > 0) d--;
            else if ((*e == ')' || *e == ',') && d == 0) break;
        }
        if (*e != ')' && *e != ',') return false;
        const char *ve = e;
        while (ve > v && ve[-1] == ' ') ve--;
        if (ac >= 4 || ve - v <= 0 || ve - v > 40) return false;
        av[ac] = v; al[ac] = (int)(ve - v); ac++;
        if (*e == ')') break;
        a = e + 1;
    }
    int ml = (int)(m1 - m0);
#define AE_M(w) (ml == (int)strlen(w) && strncmp(m0, w, (size_t)ml) == 0)
    if (recv0 && ac == 1 && (AE_M("split") || AE_M("components")))
        snprintf(buf, n, "Aether has no named values in a call: write `split(%.*s, %.*s)`.",
                 (int)(recv1 - recv0), recv0, al[0], av[0]);
    else if (recv0 && ac == 1 && AE_M("joined"))
        snprintf(buf, n, "Aether has no named values in a call: write `join(%.*s, %.*s)`.",
                 (int)(recv1 - recv0), recv0, al[0], av[0]);
    else if (recv0 && ac == 2 && AE_M("replacingOccurrences"))
        snprintf(buf, n, "Aether has no named values in a call: write `replace(%.*s, %.*s, %.*s)`.",
                 (int)(recv1 - recv0), recv0, al[0], av[0], al[1], av[1]);
    else if (!recv0 && ac == 2 && AE_M("String") && strncmp(o, "repeating", 9) == 0)
        snprintf(buf, n, "Aether has no named values in a call: write `repeat(%.*s, %.*s)`.",
                 al[0], av[0], al[1], av[1]);
    /* `xs.sorted(by: >)` and `(by: <)`: `sorted_desc(xs)` and `sorted(xs)` (a
     * Swift walk ahead of round 620; "give them in order, without names"
     * led to `sorted(>)`). */
    else if (recv0 && ac == 1 && AE_M("sorted") && strncmp(o, "by", 2) == 0 && al[0] == 1 &&
             (av[0][0] == '>' || av[0][0] == '<'))
        snprintf(buf, n, "Aether has no named values in a call: write `%s(%.*s)`.",
                 av[0][0] == '>' ? "sorted_desc" : "sorted", (int)(recv1 - recv0), recv0);
    /* `String(format: "%.2f", area)`: `format_float(area, 2)`, and `"%d"`
     * `int_to_text(n)` (a Swift walk ahead of round 623; inside a text's
     * `\(...)` aetherSwiftTemplateHint says it). */
    else if (!recv0 && ac == 2 && AE_M("String") && strncmp(o, "format", 6) == 0 && al[0] == 6 &&
             strncmp(av[0], "\"%.", 3) == 0 && isdigit((unsigned char)av[0][3]) && strncmp(av[0] + 4, "f\"", 2) == 0)
        snprintf(buf, n, "Aether has no `String(format:)`: write `format_float(%.*s, %c)`.", al[1], av[1], av[0][3]);
    else if (!recv0 && ac == 2 && AE_M("String") && strncmp(o, "format", 6) == 0 && al[0] == 4 &&
             strncmp(av[0], "\"%d\"", 4) == 0)
        snprintf(buf, n, "Aether has no `String(format:)`: write `int_to_text(%.*s)`.", al[1], av[1]);
    /* `Array(repeating: 0, count: 5)`: n copies of a value are `[0; 5]` (a
     * Swift walk ahead of round 616). */
    else if (!recv0 && ac == 2 && AE_M("Array") && strncmp(o, "repeating", 9) == 0)
        snprintf(buf, n, "Aether has no `Array(...)`: %.*s copies of a value are `[%.*s; %.*s]`.",
                 al[1], av[1], al[0], av[0], al[1], av[1]);
    else
        return false;
#undef AE_M
    return true;
}

static const char *aetherNamedValueHint(const char *record, const AST *lastArg, char *buf, size_t n,
                                        const char *colonAt, const char *src) {
    if (!record && colonAt && src && aetherSwiftLabeledCallHint(colonAt, src, buf, n)) return buf;
    if (!record) return "Aether has no named values in a call: give them in order, without names.";
    /* Swift's `StudentAvg(name: name, avg: avg)`: the whole record in its own
     * words, `new StudentAvg { name: name, avg: avg }` (a model tester's Swift
     * series, walked ahead of round 603). */
    if (colonAt && src) {
        const char *o = colonAt;
        int d = 0;
        for (; o > src && o[-1] != '\n'; o--) {
            if (o[-1] == ')' || o[-1] == ']') d++;
            else if (o[-1] == '[') d--;
            else if (o[-1] == '(') { if (d == 0) break; d--; }
        }
        if (o > src && o[-1] == '(') {
            const char *e = o;
            d = 0;
            for (; *e && *e != '\n'; e++) {
                if (*e == '"') { for (e++; *e && *e != '"' && *e != '\n'; e++) if (*e == '\\' && e[1]) e++; if (*e != '"') break; continue; }
                if (*e == '(' || *e == '[') d++;
                else if (*e == ']') d--;
                else if (*e == ')') { if (d == 0) break; d--; }
            }
            int il = (int)(e - o);
            if (*e == ')' && il > 0 && il < 160) {
                snprintf(buf, n, "a record is made with braces: `new %.60s { %.*s }`.", record, il, o);
                return buf;
            }
        }
    }
    bool named = lastArg && lastArg->type == AST_VARIABLE && lastArg->token && lastArg->token->value;
    snprintf(buf, n, "a record is made with braces: `new %.60s { %.60s: value }`.", record,
             named ? lastArg->token->value : "field");
    return buf;
}

/* The whole of `s[0..len)` is a whole number, as `-2` or `10`. */
static bool aetherIntText(const char *s, int len, long *out) {
    char tmp[32];
    if (len <= 0 || len >= (int)sizeof(tmp)) return false;
    memcpy(tmp, s, (size_t)len);
    tmp[len] = '\0';
    char *end = NULL;
    long v = strtol(tmp, &end, 10);
    if (!end || *end != '\0' || end == tmp) return false;
    *out = v;
    return true;
}

/* Swift's `stride(from: 0, to: 10, by: 2)`, told only "give them in order,
 * without names" (a walk-ahead of a model tester's Swift habits). */
static bool aetherStrideHint(AetherParser *p, char *buf, size_t n) {
    const char *at = p->current.start, *src = p->lexer.source;
    if (!at || !src) return false;
    const char *ls = at;
    while (ls > src && ls[-1] != '\n') ls--;
    const char *s = NULL;
    for (const char *c = ls; c + 7 <= at; c++)
        if (strncmp(c, "stride(", 7) == 0 && (c == ls || !(isalnum((unsigned char)c[-1]) || c[-1] == '_'))) s = c;
    if (!s) return false;
    const char *v[3] = {0}; int vl[3] = {0}; bool through = false;
    long to = 0, by = 0;
    static const char *const keys[] = { "from", "to", "by" };
    const char *c = s + 7;
    for (int i = 0; i < 3; i++) {
        while (*c == ' ' || *c == '\t') c++;
        size_t kl = strlen(keys[i]);
        if (i == 1 && strncmp(c, "through", 7) == 0) { through = true; kl = 7; }
        else if (strncmp(c, keys[i], kl) != 0) break;
        c += kl;
        while (*c == ' ' || *c == '\t') c++;
        if (*c != ':') break;
        c++;
        while (*c == ' ' || *c == '\t') c++;
        v[i] = c;
        while (*c && *c != ',' && *c != ')' && *c != '\n' && c - v[i] < 30) c++;
        vl[i] = (int)(c - v[i]);
        while (vl[i] > 0 && (v[i][vl[i] - 1] == ' ' || v[i][vl[i] - 1] == '\t')) vl[i]--;
        if (*c == ',') c++;
    }
    if (v[0] && v[1] && v[2] && vl[0] && vl[1] && vl[2] && !through)
        snprintf(buf, n, "Aether has no `stride`: a range with a step is `loop i in %.*s..%.*s step %.*s { ... }`, "
                 "the upper bound left out.", vl[0], v[0], vl[1], v[1], vl[2], v[2]);
    else if (v[0] && v[1] && v[2] && vl[0] && vl[1] && vl[2] && aetherIntText(v[1], vl[1], &to) &&
             aetherIntText(v[2], vl[2], &by) && by != 0)
        /* `through:` counts its bound too: the end goes one step past it. */
        snprintf(buf, n, "Aether has no `stride`: a range with a step is `loop i in %.*s..%ld step %ld { ... }`, "
                 "the end one past the last value.", vl[0], v[0], to + (by < 0 ? -1 : 1), by);
    else
        snprintf(buf, n, "Aether has no `stride`: a range with a step is `loop i in a..b step s { ... }`, "
                 "the upper bound left out.");
    return true;
}

/* Kotlin's `println("${xs[0]}: ${m["a"]}")`: the Text ends at the `"` inside
 * `${...}`, which was told to escape the quote. The values as arguments,
 * `println(xs[0], ": ", m["a"])` (a walk-ahead of a model tester's Kotlin
 * series). */
static bool aetherTemplateQuoteHint(AetherParser *p, char *hint, size_t n) {
    const char *cur = p->current.start, *src = p->lexer.source;
    if (!cur || !src || cur - src < 2 || cur[-1] != '"') return false;
    const char *open = cur - 2;
    while (open > src && *open != '"' && *open != '\n') open--;
    if (*open != '"') return false;
    bool tmpl = false;
    for (const char *c = open; c < cur; c++)
        if (c[0] == '$' && c[1] == '{') tmpl = true;
    if (!tmpl) return false;
    char args[300];
    size_t k = 0;
    int na = 0;
    const char *lit = open + 1, *c = open + 1;
    bool closed = false;
#define AE_TMPL_ADD(s_, l_)                                                       \
    do {                                                                          \
        if (k + (size_t)(l_) + 4 >= sizeof(args)) return false;                   \
        if (na++) { args[k++] = ','; args[k++] = ' '; }                           \
        memcpy(args + k, (s_), (size_t)(l_));                                     \
        k += (size_t)(l_);                                                        \
    } while (0)
    while (*c && *c != '\n') {
        if (*c == '\\' && c[1]) { c += 2; continue; }
        if (*c == '"') { closed = true; break; }
        if (*c == '$' && (c[1] == '{' || isalpha((unsigned char)c[1]) || c[1] == '_')) {
            if (c > lit) {
                char q[160];
                int ql = snprintf(q, sizeof(q), "\"%.*s\"", (int)(c - lit), lit);
                if (ql <= 0 || ql >= (int)sizeof(q)) return false;
                AE_TMPL_ADD(q, ql);
            }
            const char *e;
            if (c[1] == '{') {
                int depth = 1;
                e = c + 2;
                while (*e && *e != '\n' && depth > 0) {
                    if (*e == '"') {
                        for (e++; *e && *e != '"' && *e != '\n'; e++) if (*e == '\\' && e[1]) e++;
                        if (*e != '"') return false;
                        e++;
                        continue;
                    }
                    if (*e == '{') depth++;
                    else if (*e == '}') depth--;
                    e++;
                }
                if (depth != 0) return false;
                const char *a = c + 2, *b = e - 1;
                while (a < b && *a == ' ') a++;
                while (b > a && b[-1] == ' ') b--;
                if (b <= a) return false;
                AE_TMPL_ADD(a, b - a);
            } else {
                e = c + 1;
                while (isalnum((unsigned char)*e) || *e == '_') e++;
                AE_TMPL_ADD(c + 1, e - c - 1);
            }
            c = e;
            lit = c;
            continue;
        }
        c++;
    }
    if (!closed) return false;
    if (c > lit) {
        char q[160];
        int ql = snprintf(q, sizeof(q), "\"%.*s\"", (int)(c - lit), lit);
        if (ql <= 0 || ql >= (int)sizeof(q)) return false;
        AE_TMPL_ADD(q, ql);
    }
#undef AE_TMPL_ADD
    args[k] = '\0';
    /* The callee as written before the `(`; the alias prepass made `println`
     * `writeln` in the lexer's copy. */
    const char *b = open;
    while (b > src && (b[-1] == ' ' || b[-1] == '\t')) b--;
    if (b <= src || b[-1] != '(') return false;
    b--;
    const char *ne = b;
    while (b > src && (isalnum((unsigned char)b[-1]) || b[-1] == '_')) b--;
    int nl = (int)(ne - b);
    if (nl <= 0 || nl > 40) return false;
    char name[48];
    snprintf(name, sizeof(name), "%.*s", nl, b);
    const char *shown = strcmp(name, "writeln") == 0 ? "println" : strcmp(name, "write") == 0 ? "print" : name;
    int w = snprintf(hint, n, "Aether puts no values inside a Text, and this one ends at the `\"` inside `${...}`: "
                     "pass each value as its own argument, `%s(%s)`.", shown, args);
    return w > 0 && (size_t)w < n;
}

/* `int.TryParse(parts[1], out int qty)` (C#): the hint writes the line's own
 * call, `let (qty, ok) = try_parse_int(parts[1]);`, where it showed
 * `try_parse_int(t)` (a walk-ahead of a model tester's C# habits). `at` is
 * the word after `out`; false unless the line has `X.TryParse(arg, out`. */
static bool aetherOutArgHint(AetherParser *p, const char *at, char *hint, size_t n) {
    if (!p || !at || !p->lexer.source) return false;
    const char *ls = at;
    while (ls > p->lexer.source && ls[-1] != '\n') ls--;
    /* the name: `out int qty`, `out var qty`, `out qty` */
    const char *c = at;
    const char *nm = NULL;
    int nl = 0;
    for (int k = 0; k < 2; k++) {
        while (*c == ' ' || *c == '\t') c++;
        const char *w = c;
        while (isalnum((unsigned char)*c) || *c == '_') c++;
        if (c == w) break;
        nm = w;
        nl = (int)(c - w);
    }
    while (*c == ' ' || *c == '\t') c++;
    if (!nm || nl <= 0 || nl >= 40 || *c != ')') return false;
    /* the call: the last `TryParse(` before `at` on its line */
    const char *tp = NULL;
    for (const char *q = ls; q + 9 < at; q++)
        if (strncmp(q, "TryParse(", 9) == 0) tp = q;
    if (!tp) return false;
    bool real = false;
    if (tp - ls >= 7 && (strncmp(tp - 7, "double.", 7) == 0 || strncmp(tp - 7, "Double.", 7) == 0)) real = true;
    if (tp - ls >= 6 && strncmp(tp - 6, "float.", 6) == 0) real = true;
    if (tp - ls >= 7 && strncmp(tp - 7, "Single.", 7) == 0) real = true;
    if (tp - ls >= 8 && strncmp(tp - 8, "decimal.", 8) == 0) real = true;
    const char *a = tp + 9;
    while (*a == ' ') a++;
    const char *ae = a;
    int depth = 0;
    for (; ae < at; ae++) {
        if (*ae == '(' || *ae == '[') depth++;
        else if (*ae == ')' || *ae == ']') depth--;
        else if (*ae == ',' && depth == 0) break;
    }
    int al = (int)(ae - a);
    while (al > 0 && a[al - 1] == ' ') al--;
    if (ae >= at || al <= 0 || al > 60) return false;
    /* `if (parts.Length != 3 || !int.TryParse(parts[1], out int qty))`: the
     * test before the call guards the index, and a `let` above the line
     * would read `parts[1]` first. */
    bool guarded = false;
    for (const char *q = ls; q + 1 < tp; q++)
        if ((q[0] == '|' && q[1] == '|') || (q[0] == '&' && q[1] == '&')) guarded = true;
    if (guarded && memchr(a, '[', (size_t)al)) {
        snprintf(hint, n, "Aether has no `out` or `ref` arguments: a function gives back two values. The test "
                 "before it on this line guards `%.*s`, so give that test an `if` of its own first; after it "
                 "write `let (%.*s, ok) = %s(%.*s);`, then test `ok`.", al, a, nl, nm,
                 real ? "try_parse_real" : "try_parse_int", al, a);
        return true;
    }
    snprintf(hint, n, "Aether has no `out` or `ref` arguments: a function gives back two values. Before this "
             "line write `let (%.*s, ok) = %s(%.*s);`, then test `ok` here.", nl, nm,
             real ? "try_parse_real" : "try_parse_int", al, a);
    return true;
}

/* Swift's `print("\(s.name): \(String(format: "%.1f", s.avg))")`: the
 * inner `"` ends the text, and the argument list stopped with no hint (a
 * model tester's Swift series, walked ahead of round 610). The line in
 * Aether's words: `println(s.name, ": ", format_float(s.avg, 1))`. `line`
 * is the source line's start. */
static bool aetherSwiftTemplateHint(const char *line, char *buf, size_t n) {
    /* the call anywhere on its line, `fx { print("...") }` too; the source as
     * the parser reads it has `print` as `write` */
    const char *c = NULL;
    for (const char *q = line; *q && *q != '\n' && !c; q++) {
        if (q > line && (isalnum((unsigned char)q[-1]) || q[-1] == '_' || q[-1] == '.')) continue;
        if (strncmp(q, "print(\"", 7) == 0 || strncmp(q, "write(\"", 7) == 0) c = q + 7;
        else if (strncmp(q, "println(\"", 9) == 0 || strncmp(q, "writeln(\"", 9) == 0) c = q + 9;
    }
    if (!c) return false;
    char out[300];
    size_t used = 0;
    int pieces = 0;
    const char *lit = c;
#define AE_PUT(...) do { int w_ = snprintf(out + used, sizeof(out) - used, __VA_ARGS__); \
                         if (w_ < 0 || (size_t)w_ >= sizeof(out) - used) return false; used += (size_t)w_; } while (0)
    for (;;) {
        if (*c == '\0' || *c == '\n') return false;
        if (*c == '\\' && c[1] == '(') {
            if (c > lit) { AE_PUT("%s\"%.*s\"", pieces ? ", " : "", (int)(c - lit), lit); pieces++; }
            const char *e0 = c + 2, *e = e0;
            int d = 0;
            for (; *e && *e != '\n'; e++) {
                if (*e == '"') { for (e++; *e && *e != '"' && *e != '\n'; e++) if (*e == '\\' && e[1]) e++; if (*e != '"') return false; continue; }
                if (*e == '(') d++;
                else if (*e == ')') { if (d == 0) break; d--; }
            }
            if (*e != ')' || e - e0 <= 0 || e - e0 > 80) return false;
            /* `String(format: "%.1f", x)` -> `format_float(x, 1)` */
            int prec = -1;
            const char *x0 = NULL, *x1 = NULL;
            if (strncmp(e0, "String(format: \"%.", 18) == 0 && isdigit((unsigned char)e0[18]) &&
                strncmp(e0 + 19, "f\", ", 4) == 0 && e[-1] == ')') {
                prec = e0[18] - '0';
                x0 = e0 + 23;
                x1 = e - 1;
            }
            if (prec >= 0 && x1 > x0) AE_PUT("%sformat_float(%.*s, %d)", pieces ? ", " : "", (int)(x1 - x0), x0, prec);
            else if (memchr(e0, '"', (size_t)(e - e0)) || memchr(e0, '{', (size_t)(e - e0))) return false;
            else AE_PUT("%s%.*s", pieces ? ", " : "", (int)(e - e0), e0);
            pieces++;
            c = e + 1;
            lit = c;
            continue;
        }
        if (*c == '\\' && c[1]) { c += 2; continue; }
        if (*c == '"') {
            if (c > lit) { AE_PUT("%s\"%.*s\"", pieces ? ", " : "", (int)(c - lit), lit); pieces++; }
            break;
        }
        c++;
    }
#undef AE_PUT
    if (pieces == 0) return false;
    snprintf(buf, n, "a Swift `\\(...)` with a `\"` inside ends the text at that `\"`, and Aether reads no "
             "`\\(...)`: give the values as their own arguments, `println(%s)`.", out);
    return true;
}

static AST *parseArgListOf(AetherParser *p, bool isWrite, const char *record) {
    int openLine = p->current.line;
    aetherAdvance(p); /* consume '(' */
    AST *args = newASTNode(AST_COMPOUND, NULL);
    while (p->current.type != REA_TOKEN_RIGHT_PAREN && p->current.type != REA_TOKEN_EOF) {
        AST *arg = isWrite ? parseWriteArg(p) : parseExpr(p);
        if (!arg) { aetherReportMissingExpr(p, NULL); break; }
        /* D118: `solve(cols + [c], n)` binds the new array first. */
        if (arg->type == AST_BINARY_OP && aetherNoCallBefore(p, arg)) {
            AST *lifted = aetherHoistArrayConcatArg(p, arg);
            if (lifted) arg = lifted;
        }
        addChild(args, arg);
        if (p->current.type == REA_TOKEN_COMMA) {
            aetherAdvance(p);
        } else {
            break;
        }
    }
    if (p->current.type == REA_TOKEN_RIGHT_PAREN) {
        aetherAdvance(p);
    } else if (!p->hadError && !aetherReportArrowField(p)) {
        char msg[96], hint[480];
        snprintf(msg, sizeof(msg), "expected ')' to close argument list (opened at line %d).", openLine);
        const char *openSrc = p->lexer.source;
        for (int l = 1; openSrc && l < openLine && *openSrc; openSrc++)
            if (*openSrc == '\n') l++;
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser", msg,
                             openSrc && strstr(openSrc, "\\(") && aetherSwiftTemplateHint(openSrc, hint, sizeof(hint))
                                 ? hint
                             : p->current.type == REA_TOKEN_COLON && !record && aetherStrideHint(p, hint, sizeof(hint))
                                 ? hint
                             : p->current.type == REA_TOKEN_COLON
                                 ? aetherNamedValueHint(record, args->child_count > 0
                                                                    ? args->children[args->child_count - 1] : NULL,
                                                        hint, sizeof(hint), p->current.start, p->lexer.source)
                             : isAetherKeyword(&p->current, "in")
                                 ? "`in` tests a map's keys only: for a list or a Text write `contains(xs, v)`."
                             : p->current.type == REA_TOKEN_IF ? AETHER_IF_VALUE_HINT
                             /* `println(" | count("GATTACA") = ", n)`: the Text ended
                              * at the second `"` and a word follows straight after it
                              * (Google's Carbon model, 2026-12-04). */
                             : args->child_count > 0 && args->children[args->child_count - 1] &&
                                       args->children[args->child_count - 1]->type == AST_STRING &&
                                       p->current.start && p->current.start[-1] == '"' &&
                                       aetherTemplateQuoteHint(p, hint, sizeof(hint))
                                 ? hint
                             : args->child_count > 0 && args->children[args->child_count - 1] &&
                                       args->children[args->child_count - 1]->type == AST_STRING &&
                                       p->current.start && p->current.start[-1] == '"'
                                 ? "a Text ends at the next `\"`: write a `\"` inside it as `\\\"`, "
                                   "for example `\"say \\\"hi\\\"\"`."
                             /* C#'s `int.TryParse(t, out int n)` (a model tester's Java
                              * series, checked ahead of round 511). */
                             : args->child_count > 0 && args->children[args->child_count - 1] &&
                                       args->children[args->child_count - 1]->type == AST_VARIABLE &&
                                       args->children[args->child_count - 1]->token &&
                                       args->children[args->child_count - 1]->token->value &&
                                       (strcmp(args->children[args->child_count - 1]->token->value, "out") == 0 ||
                                        strcmp(args->children[args->child_count - 1]->token->value, "ref") == 0)
                                 ? (aetherOutArgHint(p, p->current.start, hint, sizeof(hint))
                                        ? hint
                                        : "Aether has no `out` or `ref` arguments: a function gives back two values, "
                                          "`let (n, ok) = try_parse_int(t);`.")
                                 : NULL);
        /* `out int qty)`: the `int` is part of this error, not a statement
         * of its own ("'int' is not Aether syntax" followed). */
        if (args->child_count > 0 && args->children[args->child_count - 1] &&
            args->children[args->child_count - 1]->type == AST_VARIABLE &&
            args->children[args->child_count - 1]->token && args->children[args->child_count - 1]->token->value &&
            (strcmp(args->children[args->child_count - 1]->token->value, "out") == 0 ||
             strcmp(args->children[args->child_count - 1]->token->value, "ref") == 0))
            p->foreignReportedAt = p->current.start;
        p->hadError = true;
    }
    return args;
}

static AST *parseArgListEx(AetherParser *p, bool isWrite) {
    return parseArgListOf(p, isWrite, NULL);
}

static AST *parseArgList(AetherParser *p) {
    return parseArgListOf(p, false, NULL);
}

/* Is a type declared with exactly this name? lookupType ignores case. */
static bool aetherTypeNameIsExact(const char *name) {
    for (const TypeEntry *e = type_table; e && name; e = e->next)
        if (e->name && strcmp(e->name, name) == 0) return true;
    return false;
}

/* Does the `{` at the cursor open the fields of a record named `name`? `loop s in sh {`
 * and `if sh {` beside a type Sh were read as `Sh { ... }`, "Expected ':' after field
 * name" (a model tester's hundred and ninety-fifth round, 2026-12-03): names are
 * case-sensitive. A name that differs in case is still read as one when a field
 * follows, so that the wrong spelling is named (SCOPE-001). */
static bool aetherBraceOpensRecord(AetherParser *p, const char *name) {
    if (aetherTypeNameIsExact(name)) return true;
    ReaToken first = aetherPeekTokenAt(p, 1);
    return aetherTokenIsIdentifierLike(&first) && aetherPeekTokenAt(p, 2).type == REA_TOKEN_COLON;
}

/* The name, when it is a record's. */
static const char *aetherRecordNameOrNull(const char *name) {
    const char *rea = NULL;
    VarType vt = TYPE_UNKNOWN;
    if (!name || mapAetherType(name, strlen(name), &rea, &vt)) return NULL;
    AST *type = lookupType(name);
    bool known = type != NULL && aetherTypeNameIsExact(name);
    releaseTransientTypeNode(type);
    return known ? name : NULL;
}

static void moveArgsOntoCall(AST *call, AST *args) {
    if (args && args->child_count > 0) {
        call->children = args->children;
        call->child_count = args->child_count;
        call->child_capacity = args->child_capacity;
        for (int i = 0; i < call->child_count; i++) {
            if (call->children[i]) call->children[i]->parent = call;
        }
        args->children = NULL;
        args->child_count = 0;
        args->child_capacity = 0;
    }
    if (args) freeAST(args);
}

/* Copy a name token from the current lexeme (identifier-like). */
Token *copyNameToken(AetherParser *p) {
    size_t len = (size_t)p->current.length;
    char *lex = (char *)malloc(len + 1);
    if (!lex) return NULL;
    memcpy(lex, p->current.start, len);
    lex[len] = '\0';
    Token *tok = newToken(TOKEN_IDENTIFIER, lex, p->current.line, 0);
    free(lex);
    return tok;
}

static const char *aetherForeignTypeWord(const char *w, int len);

/* `type Player { string: name; int: score }`: every field named after a type
 * and typed with a lowercase word that is not one, the declaration's words the
 * wrong way round. Writes the mended declaration, `type Player { name: Text;
 * score: Int; }`, to buf. */
static bool aetherSwappedRecordDecl(const AST *rec, const char *typeName, char *buf, size_t n) {
    if (!rec || rec->type != AST_RECORD_TYPE || !typeName || !*typeName) return false;
    size_t used = (size_t)snprintf(buf, n, "type %s { ", typeName);
    int nf = 0;
    for (int i = 0; i < rec->child_count; i++) {
        const AST *decl = rec->children[i];
        if (!decl || decl->type != AST_VAR_DECL || decl->child_count < 1 || !decl->children[0] ||
            !decl->children[0]->token || !decl->children[0]->token->value) continue;
        const char *fname = decl->children[0]->token->value;
        if (strncmp(fname, "__", 2) == 0) continue;
        const char *ftype = (decl->right && decl->right->token) ? decl->right->token->value : NULL;
        const char *aType = aetherForeignTypeWord(fname, (int)strlen(fname));
        if (!aType || !ftype || !islower((unsigned char)ftype[0]) || strlen(ftype) >= 40 ||
            aetherForeignTypeWord(ftype, (int)strlen(ftype)))
            return false;
        if (used < n) used += (size_t)snprintf(buf + used, n - used, "%s: %s; ", ftype, aType);
        nf++;
    }
    if (used < n) used += (size_t)snprintf(buf + used, n - used, "}");
    return nf > 0 && used < n;
}

/* Go's and C's positional record literal, `Player{parts[0], s}`: the hint
 * names the record's fields in order, with the values written when their count
 * matches (a model tester's Go series, checked ahead of round 462). `open` is
 * the `{` or `(`; `typeName` the word before it. False when the type is not a
 * known record. */

static bool aetherPositionalRecordHint(const char *typeName, const char *open, char *buf, size_t n) {
    if (!typeName || !*typeName || !open) return false;
    AST *rec = lookupType(typeName);
    if (!rec) return false;
    const char *fields[8];
    int nf = 0;
    bool ok = rec->type == AST_RECORD_TYPE;
    for (int i = 0; ok && i < rec->child_count; i++) {
        AST *decl = rec->children[i];
        if (!decl || decl->type != AST_VAR_DECL || decl->child_count < 1 || !decl->children[0] ||
            !decl->children[0]->token || !decl->children[0]->token->value) continue;
        const char *fname = decl->children[0]->token->value;
        if (strncmp(fname, "__", 2) == 0) continue;
        if (nf == 8) { ok = false; break; }
        fields[nf++] = fname;
    }
    /* Naming a swapped record's fields led to a right literal for a wrong
     * record (a model tester's round 475). */
    char swappedDecl[240];
    bool swapped = ok && nf > 0 && aetherSwappedRecordDecl(rec, typeName, swappedDecl, sizeof(swappedDecl));
    if (!ok || nf == 0) { releaseTransientTypeNode(rec); return false; }
    /* The values as written: split the text inside the braces at its
     * top-level commas, on the same line. */
    const char *vals[8];
    int vlen[8], nv = 0, depth = 0;
    const char *c = open + 1, *start = c;
    bool closed = false;
    char close = *open == '(' ? ')' : '}';
    for (; *c && *c != '\n'; c++) {
        if (*c == '"') { for (c++; *c && *c != '"' && *c != '\n'; c++) if (*c == '\\' && c[1]) c++; if (*c != '"') break; continue; }
        if (*c == '(' || *c == '[' || *c == '{') depth++;
        else if ((*c == ')' || *c == ']' || *c == '}') && depth > 0) depth--;
        /* `n = 3`, `"n": 3`: named fields with a wrong mark, not positional
         * values; those keep their own hints. */
        else if (depth == 0 && (*c == ':' || (*c == '=' && c[1] != '=' && c > open + 1 &&
                                              c[-1] != '=' && c[-1] != '<' && c[-1] != '>' && c[-1] != '!'))) {
            releaseTransientTypeNode(rec);
            return false;
        }
        else if (depth == 0 && (*c == ',' || *c == close)) {
            const char *a = start, *b = c;
            while (a < b && (*a == ' ' || *a == '\t')) a++;
            while (b > a && (b[-1] == ' ' || b[-1] == '\t')) b--;
            if (nv < 8 && b > a && b - a < 40) { vals[nv] = a; vlen[nv] = (int)(b - a); }
            else nv = 99;
            if (nv < 99) nv++;
            start = c + 1;
            if (*c == close) { closed = true; break; }
        }
    }
    size_t used = (size_t)snprintf(buf, n, "a record literal names each field: `%s { ", typeName);
    bool withValues = closed && nv == nf;
    for (int i = 0; i < nf && used < n; i++)
        used += withValues
            ? (size_t)snprintf(buf + used, n - used, "%s%s: %.*s", i ? ", " : "", fields[i], vlen[i], vals[i])
            : (size_t)snprintf(buf + used, n - used, "%s%s: ...", i ? ", " : "", fields[i]);
    if (used < n) used += (size_t)snprintf(buf + used, n - used, " }`.");
    if (swapped && used < n)
        used += (size_t)snprintf(buf + used, n - used, " But `%s`'s fields are named after types: its "
                                 "declaration has names and types the wrong way round, `%s`.",
                                 typeName, swappedDecl);
    releaseTransientTypeNode(rec);
    return used < n;
}

/* rea's FIELD-002 hook. On `type Player { string: name; int: score }`, "Its
 * fields are: string, int." sent a model's reads to `best.int` before the
 * declaration's own messages were read (a model tester's round 481). */
const char *aetherUnknownFieldHint(const char *record, const char *field) {
    static PSCAL_THREAD_LOCAL char hint[400];
    char decl[240];
    (void)field;
    if (!record || !*record) return NULL;
    AST *type = lookupType(record);
    if (!type) return NULL;
    const AST *rec = type;
    while (rec && rec->type != AST_RECORD_TYPE && rec->right && rec->right != rec) rec = rec->right;
    bool swapped = rec && aetherSwappedRecordDecl(rec, record, decl, sizeof(decl));
    releaseTransientTypeNode(type);
    if (!swapped) return NULL;
    snprintf(hint, sizeof(hint), "`%s`'s fields are named after types: its declaration has names and "
             "types the wrong way round; mend it first, `%s`.", record, decl);
    return hint;
}

/* The record type name before a literal's `{` (the previous token), or "". */
static void aetherRecordInitTypeName(const AetherParser *p, char *out, size_t n) {
    out[0] = '\0';
    if (p->prevStart && p->prevLength > 0 && p->prevLength < 60 && isupper((unsigned char)p->prevStart[0]))
        snprintf(out, n, "%.*s", p->prevLength, p->prevStart);
}

/* Parse a record-literal initializer `{ field: value, ... }` (or the paren form
 * `( field: value, ... )`, which the rewriter treats identically) assuming the
 * opening delimiter is current. `closeTok` is the matching close token. Returns
 * AST_COMPOUND of AST_ASSIGN(left=AST_VARIABLE field, right=value,
 * token=TOKEN_ASSIGN ":"), mirroring rea's `new Class { ... }` field-init shape. */
static AST *parseRecordInitDelimited(AetherParser *p, ReaTokenType closeTok) {
    char recTypeName[64];
    aetherRecordInitTypeName(p, recTypeName, sizeof(recTypeName));
    const char *openAt = p->current.start;
    bool firstField = true;
    aetherAdvance(p); /* consume opening delimiter */
    AST *inits = newASTNode(AST_COMPOUND, NULL);
    while (p->current.type != closeTok && p->current.type != REA_TOKEN_EOF) {
        char posHint[480];
        if (!aetherTokenIsIdentifierLike(&p->current)) {
            const char *at = p->current.start;
            const char *hint = NULL;
            if (firstField && at && strncmp(at, "..", 2) != 0 && *at != '.' &&
                aetherPositionalRecordHint(recTypeName, openAt, posHint, sizeof(posHint))) {
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                        "a record literal's values need their field names.", posHint);
                p->hadError = true;
                break;
            }
            if (at && strncmp(at, "..", 2) == 0)
                hint = "Aether has no `...` to copy a record's fields: write each field.";
            else if (at && *at == '"')
                hint = "a field name has no quotes: write `name: value`.";
            else if (at && *at == '.')
                hint = "a field name has no dot in front: write `name: value`.";
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "Expected field name in record initializer.", hint);
            p->hadError = true;
            break;
        }
        Token *fieldTok = copyNameToken(p);
        if (!fieldTok) break;
        aetherAdvance(p); /* consume field name */
        if (p->current.type != REA_TOKEN_COLON) {
            char hint[160];
            const char *fname = fieldTok->value ? fieldTok->value : "name";
            /* `Player{parts[0], s}`: a value, not a field name. */
            if (firstField && p->current.type != REA_TOKEN_COMMA && p->current.type != closeTok &&
                aetherPositionalRecordHint(recTypeName, openAt, posHint, sizeof(posHint))) {
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                        "a record literal's values need their field names.", posHint);
                p->hadError = true;
                freeToken(fieldTok);
                break;
            }
            if (p->current.type == REA_TOKEN_COMMA || p->current.type == closeTok)
                snprintf(hint, sizeof(hint), "write the field and its value: `%.50s: %.50s`.", fname, fname);
            else
                snprintf(hint, sizeof(hint), "write `%.50s: value`, with `:`.", fname);
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "Expected ':' after field name in record initializer.", hint);
            p->hadError = true;
            freeToken(fieldTok);
            break;
        }
        Token *assignTok = newToken(TOKEN_ASSIGN, ":", fieldTok->line, 0);
        aetherAdvance(p); /* consume ':' */
        AST *value = parseExpr(p);
        if (!value) {
            freeToken(fieldTok);
            if (assignTok) freeToken(assignTok);
            break;
        }
        AST *fieldVar = newASTNode(AST_VARIABLE, fieldTok);
        AST *fieldAssign = newASTNode(AST_ASSIGN, assignTok);
        setLeft(fieldAssign, fieldVar);
        setRight(fieldAssign, value);
        addChild(inits, fieldAssign);
        firstField = false;
        if (p->current.type == REA_TOKEN_COMMA) {
            aetherAdvance(p);
            continue;
        }
        break;
    }
    if (p->current.type == closeTok) {
        aetherAdvance(p);
    } else if (!p->hadError) {
        /* A second error after one above said nothing new. */
        char detail[160];
        const char *hint = "separate the fields with `,` and end them with `}`.";
        snprintf(detail, sizeof(detail), "Expected closing delimiter for record initializer.");
        if (p->current.type == REA_TOKEN_SEMICOLON && closeTok == REA_TOKEN_RIGHT_BRACE)
            snprintf(detail, sizeof(detail), "the fields of a record are separated by `,`, not `;`.");
        else if (aetherTokenIsIdentifierLike(&p->current) &&
                 aetherPeekToken(p).type == REA_TOKEN_COLON)
            snprintf(detail, sizeof(detail), "a `,` is missing before the field `%.*s`.",
                     p->current.length > 50 ? 50 : (int)p->current.length,
                     p->current.start ? p->current.start : "");
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser", detail, hint);
        p->hadError = true;
    }
    return inits;
}

AST *parseRecordInitBlock(AetherParser *p) {
    return parseRecordInitDelimited(p, REA_TOKEN_RIGHT_BRACE);
}

/* Apply postfix `.field` / `.method(args)` / `[index]` chains to `base`,
 * mirroring rea parseFactor's member-access loop (the bare-identifier branch:
 * no name mangling for an ordinary receiver -- the bare method name resolves via
 * the alias rea registers for each class method). `myself`/`self` receivers DO
 * get mangled to ClassName.method, matching rea. */
/* Resolve the recorded Aether type name of a bare-variable postfix receiver,
 * for tuple index bounds-checking (`let t = pair(); t.0`) -- the same
 * binding-table lookup parsePostfix already uses above for `.len` and
 * method-call receiver resolution. Returns NULL when the type was never
 * recorded (e.g. an untyped/unknown receiver); callers must treat NULL as
 * "arity unknown", not "not a tuple". Only variable receivers reach here:
 * chaining `.N` directly onto a call result is rejected earlier in
 * parsePostfix (see the comment there for why). */
/* Swift's `counts[w, default: 0] += 1`, told "a list in a list is read with
 * two pairs of brackets": the map read with a default, in the line's names
 * (a walk-ahead of a model tester's Swift habits). `p->current` is the `,`. */
static bool aetherSwiftDefaultIndexHint(AetherParser *p, char *hint, size_t n) {
    const char *comma = p->current.start, *src = p->lexer.source;
    if (!comma || !src || *comma != ',') return false;
    const char *d = comma + 1;
    while (*d == ' ') d++;
    if (strncmp(d, "default", 7) != 0) return false;
    d += 7;
    while (*d == ' ') d++;
    if (*d != ':') return false;
    d++;
    while (*d == ' ') d++;
    const char *de = d;
    int depth = 0;
    for (; *de && *de != '\n'; de++) {
        if (*de == '"') { for (de++; *de && *de != '"' && *de != '\n'; de++) if (*de == '\\' && de[1]) de++; if (*de != '"') return false; continue; }
        if (*de == '(' || *de == '[') depth++;
        else if (*de == ')' && depth > 0) depth--;
        else if (*de == ']') { if (depth == 0) break; depth--; }
    }
    if (*de != ']') return false;
    int dl = (int)(de - d);
    while (dl > 0 && d[dl - 1] == ' ') dl--;
    /* The key back to the `[`, and the map's name before it. */
    /* Nested brackets in the key, `scores[parts[0], default: []]`, were read
     * from the inner `[`: "`get(parts, 0], [])`" (a model tester's Swift
     * series, walked ahead of round 603). */
    const char *lb = comma - 1;
    bool inText = false;
    int bdepth = 0;
    for (; lb > src && *lb != '\n'; lb--) {
        if (*lb == '"') inText = !inText;
        if (inText) continue;
        if (*lb == ']' || *lb == ')') bdepth++;
        else if (*lb == '(' && bdepth > 0) bdepth--;
        else if (*lb == '[') { if (bdepth == 0) break; bdepth--; }
    }
    if (*lb != '[') return false;
    const char *k0 = lb + 1, *k1 = comma;
    while (k0 < k1 && *k0 == ' ') k0++;
    while (k1 > k0 && k1[-1] == ' ') k1--;
    const char *b = lb;
    while (b > src && (isalnum((unsigned char)b[-1]) || b[-1] == '_' || b[-1] == '.')) b--;
    int bl = (int)(lb - b), kl = (int)(k1 - k0);
    if (bl <= 0 || bl > 40 || kl <= 0 || kl > 40 || dl <= 0 || dl > 40) return false;
    const char *op = de + 1;
    while (*op == ' ') op++;
    int w;
    if ((op[0] == '+' || op[0] == '-' || op[0] == '*') && op[1] == '=') {
        const char *v = op + 2;
        while (*v == ' ') v++;
        int vl = 0;
        while (v[vl] && v[vl] != '\n' && v[vl] != ';' && vl < 40) vl++;
        while (vl > 0 && v[vl - 1] == ' ') vl--;
        if (vl <= 0 || vl >= 40) return false;
        w = snprintf(hint, n, "Aether has no `default:` in an index: write `%.*s[%.*s] = get(%.*s, %.*s, %.*s) %c %.*s;`.",
                     bl, b, kl, k0, bl, b, kl, k0, dl, d, op[0], vl, v);
    } else if (strncmp(op, ".append(", 8) == 0) {
        /* `scores[k, default: []].append(n)`: the list with `n` added, put back. */
        const char *v = op + 8, *ve = v;
        int vd = 0;
        for (; *ve && *ve != '\n'; ve++) {
            if (*ve == '(' || *ve == '[') vd++;
            else if (*ve == ']') vd--;
            else if (*ve == ')') { if (vd == 0) break; vd--; }
        }
        int vl = (int)(ve - v);
        if (*ve != ')' || vl <= 0 || vl >= 40) return false;
        w = snprintf(hint, n, "Aether has no `default:` in an index: write `%.*s[%.*s] = get(%.*s, %.*s, %.*s) + [%.*s];`.",
                     bl, b, kl, k0, bl, b, kl, k0, dl, d, vl, v);
    } else {
        w = snprintf(hint, n, "Aether has no `default:` in an index: a map read with a default is `get(%.*s, %.*s, %.*s)`.",
                     bl, b, kl, k0, dl, d);
    }
    return w > 0 && (size_t)w < n;
}

static const char *aetherPostfixReceiverTypeName(AetherParser *p, AST *node) {
    if (!node || node->type != AST_VARIABLE || !node->token || !node->token->value) return NULL;
    return bindingTableGet(p->bindings, node->token->value, strlen(node->token->value));
}

/* The tuple signature of `e`'s value: a direct call to a tuple-return fn, or a
 * variable bound to one (`let t = f();`, `let t: (A, B) = f();`). NULL when `e`
 * is not a tuple. */
const AetherTupleSig *aetherTupleSigOfExpr(AetherParser *p, AST *e) {
    if (!p || !e) return NULL;
    if (e->type == AST_PROCEDURE_CALL && e->token && e->token->value &&
        (!e->left || strchr(e->token->value, '.'))) /* D118: a method, `Type.method` */
        return tupleTableGet(p->tuples, e->token->value, strlen(e->token->value));
    int typeId = 0;
    const char *tn = aetherPostfixReceiverTypeName(p, e);
    if (tn && aetherParseSyntheticTupleTypeId(tn, &typeId))
        return tupleTableGetByTypeId(p->tuples, typeId);
    return NULL;
}

static ReaTokenType aetherPeekNextTokenType(AetherParser *p);

/* The receiver of `recv.name(...)` as the hint should spell it: a variable or a
 * `a.b` field chain as written, anything else the placeholder for its type
 * (`s`, `xs`, `n`, `x`, `b`). */
static void aetherReceiverText(const AST *recv, const char *recvType, char *buf, size_t n) {
    if (recv && recv->type == AST_VARIABLE && recv->token && recv->token->value &&
        strcasecmp(recv->token->value, "myself") != 0 && strcasecmp(recv->token->value, "my") != 0) {
        snprintf(buf, n, "%s", recv->token->value);
        return;
    }
    if (recv && recv->type == AST_FIELD_ACCESS && recv->token && recv->token->value &&
        recv->left && recv->left->type == AST_VARIABLE && recv->left->token &&
        recv->left->token->value) {
        const char *base = recv->left->token->value;
        if (strcasecmp(base, "myself") == 0 || strcasecmp(base, "my") == 0) base = "self";
        snprintf(buf, n, "%s.%s", base, recv->token->value);
        return;
    }
    const char *t = recvType ? recvType : "";
    const char *ph = "x";
    if (aetherTypeNameIsArray(t)) ph = "xs";
    else if (strcmp(t, "Text") == 0 || strcmp(t, "String") == 0) ph = "s";
    else if (strcmp(t, "Int") == 0) ph = "n";
    else if (strcmp(t, "Bool") == 0) ph = "b";
    snprintf(buf, n, "%s", ph);
}

/* A `!` that opens a Rust macro's brackets, `vec![`, `println! (`. */
static bool aetherBangOpensMacro(const char *bang) {
    const char *c = bang + 1;
    while (*c == ' ' || *c == '\t') c++;
    return *c == '(' || *c == '[' || *c == '{';
}

static AST *parsePostfix(AetherParser *p, AST *base) {
    AST *node = base;
    while (p->current.type == REA_TOKEN_DOT || p->current.type == REA_TOKEN_LEFT_BRACKET ||
           aetherIsTupleIndexToken(&p->current)) {
        if (aetherIsTupleIndexToken(&p->current)) {
            /* Tuple field index: `t.0`, `t.1`, ... on a tuple-typed variable.
             * The rea lexer folds the dot and digits into one NUMBER token
             * (see aetherIsTupleIndexToken); there is no separate DOT token
             * to consume. Lower to the exact same AST_FIELD_ACCESS(recv,
             * "item<N>") shape destructuring already builds
             * (parseLetTupleDestructure), so semantic analysis and codegen
             * need no tuple-specific handling.
             *
             * Only a bare variable receiver is supported: chaining directly
             * onto a call result (`pair().0`) parses and passes semantic
             * analysis (resolveExprClass in rea's shared semantic.c has no
             * case for AST_PROCEDURE_CALL receivers), but pscal-core's
             * codegen (getRecordTypeFromExpr in compiler.c) also has no path
             * from a call expression to its record type, so it fails deep in
             * codegen with a confusing "Unknown field 'item0'" -- worse than
             * a clean rejection. Fixing that needs changes to how ordinary
             * (non-tuple) call expressions carry their return type through
             * codegen generally, which is out of scope here; reject early
             * with an actionable message instead. `let t = pair(); t.0;`
             * (now legal -- see the removed direct-bind rejection in
             * parseLetDeclAfterKeyword) is the supported workaround. */
            int idxLine = p->current.line;
            const char *digits = p->current.start + 1;
            size_t digitLen = p->current.length - 1;
            long index = 0;
            bool indexOverflowed = (digitLen > 9); /* generously more digits than any real tuple has */
            if (!indexOverflowed) {
                for (size_t i = 0; i < digitLen; i++) index = index * 10 + (digits[i] - '0');
            }

            /* D118: `pair().0` reads the tuple through a temp. */
            if (node->type == AST_PROCEDURE_CALL) {
                AST *lifted = aetherLiftCallResult(p, node, idxLine);
                if (lifted) node = lifted;
            }
            if (node->type != AST_VARIABLE) {
                char detail[200];
                if (node->type == AST_PROCEDURE_CALL && !aetherNoCallBefore(p, node))
                    snprintf(detail, sizeof(detail),
                             "tuple index .%.*s cannot be read straight off a call that comes after another "
                             "call in the same statement: the calls would run out of order.",
                             (int)digitLen, digits);
                else
                    snprintf(detail, sizeof(detail),
                             "tuple index .%.*s access is only supported on a variable, not directly on a call result.",
                             (int)digitLen, digits);
                reportAetherAstError(aetherSemanticGetSourcePath(), idxLine, "tuple", detail,
                                     "bind the call first, for example `let t = pair(); t.0;`.");
                p->hadError = true;
                aetherAdvance(p); /* consume the folded '.N' token so parsing can continue */
                continue;
            }

            const char *recvTypeName = aetherPostfixReceiverTypeName(p, node);
            int tupleTypeId = 0;
            const AetherTupleSig *sig = NULL;
            if (recvTypeName && aetherParseSyntheticTupleTypeId(recvTypeName, &tupleTypeId)) {
                sig = tupleTableGetByTypeId(p->tuples, tupleTypeId);
            }
            if (!sig && recvTypeName && recvTypeName[0] == '(' && !p->forwardScan) {
                g_aetherForeignTupleSlot = true;
            }
            /* `x.0` on an Int, a Text, an array or a map lowered to the field
             * `item0` and drew "identifier 'item0' not in scope", a name no
             * program has (a model tester, 2026-12-01). Only these plain types
             * are judged: a record or an unknown binding keeps the old path. */
            bool recvArray = recvTypeName && aetherTypeNameIsArray(recvTypeName);
            bool recvMap = recvTypeName && strncmp(recvTypeName, "Map[", 4) == 0;
            bool recvText = recvTypeName && strcmp(recvTypeName, "Text") == 0;
            bool recvScalar = recvTypeName && (strcmp(recvTypeName, "Int") == 0 ||
                                               strcmp(recvTypeName, "Real") == 0 ||
                                               strcmp(recvTypeName, "Bool") == 0);
            /* A record (not one with a field really named `item0`). */
            bool recvRecord = false;
            if (!sig && recvTypeName && !recvArray && !recvMap && !recvText && !recvScalar &&
                !tupleTypeId && p->fieldTypes && strlen(recvTypeName) < 80 &&
                (isalpha((unsigned char)recvTypeName[0]) || recvTypeName[0] == '_')) {
                char slotKey[128];
                VarType rvt = TYPE_UNKNOWN;
                const char *rn = NULL;
                snprintf(slotKey, sizeof(slotKey), "%s.item%.*s", recvTypeName, (int)digitLen, digits);
                if (!mapAetherType(recvTypeName, strlen(recvTypeName), &rn, &rvt) &&
                    !bindingTableGet(p->fieldTypes, slotKey, strlen(slotKey))) {
                    AST *declared = lookupType(recvTypeName);
                    recvRecord = declared != NULL;
                    releaseTransientTypeNode(declared);
                }
            }
            if (!sig && recvRecord) {
                const char *var = node->token && node->token->value ? node->token->value : "x";
                char detail[256];
                snprintf(detail, sizeof(detail), "`%.60s.%.*s` reads a tuple slot, and '%.60s' is a %.60s, "
                         "not a tuple.", var, (int)digitLen, digits, var, recvTypeName);
                reportAetherAstError(aetherSemanticGetSourcePath(), idxLine, "tuple", detail,
                                     "read a record's field by its name.");
                p->hadError = true;
                aetherAdvance(p);
                continue;
            }
            if (!sig && (recvArray || recvMap || recvText || recvScalar)) {
                const char *var = node->token && node->token->value ? node->token->value : "x";
                if (strncmp(var, "__aether_post_", 14) == 0) var = "result";
                char detail[256];
                char hint[200];
                char what[24];
                if (recvArray) snprintf(what, sizeof(what), "an array");
                else if (recvMap) snprintf(what, sizeof(what), "a map");
                else snprintf(what, sizeof(what), "%s %s",
                              strcmp(recvTypeName, "Int") == 0 ? "an" : "a", recvTypeName);
                snprintf(detail, sizeof(detail),
                         "`%s.%.*s` reads a tuple slot, and '%s' is %s, not a tuple.",
                         var, (int)digitLen, digits, var, what);
                if (recvArray || recvText) {
                    snprintf(hint, sizeof(hint), "index it with brackets: `%s[%.*s]`.",
                             var, (int)digitLen, digits);
                } else if (recvMap) {
                    snprintf(hint, sizeof(hint), "read a map by key: `%s[key]`.", var);
                } else {
                    snprintf(hint, sizeof(hint),
                             "only a tuple has `.0`, `.1`: a value from a fn that returns `(A, B)`.");
                }
                reportAetherAstError(aetherSemanticGetSourcePath(), idxLine, "tuple", detail, hint);
                p->hadError = true;
                aetherAdvance(p); /* consume the folded '.N' token so parsing can continue */
                continue;
            }
            if (sig && (indexOverflowed || (size_t)index >= sig->itemCount)) {
                char detail[160];
                char hint[96];
                snprintf(detail, sizeof(detail),
                         "tuple index .%.*s is out of range (tuple has %zu element%s).",
                         (int)digitLen, digits, sig->itemCount, sig->itemCount == 1 ? "" : "s");
                snprintf(hint, sizeof(hint), "valid indices are .0 through .%zu.",
                         sig->itemCount - 1);
                reportAetherAstError(aetherSemanticGetSourcePath(), idxLine, "tuple", detail, hint);
                p->hadError = true;
            }

            char fieldName[32];
            if (indexOverflowed) {
                snprintf(fieldName, sizeof(fieldName), "item%.*s", (int)digitLen, digits);
            } else {
                snprintf(fieldName, sizeof(fieldName), "item%ld", index);
            }
            Token *nameTok = newToken(TOKEN_IDENTIFIER, fieldName, idxLine, 0);
            aetherAdvance(p); /* consume the folded '.N' token */
            AST *fieldVar = newASTNode(AST_VARIABLE, nameTok);
            AST *fa = newASTNode(AST_FIELD_ACCESS, nameTok);
            setLeft(fa, node);
            setRight(fa, fieldVar);
            node = fa;
            continue;
        }
        if (p->current.type == REA_TOKEN_LEFT_BRACKET) {
            /* array index: base[expr] -> AST_ARRAY_ACCESS (rea parseArrayAccess). */
            int openLine = p->current.line;
            aetherAdvance(p); /* consume '[' */
            if (p->current.type == REA_TOKEN_RIGHT_BRACKET) {
                /* `xs[]` has no index. It used to build an ARRAY_ACCESS with a
                 * NULL index child, which read whatever operand was pushed
                 * before it (a plausible value, exit 0) or crashed in a loop. */
                aetherAdvance(p); /* consume ']' */
                bool assigns = (p->current.type == REA_TOKEN_EQUAL);
                if (!p->hadError) {
                    reportAetherAstError(aetherSemanticGetSourcePath(), openLine, "parser",
                            "empty index `[]`: an index expression is required.",
                            assigns ? "to append, write `xs = xs + [v];`; to set an element, "
                                      "write `xs[i] = v;`."
                                    : "write `xs[i]` with an Int index (0-based).");
                }
                p->hadError = true;
                freeAST(node);
                return NULL;
            }
            /* `xs[..b]` starts at 0: the open start is a literal 0. */
            bool openStart = (p->current.type == AE_TOKEN_DOTDOT);
            AST *index = openStart
                             ? aetherBuildIntConst(0, p->current.line) : parseExpr(p);
            if (!index && p->current.type != AE_TOKEN_DOTDOT) {
                aetherReportMissingExpr(p, "as the index");
                freeAST(node);
                return NULL;
            }
            /* TOON-001 / MS-001: `[i]` or `[a..b]` on an opaque handle
             * (aetherCheckHandleIndex, ast_checks.c). */
            if (aetherCheckHandleIndex(p, node, openLine,
                                       p->current.type == AE_TOKEN_DOTDOT)) {
                if (index) freeAST(index);
                freeAST(node);
                return NULL;
            }
            if (p->current.type == AE_TOKEN_DOTDOT && index) {
                char *mt = aetherMapTypeNameOfExpr(p, node);
                if (mt) {
                    reportAetherAstErrorWithCode(openLine, "TYPE-001",
                            "a map has no slices: index it with a Text key, `m[k]`.",
                            "to visit some keys, loop over `keys(m)` and test each one.");
                    free(mt);
                    p->hadError = true;
                    freeAST(index);
                    freeAST(node);
                    return NULL;
                }
            }
            if (p->current.type == AE_TOKEN_DOTDOT) {
                /* Slice sugar: base[lo..hi]. NOT a first-class Range value --
                 * docs/ideas_and_todo.md's array-slicing entry explicitly
                 * endorses sugar scoped to indexing brackets over introducing
                 * one, matching the no-closures decision's spirit (avoid a
                 * construct that can float around ambiguously). Lowered
                 * below to a hoisted temp-array decl + copy loop. */
                ReaToken dots = p->current;
                aetherAdvance(p); /* consume '..' */
                aetherNoteOperator(p, &dots);
                /* High bound via parseAdd, not parseExpr, mirroring
                 * parseLoopRange's documented rationale: full parseExpr would
                 * over-consume into &&/comparison operators (`xs[a..b && c]`
                 * silently becoming `xs[a..(b && c)]`). The low bound above
                 * doesn't need the same guard: '..' isn't a valid expression
                 * continuation for any parse rule, so parseExpr(p) for `a`
                 * already stops cleanly at it. */
                /* `xs[a..]` runs to the end: hi stays NULL and buildArraySlice
                 * supplies `length(xs)`. `xs[..]` (no bound at all) is refused:
                 * a whole copy is `let ys = xs;`. */
                bool openEnd = (p->current.type == REA_TOKEN_RIGHT_BRACKET);
                if (openStart && openEnd) {
                    if (!p->hadError) {
                        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                                "a slice needs at least one bound: `xs[a..]`, `xs[..b]` or `xs[a..b]`.",
                                "to copy the whole array or Text, assign it: `let ys = xs;`.");
                    }
                    p->hadError = true;
                    freeAST(index);
                    freeAST(node);
                    return NULL;
                }
                AST *hi = openEnd ? NULL : parseAdd(p);
                if (p->current.type == REA_TOKEN_RIGHT_BRACKET) {
                    aetherAdvance(p);
                } else if (!p->hadError) {
                    char msg[104];
                    snprintf(msg, sizeof(msg),
                            "expected ']' to close slice expression (opened at line %d).", openLine);
                    reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser", msg, NULL);
                    p->hadError = true;
                }
                if (!index || (!hi && !openEnd) || p->hadError) {
                    if (index) freeAST(index);
                    if (hi) freeAST(hi);
                    freeAST(node);
                    return NULL;
                }
                /* `xs[a..b] = ys;` wrote into the slice's copy and left `xs` as
                 * it was, without a word (1.1 too; a model's in-place quicksort,
                 * the 2026-12-05-26 replay). A warning: it ran (D75). */
                if (!p->forwardScan && (p->current.type == REA_TOKEN_EQUAL ||
                                        p->current.type == REA_TOKEN_PLUS_EQUAL ||
                                        p->current.type == REA_TOKEN_MINUS_EQUAL)) {
                    char baseText[96] = "xs";
                    const AST *b = node;
                    if (b && b->type == AST_VARIABLE && b->token && b->token->value && strlen(b->token->value) < 40)
                        snprintf(baseText, sizeof(baseText), "%s",
                                 strcmp(b->token->value, "myself") == 0 ? "self" : b->token->value);
                    else if (b && b->type == AST_FIELD_ACCESS && b->token && b->token->value && b->left &&
                             b->left->type == AST_VARIABLE && b->left->token && b->left->token->value &&
                             strlen(b->left->token->value) + strlen(b->token->value) < 80)
                        snprintf(baseText, sizeof(baseText), "%s.%s",
                                 strcmp(b->left->token->value, "myself") == 0 ? "self" : b->left->token->value,
                                 b->token->value);
                    char detail[420];
                    snprintf(detail, sizeof(detail),
                             "a slice is a new copy, so writing to `%s[a..b]` changes only the copy and "
                             "leaves `%s` as it was. Set its elements one by one (`%s[i] = v;` in a loop), "
                             "or rebuild it: `%s = %s[..a] + ys + %s[b..];`.",
                             baseText, baseText, baseText, baseText, baseText, baseText);
                    aetherSemanticReportCoded("ARR-001", "array-mutation", openLine, detail, 0);
                }
                node = aetherHoistCallReceivers(p, node);     /* `get(m, k, d).xs[a..b]` */
                node = aetherMapHoistFieldReceivers(p, node); /* `m[k].xs[a..b]` */
                node = buildArraySlice(p, node, index, hi, openLine);
                if (!node) { p->hadError = true; return NULL; }
                continue;
            }
            if (p->current.type == REA_TOKEN_RIGHT_BRACKET) {
                aetherAdvance(p);
            } else if (!p->hadError) {
                char msg[96], defHint[320];
                snprintf(msg, sizeof(msg), "expected ']' to close index expression (opened at line %d).", openLine);
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser", msg,
                                     p->current.type == REA_TOKEN_COLON
                                         ? "a part of a list or a Text is written `xs[a..b]`."
                                     : p->current.type == REA_TOKEN_COMMA && aetherSwiftDefaultIndexHint(p, defHint,
                                                                                                         sizeof(defHint))
                                         ? defHint
                                     : p->current.type == REA_TOKEN_COMMA
                                         ? "a list in a list is read with two pairs of brackets: `xs[i][j]`." : NULL);
                p->hadError = true;
            }
            /* D68: `m[k]` on a map reads through aether_map_get. */
            {
                char *mt = aetherMapTypeNameOfExpr(p, node);
                if (mt) {
                    node = aetherBuildMapGet(p, node, index, mt, openLine);
                    free(mt);
                    continue;
                }
            }
            /* ARR-002: a second index applied to a variable declared with only
             * one `[]` (aetherCheckArrayRankIndex, ast_checks.c). */
            if (aetherCheckArrayRankIndex(p, node, openLine)) {
                freeAST(index);
                freeAST(node);
                return NULL;
            }
            AST *acc = newASTNode(AST_ARRAY_ACCESS, NULL);
            setLeft(acc, node);
            addChild(acc, index);
            setTypeAST(acc, TYPE_UNKNOWN);
            node = acc;
            continue;
        }
        /* DOT */
        aetherAdvance(p); /* consume '.' */
        if (!aetherTokenIsIdentifierLike(&p->current)) break;
        Token *nameTok = copyNameToken(p);
        if (!nameTok) break;
        aetherAdvance(p); /* consume member name */
        /* Swift's `Double.pi`, Java's `Math.PI`, Python's `math.pi`: told the
         * conversions or the math functions, with no pi (a Swift walk ahead
         * of round 623). */
        if (node && node->type == AST_VARIABLE && node->token && node->token->value && nameTok->value &&
            (strcmp(nameTok->value, "pi") == 0 || strcmp(nameTok->value, "PI") == 0) &&
            p->current.type != REA_TOKEN_LEFT_PAREN && !p->hadError &&
            !(p->bindings && bindingTableGet(p->bindings, node->token->value, strlen(node->token->value)))) {
            const char *bn = node->token->value;
            if (strcmp(bn, "Double") == 0 || strcmp(bn, "Float") == 0 || strcmp(bn, "CGFloat") == 0 ||
                strcmp(bn, "Math") == 0 || strcmp(bn, "math") == 0 || strcmp(bn, "Float64") == 0) {
                char detail[96];
                snprintf(detail, sizeof(detail), "`%.40s.%s` is not Aether: there is no pi constant.", bn,
                         nameTok->value);
                reportAetherAstErrorWithCode(nameTok->line, "SCOPE-001", detail,
                                             "name it once, `let pi: Real = 4.0 * arctan(1.0);`, and use `pi`.");
                freeToken(nameTok);
                freeAST(node);
                p->hadError = true;
                return NULL;
            }
        }
        /* `.len` property (not a call) -> length(<receiver>). The rewriter lowers
         * `<chain>.len` to `length(<chain>)` for both Text (via string_len) and
         * array receivers (translate.c ~5137); both alias to `length`, so the AST
         * is the same regardless of receiver type. Only the property form (no
         * following '(') is rewritten; `x.len(...)` stays a method call.
         *
         * EXCEPT when the receiver is a user record/class instance: there `.len`
         * is a field read (the rewriter leaves `rec.len` as a field access). Detect
         * a bare variable whose declared type is a user type and skip the lowering
         * so it falls through to the field-access path below. */
        bool recvIsUserRecord = false;
        if (node->type == AST_VARIABLE && node->token && node->token->value) {
            const char *rty = bindingTableGet(p->bindings, node->token->value,
                                              strlen(node->token->value));
            if (rty) {
                VarType rvt = TYPE_UNKNOWN; const char *rrn = NULL;
                if (!mapAetherType(rty, strlen(rty), &rrn, &rvt)) {
                    AST *rtyNode = lookupType(rty);
                    if (rtyNode) {
                        recvIsUserRecord = true;
                        releaseTransientTypeNode(rtyNode);
                    }
                }
            }
        }
        /* W6-05 (D7 class 1): the bare `.length` property on a receiver whose
         * type is positively an array or Text lowers to length(recv) too. A
         * POSITIVE guard (the receiver's own type), never "not a user record":
         * `self.length`, `rs[0].length` and `p.seg.length` stay field reads. */
        char *recvTypeName = (!recvIsUserRecord) ? inferLetTypeName(p, node) : NULL;
        /* `self.len` and `rs[0].len` with a record receiver are field reads too
         * (W6-05 fixes the `.len` misfire the negative guard above missed). */
        if (!recvIsUserRecord && node->type == AST_VARIABLE && node->token &&
            node->token->value && strcasecmp(node->token->value, "myself") == 0 &&
            p->currentClassName)
            recvIsUserRecord = true;
        if (!recvIsUserRecord && recvTypeName && !aetherIsBuiltinValueTypeName(recvTypeName)) {
            VarType rvt = TYPE_UNKNOWN; const char *rrn = NULL;
            if (!mapAetherType(recvTypeName, strlen(recvTypeName), &rrn, &rvt)) {
                AST *rtyNode = lookupType(recvTypeName);
                if (rtyNode && rtyNode->type == AST_RECORD_TYPE) recvIsUserRecord = true;
                releaseTransientTypeNode(rtyNode);
            }
        }
        /* D68: a map has `.length` / `.len` like an array; anything else is a
         * method spelling with a hint naming the function (D71). */
        if (!recvIsUserRecord && recvTypeName && aetherTypeNameIsMap(recvTypeName) &&
            nameTok->value) {
            bool isLen = strcmp(nameTok->value, "len") == 0 || strcmp(nameTok->value, "length") == 0;
            if (isLen) {
                free(recvTypeName);
                if (p->current.type == REA_TOKEN_LEFT_PAREN) {
                    AST *discard = parseArgList(p);
                    if (discard) freeAST(discard);
                }
                int lline = nameTok->line;
                freeToken(nameTok);
                Token *lenTok = newToken(TOKEN_IDENTIFIER, "aether_map_length", lline, 0);
                AST *call = newASTNode(AST_PROCEDURE_CALL, lenTok);
                freeToken(lenTok);
                addChild(call, node);
                setTypeAST(call, TYPE_INT64);
                node = call;
                continue;
            }
            {
                char recvWritten[96];
                aetherReceiverText(node, recvTypeName, recvWritten, sizeof(recvWritten));
                aetherSetBuiltinMethodRecv(recvWritten);
            }
            aetherCheckBuiltinMethod(p, recvTypeName, nameTok->value,
                                     p->current.type == REA_TOKEN_LEFT_PAREN, false, NULL,
                                     nameTok->line);
            aetherSetBuiltinMethodRecv(NULL);
            free(recvTypeName);
            freeToken(nameTok);
            freeAST(node);
            p->hadError = true;
            return NULL;
        }
        bool recvIsArrayOrText = recvTypeName &&
            (aetherTypeNameIsArray(recvTypeName) || strcmp(recvTypeName, "Text") == 0 ||
             strcmp(recvTypeName, "String") == 0);
        if (!recvIsUserRecord && nameTok->value &&
            (strcmp(nameTok->value, "len") == 0 ||
             (strcmp(nameTok->value, "length") == 0 &&
              (p->current.type == REA_TOKEN_LEFT_PAREN || recvIsArrayOrText)))) {
            free(recvTypeName);
            /* `.len`, `.len()` and `.length()` are all the `length` builtin alias.
             * The builtin pre-pass rewrites `len(` -> `length(`, so the method-call
             * form arrives here as `length`; translate.c lowers all of these to
             * length(receiver). They must NOT mangle to <Type>.len|length (len/length
             * is a builtin, not a user method): once params/let-arrays carry a type the
             * mangled call `Int[].length` was undefined at runtime. The bare `.length`
             * property (no `(`) is left as a field access so a record field named
             * `length` is untouched. Swallow any arg list and emit length(receiver). */
            if (p->current.type == REA_TOKEN_LEFT_PAREN) {
                AST *discard = parseArgList(p);
                if (discard) freeAST(discard);
            }
            freeToken(nameTok);
            Token *lenTok = newToken(TOKEN_IDENTIFIER, "length", node->token ? node->token->line : p->current.line, 0);
            AST *call = newASTNode(AST_PROCEDURE_CALL, lenTok);
            addChild(call, node);
            setTypeAST(call, TYPE_INTEGER);
            node = call;
            continue;
        }
        /* W6-05: `.size` / `.count` (and other foreign members) on a builtin-typed
         * receiver, before rea reports "'size' not in scope". */
        bool propReported = false;
        if (p->current.type != REA_TOKEN_LEFT_PAREN && recvTypeName) {
            char recvWritten[96];
            aetherReceiverText(node, recvTypeName, recvWritten, sizeof(recvWritten));
            aetherSetBuiltinMethodRecv(recvWritten);
            propReported = aetherCheckBuiltinMethod(p, recvTypeName, nameTok->value, false, false, NULL,
                                                    nameTok->line);
            aetherSetBuiltinMethodRecv(NULL);
        }
        if (propReported) {
            free(recvTypeName);
            freeToken(nameTok);
            freeAST(node);
            return NULL;
        }
        free(recvTypeName);
        recvTypeName = NULL;
        if (p->current.type == REA_TOKEN_LEFT_PAREN && aetherIsMapGet(node)) {
            /* D68: `m[k].method()` on a stored record. */
            node = aetherMapHoistRead(p, node, nameTok->line);
            if (!node) { freeToken(nameTok); return NULL; }
        }
        /* `get(m, k, d).method()`, `values(m)[0].method()`. */
        if (p->current.type == REA_TOKEN_LEFT_PAREN) node = aetherBindCallRecord(p, node, nameTok->line);
        if (p->current.type == REA_TOKEN_LEFT_PAREN) {
            /* method call recv.method(args). */
            const char *cls = NULL;
            if (node->type == AST_VARIABLE && node->token && node->token->value &&
                (strcasecmp(node->token->value, "myself") == 0 ||
                 strcasecmp(node->token->value, "my") == 0)) {
                cls = p->currentClassName;
            } else if (node->type == AST_NEW && node->token && node->token->value) {
                cls = node->token->value;
            } else if (node->type == AST_VARIABLE && node->token && node->token->value) {
                /* Bare variable receiver: resolve its declared type from the
                 * binding table and mangle to Type.method, exactly as the
                 * rewriter does (it composes <receiver-type>.<method>). */
                cls = bindingTableGet(p->bindings, node->token->value,
                                      strlen(node->token->value));
            } else if (node->type == AST_PROCEDURE_CALL && node->token && node->token->value) {
                /* Chained call receiver (`f.self_ref().mkdir(...)`): `node` is
                 * itself a previously-resolved call whose (possibly-mangled)
                 * name was recorded in funcReturns -> Aether return type when
                 * its own declaration was parsed (forward-scanned before this
                 * pass runs, so declaration order doesn't matter). Look that up
                 * to get the receiver type for THIS call, so the chain resolves
                 * recursively no matter how many calls deep it goes -- without
                 * this, a chained call fell back to an unmangled bare name and
                 * could false-positive against a same-named builtin (FX-001). */
                cls = bindingTableGet(p->funcReturns, node->token->value,
                                      strlen(node->token->value));
            }
            char *chainCls = cls ? NULL : aetherChainReceiverType(p, node, nameTok->value);
            if (chainCls) cls = chainCls;
            /* Only mangle for user class/record receivers. A builtin-typed
             * receiver (Int/Real/Text/Bool/...) has no user methods, so e.g.
             * `pct.toInt()` must stay an unmangled call -- `Real.toInt` would be an
             * undefined global; the rewriter leaves `pct.toInt()` as written. */
            bool clsIsBuiltin = false;
            if (cls) {
                VarType cvt = TYPE_UNKNOWN; const char *crn = NULL;
                /* An array type (`Int[]`, `P[]`) is builtin too: `xs.m()` must not
                 * mangle to `Int[].m` (W6-05). */
                clsIsBuiltin = mapAetherType(cls, strlen(cls), &crn, &cvt) ||
                               aetherTypeNameIsArray(cls);
            }
            /* W6-05: a method on Int/Real/Text/Bool or an array is a coded
             * SCOPE-001 unless it is a UFCS call of something callable (a user
             * fn or extension method, a module export, a builtin). */
            /* Any other receiver (`xs[0].toString()`, `p.x.round_to(1)`) is typed
             * from its array or record field. */
            char *elemCls = !cls ? aetherInferSliceBaseTypeName(p, node) : NULL;
            const char *checkCls = cls ? cls : elemCls;
            if (checkCls && aetherIsBuiltinValueTypeName(checkCls) && nameTok->value) {
                const char *cls = checkCls;
                const char *mname = nameTok->value;
                const char *mcanon = aliasBuiltinName(mname);
                char ext[192];
                snprintf(ext, sizeof(ext), "%s.%s", cls, mname);
                bool topLevelFn = aetherAstIsTopLevelUserFunction(mname);
                bool extMethod = p->funcReturns &&
                                 bindingTableGet(p->funcReturns, ext, strlen(ext));
                /* A nested fn (D62) is lifted under another name and only its
                 * direct calls are rewritten, so `xs.helper()` never reaches it:
                 * that too is SCOPE-001 naming `helper(xs, ...)`. */
                bool nestedFn = !topLevelFn && !extMethod && aetherIsNestedFnName(p, mname);
                bool userCallable =
                    !nestedFn &&
                    (topLevelFn || extMethod ||
                     (p->funcReturns && bindingTableGet(p->funcReturns, mname, strlen(mname))));
                /* The UFCS call keeps the name as written: only a direct `name(`
                 * call goes through aliasBuiltinName. So `x.round_to(1)` reached
                 * the backend as `round_to`, which no builtin answers to, and
                 * died at run time ("Undefined global variable"). A builtin known
                 * only by its alias (the modern surface, D56-D67) is a function:
                 * SCOPE-001 naming the call form. A builtin that answers to the
                 * written name (`s.trim()`, `n.abs()`) stays UFCS. */
                bool nativeBuiltin = getVmBuiltinID(mname) >= 0;
                bool aliasOnlyBuiltin = !userCallable && !nativeBuiltin && mcanon &&
                                        strcmp(mcanon, mname) != 0 &&
                                        getVmBuiltinID(mcanon) >= 0;
                char callForm[192];
                callForm[0] = '\0';
                if (aliasOnlyBuiltin || nestedFn) {
                    char recvText[96];
                    aetherReceiverText(node, cls, recvText, sizeof(recvText));
                    bool noArgs = p->current.type == REA_TOKEN_LEFT_PAREN &&
                                  aetherPeekNextTokenType(p) == REA_TOKEN_RIGHT_PAREN;
                    snprintf(callForm, sizeof(callForm), "write `%s(%s%s)`: %s, the value goes first",
                             mname, recvText, noArgs ? "" : ", ...",
                             nestedFn ? "a nested fn is called as a function"
                                      : "builtins are functions");
                }
                {
                    char recvWritten[96];
                    aetherReceiverText(node, cls, recvWritten, sizeof(recvWritten));
                    aetherSetBuiltinMethodRecv(recvWritten);
                }
                bool builtinMethodReported = aetherCheckBuiltinMethod(p, cls, mname, true,
                                             !nestedFn && (userCallable || nativeBuiltin),
                                             callForm[0] ? callForm : NULL, nameTok->line);
                aetherSetBuiltinMethodRecv(NULL);
                if (builtinMethodReported) {
                    free(chainCls);
                    free(elemCls);
                    freeToken(nameTok);
                    freeAST(node);
                    return NULL;
                }
            }
            free(elemCls);
            if (cls && !clsIsBuiltin) {
                size_t ln = strlen(cls) + 1 + strlen(nameTok->value) + 1;
                char *m = (char *)malloc(ln);
                if (m) {
                    snprintf(m, ln, "%s.%s", cls, nameTok->value);
                    free(nameTok->value);
                    nameTok->value = m;
                    nameTok->length = strlen(m);
                }
            }
            free(chainCls);
            AST *args = parseArgList(p);
            AST *call = newASTNode(AST_PROCEDURE_CALL, nameTok);
            setLeft(call, node);
            addChild(call, node);
            if (args && args->child_count > 0) {
                for (int i = 0; i < args->child_count; i++) {
                    addChild(call, args->children[i]);
                    args->children[i] = NULL;
                }
                args->child_count = 0;
            }
            if (args) freeAST(args);
            setTypeAST(call, TYPE_UNKNOWN);
            aetherNoteStmtCall(p, call);
            node = call;
        } else {
            /* A field read straight off `new T()` or a function call: the
             * backend said "L6: Compiler error: Unknown field 'tag'." for the
             * first, with no file or code, and rea "[SCOPE-001] identifier
             * 'tag' not in scope." for the second, though the field exists (a
             * model tester, 2026-12-01). Bind it first, as for a tuple. */
            /* An `aether_*` call is the parser's own lowering (`m["k"].f` reads
             * through aether_map_get), which aetherMapHoistFieldReceivers binds. */
            bool loweredCall = node->type == AST_PROCEDURE_CALL && node->token &&
                               node->token->value &&
                               strncmp(node->token->value, "aether_", 7) == 0;
            /* D118: `make_pt(3).x` reads the record through a temp. */
            if (!loweredCall && node->type == AST_PROCEDURE_CALL) {
                AST *lifted = aetherLiftCallResult(p, node, nameTok->line);
                if (lifted) node = lifted;
            }
            if (!p->detachedText && !loweredCall &&
                (node->type == AST_NEW || node->type == AST_PROCEDURE_CALL)) {
                const char *fname = nameTok && nameTok->value ? nameTok->value : "field";
                char msg[320], hint[320];
                if (node->type == AST_NEW) {
                    const char *tname = node->token && node->token->value ? node->token->value : "T";
                    snprintf(msg, sizeof(msg),
                             "a field cannot be read straight off `new %s(...)`: `.%s` needs a "
                             "named record.",
                             tname, fname);
                    snprintf(hint, sizeof(hint),
                             "bind it first: `let r: %s = new %s(); r.%s`.", tname, tname, fname);
                } else {
                    const char *cname = node->token && node->token->value ? node->token->value : "f";
                    char shown[160];
                    /* A method call carries `Type.method`; show `recv.method`. */
                    if (node->left && node->left->type == AST_VARIABLE && node->left->token &&
                        node->left->token->value) {
                        const char *dot = strrchr(cname, '.');
                        snprintf(shown, sizeof(shown), "%s.%s", node->left->token->value,
                                 dot ? dot + 1 : cname);
                        cname = shown;
                    }
                    if (!aetherNoCallBefore(p, node))
                        snprintf(msg, sizeof(msg),
                                 "a field cannot be read straight off a call that comes after another "
                                 "call in the same statement: `%s(...).%s` would run out of order.",
                                 cname, fname);
                    else
                        snprintf(msg, sizeof(msg),
                                 "a field cannot be read straight off a call: `%s(...).%s` needs the "
                                 "record in a variable first.",
                                 cname, fname);
                    snprintf(hint, sizeof(hint),
                             "bind it first: `let r = %s(...); r.%s`.", cname, fname);
                    /* Rust's `best.as_ref().unwrap().score`: binding the call
                     * met "method 'unwrap' is not defined" next (a model
                     * tester's Rust series, checked ahead of round 490). */
                    const char *meth = node->token && node->token->value ? strrchr(node->token->value, '.') : NULL;
                    meth = meth ? meth + 1 : (node->token && node->token->value ? node->token->value : "");
                    if (strcmp(meth, "unwrap") == 0 || strcmp(meth, "expect") == 0 ||
                        strcmp(meth, "unwrap_or") == 0 || strcmp(meth, "unwrap_or_default") == 0) {
                        const AST *r = node->left;
                        while (r && r->type == AST_PROCEDURE_CALL && r->left) r = r->left;
                        const char *rn = (r && r->type == AST_VARIABLE && r->token && r->token->value &&
                                          strlen(r->token->value) < 40) ? r->token->value : "x";
                        snprintf(msg, sizeof(msg), "Aether has no Option: `.%s()` is Rust's, and a record "
                                 "that may be unset is read directly.", meth);
                        snprintf(hint, sizeof(hint), "write `%s.%s`, once `%s != nil` has been tested.",
                                 rn, fname, rn);
                    }
                }
                reportAetherAstErrorWithCode(nameTok ? nameTok->line : p->current.line,
                                             "FIELD-002", msg, hint);
                p->hadError = true;
            }
            /* field access recv.field -> AST_FIELD_ACCESS(token=field, left=base,
             * right=AST_VARIABLE(field)). */
            if (nameTok && nameTok->value && !p->forwardScan) aetherDiagNoteFieldName(nameTok->value);
            AST *fieldVar = newASTNode(AST_VARIABLE, nameTok);
            AST *fa = newASTNode(AST_FIELD_ACCESS, nameTok);
            setLeft(fa, node);
            setRight(fa, fieldVar);
            node = fa;
        }
    }
    /* Kotlin's `p!!.name` and Swift's `p!.name`, "expected ')' to close argument
     * list" or "missing operator or `=` between `p` and `!`?" until now (a
     * walk-ahead of a model tester's Kotlin and Swift habits). A `!` right after
     * a value, not a macro's `vec![`, is never Aether. */
    if (p->current.type == REA_TOKEN_BANG && !p->hadError && !p->forwardScan && !p->detachedText &&
        p->current.start && p->prevStart && p->prevStart + p->prevLength == p->current.start &&
        p->current.start[1] != '=' && !aetherBangOpensMacro(p->current.start)) {
        bool twice = p->current.start[1] == '!';
        const char *after = p->current.start + (twice ? 2 : 1);
        char recv[96], shown[160], hint[320];
        /* The value as written: back from the `!` over names, dots and
         * bracketed arguments on this line, `find(ps)` or `ps[0].best`. */
        const char *src = p->lexer.source, *b = p->current.start;
        bool call = false;
        while (b > src && b[-1] != '\n' && p->current.start - b < 80) {
            char c = b[-1];
            if (isalnum((unsigned char)c) || c == '_' || c == '.') { b--; continue; }
            if (c == ')' || c == ']') {
                char open = c == ')' ? '(' : '[';
                int depth = 0;
                const char *q = b - 1;
                for (; q > src && *q != '\n'; q--) {
                    if (*q == c) depth++;
                    else if (*q == open && --depth == 0) break;
                }
                if (*q != open) break;
                if (c == ')') call = true;
                b = q;
                continue;
            }
            break;
        }
        int rl = (int)(p->current.start - b);
        if (rl > 0 && rl < 80) snprintf(recv, sizeof(recv), "%.*s", rl, b);
        else aetherReceiverText(node, NULL, recv, sizeof(recv));
        int fl = 0;
        if (*after == '.')
            while (fl < 40 && (isalnum((unsigned char)after[1 + fl]) || after[1 + fl] == '_')) fl++;
        /* a method call keeps its parentheses: `words[0].uppercased()`, not
         * `words[0].uppercased` (walked ahead of round 611) */
        if (fl > 0 && after[1 + fl] == '(') {
            int d = 0, k = 1 + fl;
            for (; after[k] && after[k] != '\n' && k < 1 + fl + 40; k++) {
                if (after[k] == '(') d++;
                else if (after[k] == ')' && --d == 0) break;
            }
            if (after[k] == ')') fl = k;
        }
        if (fl > 0) snprintf(shown, sizeof(shown), "%s.%.*s", recv, fl, after + 1);
        else snprintf(shown, sizeof(shown), "%s", recv);
        /* Kotlin's `counts[w]!! + 1`: a map read, whose key may be missing,
         * not a record that may be unset (a walk-ahead of a model tester's
         * Kotlin series). */
        const char *lb = NULL;
        size_t rlen = strlen(recv);
        if (fl == 0 && rlen > 2 && recv[rlen - 1] == ']') {
            int depth = 0;
            for (size_t i = rlen; i-- > 0;) {
                if (recv[i] == ']') depth++;
                else if (recv[i] == '[' && --depth == 0) { lb = recv + i; break; }
            }
            if (lb == recv || (lb && lb[-1] == ']')) lb = NULL;
            /* Only a map by its binding: `xs[0]!!` on a list keeps the
             * record advice. */
            if (lb) {
                char base[64];
                int bl = (int)(lb - recv);
                const char *ty = NULL;
                if (bl > 0 && bl < (int)sizeof(base)) {
                    snprintf(base, sizeof(base), "%.*s", bl, recv);
                    ty = p->bindings ? bindingTableGet(p->bindings, base, (size_t)bl) : NULL;
                }
                if (!ty || !aetherTypeNameIsMap(ty)) lb = NULL;
            }
        }
        if (lb)
            snprintf(hint, sizeof(hint), "write `%s`; when the key may be missing from a map, `get(%.*s, %.*s, 0)`.",
                     recv, (int)(lb - recv), recv, (int)(recv + rlen - 1 - lb - 1), lb + 1);
        else if (call)
            snprintf(hint, sizeof(hint), "write `%s`; for a record that may be unset, bind it first, "
                     "`let p = %s;`, then test `if p != nil { ... }`.", shown, recv);
        else
            snprintf(hint, sizeof(hint), "write `%s`; for a record that may be unset, test `if %s != nil { ... }` first.",
                     shown, recv);
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                twice ? "Aether has no `!!`: a value is used as it is."
                      : "Aether has no `!` after a value: a value is used as it is.", hint);
        p->hadError = true;
    }
    node = aetherHoistCallReceivers(p, node);
    /* D68: `m[k].f` read (not stored): bind the map read to a temp. */
    if (p->current.type != REA_TOKEN_EQUAL && p->current.type != REA_TOKEN_PLUS_EQUAL &&
        p->current.type != REA_TOKEN_MINUS_EQUAL && p->current.type != REA_TOKEN_STAR_EQUAL &&
        p->current.type != REA_TOKEN_SLASH_EQUAL && p->current.type != REA_TOKEN_PERCENT_EQUAL)
        node = aetherMapHoistFieldReceivers(p, node);
    return node;
}

/* new ClassName [ (args) ] [ { field: value, ... } ]  ->  AST_NEW
 * (token=ClassName, children=ctor args, extra=record-init compound, POINTER),
 * mirroring rea parseFactor's REA_TOKEN_NEW handling. */
static AST *parseNew(AetherParser *p) {
    aetherAdvance(p); /* consume 'new' */
    if (p->current.type != REA_TOKEN_IDENTIFIER) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected a class name after 'new'.", NULL);
        p->hadError = true;
        return NULL;
    }
    Token *clsTok = copyNameToken(p);
    if (!clsTok) return NULL;
    aetherAdvance(p); /* consume class name */
    /* `new Int[4]` (Java/C#'s sized array) used to compile as `(new Int)[4]`
     * and fail at run time with an uncoded "Pointer does not point to an array
     * for element access". */
    if (p->current.type == REA_TOKEN_LEFT_BRACKET) {
        char detail[200];
        /* `new Map[Text, Int]()` was told to write `[v; n]` (a model tester,
         * 2026-11-30): a map starts from a literal, like an array. */
        bool isMap = clsTok->value && strcasecmp(clsTok->value, "Map") == 0;
        if (isMap) {
            snprintf(detail, sizeof(detail),
                     "`new %s[...]()`: a map is not made with `new`.", clsTok->value);
        } else {
            snprintf(detail, sizeof(detail),
                     "`new %s[...]`: Aether has no sized array constructor.",
                     clsTok->value ? clsTok->value : "T");
        }
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail,
                                     isMap
                                         ? "start it empty with a literal: `let counts: Map[Text, Int] = {};`, "
                                           "or with its pairs: `{\"a\": 1}`."
                                         : "write `[v; n]` for n copies of a value: `let row: Int[] = [0; n];` "
                                           "(for records, grow `[]` in a loop).");
        p->hadError = true;
        freeToken(clsTok);
        return NULL;
    }
    AST *node = newASTNode(AST_NEW, clsTok);
    if (p->current.type == REA_TOKEN_LEFT_PAREN) {
        AST *args = parseArgListOf(p, false, clsTok->value);
        moveArgsOntoCall(node, args);
    }
    setTypeAST(node, TYPE_POINTER);
    if (p->current.type == REA_TOKEN_LEFT_BRACE) {
        AST *inits = parseRecordInitBlock(p);
        setExtra(node, inits);
    }
    return parsePostfix(p, node);
}

/* if c { a } else { b }  used in VALUE position  ->  AST_TERNARY, exactly the
 * shape rea's parseConditional builds for `((c) ? (a) : (b))` (the text the
 * rewriter's rewriteInlineIfExpression emits). token = TOKEN_IF "?",
 * left=cond, right=then, extra=else; type via resolveConditionalType. */
static AST *parseIfExpr(AetherParser *p) {
    int line = p->current.line;
    aetherAdvance(p); /* consume 'if' */
    AST *cond = parseExpr(p);
    if (!cond) { aetherReportMissingExpr(p, "as the if condition"); return NULL; }
    if (p->current.type != REA_TOKEN_LEFT_BRACE) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected '{' after if-expression condition.",
                isAetherKeyword(&p->current, "in")
                    ? "`in` tests a map's keys only: for a list or a Text write `contains(xs, v)`."
                    : aetherIfBodyHint(p) ? aetherIfBodyHint(p)
                    : "write `if c { a } else { b }`.");
        p->hadError = true;
        freeAST(cond);
        return NULL;
    }
    aetherAdvance(p); /* consume '{' */
    int thenMark = p->pendingObjLitCount;
    AST *thenExpr = parseExpr(p);
    if (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);
    if (p->current.type == REA_TOKEN_RIGHT_BRACE) {
        aetherAdvance(p);
    } else if (!p->hadError) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected '}' to close if-expression branch.",
                "each branch is one value: `if c { a } else { b }`.");
        p->hadError = true;
        freeAST(cond);
        if (thenExpr) freeAST(thenExpr);
        return NULL;
    }
    if (!thenExpr) { aetherReportMissingExpr(p, "in the if branch"); freeAST(cond); return NULL; }
    if (p->current.type != REA_TOKEN_ELSE) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "if-expression requires an 'else' branch.",
                tokTextIs(&p->current, "elif") || tokTextIs(&p->current, "elsif") || tokTextIs(&p->current, "elseif")
                    ? "spell it `else if`."
                    : "it must give a value either way: `if c { a } else { b }`.");
        p->hadError = true;
        freeAST(cond); freeAST(thenExpr);
        return NULL;
    }
    aetherAdvance(p); /* consume 'else' */
    int elseMark = p->pendingObjLitCount;
    AST *elseExpr = NULL;
    if (p->current.type == REA_TOKEN_IF) {
        /* Chained 'else if' in value position: recurse exactly like
         * parseIfStmt's statement-position chain, so
         * `if a {x} else if b {y} else {z}` works as a single AST_TERNARY
         * tree (each nested else-if is itself a fully-typed AST_TERNARY,
         * so resolveConditionalType below needs no special-casing). */
        elseExpr = parseIfExpr(p);
        if (!elseExpr) { p->hadError = true; freeAST(cond); freeAST(thenExpr); return NULL; }
    } else {
        if (p->current.type != REA_TOKEN_LEFT_BRACE) {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected '{' or 'if' after 'else' in if-expression.", NULL);
            p->hadError = true;
            freeAST(cond); freeAST(thenExpr);
            return NULL;
        }
        aetherAdvance(p); /* consume '{' */
        elseExpr = parseExpr(p);
        if (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);
        if (p->current.type == REA_TOKEN_RIGHT_BRACE) {
            aetherAdvance(p);
        } else if (!p->hadError) {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected '}' to close if-expression branch.", NULL);
            p->hadError = true;
            freeAST(cond); freeAST(thenExpr);
            if (elseExpr) freeAST(elseExpr);
            return NULL;
        }
        if (!elseExpr) {
            aetherReportMissingExpr(p, "in the else branch");
            freeAST(cond); freeAST(thenExpr);
            return NULL;
        }
    }

    Token *tok = newToken(TOKEN_IF, "?", line, 0);
    AST *node = newASTNode(AST_TERNARY, tok);
    setLeft(node, cond);
    setRight(node, thenExpr);
    setExtra(node, elseExpr);
    setTypeAST(node, resolveConditionalType(thenExpr, elseExpr));
    /* Only one branch runs: so do only its hoists (aetherDeferConditionalHoists). */
    return aetherDeferConditionalHoists(p, node, thenMark, elseMark);
}

/* `all NAME in` / `any NAME in`: the start of a quantifier (D58). Peeks two
 * tokens without consuming them, so `all` and `any` stay ordinary names
 * everywhere else (`let any = 3;`, `fn all(xs: Int[]) -> Bool`). */
static bool aetherAtQuantifier(AetherParser *p) {
    if (p->current.type != REA_TOKEN_IDENTIFIER ||
        !(tokTextIs(&p->current, "all") || tokTextIs(&p->current, "any"))) {
        return false;
    }
    ReaToken save = p->current;
    int savedHead = p->queueHead, savedCount = p->queueCount;
    ReaToken q0 = p->queue[0], q1 = p->queue[1], q2 = p->queue[2];
    ReaLexer savedLexer = p->lexer;
    int savedPrevLine = p->prevLine;
    const char *savedPrevStart = p->prevStart;
    int savedPrevLength = p->prevLength;
    bool savedRawTail = p->rawPrevIsTail;
    aetherAdvance(p);
    bool hit = aetherTokenIsIdentifierLike(&p->current) && !isAetherKeyword(&p->current, "in");
    if (hit) {
        aetherAdvance(p);
        hit = isAetherKeyword(&p->current, "in");
    }
    p->lexer = savedLexer;
    p->queueHead = savedHead; p->queueCount = savedCount;
    p->queue[0] = q0; p->queue[1] = q1; p->queue[2] = q2;
    p->current = save;
    p->prevLine = savedPrevLine;
    p->prevStart = savedPrevStart;
    p->prevLength = savedPrevLength;
    p->rawPrevIsTail = savedRawTail;
    return hit;
}

/* `{"k": v, ...}` -> aether_map_of(VALUE-TYPE-CODE, k1, v1, ...). The code is
 * the engine VarType of the values (the typed pass sets it from a declared
 * map type, which a `{}` needs). Duplicate literal keys are an error. */
/* Is the `{` at `current` a map literal: `{}`, or `{` KEY `:` ...? The key
 * is parsed once, silently, and the parser rewound. */
static bool aetherAtMapLiteral(AetherParser *p) {
    /* Right after `if`/`while`/`loop`/`elif` the `{` is the body of a header
     * whose condition is missing (`if { }` is SYN-001), never a map. */
    if (p->prevStart && p->prevLength > 0) {
        static const char *const heads[] = { "if", "while", "loop", "elif", "until" };
        for (size_t i = 0; i < sizeof(heads) / sizeof(heads[0]); i++) {
            if ((size_t)p->prevLength == strlen(heads[i]) &&
                strncmp(p->prevStart, heads[i], (size_t)p->prevLength) == 0)
                return false;
        }
    }
    if (aetherPeekToken(p).type == REA_TOKEN_RIGHT_BRACE) return true;
    if (p->forwardScan) return true;
    AetherParseMark rewind = aetherMarkSave(p);
    bool savedErr = p->hadError;
    int mark = p->pendingObjLitCount;
    int diagCount = g_aetherAstDiagCount;
    int muted = aetherMuteStderr();
    aetherAdvance(p); /* { */
    AST *key = parseConditional(p);
    bool isMap = key && !p->hadError && p->current.type == REA_TOKEN_COLON;
    aetherUnmuteStderr(muted);
    g_aetherAstDiagCount = diagCount;
    if (key) freeAST(key);
    AST *hoists = aetherTakePendingHoists(p, mark);
    if (hoists) freeAST(hoists);
    aetherMarkRestore(p, &rewind);
    p->hadError = savedErr;
    return isMap;
}

static AST *aetherParseMapLiteral(AetherParser *p) {
    int line = p->current.line;
    aetherAdvance(p); /* { */
    Token *tok = newToken(TOKEN_IDENTIFIER, "aether_map_of", line, 0);
    AST *call = newASTNode(AST_PROCEDURE_CALL, tok);
    freeToken(tok);
    AST *code = aetherBuildIntConst(0, line);
    addChild(call, code);
    VarType valueVt = TYPE_UNKNOWN;
    bool anyReal = false;
    /* The value type, when a typed declaration names it. */
    char *expectedValue = p->expectedMapType ? aetherMapValueTypeName(p->expectedMapType) : NULL;
    const char *outerExpected = p->expectedMapType;
    while (p->current.type != REA_TOKEN_RIGHT_BRACE && p->current.type != REA_TOKEN_EOF) {
        int keyLine = p->current.line;
        if (p->current.type == REA_TOKEN_IDENTIFIER && p->current.length < 60 && !p->forwardScan &&
            aetherPeekToken(p).type == REA_TOKEN_COLON)
            aetherNoteBareMapKey(p->current.start, (int)p->current.length, outerExpected != NULL);
        AST *key = parseExpr(p);
        if (!key) {
            if (!p->hadError) aetherReportMissingExpr(p, "as a map key");
            p->hadError = true;
            freeAST(call);
            return NULL;
        }
        if (p->current.type != REA_TOKEN_COLON) {
            if (!p->hadError) {
                reportAetherAstErrorWithCode(p->current.line, "SYN-001",
                        "expected `:` after a map key: a map literal is `{\"key\": value, ...}`.",
                        p->current.type == REA_TOKEN_EQUAL
                            ? "write `\"key\": value`, not `key = value`."
                            : "a block cannot stand where a value is expected.");
            }
            p->hadError = true;
            freeAST(key);
            freeAST(call);
            return NULL;
        }
        aetherAdvance(p); /* : */
        p->expectedMapType = aetherTypeNameIsMap(expectedValue) ? expectedValue : NULL;
        AST *value = parseExpr(p);
        p->expectedMapType = outerExpected;
        if (!value) {
            free(expectedValue);
            if (!p->hadError) aetherReportMissingExpr(p, "as a map value");
            p->hadError = true;
            freeAST(key);
            freeAST(call);
            return NULL;
        }
        char *keyType = inferLetTypeName(p, key);
        if (keyType && strcmp(keyType, "Text") != 0 && strcmp(keyType, "String") != 0 &&
            !p->hadError && !p->forwardScan) {
            char detail[200];
            snprintf(detail, sizeof(detail),
                     "a map key is Text (`Map[Text, T]`), but this key is %s.", keyType);
            /* `{ name: name, score: score }`, a JavaScript object whose keys
             * are names in scope: "write the key as Text: \"1\"" (a model
             * tester's JavaScript series, checked ahead of round 435). */
            char recordHint[360];
            const char *keyHint = strcmp(keyType, "Int") == 0
                                      ? "write the key as Text: `\"1\"`, or `int_to_text(k)`."
                                      : "use a Text key.";
            if (!outerExpected && key->type == AST_VARIABLE && key->token && key->token->value) {
                snprintf(recordHint, sizeof(recordHint),
                         "a bare name before `:` reads as a map key, the value of `%.40s`. A record is a `type`: "
                         "declare `type T { %.40s: %.40s; ... }` and write `new T { %.40s: ... }`; a map's key is "
                         "Text in quotes, `{\"%.40s\": ...}`.",
                         key->token->value, key->token->value, keyType, key->token->value, key->token->value);
                keyHint = recordHint;
            }
            reportAetherAstErrorWithCode(keyLine, "TYPE-001", detail, keyHint);
            p->hadError = true;
        }
        free(keyType);
        if (key->type == AST_STRING && key->token && key->token->value && !p->hadError &&
            !p->forwardScan) {
            for (int i = 1; i < call->child_count; i += 2) {
                const AST *k = call->children[i];
                if (k && k->type == AST_STRING && k->token && k->token->value &&
                    strcmp(k->token->value, key->token->value) == 0) {
                    char detail[200];
                    snprintf(detail, sizeof(detail),
                             "the key \"%.64s\" appears twice in this map literal.",
                             key->token->value);
                    reportAetherAstErrorWithCode(keyLine, "NAME-001", detail,
                                                 "keep one entry per key.");
                    p->hadError = true;
                    break;
                }
            }
        }
        char *valueType = inferLetTypeName(p, value);
        if (valueType) {
            VarType vt = aetherVarTypeForTypeName(valueType);
            if (vt == TYPE_DOUBLE) anyReal = true;
            if (valueVt == TYPE_UNKNOWN) valueVt = vt;
            free(valueType);
        }
        addChild(call, key);
        addChild(call, aetherMapHoistComposite(p, value, expectedValue, keyLine));
        if (p->current.type == REA_TOKEN_COMMA) {
            aetherAdvance(p);
            continue;
        }
        if (p->current.type != REA_TOKEN_RIGHT_BRACE) {
            if (!p->hadError) {
                reportAetherAstErrorWithCode(p->current.line, "SYN-001",
                        "expected `,` or `}` in a map literal.",
                        "a map literal is `{\"key\": value, ...}`.");
            }
            p->hadError = true;
            freeAST(call);
            return NULL;
        }
    }
    if (p->current.type != REA_TOKEN_RIGHT_BRACE) {
        if (!p->hadError) {
            reportAetherAstErrorWithCode(line, "SYN-001", "unterminated map literal: expected `}`.",
                                         NULL);
        }
        p->hadError = true;
        freeAST(call);
        return NULL;
    }
    aetherAdvance(p); /* } */
    if (anyReal && (valueVt == TYPE_INT64 || valueVt == TYPE_INT32)) valueVt = TYPE_DOUBLE;
    if (expectedValue) valueVt = aetherVarTypeForTypeName(expectedValue);
    free(expectedValue);
    aetherSetMapLiteralCode(call, valueVt);
    setTypeAST(call, TYPE_MAP);
    return call;
}

/* The digits of an Int literal token with its `_` separators dropped and its
 * leading zeros skipped (a hex token without its `0x`), in `buf`. False for a
 * Real literal or a token too long for `buf`. */
static bool aetherIntLiteralDigits(const ReaToken *t, char *buf, size_t cap, bool *hex) {
    const char *s = t->start;
    size_t len = t->length;
    *hex = len > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X');
    if (*hex) {
        s += 2;
        len -= 2;
    }
    size_t j = 0;
    for (size_t i = 0; i < len; i++) {
        char c = s[i];
        if (c == '_' || (j == 0 && c == '0')) continue;
        if (!*hex && (c == '.' || c == 'e' || c == 'E')) return false;
        if (j + 1 >= cap) return false;
        buf[j++] = c;
    }
    buf[j] = '\0';
    return true;
}

/* An Int literal past 64 bits used to clamp with no word: atoll made
 * 18446744073709551615 and 9223372036854775808 into 9223372036854775807, and
 * strtoull made a 17-digit hex literal all ones (-1). Reports SYN-001 (a
 * malformed literal, as `0b101` is) and returns true when `t` does not fit.
 * Hex keeps its 64-bit reading (0xffffffffffffffff is -1). Pascal's qword
 * literals are pscal-core's (decimalLiteralAboveInt64) and never come here. */
static bool aetherRejectIntLiteralOutOfRange(AetherParser *p, const ReaToken *t) {
    char digits[64];
    bool hex = false;
    bool tooLong = !aetherIntLiteralDigits(t, digits, sizeof(digits), &hex);
    if (tooLong) {
        /* A Real literal, or more digits than fit `digits`: only the latter
         * is out of range. */
        bool real = false;
        for (size_t i = 0; !hex && i < t->length; i++)
            if (t->start[i] == '.' || t->start[i] == 'e' || t->start[i] == 'E') real = true;
        if (real) return false;
    } else {
        size_t n = strlen(digits);
        if (hex ? n <= 16 : (n < 19 || (n == 19 && strcmp(digits, "9223372036854775807") <= 0)))
            return false;
    }
    char shown[48];
    int len = (int)t->length;
    if (len > 40) snprintf(shown, sizeof(shown), "%.40s...", t->start);
    else snprintf(shown, sizeof(shown), "%.*s", len, t->start);
    char detail[200];
    if (hex) {
        snprintf(detail, sizeof(detail),
                 "Int literal `%s` is out of range: an Int is 64 bits, at most 16 hex digits.",
                 shown);
        reportAetherAstErrorWithCode(t->line, "SYN-001", detail,
                                     "drop the extra digits; Aether has no wider integer type.");
    } else {
        snprintf(detail, sizeof(detail),
                 "Int literal `%s` is out of range: an Int is 64 bits, at most "
                 "9223372036854775807.", shown);
        char hint[160];
        if (len > 40) snprintf(hint, sizeof(hint), "for a larger number write a Real literal: add `.0`.");
        else snprintf(hint, sizeof(hint), "for a larger number write a Real literal (`%s.0`).", shown);
        reportAetherAstErrorWithCode(t->line, "SYN-001", detail, hint);
    }
    p->hadError = true;
    return true;
}

/* `-9223372036854775808` is the smallest Int, and its magnitude alone is not
 * an Int: the unary minus folds it into one literal before the range check
 * sees 2^63 (atoll used to read it as -9223372036854775807). */
static bool aetherIsInt64MinMagnitude(const ReaToken *t) {
    char digits[64];
    bool hex = false;
    return t->type == REA_TOKEN_NUMBER &&
           aetherIntLiteralDigits(t, digits, sizeof(digits), &hex) && !hex &&
           strcmp(digits, "9223372036854775808") == 0;
}

static AST *parsePrimary(AetherParser *p) {
    /* `all x in xs: cond` / `any i in a..b: cond` (D58). */
    if (aetherAtQuantifier(p)) {
        return aetherParseQuantifier(p);
    }
    /* if-expression in value position: if c { a } else { b }. */
    if (p->current.type == REA_TOKEN_IF) {
        return parseIfExpr(p);
    }
    /* new T(...) / new T { ... } object construction. */
    if (p->current.type == REA_TOKEN_NEW || isAetherKeyword(&p->current, "new")) {
        return parseNew(p);
    }
    /* `let f = fn(a: Int) -> Int { ... };`: a function written as a value. */
    if (isAetherKeyword(&p->current, "fn") && !p->hadError && !p->forwardScan &&
        aetherPeekToken(p).type == REA_TOKEN_LEFT_PAREN) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "nested-fn",
                "a function cannot be written as a value.",
                "declare it with a name, `fn name(a: Int) -> Int { ... }`, and call it by that name.");
        p->hadError = true;
        return NULL;
    }
    /* Unary minus */
    if (p->current.type == REA_TOKEN_MINUS) {
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        if (aetherIsInt64MinMagnitude(&p->current)) {
            Token *tok = newToken(TOKEN_INTEGER_CONST, "-9223372036854775808", p->current.line, 0);
            aetherAdvance(p);
            AST *node = newASTNode(AST_NUMBER, tok);
            setTypeAST(node, TYPE_INT64);
            return node;
        }
        AST *right = parsePrimary(p);
        if (!right) return NULL;
        Token *tok = newToken(TOKEN_MINUS, "-", op.line, 0);
        AST *node = newASTNode(AST_UNARY_OP, tok);
        setLeft(node, right);
        setTypeAST(node, right->var_type);
        return node;
    }
    /* Unary not: `!`, or the word `not` (same precedence; `and`/`or` are the
     * word forms of `&&`/`||`, see parseLogicalAnd/parseLogicalOr). */
    if (p->current.type == REA_TOKEN_BANG || isAetherKeyword(&p->current, "not")) {
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        AST *right = parsePrimary(p);
        if (!right) return NULL;
        Token *tok = newToken(TOKEN_NOT, "!", op.line, 0);
        AST *node = newASTNode(AST_UNARY_OP, tok);
        setLeft(node, right);
        setTypeAST(node, TYPE_BOOLEAN);
        g_aetherBareNot = node; /* W4-15: checked by parseComparison/parseEquality */
        return node;
    }
    /* Parenthesized expression */
    if (p->current.type == REA_TOKEN_LEFT_PAREN) {
        int openLine = p->current.line;
        const char *parenAt = p->current.start;
        aetherAdvance(p);
        AST *expr = parseExpr(p);
        if (expr && expr == g_aetherBareNot) g_aetherBareNot = NULL; /* `(not a) == b` */
        if (expr && expr == g_aetherBareRel) g_aetherBareRel = NULL; /* `(a < b) == c` */
        g_aetherParenExpr = expr;
        if (p->current.type == REA_TOKEN_RIGHT_PAREN) {
            aetherAdvance(p);
        } else if (!p->hadError) {
            char msg[104];
            snprintf(msg, sizeof(msg), "expected ')' to close parenthesized expression (opened at line %d).", openLine);
            /* `(a, b) => a + b`, a JavaScript arrow function: the comma drew
             * the list-and-tuple hint (a model tester's JavaScript series). */
            bool arrowAfter = false;
            char arrowHint[240];
            arrowHint[0] = '\0';
            if (p->current.type == REA_TOKEN_COMMA && p->current.start) {
                const char *c = p->current.start;
                int depth = 1;
                while (*c && *c != '\n' && depth > 0) {
                    if (*c == '(') depth++;
                    else if (*c == ')') depth--;
                    c++;
                }
                while (*c == ' ' || *c == '\t') c++;
                arrowAfter = depth == 0 && (c[0] == '=' || c[0] == '-') && c[1] == '>';
                /* Java's `(a, b) -> b.score - a.score` in a sort: the field
                 * is what sorted_by takes (a model tester's Java series,
                 * checked ahead of round 512). */
                if (arrowAfter && c[0] == '-') {
                    const char *ls = p->current.start;
                    while (ls > p->lexer.source && ls[-1] != '\n') ls--;
                    bool sortLine = false;
                    for (const char *k = ls; k < p->current.start && !sortLine; k++)
                        sortLine = strncmp(k, "sort", 4) == 0;
                    const char *f = c + 2;
                    while (*f && *f != '\n' && *f != '.') f++;
                    int fl = 0;
                    if (*f == '.') { f++; while (isalnum((unsigned char)f[fl]) || f[fl] == '_') fl++; }
                    if (sortLine && fl > 0 && fl < 40) {
                        snprintf(arrowHint, sizeof(arrowHint),
                                 "Aether has no lambdas: records sort by one field with `sorted_by(xs, \"%.*s\")`, "
                                 "or `sorted_by_desc(xs, \"%.*s\")` for the largest first; it gives a new list.",
                                 fl, f, fl, f);
                    } else {
                        snprintf(arrowHint, sizeof(arrowHint),
                                 "Aether has no lambdas: declare one with `fn`, `fn add(a: Int, b: Int) -> Int { ret "
                                 "a + b; }`, and call it by name; a function is not a value.");
                    }
                }
            }
            if (!arrowHint[0] && p->current.start && p->current.start[0] == '.' && p->current.start[1] == '.')
                aetherSwiftParenRangeHint(parenAt, p->lexer.source, arrowHint, sizeof(arrowHint));
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser", msg,
                                 arrowHint[0] ? arrowHint
                                 : arrowAfter
                                     ? "Aether has no arrow functions: declare one with `fn`, "
                                       "`fn add(a: Int, b: Int) -> Int { ret a + b; }`, and call it by name; a function "
                                       "is not a value."
                                 : p->current.type == REA_TOKEN_COMMA
                                     ? "a list is written with `[ ]`: `[1, 2, 3]`; a tuple is made only by a function's "
                                       "`ret (a, b);`."
                                 : p->current.type == REA_TOKEN_COLON && expr && expr->type == AST_VARIABLE
                                     ? "a record is made with its type's name and braces: `new T { field: value }`."
                                 : isAetherKeyword(&p->current, "in")
                                     ? "`in` tests a map's keys only: for a list or a Text write `contains(xs, v)`."
                                 : p->current.type == REA_TOKEN_IF ? AETHER_IF_VALUE_HINT
                                     : NULL);
            p->hadError = true;
        }
        return expr;
    }
    /* Map literal `{"k": v, ...}` and the empty `{}` (D68). In statement
     * position `{` opens a block (parseStatementInner sees it first). Where an
     * operand is missing before a block (`if x == { ... }`), the `{` is not a
     * map: a literal is `{}` or a key expression followed by `:`
     * (aetherAtMapLiteral), so that case keeps its SYN-001. */
    if (p->current.type == REA_TOKEN_LEFT_BRACE && aetherAtMapLiteral(p)) {
        AST *lit = aetherParseMapLiteral(p);
        if (!lit) return NULL;
        return parsePostfix(p, lit);
    }
    /* Array literal `[a, b, c]` (and the empty `[]`). Mirrors rea parseFactor's
     * REA_TOKEN_LEFT_BRACKET branch: AST_ARRAY_LITERAL (var_type TYPE_ARRAY) with
     * one child per element. The empty literal yields a childless node (rea keeps
     * it when the brackets close with no elements, which is the `let xs: T[] = []`
     * shape). A trailing comma before `]` is allowed, matching rea. */
    if (p->current.type == REA_TOKEN_LEFT_BRACKET) {
        const char *openAt = p->current.start;
        aetherAdvance(p); /* consume '[' */
        /* Swift's empty dictionary, `[:]`: "expected an expression, found
         * ':'" with no hint (a walk-ahead of a model tester's Swift habits). */
        if (p->current.type == REA_TOKEN_COLON && aetherPeekNextTokenType(p) == REA_TOKEN_RIGHT_BRACKET) {
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", "`[:]` is not Aether syntax.",
                                         "an empty map is `{}`, typed `let m: Map[Text, Int] = {};`.");
            p->hadError = true;
            return NULL;
        }
        AST *literal = newASTNode(AST_ARRAY_LITERAL, NULL);
        setTypeAST(literal, TYPE_ARRAY);
        while (p->current.type != REA_TOKEN_RIGHT_BRACKET &&
               p->current.type != REA_TOKEN_EOF) {
            AST *element = parseExpr(p);
            if (!element) {
                aetherReportMissingExpr(p, "as an array element");
                freeAST(literal);
                return NULL;
            }
            /* `[v; n]` (D7): n copies of v, lowered to a call of the engine's
             * aether_repeat_array(v, n), so it is an ordinary expression in
             * every position and evaluates v and n once each. A nested array
             * value is copied per element; a record element is rejected (it
             * would be one record shared n times). Only directly after the
             * first element: `[1, 2; 3]` stays the unclosed-literal SYN-001. */
            if (literal->child_count == 0 && p->current.type == REA_TOKEN_SEMICOLON) {
                int semiLine = p->current.line;
                aetherAdvance(p); /* consume ';' */
                AST *count = parseExpr(p);
                if (!count) {
                    aetherReportMissingExpr(p, "as the count of `[v; n]`");
                    freeAST(element);
                    freeAST(literal);
                    return NULL;
                }
                if (p->current.type != REA_TOKEN_RIGHT_BRACKET) {
                    reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                            "Expected ']' to close `[v; n]`.",
                            "`[v; n]` is n copies of one value; list several values with commas: `[a, b, c]`");
                    p->hadError = true;
                    freeAST(element);
                    freeAST(count);
                    freeAST(literal);
                    return NULL;
                }
                aetherAdvance(p); /* consume ']' */
                /* A record would be the SAME record n times (records are
                 * pointer-backed), so a write through one slot shows in all:
                 * a silent wrong answer. Reject it where the type is known;
                 * the engine refuses it at run time otherwise. */
                char *et = inferLetTypeName(p, element);
                if (et) {
                    VarType vt = TYPE_UNKNOWN;
                    const char *reaName = NULL;
                    size_t etn = strlen(et);
                    bool isArray = etn >= 2 && strcmp(et + etn - 2, "[]") == 0;
                    bool scalar = mapAetherType(et, etn, &reaName, &vt);
                    if (!isArray && !scalar && strcmp(et, "TOON") != 0) {
                        char detail[256];
                        snprintf(detail, sizeof(detail),
                                 "`[v; n]` would put the same %.64s record in every slot, so a "
                                 "change through one would show in all.", et);
                        reportAetherAstErrorWithCode(semiLine, "TYPE-001", detail,
                                "build the records in a loop: `loop i in 0..n { xs = xs + [new T { ... }]; }`");
                        p->hadError = true;
                        free(et);
                        freeAST(element);
                        freeAST(count);
                        freeAST(literal);
                        return NULL;
                    }
                    free(et);
                }
                freeAST(literal);
                Token *fnTok = newToken(TOKEN_IDENTIFIER, "aether_repeat_array", semiLine, 0);
                AST *call = newASTNode(AST_PROCEDURE_CALL, fnTok);
                freeToken(fnTok);
                addChild(call, element);
                addChild(call, count);
                setTypeAST(call, TYPE_ARRAY);
                aetherAstRegisterCallSurfaceName(call, "[v; n]");
                return parsePostfix(p, call);
            }
            /* D118: `table = table + [w + [c]];` binds the new row first, as
             * a call's argument does (a model tester's LZW decoder). */
            if (element->type == AST_BINARY_OP && aetherNoCallBefore(p, element)) {
                AST *lifted = aetherHoistArrayConcatArg(p, element);
                if (lifted) element = lifted;
            }
            addChild(literal, element);
            if (p->current.type == REA_TOKEN_COMMA) {
                aetherAdvance(p);
                if (p->current.type == REA_TOKEN_RIGHT_BRACKET) break;
                continue;
            }
            break;
        }
        if (p->current.type == REA_TOKEN_RIGHT_BRACKET) {
            aetherAdvance(p);
        } else {
            const char *hint = "separate the values with `,` and end them with `]`.";
            char mapHint[200];
            if (p->current.type == REA_TOKEN_COLON) {
                hint = "a map is written in braces: `{\"a\": 1}`.";
                /* Swift's `["a": 1, "b": 2]`: the literal itself in braces. */
                const char *e = openAt ? openAt + 1 : NULL;
                int depth = 0;
                for (; e && *e && *e != '\n'; e++) {
                    if (*e == '"') { for (e++; *e && *e != '"' && *e != '\n'; e++) if (*e == '\\' && e[1]) e++; if (*e != '"') { e = NULL; break; } continue; }
                    if (*e == '[' || *e == '(' || *e == '{') depth++;
                    else if (*e == ')' || *e == '}') depth--;
                    else if (*e == ']') { if (depth == 0) break; depth--; }
                }
                if (e && *e == ']' && e - openAt - 1 > 0 && e - openAt - 1 < 120) {
                    snprintf(mapHint, sizeof(mapHint), "a map is written in braces: `{%.*s}`.", (int)(e - openAt - 1),
                             openAt + 1);
                    hint = mapHint;
                }
            }
            if (p->current.type == REA_TOKEN_IF) hint = AETHER_IF_VALUE_HINT;
            if (p->current.type == REA_TOKEN_FOR || isAetherKeyword(&p->current, "for"))
                hint = "Aether has no `[... for x in xs]`: start with an empty list and add to it in a "
                       "loop, `ys = ys + [x];`.";
            if (!p->hadError)
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                        "Expected ']' to close array literal.", hint);
            p->hadError = true;
        }
        return parsePostfix(p, literal);
    }
    /* Numeric literal */
    if (p->current.type == REA_TOKEN_NUMBER) {
        if (aetherRejectIntLiteralOutOfRange(p, &p->current)) {
            /* Reported; a 0 in its place lets the parse go on without a
             * second, derived error. */
            Token *tok = newToken(TOKEN_INTEGER_CONST, "0", p->current.line, 0);
            aetherAdvance(p);
            AST *node = newASTNode(AST_NUMBER, tok);
            setTypeAST(node, TYPE_INT64);
            return node;
        }
        size_t len = p->current.length;
        const char *start = p->current.start;
        TokenType ttype = TOKEN_INTEGER_CONST;
        VarType vtype = TYPE_INT64;
        if (len > 2 && start[0] == '0' && (start[1] == 'x' || start[1] == 'X')) {
            start += 2;
            len -= 2;
            ttype = TOKEN_HEX_CONST;
        } else {
            for (size_t i = 0; i < len; i++) {
                if (start[i] == '.' || start[i] == 'e' || start[i] == 'E') {
                    ttype = TOKEN_REAL_CONST;
                    vtype = TYPE_DOUBLE;
                    break;
                }
            }
        }
        char *lex = (char *)malloc(len + 1);
        if (!lex) return NULL;
        size_t lj = 0;
        for (size_t li = 0; li < len; li++) {
            if (start[li] != '_') lex[lj++] = start[li]; // strip `_` digit separators
        }
        lex[lj] = '\0';
        Token *tok = newToken(ttype, lex, p->current.line, 0);
        free(lex);
        AST *node = newASTNode(AST_NUMBER, tok);
        setTypeAST(node, vtype);
        aetherAdvance(p);
        return node;
    }
    /* String literal (with adjacent-literal concatenation, like rea) */
    if (p->current.type == REA_TOKEN_STRING) {
        /* Postfix too: `"abcd"[i]` indexed nothing -- the literal came back
         * whole and the `[i]` was dropped. */
        AST *lit = parseStringLiteral(p);
        return lit ? parsePostfix(p, lit) : NULL;
    }
    /* nil literal -> AST_NIL (rea parseFactor REA_TOKEN_NIL). In an `==`/`!=`
     * comparison against an opaque TOON handle (ToonDoc/ToonNode) it is rewritten
     * to integer -1 by parseEquality, mirroring the rewriter's
     * rewriteAetherOpaqueNilComparisons. */
    if (p->current.type == REA_TOKEN_NIL) {
        Token *tok = newToken(TOKEN_NIL, "nil", p->current.line, 0);
        aetherAdvance(p);
        AST *node = newASTNode(AST_NIL, tok);
        setTypeAST(node, TYPE_NIL);
        return node;
    }
    /* Boolean literals */
    if (p->current.type == REA_TOKEN_TRUE || p->current.type == REA_TOKEN_FALSE) {
        TokenType tt = (p->current.type == REA_TOKEN_TRUE) ? TOKEN_TRUE : TOKEN_FALSE;
        char *lex = (char *)malloc(p->current.length + 1);
        if (!lex) return NULL;
        memcpy(lex, p->current.start, p->current.length);
        lex[p->current.length] = '\0';
        Token *tok = newToken(tt, lex, p->current.line, 0);
        free(lex);
        AST *node = newASTNode(AST_BOOLEAN, tok);
        setTypeAST(node, TYPE_BOOLEAN);
        node->i_val = (tt == TOKEN_TRUE) ? 1 : 0;
        aetherAdvance(p);
        return node;
    }
    /* `myself` keyword (rea) or `self`/`myself` identifier (Aether) inside a
     * method -> AST_VARIABLE("myself", POINTER), the receiver. The rewriter
     * rewrites `self` to `myself` in method scope (translate.c). */
    if (p->current.type == REA_TOKEN_MYSELF ||
        (p->currentClassName &&
         (isAetherKeyword(&p->current, "self") || isAetherKeyword(&p->current, "myself")))) {
        Token *tok = newToken(TOKEN_IDENTIFIER, "myself", p->current.line, 0);
        aetherAdvance(p);
        AST *node = newASTNode(AST_VARIABLE, tok);
        setTypeAST(node, TYPE_POINTER);
        return parsePostfix(p, node);
    }
    /* Identifier: bare variable or call f(args). A lowercase type-keyword token
     * (`text`, `int`, ...) reaching here is a variable/function reference (the
     * rewriter treats such words as identifiers), so accept it too. */
    if (aetherTokenIsIdentifierLike(&p->current)) {
        Token *tok = currentAsIdentifier(p);
        if (!tok) return NULL;
        int idLine = p->current.line;
        const char *idEnd = p->current.start ? p->current.start + p->current.length : NULL;
        aetherAdvance(p); /* consume identifier */

        /* `f"n={n}"`: a Python f-string, a prefix glued to a string literal.
         * It was a generic SYN-001; D48 rejects interpolation with FMT-001. */
        if (p->current.type == REA_TOKEN_STRING && idEnd && p->current.start == idEnd &&
            tok->value && (strcmp(tok->value, "f") == 0 || strcmp(tok->value, "F") == 0)) {
            reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "format",
                                 "Aether has no f-strings or string interpolation.",
                                 "pass values as separate arguments: `println(\"n = \", n)`; "
                                 "decimals: `format_float(x, 2)`");
            p->hadError = true;
            freeToken(tok);
            return NULL;
        }

        /* Bare object literal `T { f: v, ... }` used as a general expression
         * (array element, call argument, nested operand, ...) rather than
         * directly after `let x: T =` (that position is handled earlier, in
         * the let-declaration parser, and never reaches parsePrimary). Only
         * treated as a literal when the identifier actually resolves to a
         * record type, by its exact name or with a field in the braces
         * (aetherBraceOpensRecord). Desugars via the same
         * new T() + field-assignment lowering the let-position form already
         * uses, but since there's no enclosing `let` to hang the field
         * assignments on here, they're hoisted onto a synthesized temp and
         * queued for splice into the statement currently being parsed (see
         * the parseStatement wrapper) -- this expression position then just
         * becomes a reference to that temp. */
        if (p->current.type == REA_TOKEN_LEFT_BRACE && aetherBraceOpensRecord(p, tok->value)) {
            VarType litVarType = TYPE_VOID;
            AST *litTypeNode = buildTypeNode(tok->value ? tok->value : "",
                                              tok->value ? strlen(tok->value) : 0,
                                              idLine, &litVarType);
            if (litTypeNode && litVarType == TYPE_POINTER) {
                AST *inits = parseRecordInitDelimited(p, REA_TOKEN_RIGHT_BRACE);
                AST *lit = newASTNode(AST_NEW, tok);
                setTypeAST(lit, TYPE_POINTER);
                setExtra(lit, inits);

                char tempName[40];
                snprintf(tempName, sizeof(tempName), "__aether_lit_%d", p->nextObjLitId++);
                Token *tempTok = newToken(TOKEN_IDENTIFIER, tempName, idLine, 0);
                AST *hoisted = buildObjectInitDecl(p, tempTok, litTypeNode, litVarType,
                                                   tok->value, lit, idLine);
                pushPendingObjLit(p, hoisted);
                bindingTableSet(p->bindings, tempName, tok->value);

                Token *refTok = newToken(TOKEN_IDENTIFIER, tempName, idLine, 0);
                AST *ref = newASTNode(AST_VARIABLE, refTok);
                setTypeAST(ref, litVarType);
                return parsePostfix(p, ref);
            }
            if (litTypeNode) freeAST(litTypeNode);
        }

        if (p->current.type == REA_TOKEN_LEFT_PAREN) {
            /* Only names that are immediately called get the stdlib alias
             * treatment, matching the rewriter (it rewrites `name(` spans).
             * When an alias fires, the surface spelling is kept aside so the
             * semantic pass can quote the name the user actually wrote
             * (e.g. FX-001 must say 'println', not 'writeln'). */
            char *surfaceAlias = NULL;
            const char *raw = tok->value ? tok->value : "";
            /* D55: a Pascal-era builtin, by the spelling written. */
            if (aetherCheckRemovedBuiltin(p, raw, idLine)) {
                freeToken(tok);
                return NULL;
            }
            /* D70: builtin names are case-sensitive (and lowercase). The engine
             * resolves them ignoring case, so `Println(x)` and `SQRT(x)` ran.
             * Not judged: a user's own fn, the type casts (`Int(x)`, `Real(x)`,
             * ...) and the engine spellings the TOON/task pre-passes emit. */
            if (!p->forwardScan && !p->hadError && !p->detachedText) {
                bool upper = false;
                for (const char *c = raw; *c; c++) if (isupper((unsigned char)*c)) { upper = true; break; }
                if (upper && !aetherAstIsTopLevelUserFunction(raw) && !aetherIsNestedFnName(p, raw) &&
                    strncmp(raw, "Yyjson", 6) != 0 && strcmp(raw, "ThreadStatsJson") != 0 &&
                    strcmp(raw, "WaitForThread") != 0 && strcmp(raw, "Int") != 0 &&
                    strcmp(raw, "Real") != 0 && strcmp(raw, "Bool") != 0 && strcmp(raw, "Text") != 0 &&
                    strcmp(raw, "Float") != 0 && strcmp(raw, "String") != 0) {
                    char lower[128];
                    size_t li = 0;
                    for (; raw[li] && li + 1 < sizeof(lower); li++) lower[li] = (char)tolower((unsigned char)raw[li]);
                    lower[li] = '\0';
                    const char *aliased = aliasBuiltinName(lower); /* `lower` itself when no alias */
                    bool isBuiltin = (aliased && aliased != lower) || getVmBuiltinID(lower) >= 0;
                    bool lowerIsUser = aetherAstIsTopLevelUserFunction(lower);
                    if (isBuiltin && !lowerIsUser && g_aetherEntryHasUse &&
                        !reaFrontendIsParsingLibraryFile() &&
                        aetherDeferCaseCheck(raw, lower, idLine)) {
                        /* judged once the modules are loaded */
                    } else if (isBuiltin && !lowerIsUser) {
                        char detail[200], hint[200];
                        snprintf(detail, sizeof(detail), "identifier '%.64s' not in scope.", raw);
                        if (strcmp(raw, "Double") == 0)
                            /* Swift's and C#'s `Double(sum)` was told `double`, which
                             * runs, but the guide's spelling is `real` (a model
                             * tester's Swift series, walked ahead of round 610). */
                            snprintf(hint, sizeof(hint),
                                     "Aether's type is `Real`: a number becomes a Real with `real(n)`.");
                        else
                            snprintf(hint, sizeof(hint),
                                     "names are case-sensitive and builtins are lowercase: did you "
                                     "mean `%s`?", lower);
                        reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "scope", detail, hint);
                        p->hadError = true;
                        freeToken(tok);
                        return NULL;
                    }
                }
            }
            /* aether_version(): a string literal (see aetherVersionText). A
             * user's own fn of that name wins, as for any builtin. */
            if (strcmp(raw, "aether_version") == 0 && !aetherAstIsTopLevelUserFunction(raw) &&
                !aetherIsNestedFnName(p, raw)) {
                AST *vargs = parseArgListEx(p, false);
                if (!vargs) {
                    freeToken(tok);
                    return NULL;
                }
                int given = vargs->child_count;
                freeAST(vargs);
                if (given != 0) {
                    char detail[160];
                    snprintf(detail, sizeof(detail),
                             "'aether_version' takes 0 arguments, but %d %s given.", given,
                             given == 1 ? "was" : "were");
                    reportAetherAstErrorWithCode(idLine, "BUILT-002", detail,
                                                 "call it as `aether_version()`.");
                    p->hadError = true;
                    freeToken(tok);
                    return NULL;
                }
                char text[192];
                aetherVersionText(text, sizeof(text));
                Token *vtok = newToken(TOKEN_STRING_CONST, text, idLine, 0);
                freeToken(tok);
                if (!vtok) return NULL;
                AST *vnode = newASTNode(AST_STRING, vtok);
                freeToken(vtok);
                vnode->i_val = (int)strlen(text);
                setTypeAST(vnode, TYPE_STRING);
                return parsePostfix(p, vnode);
            }
            /* A user's own top-level `fn NAME` shadows an aliased builtin: the
             * text pre-pass leaves such a name verbatim (505cd44), so aliasing
             * it here would call the builtin instead of the user's function. */
            const char *canonical = (aetherAstIsTopLevelUserFunction(raw) ||
                                     aetherIsNestedFnName(p, raw))
                                        ? raw : aliasBuiltinName(raw);
            /* An optional engine backend this build was configured without
             * (1.0-beta2): name the missing support instead of reporting the
             * engine spelling as an unknown identifier. */
            if (canonical != raw && strcmp(canonical, raw) != 0 && !p->forwardScan &&
                getVmBuiltinID(canonical) < 0) {
                const char *what = NULL, *how = NULL;
                if (strncmp(canonical, "sqlite", 6) == 0) {
                    what = "SQLite support";
                    how = "rebuild aether with -DAETHER_ENABLE_SQLITE=ON (on Linux, install the "
                          "libsqlite3 development package first)";
                } else if (strncmp(canonical, "http", 4) == 0 || strncmp(canonical, "socket", 6) == 0 ||
                           strcmp(canonical, "dnslookup") == 0) {
                    what = "networking (libcurl) support";
                    how = "rebuild aether with -DAETHER_ENABLE_CURL=ON";
                } else if (strcmp(canonical, "openaichatcompletions") == 0) {
                    what = "the ai_chat builtin";
                    how = "rebuild aether with -DAETHER_ENABLE_CURL=ON, which also builds ai_chat";
                }
                if (what) {
                    char detail[200];
                    snprintf(detail, sizeof(detail),
                             "identifier '%.64s' not in scope: %s is not built into this compiler.",
                             raw, what);
                    reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "scope", detail, how);
                    p->hadError = true;
                    freeToken(tok);
                    return NULL;
                }
            }
            if (canonical != raw && strcmp(canonical, raw) != 0) {
                surfaceAlias = strdup(raw);
                freeToken(tok);
                tok = newToken(TOKEN_IDENTIFIER, canonical, idLine, 0);
                if (!tok) {
                    free(surfaceAlias);
                    return NULL;
                }
            }
            const char *tokValue = tok->value ? tok->value : "";
            bool isWrite = (strcasecmp(tokValue, "writeln") == 0 ||
                            strcasecmp(tokValue, "write") == 0);
            AST *args = parseArgListOf(p, isWrite, aetherRecordNameOrNull(tokValue));

            /* Extension-method call rewrite: `f(recv, rest...)` -> `recv.f(rest...)`
             * (the rewriter's appendAetherExtensionCallRewrite / UFCS) when the
             * first arg's type T has a registered extension method T.f. Produces the
             * same AST_PROCEDURE_CALL(token=f, left=recv, children=[recv, rest...])
             * shape rea builds for `recv.f(rest)`. */
            if (!isWrite && args && args->child_count >= 1 && tok->value) {
                AST *recv = args->children[0];
                char *recvType = inferLetTypeName(p, recv);
                if (recvType) {
                    size_t qn = strlen(AETHER_EXT_METHOD_PREFIX) + strlen(recvType) + 1 +
                                strlen(tok->value) + 1;
                    char *q = (char *)malloc(qn);
                    if (q) {
                        /* Only a real extension method (`fn f(self: T)`) is
                         * reached this way (W4-12). `T.f` alone is also the key
                         * of every ordinary method, so `area(c)` used to run
                         * `c.area()` and a free `describe(c)` could run the
                         * method instead of itself. */
                        snprintf(q, qn, AETHER_EXT_METHOD_PREFIX "%s.%s", recvType, tok->value);
                        bool isExt = (bindingTableGet(p->funcReturns, q, strlen(q)) != NULL);
                        free(q);
                        if (isExt) {
                            /* Build recv.f(rest...): the call's children are
                             * [recv, rest...] (recv duplicated into left), exactly
                             * as parsePostfix builds a method call. */
                            AST *mcall = newASTNode(AST_PROCEDURE_CALL, tok);
                            setLeft(mcall, recv);
                            for (int i = 0; i < args->child_count; i++) {
                                addChild(mcall, args->children[i]);
                                args->children[i] = NULL;
                            }
                            args->child_count = 0;
                            freeAST(args);
                            free(recvType);
                            setTypeAST(mcall, TYPE_UNKNOWN);
                            if (surfaceAlias) {
                                aetherAstRegisterCallSurfaceName(mcall, surfaceAlias);
                                free(surfaceAlias);
                            }
                            return parsePostfix(p, mcall);
                        }
                    }
                    free(recvType);
                }
            }

            AST *call;
            if (strcasecmp(tokValue, "writeln") == 0) {
                /* Keep the (canonical) token: the AST effect/purity checks and
                 * compiler getLine() read the true call line from it. rea
                 * builds these with a NULL token, but nothing keys on that. */
                call = newASTNode(AST_WRITELN, tok);
                freeToken(tok);
            } else if (strcasecmp(tokValue, "write") == 0) {
                call = newASTNode(AST_WRITE, tok);
                freeToken(tok);
            } else {
                call = newASTNode(AST_PROCEDURE_CALL, tok);
            }
            moveArgsOntoCall(call, args);
            setTypeAST(call, TYPE_UNKNOWN);
            /* `printf("%s %.2f%n", ...)`: Java's `%n` is no format here, so
             * the line printed `cy 13.50%n` and no new line (a model tester's
             * Java series, checked ahead of round 503). A warning: the
             * program runs as before. */
            if (!p->forwardScan && !p->detachedText && call->type == AST_PROCEDURE_CALL &&
                strcasecmp(tokValue, "printf") == 0 && call->child_count >= 1 && call->children[0] &&
                call->children[0]->type == AST_STRING && call->children[0]->token &&
                call->children[0]->token->value) {
                for (const char *c = call->children[0]->token->value; *c; c++) {
                    if (c[0] == '%' && c[1] == '%') { c++; continue; }
                    if (c[0] == '%' && c[1] == 'n') {
                        aetherSemanticReportCoded("FMT-001", "format", idLine,
                                                  "printf has no `%n`: it prints \"%n\" and no new line; end the "
                                                  "format with `\\n`.", 0);
                        break;
                    }
                }
            }
            if (aetherCheckPrintPlaceholders(p, call, surfaceAlias, idLine)) {
                free(surfaceAlias);
                freeAST(call);
                return NULL;
            }
            if (surfaceAlias) {
                aetherAstRegisterCallSurfaceName(call, surfaceAlias);
                free(surfaceAlias);
            }
            if (!aetherLowerStdlibCall(p, call, idLine)) {
                freeAST(call);
                return NULL;
            }
            aetherNoteStmtCall(p, call);
            return parsePostfix(p, call);
        }
        /* Inside a method's contract expression, a bare field reference lowers to
         * `myself.<field>` -- exactly as the rewriter's rewriteMethodScopedExpr
         * does (only when it is a current-class field and not a known binding). */
        if (p->inMethodContract && tok->value &&
            p->classFields &&
            !bindingTableGet(p->bindings, tok->value, strlen(tok->value)) &&
            fieldNameListHas(p->classFields, tok->value, strlen(tok->value))) {
            Token *selfTok = newToken(TOKEN_IDENTIFIER, "myself", idLine, 0);
            AST *recv = newASTNode(AST_VARIABLE, selfTok);
            setTypeAST(recv, TYPE_POINTER);
            AST *fieldVar = newASTNode(AST_VARIABLE, tok);
            AST *fa = newASTNode(AST_FIELD_ACCESS, tok);
            setLeft(fa, recv);
            setRight(fa, fieldVar);
            return parsePostfix(p, fa);
        }
        /* A nested function's name (D62) not called: functions are not
         * values (FUNC-001, D49). Unless a variable of that name is in scope. */
        if (tok->value && !p->forwardScan && nestedFnIndex(p, tok->value) >= 0 &&
            !bindingTableGet(p->bindings, tok->value, strlen(tok->value))) {
            char detail[240];
            char hint[200];
            snprintf(detail, sizeof(detail),
                     "the nested function '%s' is not a value: it cannot be stored, passed "
                     "or returned.", tok->value);
            /* The function's own name, not `name(args)` (a model tester's round 400). */
            snprintf(hint, sizeof(hint), "call it directly, `%s(...)`, with its arguments.",
                     tok->value);
            reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "nested-fn", detail, hint);
            p->hadError = true;
            freeToken(tok);
            return NULL;
        }
        /* The same for a top-level function (D49: FUNC-001 for `let g = f;`).
         * `let f = sq;` was TYPE-001 with a hint to annotate it `Real`, and
         * `apply(sq)` a bare SCOPE-001 for a name that plainly exists. */
        if (tok->value && !p->forwardScan && !p->detachedText &&
            aetherAstIsTopLevelUserFunction(tok->value) &&
            !bindingTableGet(p->bindings, tok->value, strlen(tok->value)) &&
            !fieldNameListHas(p->classFields, tok->value, strlen(tok->value))) {
            char detail[240];
            char hint[240];
            snprintf(detail, sizeof(detail),
                     "the function '%s' is not a value: it cannot be stored, passed or "
                     "returned.", tok->value);
            snprintf(hint, sizeof(hint),
                     "call it directly, `%s(...)`, with its arguments; to choose between "
                     "functions, branch with `if` and call each one.", tok->value);
            /* Ruby's and Python's `main` on the last line (a walk-ahead of a
             * model tester's habits, Ruby's). */
            if (strcmp(tok->value, "main") == 0 && p->functionDepth == 0)
                snprintf(hint, sizeof(hint), "leave this line out: the program runs `main` by itself.");
            else if (strcmp(tok->value, "main") == 0)
                snprintf(hint, sizeof(hint), "a call has parentheses, `main()`; a `main` on the last line is left "
                         "out, since the program runs `main` by itself.");
            reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "nested-fn", detail, hint);
            p->hadError = true;
            freeToken(tok);
            return NULL;
        }
        AST *node = newASTNode(AST_VARIABLE, tok);
        setTypeAST(node, TYPE_UNKNOWN);
        return parsePostfix(p, node);
    }
    /* No expression starts at this token. Report it (SYN-001) unless the token
     * opened an expression statement, where parseBlock's "expected a
     * statement" is the better message. */
    if (!(p->stmtStartAt && p->current.start == p->stmtStartAt)) {
        aetherReportMissingExpr(p, NULL);
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Binary operator ladder (mirrors rea precedence climbing)            */
/* ------------------------------------------------------------------ */

static AST *parseMul(AetherParser *p) {
    AST *node = parsePrimary(p);
    if (!node) return NULL;
    while (p->current.type == REA_TOKEN_STAR ||
           p->current.type == REA_TOKEN_SLASH ||
           p->current.type == REA_TOKEN_INT_DIV ||
           p->current.type == REA_TOKEN_PERCENT) {
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        AST *right = parsePrimary(p);
        if (!right) return NULL;
        VarType lt = node->var_type, rt = right->var_type;
        TokenType tt;
        const char *lex;
        switch (op.type) {
            case REA_TOKEN_STAR:    tt = TOKEN_MUL;     lex = "*";   break;
            case REA_TOKEN_SLASH:   tt = TOKEN_SLASH;   lex = "/";   break;
            case REA_TOKEN_INT_DIV: tt = TOKEN_INT_DIV; lex = "div"; break;
            default:                tt = TOKEN_MOD;     lex = "mod"; break;
        }
        Token *tok = newToken(tt, lex, op.line, 0);
        AST *bin = newASTNode(AST_BINARY_OP, tok);
        setLeft(bin, node);
        setRight(bin, right);
        bool leftReal = isRealType(lt), rightReal = isRealType(rt);
        bool integerOnlyOp = (tt == TOKEN_INT_DIV || tt == TOKEN_MOD);
        bool forceReal = (tt == TOKEN_SLASH) || (!integerOnlyOp && (leftReal || rightReal));
        VarType res = forceReal ? promoteRealBinaryType(lt, rt) : promoteIntegralBinaryType(lt, rt);
        setTypeAST(bin, res);
        node = bin;
    }
    return node;
}

AST *parseAdd(AetherParser *p) {
    AST *node = parseMul(p);
    if (!node) return NULL;
    while (p->current.type == REA_TOKEN_PLUS || p->current.type == REA_TOKEN_MINUS) {
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        AST *right = parseMul(p);
        if (!right) return NULL;
        TokenType tt = (op.type == REA_TOKEN_PLUS) ? TOKEN_PLUS : TOKEN_MINUS;
        Token *tok = newToken(tt, (tt == TOKEN_PLUS) ? "+" : "-", op.line, 0);
        AST *bin = newASTNode(AST_BINARY_OP, tok);
        setLeft(bin, node);
        setRight(bin, right);
        VarType lt = node->var_type, rt = right->var_type;
        VarType res;
        bool leftReal = isRealType(lt), rightReal = isRealType(rt);
        if (tt == TOKEN_PLUS && (isPascalStringType(lt) || isPascalStringType(rt) ||
                                 isPascalCharType(lt) || isPascalCharType(rt))) {
            res = inferBinaryOpType(lt, rt);
        } else if (leftReal || rightReal) {
            res = promoteRealBinaryType(lt, rt);
        } else {
            res = promoteIntegralBinaryType(lt, rt);
        }
        setTypeAST(bin, res);
        node = bin;
    }
    return node;
}

/* Shift/bitwise-and/xor/or (below) mirror rea's parseShift / parseBitwiseAnd /
 * parseBitwiseXor / parseBitwiseOr verbatim (external/rea/src/rea/parser.c),
 * consistent with the "Type promotion helpers (verbatim from rea parser.c)"
 * reuse above. Deliberately not restricted to Int operands: an identifier
 * reference is typed TYPE_UNKNOWN until a later pass resolves it (see
 * AST_VARIABLE in parsePrimary), so a parse-time Int-only check would reject
 * `x & y` for any plain variable `x`/`y` -- the real type check already lives
 * in the VM opcode handlers (vm.c `case AND: case OR: case XOR:` and `case
 * SHL: case SHR:`), which accept Int (bitwise) or Bool (eager, non-short-
 * circuit logical -- distinct from `&&`/`||`'s short-circuit evaluation) and
 * reject everything else at runtime. */
static AST *parseShift(AetherParser *p) {
    AST *node = parseAdd(p);
    if (!node) return NULL;
    while (p->current.type == REA_TOKEN_SHIFT_LEFT || p->current.type == REA_TOKEN_SHIFT_RIGHT) {
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        AST *right = parseAdd(p);
        if (!right) return NULL;
        TokenType tt = (op.type == REA_TOKEN_SHIFT_LEFT) ? TOKEN_SHL : TOKEN_SHR;
        const char *lex = (tt == TOKEN_SHL) ? "<<" : ">>";
        Token *tok = newToken(tt, lex, op.line, 0);
        AST *bin = newASTNode(AST_BINARY_OP, tok);
        setLeft(bin, node);
        setRight(bin, right);
        VarType lt = node->var_type, rt = right->var_type;
        VarType res = (lt == TYPE_INT64 || rt == TYPE_INT64) ? TYPE_INT64 : TYPE_INT32;
        setTypeAST(bin, res);
        node = bin;
    }
    return node;
}

/* W4-15 (D32): comparisons do not chain, and `not` stays a tight unary.
 * The comparison and equality loops are left-associative, so `0 <= i < n` was
 * `(0 <= i) < n` (true for i = -3) and `x == y == z` compared a Bool with z;
 * `not a == b` is `(not a) == b`. A Python-prior model writes all three. A
 * second unparenthesised comparison, a relational operand of `==`/`!=`, or a
 * bare `not`/`!` operand of a comparison is a coded PREC-001 error (Rust's
 * rule); parentheses state the intent and are accepted. */
static void aetherReportCmpChain(AetherParser *p, const char *first, const char *second,
                                 bool rightGrouped, int line) {
    char detail[240];
    if (rightGrouped) {
        snprintf(detail, sizeof(detail),
                 "comparison operators do not chain: `a %s b %s c` means `a %s (b %s c)`, "
                 "which compares a with a Bool.", first, second, first, second);
    } else {
        snprintf(detail, sizeof(detail),
                 "comparison operators do not chain: `a %s b %s c` means `(a %s b) %s c`, "
                 "which compares a Bool with c.", first, second, first, second);
    }
    reportAetherAstError(aetherSemanticGetSourcePath(), line, "precedence", detail,
                         "write each comparison once and join them: `0 <= i && i < n`.");
    p->hadError = true;
}

static void aetherReportBareNotCmp(AetherParser *p, const char *op, int line) {
    char detail[200];
    snprintf(detail, sizeof(detail),
             "`not` and `!` apply only to the operand right after them: `not a %s b` "
             "means `(not a) %s b`.", op, op);
    char hint[160];
    if (strcmp(op, "==") == 0 || strcmp(op, "!=") == 0) {
        snprintf(hint, sizeof(hint), "write `a %s b`, or `not (a %s b)`.",
                 strcmp(op, "==") == 0 ? "!=" : "==", op);
    } else {
        snprintf(hint, sizeof(hint), "write `not (a %s b)`.", op);
    }
    reportAetherAstError(aetherSemanticGetSourcePath(), line, "precedence", detail, hint);
    p->hadError = true;
}

static const char *aetherRelOpText(ReaTokenType t) {
    switch (t) {
        case REA_TOKEN_GREATER:       return ">";
        case REA_TOKEN_GREATER_EQUAL: return ">=";
        case REA_TOKEN_LESS:          return "<";
        case REA_TOKEN_LESS_EQUAL:    return "<=";
        case REA_TOKEN_EQUAL_EQUAL:   return "==";
        case REA_TOKEN_BANG_EQUAL:    return "!=";
        default:                      return "?";
    }
}

/* D68: `k in m` is has(m, k) and `k not in m` is !has(m, k), when the right
 * operand is a map. `in` has no other infix use in an expression (a loop or
 * quantifier header consumes its own `in` before parsing an expression), so
 * the operand is parsed once tentatively, silently, to learn its type; any
 * other right operand leaves the parse exactly as it was. */
static AST *aetherTryParseMapMembership(AetherParser *p, AST *left) {
    bool negate = isAetherKeyword(&p->current, "not");
    if (negate) {
        ReaToken next = aetherPeekToken(p);
        if (!(next.type == REA_TOKEN_IDENTIFIER && next.length == 2 &&
              strncmp(next.start, "in", 2) == 0))
            return NULL;
    } else if (!isAetherKeyword(&p->current, "in")) {
        return NULL;
    }
    if (p->forwardScan) return NULL;
    AetherParseMark rewind = aetherMarkSave(p);
    bool savedErr = p->hadError;
    int mark = p->pendingObjLitCount;
    int diagCount = g_aetherAstDiagCount;
    int muted = aetherMuteStderr();
    aetherAdvance(p);
    if (negate) aetherAdvance(p);
    AST *probe = parseShift(p);
    char *mt = (probe && !p->hadError) ? aetherMapTypeNameOfExpr(p, probe) : NULL;
    aetherUnmuteStderr(muted);
    g_aetherAstDiagCount = diagCount;
    if (probe) freeAST(probe);
    AST *probeHoists = aetherTakePendingHoists(p, mark);
    if (probeHoists) freeAST(probeHoists);
    aetherMarkRestore(p, &rewind);
    p->hadError = savedErr;
    if (!mt) return NULL;
    free(mt);
    int line = p->current.line;
    aetherAdvance(p);
    if (negate) aetherAdvance(p);
    AST *mapExpr = parseShift(p);
    if (!mapExpr) return NULL;
    Token *tok = newToken(TOKEN_IDENTIFIER, "aether_map_has", line, 0);
    AST *call = newASTNode(AST_PROCEDURE_CALL, tok);
    freeToken(tok);
    addChild(call, mapExpr);
    addChild(call, left);
    setTypeAST(call, TYPE_BOOLEAN);
    aetherAstRegisterCallSurfaceName(call, "has");
    if (!negate) return call;
    Token *notTok = newToken(TOKEN_NOT, "!", line, 0);
    AST *neg = newASTNode(AST_UNARY_OP, notTok);
    freeToken(notTok);
    setLeft(neg, call);
    setTypeAST(neg, TYPE_BOOLEAN);
    return neg;
}

static AST *parseComparison(AetherParser *p) {
    AST *node = parseShift(p);
    if (!node) return NULL;
    {
        AST *member = aetherTryParseMapMembership(p, node);
        if (member) node = member;
    }
    bool leftBareNot = (node == g_aetherBareNot);
    int count = 0;
    const char *firstOp = NULL;
    while (p->current.type == REA_TOKEN_GREATER || p->current.type == REA_TOKEN_GREATER_EQUAL ||
           p->current.type == REA_TOKEN_LESS || p->current.type == REA_TOKEN_LESS_EQUAL) {
        if (count > 0) {
            aetherReportCmpChain(p, firstOp, aetherRelOpText(p->current.type), false,
                                 p->current.line);
            freeAST(node);
            return NULL;
        }
        if (leftBareNot) {
            aetherReportBareNotCmp(p, aetherRelOpText(p->current.type), p->current.line);
            freeAST(node);
            return NULL;
        }
        firstOp = aetherRelOpText(p->current.type);
        count++;
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        AST *right = parseShift(p);
        if (!right) return NULL;
        TokenType tt;
        const char *lex;
        switch (op.type) {
            case REA_TOKEN_GREATER:       tt = TOKEN_GREATER;       lex = ">";  break;
            case REA_TOKEN_GREATER_EQUAL: tt = TOKEN_GREATER_EQUAL; lex = ">="; break;
            case REA_TOKEN_LESS:          tt = TOKEN_LESS;          lex = "<";  break;
            default:                      tt = TOKEN_LESS_EQUAL;    lex = "<="; break;
        }
        Token *tok = newToken(tt, lex, op.line, 0);
        AST *bin = newASTNode(AST_BINARY_OP, tok);
        setLeft(bin, node);
        setRight(bin, right);
        setTypeAST(bin, TYPE_BOOLEAN);
        node = bin;
    }
    g_aetherBareRel = (count > 0) ? node : NULL;
    g_aetherBareNot = (count == 0 && leftBareNot) ? node : NULL;
    return node;
}

/* True if `node`'s inferred Aether type is an opaque TOON handle (ToonDoc/
 * ToonNode), the only types against which `== nil` lowers to `== -1`. */
static bool aetherOperandIsOpaqueHandle(AetherParser *p, AST *node) {
    if (!node) return false;
    char *tn = inferLetTypeName(p, node);
    bool opaque = tn && (strcmp(tn, "ToonDoc") == 0 || strcmp(tn, "ToonNode") == 0);
    free(tn);
    return opaque;
}

/* Replace an AST_NIL node with integer `-1` (the rewriter's opaque-nil lowering),
 * built as AST_UNARY_OP(-, NUMBER 1) -- the shape rea parses from the text `-1`. */
static AST *aetherNilToMinusOne(AST *nilNode) {
    int line = (nilNode && nilNode->token) ? nilNode->token->line : 0;
    if (nilNode) freeAST(nilNode);
    Token *oneTok = newToken(TOKEN_INTEGER_CONST, "1", line, 0);
    AST *one = newASTNode(AST_NUMBER, oneTok);
    setTypeAST(one, TYPE_INT64);
    one->i_val = 1;
    Token *minusTok = newToken(TOKEN_MINUS, "-", line, 0);
    AST *neg = newASTNode(AST_UNARY_OP, minusTok);
    setLeft(neg, one);
    setTypeAST(neg, TYPE_INT64);
    return neg;
}

static AST *parseEquality(AetherParser *p) {
    AST *node = parseComparison(p);
    if (!node) return NULL;
    int count = 0;
    const char *firstOp = NULL;
    while (p->current.type == REA_TOKEN_EQUAL_EQUAL || p->current.type == REA_TOKEN_BANG_EQUAL) {
        const char *opText = aetherRelOpText(p->current.type);
        if (count > 0 || node == g_aetherBareRel) {
            const char *prev = count > 0 ? firstOp
                             : (node->token && node->token->value ? node->token->value : "<");
            aetherReportCmpChain(p, prev, opText, false, p->current.line);
            freeAST(node);
            return NULL;
        }
        if (node == g_aetherBareNot) {
            aetherReportBareNotCmp(p, opText, p->current.line);
            freeAST(node);
            return NULL;
        }
        firstOp = opText;
        count++;
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        AST *right = parseComparison(p);
        if (!right) return NULL;
        if (right == g_aetherBareRel) {
            aetherReportCmpChain(p, opText,
                                 right->token && right->token->value ? right->token->value : "<",
                                 true, op.line);
            freeAST(node);
            freeAST(right);
            return NULL;
        }
        /* Opaque-handle nil comparison: `handle == nil` / `nil == handle` ->
         * `handle == -1` (rewriteAetherOpaqueNilComparisons). Only when exactly one
         * side is nil and the other is a ToonDoc/ToonNode-typed operand. */
        bool leftNil = (node->type == AST_NIL);
        bool rightNil = (right->type == AST_NIL);
        if (leftNil ^ rightNil) {
            if (rightNil && aetherOperandIsOpaqueHandle(p, node)) {
                right = aetherNilToMinusOne(right);
            } else if (leftNil && aetherOperandIsOpaqueHandle(p, right)) {
                node = aetherNilToMinusOne(node);
            }
        }
        TokenType tt = (op.type == REA_TOKEN_EQUAL_EQUAL) ? TOKEN_EQUAL : TOKEN_NOT_EQUAL;
        Token *tok = newToken(tt, (tt == TOKEN_EQUAL) ? "==" : "!=", op.line, 0);
        AST *bin = newASTNode(AST_BINARY_OP, tok);
        setLeft(bin, node);
        setRight(bin, right);
        setTypeAST(bin, TYPE_BOOLEAN);
        node = bin;
    }
    return node;
}

/* PREC-001: `flags & mask != 0` parses as `flags & (mask != 0)`.
 *
 * `&`, `|` and `^` all bind LOOSER than the comparison operators, so a mask
 * test written without parentheses changes both the grouping and the result:
 *
 *     (flags & mask) != 0   ->  true   (Bool, what was meant)
 *      flags & mask != 0    ->  flags & 1, an Int combined with a Bool
 *
 * It was a warning until language 2026-10-27-3; a Bool binding read the Int
 * as true when it was not 0, so `6 & 3 != 0` gave false. D88 makes it an
 * error. Only when the left operand is provably Int -- an integer literal, or
 * a variable whose declared type is exactly `Int` -- and the comparison is not
 * in parentheses: `&` and `|` double as EAGER boolean operators on Bool
 * operands (`ready & n == 0`), and `7 & (3 != 0)` states its grouping. Any
 * other Int combined with a Bool is TYPE-001 from the typed pass. */
static int aetherNodeIsComparison(const AST *node) {
    const char *op;
    if (!node || node->type != AST_BINARY_OP || !node->token || !node->token->value) {
        return 0;
    }
    op = node->token->value;
    return strcmp(op, "==") == 0 || strcmp(op, "!=") == 0 ||
           strcmp(op, "<") == 0  || strcmp(op, "<=") == 0 ||
           strcmp(op, ">") == 0  || strcmp(op, ">=") == 0;
}

static int aetherNodeIsDeclaredInt(AetherParser *p, const AST *node) {
    if (!node) {
        return 0;
    }
    if (node->type == AST_NUMBER) {
        return node->var_type == TYPE_INT64 || node->var_type == TYPE_INT32 ||
               node->var_type == TYPE_INTEGER;
    }
    if (node->type == AST_VARIABLE && node->token && node->token->value && p->bindings) {
        const char *t = bindingTableGet(p->bindings, node->token->value,
                                        strlen(node->token->value));
        return t && strcmp(t, "Int") == 0;
    }
    return 0;
}

static void aetherReportBitwisePrecedence(AetherParser *p, const char *opText,
                                          const AST *left, const AST *right, int line) {
    char detail[288];
    char hint[160];
    if (!aetherNodeIsComparison(right) || right == g_aetherParenExpr ||
        !aetherNodeIsDeclaredInt(p, left)) {
        return;
    }
    snprintf(detail, sizeof(detail),
             "'%s' binds looser than '%s', so this parses as `a %s (b %s c)`, an Int "
             "combined with a Bool.",
             opText, right->token->value, opText, right->token->value);
    snprintf(hint, sizeof(hint), "parenthesize the mask: `(a %s b) %s c`.", opText,
             right->token->value);
    reportAetherAstError(aetherSemanticGetSourcePath(), line, "precedence", detail, hint);
    p->hadError = true;
}

static AST *parseBitwiseAnd(AetherParser *p) {
    AST *node = parseEquality(p);
    if (!node) return NULL;
    while (p->current.type == REA_TOKEN_AND) {
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        g_aetherParenExpr = NULL;
        AST *right = parseEquality(p);
        if (!right) return NULL;
        aetherReportBitwisePrecedence(p, "&", node, right, op.line);
        Token *tok = newToken(TOKEN_AND, "&", op.line, 0);
        AST *bin = newASTNode(AST_BINARY_OP, tok);
        setLeft(bin, node);
        setRight(bin, right);
        VarType lt = node->var_type, rt = right->var_type;
        VarType res = (lt == TYPE_INT64 || rt == TYPE_INT64) ? TYPE_INT64 : TYPE_INT32;
        setTypeAST(bin, res);
        node = bin;
    }
    return node;
}

static AST *parseBitwiseXor(AetherParser *p) {
    AST *node = parseBitwiseAnd(p);
    if (!node) return NULL;
    while (p->current.type == REA_TOKEN_XOR) {
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        g_aetherParenExpr = NULL;
        AST *right = parseBitwiseAnd(p);
        if (!right) return NULL;
        const char *lexeme = (strncmp(op.start, "xor", op.length) == 0) ? "xor" : "^";
        aetherReportBitwisePrecedence(p, lexeme, node, right, op.line);
        Token *tok = newToken(TOKEN_XOR, lexeme, op.line, 0);
        AST *bin = newASTNode(AST_BINARY_OP, tok);
        setLeft(bin, node);
        setRight(bin, right);
        VarType lt = node->var_type, rt = right->var_type;
        VarType res;
        if (lt == TYPE_BOOLEAN && rt == TYPE_BOOLEAN) {
            res = TYPE_BOOLEAN;
        } else if (lt == TYPE_INT64 || rt == TYPE_INT64) {
            res = TYPE_INT64;
        } else {
            res = TYPE_INT32;
        }
        setTypeAST(bin, res);
        node = bin;
    }
    return node;
}

static AST *parseBitwiseOr(AetherParser *p) {
    AST *node = parseBitwiseXor(p);
    if (!node) return NULL;
    while (p->current.type == REA_TOKEN_OR) {
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        g_aetherParenExpr = NULL;
        AST *right = parseBitwiseXor(p);
        if (!right) return NULL;
        aetherReportBitwisePrecedence(p, "|", node, right, op.line);
        Token *tok = newToken(TOKEN_OR, "|", op.line, 0);
        AST *bin = newASTNode(AST_BINARY_OP, tok);
        setLeft(bin, node);
        setRight(bin, right);
        VarType lt = node->var_type, rt = right->var_type;
        VarType res = (lt == TYPE_INT64 || rt == TYPE_INT64) ? TYPE_INT64 : TYPE_INT32;
        setTypeAST(bin, res);
        node = bin;
    }
    return node;
}

static AST *parseLogicalAnd(AetherParser *p) {
    AST *node = parseBitwiseOr(p);
    if (!node) return NULL;
    while (p->current.type == REA_TOKEN_AND_AND || isAetherKeyword(&p->current, "and")) {
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        int mark = p->pendingObjLitCount;
        AST *right = parseBitwiseOr(p);
        if (!right) return NULL;
        Token *tok = newToken(TOKEN_AND, "&&", op.line, 0);
        AST *bin = newASTNode(AST_BINARY_OP, tok);
        setLeft(bin, node);
        setRight(bin, right);
        setTypeAST(bin, TYPE_BOOLEAN);
        /* The right operand runs only when the left is true: its hoists too. */
        node = aetherDeferShortCircuitHoists(p, bin, mark, true);
        if (!node) return NULL;
    }
    return node;
}

static AST *parseLogicalOr(AetherParser *p) {
    AST *node = parseLogicalAnd(p);
    if (!node) return NULL;
    while (p->current.type == REA_TOKEN_OR_OR || isAetherKeyword(&p->current, "or")) {
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        int mark = p->pendingObjLitCount;
        AST *right = parseLogicalAnd(p);
        if (!right) return NULL;
        Token *tok = newToken(TOKEN_OR, "||", op.line, 0);
        AST *bin = newASTNode(AST_BINARY_OP, tok);
        setLeft(bin, node);
        setRight(bin, right);
        setTypeAST(bin, TYPE_BOOLEAN);
        /* The right operand runs only when the left is false: its hoists too. */
        node = aetherDeferShortCircuitHoists(p, bin, mark, false);
        if (!node) return NULL;
    }
    return node;
}

/* Ternary conditional `c ? a : b` (mirrors rea parseConditional). Binds looser
 * than `||` but tighter than assignment. Produces AST_TERNARY(token=TOKEN_IF "?",
 * left=cond, right=then, extra=else) -- the same shape parseIfExpr builds and the
 * shape the builtin pre-pass's `(cond ? a : b)` lowering expects. The branches are
 * full expressions (rea uses parseAssignment), so recurse through parseExpr. */
/* `m["b"] ?? 0` or Kotlin's `m["b"] ?: 0`: the hint as `get(m, "b", 0)` when
 * the text before the `?` is a map read and a plain value follows (a walk-ahead
 * of a model tester's Kotlin and Swift habits). */
static const char *aetherCoalesceHint(const char *q, const char *src, char *buf, size_t n) {
    static const char *generic = "for a map write `get(m, key, default)`; for a record test `p != nil`.";
    if (!q || !src) return generic;
    const char *end = q;
    while (end > src && (end[-1] == ' ' || end[-1] == '\t')) end--;
    /* Swift's `Int(s) ?? 0` and Kotlin's `s.toIntOrNull() ?: 0` were told of
     * maps and records (a model tester's Swift series, walked ahead of round
     * 607). */
    if (end > src && end[-1] == ')') {
        int pd = 0;
        const char *po = NULL;
        for (const char *c = end - 1; c > src && c > end - 120 && *c != '\n'; c--) {
            if (*c == ')') pd++;
            else if (*c == '(' && --pd == 0) { po = c; break; }
        }
        const char *fn = po;
        while (fn && fn > src && (isalnum((unsigned char)fn[-1]) || fn[-1] == '_')) fn--;
        int fl = po ? (int)(po - fn) : 0;
        const char *a0 = NULL, *a1 = NULL;
        bool isInt = false, ok = false;
        if (po && ((fl == 3 && strncmp(fn, "Int", 3) == 0) || (fl == 6 && strncmp(fn, "Double", 6) == 0) ||
                   (fl == 5 && strncmp(fn, "Float", 5) == 0))) {
            isInt = *fn == 'I';
            a0 = po + 1;
            a1 = end - 1;
            ok = a1 > a0 && a1 - a0 < 60;
        } else if (po && po + 1 == end - 1 && fn > src && fn[-1] == '.' &&
                   ((fl == 11 && strncmp(fn, "toIntOrNull", 11) == 0) ||
                    (fl == 14 && strncmp(fn, "toDoubleOrNull", 14) == 0))) {
            isInt = fn[2] == 'I';
            a1 = fn - 1;
            a0 = a1;
            while (a0 > src && (isalnum((unsigned char)a0[-1]) || a0[-1] == '_' || a0[-1] == '.')) a0--;
            ok = a1 > a0 && a1 - a0 < 60;
        }
        if (ok) {
            const char *d = q + 2;
            while (*d == ' ' || *d == '\t') d++;
            int dl = 0;
            while (dl < 40 && d[dl] && d[dl] != ';' && d[dl] != ')' && d[dl] != ']' && d[dl] != ',' &&
                   d[dl] != '\n' && d[dl] != '}')
                dl++;
            while (dl > 0 && (d[dl - 1] == ' ' || d[dl - 1] == '\t')) dl--;
            const char *parse = isInt ? "try_parse_int" : "try_parse_real";
            bool zero = (dl == 1 && *d == '0') || (dl == 3 && strncmp(d, "0.0", 3) == 0);
            if (zero)
                snprintf(buf, n, "a number from a text is checked on a line above, `let (n, ok) = %s(%.*s);`, "
                         "which gives `n` %s when it is not a number; then use `n`.",
                         parse, (int)(a1 - a0), a0, isInt ? "0" : "0.0");
            else if (dl > 0 && dl < 40)
                snprintf(buf, n, "a number from a text is checked on a line above, `let (n, ok) = %s(%.*s);`, "
                         "then `if !ok { n = %.*s; }`; then use `n`.", parse, (int)(a1 - a0), a0, dl, d);
            else
                snprintf(buf, n, "a number from a text is checked on a line above, `let (n, ok) = %s(%.*s);`, "
                         "then test `ok`.", parse, (int)(a1 - a0), a0);
            return buf;
        }
    }
    if (end <= src || end[-1] != ']') return generic;
    int depth = 0;
    const char *open = NULL;
    for (const char *c = end - 1; c > src && c > end - 200 && *c != '\n'; c--) {
        if (*c == ']') depth++;
        else if (*c == '[' && --depth == 0) { open = c; break; }
    }
    if (!open) return generic;
    const char *name = open;
    while (name > src && (isalnum((unsigned char)name[-1]) || name[-1] == '_' || name[-1] == '.')) name--;
    if (name == open || !(isalpha((unsigned char)*name) || *name == '_')) return generic;
    const char *d = q + 2;
    while (*d == ' ' || *d == '\t') d++;
    int dl = 0;
    while (dl < 40 && d[dl] && d[dl] != ';' && d[dl] != ')' && d[dl] != ',' && d[dl] != '\n' && d[dl] != '}') dl++;
    while (dl > 0 && (d[dl - 1] == ' ' || d[dl - 1] == '\t')) dl--;
    if (dl == 0 || dl >= 40) return generic;
    /* `grid[0] ?? -1`, from Swift's `grid.first ?? -1`: a position is a
     * list's, and `get` reads maps (a Swift walk ahead of round 616). */
    int il = (int)(end - 1 - open - 1);
    bool digits = il > 0 && il < 10;
    for (int k = 0; digits && k < il; k++)
        if (!isdigit((unsigned char)open[1 + k])) digits = false;
    if (digits) {
        snprintf(buf, n, "a list's value with a default is `if length(%.*s) > %.*s { %.*s[%.*s] } else { %.*s }`; "
                 "a map read with a default is `get(m, key, default)`.", (int)(open - name), name, il, open + 1,
                 (int)(open - name), name, il, open + 1, dl, d);
        return buf;
    }
    snprintf(buf, n, "a map read with a default is `get(%.*s, %.*s, %.*s)`; for a record test `p != nil`.",
             (int)(open - name), name, (int)(end - 1 - open - 1), open + 1, dl, d);
    return buf;
}

static AST *parseConditional(AetherParser *p) {
    AST *cond = parseLogicalOr(p);
    if (!cond) return NULL;
    if (p->current.type != REA_TOKEN_QUESTION) return cond;
    ReaToken question = p->current;
    aetherAdvance(p); /* consume '?' */
    if ((p->current.type == REA_TOKEN_QUESTION || p->current.type == REA_TOKEN_COLON) &&
        !p->hadError && !p->forwardScan && !p->detachedText) {
        char coalesce[200];
        reportAetherAstError(aetherSemanticGetSourcePath(), question.line, "parser",
                p->current.type == REA_TOKEN_QUESTION ? "`??` is not Aether syntax."
                                                      : "`?:` is not Aether syntax.",
                aetherCoalesceHint(question.start, p->lexer.source, coalesce, sizeof(coalesce)));
        p->hadError = true;
        freeAST(cond);
        return NULL;
    }
    if (p->current.type == REA_TOKEN_DOT && !p->hadError && !p->forwardScan && !p->detachedText) {
        reportAetherAstError(aetherSemanticGetSourcePath(), question.line, "parser",
                "`?.` is not Aether syntax: a field is read with `.`.",
                "test for `nil` first: `if p != nil { ... p.name ... }`.");
        p->hadError = true;
        freeAST(cond);
        return NULL;
    }
    aetherNoteOperator(p, &question);
    int thenMark = p->pendingObjLitCount;
    AST *thenBranch = parseExpr(p);
    if (!thenBranch) { p->hadError = true; freeAST(cond); return NULL; }
    if (p->current.type != REA_TOKEN_COLON) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "Expected ':' in conditional expression.", NULL);
        p->hadError = true;
        freeAST(cond); freeAST(thenBranch);
        return NULL;
    }
    ReaToken colon = p->current;
    aetherAdvance(p); /* consume ':' */
    aetherNoteOperator(p, &colon);
    int elseMark = p->pendingObjLitCount;
    AST *elseBranch = parseExpr(p);
    if (!elseBranch) { p->hadError = true; freeAST(cond); freeAST(thenBranch); return NULL; }
    Token *tok = newToken(TOKEN_IF, "?", question.line, 0);
    AST *node = newASTNode(AST_TERNARY, tok);
    setLeft(node, cond);
    setRight(node, thenBranch);
    setExtra(node, elseBranch);
    setTypeAST(node, resolveConditionalType(thenBranch, elseBranch));
    /* Only one branch runs: so do only its hoists. */
    return aetherDeferConditionalHoists(p, node, thenMark, elseMark);
}

/* Assignment is right-associative and only valid with an lvalue on the left
 * (mirrors rea parseAssignment). Produces AST_ASSIGN. */
/* A target that can be read twice: names, fields, places and map keys with no
 * call in them. */
static bool aetherPureTarget(AST *n) {
    if (!n) return true;
    if (n->type != AST_VARIABLE && n->type != AST_FIELD_ACCESS && n->type != AST_ARRAY_ACCESS &&
        n->type != AST_NUMBER && n->type != AST_STRING && n->type != AST_BINARY_OP && !aetherIsMapGet(n))
        return false;
    if (!aetherPureTarget(n->left) || !aetherPureTarget(n->right) || !aetherPureTarget(n->extra))
        return false;
    for (int i = 0; i < n->child_count; i++)
        if (!aetherPureTarget(n->children[i])) return false;
    return true;
}

AST *parseExpr(AetherParser *p) {
    AST *left = parseConditional(p);
    if (!left) return NULL;
    if ((left->type == AST_VARIABLE || left->type == AST_FIELD_ACCESS ||
         left->type == AST_ARRAY_ACCESS || aetherIsMapGet(left)) &&
        (p->current.type == REA_TOKEN_EQUAL ||
         p->current.type == REA_TOKEN_PLUS_EQUAL ||
         p->current.type == REA_TOKEN_MINUS_EQUAL ||
         p->current.type == REA_TOKEN_STAR_EQUAL ||
         p->current.type == REA_TOKEN_SLASH_EQUAL ||
         p->current.type == REA_TOKEN_PERCENT_EQUAL)) {
        ReaToken op = p->current;
        aetherAdvance(p);
        aetherNoteOperator(p, &op);
        AST *value = parseExpr(p);
        if (!value) { aetherReportMissingExpr(p, NULL); return NULL; }
        if (op.type == REA_TOKEN_EQUAL || op.type == REA_TOKEN_PLUS_EQUAL)
            aetherWarnTextTemplateValue(p, value, op.line);
        /* `total = 0;` with no `let`: remembered for the SCOPE-001 hint, which
         * says to declare it (a model tester's round 417). */
        if (op.type == REA_TOKEN_EQUAL && left->type == AST_VARIABLE && left->token &&
            left->token->value && p->bindings &&
            !bindingTableGet(p->bindings, left->token->value, strlen(left->token->value))) {
            char *valueType = inferLetTypeName(p, value);
            char locals[400] = "";
            size_t used = 0;
            for (size_t i = p->bindings->scopeMark; i < p->bindings->count; i++) {
                const char *nm = p->bindings->items[i].name;
                if (!nm || strncmp(nm, "__", 2) == 0) continue;
                int w = snprintf(locals + used, sizeof(locals) - used, "%s%s", used ? ", " : "", nm);
                if (w < 0 || (size_t)w >= sizeof(locals) - used) break;
                used += (size_t)w;
            }
            aetherDiagNoteBareAssign(left->token->value, valueType, locals);
            free(valueType);
        } else if (op.type == REA_TOKEN_EQUAL && left->type == AST_VARIABLE && left->token && left->token->value &&
                   p->bindings && !p->forwardScan) {
            char *valueType = inferLetTypeName(p, value);
            aetherDiagNoteBoundAssign(left->token->value, valueType);
            free(valueType);
        }
        /* `xs += [4]` is `xs = xs + [4]` (D7); it stopped at run time with
         * "Operands must be numbers" (a model tester, 2026-12-02). Only when
         * reading the target twice changes nothing. */
        if (op.type == REA_TOKEN_PLUS_EQUAL && aetherPureTarget(left)) {
            char *leftType = inferLetTypeName(p, left);
            bool isList = leftType && aetherTypeNameIsArray(leftType);
            bool leftKnown = leftType != NULL;
            free(leftType);
            /* A record's field has no type here: a list on the right says it.
             * A Text on the left is not a list: `t += xs` stays as it was. */
            if (!isList && !leftKnown) {
                char *rightType = value->type == AST_ARRAY_LITERAL ? NULL : aetherArrayOperandTypeName(p, value);
                isList = value->type == AST_ARRAY_LITERAL || (rightType && aetherTypeNameIsArray(rightType));
                free(rightType);
            }
            if (isList) {
                AST *sum = newASTNode(AST_BINARY_OP, newToken(TOKEN_PLUS, "+", op.line, 0));
                /* A chain that is not equal to itself has a computed map key. */
                AST *was = copyAST(left);
                if (!aetherChainEqual(left, left)) was = aetherMapHoistFieldReceivers(p, was);
                setLeft(sum, was);
                setRight(sum, value);
                setTypeAST(sum, promoteIntegralBinaryType(left->var_type, value->var_type));
                AST *set = newASTNode(AST_ASSIGN, newToken(TOKEN_ASSIGN, "=", op.line, 0));
                setLeft(set, left);
                setRight(set, sum);
                setTypeAST(set, left->var_type);
                return set;
            }
        }
        /* Mirror rea parseAssignment: a compound assignment `x OP= v` lowers to an
         * AST_ASSIGN whose token carries the arithmetic op (TOKEN_PLUS/...); the
         * backend reads the lvalue, applies OP with the value, and stores -- so the
         * lvalue is evaluated once. Plain `=` keeps TOKEN_ASSIGN. */
        TokenType assignType = TOKEN_ASSIGN;
        const char *assignLex = "=";
        if (op.type == REA_TOKEN_PLUS_EQUAL)         { assignType = TOKEN_PLUS;  assignLex = "+"; }
        else if (op.type == REA_TOKEN_MINUS_EQUAL)   { assignType = TOKEN_MINUS; assignLex = "-"; }
        else if (op.type == REA_TOKEN_STAR_EQUAL)    { assignType = TOKEN_MUL;   assignLex = "*"; }
        else if (op.type == REA_TOKEN_SLASH_EQUAL)   { assignType = TOKEN_SLASH; assignLex = "/"; }
        else if (op.type == REA_TOKEN_PERCENT_EQUAL) { assignType = TOKEN_MOD;   assignLex = "%"; }
        Token *assignTok = newToken(assignType, assignLex, op.line, 0);
        AST *node = newASTNode(AST_ASSIGN, assignTok);
        setLeft(node, left);
        setRight(node, value);
        setTypeAST(node, left->var_type);
        return node;
    }
    return left;
}

/* ------------------------------------------------------------------ */
/* Contract-expression sub-parser + guard builder (MILESTONE 3)        */
/* ------------------------------------------------------------------ */

/* Parse a standalone expression from a NUL-terminated text buffer (a contract
 * expression). A fresh lexer/parser is spun up that *shares* the parent's class
 * context, bindings, function-return table, tuple table and class field list, so
 * `self`/field references, builtin aliases and `result` all lower identically to
 * how they would in the function body. `line` stamps the produced nodes' source
 * line (the @pre/@post directive's line). With `inMethodContract` set, bare field
 * names lower to `myself.<field>`. Errors propagate via p->hadError. */
/* Recursively stamp every node's token line to `line`. A detached text-based
 * parse (parseExprFromText below) runs a fresh sub-lexer over a standalone
 * buffer, which starts its own line counter at 1 -- so every node the sub-parse
 * builds carries that fake line unless corrected. A too-early line on a
 * variable reference silently corrupts codegen: the compiler's
 * declared-after-use heuristic (CompilerLocal.decl_node's line vs. the
 * reference's line, in compileRValue's AST_VARIABLE case) treats a reference
 * whose line looks earlier than its local's declaration as out-of-scope and
 * falls back to a global lookup, producing "Undefined global variable" for a
 * perfectly valid local (this is exactly what broke tuple-return @post guards
 * referencing the per-ret temp record: only "result" was ever exercised here
 * before, and it is immune because it is registered without a decl_node). */
static void aetherStampTreeLine(AST *node, int line) {
    if (!node) return;
    if (node->token) node->token->line = line;
    aetherStampTreeLine(node->left, line);
    aetherStampTreeLine(node->right, line);
    aetherStampTreeLine(node->extra, line);
    for (int i = 0; i < node->child_count; i++) {
        aetherStampTreeLine(node->children[i], line);
    }
}

/* With `outHoists`, the expression's hoists (a quantifier's loop, D58) come
 * back in one plain compound (NULL when there are none) for the caller to
 * place ahead of the expression's use, and the sub-parser shares the main
 * parser's temp counters so their names stay unique per program. */
static AST *parseExprFromText(AetherParser *p, const char *text, int line,
                             bool inMethodContract, AST **outHoists) {
    if (outHoists) *outHoists = NULL;
    if (!text) return NULL;
    AetherParser sub;
    aetherParserInit(&sub, text, p->bindings);
    sub.currentFunctionType = p->currentFunctionType;
    sub.functionDepth = p->functionDepth;
    sub.currentClassName = p->currentClassName;
    sub.funcReturns = p->funcReturns;
    sub.fieldTypes = p->fieldTypes;
    sub.tuples = p->tuples;
    sub.nextTupleTypeId = p->nextTupleTypeId;
    sub.classFields = p->classFields;
    sub.inMethodContract = inMethodContract;
    sub.detachedText = true;
    sub.detachedLine = line;
    sub.currentReturnTypeName = p->currentReturnTypeName; /* types a sliced `result` */
    if (outHoists) {
        sub.contractHoists = true;
        sub.nextObjLitId = p->nextObjLitId;
        sub.nextLoopId = p->nextLoopId;
    }
    aetherAdvance(&sub);
    AST *expr = parseExpr(&sub);
    AST *hoists = aetherTakePendingHoists(&sub, 0);
    free(sub.pendingObjLits);
    free(sub.stmtCalls);
    if (outHoists) {
        p->nextObjLitId = sub.nextObjLitId;
        p->nextLoopId = sub.nextLoopId;
    }
    if (!expr || sub.hadError) {
        if (expr) freeAST(expr);
        if (hoists) freeAST(hoists);
        p->hadError = true;
        return NULL;
    }
    if (hoists) {
        aetherStampTreeLine(hoists, line);
        if (outHoists) *outHoists = hoists;
        else freeAST(hoists);
    }
    /* Stamp the directive line on the whole tree (not just the root) so a
     * contract error reports the @pre/@post line, not column 0 -- and so
     * variable references inside the guard carry the real source line (see
     * aetherStampTreeLine above). */
    aetherStampTreeLine(expr, line);
    return expr;
}

/* W7-09: a contract clause must be one whole expression. The guard parse stops
 * at the first token that cannot continue an expression, so `@pre x > 0, x <
 * 100` and `@post result >= 0 result <= 10` used to enforce only the first
 * comparison, and a one-line `@pre ... fn f(...)` attached the rest of the line
 * to the next function. Trial-parse the clause (stderr muted: a clause that does
 * not parse at all is reported, as before, by the authoritative guard parse) and
 * report ANN-001 at the directive line when text is left over. One trailing `;`
 * is allowed. Returns true when it reported. */
static bool aetherCheckContractClauseEnd(AetherParser *p, const char *kind,
                                         const char *text, int line) {
    if (!text || !*text || p->forwardScan) return false;
    AetherParser sub;
    aetherParserInit(&sub, text, p->bindings);
    sub.currentClassName = p->currentClassName;
    sub.funcReturns = p->funcReturns;
    sub.fieldTypes = p->fieldTypes;
    sub.tuples = p->tuples;
    sub.nextTupleTypeId = p->nextTupleTypeId;
    sub.classFields = p->classFields;
    sub.detachedText = true;
    int diagCount = g_aetherAstDiagCount;
    int saved = aetherMuteStderr();
    aetherAdvance(&sub);
    AST *expr = parseExpr(&sub);
    aetherUnmuteStderr(saved);
    g_aetherAstDiagCount = diagCount;
    bool parsed = expr && !sub.hadError;
    if (expr) freeAST(expr);
    if (!parsed) return false;
    if (sub.current.type == REA_TOKEN_SEMICOLON) aetherAdvance(&sub);
    if (sub.current.type == REA_TOKEN_EOF) return false;

    const char *rest = sub.current.start ? sub.current.start : "";
    int restLen = sub.current.length > 0 ? (int)sub.current.length : 0;
    if (restLen > 24) restLen = 24;
    size_t headLen = (rest >= text && rest <= text + strlen(text))
                         ? (size_t)(rest - text) : strlen(text);
    while (headLen > 0 && isspace((unsigned char)text[headLen - 1])) headLen--;
    if (headLen > 60) headLen = 60;
    bool isIn = restLen == 2 && strncmp(rest, "in", 2) == 0;
    bool isFn = restLen == 2 && strncmp(rest, "fn", 2) == 0;
    /* `@pre a > 0, "must be positive"`, another language's message. */
    const char *afterMark = rest + (restLen == 1 ? 1 : 0);
    while (*afterMark == ' ' || *afterMark == '\t') afterMark++;
    bool isMessage = restLen == 1 && (*rest == ',' || *rest == ':') && *afterMark == '"';
    const char *why = isIn ? "`in` tests a map's keys only"
                    : isMessage ? "a contract has no message of its own"
                    : isFn ? "an annotation takes its whole line"
                           : "join clauses with &&";
    char detail[240];
    snprintf(detail, sizeof(detail),
             "unexpected '%.*s' after the @%s expression `%.*s`; %s.",
             restLen, rest, kind, (int)headLen, text, why);
    char hint[240];
    const char *lo = NULL, *dots = NULL;
    if (isIn) {
        lo = rest + 2;
        while (*lo && isspace((unsigned char)*lo)) lo++;
        dots = strstr(lo, "..");
    }
    if (isIn && dots && dots > lo && dots[2] && dots[2] != '=') {
        const char *hi = dots + 2;
        while (*hi && isspace((unsigned char)*hi)) hi++;
        int loLen = (int)(dots - lo), hiLen = (int)strlen(hi);
        while (loLen > 0 && isspace((unsigned char)lo[loLen - 1])) loLen--;
        while (hiLen > 0 && (isspace((unsigned char)hi[hiLen - 1]) || hi[hiLen - 1] == ';')) hiLen--;
        if (loLen > 24) loLen = 24;
        if (hiLen > 24) hiLen = 24;
        snprintf(hint, sizeof(hint),
                 "write `@%s %.*s >= %.*s && %.*s < %.*s` (`a..b` stops before b).",
                 kind, (int)headLen, text, loLen, lo, (int)headLen, text, hiLen, hi);
    } else if (isIn) {
        snprintf(hint, sizeof(hint),
                 "compare each bound: `@%s value >= 0 && value < 100`.", kind);
    } else if (isMessage) {
        snprintf(hint, sizeof(hint), "write `@%s %.*s`; the error names the condition that failed.",
                 kind, (int)headLen, text);
    } else if (isFn) {
        snprintf(hint, sizeof(hint),
                 "put the @%s on its own line, directly above the `fn` line.", kind);
    } else {
        snprintf(hint, sizeof(hint),
                 "a contract is one Bool expression: `@%s a && b`, or one @%s per line.",
                 kind, kind);
    }
    reportAetherAstError(aetherSemanticGetSourcePath(), line, "contract", detail, hint);
    p->hadError = true;
    return true;
}

/* ------------------------------------------------------------------ */
/* Contract predicate operand type-checking (ANN-001)                  */
/* ------------------------------------------------------------------ */

/* Broad comparability class of an Aether type *name*. Used to reject an
 * ill-typed contract comparison (e.g. `@post result > 0` where `result` is an
 * array) at compile time rather than letting it lower to a runtime assert that
 * crashes pscal-core's VM with "Operands not comparable". UNKNOWN means "cannot
 * judge" -- the checker never rejects when either side is UNKNOWN, so inference
 * gaps stay permissive instead of producing false-positive compile errors. */
typedef enum {
    AETHER_CMP_UNKNOWN = 0,
    AETHER_CMP_SCALAR,      /* Int / Real / Bool / Text -- pscal comparable scalars */
    AETHER_CMP_COLLECTION   /* any `T[]` array                                       */
} AetherCmpClass;

static AetherCmpClass aetherCmpClassOfName(const char *name) {
    if (!name) return AETHER_CMP_UNKNOWN;
    size_t n = strlen(name);
    if (n >= 2 && name[n - 2] == '[' && name[n - 1] == ']') return AETHER_CMP_COLLECTION;
    if (strcmp(name, "Int") == 0 || strcmp(name, "Real") == 0 ||
        strcmp(name, "Bool") == 0 || strcmp(name, "Text") == 0 ||
        strcmp(name, "str") == 0)
        return AETHER_CMP_SCALAR;
    /* class / record / opaque handle (ToonDoc, ToonNode, ...) -> don't judge. */
    return AETHER_CMP_UNKNOWN;
}

/* Aether type *name* of a contract-predicate operand, for the comparability
 * check. A bare `result` in a `@post` resolves to the function's return-type
 * name (inferLetTypeName cannot see it -- `result` is never entered in the
 * binding table); every other operand defers to inferLetTypeName. Caller frees. */
static char *contractOperandTypeName(AetherParser *p, AST *node, bool isPost) {
    if (!node) return NULL;
    if (isPost && node->type == AST_VARIABLE && node->token && node->token->value &&
        strcmp(node->token->value, "result") == 0 && p->currentReturnTypeName) {
        return strdup(p->currentReturnTypeName);
    }
    return inferLetTypeName(p, node);
}

/* Recursively scan a parsed contract predicate for a comparison whose operand
 * types can never compare at runtime -- exactly one side an array, the other a
 * scalar. Reports an ANN-001 diagnostic and sets p->hadError on the first such
 * mismatch. `kind` is "pre"/"post" (only "post" resolves `result`); `line` is
 * the directive's source line (contract sub-nodes are lexed off a detached text
 * buffer, so their own token lines are not meaningful). Returns true if a
 * mismatch was reported. */
static bool checkContractComparisons(AetherParser *p, AST *node,
                                     const char *kind, int line) {
    if (!node || p->forwardScan) return false;
    /* `@post length(result) >= 0` on an `-> Int` fn compiled and stopped at run
     * time with AETH-RUNTIME-LEN (a model tester, 2026-12-02): length counts
     * an array, a Text or a map. */
    if (node->type == AST_PROCEDURE_CALL && !node->left && node->child_count == 1 &&
        node->token && node->token->value &&
        (strcasecmp(node->token->value, "length") == 0 || strcasecmp(node->token->value, "len") == 0)) {
        bool isPost = (kind && strcmp(kind, "post") == 0);
        char *at = contractOperandTypeName(p, node->children[0], isPost);
        if (at && (strcmp(at, "Int") == 0 || strcmp(at, "Real") == 0 || strcmp(at, "Bool") == 0)) {
            const AST *arg = node->children[0];
            const char *shown = (arg->type == AST_VARIABLE && arg->token && arg->token->value)
                                    ? arg->token->value : "its argument";
            if (strncmp(shown, "__aether_post_", 14) == 0) shown = "result";
            char detail[256], hint[200];
            snprintf(detail, sizeof(detail),
                     "@%s predicate takes `length` of `%s`, which is %s: length counts an array, "
                     "a Text or a map.", kind ? kind : "post", shown, at);
            snprintf(hint, sizeof(hint), "compare the value itself, for example `%s >= 0`.",
                     strcmp(shown, "its argument") ? shown : "x");
            reportAetherAstError(aetherSemanticGetSourcePath(), line, "contract", detail, hint);
            p->hadError = true;
            free(at);
            return true;
        }
        free(at);
    }
    if (node->type == AST_BINARY_OP && node->token &&
        (node->token->type == TOKEN_GREATER || node->token->type == TOKEN_GREATER_EQUAL ||
         node->token->type == TOKEN_LESS || node->token->type == TOKEN_LESS_EQUAL ||
         node->token->type == TOKEN_EQUAL || node->token->type == TOKEN_NOT_EQUAL)) {
        bool isPost = (kind && strcmp(kind, "post") == 0);
        char *lt = contractOperandTypeName(p, node->left, isPost);
        char *rt = contractOperandTypeName(p, node->right, isPost);
        AetherCmpClass lc = aetherCmpClassOfName(lt);
        AetherCmpClass rc = aetherCmpClassOfName(rt);
        /* Reject only the unambiguous array-vs-scalar case. Array-vs-array and
         * anything UNKNOWN are left permissive to avoid false positives. */
        bool mismatch = (lc == AETHER_CMP_COLLECTION && rc == AETHER_CMP_SCALAR) ||
                        (lc == AETHER_CMP_SCALAR && rc == AETHER_CMP_COLLECTION);
        if (mismatch) {
            const char *op = node->token->value ? node->token->value : "?";
            const char *arrName = (lc == AETHER_CMP_COLLECTION) ? lt : rt;
            const char *sclName = (lc == AETHER_CMP_COLLECTION) ? rt : lt;
            AST *arrNode = (lc == AETHER_CMP_COLLECTION) ? node->left : node->right;
            const char *arrDisp = (arrNode && arrNode->type == AST_VARIABLE &&
                                   arrNode->token && arrNode->token->value)
                                  ? arrNode->token->value : NULL;
            /* The @post lowering renamed `result` to its per-ret temp. */
            if (arrDisp && strncmp(arrDisp, "__aether_post_", 14) == 0) arrDisp = "result";
            char detail[320];
            snprintf(detail, sizeof(detail),
                     "@%s predicate compares an array (`%s`) to a scalar (`%s`) with `%s`; "
                     "arrays and scalars are not comparable.",
                     kind ? kind : "post", arrName ? arrName : "T[]",
                     sclName ? sclName : "scalar", op);
            char hint[256];
            if (arrDisp) {
                snprintf(hint, sizeof(hint),
                         "use a collection predicate, for example `length(%s) %s 0`.",
                         arrDisp, op);
            } else {
                snprintf(hint, sizeof(hint),
                         "use a collection predicate on a length/element, for example `length(...) %s 0`.",
                         op);
            }
            reportAetherAstError(aetherSemanticGetSourcePath(), line, "contract",
                                 detail, hint);
            p->hadError = true;
            free(lt);
            free(rt);
            return true;
        }
        free(lt);
        free(rt);
    }
    /* Recurse through combined predicates (`&&`/`||`) and any nested operands. */
    if (checkContractComparisons(p, node->left, kind, line)) return true;
    if (checkContractComparisons(p, node->right, kind, line)) return true;
    if (checkContractComparisons(p, node->extra, kind, line)) return true;
    for (int i = 0; i < node->child_count; i++) {
        if (checkContractComparisons(p, node->children[i], kind, line)) return true;
    }
    return false;
}

/* The names a contract reads that the function cannot see (no parameter, no
 * global, no function, not `result`), for the hint of their SCOPE-001. */
static void aetherNoteContractNames(AetherParser *p, const AST *n, const char *kind,
                                    const char *fnName, const char *params) {
    if (!n) return;
    if (n->type == AST_VARIABLE && n->token && n->token->value) {
        const char *v = n->token->value;
        if (strcmp(v, "result") != 0 && strncmp(v, "__", 2) != 0 &&
            !bindingTableGet(p->bindings, v, strlen(v)) &&
            !(p->funcReturns && bindingTableGet(p->funcReturns, v, strlen(v))) &&
            !aetherAstIsTopLevelUserFunction(v) && getVmBuiltinID(v) < 0)
            aetherDiagNoteContractName(v, fnName, kind, params);
    }
    aetherNoteContractNames(p, n->left, kind, fnName, params);
    aetherNoteContractNames(p, n->right, kind, fnName, params);
    aetherNoteContractNames(p, n->extra, kind, fnName, params);
    for (int i = 0; i < n->child_count; i++)
        aetherNoteContractNames(p, n->children[i], kind, fnName, params);
}

/* Build the runtime contract guard the rewriter emits as text:
 *     if (!(EXPR)) { writeln(stderr, "[CON-001] Aether @KIND failed in FN"); halt(1); }
 * as an AST_IF whose condition is AST_UNARY_OP(NOT, EXPR), then-branch a
 * COMPOUND[ AST_WRITELN(stderr, message), halt(1) ]. The message carries the
 * CON-001 code and goes to the VM's `stderr` file, like every other coded
 * diagnostic: until 2026-10-15 it was an uncoded line on stdout, which a
 * harness diffing stdout read as wrong output. `exprText` is the (already combined
 * + scoped) contract expression; it is parsed via parseExprFromText. Returns the
 * AST_IF, or NULL on error (p->hadError set). */
AST *buildContractGuard(AetherParser *p, const char *exprText,
                       const char *kind, const char *fnName, int line) {
    if (!exprText || !*exprText) return NULL;
    AST *condHoists = NULL;
    int diagsBefore = g_aetherAstDiagCount;
    AST *cond = parseExprFromText(p, exprText, line, p->currentFunctionIsMethod, &condHoists);
    if (!cond) {
        /* `@pre a === 3`, `@pre: a > 0`: the failed parse said nothing, so the
         * program's last `fn` was "unexpected token 'fn'". */
        if (g_aetherAstDiagCount == diagsBefore && !p->forwardScan && !p->detachedText) {
            bool pre = kind && strcmp(kind, "pre") == 0;
            const char *shown = !pre && p->currentPostExpr ? p->currentPostExpr : exprText;
            int at = pre ? p->contractPreLine : p->contractPostLine;
            char detail[200], hint[160];
            size_t n = strlen(shown);
            snprintf(detail, sizeof(detail), "this @%s is not a condition Aether can read: `%.*s%s`.",
                     kind ? kind : "pre", n > 60 ? 57 : (int)n, shown, n > 60 ? "..." : "");
            snprintf(hint, sizeof(hint), "write one Bool expression after `@%s `, such as `%s > 0 && %s < 10`.",
                     kind ? kind : "pre", pre ? "n" : "result", pre ? "n" : "result");
            reportAetherAstError(aetherSemanticGetSourcePath(), at > 0 ? at : line, "contract", detail, hint);
        }
        return NULL;
    }

    if (!p->forwardScan && fnName && p->bindings) {
        char params[200] = "";
        size_t used = 0;
        for (size_t i = p->bindings->scopeMark; i < p->bindings->count; i++) {
            const char *nm = p->bindings->items[i].name;
            if (!nm || strncmp(nm, "__", 2) == 0) continue;
            int w = snprintf(params + used, sizeof(params) - used, "%s%s", used ? ", " : "", nm);
            if (w < 0 || (size_t)w >= sizeof(params) - used) break;
            used += (size_t)w;
        }
        if (p->currentFunctionIsMethod && used + 8 < sizeof(params))
            snprintf(params + used, sizeof(params) - used, "%sself", used ? ", " : "");
        aetherNoteContractNames(p, cond, kind, fnName, params);
    }

    /* Reject a contract predicate that compares an array to a scalar (e.g.
     * `@post result > 0` on a `T[]` return) at compile time -- otherwise it
     * lowers to a runtime assert that crashes with "Operands not comparable". */
    if (checkContractComparisons(p, cond, kind, line)) {
        freeAST(cond);
        if (condHoists) freeAST(condHoists);
        return NULL;
    }

    /* NOT(cond) */
    char notText[16];
    snprintf(notText, sizeof(notText), "@%.8s", kind ? kind : "contract"); /* names it in TYPE-001 */
    Token *notTok = newToken(TOKEN_NOT, notText, line, 0);
    AST *notNode = newASTNode(AST_UNARY_OP, notTok);
    setLeft(notNode, cond);
    setTypeAST(notNode, TYPE_BOOLEAN);

    /* "[CON-001] Aether @KIND failed in FN", then a hint line saying which side
     * broke it: a record under --diagnostics-json had none. */
    const char *fnShown = fnName ? fnName : "";
    bool isPre = kind && strcmp(kind, "pre") == 0;
    char hintText[256];
    /* A @pre on self can fail for the record, not the argument. */
    bool onSelf = isPre && exprText && (strstr(exprText, "self.") || strstr(exprText, "myself."));
    if (onSelf)
        snprintf(hintText, sizeof(hintText),
                 "\nhint: a call passed %s an argument, or used a record, that its @pre rejects: "
                 "check both before the call, or fix the contract.", fnShown);
    else if (isPre)
        snprintf(hintText, sizeof(hintText),
                 "\nhint: a call passed %s an argument its @pre rejects: check it before the "
                 "call, or fix the contract.", fnShown);
    else
        snprintf(hintText, sizeof(hintText),
                 "\nhint: %s computed a result its @post rejects: fix the body, or the "
                 "contract.", fnShown);
    /* The condition as written, so the message says which test failed (it
     * named only the function). A @post's text at a `ret` has `result`
     * rewritten to a temp, so the original is taken from the function's
     * context; text that still carries a compiler name is left out. */
    const char *shownExpr = exprText;
    if (!isPre && p->currentPostExpr) shownExpr = p->currentPostExpr;
    char condText[100];
    condText[0] = '\0';
    if (shownExpr && !strstr(shownExpr, "__aether") && !strstr(shownExpr, "myself")) {
        size_t n = 0;
        bool space = false;
        for (const char *c = shownExpr; *c && n < 80; c++) {
            if (isspace((unsigned char)*c)) { space = n > 0; continue; }
            if (space) { condText[n++] = ' '; space = false; if (n >= 80) break; }
            condText[n++] = *c;
        }
        condText[n] = '\0';
        if (n >= 80) snprintf(condText + 77, sizeof(condText) - 77, "...");
    }
    size_t mlen = strlen("[CON-001] Aether @") + strlen(kind ? kind : "") +
                  strlen(" failed in ") + strlen(fnShown) + strlen(": ") + strlen(condText) +
                  strlen(hintText) + 1;
    char *msg = (char *)malloc(mlen);
    if (!msg) { freeAST(notNode); p->hadError = true; return NULL; }
    snprintf(msg, mlen, "[CON-001] Aether @%s failed in %s%s%s%s", kind ? kind : "", fnShown,
             condText[0] ? ": " : "", condText, hintText);
    Token *strTok = (Token *)malloc(sizeof(Token));
    if (!strTok) { free(msg); freeAST(notNode); p->hadError = true; return NULL; }
    strTok->type = TOKEN_STRING_CONST;
    strTok->value = msg;
    strTok->length = strlen(msg);
    strTok->line = line;
    strTok->column = 0;
    strTok->is_char_code = false;
    strTok->char_code_value = 0;
    AST *strNode = newASTNode(AST_STRING, strTok);
    strNode->i_val = (int)strlen(msg);
    setTypeAST(strNode, TYPE_STRING);
    /* aether_guard_stop("[CON-001] ...") stops with a run-time error, so the
     * failure names its file and line, and a --diagnostics-json record has
     * them. It was a write to stderr and halt(1), which gave neither (a model
     * tester, 2026-12-01). */
    Token *stopTok = newToken(TOKEN_IDENTIFIER, "aether_guard_stop", line, 0);
    AST *stopCall = newASTNode(AST_PROCEDURE_CALL, stopTok);
    addChild(stopCall, strNode);
    setTypeAST(stopCall, TYPE_VOID);

    AST *thenBlock = newASTNode(AST_COMPOUND, NULL);
    addChild(thenBlock, stopCall);
    /* The guard's failure path is compiler machinery, not user code. Exempt
     * it from the AST effect/purity checks. (Only the then-block -- the
     * user's contract expression itself stays checked.) */
    aetherAstRegisterSynthesizedSubtree(thenBlock);

    AST *ifNode = newASTNode(AST_IF, NULL);
    setLeft(ifNode, notNode);
    setRight(ifNode, thenBlock);
    if (!condHoists) return ifNode;
    /* A quantifier in the clause (D58): its loop runs first, in a block of its
     * own, so two guards in one body never share a temp. */
    condHoists->i_val = 0;
    addChild(condHoists, ifNode);
    return condHoists;
}

/* ------------------------------------------------------------------ */
/* Statements                                                          */
/* ------------------------------------------------------------------ */

/* let/const NAME [ : Type ] [ = expr ] ;
 *
 * Produces AST_VAR_DECL identical to rea's `Type name = init;` form:
 *   child[0] = AST_VARIABLE(name, var_type),
 *   left  = initializer expr (or NULL),
 *   right = type node,
 *   var_type = mapped type.
 *
 * Three shapes are handled to match the rewriter:
 *   - explicit type:        `let x: T = e;`   -> typed AST_VAR_DECL
 *   - object literal:       `let x: T = T{..}`-> new T() + field assignments
 *   - inferred (no type):   `let x = e;`      -> type inferred from `e`
 * Block-level `const` is handled by parseConstDeclTop (AST_CONST_DECL), matching
 * the rewriter which lowers a local `const` to a Rea `const`, not a typed var. */
/* May this initializer evaluate to a Real? A literal, variable, call or
 * element whose inferred type is Real, a `/` (Int / Int is Real outside a typed
 * sink), or + - * and unary minus over such an operand. Conservative the other
 * way: `div`, `mod`, comparisons and anything not inferable say no. */
static bool aetherLetInitMayBeReal(AetherParser *p, AST *e, int depth) {
    if (!e || depth > 8) return false;
    if (e->type == AST_BINARY_OP && e->token && e->token->value) {
        const char *op = e->token->value;
        if (strcmp(op, "/") == 0) return true;
        if (strcmp(op, "+") == 0 || strcmp(op, "-") == 0 || strcmp(op, "*") == 0) {
            return aetherLetInitMayBeReal(p, e->left, depth + 1) ||
                   aetherLetInitMayBeReal(p, e->right, depth + 1);
        }
        return false;
    }
    if (e->type == AST_UNARY_OP) return aetherLetInitMayBeReal(p, e->left, depth + 1);
    if (e->type == AST_PROCEDURE_CALL && e->token && e->token->value) {
        const char *fn = e->token->value;
        int userReal = 0;
        if (aetherAstLookupFunctionReturnsReal(fn, &userReal)) return userReal != 0;
        if (aetherIsAlwaysRealBuiltin(fn)) return true;
        if (strcmp(fn, "random") == 0 && e->child_count == 0) return true;
    }
    char *t = inferLetTypeName(p, e);
    bool isReal = t && strcmp(t, "Real") == 0;
    free(t);
    return isReal;
}

static bool aetherVarTypeIsIntFamily(VarType t) {
    return t == TYPE_INT64 || t == TYPE_INT32 || t == TYPE_INTEGER || t == TYPE_INT16 ||
           t == TYPE_INT8 || t == TYPE_BYTE || t == TYPE_WORD;
}

/* W6-06: the TYPE-001 "cannot infer" hint is built from the initializer. It
 * used to say `let x: Int = ...;` for everything, and following it for an
 * array literal (`let xs: Int = ["a"]`) passed --no-run and died uncoded at
 * run time; for sqrt() it named the wrong type. Never a `<Type>` placeholder. */
static char *aetherHintNameOf(AetherParser *p, AST *e) {
    char buf[96];
    const char *t = aetherHintTypeName(e, buf, sizeof(buf));
    if (t) return strdup(t);
    if (e && e->type == AST_ARRAY_LITERAL) return NULL; /* its elements decide */
    return inferLetTypeName(p, e);
}

/* The element type an array literal's elements agree on (Real for an Int and
 * Real mix), for a hint; NULL when they disagree or one cannot be typed. */
char *aetherArrayLiteralElementHint(AetherParser *p, AST *lit) {
    if (!lit || lit->type != AST_ARRAY_LITERAL || lit->child_count == 0) return NULL;
    char *first = NULL;
    bool numeric = true;
    for (int i = 0; i < lit->child_count; i++) {
        char *el = aetherHintNameOf(p, lit->children[i]);
        if (!el) { free(first); return NULL; }
        if (strcmp(el, "Int") != 0 && strcmp(el, "Real") != 0) numeric = false;
        if (!first) {
            first = el;
        } else if (strcmp(first, el) != 0) {
            free(el);
            if (!numeric) { free(first); return NULL; }
            free(first);
            first = strdup("Real");
        } else {
            free(el);
        }
    }
    return first;
}

/* `s[i]` on a Text `s` (one character), not an element of a Text[]. */
static bool aetherIsTextCharIndex(AetherParser *p, AST *e) {
    if (!e || e->type != AST_ARRAY_ACCESS || !e->left) return false;
    char *base = aetherLetOperandTypeName(p, e->left);
    bool text = base && strcmp(base, "Text") == 0;
    free(base);
    return text;
}

/* Swift's `let ks = c.counts.keys.sorted()` and `.values`: the map's keys in
 * Aether's words. It was asked for a type, with `let ks: Real` as the example
 * (a model tester's Swift series, walked ahead of round 607). */
static bool aetherSwiftKeysHint(AetherParser *p, const char *vn, char *hint, size_t n) {
    const char *src = p->lexer.source, *at = p->current.start;
    if (!src || !at || !vn) return false;
    size_t vl = strlen(vn);
    const char *let = NULL;
    for (const char *c = at; c > src && at - c < 400; c--)
        if (strncmp(c, "let ", 4) == 0 || strncmp(c, "var ", 4) == 0) {
            const char *nm = c + 4;
            while (*nm == ' ') nm++;
            if (strncmp(nm, vn, vl) == 0 && !isalnum((unsigned char)nm[vl]) && nm[vl] != '_') { let = nm + vl; break; }
        }
    if (!let) return false;
    while (*let == ' ') let++;
    if (*let != '=') return false;
    const char *r0 = let + 1;
    while (*r0 == ' ') r0++;
    const char *r1 = r0;
    while (*r1 && *r1 != '\n' && *r1 != ';') r1++;
    while (r1 > r0 && (r1[-1] == ' ' || r1[-1] == '\r')) r1--;
    bool sorted = r1 - r0 > 9 && strncmp(r1 - 9, ".sorted()", 9) == 0;
    const char *m1 = sorted ? r1 - 9 : r1;
    const char *what = NULL;
    if (m1 - r0 > 5 && strncmp(m1 - 5, ".keys", 5) == 0) { what = "keys"; m1 -= 5; }
    else if (m1 - r0 > 7 && strncmp(m1 - 7, ".values", 7) == 0) { what = "values"; m1 -= 7; }
    if (!what || m1 - r0 <= 0 || m1 - r0 > 60) return false;
    for (const char *c = r0; c < m1; c++)
        if (!isalnum((unsigned char)*c) && *c != '_' && *c != '.') return false;
    if (sorted)
        snprintf(hint, n, "a map's %s are `%s(m)`, and `sorted(xs)` sorts them: write `let %s = sorted(%s(%.*s));`.",
                 what, what, vn, what, (int)(m1 - r0), r0);
    else
        snprintf(hint, n, "a map's %s are `%s(m)`: write `let %s = %s(%.*s);`.", what, what, vn, what,
                 (int)(m1 - r0), r0);
    return true;
}

static void aetherInferHint(AetherParser *p, AST *init, const char *vn, char *hint, size_t n) {
    if (aetherSwiftKeysHint(p, vn, hint, n)) return;
    /* task_stats() has no Aether type to bind (its documented "-> Array" read
     * as one, and `let a: Array` is TYPE-002). */
    if (init && init->type == AST_PROCEDURE_CALL && init->token && init->token->value &&
        strcasecmp(init->token->value, "thread_stats") == 0) {
        snprintf(hint, n, "task_stats() returns worker-pool records with no Aether type, so it "
                 "cannot be bound: count them with `len(task_stats())`, or read them as JSON "
                 "with `let %s: Text = task_stats_json();`.", vn);
        return;
    }
    if (init && init->type == AST_ARRAY_LITERAL) {
        if (init->child_count == 0) {
            snprintf(hint, n, "an empty `[]` needs its element type: `let %s: Int[] = [];` "
                     "(or Text[], Real[], ...: what it will hold).", vn);
            return;
        }
        char *first = NULL;
        bool mixed = false, numericMix = true, unknown = false;
        for (int i = 0; i < init->child_count; i++) {
            char *el = aetherHintNameOf(p, init->children[i]);
            if (!el) { unknown = true; continue; }
            if (strcmp(el, "Int") != 0 && strcmp(el, "Real") != 0) numericMix = false;
            if (!first) first = el;
            else {
                if (strcmp(first, el) != 0) mixed = true;
                free(el);
            }
        }
        if (first && !mixed && !unknown) {
            snprintf(hint, n, "write the array type: `let %s: %s[] = [...];`.", vn, first);
        } else if (first && mixed && numericMix) {
            snprintf(hint, n, "an array holds one element type: `let %s: Real[] = [...];` "
                     "for Int and Real elements.", vn);
        } else if (first && mixed) {
            snprintf(hint, n, "an array holds one element type: make the elements agree, then "
                     "write it, e.g. `let %s: %s[] = [...];`.", vn, first);
        } else {
            snprintf(hint, n, "write the array type with its element type: `let %s: Int[] = "
                     "[...];` (or Text[], Real[], ...).", vn);
        }
        free(first);
        return;
    }
    if (init && init->type == AST_BINARY_OP && init->token && init->token->value &&
        strcmp(init->token->value, "+") == 0) {
        char *lt = aetherLetOperandTypeName(p, init->left);
        char *rt = aetherLetOperandTypeName(p, init->right);
        bool lText = lt && strcmp(lt, "Text") == 0, rText = rt && strcmp(rt, "Text") == 0;
        bool text = lText || rText;
        free(lt);
        free(rt);
        /* `s[i] + 1` is most often a character-code step written C-style. */
        if ((lText && aetherIsTextCharIndex(p, init->left)) ||
            (rText && aetherIsTextCharIndex(p, init->right))) {
            snprintf(hint, n, "`s[i]` is a one-character Text and `+` joins Text (`\"a\" + 1` "
                     "is `\"a1\"`): for its code write `let %s: Int = ord(s[i]) + 1;`, for the "
                     "Text `let %s: Text = ...;`.", vn, vn);
            return;
        }
        if (text) {
            snprintf(hint, n, "add an explicit type: `let %s: Text = ...;` (Text + a number "
                     "builds a Text).", vn);
            return;
        }
    }
    /* `let best = nil;`: `nil` is an unset record, and the `Real` example
     * named a type that has no `nil` (a model tester's JavaScript series,
     * checked ahead of round 443). */
    if (init && init->type == AST_NIL) {
        snprintf(hint, n, "`nil` is a record that is not set: name the record type, `let %s: T = nil;` "
                 "(Int, Real, Text, Bool and arrays have no empty value).", vn);
        return;
    }
    char buf[96];
    const char *t = init ? aetherHintTypeName(init, buf, sizeof(buf)) : NULL;
    if (t) {
        snprintf(hint, n, "add an explicit type: `let %s: %s = ...;`.", vn, t);
        return;
    }
    /* `let v = r.n;` is not inferred (the inference policy), but the field's
     * declared type is known: name it rather than the `Real` example (a model
     * tester, 2026-12-02). */
    char *field = init ? aetherCollectionTypeName(p, init) : NULL;
    if (field) {
        snprintf(hint, n, "add an explicit type: `let %s: %s = ...;`.", vn, field);
        free(field);
        return;
    }
    snprintf(hint, n, "add the value's type, for example `let %s: Real = ...;` (or Int, Text, "
             "Bool, Int[]).", vn);
}

static bool aetherReportKotlinBuilder(AetherParser *p, const char *vn, const char *eqAt, int line);

static AST *parseLetDeclAfterKeyword(AetherParser *p, int kwLine) {
    /* `let` has already been consumed by the caller (which peeked for `(`). */
    /* Optional `mut` modifier: Rea bindings are mutable already, so accept and
     * ignore it, matching the rewriter (which tolerates `let mut x ...`). */
    if (isAetherKeyword(&p->current, "mut")) {
        aetherAdvance(p); /* consume 'mut' */
    }
    if (!aetherTokenIsIdentifierLike(&p->current)) {
        if (!reportReservedMemberName(&p->current, "variable"))
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected name after 'let'.", NULL);
        p->hadError = true;
        return NULL;
    }
    Token *nameTok = currentAsIdentifier(p);
    if (!nameTok) return NULL;
    aetherAdvance(p); /* consume name */

    AST *typeNode = NULL;
    VarType vtype = TYPE_UNKNOWN;
    char *declaredTypeName = NULL; /* Aether type name for binding + obj-init    */
    bool explicitType = false;
    char **tupleAnnItems = NULL;   /* W4-25: a `: (A, B)` annotation's items     */
    size_t tupleAnnCount = 0;
    if (p->current.type == REA_TOKEN_COLON) {
        explicitType = true;
        aetherAdvance(p); /* consume ':' */
        if (p->current.type == REA_TOKEN_EOF || p->current.type == REA_TOKEN_EQUAL ||
            p->current.type == REA_TOKEN_SEMICOLON) {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected type after ':'.", NULL);
            p->hadError = true;
            freeToken(nameTok);
            return NULL;
        }
        if (aetherRejectFunctionTypeHere(p, "a variable cannot have a function type")) {
            freeToken(nameTok);
            return NULL;
        }
        if (p->current.type == REA_TOKEN_LEFT_PAREN) {
            /* W4-25 (D53): `let t: (A, B) = f();`. Accepted when it matches the
             * tuple fn's return type item by item (checked once the initializer
             * is parsed); the binding is then the inferred one. */
            const char *ts = p->current.start;
            const char *te = ts;
            int depth = 0;
            while (*te && *te != '\n') {
                if (*te == '(') depth++;
                else if (*te == ')' && --depth == 0) { te++; break; }
                te++;
            }
            const char *after = te;
            while (*after == ' ' || *after == '\t') after++;
            if (depth != 0 || *after == '[' ||
                !aetherParseTupleTypeList(ts, te, &tupleAnnItems, &tupleAnnCount)) {
                char tupleHint[320];
                aetherTupleRecordHint(ts, "`Pair[]`", tupleHint, sizeof(tupleHint));
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "tuple",
                        *after == '[' ? "tuple types are return types only; an array "
                                        "element cannot be a tuple."
                                      : "this tuple type annotation is not a list of types.",
                        *after == '[' ? tupleHint
                                      : "bind without an annotation: `let t = f();`");
                p->hadError = true;
                freeToken(nameTok);
                return NULL;
            }
            p->lexer.pos = (size_t)(te - p->lexer.source);
            p->queueHead = 0;
            p->queueCount = 0;
            aetherAdvance(p);
            explicitType = false;
        } else {
            typeNode = parseTypeWithArraySuffix(p, &vtype, &declaredTypeName);
            if (!typeNode) { freeToken(nameTok); free(declaredTypeName); return NULL; }
        }
    }

    AST *init = NULL;
    int initErrSerial = g_aetherAstErrorSerial;
    if (p->current.type == REA_TOKEN_EQUAL) {
        ReaToken eq = p->current;
        aetherAdvance(p); /* consume '=' */
        aetherNoteOperator(p, &eq);

        /* Kotlin's `let lines = listOf("a", "b")` and `mutableMapOf<String,
         * Int>()`: the line's own list or map. The `<...>` drew "comparison
         * operators do not chain", `"a" to 1` "expected ')'", and `listOf`
         * alone `[1, 2, 3]` (a model tester's round 524). */
        if (p->current.type == REA_TOKEN_IDENTIFIER && !p->forwardScan && !p->detachedText &&
            aetherReportKotlinBuilder(p, nameTok->value, eq.start, kwLine)) {
            p->hadError = true;
            freeToken(nameTok);
            free(declaredTypeName);
            return NULL;
        }

        /* Inline object-method: `let x = T { f: v, ... }.method(args);`. The
         * rewriter hoists the inline object literal into a temp
         * `__aether_obj_<serial>`, assigns its fields, then binds x to
         * `temp.method(args)` (translate.c). Detect `IDENT { ... } .` (a known type
         * name, balanced braces, then a dot) and build that temp/splice. */
        if (p->current.type == REA_TOKEN_IDENTIFIER) {
            /* Confirm IDENT is a user type and is followed by `{ ... } .`. */
            char *probeName = (char *)malloc(p->current.length + 1);
            bool looksInlineObj = false;
            if (probeName) {
                memcpy(probeName, p->current.start, p->current.length);
                probeName[p->current.length] = '\0';
            }
            VarType pvt = TYPE_UNKNOWN; const char *prn = NULL;
            bool isBuiltinTy = probeName && mapAetherType(probeName, strlen(probeName), &prn, &pvt);
            AST *resolvedTy = (probeName && !isBuiltinTy) ? lookupType(probeName) : NULL;
            bool isUserType = (resolvedTy != NULL);
            releaseTransientTypeNode(resolvedTy);
            if (isUserType) {
                ReaToken save = p->current;
                int savedHead = p->queueHead, savedCount = p->queueCount;
                ReaToken q0 = p->queue[0], q1 = p->queue[1], q2 = p->queue[2];
                ReaLexer savedLexer = p->lexer;
                aetherAdvance(p); /* past type name */
                if (p->current.type == REA_TOKEN_LEFT_BRACE) {
                    int depth = 0;
                    while (p->current.type != REA_TOKEN_EOF) {
                        if (p->current.type == REA_TOKEN_LEFT_BRACE) depth++;
                        else if (p->current.type == REA_TOKEN_RIGHT_BRACE) {
                            depth--;
                            if (depth == 0) { aetherAdvance(p); break; }
                        }
                        aetherAdvance(p);
                    }
                    looksInlineObj = (depth == 0 && p->current.type == REA_TOKEN_DOT);
                }
                /* restore to the type name */
                p->lexer = savedLexer;
                p->queueHead = savedHead; p->queueCount = savedCount;
                p->queue[0] = q0; p->queue[1] = q1; p->queue[2] = q2;
                p->current = save;
            }
            if (looksInlineObj && probeName) {
                /* Build the temp object: __aether_obj_<serial> = new T(); field = v; */
                Token *clsTok = copyNameToken(p);
                aetherAdvance(p); /* consume type name */
                VarType objVt = TYPE_UNKNOWN;
                AST *objTypeNode = buildTypeNode(probeName, strlen(probeName), kwLine, &objVt);
                AST *newNode = newASTNode(AST_NEW, clsTok);
                setTypeAST(newNode, TYPE_POINTER);
                AST *objInits = parseRecordInitBlock(p);

                char tempName[64];
                snprintf(tempName, sizeof(tempName), "__aether_obj_%d", p->nextObjLitId++);
                /* Register the temp's type so its method call resolves. */
                bindingTableSet(p->bindings, tempName, probeName);

                AST *splice = newASTNode(AST_COMPOUND, NULL);
                splice->i_val = 1;
                Token *tvTok = newToken(TOKEN_IDENTIFIER, tempName, kwLine, 0);
                AST *tv = newASTNode(AST_VARIABLE, tvTok);
                setTypeAST(tv, objVt);
                AST *tdecl = newASTNode(AST_VAR_DECL, NULL);
                addChild(tdecl, tv);
                setLeft(tdecl, newNode);
                setRight(tdecl, objTypeNode);
                setTypeAST(tdecl, objVt);
                addChild(splice, tdecl);
                if (objInits) {
                    for (int i = 0; i < objInits->child_count; i++) {
                        AST *fa = objInits->children[i];
                        if (!fa || fa->type != AST_ASSIGN || !fa->left || !fa->left->token) continue;
                        Token *rTok = newToken(TOKEN_IDENTIFIER, tempName, kwLine, 0);
                        AST *r = newASTNode(AST_VARIABLE, rTok);
                        setTypeAST(r, objVt);
                        Token *fTok = newToken(TOKEN_IDENTIFIER, fa->left->token->value, kwLine, 0);
                        AST *fv = newASTNode(AST_VARIABLE, fTok);
                        AST *facc = newASTNode(AST_FIELD_ACCESS, fTok);
                        setLeft(facc, r);
                        setRight(facc, fv);
                        Token *aTok = newToken(TOKEN_ASSIGN, "=", kwLine, 0);
                        AST *as = newASTNode(AST_ASSIGN, aTok);
                        setLeft(as, facc);
                        setRight(as, fa->right);
                        fa->right = NULL;
                        setTypeAST(as, as->right ? as->right->var_type : TYPE_UNKNOWN);
                        addChild(splice, as);
                    }
                    freeAST(objInits);
                }
                /* Now parse `.method(args)` (and any further postfix) on the temp. */
                Token *recvTok = newToken(TOKEN_IDENTIFIER, tempName, kwLine, 0);
                AST *recvVar = newASTNode(AST_VARIABLE, recvTok);
                setTypeAST(recvVar, objVt);
                AST *callChain = parsePostfix(p, recvVar);
                if (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);

                /* Infer x's type from the resulting expression / method return. */
                char *inferred = inferLetTypeName(p, callChain);
                AST *xTypeNode = NULL; VarType xvt = TYPE_UNKNOWN;
                if (inferred) {
                    /* Same record->POINTER resolution as the plain inferred-let
                     * path below: route through buildTypeNode so a method chain
                     * that returns a record/class type (e.g. `let x =
                     * Foo{}.makeBar();`) gets an AST_POINTER_TYPE receiver rather
                     * than a bare TYPE_UNKNOWN reference. Builtin and unknown-type
                     * cases are handled exactly as the old inline code did. */
                    xTypeNode = buildTypeNode(inferred, strlen(inferred), kwLine, &xvt);
                    bindingTableSet(p->bindings, nameTok->value, inferred);
                    free(inferred);
                }
                AST *xVar = newASTNode(AST_VARIABLE, nameTok);
                setTypeAST(xVar, xvt);
                AST *xDecl = newASTNode(AST_VAR_DECL, NULL);
                addChild(xDecl, xVar);
                setLeft(xDecl, callChain);
                setRight(xDecl, xTypeNode);
                setTypeAST(xDecl, xvt);
                addChild(splice, xDecl);

                aetherAlignSpliceLines(splice, tdecl);
                free(probeName);
                free(declaredTypeName);
                if (typeNode) freeAST(typeNode);
                return splice;
            }
            free(probeName);
        }

        /* Detect a bare object literal `T { ... }` or paren form `T( f: v, ... )`:
         * an identifier matching the declared type immediately followed by '{'
         * (always an init) or '(' whose first token pair is `name :` (named
         * field init -- distinguishes it from a plain constructor call). The
         * rewriter treats both as object-init only when the type name matches the
         * declared type, so require an explicit type. */
        if (explicitType && p->current.type == REA_TOKEN_IDENTIFIER &&
            declaredTypeName &&
            (size_t)p->current.length == strlen(declaredTypeName) &&
            strncmp(p->current.start, declaredTypeName, p->current.length) == 0) {
            /* Saved so a non-literal (`let n: Int = Int(x);`, `let p: P = P.make();`)
             * re-parses from the type name as an ordinary expression. */
            ReaToken nameSave = p->current;
            int nameSavedHead = p->queueHead, nameSavedCount = p->queueCount;
            ReaToken nq0 = p->queue[0], nq1 = p->queue[1], nq2 = p->queue[2];
            ReaLexer nameSavedLexer = p->lexer;
            Token *clsTok = copyNameToken(p);
            int litLine = p->current.line;
            aetherAdvance(p); /* consume type name */

            ReaTokenType closeTok = REA_TOKEN_EOF;
            bool isObjectLiteral = false;
            if (p->current.type == REA_TOKEN_LEFT_BRACE) {
                isObjectLiteral = true;
                closeTok = REA_TOKEN_RIGHT_BRACE;
            } else if (p->current.type == REA_TOKEN_LEFT_PAREN) {
                /* Peek two tokens: IDENT ':' marks a named-field paren init. */
                ReaToken save = p->current;
                int savedHead = p->queueHead, savedCount = p->queueCount;
                ReaToken q0 = p->queue[0], q1 = p->queue[1], q2 = p->queue[2];
                ReaLexer savedLexer = p->lexer;
                aetherAdvance(p); /* consume '(' */
                bool named = (p->current.type == REA_TOKEN_IDENTIFIER);
                if (named) {
                    aetherAdvance(p); /* consume field name */
                    named = (p->current.type == REA_TOKEN_COLON);
                }
                /* restore to just-after-type-name (current = '(') */
                p->lexer = savedLexer;
                p->queueHead = savedHead; p->queueCount = savedCount;
                p->queue[0] = q0; p->queue[1] = q1; p->queue[2] = q2;
                p->current = save;
                if (named) { isObjectLiteral = true; closeTok = REA_TOKEN_RIGHT_PAREN; }
            }

            if (isObjectLiteral) {
                AST *lit = newASTNode(AST_NEW, clsTok);
                setTypeAST(lit, TYPE_POINTER);
                AST *inits = parseRecordInitDelimited(p, closeTok);
                setExtra(lit, inits);
                if (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);
                if (declaredTypeName)
                    bindingTableSet(p->bindings,
                                    nameTok->value, declaredTypeName);
                AST *objDecl = buildObjectInitDecl(p, nameTok, typeNode, vtype,
                                                   declaredTypeName, lit, litLine);
                free(declaredTypeName);
                return objDecl;
            }
            /* Not an object literal after all: rewind to the type name and parse
             * the whole initializer as an expression. Continuing from a bare
             * AST_VARIABLE for the type name made `Int(x)` a call on a variable
             * named Int (SCOPE-001 'Int' not in scope) and dropped any operator
             * after it. */
            freeToken(clsTok);
            p->lexer = nameSavedLexer;
            p->queueHead = nameSavedHead; p->queueCount = nameSavedCount;
            p->queue[0] = nq0; p->queue[1] = nq1; p->queue[2] = nq2;
            p->current = nameSave;
            init = parseExpr(p);
        } else {
            const char *savedExpected = p->expectedMapType;
            p->expectedMapType = aetherTypeNameIsMap(declaredTypeName) ? declaredTypeName : NULL;
            init = parseExpr(p);
            p->expectedMapType = savedExpected;
        }
        if (!init) {
            aetherReportMissingExpr(p, NULL);
            freeToken(nameTok);
            if (typeNode) freeAST(typeNode);
            free(declaredTypeName);
            return NULL;
        }
        aetherWarnTextTemplateValue(p, init, kwLine);
    }
    if (aetherTailRejectJuxtaposed(p)) {
        freeToken(nameTok);
        if (typeNode) freeAST(typeNode);
        free(declaredTypeName);
        if (init) freeAST(init);
        return NULL;
    }
    if (p->current.type == REA_TOKEN_SEMICOLON) {
        aetherAdvance(p);
    }

    /* Array-append initializer: `let x: T[] = src + [items...];` / `let x =
     * src + [items...];`, for an array literal of any length (0, 1, or more).
     * Rewrite `init` in place to just `src` (a plain array-copy initializer,
     * which the normal declaration path below already handles correctly --
     * arrays are value types) and remember `items`/`appendItemCount`/
     * `appendLine` so a setlength+indexed-assign pair per item can be spliced
     * in after the declaration once `decl` is built. Without this, `src +
     * [items...]` compiles as a literal `ARRAY + ARRAY_LITERAL` binary op the
     * VM has no operator for ("Runtime Error: Operands must be numbers for
     * arithmetic operation '+'... Got ARRAY and ARRAY") -- the only shape that
     * ever worked was the single-element self-reassignment statement `xs = xs
     * + [v];`, handled separately below in parseStmt (and, before this
     * generalization, only for exactly one element there too). */
    /* Both shapes above, for a chain of ANY length: `let x = a + [1] + ys + f();`.
     * The collector peels the whole left spine, leaving `init` as the innermost
     * operand (a plain array expression the ordinary declaration path handles)
     * and returning the rest in apply order. Ordinary Text/Int/Real `+` is left
     * alone -- the walk stops at the first right operand that is not manifestly
     * array-valued.
     *
     * Previously these were two single-shot blocks that peeled exactly ONE
     * operand each, so `a + b` worked and `a + b + c` left an array `+` as the
     * initializer, which reached the VM as "Operands must be numbers for
     * arithmetic operation '+' ... Got ARRAY and ARRAY". */
    AetherConcatOperand *chainOps = NULL;
    int chainOpCount = 0;
    if (!aetherCollectConcatChain(p, &init, &chainOps, &chainOpCount)) {
        freeAST(init);
        free(declaredTypeName);
        p->hadError = true;
        return NULL;
    }
    int appendLine = chainOpCount > 0 ? chainOps[0].line : 0;

    /* Binding a tuple-return call to a single name (`let v = pair();`) used to
     * be rejected outright here, forcing `let (a, b) = pair();` destructuring
     * as the only way to consume a tuple. That restriction predated tuple
     * .0/.1/.2 field-index access (see parsePostfix): without a way to read a
     * single element later, a bound-but-undestructured tuple was useless, so
     * disallowing it early gave a clearer error than "unused variable" ever
     * would have. Now that `.N` field access exists, `v` is a normal
     * variable of the synthesized tuple record type (bindingTableSet below
     * records that type name, same as any other let), and later `v.0`/`v.1`
     * read its slots with compile-time bounds checking. */

    if (tupleAnnItems) {
        /* W4-25: the annotation must name a direct call to a tuple fn, and
         * match its return type item by item. */
        const AetherTupleSig *sig = NULL;
        if (init && init->type == AST_PROCEDURE_CALL && init->token && init->token->value)
            sig = tupleTableGet(p->tuples, init->token->value, strlen(init->token->value));
        bool ok = sig && aetherTupleItemsMatch(tupleAnnItems, tupleAnnCount, sig->itemTypes,
                                               sig->itemCount);
        if (!ok) {
            char ann[160], want[160], detail[400];
            aetherFormatTupleItems(tupleAnnItems, tupleAnnCount, ann, sizeof(ann));
            if (sig) {
                aetherFormatTupleItems(sig->itemTypes, sig->itemCount, want, sizeof(want));
                snprintf(detail, sizeof(detail),
                         "the annotation %s does not match %s()'s return type %s.", ann,
                         init->token->value, want);
            } else {
                snprintf(detail, sizeof(detail),
                         "a tuple annotation %s needs a direct call to a tuple-returning fn.",
                         ann);
            }
            reportAetherAstError(aetherSemanticGetSourcePath(), kwLine, "tuple", detail,
                                 "bind without an annotation: `let t = f();`, then read "
                                 "`t.0`, `t.1`");
            p->hadError = true;
            aetherFreeTupleItems(tupleAnnItems, tupleAnnCount);
            freeToken(nameTok);
            if (init) freeAST(init);
            return NULL;
        }
        aetherFreeTupleItems(tupleAnnItems, tupleAnnCount);
        tupleAnnItems = NULL;
    }

    /* Inferred type: derive from the initializer, like the rewriter. */
    if (!explicitType) {
        if (!init) {
            char detail[192];
            snprintf(detail, sizeof(detail), "'%s' requires a type or an initializer.",
                     nameTok->value ? nameTok->value : "let");
            reportAetherAstError(aetherSemanticGetSourcePath(), kwLine, "declaration",
                    detail,
                    "add an explicit type (`let x: Int;`) or an initializer (`let x = 0;`).");
            p->hadError = true;
            freeToken(nameTok);
            return NULL;
        }
        char *inferred = inferLetTypeName(p, init);
        if (!inferred) inferred = aetherImportedCallTypeName(p, init);
        if (!inferred && aetherIsMapLiteral(init)) {
            /* D68: `{}` has no value type to infer. */
            char detail[200];
            snprintf(detail, sizeof(detail),
                     "`{}` needs a declared type: '%s' has no value type to infer.",
                     nameTok->value ? nameTok->value : "");
            char hint[200];
            snprintf(hint, sizeof(hint), "write `let %s: Map[Text, Int] = {};` with the value "
                     "type you mean.", nameTok->value ? nameTok->value : "m");
            reportAetherAstErrorWithCode(kwLine, "TYPE-001", detail, hint);
            p->hadError = true;
            freeToken(nameTok);
            freeAST(init);
            return NULL;
        }
        if (!inferred) {
            const char *vn = nameTok->value ? nameTok->value : "";
            char detail[256];
            char hint[256];
            /* An initializer that calls a name which does not exist lands here
             * too, because there is no return type to infer from. Reporting
             * that as "cannot infer the type of 'x'" with a hint to add an
             * annotation actively sends the reader the wrong way: annotating
             * makes the *real* error (SCOPE-001, unknown callee) appear
             * instead, so the two codes look like unrelated problems and the
             * hint reads as having caused the second one. One model chasing
             * this concluded the compiler was non-deterministic and burned a
             * dozen turns on it (docs/ideas_and_todo.md, 2026-07-26). Name the
             * unknown callee up front when we can prove it is unknown --
             * neither a declared top-level function nor a registered builtin. */
            if (init->type == AST_PROCEDURE_CALL && init->token && init->token->value) {
                const char *callee = init->token->value;
                const char *canonical = aliasBuiltinName(callee);
                if (!canonical) {
                    canonical = callee;
                }
                if (!aetherAstIsTopLevelUserFunction(callee) &&
                    !aetherAstIsTopLevelUserFunction(canonical) &&
                    getVmBuiltinID(canonical) < 0 &&
                    (!p->funcReturns ||
                     !bindingTableGet(p->funcReturns, callee, strlen(callee)))) {
                    char scopeDetail[256];
                    char unknownHint[256];
                    /* Quote the name as written: an alias whose engine builtin
                     * is absent from this build (`sqlite_open` without SQLite)
                     * carries the engine spelling by now (D72). */
                    const char *shown = aetherAstCallSurfaceName(init);
                    if (!shown) shown = callee;
                    snprintf(scopeDetail, sizeof(scopeDetail),
                             "identifier '%s' not in scope.", shown);
                    const char *nameHint = aetherUnknownIdentifierHint(shown);
                    const char *dot = strchr(shown, '.');
                    if (nameHint) {
                        snprintf(unknownHint, sizeof(unknownHint), "%s", nameHint);
                    } else if (dot && dot != shown && dot[1] && !strchr(dot + 1, '.') && dot - shown < 60) {
                        /* `let v = best.unwrap();` was "identifier 'Player.unwrap'
                         * not in scope", the method's inner name (a model
                         * tester's Rust series, checked ahead of round 488). */
                        const char *member = dot + 1;
                        const AST *recv = init->child_count > 0 ? init->children[0] : NULL;
                        const char *rn = (recv && recv->type == AST_VARIABLE && recv->token && recv->token->value &&
                                          strlen(recv->token->value) < 40) ? recv->token->value : "x";
                        snprintf(scopeDetail, sizeof(scopeDetail), "method '%.60s' is not defined on type '%.*s'.",
                                 member, (int)(dot - shown), shown);
                        if (strcmp(member, "is_none") == 0 || strcmp(member, "is_some") == 0)
                            snprintf(unknownHint, sizeof(unknownHint), "Aether has no Option: a record that may be "
                                     "unset is `nil`, tested with `%s %s nil`.", rn, member[3] == 'n' ? "==" : "!=");
                        else if (strcmp(member, "unwrap") == 0 || strcmp(member, "expect") == 0 ||
                                 strcmp(member, "as_ref") == 0 || strcmp(member, "as_mut") == 0 ||
                                 strcmp(member, "unwrap_or") == 0)
                            snprintf(unknownHint, sizeof(unknownHint), "Aether has no Option: use `%s` itself, "
                                     "`%s.field`, once `%s != nil` has been tested.", rn, rn, rn);
                        else {
                            char tn[64], accField[64];
                            bool accSet = false;
                            snprintf(tn, sizeof(tn), "%.*s", (int)(dot - shown), shown);
                            AST *recT = aetherIsBuiltinValueTypeName(tn) ? NULL : lookupType(tn);
                            bool acc = recT && recT->type == AST_RECORD_TYPE &&
                                       aetherAccessorField(recT, member, accField, sizeof(accField), &accSet);
                            releaseTransientTypeNode(recT);
                            if (acc)
                                snprintf(unknownHint, sizeof(unknownHint), accSet
                                         ? "Aether has no setters: write the field, `%s.%s = v;`."
                                         : "Aether has no getters: read the field, `%s.%s`.", rn, accField);
                            else
                                snprintf(unknownHint, sizeof(unknownHint), "define `fn %.60s(...)` inside `type %.*s "
                                         "{ ... }`, or fix the method name.", member, (int)(dot - shown), shown);
                        }
                    } else if (strcmp(shown, callee) != 0) {
                        snprintf(unknownHint, sizeof(unknownHint),
                                 "'%s' is an Aether builtin, but this build of the compiler "
                                 "does not include it.", shown);
                    } else {
                        snprintf(unknownHint, sizeof(unknownHint),
                                 "'%s' is not a builtin or a function in this program: check the "
                                 "spelling, or define it with `fn`.", shown);
                    }
                    reportAetherAstError(aetherSemanticGetSourcePath(), kwLine, "scope",
                            scopeDetail,
                            unknownHint);
                    p->hadError = true;
                    freeToken(nameTok);
                    freeAST(init);
                    return NULL;
                }
            }
            /* `let ok = True;` / `let p = None;`: the initializer is another
             * language's literal. Asking for a type sent the reader to
             * `let ok: Real`; name the spelling instead. */
            if (init->type == AST_VARIABLE && init->token && init->token->value &&
                (!strcmp(init->token->value, "True") || !strcmp(init->token->value, "False") ||
                 !strcmp(init->token->value, "None") || !strcmp(init->token->value, "null") ||
                 !strcmp(init->token->value, "NULL"))) {
                char scopeDetail[256];
                const char *nameHint = aetherUnknownIdentifierHint(init->token->value);
                snprintf(scopeDetail, sizeof(scopeDetail), "identifier '%s' not in scope.",
                         init->token->value);
                reportAetherAstError(aetherSemanticGetSourcePath(), kwLine, "scope", scopeDetail,
                                     nameHint);
                p->hadError = true;
                freeToken(nameTok);
                freeAST(init);
                return NULL;
            }
            /* `let ok = write_file(p, s);` was asked for a type, with
             * `let ok: Real` as the example; the call returns nothing. */
            if (init->type == AST_PROCEDURE_CALL && !init->left && init->token &&
                init->token->value) {
                const char *rt = p->funcReturns
                                     ? bindingTableGet(p->funcReturns, init->token->value,
                                                       strlen(init->token->value))
                                     : NULL;
                if ((rt && strcmp(rt, "Void") == 0) || aetherCallIsKnownVoid(init)) {
                    const char *shown = aetherAstCallSurfaceName(init);
                    if (!shown) shown = pscalAetherNameForBuiltin(init->token->value);
                    if (!shown) shown = init->token->value;
                    if (strncasecmp(shown, "aether_", 7) == 0) shown += 7;
                    snprintf(detail, sizeof(detail),
                             "%s returns nothing, so '%s' has no value to hold.", shown, vn);
                    snprintf(hint, sizeof(hint),
                             "call it as a statement, `%s(...);`, without the `let`.", shown);
                    reportAetherAstErrorWithCode(kwLine, "TYPE-001", detail, hint);
                    p->hadError = true;
                    freeToken(nameTok);
                    freeAST(init);
                    return NULL;
                }
            }
            /* The initializer reported its own error: its type is not the
             * problem. */
            if (g_aetherAstErrorSerial != initErrSerial) {
                p->hadError = true;
                freeToken(nameTok);
                freeAST(init);
                return NULL;
            }
            snprintf(detail, sizeof(detail),
                     "cannot infer the type of '%s' from its initializer.", vn);
            aetherInferHint(p, init, vn, hint, sizeof(hint));
            reportAetherAstError(aetherSemanticGetSourcePath(), kwLine, "declaration",
                                 detail, hint);
            p->hadError = true;
            freeToken(nameTok);
            freeAST(init);
            return NULL;
        }
        /* Build the declared type node from the inferred name through the same
         * helper the explicit `: T` path uses (parseTypeWithArraySuffix ->
         * buildTypeNode). Critically, buildTypeNode resolves a user record/class
         * name to an AST_POINTER_TYPE -> AST_TYPE_REFERENCE(RECORD) with var_type
         * POINTER (object variables are pointers). The prior inline construction
         * emitted a bare AST_TYPE_REFERENCE at TYPE_UNKNOWN for every user type,
         * so an inferred `let c = new C();` left `c` untyped and a later
         * statement-level `c.inc();` (a `-> Void` method) tripped pscal-core's
         * "argument 1 to 'c.inc' expects type POINTER but got VOID" -- whereas the
         * annotated `let c: C = new C();` type-checked. buildTypeNode handles the
         * builtin-keyword case (AST_TYPE_IDENTIFIER) and the unknown-type fallback
         * (bare AST_TYPE_REFERENCE, TYPE_UNKNOWN) exactly as the old code did. */
        typeNode = buildTypeNodeFromName(inferred, strlen(inferred), kwLine, &vtype);
        if (!typeNode) {
            free(inferred);
            freeToken(nameTok);
            freeAST(init);
            p->hadError = true;
            return NULL;
        }
        declaredTypeName = inferred; /* take ownership for binding below */
    }

    if (declaredTypeName)
        bindingTableSet(p->bindings, nameTok->value, declaredTypeName);
    bool declIsArrayType = declaredTypeName && aetherTypeNameIsArray(declaredTypeName);
    int declRank = declaredTypeName ? aetherTypeNameRank(declaredTypeName) : -1;
    free(declaredTypeName);

    AST *var = newASTNode(AST_VARIABLE, nameTok);
    setTypeAST(var, vtype);
    AST *decl = newASTNode(AST_VAR_DECL, NULL);
    addChild(decl, var);
    setLeft(decl, init);
    setRight(decl, typeNode);
    setTypeAST(decl, vtype);
    if (explicitType) {
        aetherAstRegisterExplicitTypedDecl(decl);
    }
    if (p->functionDepth == 0 && chainOpCount == 0 && explicitType && init &&
        aetherVarTypeIsIntFamily(vtype) &&
        aetherLetInitMayBeReal(p, init, 0)) {
        /* Main-program `let n: Int = <Real>;` -> `let n: Int; n = <Real>;`. A
         * main-program binding is a global (or a main-block slot) whose
         * initializing store is strict and aborted with an uncoded "Type
         * mismatch. Cannot assign REAL to INT64"; the assignment store
         * truncates, as a fn-local `let` does. NARROW-001 still warns, now on
         * the assignment. No trunc() wrapper: it would build an INT32. */
        decl->left = NULL;
        Token *nTok = newToken(TOKEN_IDENTIFIER, nameTok->value, kwLine, 0);
        AST *target = newASTNode(AST_VARIABLE, nTok);
        setTypeAST(target, vtype);
        Token *aTok = newToken(TOKEN_ASSIGN, "=", kwLine, 0);
        AST *assign = newASTNode(AST_ASSIGN, aTok);
        setLeft(assign, target);
        setRight(assign, init);
        setTypeAST(assign, vtype);
        AST *outer = newASTNode(AST_COMPOUND, NULL);
        outer->i_val = 1; /* splice into the surrounding block */
        addChild(outer, decl);
        addChild(outer, assign);
        return outer;
    }
    if (chainOpCount > 0) {
        /* `let x: T[] = a + b + ...;` -- `decl` above declares `x` as a copy of
         * the chain's innermost operand (init was rewritten further up); splice
         * one operand's worth of steps after it, in order, appending to `x` in
         * place. Works for any chain length. */
        AST *outer = newASTNode(AST_COMPOUND, NULL);
        outer->i_val = 1; /* splice into the surrounding block, like buildArrayAppend's */
        addChild(outer, decl);

        /* Every step past the first setlength un-aliases `x` from its source for
         * free. A chain made only of empty literals (`src + []`) emits none, so
         * it still needs the explicit un-alias the single-operand path used to
         * add -- otherwise `x[0] = 9` would silently mutate `src`. */
        bool emitsAnyStep = false;
        for (int i = 0; i < chainOpCount; i++) {
            if (chainOps[i].other || chainOps[i].itemCount > 0) { emitsAnyStep = true; break; }
        }
        /* A nested source's rows need their own copy either way. */
        if (aetherArrayInitMayAlias(init) && (!emitsAnyStep || declRank >= 2)) {
            addChild(outer, buildArrayUnaliasStmtRank(var, declRank, appendLine));
        }
        /* W4-47: `let x = [xs] + ...;` -- the innermost literal's parts. */
        aetherEmitLiteralUnalias(p, outer, var, init, declRank, kwLine);

        for (int i = 0; i < chainOpCount; i++) {
            if (!aetherEmitConcatOperand(p, outer, var, &chainOps[i])) {
                aetherFreeConcatOperands(chainOps, chainOpCount, true);
                freeAST(outer);
                return NULL;
            }
        }
        aetherFreeConcatOperands(chainOps, chainOpCount, false);
        aetherAlignSpliceLines(outer, decl);
        return outer;
    }
    if (declIsArrayType && aetherArrayInitMayAlias(init)) {
        /* `let x: T[] = src;` (or `= f();`) -- Aether arrays are value types
         * on assignment, but the VM's dynamic arrays are reference types, so
         * the plain declaration copy above may alias `src`'s storage (a
         * concat-/setlength-built source; literal-built static arrays already
         * copy-on-write). Splice the un-alias step so both construction
         * styles behave identically -- without it, `x[0] = 99` after this
         * silently mutates `src` too. */
        AST *outer = newASTNode(AST_COMPOUND, NULL);
        outer->i_val = 1; /* splice into the surrounding block */
        addChild(outer, decl);
        addChild(outer, buildArrayUnaliasStmtRank(var, declRank, kwLine));
        aetherAlignSpliceLines(outer, decl);
        return outer;
    }
    /* W4-47: `let b = new Box { data: xs };`, `let g = [xs];` -- the literal
     * stored each array part with a plain store that shares xs's storage;
     * un-alias those parts of `x` the way `x = xs` un-aliases `x`. */
    AST *litSteps = newASTNode(AST_COMPOUND, NULL);
    aetherEmitLiteralUnalias(p, litSteps, var, init, declRank, kwLine);
    if (litSteps->child_count == 0) {
        freeAST(litSteps);
        return decl;
    }
    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1; /* splice into the surrounding block */
    addChild(outer, decl);
    for (int i = 0; i < litSteps->child_count; i++) {
        addChild(outer, litSteps->children[i]);
        litSteps->children[i] = NULL;
    }
    litSteps->child_count = 0;
    freeAST(litSteps);
    aetherAlignSpliceLines(outer, decl);
    return outer;
}

/* The indentation of the line holding `at` (a tab counts 4); `first` says
 * whether only blanks stand before `at` on that line. */
static int aetherIndentOf(const char *src, const char *at, bool *first) {
    const char *ls = at;
    while (ls > src && ls[-1] != '\n') ls--;
    int col = 0;
    const char *c = ls;
    for (; c < at && (*c == ' ' || *c == '\t'); c++) col += *c == '\t' ? 4 : 1;
    if (first) *first = (c == at);
    return col;
}

/* The indentation of the line that opens the innermost block still open at
 * `at`, from the source's braces (texts and `//` comments skipped); -1 when
 * no block is open. */
static int aetherOpenBlockIndent(const char *src, const char *at) {
    int stack[64];
    int depth = 0;
    for (const char *c = src; *c && c < at; c++) {
        if (c[0] == '/' && c[1] == '/') { while (c[1] && c[1] != '\n') c++; continue; }
        if (*c == '"') {
            for (c++; *c && *c != '"' && *c != '\n'; c++) if (*c == '\\' && c[1]) c++;
            if (!*c) break;
            continue;
        }
        if (*c == '{') {
            if (depth < 64) stack[depth] = aetherIndentOf(src, c, NULL);
            depth++;
        } else if (*c == '}' && depth > 0) {
            depth--;
        }
    }
    return depth > 0 && depth <= 64 ? stack[depth - 1] : -1;
}

/* An `if` or `else` body with no braces, on the line after its head: only
 * that one statement is the body (D30's leniency). The next line, indented
 * with the body, runs every time; a `}` under the head closes the block
 * around it instead. Both read as a Ruby or Python block whose `{` was never
 * written (a model tester's Ruby series, checked ahead of round 567: `if !ok`
 * / `skipped += 1` / `continue;` / `end`). A warning: such a program still
 * means what it meant. */
static void aetherWarnUnbracedBody(AetherParser *p, const char *headTok, int headLine,
                                   const char *bodyTok, int bodyLine, bool isElse) {
    const char *src = p->lexer.source;
    const ReaToken *t = &p->current;
    if (!src || !headTok || !bodyTok || p->forwardScan || p->hadError || p->detachedText) return;
    if (t->type == REA_TOKEN_EOF || t->type == REA_TOKEN_ELSE || !t->start || t->line <= p->prevLine) return;
    bool first = false;
    int headIndent = aetherIndentOf(src, headTok, NULL);
    int bodyIndent = aetherIndentOf(src, bodyTok, &first);
    if (!first || bodyIndent <= headIndent) return;
    int nextIndent = aetherIndentOf(src, t->start, &first);
    if (!first) return;
    bool closer = t->type == REA_TOKEN_RIGHT_BRACE;
    if (closer ? (nextIndent != headIndent || aetherOpenBlockIndent(src, t->start) >= headIndent)
               : nextIndent != bodyIndent)
        return;
    /* The head as written, for the hint: `if !ok` gets its `{`. */
    char head[72] = "else";
    if (!isElse) {
        const char *e = headTok;
        while (*e && *e != '\n' && *e != ';' && *e != '{' && !(e[0] == '/' && e[1] == '/')) e++;
        while (e > headTok && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r')) e--;
        if (*e == ';' || *e == '{' || e - headTok > 60) snprintf(head, sizeof(head), "if c");
        else snprintf(head, sizeof(head), "%.*s", (int)(e - headTok), headTok);
    }
    const char *kw = isElse ? "else" : "if";
    char detail[480];
    if (closer)
        snprintf(detail, sizeof(detail),
                 "the `%s` on line %d has no `{`, so its body is line %d alone, and the `}` on line %d "
                 "closes the block around it.\nhint: write `%s {`.",
                 kw, headLine, bodyLine, t->line, head);
    else
        snprintf(detail, sizeof(detail),
                 "the `%s` on line %d has no `{`, so its body is line %d alone: line %d, indented with it, "
                 "runs every time.\nhint: write `%s {`, and a `}` after the lines it guards.",
                 kw, headLine, bodyLine, t->line, head);
    aetherSemanticReportCoded("SYN-001", "parser", headLine, detail, 0);
}

/* if cond { then } [else { else }]  ->  AST_IF (mirrors rea parseIf). The
 * effect wrapper rules don't apply here; this is the statement form. */
/* A word after an if condition that belongs to another language, or NULL. A
 * statement may follow there with no braces, so only what cannot start one
 * is named. */
static const char *aetherIfBodyHint(AetherParser *p) {
    const ReaToken *t = &p->current;
    if (t->type == REA_TOKEN_COLON) return "an `if` body is written in braces: `if c { ... }`.";
    if (t->type == REA_TOKEN_RIGHT_PAREN) return "this `)` has no `(`: delete it.";
    if (t->type == REA_TOKEN_COMMA) return "join two conditions with `&&`.";
    if (t->type != REA_TOKEN_IDENTIFIER) return NULL;
    ReaToken next = aetherPeekToken(p);
    bool call = next.type == REA_TOKEN_LEFT_PAREN || next.type == REA_TOKEN_EQUAL || next.type == REA_TOKEN_DOT ||
                next.type == REA_TOKEN_LEFT_BRACKET || next.type == REA_TOKEN_SEMICOLON;
    if (call) return NULL;
    if (tokTextIs(t, "then")) return "Aether has no `then`: write `if c { ... }`.";
    if (tokTextIs(t, "between")) return "write both bounds: `n >= 5 && n <= 9`.";
    if (tokTextIs(t, "is")) return "compare with `==` or `!=`.";
    return NULL;
}

static AST *parseIfStmt(AetherParser *p) {
    const char *ifTok = p->current.start;
    int ifLine = p->current.line;
    aetherAdvance(p); /* consume 'if' */
    /* Swift's and Rust's `if let v = m["a"] {` drew "missing operator or `=`
     * between `]` and `{`" (a model tester's Java series, Swift habits checked
     * ahead of round 516). */
    if (isAetherKeyword(&p->current, "let") && p->current.start && !p->hadError) {
        const char *c = p->current.start + 3;
        while (*c == ' ') c++;
        const char *nm = c;
        while (isalnum((unsigned char)*c) || *c == '_') c++;
        int nl = (int)(c - nm);
        while (*c == ' ') c++;
        if (nl > 0 && nl < 40 && *c == '=' && c[1] != '=') {
            const char *v = c + 1;
            while (*v == ' ') v++;
            /* the value ends at the block's `{`, not at one inside its
             * parentheses: `nums.first(where: { $0 > 5 })` was cut to
             * `nums.first(where:` (a Swift walk ahead of round 623) */
            const char *e = v;
            for (int pd = 0; *e && *e != '\n' && !(*e == '{' && pd == 0); e++) {
                if (*e == '(' || *e == '[') pd++;
                else if ((*e == ')' || *e == ']') && pd > 0) pd--;
            }
            while (e > v && e[-1] == ' ') e--;
            const char *br = memchr(v, '[', (size_t)(e - v));
            char hint[320];
            /* `if let big = nums.first(where: { $0 > 5 }) {`: the position
             * found in a loop, whatever the list holds */
            const char *fw = NULL;
            for (const char *q = v; q + 16 < e && !fw; q++)
                if (strncmp(q, ".first(where:", 13) == 0) fw = q;
            if (fw && fw > v && fw - v < 40 && e - v < 120) {
                const char *b0 = fw + 13;
                while (*b0 == ' ') b0++;
                const char *b1 = e - 1;
                if (*b0 == '{' && *b1 == ')') {
                    b0++;
                    while (b1 > b0 && b1[-1] == ' ') b1--;
                    if (b1 > b0 && b1[-1] == '}') b1--;
                    while (b0 < b1 && *b0 == ' ') b0++;
                    while (b1 > b0 && b1[-1] == ' ') b1--;
                    char test[160];
                    size_t tu = 0;
                    bool ok = b1 > b0;
                    for (const char *q = b0; ok && q < b1; ) {
                        if (q[0] == '$' && q[1] == '0') {
                            int w = snprintf(test + tu, sizeof(test) - tu, "%.*s[i]", (int)(fw - v), v);
                            if (w < 0 || (size_t)w >= sizeof(test) - tu) { ok = false; break; }
                            tu += (size_t)w;
                            q += 2;
                        } else if (q[0] == '$' || tu + 2 >= sizeof(test)) {
                            ok = false;
                        } else {
                            test[tu++] = *q++;
                        }
                    }
                    test[tu] = '\0';
                    if (ok) {
                        snprintf(hint, sizeof(hint), "Aether has no optionals: find its position in a loop, `let at = "
                                 "-1; loop i in 0..length(%.*s) { if at < 0 && %s { at = i; } }`, then `if at >= 0 { "
                                 "let %.*s = %.*s[at]; ... }`.", (int)(fw - v), v, test, nl, nm, (int)(fw - v), v);
                        reportAetherAstErrorWithCode(p->current.line, "SYN-001", "Aether has no `if let`.", hint);
                        p->hadError = true;
                        return NULL;
                    }
                }
            }
            /* `if let n = Int(s) {` was told `if n != nil` (a model tester's
             * Swift series, walked ahead of round 606). `_` is not a name
             * Aether reads, so `if let _ = Int(s)` gets `n`. */
            bool isInt = strncmp(v, "Int(", 4) == 0;
            bool isReal = strncmp(v, "Double(", 7) == 0 || strncmp(v, "Float(", 6) == 0;
            const char *a0 = isInt ? v + 4 : isReal ? strchr(v, '(') + 1 : NULL;
            const char *a1 = NULL;
            for (int ad = 0, k = 0; a0 && a0 + k < e; k++) {
                if (a0[k] == '(') ad++;
                else if (a0[k] == ')') { if (ad == 0) { a1 = a0 + k; break; } ad--; }
            }
            bool discard = nl == 1 && *nm == '_';
            /* `if let i = words.firstIndex(of: "kiwi")`: `index_of` gives -1
             * when it is not there (walked ahead of round 611). */
            const char *fi = NULL;
            int fil = 0;
            for (const char *q = v; q < e && !fi; q++) {
                if (strncmp(q, ".firstIndex(of:", 15) == 0) { fi = q; fil = 15; }
                else if (strncmp(q, ".firstIndex(of :", 16) == 0) { fi = q; fil = 16; }
            }
            const char *fv0 = fi ? fi + fil : NULL;
            while (fv0 && *fv0 == ' ') fv0++;
            if (fi && fi > v && fi - v < 40 && e[-1] == ')' && e - 1 > fv0 && e - 1 - fv0 < 40)
                snprintf(hint, sizeof(hint), "write `let %.*s = index_of(%.*s, %.*s);`, then `if %.*s >= 0 { ... }`: "
                         "it is -1 when it is not there.", discard ? 1 : nl, discard ? "i" : nm, (int)(fi - v), v,
                         (int)(e - 1 - fv0), fv0, discard ? 1 : nl, discard ? "i" : nm);
            else if (a1 && a1 + 1 == e && a1 > a0 && a1 - a0 < 60)
                snprintf(hint, sizeof(hint), "Aether has no optionals to unwrap: check the number with "
                         "`let (%.*s, ok) = %s(%.*s);`, then `if ok { ... }`.", discard ? 1 : nl, discard ? "n" : nm,
                         isInt ? "try_parse_int" : "try_parse_real", (int)(a1 - a0), a0);
            else if (br && e[-1] == ']' && br > v && br - v < 40 && e - br < 60)
                snprintf(hint, sizeof(hint), "test the key first: `if has(%.*s, %.*s) { let %.*s = %.*s; ... }`.",
                         (int)(br - v), v, (int)(e - br - 2), br + 1, nl, nm, (int)(e - v), v);
            else if (e - v > 0 && e - v < 60)
                snprintf(hint, sizeof(hint), "write `let %.*s = %.*s;`, then `if %.*s != nil { ... }` for a record "
                         "that may be unset.", nl, nm, (int)(e - v), v, nl, nm);
            else
                snprintf(hint, sizeof(hint), "write the `let` before the `if`, then test the value.");
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", "Aether has no `if let`.", hint);
            p->hadError = true;
            return NULL;
        }
    }
    /* Parens around the condition are optional -- a redundant C-style
     * `if (cond) { }` spelling is allowed -- but a leading '(' does not
     * necessarily wrap the *whole* condition (e.g. `if (a) && !c { }`).
     * Rather than special-casing a leading paren as if it always closes
     * the condition, just hand the whole condition to parseExpr, exactly
     * as parseLoop does for its condition form; the general expression
     * grammar already parses balanced parens anywhere within it. */
    AST *condition = parseExpr(p);
    if (!condition) {
        /* `if x == { ... }` used to build an IF with a NULL condition that ran
         * neither branch, exit 0. */
        aetherReportMissingExpr(p, "as the if condition");
        return NULL;
    }
    AST *thenBranch = NULL;
    if (p->current.type == REA_TOKEN_LEFT_BRACE) {
        g_aetherNextBlockIsIfBody = true;
        thenBranch = parseBlock(p);
    } else {
        const char *hint = aetherIfBodyHint(p);
        if (hint && !p->hadError && !p->forwardScan) {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected '{' after the if condition.", hint);
            p->hadError = true;
            freeAST(condition);
            return NULL;
        }
        /* `if n > 9; { ... }`: the `;` is the whole body, and the block after it
         * always ran, on 1.0 too (a model tester's round, 2026-12-02). */
        if (p->current.type == REA_TOKEN_SEMICOLON && !p->forwardScan && !p->hadError)
            aetherSemanticReportCoded("SYN-001", "parser", p->current.line > 0 ? p->current.line : 1,
                    "this `;` is the whole body of the `if`, so what follows always runs: delete the `;`.", 0);
        bool nextLine = p->current.line > p->prevLine && p->current.type != REA_TOKEN_SEMICOLON;
        const char *bodyTok = p->current.start;
        int bodyLine = p->current.line;
        thenBranch = parseStatement(p);
        if (nextLine && thenBranch) aetherWarnUnbracedBody(p, ifTok, ifLine, bodyTok, bodyLine, false);
    }
    AST *elseBranch = NULL;
    if (p->current.type == REA_TOKEN_ELSE) {
        const char *elseTok = p->current.start;
        int elseLine = p->current.line;
        aetherAdvance(p);
        if (p->current.type == REA_TOKEN_SEMICOLON && !p->forwardScan && !p->hadError)
            aetherSemanticReportCoded("SYN-001", "parser", p->current.line > 0 ? p->current.line : 1,
                    "this `;` is the whole body of the `else`, so what follows always runs: delete the `;`.", 0);
        if (p->current.type == REA_TOKEN_IF) {
            /* An `else if` condition is tested only when the conditions before
             * it were false, so its hoists (aetherTakePendingHoists) open the
             * else branch instead of running ahead of the whole `if`. (Its
             * branches' statements flush their own hoists.) */
            int mark = p->pendingObjLitCount;
            elseBranch = parseIfStmt(p);
            AST *condHoists = p->detachedText ? NULL : aetherTakePendingHoists(p, mark);
            if (condHoists) {
                if (elseBranch) addChild(condHoists, elseBranch);
                elseBranch = condHoists;
            }
        } else if (p->current.type == REA_TOKEN_LEFT_BRACE) {
            elseBranch = parseBlock(p);
        } else {
            bool nextLine = p->current.line > p->prevLine && p->current.type != REA_TOKEN_SEMICOLON;
            const char *bodyTok = p->current.start;
            int bodyLine = p->current.line;
            elseBranch = parseStatement(p);
            if (nextLine && elseBranch) aetherWarnUnbracedBody(p, elseTok, elseLine, bodyTok, bodyLine, true);
        }
    }
    AST *node = newASTNode(AST_IF, NULL);
    setLeft(node, condition);
    setRight(node, thenBranch);
    setExtra(node, elseBranch);
    return node;
}

static void aetherCanonLengthCalls(char *buf, size_t n);
static const char *aetherCastCall(const char *w, int len);

/* The end of the operand that starts at `s`: a name with its `.field`,
 * `[i]` and `(args)`, a number, or `( ... )`. NULL when there is none or it
 * runs off the line. */
static const char *aetherOperandEndFwd(const char *s) {
    const char *e = s;
    for (int guard = 0; guard < 12; guard++) {
        if (*e == '(' || *e == '[') {
            int depth = 0;
            do {
                if (*e == '(' || *e == '[') depth++;
                else if (*e == ')' || *e == ']') depth--;
                else if (!*e || *e == '\n' || *e == ';') return NULL;
                e++;
            } while (depth > 0);
        } else if (isdigit((unsigned char)*e)) {
            while (isdigit((unsigned char)*e) || (*e == '.' && isdigit((unsigned char)e[1]))) e++;
        } else if (isalpha((unsigned char)*e) || *e == '_') {
            while (isalnum((unsigned char)*e) || *e == '_') e++;
        } else {
            return NULL;
        }
        if (*e == '.' && (isalpha((unsigned char)e[1]) || e[1] == '_')) { e++; continue; }
        if (*e == '(' || *e == '[') continue;
        return e;
    }
    return NULL;
}

/* Java and C# write the type before the name: `String[] lines = {...};`,
 * `List<Player> ps = new ArrayList<>();`, `static int parse(String s) {`.
 * Each drew a message about something else: "empty index `[]`", PREC-001 on
 * `List<Player>` as two comparisons, "missing operator between `double` and
 * `avg`", or "'static' is not Aether syntax" with "write `fn` or `let` alone"
 * (a model tester's Java series, checked ahead of round 503).
 *
 * aetherJavaType copies one such type at `s` in Aether's words (`String[]` ->
 * `Text[]`, `List<Player>` -> `Player[]`, `Map<String, Integer>` ->
 * `Map[Text, Int]`) and returns the end of it, or NULL when it is not one. */
static const char *aetherJavaType(const char *s, char *out, size_t n, int depth) {
    /* C++'s `std::vector<int>`, `std::string` (a walk-ahead of a model tester's C++ habits). */
    if (strncmp(s, "std::", 5) == 0) s += 5;
    /* Swift's `[Int]` and `[String: Int]`: `var xs: [Int] = []` was told only
     * "declare bindings with `let name: Type = value;`" (a walk-ahead of a
     * model tester's Swift habits). */
    if (*s == '[' && depth < 3) {
        const char *q = s + 1;
        while (*q == ' ') q++;
        char t1[96], t2[96], whole[200];
        if (!(q = aetherJavaType(q, t1, sizeof(t1), depth + 1)) || !t1[0]) return NULL;
        while (*q == ' ') q++;
        if (*q == ':') {
            if (strcmp(t1, "Text") != 0) return NULL; /* a map's keys are Text */
            q++;
            while (*q == ' ') q++;
            if (!(q = aetherJavaType(q, t2, sizeof(t2), depth + 1)) || !t2[0]) return NULL;
            while (*q == ' ') q++;
            snprintf(whole, sizeof(whole), "Map[Text, %s]", t2);
        } else {
            snprintf(whole, sizeof(whole), "%s[]", t1);
        }
        if (*q != ']') return NULL;
        snprintf(out, n, "%s", whole);
        return q + 1;
    }
    const char *c = s;
    while (isalnum((unsigned char)*c) || *c == '_') c++;
    int len = (int)(c - s);
    if (len <= 0 || len >= 40 || isdigit((unsigned char)s[0]) || depth > 3) return NULL;
    static const struct { const char *w; const char *a; } kBoxed[] = {
        { "Integer", "Int" }, { "Long", "Int" }, { "Short", "Int" }, { "Byte", "Int" }, { "Double", "Real" },
        { "Float", "Real" }, { "Boolean", "Bool" }, { "Character", "Text" }, { "void", "Void" }, { "Void", "Void" },
        /* `StringBuilder sb = new StringBuilder();` was told `let sb: StringBuilder = ...;` */
        { "StringBuilder", "Text" }, { "StringBuffer", "Text" },
        /* C++'s `auto n = 3;`: no type to name, `let n = 3;`. */
        { "auto", "" },
    };
    const char *a = aetherForeignTypeWord(s, len);
    for (size_t i = 0; !a && i < sizeof(kBoxed) / sizeof(kBoxed[0]); i++)
        if ((int)strlen(kBoxed[i].w) == len && strncmp(s, kBoxed[i].w, (size_t)len) == 0) a = kBoxed[i].a;
    char base[96];
    if (*c == '<') {
#define AE_IS(w) (len == (int)strlen(w) && strncmp(s, w, (size_t)len) == 0)
        bool list = AE_IS("List") || AE_IS("ArrayList") || AE_IS("LinkedList") || AE_IS("Collection") ||
                    AE_IS("Iterable") || AE_IS("Vector") || AE_IS("vector") || AE_IS("deque") ||
                    AE_IS("MutableList") || AE_IS("Array");
        bool map = AE_IS("Map") || AE_IS("HashMap") || AE_IS("TreeMap") || AE_IS("LinkedHashMap") ||
                   AE_IS("Dictionary") || AE_IS("map") || AE_IS("unordered_map") || AE_IS("MutableMap");
#undef AE_IS
        if (!list && !map) return NULL;
        c++;
        while (*c == ' ') c++;
        char t1[96], t2[96];
        if (!(c = aetherJavaType(c, t1, sizeof(t1), depth + 1))) return NULL;
        while (*c == ' ') c++;
        if (map) {
            if (*c != ',' || strcmp(t1, "Text") != 0) return NULL; /* a map's keys are Text */
            c++;
            while (*c == ' ') c++;
            if (!(c = aetherJavaType(c, t2, sizeof(t2), depth + 1))) return NULL;
            while (*c == ' ') c++;
            snprintf(base, sizeof(base), "Map[Text, %s]", t2);
        } else {
            snprintf(base, sizeof(base), "%s[]", t1);
        }
        if (*c != '>') return NULL;
        c++;
    } else if (a) {
        snprintf(base, sizeof(base), "%s", a);
    } else if (isupper((unsigned char)s[0])) {
        snprintf(base, sizeof(base), "%.*s", len, s);
    } else {
        return NULL;
    }
    size_t bl = strlen(base);
    while (c[0] == '[' && c[1] == ']') {
        if (bl + 3 < sizeof(base)) { base[bl++] = '['; base[bl++] = ']'; base[bl] = '\0'; }
        c += 2;
    }
    if (strcmp(base, "Void") == 0 && c[-1] == ']') return NULL;
    snprintf(out, n, "%s", base);
    return c;
}

/* A declaration in Java's order at `s`: modifiers, a type, a name, then `=`,
 * `;` or `(`. False for anything Aether itself writes (`let x = 1;`, `ret x;`
 * and `const N: Int = 3;` all fail on the type or the word after it). */
typedef struct {
    bool isFinal;
    int mods;
    char type[96];
    const char *name;
    int nameLen;
    char kind; /* '=', ';' or '(' */
    const char *rest; /* just past the kind */
} AetherJavaDecl;

static const char *aetherSkipJavaModifiers(const char *c, int *mods, bool *isFinal) {
    static const char *kMods[] = { "public", "private", "protected", "static", "final", "abstract",
                                   "synchronized", "readonly", "internal", "override", "virtual", "sealed" };
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 0; i < sizeof(kMods) / sizeof(kMods[0]); i++) {
            size_t l = strlen(kMods[i]);
            if (strncmp(c, kMods[i], l) == 0 && (c[l] == ' ' || c[l] == '\t')) {
                if (i == 4 || i == 7) *isFinal = true;
                (*mods)++;
                c += l;
                while (*c == ' ' || *c == '\t') c++;
                more = true;
                break;
            }
        }
    }
    return c;
}

static bool aetherScanJavaDecl(const char *s, AetherJavaDecl *d) {
    memset(d, 0, sizeof(*d));
    if (!s) return false;
    const char *c = aetherSkipJavaModifiers(s, &d->mods, &d->isFinal);
    const char *t = aetherJavaType(c, d->type, sizeof(d->type), 0);
    if (!t) return false;
    bool amp = false;
    while (*t == '&' || *t == '*') { t++; amp = true; }
    bool sep = amp || *t == ' ' || *t == '\t';
    while (*t == ' ' || *t == '\t') t++;
    if (!sep && t[-1] != ']' && t[-1] != '>') return false;
    const char *nm = t;
    while (isalnum((unsigned char)*t) || *t == '_') t++;
    int nl = (int)(t - nm);
    if (nl <= 0 || nl >= 40 || isdigit((unsigned char)nm[0])) return false;
    while (*t == ' ' || *t == '\t') t++;
    if (!(*t == ';' || *t == '(' || (*t == '=' && t[1] != '='))) return false;
    if (strcmp(d->type, "Void") == 0 && *t != '(') return false;
    d->name = nm;
    d->nameLen = nl;
    d->kind = *t;
    d->rest = t + 1;
    return true;
}

/* A Kotlin value in Aether's words, and its type when the value shows it:
 * `listOf("a", "b")` -> `["a", "b"]`, `Text[]`; `mutableMapOf<String, Int>()`
 * -> `{}`, `Map[Text, Int]`; `"a" to 1` pairs -> `{"a": 1}`. */
static void aetherKotlinLiteralType(const char *v, int vl, char *ty, size_t tn) {
    ty[0] = '\0';
    if (vl <= 0) return;
    if (v[0] == '"') { snprintf(ty, tn, "Text"); return; }
    if ((vl == 4 && strncmp(v, "true", 4) == 0) || (vl == 5 && strncmp(v, "false", 5) == 0)) {
        snprintf(ty, tn, "Bool");
        return;
    }
    int i = v[0] == '-' ? 1 : 0;
    if (i >= vl || !isdigit((unsigned char)v[i])) return;
    bool dot = false;
    for (; i < vl; i++) {
        if (v[i] == '.') dot = true;
        else if (!isdigit((unsigned char)v[i])) return;
    }
    snprintf(ty, tn, "%s", dot ? "Real" : "Int");
}

static void aetherKotlinValue(const char *v, int vl, char *out, size_t n, char *ty, size_t tn) {
    ty[0] = '\0';
    /* Swift's `[String: [Int]]()` and `[Int]()`: an empty map or list made
     * by calling its type. `var scores = [String: [Int]]()` was told `let
     * scores: Int[] = [String: [Int]]();` (a model tester's Swift series,
     * walked ahead of round 603). */
    if (vl > 2 && v[0] == '[') {
        char t[100] = "";
        const char *te = aetherJavaType(v, t, sizeof(t), 0);
        if (te && t[0] && te + 2 == v + vl && te[0] == '(' && te[1] == ')') {
            snprintf(out, n, "%s", strncmp(t, "Map[", 4) == 0 ? "{}" : "[]");
            snprintf(ty, tn, "%s", t);
            return;
        }
    }
    if (vl == 3 && strncmp(v, "[:]", 3) == 0) {
        snprintf(out, n, "{}");
        return;
    }
    /* Swift's `Array(repeating: 0, count: 5)`: `[0; 5]`, an Int list for a
     * whole number (a Swift walk ahead of round 616). */
    if (vl > 25 && strncmp(v, "Array(repeating:", 16) == 0 && v[vl - 1] == ')') {
        const char *a = v + 16;
        while (*a == ' ') a++;
        const char *c = strstr(a, ", count:");
        if (c && c < v + vl) {
            const char *b = c + 8;
            while (*b == ' ') b++;
            int al = (int)(c - a), bl = (int)(v + vl - 1 - b);
            bool simple = al > 0 && al < 40 && bl > 0 && bl < 40;
            for (int k = 0; simple && k < al; k++)
                if (a[k] == ',' || a[k] == '(' || a[k] == '[') simple = false;
            if (simple) {
                snprintf(out, n, "[%.*s; %.*s]", al, a, bl, b);
                bool num = true, dot = false;
                for (int k = 0; k < al; k++) {
                    if (a[k] == '.') dot = true;
                    else if (!isdigit((unsigned char)a[k]) && !(k == 0 && a[k] == '-')) num = false;
                }
                if (num) snprintf(ty, tn, "%s", dot ? "Real[]" : "Int[]");
                else if (a[0] == '"') snprintf(ty, tn, "Text[]");
                else if ((al == 4 && strncmp(a, "true", 4) == 0) || (al == 5 && strncmp(a, "false", 5) == 0))
                    snprintf(ty, tn, "Bool[]");
                return;
            }
        }
    }
    /* C#'s `new List<string> { "a", "b" }`, `new string[] { ... }` and
     * `new Dictionary<string, double>()`: the `var` hint wrote them back as
     * they were, cut mid-word (a walk-ahead of a model tester's C# habits). */
    if (vl > 4 && strncmp(v, "new ", 4) == 0) {
        const char *c = v + 4;
        while (*c == ' ') c++;
        char t[100] = "";
        const char *te = aetherJavaType(c, t, sizeof(t) - 2, 0);
        if (te && t[0] && te < v + vl) {
            size_t tl = strlen(t);
            if (te[0] == '[' && te + 1 < v + vl && te[1] == ']') { /* `string[]` */
                snprintf(t + tl, sizeof(t) - tl, "[]");
                te += 2;
            }
            tl = strlen(t);
            bool isList = tl > 2 && strcmp(t + tl - 2, "[]") == 0;
            bool isMap = strncmp(t, "Map[", 4) == 0;
            const char *r = te, *re = v + vl;
            while (r < re && *r == ' ') r++;
            if (r + 1 < re && r[0] == '(' && r[1] == ')') r += 2;
            while (r < re && *r == ' ') r++;
            const char *in = NULL;
            int il = 0;
            if (r < re && *r == '{' && re[-1] == '}') {
                in = r + 1;
                il = (int)(re - 1 - in);
                while (il > 0 && *in == ' ') { in++; il--; }
                while (il > 0 && in[il - 1] == ' ') il--;
            }
            if ((isList || isMap) && (r == re || in)) {
                if (isMap) snprintf(out, n, "%s", il > 0 ? "{...}" : "{}");
                else if (il == 0) snprintf(out, n, "[]");
                else if (il <= 120) snprintf(out, n, "[%.*s]", il, in);
                else {
                    int fl = 0;
                    if (in[0] == '"') { for (fl = 1; fl < il && in[fl] != '"'; fl++) if (in[fl] == '\\') fl++; fl++; }
                    else while (fl < il && in[fl] != ',') fl++;
                    snprintf(out, n, "[%.*s, ...]", fl > 60 ? 60 : fl, in);
                }
                snprintf(ty, tn, "%s", t);
                return;
            }
        }
    }
    static const char *const lists[] = { "listOf", "mutableListOf", "arrayListOf", "arrayOf", NULL };
    static const char *const maps[] = { "mapOf", "mutableMapOf", "hashMapOf", "linkedMapOf", NULL };
    for (int kind = 0; kind < 2; kind++) {
        const char *const *names = kind == 0 ? lists : maps;
        for (int i = 0; names[i]; i++) {
            size_t nl = strlen(names[i]);
            if ((int)nl >= vl || strncmp(v, names[i], nl) != 0 || (v[nl] != '(' && v[nl] != '<')) continue;
            const char *c = v + nl;
            char t1[96] = "", t2[96] = "";
            if (*c == '<') {
                c++;
                const char *te = aetherJavaType(c, t1, sizeof(t1), 0);
                if (!te) break;
                c = te;
                while (*c == ' ') c++;
                if (kind == 1) {
                    if (*c != ',') break;
                    c++;
                    while (*c == ' ') c++;
                    te = aetherJavaType(c, t2, sizeof(t2), 0);
                    if (!te) break;
                    c = te;
                    while (*c == ' ') c++;
                }
                if (*c != '>') break;
                c++;
            }
            if (*c != '(' || v[vl - 1] != ')') break;
            const char *in = c + 1;
            int il = (int)(v + vl - 1 - in);
            while (il > 0 && (*in == ' ')) { in++; il--; }
            while (il > 0 && in[il - 1] == ' ') il--;
            if (kind == 0) {
                if (il == 0) snprintf(out, n, "[]");
                else if (il <= 120) snprintf(out, n, "[%.*s]", il, in);
                else {
                    int fl = 0, depth = 0;
                    for (; fl < il; fl++) {
                        if (in[fl] == '"') { for (fl++; fl < il && in[fl] != '"'; fl++) if (in[fl] == '\\') fl++; continue; }
                        if (in[fl] == '(' || in[fl] == '[') depth++;
                        else if (in[fl] == ')' || in[fl] == ']') depth--;
                        else if (in[fl] == ',' && depth == 0) break;
                    }
                    snprintf(out, n, "[%.*s, ...]", fl > 60 ? 60 : fl, in);
                }
                char et[32] = "";
                if (t1[0]) snprintf(et, sizeof(et), "%s", t1);
                else if (il > 0) {
                    int fl = 0;
                    if (in[0] == '"') { for (fl = 1; fl < il && in[fl] != '"'; fl++) if (in[fl] == '\\') fl++; fl++; }
                    else while (fl < il && in[fl] != ',') fl++;
                    aetherKotlinLiteralType(in, fl, et, sizeof(et));
                }
                if (et[0]) snprintf(ty, tn, "%s[]", et);
            } else {
                if (il == 0) snprintf(out, n, "{}");
                else {
                    /* `"a" to 1, "b" to 2` -> `{"a": 1, "b": 2}` */
                    char m[160];
                    size_t k = 0;
                    for (int j = 0; j < il && k + 3 < sizeof(m); j++) {
                        if (in[j] == ' ' && j + 3 < il && strncmp(in + j, " to ", 4) == 0) {
                            m[k++] = ':'; m[k++] = ' ';
                            j += 3;
                            continue;
                        }
                        m[k++] = in[j];
                    }
                    m[k] = '\0';
                    if (k > 120) snprintf(out, n, "{...}");
                    else snprintf(out, n, "{%s}", m);
                    /* The values' type from the first one, `"a" to 1`. */
                    const char *to = strstr(m, ": ");
                    if (!t2[0] && to && m[0] == '"') {
                        to += 2;
                        int fl = 0;
                        if (to[0] == '"') { for (fl = 1; to[fl] && to[fl] != '"'; fl++) if (to[fl] == '\\') fl++; fl++; }
                        else while (to[fl] && to[fl] != ',') fl++;
                        aetherKotlinLiteralType(to, fl, t2, sizeof(t2));
                        if (t2[0]) snprintf(t1, sizeof(t1), "Text");
                    }
                }
                if (t2[0] && strcmp(t1, "Text") == 0) snprintf(ty, tn, "Map[Text, %s]", t2);
            }
            return;
        }
    }
    /* `w.lowercase()`: the function Aether names, `lower(w)`, so the `val`
     * hint needs no second round (a model tester's round 529, whose invented
     * paste did exactly this). */
    {
        int i = 0;
        while (i < vl && (isalnum((unsigned char)v[i]) || v[i] == '_')) i++;
        if (i > 0 && i < 40 && !isdigit((unsigned char)v[0]) && i < vl && v[i] == '.') {
            int m0 = i + 1, m1 = m0;
            while (m1 < vl && (isalnum((unsigned char)v[m1]) || v[m1] == '_')) m1++;
            bool call = m1 + 2 == vl && v[m1] == '(' && v[m1 + 1] == ')';
            bool prop = m1 == vl;
            static const struct { const char *m; const char *f; bool propOk; } kMethods[] = {
                { "lowercase", "lower", false }, { "lowercased", "lower", false }, { "toLowerCase", "lower", false },
                { "uppercase", "upper", false }, { "uppercased", "upper", false }, { "toUpperCase", "upper", false },
                { "trim", "trim", false }, { "trimmed", "trim", false }, { "strip", "trim", false },
                { "size", "length", true }, { "count", "length", true }, { "length", "length", true },
                { "toInt", "parse_int", false }, { "toDouble", "parse_float", false },
            };
            for (size_t k = 0; (call || prop) && m1 > m0 && k < sizeof(kMethods) / sizeof(kMethods[0]); k++) {
                if ((int)strlen(kMethods[k].m) != m1 - m0 || strncmp(v + m0, kMethods[k].m, (size_t)(m1 - m0)) != 0)
                    continue;
                if (prop && !kMethods[k].propOk) break;
                snprintf(out, n, "%s(%.*s)", kMethods[k].f, i, v);
                return;
            }
        }
    }
    /* C#'s `line.Split(',')`, a char literal and a capital: `line.split(",")`,
     * a `Text[]` (a walk-ahead of a model tester's C# habits). */
    {
        int i = 0;
        while (i < vl && (isalnum((unsigned char)v[i]) || v[i] == '_' || v[i] == '.')) i++;
        while (i > 0 && v[i - 1] != '.') i--;
        if (i > 1 && i < 60 && vl - i > 8 && (strncmp(v + i, "Split(", 6) == 0 || strncmp(v + i, "split(", 6) == 0) &&
            v[vl - 1] == ')') {
            const char *a = v + i + 6;
            int al = vl - 1 - (i + 6);
            while (al > 0 && *a == ' ') { a++; al--; }
            while (al > 0 && a[al - 1] == ' ') al--;
            if (al >= 3 && al <= 12 && (a[0] == '\'' || a[0] == '"') && a[al - 1] == a[0] &&
                !memchr(a + 1, '\\', (size_t)(al - 2)) && !memchr(a + 1, '"', (size_t)(al - 2))) {
                snprintf(out, n, "%.*ssplit(\"%.*s\")", i, v, al - 2, a + 1);
                snprintf(ty, tn, "Text[]");
                return;
            }
        }
    }
    /* Swift's dictionary literals, `[:]` and `["a": 1]` (a walk-ahead of a
     * model tester's Swift habits). */
    if (vl >= 3 && vl <= 120 && v[0] == '[' && v[vl - 1] == ']') {
        bool colon = false;
        int depth = 0;
        for (int i = 1; i < vl - 1; i++) {
            if (v[i] == '"') { for (i++; i < vl - 1 && v[i] != '"'; i++) if (v[i] == '\\') i++; continue; }
            if (v[i] == '[' || v[i] == '(' || v[i] == '{') depth++;
            else if (v[i] == ']' || v[i] == ')' || v[i] == '}') depth--;
            else if (v[i] == ':' && depth == 0) colon = true;
        }
        if (colon) {
            const char *in = v + 1;
            int il = vl - 2;
            while (il > 0 && *in == ' ') { in++; il--; }
            while (il > 0 && in[il - 1] == ' ') il--;
            if (il == 1 && in[0] == ':') {
                snprintf(out, n, "{}");
                return;
            }
            snprintf(out, n, "{%.*s}", il, in);
            /* The values' type from the first one, `"a": 1`. */
            const char *to = in[0] == '"' ? strstr(in, ": ") : NULL;
            if (to && to < in + il) {
                to += 2;
                int fl = 0;
                if (to[0] == '"') { for (fl = 1; to + fl < in + il && to[fl] != '"'; fl++) if (to[fl] == '\\') fl++; fl++; }
                else while (to + fl < in + il && to[fl] != ',') fl++;
                char t2[32];
                aetherKotlinLiteralType(to, fl, t2, sizeof(t2));
                if (t2[0]) snprintf(ty, tn, "Map[Text, %s]", t2);
            }
            return;
        }
    }
    /* A long value as written was cut at 80 characters, inside a text
     * (`"thing;`, a model tester's round 581): name it `...` instead. */
    if (vl > 80) {
        snprintf(out, n, "...");
        aetherKotlinLiteralType(v, vl, ty, tn);
        return;
    }
    snprintf(out, n, "%.*s", vl, v);
    aetherKotlinLiteralType(v, vl, ty, tn);
}

/* `val lines = listOf(...)` or `var n: Int = 0` after `val`/`var`, as Aether's
 * `let`; false when it is not that shape. */
/* A list literal is never inferred (`let xs = [a, b];` is TYPE-001), so a hint
 * that writes one needs its type: the first item's, when it is a name bound
 * above, `[a, b]` with `a: Int` -> `Int[]` (round 525 of a model tester's
 * Kotlin series). Empty when not known. */
static void aetherListTypeFromItems(AetherParser *p, const char *val, char *ty, size_t tn) {
    ty[0] = '\0';
    if (!p || !p->bindings || !val || val[0] != '[') return;
    const char *a = val + 1;
    while (*a == ' ') a++;
    /* A literal first item: `["a", "b"]` is Text[], `[1, 2]` Int[] (a
     * walk-ahead of a model tester's habits, Ruby's: `xs = ["a"]` with no
     * `let` was told `Int[]`). */
    if (*a == '"') { snprintf(ty, tn, "Text[]"); return; }
    if (isdigit((unsigned char)*a) || (*a == '-' && isdigit((unsigned char)a[1]))) {
        const char *d = a + 1;
        while (isdigit((unsigned char)*d)) d++;
        snprintf(ty, tn, *d == '.' && isdigit((unsigned char)d[1]) ? "Real[]" : "Int[]");
        return;
    }
    if ((strncmp(a, "true", 4) == 0 || strncmp(a, "false", 5) == 0) &&
        !isalnum((unsigned char)a[*a == 't' ? 4 : 5]) && a[*a == 't' ? 4 : 5] != '_') {
        snprintf(ty, tn, "Bool[]");
        return;
    }
    const char *e = a;
    while (isalnum((unsigned char)*e) || *e == '_') e++;
    const char *after = e;
    while (*after == ' ') after++;
    if (e == a || isdigit((unsigned char)*a) || (*after != ',' && *after != ']')) return;
    const char *t = bindingTableGet(p->bindings, a, (size_t)(e - a));
    if (t && *t && strlen(t) < 60 && !strchr(t, ' ')) snprintf(ty, tn, "%s[]", t);
}

static bool aetherKotlinDeclHint(AetherParser *p, const char *s, char *hint, size_t n) {
    while (*s == ' ' || *s == '\t') s++;
    const char *nm = s;
    while (isalnum((unsigned char)*s) || *s == '_') s++;
    int nl = (int)(s - nm);
    if (nl <= 0 || nl >= 40 || isdigit((unsigned char)*nm)) return false;
    while (*s == ' ' || *s == '\t') s++;
    char ty[96] = "";
    if (*s == ':') {
        s++;
        while (*s == ' ' || *s == '\t') s++;
        const char *te = aetherJavaType(s, ty, sizeof(ty), 0);
        if (!te || !ty[0]) return false;
        s = te;
        while (*s == ' ' || *s == '\t') s++;
    }
    if (*s != '=' || s[1] == '=') return false;
    s++;
    while (*s == ' ' || *s == '\t') s++;
    const char *v = s;
    int depth = 0;
    for (; *s && *s != '\n'; s++) {
        if (*s == '"') { for (s++; *s && *s != '"' && *s != '\n'; s++) if (*s == '\\' && s[1]) s++; if (*s != '"') return false; continue; }
        if (*s == '(' || *s == '[' || *s == '{') depth++;
        else if (*s == ')' || *s == ']' || *s == '}') depth--;
        else if (*s == ';' && depth == 0) break;
    }
    int vl = (int)(s - v);
    while (vl > 0 && isspace((unsigned char)v[vl - 1])) vl--;
    if (vl <= 0) return false;
    /* Swift's `var seen = Set<Int>()`, Kotlin's `mutableSetOf<Int>()`: the
     * hint copied the call (a Swift walk ahead of round 623). A map with
     * `true` values is the set, its keys Text. */
    if (strncmp(v, "Set<", 4) == 0 || strncmp(v, "Set()", 5) == 0 || strncmp(v, "HashSet<", 8) == 0 ||
        strncmp(v, "mutableSetOf", 12) == 0 || strncmp(v, "hashSetOf", 9) == 0 || strncmp(v, "setOf", 5) == 0) {
        bool intKeys = strstr(v, "<Int>") && strstr(v, "<Int>") < v + vl;
        snprintf(hint, n, "Aether has no set: a map with `true` values is one, `let %.*s: Map[Text, Bool] = {};`; "
                 "`%.*s[k] = true;` adds a key and `has(%.*s, k)` tests it, the key a Text%s.", nl, nm, nl, nm,
                 nl, nm, intKeys ? " (`int_to_text(n)` for an Int)" : "");
        return true;
    }
    char val[200], vty[96];
    aetherKotlinValue(v, vl, val, sizeof(val), vty, sizeof(vty));
    /* `val top = counts.entries.sortedByDescending { it.value }.take(3)`: a
     * closure is not Aether, and the hint wrote it back as if it were (a model
     * tester's round 532). */
    if (strstr(val, "{ it") || strstr(val, "{it") || strstr(val, "->") || strstr(val, "$0") ||
        strstr(val, "{ |") || strstr(val, "{|"))
        snprintf(val, sizeof(val), "...");
    const char *useTy = ty[0] ? ty : vty;
    char guess[72] = "";
    if (!useTy[0] && val[0] == '[') {
        aetherListTypeFromItems(p, val, guess, sizeof(guess));
        useTy = guess;
    } else if (!useTy[0] && *v == '[' && strcmp(val, "...") == 0 && vl < 400) {
        /* a long list, its value left out: its type still */
        char full[400];
        snprintf(full, sizeof(full), "%.*s", vl, v);
        aetherListTypeFromItems(p, full, guess, sizeof(guess));
        useTy = guess;
    }
    /* A list or an empty map with no type to show: an example type, said
     * as one. */
    if (!useTy[0] && (val[0] == '[' || strcmp(val, "{}") == 0)) {
        bool m = val[0] == '{';
        snprintf(hint, n, "a variable is `let %.*s: %s = %s;`, the type written for a %s; a `let` can be "
                 "changed later.", nl, nm, m ? "Map[Text, Int]" : "Int[]", val,
                 m ? "map from Text to Int" : "list of Int");
        return true;
    }
    if (useTy[0])
        snprintf(hint, n, "a variable is `let %.*s: %s = %s;`; a `let` can be changed later.", nl, nm, useTy, val);
    else
        snprintf(hint, n, "a variable is `let %.*s = %s;`; a `let` can be changed later.", nl, nm, val);
    return true;
}

/* `let lines = listOf("a", "b")`, or with a type, `let xs: Text[] =
 * listOf(...)`: SCOPE-001 on the builder, the hint the line's own
 * declaration. False when the initializer is not a Kotlin builder call. */
static bool aetherReportKotlinBuilder(AetherParser *p, const char *vn, const char *eqAt, int line) {
    static const char *const builders[] = { "listOf", "mutableListOf", "arrayListOf", "arrayOf",
                                            "mapOf", "mutableMapOf", "hashMapOf", "linkedMapOf", NULL };
    const char *v = p->current.start;
    if (!v || !vn || !*vn || !eqAt || !p->lexer.source || eqAt < p->lexer.source) return false;
    const char *word = NULL;
    for (int i = 0; builders[i]; i++) {
        size_t bl = strlen(builders[i]);
        if ((size_t)p->current.length == bl && strncmp(v, builders[i], bl) == 0 && (v[bl] == '(' || v[bl] == '<'))
            word = builders[i];
    }
    if (!word || aetherAstIsTopLevelUserFunction(word)) return false;
    /* The declared type as written, between the `:` and the `=`. */
    char ty[96] = "";
    const char *ls = eqAt;
    while (ls > p->lexer.source && ls[-1] != '\n') ls--;
    const char *colon = NULL;
    for (const char *c = ls; c < eqAt; c++)
        if (*c == ':') colon = c;
    if (colon) {
        const char *a = colon + 1, *b = eqAt;
        while (a < b && isspace((unsigned char)*a)) a++;
        while (b > a && isspace((unsigned char)b[-1])) b--;
        if (b - a <= 0 || b - a >= (long)sizeof(ty)) return false;
        snprintf(ty, sizeof(ty), "%.*s", (int)(b - a), a);
    }
    const char *s = v;
    int depth = 0;
    for (; *s && *s != '\n'; s++) {
        if (*s == '"') {
            for (s++; *s && *s != '"' && *s != '\n'; s++) if (*s == '\\' && s[1]) s++;
            if (*s != '"') return false;
            continue;
        }
        if (*s == '(' || *s == '[' || *s == '{') depth++;
        else if (*s == ')' || *s == ']' || *s == '}') depth--;
        else if (*s == ';' && depth == 0) break;
    }
    int vl = (int)(s - v);
    while (vl > 0 && isspace((unsigned char)v[vl - 1])) vl--;
    if (vl <= 0 || depth != 0) return false;
    char val[200], vty[96];
    aetherKotlinValue(v, vl, val, sizeof(val), vty, sizeof(vty));
    if (val[0] != '[' && val[0] != '{') return false;
    const char *useTy = ty[0] ? ty : vty;
    char guess[72] = "";
    if (!useTy[0] && val[0] == '[') {
        aetherListTypeFromItems(p, val, guess, sizeof(guess));
        useTy = guess;
    }
    bool isMap = val[0] == '{';
    char detail[96], hint[420];
    snprintf(detail, sizeof(detail), "identifier '%s' not in scope.", word);
    if (!useTy[0] && (strcmp(val, "[]") == 0 || strcmp(val, "{}") == 0))
        snprintf(hint, sizeof(hint), "an empty %s needs its type: `let %s: %s = %s;`.", isMap ? "map" : "list", vn,
                 isMap ? "Map[Text, Int]" : "Int[]", val);
    else if (!useTy[0] && !isMap)
        snprintf(hint, sizeof(hint), "a list is written in brackets, its type written: `let %s: Int[] = %s;` for a "
                 "list of Int.", vn, val);
    else
        snprintf(hint, sizeof(hint), "a %s is written in %s: `let %s%s%s = %s;`.", isMap ? "map" : "list",
                 isMap ? "braces" : "brackets", vn, useTy[0] ? ": " : "", useTy, val);
    reportAetherAstError(aetherSemanticGetSourcePath(), line, "scope", detail, hint);
    return true;
}

/* The value of `Type name = VALUE;` in Aether's words, or `...` when it is
 * not one this can say: `null` -> `nil`, `new ArrayList<>()` -> `[]`,
 * `new HashMap<>()` -> `{}`, `{"a", "b"}` and `new String[]{"a"}` ->
 * `["a", "b"]`. */
static void aetherJavaValue(const char *v, char *out, size_t n) {
    while (*v == ' ' || *v == '\t') v++;
    const char *e = v;
    int depth = 0;
    bool inText = false;
    for (; *e && *e != '\n' && e - v < 120; e++) {
        if (inText) { if (*e == '\\' && e[1]) e++; else if (*e == '"') inText = false; continue; }
        if (*e == '"') inText = true;
        else if (*e == '(' || *e == '[' || *e == '{') depth++;
        else if (*e == ')' || *e == ']' || *e == '}') depth--;
        else if (*e == ';' && depth == 0) break;
    }
    int len = (int)(e - v);
    while (len > 0 && (v[len - 1] == ' ' || v[len - 1] == '\t')) len--;
    if (*e != ';' || len <= 0 || len > 80) { snprintf(out, n, "..."); return; }
    if (len == 4 && strncmp(v, "null", 4) == 0) { snprintf(out, n, "nil"); return; }
    if (strncmp(v, "new ", 4) == 0) {
        const char *w = v + 4;
        while (*w == ' ') w++;
        bool emptyCall = len >= 2 && v[len - 1] == ')' && v[len - 2] == '(';
        if (emptyCall && (strncmp(w, "ArrayList", 9) == 0 || strncmp(w, "LinkedList", 10) == 0 ||
                          strncmp(w, "List<", 5) == 0)) {
            snprintf(out, n, "[]");
            return;
        }
        /* `new int[26]`: Aether's `[0; 26]` (a model tester's Java series,
         * checked ahead of round 512). */
        {
            static const struct { const char *w; const char *zero; } kZero[] = {
                { "int[", "0" }, { "long[", "0" }, { "short[", "0" }, { "byte[", "0" }, { "double[", "0.0" },
                { "float[", "0.0" }, { "boolean[", "false" }, { "bool[", "false" }, { "String[", "\"\"" },
                { "string[", "\"\"" }, { "char[", "\"\"" },
            };
            for (size_t k = 0; k < sizeof(kZero) / sizeof(kZero[0]); k++) {
                size_t kl = strlen(kZero[k].w);
                if (strncmp(w, kZero[k].w, kl) != 0) continue;
                const char *nEnd = memchr(w + kl, ']', (size_t)(v + len - (w + kl)));
                if (nEnd && nEnd + 1 == v + len && nEnd > w + kl && nEnd - (w + kl) < 40) {
                    snprintf(out, n, "[%s; %.*s]", kZero[k].zero, (int)(nEnd - (w + kl)), w + kl);
                    return;
                }
            }
        }
        if (emptyCall && (strncmp(w, "StringBuilder(", 14) == 0 || strncmp(w, "StringBuffer(", 13) == 0)) {
            snprintf(out, n, "\"\"");
            return;
        }
        if (emptyCall && (strncmp(w, "HashMap", 7) == 0 || strncmp(w, "TreeMap", 7) == 0 ||
                          strncmp(w, "LinkedHashMap", 13) == 0 || strncmp(w, "Dictionary<", 11) == 0)) {
            snprintf(out, n, "{}");
            return;
        }
        /* `new String[] {"a", "b"}` */
        const char *b = memchr(v, '{', (size_t)len);
        const char *sq = memchr(v, '[', (size_t)len);
        if (!b || !sq || sq > b || sq[1] != ']') { snprintf(out, n, "..."); return; }
        len -= (int)(b - v);
        v = b;
    }
    char buf[200];
    if (*v == '{' && v[len - 1] == '}') snprintf(buf, sizeof(buf), "[%.*s]", len - 2, v + 1);
    else snprintf(buf, sizeof(buf), "%.*s", len, v);
    /* The whole value a parse call, C#'s `double.Parse(parts[2])` or Java's
     * `Integer.parseInt(s)`: Aether's `parse_float(parts[2])` (a walk-ahead
     * of a model tester's C# habits). */
    {
        static const struct { const char *w; const char *f; } kParse[] = {
            { "int.Parse(", "parse_int" }, { "long.Parse(", "parse_int" }, { "Int32.Parse(", "parse_int" },
            { "Int64.Parse(", "parse_int" }, { "Convert.ToInt32(", "parse_int" }, { "Convert.ToInt64(", "parse_int" },
            { "Integer.parseInt(", "parse_int" }, { "Long.parseLong(", "parse_int" },
            { "double.Parse(", "parse_float" }, { "float.Parse(", "parse_float" }, { "decimal.Parse(", "parse_float" },
            { "Double.Parse(", "parse_float" }, { "Convert.ToDouble(", "parse_float" },
            { "Double.parseDouble(", "parse_float" }, { "Float.parseFloat(", "parse_float" },
        };
        size_t bl = strlen(buf);
        for (size_t k = 0; k < sizeof(kParse) / sizeof(kParse[0]); k++) {
            size_t kl = strlen(kParse[k].w);
            if (bl <= kl + 1 || strncmp(buf, kParse[k].w, kl) != 0 || buf[bl - 1] != ')') continue;
            int d = 0;
            bool whole = true;
            for (size_t i = kl; i + 1 < bl; i++) {
                if (buf[i] == '(') d++;
                else if (buf[i] == ')' && --d < 0) { whole = false; break; }
            }
            if (!whole || d != 0) break;
            snprintf(out, n, "%s(%.*s)", kParse[k].f, (int)(bl - kl - 1), buf + kl);
            return;
        }
    }
    /* `new Player(...)` or `Integer.parseInt(...)` inside the value: not
     * Aether, and the next message is about it, so leave it out here. */
    for (const char *c = buf; *c; c++) {
        if (*c == '"') { for (c++; *c && *c != '"'; c++) if (*c == '\\' && c[1]) c++; if (!*c) break; continue; }
        bool wordStart = c == buf || !(isalnum((unsigned char)c[-1]) || c[-1] == '_');
        if (wordStart && strncmp(c, "new ", 4) == 0) { snprintf(out, n, "..."); return; }
        if (wordStart && isupper((unsigned char)*c)) {
            const char *w = c;
            while (isalnum((unsigned char)*w) || *w == '_') w++;
            if (*w == '.') { snprintf(out, n, "..."); return; }
        }
    }
    /* `(double) total / n` -> `real(total) / n` */
    for (char *c = strchr(buf, '('); c; c = strchr(c + 1, '(')) {
        const char *w = c + 1;
        while (*w == ' ') w++;
        const char *we = w;
        while (isalnum((unsigned char)*we) || *we == '_') we++;
        const char *close = we;
        while (*close == ' ') close++;
        const char *call = *close == ')' ? aetherCastCall(w, (int)(we - w)) : NULL;
        if (!call) continue;
        const char *opS = close + 1;
        while (*opS == ' ') opS++;
        const char *opE = aetherOperandEndFwd(opS);
        if (!opE || opE == opS) continue;
        char tmp[240];
        int wn = snprintf(tmp, sizeof(tmp), "%.*s%s(%.*s)%s", (int)(c - buf), buf, call, (int)(opE - opS), opS, opE);
        if (wn < 0 || (size_t)wn >= sizeof(buf)) break;
        memcpy(buf, tmp, (size_t)wn + 1);
    }
    aetherCanonLengthCalls(buf, sizeof(buf));
    snprintf(out, n, "%s", buf);
}

/* The parameters of `(String s, int n)` in Aether's words, `s: Text, n: Int`;
 * false when one is not `Type name`. */
static bool aetherJavaParams(const char *c, char *out, size_t n, bool *anyParams) {
    size_t used = 0;
    out[0] = '\0';
    *anyParams = false;
    while (*c == ' ') c++;
    if (*c == ')') return true;
    for (int k = 0; k < 8; k++) {
        int mods = 0;
        bool fin = false;
        c = aetherSkipJavaModifiers(c, &mods, &fin);
        char ty[96];
        const char *t = aetherJavaType(c, ty, sizeof(ty), 0);
        if (!t || strcmp(ty, "Void") == 0 || !ty[0]) return false;
        while (*t == '&' || *t == '*' || *t == ' ') t++;
        const char *nm = t;
        while (isalnum((unsigned char)*t) || *t == '_') t++;
        int nl = (int)(t - nm);
        if (nl <= 0 || nl >= 40) return false;
        int w = snprintf(out + used, n - used, "%s%.*s: %s", used ? ", " : "", nl, nm, ty);
        if (w < 0 || (size_t)w >= n - used) return false;
        used += (size_t)w;
        *anyParams = true;
        while (*t == ' ') t++;
        if (*t == ')') return true;
        if (*t != ',') return false;
        c = t + 1;
        while (*c == ' ') c++;
    }
    return false;
}

/* Swift's `let evens = (1...10).filter { $0 % 2 == 0 }`, Kotlin's `(1..10)`:
 * a range is only a loop's, and there are no closures. The loop in the line's
 * own words, the upper bound one past a closed range's last number. `open` is
 * the `(`. A Swift walk ahead of round 620: the error had no hint. */
static void aetherSwiftParenRangeHint(const char *open, const char *src, char *out, size_t n) {
    if (!open || *open != '(') return;
    const char *a0 = open + 1;
    while (*a0 == ' ') a0++;
    const char *op = strstr(a0, "..");
    const char *nl = strchr(a0, '\n');
    if (!op || (nl && op > nl)) return;
    const char *a1 = op;
    while (a1 > a0 && a1[-1] == ' ') a1--;
    bool closed = op[2] != '<';
    const char *b0 = op + (op[2] == '.' || op[2] == '<' ? 3 : 2);
    while (*b0 == ' ') b0++;
    const char *b1 = b0;
    while (*b1 && *b1 != ')' && *b1 != '\n') b1++;
    if (*b1 != ')') return;
    const char *after = b1 + 1;
    while (b1 > b0 && b1[-1] == ' ') b1--;
    int al = (int)(a1 - a0), bl = (int)(b1 - b0);
    if (al <= 0 || al >= 30 || bl <= 0 || bl >= 30) return;
    char up[48];
    bool num = true;
    for (int k = 0; k < bl; k++)
        if (!isdigit((unsigned char)b0[k])) num = false;
    if (closed && num) snprintf(up, sizeof(up), "%ld", strtol(b0, NULL, 10) + 1);
    else if (closed) snprintf(up, sizeof(up), "%.*s + 1", bl, b0);
    else snprintf(up, sizeof(up), "%.*s", bl, b0);
    /* the `let` the line names */
    const char *ls = open;
    while (ls > src && ls[-1] != '\n') ls--;
    while (*ls == ' ' || *ls == '\t') ls++;
    char name[40] = "xs";
    if (strncmp(ls, "let ", 4) == 0 || strncmp(ls, "var ", 4) == 0 || strncmp(ls, "val ", 4) == 0) {
        const char *n0 = ls + 4, *n1 = n0;
        while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
        if (n1 > n0 && n1 - n0 < 30) snprintf(name, sizeof(name), "%.*s", (int)(n1 - n0), n0);
    }
    /* `.filter { $0 % 2 == 0 }` (Kotlin's `{ it % 2 == 0 }`): its test, `x` */
    char cond[120] = "";
    if (strncmp(after, ".filter", 7) == 0) {
        const char *c0 = after + 7;
        while (*c0 == ' ') c0++;
        if (*c0 == '{') {
            c0++;
            while (*c0 == ' ') c0++;
            const char *c1 = c0;
            while (*c1 && *c1 != '}' && *c1 != '\n') c1++;
            if (*c1 == '}') {
                while (c1 > c0 && c1[-1] == ' ') c1--;
                size_t cu = 0;
                bool ok = c1 > c0 && c1 - c0 < 80;
                for (const char *q = c0; ok && q < c1 && cu + 2 < sizeof(cond);) {
                    if (q[0] == '$' && q[1] == '0') { cond[cu++] = 'x'; q += 2; }
                    else if (strncmp(q, "it", 2) == 0 && !isalnum((unsigned char)q[2]) && q[2] != '_' &&
                             (q == c0 || !(isalnum((unsigned char)q[-1]) || q[-1] == '_'))) { cond[cu++] = 'x'; q += 2; }
                    else if (*q == '$') ok = false;
                    else cond[cu++] = *q++;
                }
                cond[ok ? cu : 0] = '\0';
            }
        }
    }
    if (cond[0])
        snprintf(out, n, "a range is only a loop's, and there are no closures: build the list in a loop, `let %s: "
                 "Int[] = []; loop x in %.*s..%s { if %s { %s = %s + [x]; } }`%s.", name, al, a0, up, cond, name, name,
                 closed ? "; the upper bound is left out" : "");
    else
        snprintf(out, n, "a range is only a loop's: `loop x in %.*s..%s { ... }`%s.", al, a0, up,
                 closed ? ", the upper bound left out" : "");
}

/* A Swift `guard` test `c` (length `cl`), written as its opposite in Aether's
 * words: `xs.count` becomes `length(xs)`, `xs.isEmpty` `length(xs) == 0`,
 * and one comparison turns over (`==` to `!=`, `<` to `>=`); any other test
 * is wrapped, `!(...)`. A model tester's round 612: `!(parts.count == 3)`
 * kept the `count` that the next round fails on. */
static void aetherSwiftGuardTest(const char *c, int cl, char *out, size_t n) {
    char t[240];
    size_t o = 0;
    for (int i = 0; i < cl && o + 24 < sizeof(t);) {
        int j = i;
        while (j < cl && (isalnum((unsigned char)c[j]) || c[j] == '_')) j++;
        bool start = j > i && (i == 0 || !(isalnum((unsigned char)c[i - 1]) || c[i - 1] == '_' || c[i - 1] == '.'));
        if (start && j - i < 40 && j + 6 <= cl && strncmp(c + j, ".count", 6) == 0 &&
            (j + 6 == cl || !(isalnum((unsigned char)c[j + 6]) || c[j + 6] == '_' || c[j + 6] == '('))) {
            o += (size_t)snprintf(t + o, sizeof(t) - o, "length(%.*s)", j - i, c + i);
            i = j + 6;
        } else if (start && j - i < 40 && j + 8 <= cl && strncmp(c + j, ".isEmpty", 8) == 0 &&
                   (j + 8 == cl || !(isalnum((unsigned char)c[j + 8]) || c[j + 8] == '_'))) {
            bool notEmpty = o > 0 && t[o - 1] == '!';
            if (notEmpty) o--;
            o += (size_t)snprintf(t + o, sizeof(t) - o, "length(%.*s) %s 0", j - i, c + i, notEmpty ? "!=" : "==");
            i = j + 8;
        } else if (j > i) {
            int k = j - i < (int)(sizeof(t) - o - 1) ? j - i : (int)(sizeof(t) - o - 1);
            memcpy(t + o, c + i, (size_t)k);
            o += (size_t)k;
            i = j;
        } else {
            t[o++] = c[i++];
        }
    }
    t[o] = '\0';
    /* One comparison at the top, no `&&`, `||` or `!`: turn it over. */
    const char *op = NULL;
    int opLen = 0, ops = 0, depth = 0;
    bool plain = true;
    for (const char *q = t; *q; q++) {
        if (*q == '(' || *q == '[') depth++;
        else if (*q == ')' || *q == ']') depth--;
        else if (*q == '"') { plain = false; break; }
        else if ((q[0] == '&' && q[1] == '&') || (q[0] == '|' && q[1] == '|')) { plain = false; break; }
        else if (*q == '!' && q[1] != '=') { plain = false; break; }
        else if (depth == 0 && (q[0] == '=' || q[0] == '!' || q[0] == '<' || q[0] == '>')) {
            int l = q[1] == '=' ? 2 : 1;
            if (q[0] == '=' && l == 1) { plain = false; break; }
            op = q; opLen = l; ops++;
            q += l - 1;
        }
    }
    const char *flip = NULL;
    if (plain && ops == 1) {
        if (strncmp(op, "==", 2) == 0) flip = "!=";
        else if (strncmp(op, "!=", 2) == 0) flip = "==";
        else if (strncmp(op, "<=", 2) == 0) flip = ">";
        else if (strncmp(op, ">=", 2) == 0) flip = "<";
        else if (*op == '<') flip = ">=";
        else if (*op == '>') flip = "<=";
    }
    if (flip)
        snprintf(out, n, "%.*s%s%s", (int)(op - t), t, flip, op + opLen);
    else
        snprintf(out, n, "!(%s)", t);
}

/* Swift's and Kotlin's `name(_ w: String, from n: Int) -> Int {` (or
 * `): Int {`), `s` just past `func`/`fun`: writes `fn name(w: Text, n: Int)
 * -> Int { ... }` into `out`. The types must all be ones Aether can spell;
 * false otherwise, and for any other shape. A Swift series walked ahead of
 * round 606: inside a type, `func add(...)` was "the name comes first:
 * `add: func`". */
static bool aetherSwiftFnHint(const char *s, char *out, size_t n) {
    while (*s == ' ' || *s == '\t') s++;
    const char *nm = s;
    while (isalnum((unsigned char)*s) || *s == '_') s++;
    int nl = (int)(s - nm);
    if (nl <= 0 || nl >= 40 || isdigit((unsigned char)*nm) || *s != '(') return false;
    if (nl == 4 && strncmp(nm, "main", 4) == 0) return false; /* its own hint */
    s++;
    char params[200] = "";
    size_t used = 0;
    while (*s == ' ') s++;
    for (int k = 0; *s != ')'; k++) {
        if (k >= 8) return false;
        /* `_ w: T`, `from a: T` (a label, then the name) or `w: T` */
        const char *a0 = s;
        while (isalnum((unsigned char)*s) || *s == '_') s++;
        const char *a1 = s;
        while (*s == ' ') s++;
        const char *pn = a0, *pe = a1;
        if (*s != ':') {
            pn = s;
            while (isalnum((unsigned char)*s) || *s == '_') s++;
            pe = s;
            while (*s == ' ') s++;
        }
        if (pe - pn <= 0 || pe - pn >= 40 || (pe - pn == 1 && *pn == '_') || *s != ':') return false;
        s++;
        while (*s == ' ') s++;
        char ty[96] = "";
        const char *t = aetherJavaType(s, ty, sizeof(ty), 0);
        if (!t || !ty[0] || strcmp(ty, "Void") == 0) return false;
        int w = snprintf(params + used, sizeof(params) - used, "%s%.*s: %s", used ? ", " : "", (int)(pe - pn), pn, ty);
        if (w < 0 || (size_t)w >= sizeof(params) - used) return false;
        used += (size_t)w;
        s = t;
        while (*s == ' ') s++;
        if (*s == ',') { s++; while (*s == ' ') s++; }
        else if (*s != ')') return false;
    }
    s++;
    while (*s == ' ') s++;
    char ret[96] = "Void";
    if ((s[0] == '-' && s[1] == '>') || s[0] == ':') {
        s += s[0] == ':' ? 1 : 2;
        while (*s == ' ') s++;
        if (*s == '(') {
            /* a tuple, `-> (Int, Int)` (a Swift walk ahead of round 620) */
            size_t ru = (size_t)snprintf(ret, sizeof(ret), "(");
            s++;
            for (int k = 0; ; k++) {
                while (*s == ' ') s++;
                char et[40] = "";
                const char *t = k < 6 ? aetherJavaType(s, et, sizeof(et), 0) : NULL;
                if (!t || !et[0] || ru + strlen(et) + 4 >= sizeof(ret)) return false;
                ru += (size_t)snprintf(ret + ru, sizeof(ret) - ru, "%s%s", k ? ", " : "", et);
                s = t;
                while (*s == ' ') s++;
                if (*s == ',') { s++; continue; }
                if (*s != ')' || k == 0) return false;
                s++;
                break;
            }
            snprintf(ret + ru, sizeof(ret) - ru, ")");
        } else {
            const char *t = aetherJavaType(s, ret, sizeof(ret), 0);
            if (!t || !ret[0]) return false;
            s = t;
        }
        while (*s == ' ') s++;
    }
    if (*s != '{') return false;
    snprintf(out, n, "fn %.*s(%s) -> %s { ... }", nl, nm, params, ret);
    return true;
}

/* The hint for a declaration in Java's order; false when `s` is not one. */
static bool aetherJavaDeclHint(const char *s, char *hint, size_t n) {
    AetherJavaDecl d;
    if (!aetherScanJavaDecl(s, &d)) return false;
    if (d.kind == '(' && !d.type[0]) return false;
    if (d.kind == '(') {
        if (d.nameLen == 4 && strncasecmp(d.name, "main", 4) == 0) {
            snprintf(hint, n, "`main` is `fn main() -> Void { ... }`, with no parameters: `args()` gives the "
                     "command-line arguments, inside `fx`.");
            return true;
        }
        char params[240];
        bool any = false;
        if (!aetherJavaParams(d.rest, params, sizeof(params), &any)) snprintf(params, sizeof(params), "...");
        snprintf(hint, n, "a function is `fn %.*s(%s) -> %s { ... }`%s.", d.nameLen, d.name, params, d.type,
                 d.mods ? ", with no `public` or `static`" : "");
        return true;
    }
    char val[160];
    if (d.kind == ';') snprintf(val, sizeof(val), "...");
    else aetherJavaValue(d.rest, val, sizeof(val));
    /* `std::map<std::string, int> m = {};`: `{}` is the map's own literal. */
    if (strncmp(d.type, "Map[", 4) == 0 && strcmp(val, "[]") == 0) snprintf(val, sizeof(val), "{}");
    if (!d.type[0]) {
        if (d.kind != '=') return false;
        snprintf(hint, n, "a variable is `let %.*s = %s;`.", d.nameLen, d.name, val);
        return true;
    }
    bool scalar = strcmp(d.type, "Int") == 0 || strcmp(d.type, "Real") == 0 || strcmp(d.type, "Text") == 0 ||
                  strcmp(d.type, "Bool") == 0;
    if (d.isFinal && scalar)
        snprintf(hint, n, "a constant is `const %.*s: %s = %s;`.", d.nameLen, d.name, d.type, val);
    else
        snprintf(hint, n, "a variable is `let %.*s: %s = %s;`%s.", d.nameLen, d.name, d.type, val,
                 d.kind == ';' ? ", with its first value" : "");
    return true;
}

/* `public class Main { ... public static void main(String[] args) ...}`
 * wraps the program; `static class Player { String name; int score; }` is
 * a record. `start` is the line's first word and `after` the source just
 * past `class`. */
static bool aetherJavaClassHint(const char *start, const char *after, char *hint, size_t n) {
    const char *c = after;
    while (*c == ' ' || *c == '\t') c++;
    const char *nm = c;
    while (isalnum((unsigned char)*c) || *c == '_') c++;
    int nmLen = (int)(c - nm);
    if (nmLen <= 0 || nmLen >= 40) return false;
    /* C# opens the class on the next line. */
    while (*c == ' ' || *c == '\t' || *c == '\n' || *c == '\r') c++;
    if (*c != '{') return false;
    /* The class's own text, to its matching `}`. */
    const char *body = c + 1, *end = body;
    int depth = 1;
    for (; *end && depth > 0; end++) {
        if (*end == '"') {
            for (end++; *end && *end != '"' && *end != '\n'; end++)
                if (*end == '\\' && end[1]) end++;
            if (!*end) break;
            continue;
        }
        if (*end == '{') depth++;
        else if (*end == '}') depth--;
    }
    for (const char *m = body; m + 10 < end; m++) {
        if ((strncmp(m, "void main(", 10) == 0 || strncmp(m, "void Main(", 10) == 0)) {
            snprintf(hint, n, "Aether has no classes: leave out `%.*s {` and its closing `}`. Each method "
                     "is a top-level `fn`, and `main` is `fn main() -> Void { ... }`.", (int)(nm + nmLen - start), start);
            return true;
        }
    }
    /* A record: the fields up to the first line that is not one. */
    char decl[300], make[300];
    size_t dl = (size_t)snprintf(decl, sizeof(decl), "type %.*s { ", nmLen, nm);
    size_t ml = (size_t)snprintf(make, sizeof(make), "new %.*s { ", nmLen, nm);
    int nf = 0;
    bool ctor = false;
    for (const char *f = body; f < end;) {
        while (f < end && (*f == ' ' || *f == '\t' || *f == '\n' || *f == '\r')) f++;
        if (f >= end || *f == '}') break;
        AetherJavaDecl d;
        if (!aetherScanJavaDecl(f, &d)) {
            /* `Player(String name, int score) {`: a constructor */
            int mods = 0;
            bool fin = false;
            const char *g = aetherSkipJavaModifiers(f, &mods, &fin);
            if (strncmp(g, nm, (size_t)nmLen) == 0 && g[nmLen] == '(') ctor = true;
            break;
        }
        if (d.kind == '(') break;
        if (dl < sizeof(decl)) dl += (size_t)snprintf(decl + dl, sizeof(decl) - dl, "%.*s: %s; ", d.nameLen, d.name, d.type);
        if (ml < sizeof(make)) ml += (size_t)snprintf(make + ml, sizeof(make) - ml, "%s%.*s: ...", nf ? ", " : "", d.nameLen, d.name);
        nf++;
        while (f < end && *f != ';' && *f != '\n') f++;
        if (f < end) f++;
    }
    if (nf == 0 || dl >= sizeof(decl) - 2 || ml >= sizeof(make) - 2) return false;
    snprintf(hint, n, "a record is declared `%s}` and made with `%s }`; there is no class keyword%s.", decl, make,
             ctor ? " and no constructor" : "");
    return true;
}

/* A loop header in another language's form, judged from its source line up to
 * the `{`: every one was "expected '{' to open loop body" (a model tester,
 * 2026-12-02). Only shapes that can never be a condition are reported, so a
 * condition is parsed as before. Returns true when it reported. */
/* Kotlin's `0 until n` and `10 downTo 1` in Aether's words: `0..n` and
 * `10..0 step -1` (a model tester's Java series, Kotlin habits checked ahead
 * of round 516). `s` is the range's text; false when it has neither word. */
bool aetherKotlinRange(const char *s, int len, char *out, size_t n) {
    for (int i = 0; i + 7 < len; i++) {
        bool until = strncmp(s + i, " until ", 7) == 0;
        bool down = i + 8 < len && strncmp(s + i, " downTo ", 8) == 0;
        if (!until && !down) continue;
        const char *hi = s + i + (until ? 7 : 8);
        int hl = len - (int)(hi - s);
        while (hl > 0 && isspace((unsigned char)hi[hl - 1])) hl--;
        if (hl <= 0 || hl > 40 || i > 40) return false;
        if (until) {
            snprintf(out, n, "%.*s..%.*s", i, s, hl, hi);
        } else {
            bool lit = true;
            for (int k = 0; k < hl; k++) if (!isdigit((unsigned char)hi[k])) lit = false;
            if (lit && hl < 10)
                snprintf(out, n, "%.*s..%ld step -1", i, s, strtol(hi, NULL, 10) - 1);
            else
                snprintf(out, n, "%.*s..%.*s - 1 step -1", i, s, hl, hi);
        }
        return true;
    }
    return false;
}

/* `loop e in top { let w: Text = e.word; let c: Int = e.count; ... }` for a list of
 * records whose first two fields the names `w` and `c` stand for. */
static bool aetherRecordLoopHint(const char *collType, const char *coll, const char *first, int firstLen,
                                 const char *second, char *buf, size_t n) {
    size_t tl = strlen(collType);
    if (tl < 3 || tl > 60 || strcmp(collType + tl - 2, "[]") != 0) return false;
    char elem[64];
    snprintf(elem, sizeof(elem), "%.*s", (int)(tl - 2), collType);
    AST *rec = lookupType(elem);
    if (!rec) return false;
    const char *fields[2] = { NULL, NULL };
    /* A field read needs its type written: `let w = e.word;` is "cannot
     * infer the type of 'w'". */
    char ftypes[2][48];
    int nf = 0;
    bool typed = true;
    for (int i = 0; rec->type == AST_RECORD_TYPE && i < rec->child_count && nf < 2; i++) {
        AST *decl = rec->children[i];
        if (!decl || decl->type != AST_VAR_DECL || decl->child_count < 1 || !decl->children[0] ||
            !decl->children[0]->token || !decl->children[0]->token->value) continue;
        if (strncmp(decl->children[0]->token->value, "__", 2) == 0) continue;
        int dims = 0;
        const AST *t = decl->right;
        while (t && t->type == AST_ARRAY_TYPE && dims < 4) { dims++; t = t->right; }
        const char *base = (t && t->token && t->token->value) ? t->token->value : NULL;
        bool simple = base && *base && strlen(base) < 30;
        for (const char *q = base; simple && *q; q++)
            if (!isalnum((unsigned char)*q) && *q != '_') simple = false;
        if (!simple || (t && t->type == AST_ARRAY_TYPE)) { typed = false; break; }
        /* The node holds the lowered name: `str` for Text, `int` for Int. */
        static const char *const kLowered[][2] = {
            { "int", "Int" }, { "float", "Real" }, { "str", "Text" }, { "bool", "Bool" }
        };
        if (islower((unsigned char)base[0])) {
            const char *shown = NULL;
            for (size_t k = 0; k < sizeof(kLowered) / sizeof(kLowered[0]); k++)
                if (strcmp(base, kLowered[k][0]) == 0) shown = kLowered[k][1];
            if (!shown) { typed = false; break; }
            base = shown;
        }
        snprintf(ftypes[nf], sizeof(ftypes[nf]), "%s%s%s%s%s", base, dims > 0 ? "[]" : "", dims > 1 ? "[]" : "",
                 dims > 2 ? "[]" : "", dims > 3 ? "[]" : "");
        fields[nf++] = decl->children[0]->token->value;
    }
    bool ok = typed && nf == 2;
    if (ok)
        snprintf(buf, n, "loop over the records and read their fields: `loop e in %s { let %.*s: %s = e.%s; let %s: %s = e.%s; ... }`.",
                 coll, firstLen, first, ftypes[0], fields[0], second, ftypes[1], fields[1]);
    releaseTransientTypeNode(rec);
    return ok;
}

/* The same for other files' hints (ast_checks.c, Ruby's `top.each do |w, c|`). */
bool aetherRecordLoopHintFor(const char *collType, const char *coll, const char *first, const char *second,
                             char *buf, size_t n) {
    if (!collType || !coll || !first || !second || !*second) return false;
    return aetherRecordLoopHint(collType, coll, first, (int)strlen(first), second, buf, n);
}

bool aetherReportLoopHeader(AetherParser *p, const char *at) {
    if (!at || p->hadError || p->forwardScan || p->detachedText) return false;
    char line[200];
    size_t n = 0;
    bool inText = false;
    for (const char *c = at; *c && *c != '\n' && n + 1 < sizeof(line); c++) {
        if (*c == '"') {
            /* A Text is copied whole, a `{` or `//` inside it too. */
            inText = true;
            line[n++] = *c++;
            while (*c && *c != '"' && *c != '\n' && n + 2 < sizeof(line)) {
                if (*c == '\\' && c[1]) line[n++] = *c++;
                line[n++] = *c++;
            }
            if (*c != '"' || n + 1 >= sizeof(line)) return false;
            line[n++] = *c;
            continue;
        }
        if (*c == '{' || (*c == '/' && c[1] == '/')) break;
        line[n++] = *c;
    }
    line[n] = '\0';
    /* A Text in the header is left alone, except in a parenthesised
     * `for (w in line.split(" "))`, which was "expected loop variable name"
     * (a walk-ahead of a model tester's Kotlin habits). */
    if (inText && line[0] != '(') return false;
    while (n > 0 && isspace((unsigned char)line[n - 1])) line[--n] = '\0';
    bool paren = line[0] == '(';
    const char *c = line;
    while (*c == '(' || isspace((unsigned char)*c)) c++;
    const char *detail = NULL;
    char hint[320];
    hint[0] = '\0';
    bool hasLet = strncmp(c, "let", 3) == 0 && isspace((unsigned char)c[3]);
    if (hasLet) {
        c += 3;
        while (isspace((unsigned char)*c)) c++;
    }
    /* `for (int i = 0; i < n; i++)` and `for (String s : lines)` (Java, C#):
     * a type before the name, so "expected loop variable name" with no
     * shape of the line's own (a model tester's Java series, checked ahead
     * of round 503). */
    bool typed = false, entryType = false;
    if (!hasLet) {
        int mods = 0;
        bool fin = false;
        const char *ty = aetherSkipJavaModifiers(c, &mods, &fin);
        if (strncmp(ty, "const ", 6) == 0) ty += 6;
        char tyBuf[96];
        const char *te = NULL;
        if (strncmp(ty, "var ", 4) == 0) te = ty + 3;
        else if (strncmp(ty, "auto", 4) == 0 && (ty[4] == ' ' || ty[4] == '&')) te = ty + 4;
        else if (strncmp(ty, "Map.Entry<", 10) == 0 || strncmp(ty, "Entry<", 6) == 0) {
            /* `for (Map.Entry<String, Integer> e : m.entrySet())` */
            int d = 0;
            for (const char *q = strchr(ty, '<'); *q; q++) {
                if (*q == '<') d++;
                else if (*q == '>' && --d == 0) { te = q + 1; entryType = true; break; }
            }
        }
        else te = aetherJavaType(ty, tyBuf, sizeof(tyBuf), 0);
        if (te) {
            while (*te == '&' || *te == '*') te++;
            if (*te == ' ' || *te == '\t') {
                while (*te == ' ' || *te == '\t') te++;
                int wl = 0;
                while (isalnum((unsigned char)te[wl]) || te[wl] == '_') wl++;
                bool keyword = (wl == 2 && (strncmp(te, "in", 2) == 0 || strncmp(te, "of", 2) == 0 ||
                                            strncmp(te, "or", 2) == 0 || strncmp(te, "is", 2) == 0)) ||
                               (wl == 3 && (strncmp(te, "and", 3) == 0 || strncmp(te, "not", 3) == 0));
                if ((isalpha((unsigned char)*te) || *te == '_') && !keyword) { c = te; typed = true; }
            }
        }
    }
    const char *name = c;
    while (isalnum((unsigned char)*c) || *c == '_') c++;
    int nameLen = (int)(c - name);
    if (nameLen == 0 || nameLen > 40 || isdigit((unsigned char)name[0])) return false;
    while (isspace((unsigned char)*c)) c++;
    bool hasSemi = strchr(line, ';') != NULL;
    /* the word after the name */
    const char *word = c;
    int wordLen = 0;
    while (isalpha((unsigned char)word[wordLen])) wordLen++;
#define AE_WORD(w) (wordLen == (int)strlen(w) && strncmp(word, w, (size_t)wordLen) == 0)
    if (inText && !AE_WORD("in") && *c != ',') return false;
    if (hasSemi && (hasLet || *c == '=' || *c == ':')) {
        detail = "Aether has no `for (start; test; step)` loop.";
        snprintf(hint, sizeof(hint), "count with `loop %.*s in 0..n { ... }`; n is left out.", nameLen, name);
        /* `for (let i = 0; i < ps.length; i++)`: the loop's own start and
         * bound, `loop i in 0..ps.length` (a model tester's round 438). */
        const char *s = c;
        if (*s == ':') { while (*s && *s != '=' && *s != ';') s++; }
        if (*s == '=') {
            s++;
            while (isspace((unsigned char)*s)) s++;
            const char *startText = s;
            while (*s && *s != ';') s++;
            int startLen = (int)(s - startText);
            while (startLen > 0 && isspace((unsigned char)startText[startLen - 1])) startLen--;
            if (*s == ';') {
                s++;
                while (isspace((unsigned char)*s)) s++;
                if (strncmp(s, name, (size_t)nameLen) == 0 && !isalnum((unsigned char)s[nameLen]) &&
                    s[nameLen] != '_') {
                    s += nameLen;
                    while (isspace((unsigned char)*s)) s++;
                    bool lessEq = s[0] == '<' && s[1] == '=';
                    /* `for (int i = n - 1; i >= 0; i--)`: it counts down, and
                     * the hint said `loop i in 0..n` (checked ahead of round
                     * 503). */
                    if (s[0] == '>') {
                        bool moreEq = s[1] == '=';
                        s += moreEq ? 2 : 1;
                        while (isspace((unsigned char)*s)) s++;
                        const char *boundText = s;
                        while (*s && *s != ';') s++;
                        int boundLen = (int)(s - boundText);
                        while (boundLen > 0 && isspace((unsigned char)boundText[boundLen - 1])) boundLen--;
                        char low[80];
                        if (moreEq && boundLen == 1 && boundText[0] == '0') snprintf(low, sizeof(low), "-1");
                        else snprintf(low, sizeof(low), "%.*s%s", boundLen < 60 ? boundLen : 0, boundText,
                                      moreEq ? " - 1" : "");
                        if (startLen > 0 && startLen < 40 && boundLen > 0 && boundLen < 60)
                            snprintf(hint, sizeof(hint), "count down with `loop %.*s in %.*s..%s step -1 { ... }`; the "
                                     "lower bound is left out%s.", nameLen, name, startLen, startText, low,
                                     moreEq ? ", so `>=` takes 1 off" : "");
                    }
                    if (s[0] == '<') {
                        s += lessEq ? 2 : 1;
                        while (isspace((unsigned char)*s)) s++;
                        const char *boundText = s;
                        while (*s && *s != ';') s++;
                        int boundLen = (int)(s - boundText);
                        while (boundLen > 0 && isspace((unsigned char)boundText[boundLen - 1])) boundLen--;
                        /* `i < players.size()`: Aether's `length(players)` */
                        char bound[80];
                        if (boundLen > 7 && boundLen < 60 && strncmp(boundText + boundLen - 7, ".size()", 7) == 0)
                            snprintf(bound, sizeof(bound), "length(%.*s)", boundLen - 7, boundText);
                        else
                            snprintf(bound, sizeof(bound), "%.*s", boundLen < 60 ? boundLen : 0, boundText);
                        if (startLen > 0 && startLen < 40 && boundLen > 0 && boundLen < 60)
                            snprintf(hint, sizeof(hint), "count with `loop %.*s in %.*s..%s%s { ... }`; the upper bound is "
                                     "left out%s.", nameLen, name, startLen, startText, bound,
                                     lessEq ? " + 1" : "", lessEq ? ", so `<=` adds 1" : "");
                    }
                }
            }
        }
    } else if (*c == ',') {
        detail = "a loop has one variable.";
        /* What is walked: a map has no positions. */
        const char *walked = strstr(c, " in ");
        char coll[48];
        coll[0] = '\0';
        if (walked) {
            walked += 4;
            while (isspace((unsigned char)*walked)) walked++;
            size_t k = 0;
            while ((isalnum((unsigned char)walked[k]) || walked[k] == '_') && k + 1 < sizeof(coll)) k++;
            snprintf(coll, sizeof(coll), "%.*s", (int)k, walked);
        }
        const char *collType = coll[0] ? bindingTableGet(p->bindings, coll, strlen(coll)) : NULL;
        if (collType && aetherTypeNameIsMap(collType)) {
            /* The line's second name, `for (w, c) in counts` -> `let c =
             * counts[w];` (a walk-ahead of a model tester's Swift habits). */
            const char *s2 = c + 1;
            while (isspace((unsigned char)*s2)) s2++;
            int s2Len = 0;
            while (s2Len < 40 && (isalnum((unsigned char)s2[s2Len]) || s2[s2Len] == '_')) s2Len++;
            if (s2Len == 0 || s2Len >= 40) { s2 = "v"; s2Len = 1; }
            snprintf(hint, sizeof(hint), "loop over the keys: `loop %.*s in %s { let %.*s = %s[%.*s]; ... }`.",
                     nameLen, name, coll, s2Len, s2, coll, nameLen, name);
        }
        else {
            /* The line's own names, `for (i, x) in lines.iter().enumerate()`
             * or `for i, x in enumerate(lines)` (a model tester's Rust series,
             * checked ahead of round 489). */
            const char *v2 = c + 1;
            while (isspace((unsigned char)*v2)) v2++;
            int v2Len = 0;
            while (v2Len < 40 && (isalnum((unsigned char)v2[v2Len]) || v2[v2Len] == '_')) v2Len++;
            char second[48] = "x";
            if (v2Len > 0 && v2Len < 40) snprintf(second, sizeof(second), "%.*s", v2Len, v2);
            if (strcmp(coll, "enumerate") == 0 && walked) {
                const char *a = walked + 9;
                while (*a == ' ' || *a == '(') a++;
                size_t k = 0;
                while ((isalnum((unsigned char)a[k]) || a[k] == '_') && k + 1 < sizeof(coll)) k++;
                snprintf(coll, sizeof(coll), "%.*s", (int)k, a);
            }
            /* Swift's and Python's `for (x, y) in zip(a, b)`: there is no zip,
             * and "loop over the positions" read `zip` as the list (walked
             * ahead of round 612). */
            char zipA[48] = "", zipB[48] = "";
            if (strcmp(coll, "zip") == 0 && walked) {
                const char *a = walked + 3;
                while (*a == ' ' || *a == '(') a++;
                size_t k = 0;
                while ((isalnum((unsigned char)a[k]) || a[k] == '_') && k + 1 < sizeof(zipA)) k++;
                snprintf(zipA, sizeof(zipA), "%.*s", (int)k, a);
                const char *b = a + k;
                while (*b == ' ') b++;
                if (*b == ',') {
                    b++;
                    while (*b == ' ') b++;
                    k = 0;
                    while ((isalnum((unsigned char)b[k]) || b[k] == '_') && k + 1 < sizeof(zipB)) k++;
                    snprintf(zipB, sizeof(zipB), "%.*s", (int)k, b);
                    while (b[k] == ' ') k++;
                    if (b[k] != ')') zipB[0] = '\0';
                }
            }
            const char *xs = coll[0] ? coll : "xs";
            /* Kotlin's `for ((w, c) in top)` over records: the names stand for
             * the fields in order (a walk-ahead of a model tester's Kotlin
             * habits); "loop over the positions" read `c` as an element. */
            char recHint[320];
            /* Swift's `items.enumerated()` and Kotlin's `withIndex()`: a
             * position and a value, not a record's fields (a Swift walk
             * ahead of round 616). */
            const char *dot = walked ? walked + strlen(coll) : NULL;
            bool indexed = dot && *dot == '.' &&
                           (strncmp(dot, ".enumerated()", 13) == 0 || strncmp(dot, ".withIndex()", 12) == 0 ||
                            strncmp(dot, ".iter().enumerate()", 19) == 0 ||
                            strncmp(dot, ".enumerate()", 12) == 0);
            if (zipA[0] && zipB[0])
                snprintf(hint, sizeof(hint), "Aether has no zip: loop over the positions, `loop i in 0..min(length(%s), "
                         "length(%s)) { let %.*s = %s[i]; let %s = %s[i]; ... }`.", zipA, zipB, nameLen, name, zipA,
                         second, zipB);
            else if (!indexed && collType && aetherTypeNameIsArray(collType) &&
                aetherRecordLoopHint(collType, xs, name, nameLen, second, recHint, sizeof(recHint)))
                snprintf(hint, sizeof(hint), "%s", recHint);
            else
                snprintf(hint, sizeof(hint), "loop over the positions: `loop %.*s in 0..length(%s) { let %s = %s[%.*s]; ... }`.",
                         nameLen, name, xs, second, xs, nameLen, name);
        }
    } else if (AE_WORD("in") && (paren || hasLet)) {
        const char *rest = word + 2;
        while (isspace((unsigned char)*rest)) rest++;
        int restLen = (int)strlen(rest);
        /* One `)`, the header's: `split(" "))` keeps the call's own. */
        while (restLen > 0 && isspace((unsigned char)rest[restLen - 1])) restLen--;
        if (paren && restLen > 0 && rest[restLen - 1] == ')') restLen--;
        while (restLen > 0 && isspace((unsigned char)rest[restLen - 1])) restLen--;
        detail = hasLet ? "a loop variable is written without `let`." : "a loop header has no parentheses.";
        char kr[100];
        if (aetherKotlinRange(rest, restLen, kr, sizeof(kr)))
            snprintf(hint, sizeof(hint), "write `loop %.*s in %s { ... }`; Aether has no `until` or `downTo`, and "
                     "the upper bound is left out.", nameLen, name, kr);
        else {
            /* A range's last number: Kotlin's `for (i in 1..n)` takes n in,
             * and `loop i in 1..n` leaves it out, so the hint wrote a loop one
             * pass short; `..<` was copied as written (a model tester's Swift
             * series, walked ahead of round 607). */
            int dd = -1, dp = 0;
            for (int k = 0; k + 1 < restLen; k++) {
                if (rest[k] == '"') break;
                if (rest[k] == '(' || rest[k] == '[') dp++;
                else if (rest[k] == ')' || rest[k] == ']') dp--;
                else if (dp == 0 && rest[k] == '.' && rest[k + 1] == '.') { dd = k; break; }
            }
            char mark = dd >= 0 && dd + 2 < restLen ? rest[dd + 2] : 0;
            int hiAt = dd + (mark == '<' || mark == '=' || mark == '.' ? 3 : 2);
            /* `for (i in 1..n)` is Kotlin's; `loop (i in 0..3)` is Aether's own range */
            const char *kw = at;
            while (kw > p->lexer.source && isspace((unsigned char)kw[-1])) kw--;
            bool kwFor = kw - 3 >= p->lexer.source && strncmp(kw - 3, "for", 3) == 0;
            const char *hi = rest + hiAt;
            int hl = restLen - hiAt;
            while (hl > 0 && *hi == ' ') { hi++; hl--; }
            if (dd > 0 && dd < 40 && hl > 0 && hl < 40 && mark == '<')
                snprintf(hint, sizeof(hint), "write `loop %.*s in %.*s..%.*s { ... }`: like `..<`, it leaves %.*s out.",
                         nameLen, name, dd, rest, hl, hi, hl, hi);
            else if (dd > 0 && dd < 40 && hl > 4 && hl < 40 && ((paren && kwFor) || mark == '=' || mark == '.') &&
                     strncmp(hi + hl - 4, " - 1", 4) == 0)
                snprintf(hint, sizeof(hint), "write `loop %.*s in %.*s..%.*s { ... }`: Aether's `a..b` leaves b out.",
                         nameLen, name, dd, rest, hl - 4, hi);
            else if (dd > 0 && dd < 40 && hl > 0 && hl < 40 && ((paren && kwFor) || mark == '=' || mark == '.'))
                snprintf(hint, sizeof(hint), "write `loop %.*s in %.*s..%.*s + 1 { ... }`: Aether's `a..b` leaves b out, "
                         "and `%.*s` took it in.", nameLen, name, dd, rest, hl, hi,
                         restLen > 60 ? 60 : restLen, rest);
            else
                snprintf(hint, sizeof(hint), "write `loop %.*s in %.*s { ... }`.", nameLen, name,
                         restLen > 60 ? 60 : restLen, rest);
        }
    } else if (AE_WORD("in") && !aetherTokenIsIdentifierLike(&p->current) &&
               reportReservedMemberName(&p->current, "loop variable")) {
        p->hadError = true; /* `loop nil in 0..3` */
        return true;
    } else if (AE_WORD("in")) {
        detail = "a `while` takes a condition, not `in`."; /* `loop NAME in` never gets here */
        snprintf(hint, sizeof(hint), "write `loop %.*s in ... { ... }`.", nameLen, name);
    } else if (AE_WORD("of") || AE_WORD("from")) {
        detail = "a loop names what it walks with `in`.";
        snprintf(hint, sizeof(hint), "write `loop %.*s in 0..n { ... }` or `loop %.*s in xs { ... }`.", nameLen, name,
                 nameLen, name);
    } else if (nameLen == 5 && strncmp(name, "until", 5) == 0 && isalnum((unsigned char)*c)) {
        detail = "Aether has no `until`.";
        snprintf(hint, sizeof(hint), "write the opposite test: `loop !(...) { ... }`.");
    } else {
        /* `i = 0..3`, `i: 0..3`, `i 0..3`: a range with no `in` */
        const char *r = c;
        if ((*r == '=' && r[1] != '=') || *r == ':') r++;
        else if (!isdigit((unsigned char)*r)) r = NULL;
        if (r) {
            while (isspace((unsigned char)*r)) r++;
            if (strstr(r, "..")) {
                detail = "the `in` of this loop is missing.";
                snprintf(hint, sizeof(hint), "write `loop %.*s in %.60s { ... }`.", nameLen, name, r);
            }
        }
        /* `for (String s : lines)`: Java's loop over a list */
        if (!detail && *c == ':' && (typed || paren)) {
            const char *coll = c + 1;
            while (isspace((unsigned char)*coll)) coll++;
            int collLen = (int)strlen(coll);
            while (collLen > 0 && isspace((unsigned char)coll[collLen - 1])) collLen--;
            if (paren && collLen > 0 && coll[collLen - 1] == ')') collLen--;
            while (collLen > 0 && isspace((unsigned char)coll[collLen - 1])) collLen--;
            /* `m.entrySet()`, `m.keySet()`, `m.values()`: Java's views of a map,
             * which Aether loops over by key (a model tester's Java series). */
            int mapLen = -1;
            bool entries = false, vals = false;
            static const char *const views[] = {".entrySet()", ".keySet()", ".values()"};
            for (int v = 0; v < 3 && mapLen < 0; v++) {
                int vl = (int)strlen(views[v]);
                if (collLen > vl && strncmp(coll + collLen - vl, views[v], (size_t)vl) == 0) {
                    mapLen = collLen - vl;
                    entries = v == 0;
                    vals = v == 2;
                }
            }
            if (mapLen > 0 && mapLen <= 40) {
                detail = entries ? "a loop over a map is written with `in`, over its keys."
                                 : "a loop over a map is written with `in`.";
                if (entries)
                    snprintf(hint, sizeof(hint), "write `loop k in %.*s { let v = %.*s[k]; ... }`%s.", mapLen, coll,
                             mapLen, coll, entryType ? ", with no `Map.Entry`" : "");
                else if (vals)
                    snprintf(hint, sizeof(hint), "write `loop %.*s in values(%.*s) { ... }`.", nameLen, name, mapLen,
                             coll);
                else
                    snprintf(hint, sizeof(hint), "write `loop %.*s in %.*s { ... }`.", nameLen, name, mapLen, coll);
            } else if (collLen > 0 && collLen <= 60) {
                detail = "a loop over a list is written with `in`.";
                snprintf(hint, sizeof(hint), "write `loop %.*s in %.*s { ... }`, with no parentheses or type.",
                         nameLen, name, collLen, coll);
            }
        }
    }
#undef AE_WORD
    if (!detail) return false;
    reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser", detail, hint);
    p->hadError = true;
    return true;
}

/* `loop` dispatcher. The rewriter recognizes three `loop` shapes and lowers them
 * to (translate.c):
 *   - `loop NAME in LOW..HIGH { }` -> C-for -> while  (parseLoopRange)
 *   - `loop while EXPR { }`        -> `while (EXPR) { }`  (redundant spelling)
 *   - `loop EXPR { }`              -> `while (EXPR) { }`
 *   - `loop { }`                   -> `while (true) { }`
 * Detection: `loop {` is infinite; `loop IDENT in ...` is the range form (peek
 * one token past the identifier for `in`); anything else is a condition. */
static AST *parseLoop(AetherParser *p) {
    aetherAdvance(p); /* consume 'loop' */

    /* `loop while EXPR { }` -- a redundant spelling models emit; the rewriter
     * swallows the `while` filler and lowers it to a plain `while (EXPR) { }`.
     * Consume the optional `while` and fall through to the forms below. */
    if (p->current.type == REA_TOKEN_WHILE || isAetherKeyword(&p->current, "while")) {
        aetherAdvance(p); /* consume 'while' */
    }

    /* Infinite loop: `loop { }` -> while (true). */
    if (p->current.type == REA_TOKEN_LEFT_BRACE) {
        Token *trueTok = newToken(TOKEN_TRUE, "true", p->current.line, 0);
        AST *cond = newASTNode(AST_BOOLEAN, trueTok);
        setTypeAST(cond, TYPE_BOOLEAN);
        cond->i_val = 1;
        AST *body = parseBlock(p);
        return buildWhile(cond, body);
    }

    /* Range form: `loop NAME in ...`. Peek the token after a leading identifier
     * for the `in` keyword without consuming the stream permanently. */
    if (aetherTokenIsIdentifierLike(&p->current)) {
        ReaToken save = p->current;
        int savedHead = p->queueHead, savedCount = p->queueCount;
        ReaToken q0 = p->queue[0], q1 = p->queue[1], q2 = p->queue[2];
        ReaLexer savedLexer = p->lexer;
        aetherAdvance(p); /* tentatively consume the identifier */
        bool isRange = isAetherKeyword(&p->current, "in");
        /* restore to the identifier */
        p->lexer = savedLexer;
        p->queueHead = savedHead; p->queueCount = savedCount;
        p->queue[0] = q0; p->queue[1] = q1; p->queue[2] = q2;
        p->current = save;
        if (isRange) {
            return parseLoopRange(p);
        }
    }

    /* Condition form: `loop EXPR { }` -> while (EXPR) { }. The condition's
     * hoists run before every test (buildWhileWithHoists), not once. */
    int condLine = p->current.line;
    int mark = p->pendingObjLitCount;
    if (aetherReportLoopHeader(p, p->current.start)) return NULL;
    AST *cond = parseExpr(p);
    if (!cond) { p->hadError = true; return NULL; }
    AST *condHoists = p->detachedText ? NULL : aetherTakePendingHoists(p, mark);
    if (p->current.type != REA_TOKEN_LEFT_BRACE) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected '{' to open loop body.", NULL);
        p->hadError = true;
        freeAST(cond);
        if (condHoists) freeAST(condHoists);
        return NULL;
    }
    AST *body = parseBlock(p);
    return buildWhileWithHoists(cond, condHoists, body, condLine);
}

/* `for NAME in LOW..HIGH { }` -- a spelling of the range loop. The rewriter
 * lowers `for` ranges identically to `loop` ranges. */
static AST *parseForLoop(AetherParser *p) {
    aetherAdvance(p); /* consume 'for' */
    return parseLoopRange(p);
}

/* `while EXPR { }` -- a spelling of the condition loop; the rewriter lowers it to
 * `while (EXPR) { }`, identical to `loop EXPR`. */
static AST *parseWhileLoop(AetherParser *p) {
    aetherAdvance(p); /* consume 'while' */
    if (aetherReportLoopHeader(p, p->current.start)) return NULL;
    int condLine = p->current.line;
    int mark = p->pendingObjLitCount;
    AST *cond = parseExpr(p);
    if (!cond) { p->hadError = true; return NULL; }
    AST *condHoists = p->detachedText ? NULL : aetherTakePendingHoists(p, mark);
    if (p->current.type != REA_TOKEN_LEFT_BRACE) {
        /* `while c:` got no hint where `if c:` had one (a model tester's round 405). */
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected '{' to open while body.",
                "a `while` body is written in braces: `while c { ... }`.");
        p->hadError = true;
        freeAST(cond);
        if (condHoists) freeAST(condHoists);
        return NULL;
    }
    AST *body = parseBlock(p);
    return buildWhileWithHoists(cond, condHoists, body, condLine);
}

/* Peek the token after `current` without consuming it (the same save/restore
 * the range-loop and object-literal detectors use). */
static ReaTokenType aetherPeekNextTokenType(AetherParser *p) {
    ReaToken save = p->current;
    int savedHead = p->queueHead, savedCount = p->queueCount;
    ReaToken q0 = p->queue[0], q1 = p->queue[1], q2 = p->queue[2];
    ReaLexer savedLexer = p->lexer;
    aetherAdvance(p);
    ReaTokenType next = p->current.type;
    p->lexer = savedLexer;
    p->queueHead = savedHead; p->queueCount = savedCount;
    p->queue[0] = q0; p->queue[1] = q1; p->queue[2] = q2;
    p->current = save;
    return next;
}

/* Keywords from other languages at statement start. They lex as ordinary
 * identifiers (aetherDemoteForeignKeyword), so without this check
 * `return n * n;` would parse as two expression statements and fail late with
 * a misleading SCOPE-001 on `return`. Name the Aether form instead. Words
 * that are plausible variable names (`match`, `case`, `do`, ...) count as
 * foreign syntax only when the next token cannot continue an expression
 * statement -- `match = true;` and `case(x)` stay ordinary. */
typedef struct {
    const char *word;
    const char *hint;
    bool always;
} AetherForeignKeyword;

static const AetherForeignKeyword *aetherForeignStatementKeyword(const ReaToken *t) {
    static const AetherForeignKeyword table[] = {
        { "return",    "Aether returns with `ret`: write `ret value;`, or bare `ret;` in a Void function.", true },
        { "var",       "declare bindings with `let name: Type = value;` -- a `let` is already mutable.", true },
        { "def",       "declare functions with `fn name(arg: Type) -> ReturnType { ... }`.", true },
        { "func",      "declare functions with `fn name(arg: Type) -> ReturnType { ... }`.", true },
        { "function",  "declare functions with `fn name(arg: Type) -> ReturnType { ... }`.", true },
        { "del",       "to take a key out of a map, write `remove(m, key);`.", false },
        { "delete",    "to take a key out of a map, write `remove(m, key);`.", false },
        { "fun",       "declare functions with `fn name(arg: Type) -> ReturnType { ... }`.", false },
        { "pub",       "write `fn` alone; a module shares a function with `export fn`.", false },
        { "public",    "write `fn` alone; a module shares a function with `export fn`.", false },
        { "private",   "write `fn` alone; a module's function is private unless it says `export fn`.", false },
        { "static",    "write `fn` or `let` alone.", false },
        { "async",     "write `fn` alone; work at the same time is written `par { ... }`.", false },
        { "int",       "a variable is `let n: Int = 0;` and a function is `fn name(a: Int) -> Int { ... }`.", false },
        { "float",     "a variable is `let x: Real = 0.0;` and a function is `fn name(a: Real) -> Real { ... }`.", false },
        { "string",    "a variable is `let t: Text = \"\";` and a function is `fn name(t: Text) -> Text { ... }`.", false },
        { "void",      "a function is `fn name() -> Void { ... }`.", false },
        { "class",     "records are `type Name { field: Type; fn method() -> T { ... } }`; there is no class keyword.", true },
        { "struct",    "records are `type Name { field: Type; }`; there is no struct keyword.", true },
        { "interface", "there are no interfaces or traits; use a `type` with methods.", true },
        { "trait",     "there are no interfaces or traits; use a `type` with methods.", true },
        { "enum",      "there is no enum type; use `const` values or a `Text` label.", true },
        { "import",    "imports are written `use \"module_name\";`.", true },
        { "include",   "imports are written `use \"module_name\";`.", true },
        { "require",   "imports are written `use \"module_name\";`.", true },
        { "elif",      "spell it `else if`, after the closing `}`: `} else if c { ... }`.", true },
        { "elsif",     "spell it `else if`, after the closing `}`: `} else if c { ... }`.", false },
        { "elseif",    "spell it `else if`, after the closing `}`: `} else if c { ... }`.", false },
        { "using",     "imports are written `use \"module_name\";`.", false },
        { "from",      "imports are written `use \"module_name\";`; then call its exports by name.", false },
        { "module",    "a module is written `mod Name { ... }`.", false },
        /* C#'s `namespace App {` drew "missing operator or `=` between
         * `namespace` and `App`?" (a model tester's Java series, checked ahead). */
        { "namespace", "Aether has no namespaces: leave out this line and its closing `}`; what it holds is top-level.", false },
        { "unless",    "write the opposite test: `if !(...) { ... }`.", false },
        { "when",      "there is no match, switch or when statement; use an `if ... else if ... else` chain.", false },
        /* Kotlin's `val n = 5;`, `data class P(...)` and Swift's `guard c else
         * { ... }` drew "missing operator or `=`" (a model tester's Java series,
         * Kotlin and Swift habits checked ahead of round 516). */
        { "val",       "declare bindings with `let name: Type = value;` -- a `let` is already mutable.", false },
        { "data",      "records are `type Name { field: Type; }`; there is no class keyword.", false },
        { "guard",     "write the opposite test: `if !(c) { ... }`, its body the `else` block.", false },
        { "auto",      "a variable is `let name = value;`.", false },
        { "template",  "Aether has no templates: write the function for the type it takes.", false },
        { "lateinit",  "give the binding its value as it is declared: `let s: Text = \"\";`.", false },
        { "foreach",   "iterate with `loop item in items { ... }`.", true },
        { "match",     "there is no match or switch statement; use an `if ... else if ... else` chain.", false },
        { "switch",    "there is no match or switch statement; use an `if ... else if ... else` chain.", false },
        { "case",      "there is no match or switch statement; use an `if ... else if ... else` chain.", false },
        { "try",       "Aether has no exceptions; return a status value and check it at the call site.", false },
        { "catch",     "Aether has no exceptions; return a status value and check it at the call site.", false },
        { "throw",     "Aether has no exceptions; return a status value and check it at the call site.", false },
        { "raise",     "Aether has no exceptions; return a status value and check it at the call site.", false },
        { "until",     "loops are `loop cond { }`, `loop i in a..b { }`, `loop item in items { }` or `loop { ... break; }`.", false },
        { "repeat",    "loops are `loop cond { }`, `loop i in a..b { }`, `loop item in items { }` or `loop { ... break; }`.", false },
        { "do",        "loops are `loop cond { }`, `loop i in a..b { }`, `loop item in items { }` or `loop { ... break; }`.", false },
    };
    if (!t || t->type != REA_TOKEN_IDENTIFIER) return NULL;
    for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
        if (tokTextIs(t, table[i].word)) return &table[i];
    }
    return NULL;
}

/* True when `next` can continue an expression statement that starts with an
 * identifier: `name = ...`, `name(...)`, `name.field`, `name[i]`, `name;` and
 * the compound assignments. Anything else after a foreign keyword means the
 * word was meant as syntax. */
static bool aetherNextContinuesIdentifierStatement(ReaTokenType next) {
    switch (next) {
        case REA_TOKEN_EQUAL: case REA_TOKEN_LEFT_PAREN: case REA_TOKEN_DOT:
        case REA_TOKEN_LEFT_BRACKET: case REA_TOKEN_SEMICOLON:
        case REA_TOKEN_PLUS_EQUAL: case REA_TOKEN_MINUS_EQUAL:
        case REA_TOKEN_STAR_EQUAL: case REA_TOKEN_SLASH_EQUAL:
        case REA_TOKEN_PERCENT_EQUAL: case REA_TOKEN_PLUS_PLUS:
        case REA_TOKEN_MINUS_MINUS:
            return true;
        default:
            return false;
    }
}

/* `foreach (var line in lines)` (C#) or `foreach (string w in words)`: the
 * hint writes the line's own loop, `loop line in lines { ... }`, where it
 * said `loop item in items` (a walk-ahead of a model tester's C# habits).
 * `after` is the source just past the word; false unless the collection is
 * a name, a field or an element. */
static bool aetherForeachHint(AetherParser *p, const char *after, char *hint, size_t n) {
    const char *c = after;
    while (*c == ' ' || *c == '\t') c++;
    if (*c != '(') return false;
    c++;
    const char *w[2];
    int wl[2], words = 0;
    for (;;) {
        while (*c == ' ' || *c == '\t') c++;
        if (!(isalpha((unsigned char)*c) || *c == '_')) return false;
        const char *s0 = c;
        while (isalnum((unsigned char)*c) || *c == '_') c++;
        int l = (int)(c - s0);
        if (l == 2 && strncmp(s0, "in", 2) == 0 && words > 0) break;
        if (words == 2) return false;
        /* a generic type, `KeyValuePair<string, int>`, is skipped whole */
        if (*c == '<') {
            int d = 0;
            for (; *c && *c != '\n'; c++) {
                if (*c == '<') d++;
                else if (*c == '>' && --d == 0) { c++; break; }
            }
            if (d != 0) return false;
        }
        if (*c == '[' && c[1] == ']') c += 2; /* `string[] row` */
        w[words] = s0;
        wl[words] = l;
        words++;
    }
    const char *name = w[words - 1];
    int nl = wl[words - 1];
    if (nl >= 40) return false;
    while (*c == ' ' || *c == '\t') c++;
    const char *e = c;
    /* `values.OrderByDescending(kv => kv.Value).ThenBy(kv => kv.Key)` over a
     * map: the entries recipe, as records sorted stably. */
    {
        const char *m = c;
        while (isalnum((unsigned char)*m) || *m == '_') m++;
        int ml = (int)(m - c);
        bool desc = strncmp(m, ".OrderByDescending(", 19) == 0;
        if (ml > 0 && ml < 40 && (desc || strncmp(m, ".OrderBy(", 9) == 0) && p && p->bindings) {
            const char *mt = bindingTableGet(p->bindings, c, (size_t)ml);
            const char *comma = mt && strncmp(mt, "Map[Text,", 9) == 0 ? strchr(mt, ',') : NULL;
            char vt[32] = "";
            if (comma) {
                const char *b = comma + 1;
                while (*b == ' ') b++;
                size_t bl = strlen(b);
                if (bl > 1 && bl < sizeof(vt)) snprintf(vt, sizeof(vt), "%.*s", (int)bl - 1, b);
            }
            if (vt[0]) {
                const char *line_end = m;
                while (*line_end && *line_end != '\n') line_end++;
                bool byKey = false;
                for (const char *q = m; q + 6 < line_end; q++)
                    if (strncmp(q, "ThenBy", 6) == 0) byKey = true;
                snprintf(hint, n,
                         "Aether has no LINQ or lambdas; a map's entries sort as records. Declare `type Entry { key: "
                         "Text; value: %s; }`, fill `let es: Entry[] = [];` with `loop k in %.*s { es = es + [new "
                         "Entry { key: k, value: %.*s[k] }]; }`, then `loop %.*s in %s(%s, \"value\") { ... }` and "
                         "read `%.*s.key`, `%.*s.value`%s.",
                         vt, ml, c, ml, c, nl, name, desc ? "sorted_by_desc" : "sorted_by",
                         byKey ? "sorted_by(es, \"key\")" : "es", nl, name, nl, name,
                         byKey ? " (sorted by \"key\" first, as the sort is stable, for ties in key order)" : "");
                return true;
            }
        }
    }
    int depth = 0;
    for (; *c && *c != '\n'; c++) {
        if (*c == '[') depth++;
        else if (*c == ']') depth--;
        else if (*c == ')' && depth == 0) break;
        else if (!(isalnum((unsigned char)*c) || *c == '_' || *c == '.' || *c == ' ')) return false;
    }
    if (*c != ')') return false;
    int el = (int)(c - e);
    while (el > 0 && e[el - 1] == ' ') el--;
    if (el <= 0 || el > 60) return false;
    /* C# opens the body on the next line: a hint showing `{ ... }` drew a
     * second `{` above the one already there (a model tester's round 586). */
    const char *q = c + 1;
    while (*q == ' ' || *q == '\t' || *q == '\r') q++;
    bool braceBelow = false;
    if (*q == '\n') {
        for (q++; *q == ' ' || *q == '\t' || *q == '\r' || *q == '\n'; q++) {}
        braceBelow = *q == '{';
    }
    if (braceBelow)
        snprintf(hint, n, "iterate with `loop %.*s in %.*s`, the `{` on the next line kept as it is: no parentheses "
                 "and no type on the loop variable.", nl, name, el, e);
    else
        snprintf(hint, n, "iterate with `loop %.*s in %.*s { ... }`: no parentheses and no type on the loop "
                 "variable.", nl, name, el, e);
    return true;
}

/* `struct Player { name: String, score: i32 }` (Rust): the hint writes the
 * line's own record in Aether's words, `type Player { name: Text; score:
 * Int; }` (a model tester's Rust series, checked ahead of round 487). `after`
 * is the source just past the word; false unless every field is `name: Type`
 * with a type Aether has or a capitalised one of the program's. */
static bool aetherForeignStructHint(const char *after, char *hint, size_t n) {
    const char *c = after;
    while (*c == ' ' || *c == '\t') c++;
    const char *nm = c;
    while (isalnum((unsigned char)*c) || *c == '_') c++;
    int nmLen = (int)(c - nm);
    if (nmLen <= 0 || nmLen >= 40 || !isupper((unsigned char)nm[0])) return false;
    while (*c == ' ' || *c == '\t') c++;
    if (*c != '{') return false;
    c++;
    char decl[300], make[300];
    size_t dl = (size_t)snprintf(decl, sizeof(decl), "type %.*s { ", nmLen, nm);
    size_t ml = (size_t)snprintf(make, sizeof(make), "new %.*s { ", nmLen, nm);
    int nf = 0;
    for (const char *start = c; c - start < 600;) {
        while (*c == ' ' || *c == '\t' || *c == '\n' || *c == '\r') c++;
        if (*c == '}') break;
        if (strncmp(c, "pub ", 4) == 0) c += 4;
        const char *f = c;
        while (isalnum((unsigned char)*c) || *c == '_') c++;
        int fLen = (int)(c - f);
        while (*c == ' ' || *c == '\t') c++;
        if (fLen <= 0 || fLen >= 40 || *c != ':') return false;
        c++;
        while (*c == ' ' || *c == '\t') c++;
        const char *t = c;
        while (isalnum((unsigned char)*c) || *c == '_') c++;
        int tLen = (int)(c - t);
        if (tLen <= 0 || tLen >= 40) return false;
        const char *aType = aetherForeignTypeWord(t, tLen);
        char tBuf[48];
        if (aType) snprintf(tBuf, sizeof(tBuf), "%s", aType);
        else if (isupper((unsigned char)t[0])) snprintf(tBuf, sizeof(tBuf), "%.*s", tLen, t);
        else return false;
        while (*c == ' ' || *c == '\t' || *c == '\n' || *c == '\r') c++;
        if (*c == ',' || *c == ';') c++;
        else if (*c != '}') return false;
        if (dl < sizeof(decl)) dl += (size_t)snprintf(decl + dl, sizeof(decl) - dl, "%.*s: %s; ", fLen, f, tBuf);
        if (ml < sizeof(make)) ml += (size_t)snprintf(make + ml, sizeof(make) - ml, "%s%.*s: ...", nf ? ", " : "", fLen, f);
        nf++;
    }
    if (*c != '}' || nf == 0 || dl >= sizeof(decl) - 2 || ml >= sizeof(make) - 2) return false;
    snprintf(hint, n, "a record is declared `%s}` and made with `%s }`; there is no struct keyword.", decl, make);
    return true;
}

/* `switch (x) {`: a call is never followed by `{`, so the word is syntax. */
static bool aetherWordParenBlock(AetherParser *p) {
    if (aetherPeekTokenAt(p, 1).type != REA_TOKEN_LEFT_PAREN) return false;
    int depth = 0;
    for (int i = 1; i < 64; i++) {
        ReaToken t = aetherPeekTokenAt(p, i);
        if (t.type == REA_TOKEN_EOF || t.type == REA_TOKEN_SEMICOLON) return false;
        if (t.type == REA_TOKEN_LEFT_PAREN) depth++;
        if (t.type == REA_TOKEN_RIGHT_PAREN && --depth == 0)
            return aetherPeekTokenAt(p, i + 1).type == REA_TOKEN_LEFT_BRACE;
    }
    return false;
}

/* D39: discarded values and juxtaposed expressions (src/aether/experiment.h). */
void reportAetherAstErrorWithCode(int line, const char *code, const char *detail,
                                  const char *hint) {
    g_aetherAstErrorSerial++;
    const char *path = aetherSemanticGetSourcePath();
    aetherDiagf("%s:%d: [%s] Aether parser error: %s\n", path ? path : "<aether>",
                line > 0 ? line : 1, code, detail);
    if (hint && *hint) aetherDiagf("hint: %s\n", hint);
    aetherReportGuideHelp(code);
}

/* A keyword that opens a statement or declaration: after an expression on
 * the same line it means a missing `;` or a foreign modifier (`pure fn`), not
 * a deleted operator, and those keep their own diagnostics. */
static bool aetherCurrentIsStatementWord(const AetherParser *p) {
    static const char *const kStatementWords[] = {
        "fn", "let", "const", "type", "mod", "use", "import", "if", "else", "loop",
        "while", "for", "ret", "return", "fx", "par", "break", "continue", "export",
    };
    for (size_t i = 0; i < sizeof(kStatementWords) / sizeof(kStatementWords[0]); i++) {
        if (isAetherKeyword(&p->current, kStatementWords[i])) return true;
    }
    return p->current.type == REA_TOKEN_IF || p->current.type == REA_TOKEN_WHILE ||
           p->current.type == REA_TOKEN_FOR || p->current.type == REA_TOKEN_BREAK ||
           p->current.type == REA_TOKEN_CONTINUE;
}

/* The start of the line that holds `at`. */
static const char *aetherLineStartOf(const char *src, const char *at) {
    if (!src || !at) return at;
    while (at > src && at[-1] != '\n') at--;
    return at;
}

/* The start of line `line` (1-based) of `src`, or NULL. */
static const char *aetherSourceLine(const char *src, int line) {
    if (!src || line < 1) return NULL;
    for (int l = 1; l < line && *src; src++)
        if (*src == '\n') l++;
    return *src ? src : NULL;
}

/* `lines = [...]` with no `let`, then `loop line in lines { ... }`: the loop's
 * "identifier 'lines' not in scope." said nothing of the line that set it (a
 * walk-ahead of a model tester's habits, Ruby's). The hint names that line
 * and writes its declaration. */
bool aetherUndeclaredAssignHint(AetherParser *p, const char *name, int line, char *hint, size_t n) {
    if (!p || !name || !*name || line < 2) return false;
    size_t nl = strlen(name);
    for (int l = line - 1; l >= 1 && l >= line - 200; l--) {
        const char *ls = aetherSourceLine(p->lexer.source, l);
        if (!ls) continue;
        while (*ls == ' ' || *ls == '\t') ls++;
        if (strncmp(ls, "fn ", 3) == 0) break;
        if (strncmp(ls, name, nl) != 0 || isalnum((unsigned char)ls[nl]) || ls[nl] == '_') continue;
        const char *e = ls + nl;
        while (*e == ' ' || *e == '\t') e++;
        if (*e != '=' || e[1] == '=') continue;
        char decl[480];
        if (!aetherKotlinDeclHint(p, ls, decl, sizeof(decl))) return false;
        const char *c0 = strchr(decl, '`'), *c1 = c0 ? strchr(c0 + 1, '`') : NULL;
        if (!c1) return false;
        snprintf(hint, n, "line %d sets `%s` with no `let`, and Aether has no declaration by assignment: "
                 "declare it there, %.*s.", l, name, (int)(c1 - c0 + 1), c0);
        return true;
    }
    return false;
}

/* C++'s `cout << "n=" << n << endl;` on the line at `ls`, in Aether's words:
 * `println("n=", n);` ("this expression has no effect" until now, a walk-ahead
 * of a model tester's C++ habits). */
static bool aetherCoutHint(const char *ls, char *detail, size_t dn, char *hint, size_t hn) {
    const char *w = NULL;
    for (const char *c = ls; c && *c && *c != '\n'; c++) {
        if ((strncmp(c, "cout", 4) == 0 || strncmp(c, "cerr", 4) == 0 || strncmp(c, "clog", 4) == 0) &&
            !(isalnum((unsigned char)c[4]) || c[4] == '_') &&
            (c == ls || !(isalnum((unsigned char)c[-1]) || c[-1] == '_'))) { w = c; break; }
    }
    if (!w) return false;
    const char *s = w + 4;
    char out[200];
    size_t used = 0;
    out[0] = '\0';
    int count = 0;
    bool pendingNewline = false;
    for (;;) {
        while (*s == ' ' || *s == '\t') s++;
        if (s[0] != '<' || s[1] != '<') break;
        s += 2;
        while (*s == ' ' || *s == '\t') s++;
        const char *a = s;
        int depth = 0;
        for (; *s && *s != '\n'; s++) {
            if (*s == '"' || *s == '\'') {
                char q = *s;
                for (s++; *s && *s != q && *s != '\n'; s++) if (*s == '\\' && s[1]) s++;
                if (*s != q) return false;
                continue;
            }
            if (*s == '(' || *s == '[') depth++;
            else if ((*s == ')' || *s == ']') && depth > 0) depth--;
            else if (depth == 0 && (*s == ';' || *s == '}' || *s == ')' || (s[0] == '<' && s[1] == '<'))) break;
        }
        const char *e = s;
        while (e > a && (e[-1] == ' ' || e[-1] == '\t')) e--;
        int len = (int)(e - a);
        if (len <= 0 || len > 60) return false;
        if (len > 5 && strncmp(a, "std::", 5) == 0) { a += 5; len -= 5; }
        char item[72];
        if ((len == 4 && strncmp(a, "endl", 4) == 0) || (len == 4 && strncmp(a, "\"\\n\"", 4) == 0) ||
            (len == 4 && strncmp(a, "'\\n'", 4) == 0)) {
            if (pendingNewline) snprintf(item, sizeof(item), "\"\\n\"");
            else { pendingNewline = true; continue; }
        } else if (len == 3 && a[0] == '\'' && a[2] == '\'') {
            snprintf(item, sizeof(item), "\"%c\"", a[1]);
        } else {
            snprintf(item, sizeof(item), "%.*s", len, a);
        }
        if (pendingNewline && strcmp(item, "\"\\n\"") != 0) {
            int w2 = snprintf(out + used, sizeof(out) - used, "%s\"\\n\"", count ? ", " : "");
            if (w2 < 0 || (size_t)w2 >= sizeof(out) - used) return false;
            used += (size_t)w2;
            count++;
            pendingNewline = false;
        }
        int w3 = snprintf(out + used, sizeof(out) - used, "%s%s", count ? ", " : "", item);
        if (w3 < 0 || (size_t)w3 >= sizeof(out) - used) return false;
        used += (size_t)w3;
        count++;
    }
    if (count == 0 && !pendingNewline) return false;
    snprintf(detail, dn, "Aether has no `%.4s`: values print with `println(...)` inside `fx { ... }`.", w);
    snprintf(hint, hn, "write `%s(%s);`; it puts no space between the values.",
             pendingNewline ? "println" : "print", out);
    return true;
}

/* C++'s `cin >> n;` on the line at `ls`: a line of input is `read_line()`. */
static bool aetherCinHint(AetherParser *p, const char *ls, char *detail, size_t dn, char *hint, size_t hn) {
    const char *w = NULL;
    for (const char *c = ls; c && *c && *c != '\n'; c++) {
        if (strncmp(c, "cin", 3) == 0 && !(isalnum((unsigned char)c[3]) || c[3] == '_') &&
            (c == ls || !(isalnum((unsigned char)c[-1]) || c[-1] == '_'))) { w = c; break; }
    }
    if (!w) return false;
    const char *s = w + 3;
    while (*s == ' ' || *s == '\t') s++;
    if (s[0] != '>' || s[1] != '>') return false;
    s += 2;
    while (*s == ' ' || *s == '\t') s++;
    const char *nm = s;
    while (isalnum((unsigned char)*s) || *s == '_') s++;
    int nl = (int)(s - nm);
    if (nl <= 0 || nl > 40) return false;
    while (*s == ' ' || *s == '\t') s++;
    bool more = s[0] == '>' && s[1] == '>';
    const char *ty = p && p->bindings ? bindingTableGet(p->bindings, nm, (size_t)nl) : NULL;
    snprintf(detail, dn, "Aether has no `cin`: a line of input is `read_line()`, inside `fx { ... }`.");
    if (more)
        snprintf(hint, hn, "write `let t = read_line();`, then take the values from `split(t, \" \")`.");
    else if (ty && strcmp(ty, "Text") == 0)
        snprintf(hint, hn, "write `%.*s = read_line();`.", nl, nm);
    else if (ty && strcmp(ty, "Real") == 0)
        snprintf(hint, hn, "write `let t = read_line();`, then `%.*s = parse_float(t);`.", nl, nm);
    else
        snprintf(hint, hn, "write `let t = read_line();`, then `%.*s = parse_int(t);`.", nl, nm);
    return true;
}

/* `std::...`: C++'s standard library in Aether's words, or false. */
static bool aetherStdHint(AetherParser *p, const char *member, const char *memberStart,
                          char *detail, size_t dn, char *hint, size_t hn) {
    const char *ls = aetherLineStartOf(p->lexer.source, memberStart);
    if (strcmp(member, "cout") == 0 || strcmp(member, "cerr") == 0 || strcmp(member, "clog") == 0 ||
        strcmp(member, "endl") == 0)
        return aetherCoutHint(ls, detail, dn, hint, hn);
    if (strcmp(member, "cin") == 0) return aetherCinHint(p, ls, detail, dn, hint, hn);
    char ty[96];
    const char *te = aetherJavaType(memberStart, ty, sizeof(ty), 0);
    if (te && ty[0]) {
        snprintf(detail, dn, "`std::%.*s` is not an Aether type.", (int)(te - memberStart) > 60 ? 60 : (int)(te - memberStart),
                 memberStart);
        snprintf(hint, hn, "write `%s` where the type goes.", ty);
        return true;
    }
    if (strcmp(member, "sort") == 0) {
        const char *a = memberStart + 4;
        while (*a == ' ' || *a == '(') a++;
        int al = 0;
        while (al < 40 && (isalnum((unsigned char)a[al]) || a[al] == '_')) al++;
        snprintf(detail, dn, "Aether has no `std::sort`.");
        if (al > 0)
            snprintf(hint, hn, "write `%.*s = sorted(%.*s);`: `sorted` gives a new list, ascending.", al, a, al, a);
        else
            snprintf(hint, hn, "write `xs = sorted(xs);`: `sorted` gives a new list, ascending.");
        return true;
    }
    static const struct { const char *w; const char *h; } kStd[] = {
        { "to_string", "write `int_to_text(n)`, or `format_float(x, 2)` for a Real with two decimals." },
        { "stoi", "write `parse_int(t)`, or `let (n, ok) = try_parse_int(t);` to check it." },
        { "stol", "write `parse_int(t)`, or `let (n, ok) = try_parse_int(t);` to check it." },
        { "stoll", "write `parse_int(t)`, or `let (n, ok) = try_parse_int(t);` to check it." },
        { "stod", "write `parse_float(t)`, or `let (x, ok) = try_parse_real(t);` to check it." },
        { "stof", "write `parse_float(t)`, or `let (x, ok) = try_parse_real(t);` to check it." },
    };
    for (size_t i = 0; i < sizeof(kStd) / sizeof(kStd[0]); i++) {
        if (strcmp(member, kStd[i].w) == 0) {
            snprintf(detail, dn, "Aether has no `std::%s`.", member);
            snprintf(hint, hn, "%s", kStd[i].h);
            return true;
        }
    }
    snprintf(detail, dn, "`std::%s` is not Aether syntax: Aether has no `std::`.", member);
    snprintf(hint, hn, "leave out `std::`: Aether's builtins are called by their own names, `%s(...)`.", member);
    return true;
}

/* `LinkStore::add(...)`: C++/Rust module qualification. It drew "missing
 * operator or `=` between `LinkStore` and `:`", or inside println "expected a
 * number after ':' in print format spec" (a model tester, 2026-12-01).
 * Called with the first ':' as the current token. */
static bool aetherReportDoubleColon(AetherParser *p) {
    if (p->current.type != REA_TOKEN_COLON || p->forwardScan || p->hadError) return false;
    if (aetherPeekToken(p).type != REA_TOKEN_COLON) return false;
    char prevText[48];
    snprintf(prevText, sizeof(prevText), "%.*s", p->prevLength > 40 ? 40 : p->prevLength,
             p->prevStart ? p->prevStart : "");
    ReaToken after = aetherPeekTokenAt(p, 2);
    char member[48];
    snprintf(member, sizeof(member), "%.*s", after.length > 40 ? 40 : (int)after.length,
             after.start ? after.start : "name");
    char detail[256], hint[360];
    /* Rust's turbofish, `t.parse::<i32>()`: the hint wrote `<(...)` and
     * `parse.<(...)` (a model tester's Rust series, checked ahead of round
     * 489). */
    if (after.start && after.start[0] == '<') {
        const char *ts = after.start + 1;
        while (*ts == ' ' || *ts == '\t') ts++;
        int tl = 0;
        while (tl < 40 && (isalnum((unsigned char)ts[tl]) || ts[tl] == '_')) tl++;
        const char *to = tl > 0 ? aetherForeignTypeWord(ts, tl) : NULL;
        if (strcmp(prevText, "parse") == 0) {
            char recv[48] = "t";
            const char *d = p->prevStart ? p->prevStart - 1 : NULL;
            if (d && d > p->lexer.source && *d == '.') {
                const char *b = d;
                while (b > p->lexer.source && d - b < 40 &&
                       (isalnum((unsigned char)b[-1]) || b[-1] == '_' || b[-1] == '[' || b[-1] == ']')) b--;
                if (b < d && (isalpha((unsigned char)*b) || *b == '_')) snprintf(recv, sizeof(recv), "%.*s", (int)(d - b), b);
            }
            bool real = to && strcmp(to, "Real") == 0;
            snprintf(detail, sizeof(detail), "`%s.parse::<%.*s>()` is Rust's, and Aether has no `::<...>`.", recv, tl, ts);
            snprintf(hint, sizeof(hint), "convert with `%s(%s)`, or check it: `let (n, ok) = %s(%s);`, `ok` false "
                     "when it is not a number.", real ? "parse_float" : "parse_int", recv,
                     real ? "try_parse_real" : "try_parse_int", recv);
        } else {
            snprintf(detail, sizeof(detail), "`%s::<...>` is Rust's, and Aether has no `::<...>`.", prevText);
            snprintf(hint, sizeof(hint), "leave out `::<...>`: a declaration names the type, `let xs: Int[] = ...;`.");
        }
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
        p->hadError = true;
        return true;
    }
    if (strcmp(prevText, "std") == 0 && after.start &&
        aetherStdHint(p, member, after.start, detail, sizeof(detail), hint, sizeof(hint))) {
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
        p->hadError = true;
        return true;
    }
    snprintf(detail, sizeof(detail), "`%s::%s` is not Aether syntax: `::` does not qualify a name.",
             prevText, member);
    /* A `mod` in the program's own file: `shop.total(...)` is SCOPE-001 there,
     * so the dot was a dead end (a model tester's round 401). Its advice. */
    const char *entryMod = aetherEntryFileModHint(prevText);
    if (entryMod)
        snprintf(hint, sizeof(hint), "%s", entryMod);
    else
        snprintf(hint, sizeof(hint),
                 "call a module's export by its name, `%s(...)`, or qualify it with a dot, "
                 "`%s.%s(...)`.",
                 member, prevText, member);
    reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
    p->hadError = true;
    return true;
}

/* `p->n`, C's field read: "expected ')' to close argument list", or "missing
 * operator or `=` between `p` and `->`" (a model tester, 2026-12-02). */
static bool aetherReportArrowField(AetherParser *p) {
    if (p->current.type != REA_TOKEN_ARROW || p->forwardScan || p->hadError) return false;
    ReaToken after = aetherPeekToken(p);
    if (!aetherTokenIsIdentifierLike(&after) || p->prevLength <= 0 || !p->prevStart ||
        !(isalnum((unsigned char)p->prevStart[0]) || p->prevStart[0] == '_' || p->prevStart[0] == ']'))
        return false;
    char detail[200], hint[160];
    int pn = p->prevLength > 40 ? 40 : p->prevLength;
    int an = after.length > 40 ? 40 : (int)after.length;
    snprintf(detail, sizeof(detail), "`%.*s->%.*s` is not Aether syntax: a field is read with `.`.",
             pn, p->prevStart, an, after.start ? after.start : "");
    snprintf(hint, sizeof(hint), "write `%s.%.*s`.", p->prevStart[0] == ']' ? "xs[i]" : "", an,
             after.start ? after.start : "");
    if (p->prevStart[0] != ']')
        snprintf(hint, sizeof(hint), "write `%.*s.%.*s`.", pn, p->prevStart, an,
                 after.start ? after.start : "");
    reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
    p->hadError = true;
    return true;
}

/* Another language's standard library named by an import (`fmt`, `math`,
 * `stdio.h`, `java.util.List`): Aether's builtins need no import. */
static bool aetherIsForeignStdLib(const char *lib) {
    static const char *const kStdLibs[] = {
        "fmt", "strings", "strconv", "os", "math", "sort", "time", "errors", "bufio", "io",
        "sys", "json", "re", "random", "collections", "itertools", "functools", "typing",
        "string", "stdio", "stdlib", "iostream", "vector", "std", "java", "System",
        /* Swift's `import Foundation` kept "imports are written `use
         * \"module_name\";`", which leads to a module that is not there (a
         * model tester's round 602); Kotlin's, Node's and more of Python's. */
        "Foundation", "UIKit", "SwiftUI", "Darwin", "Glibc", "Cocoa", "AppKit", "Combine",
        "kotlin", "kotlinx", "javax", "android", "Microsoft", "fs", "readline", "child_process",
        "csv", "datetime", "statistics", "argparse", "pathlib", "heapq", "bisect", "dataclasses",
        "numpy", "pandas", "unicode", "slices",
    };
    for (size_t k = 0; lib && lib[0] && k < sizeof(kStdLibs) / sizeof(kStdLibs[0]); k++) {
        size_t kl = strlen(kStdLibs[k]);
        if (strncmp(lib, kStdLibs[k], kl) == 0 && (lib[kl] == '\0' || lib[kl] == '.' || lib[kl] == '/'))
            return true;
    }
    return false;
}

/* rea's IMP-001 hook for a `use` that was not found: `use "fmt"` named the
 * paths it looked in, and every unknown name after it was asked whether it
 * came from 'fmt' (a model tester's Go series, 2026-12-04). */
const char *aetherForeignLibraryHint(const char *path) {
    return aetherIsForeignStdLib(path)
               ? "it is another language's library, and Aether's builtins (println, split, parse_int, "
                 "...) need no `use`, so leave out this line; `use \"name\";` is for a module file of "
                 "your own."
               : NULL;
}

static const char *aetherForeignTypeWord(const char *w, int len);

/* Copies [s, e) into out less Rust's `.to_string()`, `.unwrap()` and the
 * like, which a hint written in Aether has no use for: `best.unwrap().name`
 * becomes `best.name` (a model tester's Rust series, round 497). Text in
 * quotes is copied as it is. Returns false when out is too small. */
static bool aetherCopyLessRustCalls(const char *s, const char *e, char *out, size_t n) {
    static const char *const kDrop[] = { ".to_string()", ".to_owned()", ".into()", ".unwrap()",
                                         ".as_ref()", ".as_mut()", ".as_str()" };
    size_t ol = 0;
    for (const char *c = s; c < e;) {
        if (*c == '"') {
            const char *q = c + 1;
            while (q < e && *q != '"') q += (*q == '\\' && q + 1 < e) ? 2 : 1;
            if (q < e) q++;
            if (ol + (size_t)(q - c) + 1 > n) return false;
            while (c < q) out[ol++] = *c++;
            continue;
        }
        bool dropped = false;
        for (size_t k = 0; k < sizeof(kDrop) / sizeof(kDrop[0]) && !dropped; k++) {
            size_t dl = strlen(kDrop[k]);
            if ((size_t)(e - c) >= dl && strncmp(c, kDrop[k], dl) == 0) { c += dl; dropped = true; }
        }
        if (dropped) continue;
        if (ol + 2 > n) return false;
        out[ol++] = *c++;
    }
    out[ol] = '\0';
    return true;
}

/* Where the operand that ends at `end` starts, scanning back no further than
 * `floor`: `total`, `lines.len()`, `xs[i].score`, `(a + b)`. NULL when there
 * is none. */
static const char *aetherOperandStart(const char *floor, const char *end) {
    const char *c = end;
    while (c > floor && (c[-1] == ' ' || c[-1] == '\t')) c--;
    const char *stop = c;
    for (;;) {
        if (c > floor && (c[-1] == ')' || c[-1] == ']')) {
            int depth = 0;
            do {
                c--;
                if (*c == ')' || *c == ']') depth++;
                else if (*c == '(' || *c == '[') depth--;
            } while (c > floor && depth > 0);
            if (depth != 0) return NULL;
        }
        while (c > floor && (isalnum((unsigned char)c[-1]) || c[-1] == '_')) c--;
        if (c > floor && c[-1] == '.' && c < stop) { c--; continue; }
        break;
    }
    return c < stop ? c : NULL;
}

/* `lines.length()` (Rust's `lines.len()`, which the surface table rewrites
 * to it before the parse) written as the builtin, `length(lines)`, in place. */
static void aetherCanonLengthCalls(char *buf, size_t n) {
    /* Java's `players.size()` too (checked ahead of round 503). */
    static const char *const kCalls[] = { ".length()", ".size()" };
    char tmp[256];
    for (size_t k = 0; k < sizeof(kCalls) / sizeof(kCalls[0]); k++) {
        const char *kCall = kCalls[k];
        size_t kl = strlen(kCall);
        for (char *at = strstr(buf, kCall); at; at = strstr(at, kCall)) {
            const char *os = aetherOperandStart(buf, at);
            if (!os) { at += kl; continue; }
            int w = snprintf(tmp, sizeof(tmp), "%.*slength(%.*s)%s", (int)(os - buf), buf,
                             (int)(at - os), os, at + kl);
            if (w < 0 || (size_t)w >= sizeof(tmp) || (size_t)w >= n) return;
            size_t resume = (size_t)(os - buf) + strlen("length(") + (size_t)(at - os) + 1;
            memcpy(buf, tmp, (size_t)w + 1);
            at = buf + resume;
        }
    }
}

/* `x as f64`'s conversion call, `real`, from the type word at `w`. */
static const char *aetherCastCall(const char *w, int len) {
    const char *to = len > 0 && len < 20 ? aetherForeignTypeWord(w, len) : NULL;
    return !to ? NULL : strcmp(to, "Real") == 0 ? "real" : strcmp(to, "Int") == 0 ? "int"
         : strcmp(to, "Bool") == 0 ? "bool" : NULL;
}

/* The statement from the first cast's operand on, each `v as T` written as
 * the call: `total as f64 / lines.len() as f64` -> `real(total) /
 * real(lines.len())`, so a line with two casts is told both (a model
 * tester's Rust series, round 497). Returns the number of casts, 0 when the
 * line cannot be rewritten. */
static int aetherRewriteCasts(const char *source, const char *firstAs, char *out, size_t n) {
    const char *lineStart = firstAs;
    while (lineStart > source && lineStart[-1] != '\n') lineStart--;
    const char *from = aetherOperandStart(lineStart, firstAs);
    if (!from) return 0;
    const char *to = from;
    int depth = 0;
    for (; *to && *to != '\n'; to++) {
        if (*to == '"') {
            for (to++; *to && *to != '"' && *to != '\n'; to++) if (*to == '\\' && to[1]) to++;
            if (*to != '"') return 0;
            continue;
        }
        if (*to == '(' || *to == '[') depth++;
        else if (*to == ')' || *to == ']') { if (--depth < 0) break; }
        else if (depth == 0 && (*to == ';' || *to == '{' || *to == ',')) break;
    }
    char span[200];
    if (to - from >= (long)sizeof(span) || !aetherCopyLessRustCalls(from, to, span, sizeof(span))) return 0;
    size_t ol = 0;
    int casts = 0;
    for (const char *c = span; *c;) {
        if (*c == '"') {
            const char *q = c + 1;
            while (*q && *q != '"') q += (*q == '\\' && q[1]) ? 2 : 1;
            if (*q) q++;
            if (ol + (size_t)(q - c) + 1 > n) return 0;
            while (c < q) out[ol++] = *c++;
            continue;
        }
        if (c > span && (c[-1] == ' ' || c[-1] == '\t') && c[0] == 'a' && c[1] == 's' &&
            (c[2] == ' ' || c[2] == '\t')) {
            const char *w = c + 2;
            while (*w == ' ' || *w == '\t') w++;
            const char *we = w;
            while (isalnum((unsigned char)*we) || *we == '_') we++;
            const char *call = aetherCastCall(w, (int)(we - w));
            if (!call) return 0;
            while (ol > 0 && (out[ol - 1] == ' ' || out[ol - 1] == '\t')) ol--;
            out[ol] = '\0';
            const char *os = aetherOperandStart(out, out + ol);
            if (!os) return 0;
            size_t at = (size_t)(os - out), cl = strlen(call);
            if (ol + cl + 3 > n) return 0;
            memmove(out + at + cl + 1, out + at, ol - at);
            memcpy(out + at, call, cl);
            out[at + cl] = '(';
            ol += cl + 1;
            out[ol++] = ')';
            casts++;
            c = we;
            continue;
        }
        if (ol + 2 > n) return 0;
        out[ol++] = *c++;
    }
    while (ol > 0 && (out[ol - 1] == ' ' || out[ol - 1] == '\t')) ol--;
    out[ol] = '\0';
    aetherCanonLengthCalls(out, n);
    return casts;
}

/* Ruby's method chain on a name, `counts.values.sum`, as Aether's calls,
 * `sum(values(counts))`: the `puts` hint carried the chain as written, and
 * the model took two more steps, each told one method (a walk-ahead of a
 * model tester's round 557). False when the text is not such a chain or a
 * method has no builtin here. */
bool aetherRubyChainCalls(const char *v, int len, char *out, size_t n, bool *isList) {
    static const char *const kMap[][2] = {
        {"values", "values"}, {"keys", "keys"},     {"sum", "sum"},       {"size", "length"},
        {"length", "length"}, {"count", "length"},  {"sort", "sorted"},   {"upcase", "upper"},
        {"downcase", "lower"}, {"reverse", "reversed"},
    };
    const char *e = v + len, *c = v;
    while (c < e && (isalnum((unsigned char)*c) || *c == '_')) c++;
    if (c == v || c >= e || *c != '.' || isdigit((unsigned char)*v)) return false;
    char cur[200], next[200];
    int w = snprintf(cur, sizeof(cur), "%.*s", (int)(c - v), v);
    if (w < 0 || (size_t)w >= sizeof(cur)) return false;
    while (c < e) {
        if (*c != '.') return false;
        const char *m = ++c;
        while (c < e && (isalnum((unsigned char)*c) || *c == '_')) c++;
        const char *call = NULL;
        for (size_t i = 0; c > m && !call && i < sizeof(kMap) / sizeof(kMap[0]); i++)
            if (strlen(kMap[i][0]) == (size_t)(c - m) && strncmp(kMap[i][0], m, (size_t)(c - m)) == 0)
                call = kMap[i][1];
        if (!call) return false;
        if (isList)
            *isList = strcmp(call, "values") == 0 || strcmp(call, "keys") == 0 ||
                      strcmp(call, "sorted") == 0 || strcmp(call, "reversed") == 0;
        w = snprintf(next, sizeof(next), "%s(%s)", call, cur);
        if (w < 0 || (size_t)w >= sizeof(next)) return false;
        memcpy(cur, next, (size_t)w + 1);
    }
    if (strlen(cur) + 1 > n) return false;
    memcpy(out, cur, strlen(cur) + 1);
    return true;
}

/* `puts ARG` at `arg`, as Aether's call: `"#{w}: #{c}"` -> `println(w, ": ", c);`. */
static bool aetherPutsCall(const char *arg, char *hint, size_t n) {
    if (!arg) return false;
    const char *e = arg;
    while (*e && *e != '\n' && *e != ';' && *e != '}') {
        if (*e == '"') { for (e++; *e && *e != '"' && *e != '\n'; e++) if (*e == '\\' && e[1]) e++; if (*e != '"') return false; }
        e++;
    }
    while (e > arg && (e[-1] == ' ' || e[-1] == '\t')) e--;
    if (e - arg <= 0 || e - arg > 160) return false;
    char args[240];
    size_t k = 0;
    bool list = false;
    if (arg[0] == '"' && e[-1] == '"' && e - arg >= 2) {
        const char *s = arg + 1, *end = e - 1;
        while (s < end) {
            const char *h = s;
            while (h < end && !(h[0] == '#' && h + 1 < end && h[1] == '{')) { if (*h == '\\' && h + 1 < end) h++; h++; }
            if (h > s) {
                int w = snprintf(args + k, sizeof(args) - k, "%s\"%.*s\"", k ? ", " : "", (int)(h - s), s);
                if (w < 0 || (size_t)w >= sizeof(args) - k) return false;
                k += (size_t)w;
            }
            if (h >= end) break;
            const char *v = h + 2, *ve = v;
            while (ve < end && *ve != '}') ve++;
            if (ve >= end || ve == v) return false;
            char chain[200];
            int w = aetherRubyChainCalls(v, (int)(ve - v), chain, sizeof(chain), NULL)
                        ? snprintf(args + k, sizeof(args) - k, "%s%s", k ? ", " : "", chain)
                        : snprintf(args + k, sizeof(args) - k, "%s%.*s", k ? ", " : "", (int)(ve - v), v);
            if (w < 0 || (size_t)w >= sizeof(args) - k) return false;
            k += (size_t)w;
            s = ve + 1;
        }
        if (!k) snprintf(args, sizeof(args), "\"\"");
    } else if (!aetherRubyChainCalls(arg, (int)(e - arg), args, sizeof(args), &list)) {
        snprintf(args, sizeof(args), "%.*s", (int)(e - arg), arg);
    } else if (list) {
        /* `puts words.sort` prints each item on its own line; `println` of a
         * list is TYPE-001. */
        snprintf(hint, n, "print a line with `println(...)` inside `fx { ... }`, one per item of a list: "
                          "`loop x in %s { fx { println(x); } }`.", args);
        return true;
    }
    /* Already inside `fx { ... }` on this line: the call alone. */
    bool inFx = false;
    for (const char *c = arg; !inFx && c > arg - 200 && c[-1] && c[-1] != '\n'; c--)
        if (c[-1] == 'f' && c[0] == 'x' && (c[1] == ' ' || c[1] == '{')) inFx = true;
    if (inFx)
        snprintf(hint, n, "print a line with `println(...)`: `println(%s);`.", args);
    else
        snprintf(hint, n, "print a line with `println(...)` inside `fx { ... }`: `fx { println(%s); }`.", args);
    return true;
}

/* `a, b = e.split(":")` or `let (a, b) = e.split(":")`, the value at `rhs`:
 * a split gives a list, read by position. `names` is "a, b". */
bool aetherSplitPartsHint(const char *rhs, const char *names, char *hint, size_t n) {
    if (!rhs || !names) return false;
    while (*rhs == ' ' || *rhs == '\t') rhs++;
    const char *e = rhs;
    int depth = 0;
    for (; *e && *e != '\n'; e++) {
        if (*e == '"') { for (e++; *e && *e != '"' && *e != '\n'; e++) if (*e == '\\' && e[1]) e++; if (*e != '"') return false; continue; }
        if (*e == '(' || *e == '[') depth++;
        else if (*e == ')' || *e == ']') depth--;
        else if (*e == ';' && depth == 0) break;
    }
    while (e > rhs && (e[-1] == ' ' || e[-1] == '\t')) e--;
    if (e - rhs <= 0 || e - rhs > 120 || depth != 0) return false;
    bool isSplit = false;
    for (const char *c = rhs; c + 5 <= e; c++)
        if (strncmp(c, "split", 5) == 0 && (c == rhs || !(isalnum((unsigned char)c[-1]) || c[-1] == '_')) &&
            (c[5] == '(' || c[5] == ' ')) isSplit = true;
    if (!isSplit) return false;
    char reads[320];
    size_t k = 0;
    int idx = 0;
    reads[0] = '\0';
    for (const char *s = names; *s && idx < 6;) {
        while (*s == ' ' || *s == ',') s++;
        const char *ne = s;
        while (isalnum((unsigned char)*ne) || *ne == '_') ne++;
        if (ne == s) break;
        int w = snprintf(reads + k, sizeof(reads) - k, " let %.*s: Text = parts[%d];", (int)(ne - s), s, idx++);
        if (w < 0 || (size_t)w >= sizeof(reads) - k) return false;
        k += (size_t)w;
        s = ne;
    }
    if (idx < 2) return false;
    snprintf(hint, n, "a split gives a list, not a tuple: read it by position, `let parts: Text[] = %.*s;%s`.",
             (int)(e - rhs), rhs, reads);
    return true;
}

/* The statement's own name, `counts` in `counts = Hash.new(0)` or `let
 * counts = ...`, from the start of the line holding `at`; `dflt` if none. */
static void aetherStatementName(AetherParser *p, const char *at, char *name, size_t n, const char *dflt) {
    const char *ls = at;
    while (ls > p->lexer.source && ls[-1] != '\n' && ls[-1] != ';' && ls[-1] != '{' && ls[-1] != '}') ls--;
    while (*ls == ' ' || *ls == '\t') ls++;
    if (strncmp(ls, "let", 3) == 0 && (ls[3] == ' ' || ls[3] == '\t')) {
        ls += 3;
        while (*ls == ' ' || *ls == '\t') ls++;
    }
    const char *e = ls;
    while (isalnum((unsigned char)*e) || *e == '_') e++;
    const char *after = e;
    while (*after == ' ' || *after == '\t') after++;
    if (e > ls && e - ls < 40 && !isdigit((unsigned char)*ls) && (*after == '=' || *after == ':') && after[1] != '=')
        snprintf(name, n, "%.*s", (int)(e - ls), ls);
    else
        snprintf(name, n, "%s", dflt);
}

/* `|a|` or `|a, b|` on this line after `from`. */
static bool aetherRubyParams(const char *from, char *a, size_t an, char *b, size_t bn) {
    a[0] = b[0] = '\0';
    const char *s = from;
    while (*s && *s != '\n' && *s != '|') s++;
    if (*s != '|') return false;
    s++;
    while (*s == ' ') s++;
    const char *e = s;
    while (isalnum((unsigned char)*e) || *e == '_') e++;
    if (e == s || (size_t)(e - s) >= an) return false;
    snprintf(a, an, "%.*s", (int)(e - s), s);
    while (*e == ' ') e++;
    if (*e == ',') {
        const char *m = e + 1;
        while (*m == ' ') m++;
        const char *me = m;
        while (isalnum((unsigned char)*me) || *me == '_') me++;
        if (me == m || (size_t)(me - m) >= bn) return false;
        snprintf(b, bn, "%.*s", (int)(me - m), m);
        e = me;
        while (*e == ' ') e++;
    }
    return *e == '|';
}

/* The last `fn`, `type` or `mod` block that closes before `at`: its opening
 * and closing lines, as the stray-`}` hint finds them. */
static bool aetherLastDeclAbove(const char *src, const char *at, int *openLine, int *closeLine) {
    int line = 1, depth = 0, openAt = 0;
    bool declOpen = false;
    *openLine = *closeLine = 0;
    const char *lineStart = src;
    for (const char *c = src; c && *c && c < at; c++) {
        if (*c == '\n') { line++; lineStart = c + 1; continue; }
        if (c[0] == '/' && c[1] == '/') { while (c[1] && c[1] != '\n') c++; continue; }
        if (*c == '"') {
            for (c++; *c && *c != '"' && *c != '\n'; c++) if (*c == '\\' && c[1]) c++;
            if (!*c) break;
            if (*c == '\n') { line++; lineStart = c + 1; }
            continue;
        }
        if (*c == '{' && depth++ == 0) {
            const char *w = lineStart;
            while (*w == ' ' || *w == '\t') w++;
            declOpen = strncmp(w, "fn ", 3) == 0 || strncmp(w, "type ", 5) == 0 || strncmp(w, "mod ", 4) == 0 ||
                       strncmp(w, "export ", 7) == 0;
            openAt = line;
        } else if (*c == '}' && depth > 0 && --depth == 0 && declOpen) {
            *openLine = openAt;
            *closeLine = line;
        }
    }
    return depth == 0 && *closeLine > 0;
}

static bool aetherRubyJuxtaposed(AetherParser *p) {
    if (!p->prevStart || p->prevLength <= 0 || !p->current.start) return false;
    const char *cur = p->current.start;
    int curLen = (int)p->current.length;
    char hint[400];
    /* `totals.sort_by { |name, total| [-total, name] }`: a brace block,
     * "missing operator or `=` between `sort_by` and `{`?" (a model tester's
     * round 548, the line left outside `main` by a `}` that closed it). */
    if (p->current.type == REA_TOKEN_LEFT_BRACE && p->current.line == p->prevLine &&
        (isalpha((unsigned char)p->prevStart[0]) || p->prevStart[0] == '_') && p->prevStart > p->lexer.source &&
        p->prevStart[-1] == '.') {
        const char *bar = cur + 1;
        while (*bar == ' ' || *bar == '\t') bar++;
        if (*bar != '|') return false;
        char a[40], b[40], recv[96];
        if (!aetherRubyParams(cur + 1, a, sizeof(a), b, sizeof(b))) snprintf(a, sizeof(a), "x");
        recv[0] = '\0';
        const char *re = p->prevStart - 1, *rs = re;
        int depth = 0;
        while (rs > p->lexer.source) {
            char c = rs[-1];
            if (c == '\n') break;
            if (c == ')' || c == ']') depth++;
            else if (c == '(' || c == '[') { if (depth == 0) break; depth--; }
            else if (depth == 0 && !(isalnum((unsigned char)c) || c == '_' || c == '.')) break;
            rs--;
        }
        if (re - rs > 0 && re - rs < (long)sizeof(recv)) snprintf(recv, sizeof(recv), "%.*s", (int)(re - rs), rs);
        else snprintf(recv, sizeof(recv), "xs");
        int ol = 0, cl = 0;
        const char *ls = p->prevStart;
        while (ls > p->lexer.source && ls[-1] != '\n') ls--;
        bool indented = *ls == ' ' || *ls == '\t';
        if (p->functionDepth == 0 && indented && aetherLastDeclAbove(p->lexer.source, ls, &ol, &cl))
            snprintf(hint, sizeof(hint), "this line is outside any function: the declaration at line %d closes at "
                     "line %d, so a `}` above closes it too soon. Inside it, there are no closures: write "
                     "`loop %s in %s { ... }`.", ol, cl, a, recv);
        else
            snprintf(hint, sizeof(hint), "there are no closures: write `loop %s in %s { ... }`, its block closed "
                     "with `}`.", a, recv);
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", "a `{ |...| }` block is not Aether syntax.", hint);
        p->hadError = true;
        return true;
    }
    /* `Hash.new(0)`, `Array.new`, `Point.new(1, 2)`. */
    if (p->prevLength == 1 && p->prevStart[0] == '.' && curLen == 3 && strncmp(cur, "new", 3) == 0) {
        const char *ce = p->prevStart, *cs = ce;
        while (cs > p->lexer.source && (isalnum((unsigned char)cs[-1]) || cs[-1] == '_')) cs--;
        int cl = (int)(ce - cs);
        if (cl <= 0 || cl >= 40 || !isupper((unsigned char)cs[0])) return false;
        char cls[40], name[48], detail[96];
        snprintf(cls, sizeof(cls), "%.*s", cl, cs);
        snprintf(detail, sizeof(detail), "`%s.new` is not Aether syntax.", cls);
        if (!strcmp(cls, "Hash") || !strcmp(cls, "HashMap") || !strcmp(cls, "Dictionary") || !strcmp(cls, "Map")) {
            aetherStatementName(p, cs, name, sizeof(name), "counts");
            snprintf(hint, sizeof(hint), "a map is `let %s: Map[Text, Int] = {};`, its types written; a missing key "
                     "has no default, so count with `%s[k] = get(%s, k, 0) + 1;`.", name, name, name);
        } else if (!strcmp(cls, "Array") || !strcmp(cls, "List") || !strcmp(cls, "Set")) {
            aetherStatementName(p, cs, name, sizeof(name), "xs");
            snprintf(hint, sizeof(hint), "a list is `let %s: Int[] = [];`, its item type written.", name);
        } else {
            snprintf(hint, sizeof(hint), "a record is made with `new %s { field: value, ... }`, each field named.", cls);
        }
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
        p->hadError = true;
        return true;
    }
    /* `3.times do |i|`: a number's method. */
    if (p->prevStart && isdigit((unsigned char)p->prevStart[0]) && p->current.type == REA_TOKEN_DOT) {
        const char *m = cur + 1;
        if (strncmp(m, "times", 5) != 0 || isalnum((unsigned char)m[5]) || m[5] == '_') return false;
        char a[40], b[40], detail[96];
        if (!aetherRubyParams(m + 5, a, sizeof(a), b, sizeof(b))) snprintf(a, sizeof(a), "i");
        snprintf(detail, sizeof(detail), "`%.*s.times` is not Aether syntax.", p->prevLength < 20 ? p->prevLength : 20,
                 p->prevStart);
        snprintf(hint, sizeof(hint), "write `loop %s in 0..%.*s { ... }`, its block closed with `}`.", a,
                 p->prevLength < 20 ? p->prevLength : 20, p->prevStart);
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
        p->hadError = true;
        return true;
    }
    /* `lines.each do |line|`: the loop in the block's own names. */
    if (curLen == 2 && strncmp(cur, "do", 2) == 0 && p->current.line == p->prevLine &&
        (isalpha((unsigned char)p->prevStart[0]) || p->prevStart[0] == '_')) {
        char meth[40], a[40], b[40], recv[96];
        if (p->prevLength >= (int)sizeof(meth)) return false;
        snprintf(meth, sizeof(meth), "%.*s", p->prevLength, p->prevStart);
        bool hasParams = aetherRubyParams(cur + 2, a, sizeof(a), b, sizeof(b));
        recv[0] = '\0';
        const char *dot = p->prevStart;
        if (dot > p->lexer.source && dot[-1] == '.') {
            const char *re = dot - 1, *rs = re;
            int depth = 0;
            while (rs > p->lexer.source) {
                char c = rs[-1];
                if (c == '\n') break;
                if (c == ')' || c == ']') depth++;
                else if (c == '(' || c == '[') { if (depth == 0) break; depth--; }
                else if (c == '"' && depth > 0) { rs--; while (rs > p->lexer.source && rs[-1] != '"' && rs[-1] != '\n') rs--; }
                else if (depth == 0 && !(isalnum((unsigned char)c) || c == '_' || c == '.')) break;
                rs--;
            }
            if (re - rs > 0 && re - rs < (long)sizeof(recv)) snprintf(recv, sizeof(recv), "%.*s", (int)(re - rs), rs);
        }
        if (!recv[0]) snprintf(recv, sizeof(recv), "xs");
        if (!hasParams) snprintf(a, sizeof(a), "x");
        /* The receiver's own type: `top = all[...]` with no `let` is named
         * first, and a list of records is read by its fields (the walk-ahead
         * told `top.each do |w, c|` "for a map" when `top` had no `let`). */
        bool plain = recv[0] && !isdigit((unsigned char)recv[0]);
        for (const char *c = recv; plain && *c; c++)
            if (!isalnum((unsigned char)*c) && *c != '_') plain = false;
        const char *rt = plain ? bindingTableGet(p->bindings, recv, strlen(recv)) : NULL;
        if (plain && !rt && !aetherAstIsTopLevelUserFunction(recv)) {
            char undecl[640], det[96];
            if (aetherUndeclaredAssignHint(p, recv, p->current.line, undecl, sizeof(undecl))) {
                snprintf(det, sizeof(det), "identifier '%s' not in scope.", recv);
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "scope", det, undecl);
                p->hadError = true;
                return true;
            }
        }
        char recHint[320];
        if (rt && b[0] && aetherTypeNameIsArray(rt) && !strcmp(meth, "each") &&
            aetherRecordLoopHint(rt, recv, a, (int)strlen(a), b, recHint, sizeof(recHint))) {
            size_t rl = strlen(recHint);
            if (rl && recHint[rl - 1] == '.') recHint[rl - 1] = '\0';
            snprintf(hint, sizeof(hint), "%s, its block closed with `}`.", recHint);
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", "a `do |...|` block is not Aether syntax.", hint);
            p->hadError = true;
            return true;
        }
        /* `["b a", "a c a"].each do |line|` was told `loop line in ["b a", ...]`,
         * which is TYPE-001 in turn (a model tester's round 552). */
        if (recv[0] == '[' && strcmp(meth, "each") == 0) {
            char lty[48];
            aetherListTypeFromItems(p, recv, lty, sizeof(lty));
            if (lty[0])
                snprintf(hint, sizeof(hint), "bind the list to a typed `let` first, `let items: %s = %s;`, then write "
                         "`loop %s in items { ... }`, its block closed with `}`.", lty, recv, a);
            else
                snprintf(hint, sizeof(hint), "bind the list to a typed `let` first, `let items: Int[] = %s;` with its "
                         "item type, then write `loop %s in items { ... }`, its block closed with `}`.", recv, a);
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", "a `do |...|` block is not Aether syntax.", hint);
            p->hadError = true;
            return true;
        }
        if (!strcmp(meth, "each_with_index") && b[0])
            snprintf(hint, sizeof(hint), "write `loop %s in 0..length(%s) { let %s = %s[%s]; ... }`, its block closed "
                     "with `}`.", b, recv, a, recv, b);
        else if ((!strcmp(meth, "each") || !strcmp(meth, "each_pair")) && b[0] && (!rt || aetherTypeNameIsMap(rt)))
            snprintf(hint, sizeof(hint), "%sloop over the keys: `loop %s in %s { let %s = %s[%s]; ... }`, its "
                     "block closed with `}`.", rt ? "" : "for a map, ", a, recv, b, recv, a);
        else if (!strcmp(meth, "times"))
            snprintf(hint, sizeof(hint), "write `loop %s in 0..%s { ... }`, its block closed with `}`.", a, recv);
        else if (!strcmp(meth, "each"))
            snprintf(hint, sizeof(hint), "write `loop %s in %s { ... }`, its block closed with `}`.", a, recv);
        else
            snprintf(hint, sizeof(hint), "there are no closures: write `loop %s in %s { ... }`, its block closed "
                     "with `}`.", a, recv);
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", "a `do |...|` block is not Aether syntax.", hint);
        p->hadError = true;
        return true;
    }
    return false;
}

bool aetherTailRejectJuxtaposed(AetherParser *p) {
    /* After an earlier error the parser resyncs mid-expression, and the
     * tokens it skips to (`size` `(` after a SCOPE-001 on `xs.size()`) are
     * not a juxtaposition the author wrote: report nothing more. */
    if (aetherExperiment()->tail != AETHER_TAIL_REJECT || p->forwardScan || p->hadError)
        return false;
    if (aetherReportDoubleColon(p)) return true;
    if (aetherReportArrowField(p)) return true;
    if (p->current.line == p->prevLine &&
        (isAetherKeyword(&p->current, "in") ||
         (p->prevLength == 2 && p->prevStart && strncmp(p->prevStart, "in", 2) == 0))) {
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", "`in` tests a map's keys only.",
                                     "for a list or a Text write `contains(xs, v)`.");
        p->hadError = true;
        return true;
    }
    if (p->current.line == p->prevLine && p->prevStart && p->prevLength == 8 &&
        strncmp(p->prevStart, "#include", 8) == 0) {
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", "`#include` is not Aether syntax.",
                                     "imports are written `use \"module_name\";`.");
        p->hadError = true;
        return true;
    }
    /* `5L`, `2.5f`, `0b11`, `1,000`: a number in another language's form. */
    if (p->current.line == p->prevLine && p->prevStart && p->prevLength > 0 && p->current.start &&
        isdigit((unsigned char)p->prevStart[0])) {
        const char *hint = NULL;
        if (p->current.start == p->prevStart + p->prevLength && p->current.type == REA_TOKEN_IDENTIFIER)
            hint = p->prevLength == 1 && p->prevStart[0] == '0' && strchr("bBoO", *p->current.start)
                       ? "write the number in decimal, or in hexadecimal as `0xFF`."
                       : "a number has no letter at its end: `5` is an Int and `5.0` is a Real.";
        else if (p->current.type == REA_TOKEN_COMMA && isdigit((unsigned char)p->current.start[1]))
            hint = "group a number's digits with `_`: `1_000`.";
        if (hint) {
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", "this number is not written the Aether way.", hint);
            p->hadError = true;
            return true;
        }
    }
    /* `(double) total / n`, `(int) r`: C's and Java's cast, "missing operator
     * or `=` between `)` and `total`?" until now (a model tester's Java
     * series, checked ahead of round 503). */
    if (p->current.line == p->prevLine && p->prevStart && p->prevLength == 1 && *p->prevStart == ')' &&
        p->current.start && (p->current.type == REA_TOKEN_IDENTIFIER || p->current.type == REA_TOKEN_NUMBER ||
                             p->current.type == REA_TOKEN_LEFT_PAREN)) {
        const char *src0 = p->lexer.source, *we = p->prevStart;
        while (we > src0 && (we[-1] == ' ' || we[-1] == '\t')) we--;
        const char *wb = we;
        while (wb > src0 && (isalnum((unsigned char)wb[-1]) || wb[-1] == '_')) wb--;
        const char *open = wb;
        while (open > src0 && (open[-1] == ' ' || open[-1] == '\t')) open--;
        const char *ty = we > wb && open > src0 && open[-1] == '(' ? aetherForeignTypeWord(wb, (int)(we - wb)) : NULL;
        const char *call = ty && strcmp(ty, "Int") == 0 ? "int" : ty && strcmp(ty, "Real") == 0 ? "real"
                         : ty && strcmp(ty, "Bool") == 0 ? "bool" : NULL;
        if (call) {
            const char *s = p->current.start, *e = aetherOperandEndFwd(s);
            bool ok = e != NULL;
            char detail[80], hint[200];
            snprintf(detail, sizeof(detail), "Aether has no `(%.*s)` cast.", (int)(we - wb), wb);
            if (ok && e > s && e - s < 80) {
                char operand[96];
                /* `(double) (a + b)`: one pair of parentheses, `real(a + b)` */
                if (*s == '(' && e[-1] == ')' && aetherOperandEndFwd(s) == e) {
                    int depth = 0;
                    const char *m = s;
                    for (; m < e; m++) {
                        if (*m == '(') depth++;
                        else if (*m == ')' && --depth == 0) break;
                    }
                    if (m == e - 1) { s++; e--; }
                }
                aetherCopyLessRustCalls(s, e, operand, sizeof(operand));
                aetherCanonLengthCalls(operand, sizeof(operand));
                snprintf(hint, sizeof(hint), "convert with a call: `%s(%s)`.", call, operand);
            } else {
                snprintf(hint, sizeof(hint), "convert with a call around the value: `%s(...)`.", call);
            }
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
            p->hadError = true;
            return true;
        }
    }
    /* `let a, b = pair();`: Go's and Python's way to take a tuple apart. */
    if (p->current.line == p->prevLine && p->prevStart && p->current.type == REA_TOKEN_COMMA &&
        (isalpha((unsigned char)p->prevStart[0]) || p->prevStart[0] == '_')) {
        const char *c = p->prevStart;
        int blanks = 0;
        while (blanks < 40 && (c[-1] == ' ' || c[-1] == '\t')) c--, blanks++;
        if (blanks > 0 && strncmp(c - 3, "let", 3) == 0) {
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", "a `let` with several names takes parentheses.",
                                         "to take a tuple apart, write `let (a, b) = f();`.");
            p->hadError = true;
            return true;
        }
        /* `n, err := f(x)` (Go) and `a, b = f()` (Python), with no `let`:
         * "missing operator or `=` between `n` and `,`" until now (a model
         * tester's Go series, checked ahead of round 461). */
        if (p->prevLength < 40 && p->stmtStartAt == p->prevStart) {
            char names[160];
            int used = snprintf(names, sizeof(names), "%.*s", p->prevLength, p->prevStart);
            bool found = false, goForm = false;
            int at = 1;
            for (int k = 0; k < 6; k++, at += 2) {
                ReaToken name = aetherPeekTokenAt(p, at);
                if (name.type != REA_TOKEN_IDENTIFIER || name.line != p->current.line || name.length >= 40) break;
                if (used >= 0 && used < (int)sizeof(names))
                    used += snprintf(names + used, sizeof(names) - (size_t)used, ", %.*s", (int)name.length, name.start);
                ReaToken after = aetherPeekTokenAt(p, at + 1);
                if (after.type == REA_TOKEN_COMMA) continue;
                if (after.type == REA_TOKEN_EQUAL) found = true;
                else if (after.type == REA_TOKEN_COLON && after.start && after.start[1] == '=') found = goForm = true;
                break;
            }
            if (found && used > 0 && used < (int)sizeof(names)) {
                char detail[200], hint[480];
                snprintf(detail, sizeof(detail), "`%s %s` is not Aether syntax.", names, goForm ? ":=" : "=");
                snprintf(hint, sizeof(hint), "to take a tuple apart, write `let (%s) = ...;`.", names);
                /* Ruby's and Python's `name, score = e.split(":")`: a list, not
                 * a tuple, so the tuple form failed in turn (a walk-ahead of a
                 * model tester's habits, Ruby's). */
                ReaToken eqTok = aetherPeekTokenAt(p, at + 1);
                if (eqTok.start) {
                    const char *rhs = eqTok.start + (goForm ? 2 : 1);
                    aetherSplitPartsHint(rhs, names, hint, sizeof(hint));
                }
                reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
                p->hadError = true;
                return true;
            }
        }
    }
    /* `let x = 1, y = 2;`: C's and JavaScript's several names in one
     * declaration ("missing operator or `=` between `1` and `,`" until now). */
    if (p->current.line == p->prevLine && p->prevStart && p->current.type == REA_TOKEN_COMMA) {
        ReaToken name = aetherPeekTokenAt(p, 1);
        if (name.type == REA_TOKEN_IDENTIFIER && name.line == p->current.line && name.length < 40 &&
            aetherPeekTokenAt(p, 2).type == REA_TOKEN_EQUAL) {
            const char *c = p->prevStart;
            while (c > p->lexer.source && c[-1] != '\n' && c[-1] != ';' && c[-1] != '{' && c[-1] != '}') c--;
            while (*c == ' ' || *c == '\t') c++;
            if (strncmp(c, "let", 3) == 0 && (c[3] == ' ' || c[3] == '\t')) {
                char hint[160];
                snprintf(hint, sizeof(hint), "end this one with `;` and write `let %.*s = ...;` for the next.",
                         (int)name.length, name.start);
                reportAetherAstErrorWithCode(p->current.line, "SYN-001", "one `let` declares one name.", hint);
                p->hadError = true;
                return true;
            }
        }
    }
    /* A word of another language before a value: `assert n > 2;`, `lambda a: ...`. */
    if (p->current.line == p->prevLine && p->prevStart && p->prevLength > 0 &&
        (p->current.type == REA_TOKEN_IDENTIFIER || p->current.type == REA_TOKEN_NUMBER ||
         p->current.type == REA_TOKEN_STRING)) {
        static const struct { const char *word; const char *hint; } kWords[] = {
            {"assert", "check a function's values with `@pre` above it, or write `if !(...) { ... }`."},
            {"lambda", "Aether has no function values: write a `fn` and call it by its name."},
            {"spawn", "work at the same time is written `par { a(); b(); }`."},
            {"await", "work at the same time is written `par { a(); b(); }`, which waits for all of it."},
            {"with", "read a whole file with `read_file(path)`, and write one with `write_file(path, text)`."},
            {"echo", "print with `println(...)` inside `fx { ... }`."},
            /* Ruby's `puts x` (a walk-ahead of a model tester's habits, Ruby's). */
            {"puts", "print a line with `println(...)` inside `fx { ... }`: `puts x` is `println(x);`."},
            {"println", "a call has parentheses: `println(n)`."},
            {"print", "a call has parentheses: `print(n)`."},
        };
        char word[16] = "";
        if (p->prevLength < (int)sizeof(word)) snprintf(word, sizeof(word), "%.*s", p->prevLength, p->prevStart);
        const char *surface = aetherAstAliasSurfaceAtLine(p->prevLine, word);
        /* Ruby's `puts "#{name}: #{total}"`: the line's own call, each value
         * its own argument (a walk-ahead of a model tester's habits, Ruby's). */
        char putsHint[400];
        if (strcmp(word, "puts") == 0 && aetherPutsCall(p->current.start, putsHint, sizeof(putsHint))) {
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", "'puts' is not Aether syntax.", putsHint);
            p->hadError = true;
            return true;
        }
        for (size_t i = 0; *word && i < sizeof(kWords) / sizeof(kWords[0]); i++) {
            if (strcmp(surface ? surface : word, kWords[i].word) != 0) continue;
            char detail[80];
            snprintf(detail, sizeof(detail), i < 7 ? "'%s' is not Aether syntax." : "'%s' is called without parentheses.",
                     kWords[i].word);
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, kWords[i].hint);
            p->hadError = true;
            return true;
        }
    }
    /* `let t: Text = match n { ... };` or `switch`. */
    if (p->current.line == p->prevLine && p->prevStart &&
        (p->current.type == REA_TOKEN_IDENTIFIER || p->current.type == REA_TOKEN_NUMBER ||
         p->current.type == REA_TOKEN_STRING) &&
        ((p->prevLength == 5 && strncmp(p->prevStart, "match", 5) == 0) ||
         (p->prevLength == 6 && strncmp(p->prevStart, "switch", 6) == 0))) {
        char detail[80];
        snprintf(detail, sizeof(detail), "'%.*s' is not Aether syntax.", p->prevLength, p->prevStart);
        char hint[320];
        snprintf(hint, sizeof(hint), "pick a value with `if c { a } else if d { b } else { e }`.");
        /* Rust's `let s: i32 = match parts[1].parse::<i32>() { Ok(v) => v,
         * Err(_) => continue };`: Aether's own way to check a number (a model
         * tester's Rust series, checked ahead of round 489). */
        const char *ce = p->current.start, *pe = NULL, *brace = NULL;
        for (const char *c = ce; c && *c && *c != '\n' && c - ce < 120; c++) {
            if (!pe && strncmp(c, ".parse", 6) == 0) pe = c;
            if (*c == '{') { brace = c; break; }
        }
        if (p->prevStart[0] == 'm' && pe && pe > ce && pe - ce < 40) {
            bool real = false;
            for (const char *c = pe; brace && c < brace; c++)
                if (strncmp(c, "f64", 3) == 0 || strncmp(c, "f32", 3) == 0) real = true;
            char nm[48] = "n";
            const char *ls = p->prevStart;
            while (ls > p->lexer.source && ls[-1] != '\n') ls--;
            while (*ls == ' ' || *ls == '\t') ls++;
            if (strncmp(ls, "let ", 4) == 0) {
                ls += 4;
                while (*ls == ' ') ls++;
                if (strncmp(ls, "mut ", 4) == 0) { ls += 4; while (*ls == ' ') ls++; }
                int nl = 0;
                while (nl < 40 && (isalnum((unsigned char)ls[nl]) || ls[nl] == '_')) nl++;
                if (nl > 0 && nl < 40) snprintf(nm, sizeof(nm), "%.*s", nl, ls);
            }
            snprintf(hint, sizeof(hint), "Aether has no `Result` to match on: write `let (%s, ok) = %s(%.*s);`, then "
                     "`if !ok { ... }` for the `Err` arm.", nm, real ? "try_parse_real" : "try_parse_int",
                     (int)(pe - ce), ce);
        }
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
        p->hadError = true;
        return true;
    }
    /* Comments and texts in another language's form. */
    if (p->current.line == p->prevLine && p->prevStart && p->prevLength == 1 && p->current.start) {
        const char *detail = NULL, *hint = NULL;
        if (*p->prevStart == '#' && p->prevLength == 1) {
            detail = "`#` does not start a comment.";
            hint = "write `// ...`.";
        } else if (*p->current.start == '"' && strchr("rRbBuU", *p->prevStart)) {
            detail = "Aether has no letter before a text's quote.";
            hint = "write the text in plain quotes; `\\\\` is one backslash.";
        } else if (*p->current.start == '"' && *p->prevStart == '.') {
            detail = "`.` does not join texts.";
            hint = "join them with `+`.";
        }
        if (detail) {
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
            p->hadError = true;
            return true;
        }
    }
    if (p->current.start && strncmp(p->current.start, "..", 2) == 0 && p->current.line == p->prevLine &&
        p->prevStart && (*p->prevStart == '"' || *p->prevStart == '\'')) {
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", "`..` does not join texts.",
                                     "join them with `+`.");
        p->hadError = true;
        return true;
    }
    if (p->current.start && (strncmp(p->current.start, "++", 2) == 0 || strncmp(p->current.start, "--", 2) == 0) &&
        p->current.line == p->prevLine && p->prevLength > 0 && p->prevLength < 50 && p->prevStart &&
        (isalpha((unsigned char)p->prevStart[0]) || p->prevStart[0] == '_' || p->prevStart[0] == ']') &&
        (p->current.start[2] == ';' || p->current.start[2] == ' ' || p->current.start[2] == '\n' ||
         p->current.start[2] == '\r' || p->current.start[2] == '}' || p->current.start[2] == '\0')) {
        /* `counts[i]++` and `p.score++` drew "missing operator" and `score += 1;`:
         * the whole target, from the statement's start (a model tester's Java
         * series, checked ahead of round 512). */
        const char *t0 = p->prevStart, *t1 = p->prevStart + p->prevLength;
        const char *src = p->lexer.source;
        const char *q = t0;
        while (src && q > src && !strchr("\n;{}", q[-1])) q--;
        while (q < t0 && (*q == ' ' || *q == '\t')) q++;
        bool chain = q < t0 && t1 - q < 50 && (isalpha((unsigned char)*q) || *q == '_');
        for (const char *c = q; chain && c < t1; c++)
            if (!(isalnum((unsigned char)*c) || strchr("_.[] +-*'()\",", *c))) chain = false;
        if (chain) t0 = q;
        if (!(isalpha((unsigned char)*t0) || *t0 == '_')) goto notIncrement;
        char detail[120], hint[120];
        snprintf(detail, sizeof(detail), "`%.2s` is not Aether syntax.", p->current.start);
        snprintf(hint, sizeof(hint), "write `%.*s %c= 1;`.", (int)(t1 - t0), t0, p->current.start[0]);
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
        p->hadError = true;
        return true;
    }
notIncrement:
    if (p->current.type == REA_TOKEN_SEMICOLON || p->current.type == REA_TOKEN_RIGHT_BRACE ||
        p->current.type == REA_TOKEN_EOF || p->current.line != p->prevLine)
        return false;
    /* `word = "b" if n > 9;` is two statements, and the first always ran. */
    if (p->current.type == REA_TOKEN_IF) {
        /* `x = 1 if b else 2;`: Python's value, not a guard. */
        bool hasElse = false;
        for (int i = 1; i < 24 && !hasElse; i++) {
            ReaToken t = aetherPeekTokenAt(p, i);
            if (t.type == REA_TOKEN_EOF || t.type == REA_TOKEN_LEFT_BRACE ||
                t.type == REA_TOKEN_SEMICOLON || t.line != p->current.line) break;
            hasElse = t.type == REA_TOKEN_ELSE;
        }
        /* Ruby's `next if c` (a walk-ahead of a model tester's habits, Ruby's). */
        const char *st = p->stmtStartAt;
        bool isNext = st && strncmp(st, "next", 4) == 0 && !(isalnum((unsigned char)st[4]) || st[4] == '_');
        aetherSemanticReportCoded("SYN-001", "parser", p->current.line > 0 ? p->current.line : 1,
                isNext
                    ? "an `if` after a statement on the same line does not guard it, so the statement always runs: "
                      "`next if c` is written `if c { continue; }`."
                : hasElse
                    ? "an `if` after a statement on the same line does not guard it, so the statement always runs: "
                      "a value picked by a test is written `if c { a } else { b }`."
                    : "an `if` after a statement on the same line does not guard it, so the statement always runs: "
                      "write `if c { ... }` around it.", 0);
    }
    if (aetherCurrentIsStatementWord(p)) return false;
    /* Rust's `total as f64`, "missing operator or `=` between `total` and
     * `as`?" until now (a model tester's Rust series, checked ahead of round
     * 488). */
    if (p->current.start && p->current.length == 2 && strncmp(p->current.start, "as", 2) == 0 &&
        p->prevStart && p->prevLength > 0) {
        ReaToken next = aetherPeekToken(p);
        const char *call = (next.start && next.line == p->current.line)
                               ? aetherCastCall(next.start, (int)next.length) : NULL;
        if (call) {
            const char *lineStart = p->current.start;
            while (lineStart > p->lexer.source && lineStart[-1] != '\n') lineStart--;
            const char *os = aetherOperandStart(lineStart, p->current.start);
            const char *oe = p->current.start;
            while (os && oe > os && (oe[-1] == ' ' || oe[-1] == '\t')) oe--;
            char operand[120], rewritten[220], hint[300];
            int casts = aetherRewriteCasts(p->lexer.source, p->current.start, rewritten, sizeof(rewritten));
            if (casts >= 2)
                snprintf(hint, sizeof(hint), "convert with calls: `%s`.", rewritten);
            else if (os && oe - os < 100 && aetherCopyLessRustCalls(os, oe, operand, sizeof(operand))) {
                aetherCanonLengthCalls(operand, sizeof(operand));
                snprintf(hint, sizeof(hint), "convert with a call: `%s(%s)`.", call, operand);
            }
            else
                snprintf(hint, sizeof(hint), "convert with a call around the value: `%s(...)`.", call);
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", "`as` is not Aether syntax.", hint);
            p->hadError = true;
            return true;
        }
    }
    /* Rust's macros, each "missing operator or `=` between `vec` and `!`?"
     * until now (a model tester's Rust series, round 486). */
    if (p->current.start && p->current.start[0] == '!' && p->current.start[1] != '=' &&
        p->prevStart && p->prevLength > 0 && p->prevLength < 24 &&
        p->prevStart + p->prevLength == p->current.start &&
        (isalpha((unsigned char)p->prevStart[0]) || p->prevStart[0] == '_')) {
        const char *open = p->current.start + 1;
        while (*open == ' ' || *open == '\t') open++;
        if (*open == '(' || *open == '[' || *open == '{') {
            /* The bracketed arguments, on this line; `args[]` holds the
             * top-level commas' pieces. */
            const char *close = NULL;
            const char *argStart[16], *argEnd[16];
            int nargs = 0, depth = 0;
            bool repeat = false;
            for (const char *c = open; *c && *c != '\n' && c - open < 400; c++) {
                if (*c == '"') {
                    for (c++; *c && *c != '"' && *c != '\n'; c++) if (*c == '\\' && c[1]) c++;
                    if (*c != '"') break;
                    continue;
                }
                if (*c == '(' || *c == '[' || *c == '{') {
                    if (++depth == 1) { argStart[0] = c + 1; nargs = 1; }
                } else if (*c == ')' || *c == ']' || *c == '}') {
                    if (--depth == 0) { if (nargs > 0) argEnd[nargs - 1] = c; close = c; break; }
                } else if (depth == 1 && (*c == ',' || *c == ';')) {
                    if (*c == ';') repeat = true;
                    if (nargs >= 16) { nargs = 0; break; }
                    argEnd[nargs - 1] = c;
                    argStart[nargs++] = c + 1;
                }
            }
            if (!close) nargs = 0;
            for (int i = 0; i < nargs; i++) {
                while (argStart[i] < argEnd[i] && (*argStart[i] == ' ' || *argStart[i] == '\t')) argStart[i]++;
                while (argEnd[i] > argStart[i] && (argEnd[i][-1] == ' ' || argEnd[i][-1] == '\t')) argEnd[i]--;
            }
            if (nargs == 1 && argStart[0] == argEnd[0]) nargs = 0;
            char name[24];
            snprintf(name, sizeof(name), "%.*s", p->prevLength, p->prevStart);
            char detail[96], hint[480], items[220];
            snprintf(detail, sizeof(detail), "`%s!` is a Rust macro, and Aether has no macros.", name);
            bool isPrint = strcmp(name, "println") == 0 || strcmp(name, "print") == 0;
            bool isFormat = strcmp(name, "format") == 0;
            if (strcmp(name, "vec") == 0) {
                if (repeat)
                    snprintf(hint, sizeof(hint), "a list is written in brackets alone, `[1, 2, 3]`; for many copies "
                             "of one value, start from `[]` and add each in a `loop` with `xs = xs + [v];`.");
                else if (close && close - open - 1 < 200 &&
                         /* The line's own values, less Rust's `.to_string()`
                          * and the like, which Aether has no use for. */
                         aetherCopyLessRustCalls(open + 1, close, items, sizeof(items))) {
                    snprintf(hint, sizeof(hint), "a list is written in brackets alone: `[%s]`.", items);
                } else
                    snprintf(hint, sizeof(hint), "a list is written in brackets alone: `[1, 2, 3]`.");
            } else if (isPrint || isFormat) {
                /* The format string's texts and the values, interleaved:
                 * `println!("best: {} avg: {}", a, b)` -> `println("best: ",
                 * a, " avg: ", b)`, or with `+` for `format!`. */
                char built[300];
                size_t bl = 0;
                bool ok = nargs >= 1 && *argStart[0] == '"' && argEnd[0] - argStart[0] >= 2 && argEnd[0][-1] == '"';
                int used = 1, pieces = 0;
                const char *sep = isFormat ? " + " : ", ";
                built[0] = '\0';
                if (ok) {
                    const char *s = argStart[0] + 1, *e = argEnd[0] - 1, *seg = s;
                    for (const char *c = s; ok && c <= e; c++) {
                        bool atEnd = c == e;
                        if (!atEnd && *c == '\\' && c + 1 < e) { c++; continue; }
                        if (!atEnd && (*c == '{' || *c == '}') && c + 1 < e && c[1] == *c) { ok = false; break; }
                        if (!atEnd && *c != '{') continue;
                        if (c > seg) {
                            int w = snprintf(built + bl, sizeof(built) - bl, "%s\"%.*s\"", pieces ? sep : "", (int)(c - seg), seg);
                            if (w < 0 || (size_t)w >= sizeof(built) - bl) { ok = false; break; }
                            bl += (size_t)w; pieces++;
                        }
                        if (atEnd) break;
                        const char *rb = c + 1;
                        while (rb < e && *rb != '}' && *rb != '{') rb++;
                        if (rb >= e || *rb != '}') { ok = false; break; }
                        /* `{}`, `{:...}`, `{name}`, `{name:...}`; `{:.2}` on a
                         * value becomes `format_float(v, 2)`. */
                        const char *colon = memchr(c + 1, ':', (size_t)(rb - c - 1));
                        const char *vs, *ve;
                        if (colon == c + 1 || rb == c + 1) {
                            if (used >= nargs) { ok = false; break; }
                            vs = argStart[used]; ve = argEnd[used]; used++;
                        } else {
                            vs = c + 1; ve = colon ? colon : rb;
                        }
                        int prec = -1;
                        if (colon && colon[1] == '.' && isdigit((unsigned char)colon[2]) && colon + 3 == rb)
                            prec = colon[2] - '0';
                        /* `best.unwrap().name` is written `best.name`. */
                        char val[160];
                        if (!aetherCopyLessRustCalls(vs, ve, val, sizeof(val))) { ok = false; break; }
                        aetherCanonLengthCalls(val, sizeof(val));
                        int w = prec >= 0
                            ? snprintf(built + bl, sizeof(built) - bl, "%sformat_float(%s, %d)", pieces ? sep : "", val, prec)
                            : snprintf(built + bl, sizeof(built) - bl, "%s%s", pieces ? sep : "", val);
                        if (w < 0 || (size_t)w >= sizeof(built) - bl) { ok = false; break; }
                        bl += (size_t)w; pieces++;
                        c = rb;
                        seg = rb + 1;
                    }
                    if (used != nargs || pieces == 0) ok = false;
                }
                if (isPrint && ok)
                    snprintf(hint, sizeof(hint), "write `fx { %s(%s); }`: Aether has no `{}` placeholders, so the values go "
                             "between the texts as arguments, printed with no space added.", name, built);
                else if (isPrint)
                    snprintf(hint, sizeof(hint), "write `%s(...)` inside `fx { ... }`, each value an argument where its `{}` "
                             "stood: `%s(\"n: \", n)`.", name, name);
                else if (ok)
                    snprintf(hint, sizeof(hint), "build the Text with `+`: `%s`, turning a number into Text first with "
                             "`int_to_text(n)` or `format_float(r, 2)`.", built);
                else
                    snprintf(hint, sizeof(hint), "build the Text with `+`, turning a number into Text first: "
                             "`\"n: \" + int_to_text(n)`.");
            } else if (strcmp(name, "panic") == 0 || strcmp(name, "unreachable") == 0 ||
                       strcmp(name, "todo") == 0 || strcmp(name, "unimplemented") == 0) {
                snprintf(hint, sizeof(hint), "print the message and stop: `fx { println(\"...\"); halt(1); }`.");
            } else if (strncmp(name, "assert", 6) == 0 || strncmp(name, "debug_assert", 12) == 0) {
                snprintf(hint, sizeof(hint), "test it and stop: `if !(...) { fx { println(\"...\"); halt(1); } }`.");
            } else {
                snprintf(hint, sizeof(hint), "write what it stands for in plain Aether; a call is `name(args)`, with no `!`.");
            }
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
            p->hadError = true;
            return true;
        }
    }
    /* Ruby's habits, each "missing operator or `=` between ..." until now (a
     * walk-ahead of a model tester's habits, Ruby's): `Hash.new(0)`,
     * `lines.each do |line|`, `3.times do |i|`. */
    if (aetherRubyJuxtaposed(p)) return true;
    /* Go's habits, each "missing operator or `=` between ..." until now (a
     * model tester's Go series, checked ahead of round 455). */
    {
        const char *goDetail = NULL;
        char goHint[360];
        goHint[0] = '\0';
        if (p->current.type == REA_TOKEN_COLON && p->current.start && p->current.start[1] == '=' &&
            p->prevLength > 0 && p->prevLength < 40 && p->prevStart &&
            (isalpha((unsigned char)p->prevStart[0]) || p->prevStart[0] == '_')) {
            goDetail = "`:=` is not Aether syntax.";
            snprintf(goHint, sizeof(goHint), "declare with `let`: `let %.*s = ...;`; after that, `%.*s = ...` assigns.",
                     p->prevLength, p->prevStart, p->prevLength, p->prevStart);
        } else if (p->prevLength == 7 && p->prevStart && strncmp(p->prevStart, "package", 7) == 0) {
            goDetail = "`package` is not Aether syntax.";
            snprintf(goHint, sizeof(goHint), "a program is one file: leave out `package ...`; it runs `fn main() -> Void { ... }`.");
        } else if (p->prevLength == 1 && p->prevStart && p->prevStart[0] == ']' && p->prevStart > p->lexer.source &&
                   p->prevStart[-1] == '[' && p->current.type == REA_TOKEN_IDENTIFIER &&
                   aetherPeekToken(p).type == REA_TOKEN_LEFT_BRACE) {
            goDetail = "`[]T{...}` is not Aether syntax.";
            snprintf(goHint, sizeof(goHint), "a list is written `[\"a\", \"b\"]`, and its type `Text[]` (or `Int[]`, ...): "
                     "`let xs: Text[] = [\"a\", \"b\"];`.");
            /* The program's own name, type and values when the line gives
             * them: `let lines = []string{"a", "b"}` -> `let lines: Text[] =
             * ["a", "b"];` (an idea from a model tester's round 469). */
            const char *tw = p->current.start;
            int twLen = (int)p->current.length;
            const char *aetherType = aetherForeignTypeWord(tw, twLen);
            char typeBuf[48];
            if (aetherType) snprintf(typeBuf, sizeof(typeBuf), "%s", aetherType);
            else if (twLen > 0 && twLen < 40 && isupper((unsigned char)tw[0])) snprintf(typeBuf, sizeof(typeBuf), "%.*s", twLen, tw);
            else typeBuf[0] = '\0';
            const char *ob = tw + twLen;
            while (*ob == ' ' || *ob == '\t') ob++;
            const char *ce = NULL;
            if (*ob == '{') {
                int depth = 0;
                for (const char *c = ob; *c && *c != '\n' && c - ob < 200; c++) {
                    if (*c == '"') { for (c++; *c && *c != '"' && *c != '\n'; c++) if (*c == '\\' && c[1]) c++; if (*c != '"') break; continue; }
                    if (*c == '{' || *c == '(' || *c == '[') depth++;
                    else if ((*c == '}' || *c == ')' || *c == ']') && --depth == 0) { if (*c == '}') ce = c; break; }
                }
            }
            /* The `let` name: the statement's own first words. */
            const char *ls = p->prevStart - 1;
            while (ls > p->lexer.source && ls[-1] != '\n' && ls[-1] != ';' && ls[-1] != '{' && ls[-1] != '}') ls--;
            while (*ls == ' ' || *ls == '\t') ls++;
            char name[48] = "xs";
            if (strncmp(ls, "let", 3) == 0 && (ls[3] == ' ' || ls[3] == '\t')) {
                const char *n0 = ls + 3;
                while (*n0 == ' ' || *n0 == '\t') n0++;
                int nl = 0;
                while (nl < 40 && (isalnum((unsigned char)n0[nl]) || n0[nl] == '_')) nl++;
                if (nl > 0 && nl < 40) snprintf(name, sizeof(name), "%.*s", nl, n0);
            }
            if (typeBuf[0] && ce && ce - ob - 1 < 160) {
                const char *v0 = ob + 1, *v1 = ce;
                while (v0 < v1 && (*v0 == ' ' || *v0 == '\t')) v0++;
                while (v1 > v0 && (v1[-1] == ' ' || v1[-1] == '\t')) v1--;
                snprintf(goHint, sizeof(goHint), "a list is written in brackets, and its type after the name: "
                         "`let %s: %s[] = [%.*s];`.", name, typeBuf, (int)(v1 - v0), v0);
            }
        }
        if (goDetail) {
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", goDetail, goHint);
            p->hadError = true;
            return true;
        }
    }
    /* A closer after a whole expression closes nothing: `best = P { n: 1 });`
     * after `Some(` was taken off, "missing operator or `=` between `}` and
     * `)`?" until now (a model tester's Rust series, round 501). */
    if (p->current.type == REA_TOKEN_RIGHT_PAREN || p->current.type == REA_TOKEN_RIGHT_BRACKET) {
        bool paren = p->current.type == REA_TOKEN_RIGHT_PAREN;
        reportAetherAstErrorWithCode(p->current.line, "SYN-001",
                                     paren ? "this `)` closes no `(`." : "this `]` closes no `[`.",
                                     paren ? "leave it out, or add the `(` it was meant to close."
                                           : "leave it out, or add the `[` it was meant to close.");
        p->hadError = true;
        return true;
    }
    /* Quote each token as written: the alias prepass rewrote `println` to
     * `writeln` before lexing (aetherAstAliasSurfaceAtLine). */
    char prevText[48], curText[48];
    snprintf(prevText, sizeof(prevText), "%.*s", p->prevLength > 40 ? 40 : p->prevLength,
             p->prevStart ? p->prevStart : "");
    snprintf(curText, sizeof(curText), "%.*s",
             p->current.length > 40 ? 40 : (int)p->current.length, p->current.start);
    const char *prevSurface = aetherAstAliasSurfaceAtLine(p->prevLine, prevText);
    const char *curSurface = aetherAstAliasSurfaceAtLine(p->current.line, curText);
    char detail[200];
    snprintf(detail, sizeof(detail), "missing operator or `=` between `%s` and `%s`?",
             prevSurface ? prevSurface : prevText, curSurface ? curSurface : curText);
    reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail,
                                 "two expressions on one line need an operator between them, "
                                 "or a `;` if they are separate statements.");
    p->hadError = true;
    return true;
}

/* Ruby's `lines << "d"` on the line at `ls`: `lines = lines + ["d"];`. */
static bool aetherShovelHint(const char *ls, char *hint, size_t n) {
    while (*ls == ' ' || *ls == '\t') ls++;
    const char *n0 = ls;
    while (isalnum((unsigned char)*ls) || *ls == '_') ls++;
    int nl = (int)(ls - n0);
    if (nl <= 0 || nl >= 40 || isdigit((unsigned char)*n0)) return false;
    while (*ls == ' ' || *ls == '\t') ls++;
    if (ls[0] != '<' || ls[1] != '<' || ls[2] == '=') return false;
    const char *v = ls + 2;
    while (*v == ' ' || *v == '\t') v++;
    const char *e = v;
    while (*e && *e != '\n' && *e != ';') {
        if (*e == '"') { for (e++; *e && *e != '"' && *e != '\n'; e++) if (*e == '\\' && e[1]) e++; if (*e != '"') return false; }
        e++;
    }
    while (e > v && (e[-1] == ' ' || e[-1] == '\t')) e--;
    if (e - v <= 0 || e - v > 100) return false;
    snprintf(hint, n, "append with `%.*s = %.*s + [%.*s];`.", nl, n0, nl, n0, (int)(e - v), v);
    return true;
}

/* An expression whose only effect is its value: discarding it is a mistake. */
static bool aetherIsDiscardableValue(const AST *e) {
    if (!e) return false;
    switch (e->type) {
        case AST_VARIABLE: case AST_NUMBER: case AST_STRING: case AST_BOOLEAN: case AST_NIL:
        case AST_BINARY_OP: case AST_UNARY_OP: case AST_TERNARY: case AST_ARRAY_ACCESS:
        case AST_FIELD_ACCESS: case AST_ARRAY_LITERAL: case AST_FORMATTED_EXPR:
            return true;
        default:
            return false;
    }
}

/* D39 (a): a value computed and thrown away. */
static bool aetherTailRejectDiscarded(AetherParser *p, const AST *expr, int line) {
    if (aetherExperiment()->tail != AETHER_TAIL_REJECT || p->forwardScan || p->hadError ||
        !aetherIsDiscardableValue(expr))
        return false;
    /* `pure fn ...`: a foreign modifier word, which keeps today's diagnostic. */
    if (expr->type == AST_VARIABLE && p->current.line == p->prevLine &&
        aetherCurrentIsStatementWord(p))
        return false;
    if (p->functionDepth > 0 && p->currentFunctionType != TYPE_VOID) {
        reportAetherAstErrorWithCode(line, "FLOW-001",
            "value computed and discarded; Aether has no implicit return.",
            "write `ret <expr>;` (a branch value: `ret if c { a } else { b };`).");
    } else {
        char cdetail[200], chint[320];
        const char *ls = aetherSourceLine(p->lexer.source, line);
        if (ls && (aetherCoutHint(ls, cdetail, sizeof(cdetail), chint, sizeof(chint)) ||
                   aetherCinHint(p, ls, cdetail, sizeof(cdetail), chint, sizeof(chint))))
            reportAetherAstErrorWithCode(line, "SYN-001", cdetail, chint);
        /* Ruby's `end` and `lines << "d"` (a walk-ahead of a model tester's
         * habits, Ruby's). */
        else if (expr->type == AST_VARIABLE && expr->token && expr->token->value &&
                 strcmp(expr->token->value, "end") == 0)
            reportAetherAstErrorWithCode(line, "SYN-001", "`end` is not Aether syntax.",
                                         "a block ends with `}`, as it begins with `{`.");
        else if (expr->type == AST_VARIABLE && expr->token && expr->token->value &&
                 strcmp(expr->token->value, "next") == 0)
            reportAetherAstErrorWithCode(line, "SYN-001", "`next` is not Aether syntax.",
                                         "go on to the loop's next turn with `continue;`.");
        else if (ls && aetherShovelHint(ls, chint, sizeof(chint)))
            reportAetherAstErrorWithCode(line, "SYN-001", "`<<` does not append in Aether.", chint);
        else
            reportAetherAstErrorWithCode(line, "SYN-001", "this expression has no effect.",
                "assign it (`x = ...;`), print it inside fx, or delete it.");
    }
    p->hadError = true;
    return true;
}

/* tail=ret (D39 (b)): the final bare value of a non-Void body, or of each
 * branch of a final if/else, becomes `ret <value>;` (Rust-style). Not applied
 * under @post or a tuple return, whose `ret` lowering is more than a RETURN. */
static int aetherTailRetIn(AetherParser *p, AST *stmt, AST **slot);

static int aetherTailRetBlock(AetherParser *p, AST *block) {
    if (!block || block->child_count == 0) return 0;
    AST **slot = &block->children[block->child_count - 1];
    return aetherTailRetIn(p, *slot, slot);
}

static int aetherTailRetIn(AetherParser *p, AST *stmt, AST **slot) {
    if (!stmt) return 0;
    if (stmt->type == AST_COMPOUND) return aetherTailRetBlock(p, stmt);
    if (stmt->type == AST_IF) {
        if (!stmt->extra) return 0; /* without else, not a value */
        int n = aetherTailRetIn(p, stmt->right, &stmt->right);
        return n + aetherTailRetIn(p, stmt->extra, &stmt->extra);
    }
    AST *value = NULL;
    if (stmt->type == AST_EXPR_STMT && aetherIsDiscardableValue(stmt->left)) value = stmt->left;
    if (stmt->type == AST_EXPR_STMT && stmt->left && stmt->left->type == AST_PROCEDURE_CALL &&
        stmt->left->token && stmt->left->token->value && p->funcReturns) {
        const char *rt = bindingTableGet(p->funcReturns, stmt->left->token->value,
                                         strlen(stmt->left->token->value));
        if (rt && strcmp(rt, "Void") != 0) value = stmt->left;
    }
    if (!value) return 0;
    Token *rtok = newToken(TOKEN_RETURN, "return", value->token ? value->token->line : 0, 0);
    AST *ret = newASTNode(AST_RETURN, rtok);
    stmt->left = NULL;
    setLeft(ret, value);
    setTypeAST(ret, value->var_type);
    ret->parent = stmt->parent;
    *slot = ret;
    freeAST(stmt);
    return 1;
}

/* An assignment statement, after parseExpr: the array append/concat
 * lowerings, the un-alias steps, and (D68) a store into a map. Also called by
 * the map store lowering for the write it brackets with take/put. */
static PSCAL_THREAD_LOCAL int aetherSumDepth = 0;

static AST *aetherBuildAssignStmt(AST *assign) {
    AST *stmt = newASTNode(AST_EXPR_STMT, assign->token);
    setLeft(stmt, assign);
    return stmt;
}

/* The type of a list `+` in which some operand after the first is a field or an
 * element whose type inferLetTypeName does not know, or NULL. */
static char *aetherFieldSumTypeName(AetherParser *p, AST *rhs) {
    if (aetherSumDepth > 0) return NULL;
    char *found = NULL;
    for (AST *cur = rhs; cur && cur->type == AST_BINARY_OP && cur->token && cur->token->type == TOKEN_PLUS;
         cur = cur->left) {
        if (!cur->right || cur->right->type == AST_ARRAY_LITERAL) continue;
        char *known = inferLetTypeName(p, cur->right);
        bool hadType = known != NULL;
        free(known);
        char *tn = hadType ? NULL : aetherArrayOperandTypeName(p, cur->right);
        if (tn && aetherTypeNameIsArray(tn) && !found) found = tn;
        else free(tn);
    }
    return found;
}

AST *aetherLowerAssignStatement(AetherParser *p, AST *expr) {
    if (aetherChainHasMapGet(expr->left)) {
        return aetherLowerMapStore(p, expr);
    }
    /* `xs = xs[0..b];`: shrunk in place (aetherLowerSliceShrink). */
    AST *shrunk = aetherLowerSliceShrink(p, expr);
    if (shrunk) return shrunk;
    /* Array append: `target = src + [items...]` (an array literal of any
     * length). Lower it to the rewriter's setlength + indexed-assign
     * expansion -- one pair per item -- whether `src` is `target` itself
     * (the original self-reassignment idiom, `xs = xs + [v];`) or a
     * different array (`target = src + [v];` / `let target: T[] = src +
     * [v];` below) -- any shape but a single-element literal previously
     * fell through to a raw `ARRAY + ARRAY_LITERAL` binary op the VM has
     * no operator for ("Operands must be numbers for arithmetic operation
     * '+'... Got ARRAY and ARRAY"). `target` must still be an assignable
     * lvalue chain; `src` can be any expression of the right array type. */
    AST *target = expr->left;
    AST *rhs = expr->right;

    /* A list that is a field or an element on the right of a `+`: built in a list
     * of its own first, because the target may be the same list by another name
     * (`ls[0].nums = b.nums + a.nums`). */
    if (target && rhs && expr->token && expr->token->type == TOKEN_ASSIGN && aetherIsLValueChain(target)) {
        char *sumType = aetherFieldSumTypeName(p, rhs);
        if (sumType) {
            int line = expr->token->line;
            static PSCAL_THREAD_LOCAL int sumSerial = 0;
            char sumName[48];
            snprintf(sumName, sizeof(sumName), "__aether_sum_%d", ++sumSerial);
            VarType sumVt = TYPE_UNKNOWN;
            AST *sumTypeNode = buildTypeNodeFromName(sumType, strlen(sumType), line, &sumVt);
            AST *sumDecl = sumTypeNode ? newASTNode(AST_VAR_DECL, NULL) : NULL;
            if (sumDecl) {
                if (p->bindings) bindingTableSet(p->bindings, sumName, sumType);
                addChild(sumDecl, buildVarRef(sumName, sumVt, line));
                setRight(sumDecl, sumTypeNode);
                setTypeAST(sumDecl, sumVt);
                free(sumType);
                AST *outer = newASTNode(AST_COMPOUND, NULL);
                outer->i_val = 1;
                addChild(outer, sumDecl);
                AST *fill = newASTNode(AST_ASSIGN, newToken(TOKEN_ASSIGN, "=", line, 0));
                setLeft(fill, buildVarRef(sumName, sumVt, line));
                expr->right = NULL;
                setRight(fill, rhs);
                setTypeAST(fill, sumVt);
                aetherSumDepth++;
                AST *filled = aetherLowerAssignStatement(p, fill);
                aetherSumDepth--;
                if (!filled) { freeAST(outer); freeAST(expr); return NULL; }
                addChild(outer, filled->type == AST_ASSIGN ? aetherBuildAssignStmt(filled) : filled);
                setRight(expr, buildVarRef(sumName, sumVt, line));
                AST *stored = aetherLowerAssignStatement(p, expr);
                if (!stored) { freeAST(outer); return NULL; }
                addChild(outer, stored->type == AST_ASSIGN ? aetherBuildAssignStmt(stored) : stored);
                return outer;
            }
            free(sumType);
        }
    }

    /* Chained concat in assignment position: `d = [0] + d + [3];`. The two
     * single-operand branches below each peel exactly one operand, so a
     * chain left a raw array `+` for the VM ("Got ARRAY and ARRAY") -- the
     * same defect the declaration and `ret` paths had. Handled here only
     * when there are 2+ operands; a single operand falls through to the
     * original, well-tested branches. */
    if (target && rhs && rhs->type == AST_BINARY_OP && rhs->token &&
        rhs->token->type == TOKEN_PLUS && aetherIsLValueChain(target) &&
        aetherConcatChainLength(p, rhs) >= 2) {
        AST *probe = rhs;
        AetherConcatOperand *ops = NULL;
        int opCount = 0;
        if (aetherCollectConcatChain(p, &probe, &ops, &opCount) && opCount >= 2) {
            int line = expr->token ? expr->token->line : p->current.line;
            AST *outer = newASTNode(AST_COMPOUND, NULL);
            outer->i_val = 1;

            /* Any operand that READS the destination must be captured before
             * the copy below overwrites it -- see aetherExprReadsLValue. The
             * base is safe: `target = base` reads it before assigning. */
            for (int i = 0; i < opCount; i++) {
                /* Appended elements likewise see the destination before any
                 * operand grows it (aetherHoistAppendItem). */
                for (int k = 0; k < ops[i].itemCount; k++) {
                    ops[i].items[k] = aetherHoistAppendItem(p, outer, target,
                                                            ops[i].items[k], line);
                }
                if (!ops[i].other || !aetherExprReadsLValue(ops[i].other, target)) continue;
                VarType preVt = TYPE_UNKNOWN;
                AST *preTypeNode = buildTypeNodeFromName(ops[i].otherTypeName,
                                                         strlen(ops[i].otherTypeName),
                                                         line, &preVt);
                if (!preTypeNode) continue;
                static PSCAL_THREAD_LOCAL int chainPreSerial = 0;
                char preName[64];
                snprintf(preName, sizeof(preName), "__aether_concat_cpre_%d_%d",
                         line, ++chainPreSerial);
                AST *preDecl = newASTNode(AST_VAR_DECL, NULL);
                addChild(preDecl, buildVarRef(preName, preVt, line));
                setLeft(preDecl, ops[i].other);
                setRight(preDecl, preTypeNode);
                setTypeAST(preDecl, preVt);
                addChild(outer, preDecl);
                ops[i].other = buildVarRef(preName, preVt, line);
            }

            if (!aetherLValueSame(target, probe)) {
                Token *aTok = newToken(TOKEN_ASSIGN, "=", line, 0);
                AST *copyAssign = newASTNode(AST_ASSIGN, aTok);
                setLeft(copyAssign, copyAST(target));
                setRight(copyAssign, probe);
                setTypeAST(copyAssign, target->var_type);
                AST *copyStmt = newASTNode(AST_EXPR_STMT, copyAssign->token);
                setLeft(copyStmt, copyAssign);
                addChild(outer, copyStmt);
            } else {
                freeAST(probe);
            }

            bool ok = true;
            for (int i = 0; i < opCount && ok; i++) {
                ok = aetherEmitConcatOperand(p, outer, target, &ops[i]);
            }
            if (!ok) {
                aetherFreeConcatOperands(ops, opCount, true);
                freeAST(outer);
                freeAST(expr);
                return NULL;
            }
            aetherFreeConcatOperands(ops, opCount, false);
            expr->right = NULL;
            freeAST(expr); /* target was copied; the `+` shells are gone */
            return outer;
        }
        /* Guarded by aetherConcatChainLength >= 2 above, so this is only
         * reached on an allocation failure inside the collector. */
        aetherFreeConcatOperands(ops, opCount, true);
        freeAST(probe);
        expr->right = NULL;
        freeAST(expr);
        p->hadError = true;
        return NULL;
    }

    if (target && rhs && rhs->type == AST_BINARY_OP && rhs->token &&
        rhs->token->type == TOKEN_PLUS &&
        rhs->right && rhs->right->type == AST_ARRAY_LITERAL &&
        aetherIsLValueChain(target) && !aetherConcatChainIsTextJoin(p, rhs)) {
        int line = expr->token ? expr->token->line : p->current.line;
        /* Move the elements out of the literal so they survive the free. */
        int itemCount = rhs->right->child_count;
        AST **items = itemCount > 0 ? (AST **)malloc(sizeof(AST *) * (size_t)itemCount) : NULL;
        for (int i = 0; i < itemCount; i++) {
            items[i] = rhs->right->children[i];
            rhs->right->children[i] = NULL;
            if (items[i]) items[i]->parent = NULL;
        }
        rhs->right->child_count = 0;
        AST *result = buildArrayAppend(p, expr, target, items, itemCount, line, rhs->left);
        free(items);
        return result;
    }
    /* General concatenation: `target = src + other;` where `other` is an
     * array-*valued expression*, not a literal (e.g. `ys = ys + two;`).
     * Only fire when `other`'s inferred type is manifestly an array
     * ("[]"-suffixed) -- this must not intercept ordinary Text/Int/Real
     * `+` (string concatenation, arithmetic), which already work as raw
     * VM ops and must keep working unchanged. */
    if (target && rhs && rhs->type == AST_BINARY_OP && rhs->token &&
        rhs->token->type == TOKEN_PLUS &&
        rhs->right && rhs->right->type != AST_ARRAY_LITERAL &&
        aetherIsLValueChain(target) && !aetherConcatChainIsTextJoin(p, rhs)) {
        char *otherTypeName = aetherArrayOperandTypeName(p, rhs->right);
        if (otherTypeName && aetherTypeNameIsArray(otherTypeName)) {
            int line = expr->token ? expr->token->line : p->current.line;
            AST *other = rhs->right;
            rhs->right = NULL;
            other->parent = NULL;
            return buildArrayConcat(p, expr, target, other, otherTypeName, line, rhs->left);
        }
        free(otherTypeName);
    }
    /* Plain array assignment: `target = src;` where `target` is
     * array-typed and `src` may share storage (see buildArrayUnaliasStmt).
     * Same value-semantics guarantee as the `let` path: splice the
     * un-alias step after the assignment so a later `target[i] = v`
     * cannot silently mutate `src` (or vice versa). */
    if (target && rhs && expr->token && expr->token->type == TOKEN_ASSIGN &&
        aetherIsLValueChain(target) && aetherArrayInitMayAlias(rhs)) {
        /* Array-typed? Prefer the LHS's inferred type; when it can't be
         * named at parse time (a field access -- there is no parser-side
         * field-type table), fall back to the RHS: a well-typed program
         * never assigns an array-valued RHS to a non-array lvalue. */
        char *lhsTypeName = inferLetTypeName(p, target);
        bool isArrayAssign;
        int assignRank = -1;
        if (lhsTypeName) {
            isArrayAssign = aetherTypeNameIsArray(lhsTypeName);
            if (isArrayAssign) assignRank = aetherTypeNameRank(lhsTypeName);
        } else {
            char *rhsTypeName = inferLetTypeName(p, rhs);
            isArrayAssign = rhsTypeName && aetherTypeNameIsArray(rhsTypeName);
            if (isArrayAssign) assignRank = aetherTypeNameRank(rhsTypeName);
            free(rhsTypeName);
        }
        free(lhsTypeName);
        if (isArrayAssign) {
            int line = expr->token->line;
            AST *outer = newASTNode(AST_COMPOUND, NULL);
            outer->i_val = 1; /* splice into the surrounding block */
            addChild(outer, expr);
            addChild(outer, buildArrayUnaliasStmtRank(target, assignRank, line));
            return outer;
        }
    }
    /* W4-47: `b = new Box { data: xs };`, `g = [xs];` -- un-alias the
     * literal's array parts at their new home, as the let path does. */
    if (target && rhs && expr->token && expr->token->type == TOKEN_ASSIGN &&
        aetherIsLValueChain(target) &&
        (rhs->type == AST_ARRAY_LITERAL || (rhs->type == AST_NEW && rhs->extra))) {
        int line = expr->token->line;
        char *lhsTypeName = inferLetTypeName(p, target);
        int lhsRank = aetherTypeNameIsArray(lhsTypeName) ? aetherTypeNameRank(lhsTypeName) : -1;
        free(lhsTypeName);
        AST *outer = newASTNode(AST_COMPOUND, NULL);
        outer->i_val = 1; /* splice into the surrounding block */
        addChild(outer, expr);
        aetherEmitLiteralUnalias(p, outer, target, rhs, lhsRank, line);
        if (outer->child_count > 1) return outer;
        outer->children[0] = NULL;
        outer->child_count = 0;
        expr->parent = NULL;
        freeAST(outer);
    }
    return expr; /* assignments act as statements directly */
}

/* `par[k] = v;`, `fx = 4;`: a `let` takes a word that only opens a statement as a name,
 * and an assignment to it is read as that statement ("expected '{' to open par block",
 * a model tester's hundred and eighty-fifth round, 2026-12-03). Says so, and returns
 * true. */
static bool aetherRejectWordAssignment(AetherParser *p) {
    static const char *const words[] = { "par", "fx", "let", "use", "loop", "ret", "fn" };
    const char *word = NULL;
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]) && !word; i++)
        if (isAetherKeyword(&p->current, words[i])) word = words[i];
    if (!word) return false;
    ReaTokenType next = aetherPeekToken(p).type;
    bool assigns = next == REA_TOKEN_EQUAL || next == REA_TOKEN_PLUS_EQUAL || next == REA_TOKEN_MINUS_EQUAL ||
                   next == REA_TOKEN_STAR_EQUAL || next == REA_TOKEN_SLASH_EQUAL || next == REA_TOKEN_PERCENT_EQUAL;
    /* `ret [1, 2];` and `loop [a, b] ...` are statements of their own. */
    if (next == REA_TOKEN_LEFT_BRACKET) assigns = strcmp(word, "ret") != 0 && strcmp(word, "loop") != 0;
    if (next == REA_TOKEN_DOT) assigns = true;
    if (!assigns) return false;
    char detail[160];
    snprintf(detail, sizeof(detail), "`%s` is a word of the language: a statement that starts with it is not an "
                                     "assignment to a variable.", word);
    reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, "give the variable another name.");
    p->hadError = true;
    return true;
}

static AST *parseStatementInner(AetherParser *p) {
    /* Empty statement `;` -- consume it and return a no-op block. Without this, a
     * stray/trailing `;` (e.g. `fx {…};`, or a bare `;`) would fall to the
     * expression-statement path, parseExpr would return NULL, and parseBlock's
     * `if (!stmt) break` would silently truncate the rest of the block (no output). */
    if (p->current.type == REA_TOKEN_SEMICOLON) {
        aetherAdvance(p);
        return newASTNode(AST_COMPOUND, NULL);
    }
    if (aetherRejectWordAssignment(p)) return NULL;
    /* fx { ... } -- effect wrapper. The marker is erased from the AST shape
     * (we return the inner block directly, an AST_COMPOUND), but the block is
     * REGISTERED as an effect region so the semantic pass can enforce the
     * FX-001 effect fence and the @pure/fx exclusion on the real AST. */
    if (isAetherKeyword(&p->current, "fx")) {
        int fxLine = p->current.line;
        aetherAdvance(p); /* consume 'fx' */
        if (p->current.type == REA_TOKEN_LEFT_BRACE) {
            AST *fxBlock = parseBlock(p);
            if (fxBlock) aetherAstRegisterFxBlock(fxBlock, fxLine);
            return fxBlock;
        }
        /* `fx fn main()`: fx read as a function modifier. As a no-op statement it
         * drew ENTRY-001 ("top-level statements") at the top level, or nothing
         * inside a body. `fx main() -> Void {`, the same mistake without `fn`,
         * read `main()` as a call and drew "[SYN-001] missing operator or `=`
         * between `)` and `->`" (a model tester, 2026-11-30): a name, its
         * parenthesised list and then `->` or `{` is a declaration. */
        bool fxDeclShape = false;
        if (!p->detachedText && aetherTokenIsIdentifierLike(&p->current) &&
            aetherPeekToken(p).type == REA_TOKEN_LEFT_PAREN) {
            AetherParseMark mark = aetherMarkSave(p);
            aetherAdvance(p); /* the name */
            int depth = 0;
            while (p->current.type != REA_TOKEN_EOF) {
                if (p->current.type == REA_TOKEN_LEFT_PAREN) depth++;
                else if (p->current.type == REA_TOKEN_RIGHT_PAREN && --depth == 0) break;
                aetherAdvance(p);
            }
            if (p->current.type == REA_TOKEN_RIGHT_PAREN) {
                aetherAdvance(p);
                fxDeclShape = p->current.type == REA_TOKEN_ARROW ||
                              p->current.type == REA_TOKEN_LEFT_BRACE;
            }
            aetherMarkRestore(p, &mark);
        }
        if ((isAetherKeyword(&p->current, "fn") || isAetherKeyword(&p->current, "export") ||
             fxDeclShape) &&
            !p->detachedText) {
            if (fxDeclShape)
                reportAetherAstErrorWithCode(fxLine, "FX-001",
                                             "`fx` opens a block, it does not mark a function: a "
                                             "function is declared with `fn`, and `fx NAME(...)` is "
                                             "not Aether syntax.",
                                             "write `fn` in place of `fx` and put the effectful "
                                             "calls in an `fx { ... }` block inside the body: `fn "
                                             "main() -> Void { fx { println(...); } ret; }`.");
            else
                reportAetherAstErrorWithCode(fxLine, "FX-001",
                                             "`fx` opens a block, it does not mark a function: `fx fn` "
                                             "is not Aether syntax.",
                                             "drop `fx` before `fn` and put the effectful calls in an "
                                             "`fx { ... }` block inside the body: `fn main() -> Void { "
                                             "fx { println(...); } ret; }`.");
            p->hadError = true;
            return NULL;
        }
        /* `fx` with no following block: a no-op block. */
        return newASTNode(AST_COMPOUND, NULL);
    }
    /* `use "helpers";` inside a function or a block. The file's top level
     * parses `use` itself, so one that reaches a statement is misplaced; it
     * read as the bare name `use` (SCOPE-001), and since D39 as `use`
     * juxtaposed with a string (SYN-001 "missing operator"). */
    if (isAetherKeyword(&p->current, "use") && !p->detachedText) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                             "`use` imports a module at the top level of a file, not inside a "
                             "function or a block.",
                             "move the `use \"...\";` line to the top of the file, above the "
                             "functions.");
        p->hadError = true;
        return NULL;
    }
    /* `fn backtrack(row: Int) -> Void { ... }` inside a function body: models
     * reach for a nested fn to capture locals (N-Queens, Dijkstra). In a free
     * top-level function it is a nested function (D62), lifted when the body
     * is complete; anywhere else it is FUNC-001 with the fix named. */
    /* D65: `@pure` / `@pre` / `@post` above a nested fn, collected as at top
     * level. Annotations that no `fn` follows are detached (ANN-001). */
    if (p->current.type == REA_TOKEN_UNKNOWN && p->current.length == 1 && p->current.start &&
        p->current.start[0] == '@' && !p->detachedText) {
        collectPendingAnnotations(p);
        if (p->hadError) return NULL;
        if (!isAetherKeyword(&p->current, "fn")) {
            const char *path = aetherSemanticGetSourcePath();
            if (path && *path) aetherDiagf("%s:%d: ", path, p->pendingAnnotLine);
            if (p->pendingAnnotEmpty) {
                aetherDiagf("[ANN-001] Aether contract error: @%s requires an expression.\n"
                            "hint: write the condition on the same line: `@%s amount > 0`.\n"
                            "help: see ANN-001 in the Aether guide\n",
                            p->pendingAnnotName, p->pendingAnnotName);
                aetherFreePending(&p->pending);
                p->hadError = true;
                return NULL;
            }
            aetherDiagf("[ANN-001] Aether contract error: @%s must annotate the next function "
                        "declaration.\n", p->pendingAnnotName);
            aetherDiagf("hint: put it on the line directly above the `fn` it annotates (above "
                        "the enclosing function, or above a nested fn in its body).\n");
            aetherDiagf("help: see ANN-001 in the Aether guide\n");
            aetherFreePending(&p->pending);
            p->hadError = true;
            return NULL;
        }
        if (!(p->nestedHost && !p->inNestedFn)) aetherFreePending(&p->pending);
    }
    if (isAetherKeyword(&p->current, "fn") && !p->detachedText) {
        if (p->nestedHost && !p->inNestedFn) {
            return aetherParseNestedFn(p);
        }
        int fnLine = p->current.line;
        const char *detail;
        const char *hint = "move it to the top level and pass the values it needs as parameters "
                           "(or a record for shared mutable state).";
        if (p->inNestedFn) {
            detail = "a nested function cannot declare another function: nesting is one "
                     "level deep.";
            hint = "declare it beside this one, directly in the enclosing function's body.";
        } else if (p->currentFunctionIsMethod) {
            detail = "a method cannot declare a function in its body (methods do not capture "
                     "locals, METH-001).";
            hint = "make the helper another method of the type, or a top-level fn that takes "
                   "what it needs as parameters.";
        } else if (p->functionDepth > 0) {
            detail = "only a free top-level function can declare a nested function, not a "
                     "`mod` member or a `self` extension function.";
        } else {
            detail = "functions cannot be declared inside a block.";
        }
        /* A `fn` at the left margin inside blocks still open: the `}`s above it
         * are missing, and "declare it beside this one" sent a model round in
         * a loop (a model tester's round 419). */
        char marginHint[720];
        if (g_aetherOpenBlockDepth > 0 && p->current.start &&
            (p->current.start == p->lexer.source || p->current.start[-1] == '\n')) {
            char lines[240];
            int depth = aetherOpenBlocksList(lines, sizeof(lines));
            int n = snprintf(marginHint, sizeof(marginHint),
                     "it starts at the left margin, so a `}` is likely missing above it: the %s opened "
                     "at %s %s still open there; close %s with `}` first.",
                     depth == 1 ? "block" : "blocks", lines, depth == 1 ? "is" : "are",
                     depth == 1 ? "it" : "them");
            if (n > 0 && (size_t)n < sizeof(marginHint))
                snprintf(marginHint + n, sizeof(marginHint) - (size_t)n, "%s", aetherIndentSlipNote());
            hint = marginHint;
        }
        /* It was printed twice, once per parse of the nested body (round 419). */
        static PSCAL_THREAD_LOCAL const char *lastNestedFnAt = NULL;
        if (lastNestedFnAt != p->current.start) {
            lastNestedFnAt = p->current.start;
            reportAetherAstError(aetherSemanticGetSourcePath(), fnLine, "nested-fn", detail, hint);
        }
        p->hadError = true;
        return NULL;
    }
    /* `(a, b) = step(j);`: tuple assignment. Aether destructures only into
     * fresh names; this was a generic SYN-001 (W4-25). */
    if (p->current.type == REA_TOKEN_LEFT_PAREN && p->current.start) {
        const char *c = p->current.start + 1;
        int names = 0;
        for (;;) {
            while (*c == ' ' || *c == '\t') c++;
            if (!(isalpha((unsigned char)*c) || *c == '_')) break;
            while (isalnum((unsigned char)*c) || *c == '_') c++;
            names++;
            while (*c == ' ' || *c == '\t') c++;
            if (*c != ',') break;
            c++;
        }
        if (names >= 2 && *c == ')') {
            c++;
            while (*c == ' ' || *c == '\t') c++;
            if (c[0] == '=' && c[1] != '=') {
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "tuple",
                        "Aether has no tuple assignment.",
                        "destructure into fresh names, `let (a2, b2) = f();`, then assign "
                        "`a = a2;`");
                p->hadError = true;
                return NULL;
            }
        }
    }
    if (isAetherKeyword(&p->current, "let")) {
        int kwLine = p->current.line;
        aetherAdvance(p); /* consume 'let' */
        /* `let (a, b) = call();` -> tuple destructuring. */
        if (p->current.type == REA_TOKEN_LEFT_PAREN) {
            return parseLetTupleDestructure(p, kwLine);
        }
        return parseLetDeclAfterKeyword(p, kwLine);
    }
    if (p->current.type == REA_TOKEN_CONST || isAetherKeyword(&p->current, "const")) {
        return parseConstDeclTop(p); /* AST_CONST_DECL; depth-aware folding */
    }
    if (p->current.type == REA_TOKEN_TYPE || isAetherKeyword(&p->current, "type")) {
        /* Nested `type` declaration inside a function body. parseTypeDecl returns
         * the same is_global_scope bundle [type-decl, methods...] the top-level path
         * emits; returning it here lets a model declare a local record + methods
         * (the rewriter maps `type`->`class`, which Rea also accepts in a body). */
        return parseTypeDecl(p);
    }
    if (isAetherKeyword(&p->current, "ret") ||
        (aetherExperiment()->ret == AETHER_RETURN_ALIAS && isAetherKeyword(&p->current, "return"))) {
        /* `return` under return=alias (D7 class 4 candidate): the same statement as `ret`. */
        return parseRet(p);
    }
    if (isAetherKeyword(&p->current, "loop")) {
        return parseLoop(p); /* range / condition / infinite forms */
    }
    if (p->current.type == REA_TOKEN_FOR || isAetherKeyword(&p->current, "for")) {
        return parseForLoop(p); /* `for i in a..b` */
    }
    if (p->current.type == REA_TOKEN_WHILE || isAetherKeyword(&p->current, "while")) {
        return parseWhileLoop(p); /* `while cond { }` -> while loop */
    }
    if (isAetherKeyword(&p->current, "par")) {
        return parseParBlock(p); /* `par { ... }` -> spawn/join block */
    }
    if (p->current.type == REA_TOKEN_BREAK || isAetherKeyword(&p->current, "break")) {
        int breakLine = p->current.line;
        aetherAdvance(p); /* consume 'break' */
        if (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);
        /* rea parseBreak shape; the token carries the line for the
         * outside-a-loop check (aetherValidateLoopExits). */
        return newASTNode(AST_BREAK, newToken(TOKEN_BREAK, "break", breakLine, 0));
    }
    if (p->current.type == REA_TOKEN_CONTINUE || isAetherKeyword(&p->current, "continue")) {
        int continueLine = p->current.line;
        aetherAdvance(p); /* consume 'continue' */
        if (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);
        return newASTNode(AST_CONTINUE, newToken(TOKEN_CONTINUE, "continue", continueLine, 0));
    }
    if (p->current.type == REA_TOKEN_IF) {
        return parseIfStmt(p);
    }
    if (p->current.type == REA_TOKEN_LEFT_BRACE) {
        return parseBlock(p);
    }
    /* Foreign-language statement keywords: name the Aether form (SYN-001). */
    if (p->current.type == REA_TOKEN_IDENTIFIER) {
        /* `#include <stdio.h>`: the `<` read as a comparison and drew PREC-001
         * (checked ahead of a model tester's Go series); `#include "x.h"`
         * was caught later, with the `use` advice for a C header. */
        if (p->current.start && p->current.length == 8 && strncmp(p->current.start, "#include", 8) == 0 &&
            !p->forwardScan) {
            const char *s = p->current.start + 8;
            while (*s == ' ' || *s == '\t') s++;
            char lib[48] = "";
            if (*s == '<' || *s == '"') {
                char close = *s == '<' ? '>' : '"';
                const char *e = s + 1;
                while (*e && *e != close && *e != '\n') e++;
                if (*e == close && e - s - 1 > 0 && e - s - 1 < 40) snprintf(lib, sizeof(lib), "%.*s", (int)(e - s - 1), s + 1);
            }
            char incHint[240];
            if (aetherIsForeignStdLib(lib))
                snprintf(incHint, sizeof(incHint), "Aether's builtins need no import: leave out this line (`%.40s` "
                         "is a C or C++ header).", lib);
            else
                snprintf(incHint, sizeof(incHint), "imports are written `use \"module_name\";`.");
            reportAetherAstErrorWithCode(p->current.line, "SYN-001", "`#include` is not Aether syntax.", incHint);
            p->hadError = true;
            return NULL;
        }
        /* A declaration in Java's order, `String[] lines = {...};`,
         * `static int parse(String s) {`, `public class Main {`: the line's
         * own declaration in Aether's words (aetherJavaDeclHint). */
        if (p->current.start) {
            char jhint[480];
            int jmods = 0;
            bool jfinal = false;
            const char *jc = aetherSkipJavaModifiers(p->current.start, &jmods, &jfinal);
            bool jclass = strncmp(jc, "class", 5) == 0 && (jc[5] == ' ' || jc[5] == '\t') &&
                          aetherJavaClassHint(p->current.start, jc + 5, jhint, sizeof(jhint));
            AetherJavaDecl jd;
            memset(&jd, 0, sizeof(jd));
            if (jclass || (aetherScanJavaDecl(p->current.start, &jd) &&
                           aetherJavaDeclHint(p->current.start, jhint, sizeof(jhint)))) {
                if (p->foreignReportedAt != p->current.start) {
                    const AetherForeignKeyword *jfk = aetherForeignStatementKeyword(&p->current);
                    char detail[128];
                    if (jfk) snprintf(detail, sizeof(detail), "'%s' is not Aether syntax.", jfk->word);
                    else if (jclass) snprintf(detail, sizeof(detail), "'class' is not Aether syntax.");
                    else if (jd.kind == '(') snprintf(detail, sizeof(detail), "a function is declared with `fn`.");
                    else if (strncmp(jhint, "a constant", 10) == 0)
                        snprintf(detail, sizeof(detail), "a constant is declared with `const`, its type after its name.");
                    else snprintf(detail, sizeof(detail), "a variable is declared with `let`, its type after its name.");
                    reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser", detail, jhint);
                    p->foreignReportedAt = p->current.start;
                }
                p->hadError = true;
                return NULL;
            }
        }
        const AetherForeignKeyword *fk = aetherForeignStatementKeyword(&p->current);
        if (fk && (fk->always || aetherWordParenBlock(p) ||
                   !aetherNextContinuesIdentifierStatement(aetherPeekNextTokenType(p)))) {
            if (p->foreignReportedAt != p->current.start) {
                char detail[128];
                snprintf(detail, sizeof(detail), "'%s' is not Aether syntax.", fk->word);
                /* A `def` at the left margin inside blocks still open: the
                 * `}`s above it are missing, and once it is a `fn` it would be
                 * a nested one (a model tester's round 414). */
                char hint[720];
                const char *useHint = fk->hint;
                /* Kotlin's `val lines = listOf("a", "b")` and JavaScript's
                 * `var n = 0`: the declaration in Aether's words, not "declare
                 * bindings with `let name: Type = value;`" (a walk-ahead of a
                 * model tester's Kotlin habits). */
                if ((strcmp(fk->word, "val") == 0 || strcmp(fk->word, "var") == 0) && p->current.start &&
                    aetherKotlinDeclHint(p, p->current.start + p->current.length, hint, sizeof(hint)))
                    useHint = hint;
                /* Kotlin's `repeat(3) { ... }` (a walk-ahead of a model
                 * tester's Kotlin series): the count as a range. */
                if (strcmp(fk->word, "repeat") == 0 && p->current.start) {
                    const char *a = p->current.start + p->current.length;
                    while (*a == ' ') a++;
                    const char *b = a + 1;
                    int d = 1;
                    while (*a == '(' && *b && *b != '\n') {
                        if (*b == '(') d++;
                        else if (*b == ')' && --d == 0) break;
                        b++;
                    }
                    if (*a == '(' && *b == ')' && b - a - 1 > 0 && b - a - 1 < 60) {
                        snprintf(hint, sizeof(hint), "write `loop i in 0..%.*s { ... }`.", (int)(b - a - 1), a + 1);
                        useHint = hint;
                    }
                    /* Swift's `repeat { ... } while i < 3`: the test at the
                     * end of a plain loop's body, turned over (a Swift walk
                     * ahead of round 623). */
                    if (*a == '{') {
                        const char *q = a + 1;
                        for (int bd = 1; *q && q - a < 4000; q++) {
                            if (*q == '"') { for (q++; *q && *q != '"' && *q != '\n'; q++) if (*q == '\\' && q[1]) q++; if (*q != '"') break; continue; }
                            if (*q == '{') bd++;
                            else if (*q == '}' && --bd == 0) break;
                        }
                        const char *w = *q == '}' ? q + 1 : NULL;
                        while (w && (*w == ' ' || *w == '\t')) w++;
                        if (w && strncmp(w, "while", 5) == 0 && (w[5] == ' ' || w[5] == '(')) {
                            const char *c0 = w + 5, *c1;
                            while (*c0 == ' ') c0++;
                            c1 = c0;
                            while (*c1 && *c1 != '\n' && *c1 != ';') c1++;
                            while (c1 > c0 && (c1[-1] == ' ' || c1[-1] == '\t' || c1[-1] == '\r')) c1--;
                            if (c1 - c0 > 2 && *c0 == '(' && c1[-1] == ')') { c0++; c1--; }
                            if (c1 > c0 && c1 - c0 < 100) {
                                char cond[256];
                                aetherSwiftGuardTest(c0, (int)(c1 - c0), cond, sizeof(cond));
                                snprintf(hint, sizeof(hint), "a loop that runs at least once is `loop { ...; if %s { "
                                         "break; } }`, its test at the end of the body.", cond);
                                useHint = hint;
                            }
                        }
                    }
                }
                bool declWord = strcmp(fk->word, "def") == 0 || strcmp(fk->word, "func") == 0 ||
                                strcmp(fk->word, "function") == 0 || strcmp(fk->word, "fun") == 0;
                if (declWord && g_aetherOpenBlockDepth > 0 && p->current.start &&
                    (p->current.start == p->lexer.source || p->current.start[-1] == '\n')) {
                    char lines[240];
                    int depth = aetherOpenBlocksList(lines, sizeof(lines));
                    int n = snprintf(hint, sizeof(hint),
                             "%s Above it, the %s opened at %s %s still open: close %s with `}` first.",
                             fk->hint, depth == 1 ? "block" : "blocks", lines,
                             depth == 1 ? "is" : "are", depth == 1 ? "it" : "them");
                    if (n > 0 && (size_t)n < sizeof(hint))
                        snprintf(hint + n, sizeof(hint) - (size_t)n, "%s", aetherIndentSlipNote());
                    useHint = hint;
                } else if (declWord) {
                    /* `func main() {`: Go's and JavaScript's main has no return
                     * type, and the general shape left `-> ReturnType` to guess
                     * (a model tester's round 466). */
                    ReaToken next = aetherPeekToken(p);
                    char sw[300];
                    if (next.type == REA_TOKEN_IDENTIFIER && next.length == 4 && strncmp(next.start, "main", 4) == 0) {
                        snprintf(hint, sizeof(hint), "declare functions with `fn`; this one is `fn main() -> Void { ... }`.");
                        useHint = hint;
                    } else if (p->current.start &&
                               aetherSwiftFnHint(p->current.start + p->current.length, sw, sizeof(sw))) {
                        snprintf(hint, sizeof(hint), "declare functions with `fn`; this one is `%s`.", sw);
                        useHint = hint;
                    }
                } else if (strcmp(fk->word, "struct") == 0 && p->current.start &&
                           aetherForeignStructHint(p->current.start + p->current.length, hint, sizeof(hint))) {
                    useHint = hint;
                } else if (strcmp(fk->word, "foreach") == 0 && p->current.start &&
                           aetherForeachHint(p, p->current.start + p->current.length, hint, sizeof(hint))) {
                    useHint = hint;
                }
                /* `try { int s = Integer.parseInt(parts[1]); ... } catch
                 * (NumberFormatException e) { ... }`: the check Aether has for
                 * that (a model tester's Java series, checked ahead of round
                 * 503). */
                if (strcmp(fk->word, "try") == 0 && p->current.start) {
                    const char *a = p->current.start + p->current.length;
                    bool num = false, real = false;
                    const char *call = NULL;
                    size_t callLen = 0;
                    for (const char *c = a; *c && c - a < 600 && !call; c++) {
                        if (strncmp(c, "catch", 5) == 0 || strncmp(c, "except", 6) == 0) break;
                        static const struct { const char *w; bool num; } kParse[] = {
                            { "parseInt", true }, { "parseLong", true }, { "parse_int", true },
                            { "parseDouble", false }, { "parseFloat", false }, { "parse_float", false },
                        };
                        for (size_t k = 0; k < sizeof(kParse) / sizeof(kParse[0]); k++) {
                            size_t wl = strlen(kParse[k].w);
                            if (strncmp(c, kParse[k].w, wl) == 0) {
                                if (kParse[k].num) num = true; else real = true;
                                call = c;
                                callLen = wl;
                                break;
                            }
                        }
                    }
                    if (num || real) {
                        /* the file's own names: `int s = Integer.parseInt(parts[1]);`
                         * gives `let (s, ok) = try_parse_int(parts[1]);` */
                        char name[41] = "", arg[61] = "";
                        const char *q = call + callLen;
                        while (*q == ' ') q++;
                        if (*q == '(') {
                            int d = 0;
                            const char *s0 = q + 1, *e = q;
                            for (; *e && *e != '\n'; e++) {
                                if (*e == '(') d++;
                                else if (*e == ')' && --d == 0) break;
                            }
                            if (*e == ')' && e - s0 > 0 && e - s0 < (long)sizeof(arg))
                                snprintf(arg, sizeof(arg), "%.*s", (int)(e - s0), s0);
                        }
                        const char *b = call;
                        while (b > a && b[-1] == '.') {
                            b--;
                            while (b > a && (isalnum((unsigned char)b[-1]) || b[-1] == '_')) b--;
                        }
                        while (b > a && b[-1] == ' ') b--;
                        if (b > a && b[-1] == '=' && !(b - 1 > a && strchr("=!<>", b[-2]))) {
                            b--;
                            while (b > a && b[-1] == ' ') b--;
                            const char *ne = b;
                            while (b > a && (isalnum((unsigned char)b[-1]) || b[-1] == '_')) b--;
                            /* `let n: Int = ...`: the word before `=` is the type */
                            const char *colon = b;
                            while (colon > a && colon[-1] == ' ') colon--;
                            if (colon > a && colon[-1] == ':') {
                                b = colon - 1;
                                while (b > a && b[-1] == ' ') b--;
                                ne = b;
                                while (b > a && (isalnum((unsigned char)b[-1]) || b[-1] == '_')) b--;
                            }
                            if (ne > b && ne - b < (long)sizeof(name) && !isdigit((unsigned char)*b))
                                snprintf(name, sizeof(name), "%.*s", (int)(ne - b), b);
                        }
                        snprintf(hint, sizeof(hint), "Aether has no exceptions: check the number with `let (%s, ok) = "
                                 "%s(%s);`, then `if !ok { ... }` does what the `catch` did.",
                                 name[0] ? name : num ? "n" : "x", num ? "try_parse_int" : "try_parse_real",
                                 arg[0] ? arg : "t");
                        useHint = hint;
                    }
                }
                /* `} catch (NumberFormatException e) {` left behind once the `try`
                 * hint's `let (s, ok) = try_parse_int(...)` is in: the general
                 * "return a status value" said nothing of where the catch body
                 * goes (a model tester's Java series, round 512). */
                if (strcmp(fk->word, "catch") == 0 && p->current.start && p->lexer.source) {
                    const char *src = p->lexer.source, *at = p->current.start;
                    const char *from = at - src > 800 ? at - 800 : src;
                    const char *tp = NULL;
                    for (const char *c = at - 1; c >= from && !tp; c--)
                        if (strncmp(c, "try_parse_int(", 14) == 0 || strncmp(c, "try_parse_real(", 15) == 0) tp = c;
                    if (tp) {
                        /* `let (s, ok) =` before it on its line */
                        const char *ls = tp;
                        while (ls > src && ls[-1] != '\n') ls--;
                        const char *lp = strstr(ls, "let (");
                        char val[41] = "", flag[41] = "";
                        if (lp && lp < tp) {
                            const char *q = lp + 5;
                            int vl = 0, fl = 0;
                            while (isalnum((unsigned char)q[vl]) || q[vl] == '_') vl++;
                            const char *r = q + vl;
                            while (*r == ' ' || *r == ',') r++;
                            while (isalnum((unsigned char)r[fl]) || r[fl] == '_') fl++;
                            if (vl > 0 && vl < 40 && fl > 0 && fl < 40) {
                                snprintf(val, sizeof(val), "%.*s", vl, q);
                                snprintf(flag, sizeof(flag), "%.*s", fl, r);
                            }
                        }
                        if (val[0]) {
                            snprintf(hint, sizeof(hint), "Aether has no exceptions: after `let (%s, %s) = ...`, "
                                     "write `if %s { ... } else { ... }`, the rest of the `try` block in the first "
                                     "braces and what the `catch` did in the second; leave out `catch (...)`.",
                                     val, flag, flag);
                            useHint = hint;
                        }
                    }
                }
                /* Swift's `struct P { let name: String; var n: Int }`, one field
                 * a line: the record in its own fields, which were told one
                 * round each (a model tester's round 604). */
                /* Swift's `class Counter { var count = 0; var name: String;
                 * init(...) ...; func ... }` too, and a struct with methods: the
                 * fields up to the first method, a default's type from its
                 * value (a Swift walk ahead of round 620). */
                bool isClass = strcmp(fk->word, "class") == 0;
                if ((strcmp(fk->word, "struct") == 0 || isClass) && p->current.start) {
                    const char *n0 = p->current.start + p->current.length, *n1;
                    while (*n0 == ' ' || *n0 == '\t') n0++;
                    n1 = n0;
                    while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
                    const char *ob = n1;
                    while (*ob == ' ' || *ob == '\t') ob++;
                    if (*ob == '\n' || (*ob == '\r' && ob[1] == '\n')) { /* C#'s `{` on the next line */
                        ob = strchr(ob, '\n') + 1;
                        while (*ob == ' ' || *ob == '\t') ob++;
                    }
                    char fields[360] = "", made[300] = "";
                    size_t fk2 = 0, mk = 0;
                    int nf = 0;
                    bool closed = false, methods = false;
                    bool okf = n1 > n0 && n1 - n0 < 40 && *ob == '{';
                    const char *ln = okf ? strchr(ob, '\n') : NULL;
                    if (okf) {
                        const char *rest = ob + 1;
                        while (*rest == ' ' || *rest == '\t') rest++;
                        if (*rest != '\n' && *rest != '\r') okf = false; /* fields on the `{` line: not this shape */
                    }
                    while (okf && ln && nf < 12) {
                        const char *l = ln + 1;
                        while (*l == ' ' || *l == '\t') l++;
                        const char *le = strchr(l, '\n');
                        if (!le) { okf = false; break; }
                        if (*l == '}') { closed = true; break; }
                        if (l == le || (*l == '\r' && l + 1 == le)) { ln = le; continue; }
                        /* a method or an initializer: the fields end here */
                        if ((strncmp(l, "init", 4) == 0 && (l[4] == '(' || l[4] == '?' || l[4] == ' ')) ||
                            strncmp(l, "func ", 5) == 0 || strncmp(l, "fun ", 4) == 0 ||
                            strncmp(l, "mutating ", 9) == 0 || strncmp(l, "override ", 9) == 0 ||
                            strncmp(l, "private ", 8) == 0 || strncmp(l, "public ", 7) == 0 ||
                            strncmp(l, "static ", 7) == 0 || strncmp(l, "deinit", 6) == 0 ||
                            strncmp(l, "convenience ", 12) == 0) {
                            methods = true;
                            closed = true;
                            break;
                        }
                        if (strncmp(l, "let ", 4) == 0 || strncmp(l, "var ", 4) == 0) l += 4;
                        while (*l == ' ') l++;
                        const char *f0 = l;
                        while (isalnum((unsigned char)*l) || *l == '_') l++;
                        const char *f1 = l;
                        while (*l == ' ') l++;
                        char fty[100] = "";
                        const char *te = *l == ':' ? aetherJavaType(l + 1 + strspn(l + 1, " "), fty, sizeof(fty), 0) : NULL;
                        if (te) {
                            while (*te == ' ' || *te == ';' || *te == ',' || *te == '\r') te++;
                        }
                        /* `var count = 0` or `var n: Int = 0`: a literal default,
                         * kept, its type from the value when none is written */
                        char dv[48] = "";
                        const char *dq = te ? te : (*l == '=' ? l : NULL);
                        if (dq && *dq == '=' && dq[1] != '=') {
                            const char *d0 = dq + 1;
                            while (*d0 == ' ') d0++;
                            const char *d1 = le;
                            while (d1 > d0 && (d1[-1] == ' ' || d1[-1] == ';' || d1[-1] == '\r')) d1--;
                            int dl = (int)(d1 - d0);
                            bool num = dl > 0, dot = false;
                            for (int k = 0; k < dl; k++) {
                                if (d0[k] == '.') dot = true;
                                else if (!isdigit((unsigned char)d0[k]) && !(k == 0 && d0[k] == '-')) num = false;
                            }
                            const char *dty = num ? (dot ? "Real" : "Int")
                                              : (dl >= 2 && *d0 == '"' && d0[dl - 1] == '"' && !memchr(d0 + 1, '"', (size_t)dl - 2)) ? "Text"
                                              : ((dl == 4 && strncmp(d0, "true", 4) == 0) || (dl == 5 && strncmp(d0, "false", 5) == 0)) ? "Bool"
                                              : NULL;
                            if (!dty || dl >= 40) { okf = false; break; }
                            if (!fty[0]) snprintf(fty, sizeof(fty), "%s", dty);
                            snprintf(dv, sizeof(dv), "%.*s", dl, d0);
                            te = le;
                        }
                        if (f1 == f0 || f1 - f0 >= 40 || !te || !fty[0] || te != le) { okf = false; break; }
                        int w = dv[0] ? snprintf(fields + fk2, sizeof(fields) - fk2, "%.*s: %s = %s; ", (int)(f1 - f0), f0, fty, dv)
                                      : snprintf(fields + fk2, sizeof(fields) - fk2, "%.*s: %s; ", (int)(f1 - f0), f0, fty);
                        if (w < 0 || (size_t)w >= sizeof(fields) - fk2) { okf = false; break; }
                        fk2 += (size_t)w;
                        if (!dv[0]) {
                            int w2 = snprintf(made + mk, sizeof(made) - mk, "%s%.*s: ...", mk ? ", " : "", (int)(f1 - f0), f0);
                            if (w2 > 0 && (size_t)w2 < sizeof(made) - mk) mk += (size_t)w2;
                        }
                        nf++;
                        ln = le;
                    }
                    if (okf && closed && nf > 0 && (methods || isClass)) {
                        snprintf(hint, sizeof(hint), "records are `type %.*s { %s}`, the methods inside its braces "
                                 "as `fn`; there is no %s keyword and no `init`: a new one is `new %.*s { %s }`.",
                                 (int)(n1 - n0), n0, fields, fk->word, (int)(n1 - n0), n0, mk ? made : "");
                        useHint = hint;
                    } else if (okf && closed && nf > 0) {
                        snprintf(hint, sizeof(hint), "records are `type %.*s { %s}`; there is no struct keyword, and "
                                 "a field is its name and type alone.", (int)(n1 - n0), n0, fields);
                        useHint = hint;
                    }
                }
                /* `switch s {` with `case "circle": ...` below it (Swift, and C,
                 * Java and JS's `switch (s)`): the `if` chain in the program's
                 * own words, when the cases are literal values (a Swift walk
                 * ahead of round 616). */
                if (strcmp(fk->word, "switch") == 0 && p->current.start) {
                    const char *s0 = p->current.start + p->current.length;
                    while (*s0 == ' ' || *s0 == '\t') s0++;
                    const char *s1 = s0;
                    while (*s1 && *s1 != '\n' && *s1 != '{') s1++;
                    const char *se = s1;
                    while (se > s0 && se[-1] == ' ') se--;
                    if (se - s0 > 2 && *s0 == '(' && se[-1] == ')') { s0++; se--; }
                    char cv[2][48];
                    int nc = 0;
                    const char *q = *s1 == '{' ? s1 : NULL;
                    for (int ln = 0; q && ln < 16 && nc < 2; ln++) {
                        q = strchr(q, '\n');
                        if (!q) break;
                        q++;
                        const char *t = q;
                        while (*t == ' ' || *t == '\t') t++;
                        if (strncmp(t, "default", 7) == 0 || *t == '}') break;
                        if (strncmp(t, "case ", 5) != 0) continue;
                        t += 5;
                        while (*t == ' ') t++;
                        const char *w = t;
                        if (*w == '"') {
                            for (w++; *w && *w != '"' && *w != '\n'; w++)
                                if (*w == '\\' && w[1]) w++;
                            if (*w != '"') break;
                            w++;
                        } else {
                            if (*w == '-') w++;
                            while (isdigit((unsigned char)*w)) w++;
                            if (w == t || (w == t + 1 && *t == '-')) break;
                        }
                        const char *after = w;
                        while (*after == ' ') after++;
                        if (*after != ':' || w - t >= 40) break;
                        snprintf(cv[nc++], sizeof(cv[0]), "%.*s", (int)(w - t), t);
                    }
                    int sl = (int)(se - s0);
                    if (sl > 0 && sl < 40 && nc == 2) {
                        snprintf(hint, sizeof(hint), "there is no switch statement: write an `if` chain, `if %.*s == %s "
                                 "{ ... } else if %.*s == %s { ... } else { ... }`.", sl, s0, cv[0], sl, s0, cv[1]);
                        useHint = hint;
                    } else if (sl > 0 && sl < 40 && nc == 1) {
                        snprintf(hint, sizeof(hint), "there is no switch statement: write an `if` chain, `if %.*s == %s "
                                 "{ ... } else { ... }`.", sl, s0, cv[0]);
                        useHint = hint;
                    }
                }
                /* Swift's `guard c else { body }` in the line's own words, and
                 * `guard let n = Int(s) else { body }`, an optional unwrapped,
                 * which the general hint turned into `if !(let n = ...)` (a
                 * model tester's Swift series, walked ahead of round 603). */
                if (strcmp(fk->word, "guard") == 0 && p->current.start) {
                    const char *g0 = p->current.start + p->current.length;
                    while (*g0 == ' ' || *g0 == '\t') g0++;
                    const char *ge = NULL, *c = g0;
                    int d = 0;
                    for (; *c && *c != '\n'; c++) {
                        if (*c == '"') { for (c++; *c && *c != '"' && *c != '\n'; c++) if (*c == '\\' && c[1]) c++; if (*c != '"') break; continue; }
                        if (*c == '(' || *c == '[') d++;
                        else if (*c == ')' || *c == ']') d--;
                        else if (d == 0 && c > g0 && c[-1] == ' ' && strncmp(c, "else", 4) == 0 &&
                                 !isalnum((unsigned char)c[4]) && c[4] != '_') { ge = c; break; }
                    }
                    const char *b0 = ge ? ge + 4 : NULL, *b1 = NULL;
                    while (b0 && (*b0 == ' ' || *b0 == '\t')) b0++;
                    if (b0 && *b0 == '{') {
                        int bd = 0;
                        for (const char *q = b0; *q && *q != '\n'; q++) {
                            if (*q == '{') bd++;
                            else if (*q == '}' && --bd == 0) { b1 = q; break; }
                        }
                    }
                    if (ge && b1) {
                        int cl = (int)(ge - g0);
                        while (cl > 0 && g0[cl - 1] == ' ') cl--;
                        const char *bi = b0 + 1;
                        int bl = (int)(b1 - bi);
                        while (bl > 0 && *bi == ' ') { bi++; bl--; }
                        while (bl > 0 && bi[bl - 1] == ' ') bl--;
                        /* the body's last statement takes its `;`: `continue }` */
                        const char *semi = bl > 0 && bi[bl - 1] != ';' && bi[bl - 1] != '}' ? ";" : "";
                        if (strncmp(g0, "let ", 4) == 0 || strncmp(g0, "var ", 4) == 0) {
                            const char *n0 = g0 + 4, *n1;
                            while (*n0 == ' ') n0++;
                            n1 = n0;
                            while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
                            const char *eq = n1;
                            while (*eq == ' ') eq++;
                            const char *conv = eq + 1;
                            while (*conv == ' ') conv++;
                            bool isInt = strncmp(conv, "Int(", 4) == 0;
                            bool isReal = strncmp(conv, "Double(", 7) == 0 || strncmp(conv, "Float(", 6) == 0;
                            const char *a0 = isInt ? conv + 4 : isReal ? strchr(conv, '(') + 1 : NULL;
                            const char *a1 = NULL;
                            if (a0) {
                                int ad = 0;
                                for (const char *q = a0; q < ge; q++) {
                                    if (*q == '(') ad++;
                                    else if (*q == ')') { if (ad == 0) { a1 = q; break; } ad--; }
                                }
                            }
                            if (*eq == '=' && n1 > n0 && n1 - n0 < 40 && a1 && a1 > a0 && a1 - a0 < 60 && bl < 200) {
                                snprintf(hint, sizeof(hint), "Aether has no optionals to unwrap: check the number with "
                                         "`let (%.*s, ok) = %s(%.*s);`, then `if !ok { %.*s%s }`.",
                                         (int)(n1 - n0), n0, isInt ? "try_parse_int" : "try_parse_real",
                                         (int)(a1 - a0), a0, bl, bi, semi);
                            } else {
                                snprintf(hint, sizeof(hint), "Aether has no optionals to unwrap: a number from a text is "
                                         "checked with `let (n, ok) = try_parse_int(t);`, then `if !ok { ... }`.");
                            }
                            useHint = hint;
                        } else if (cl > 0 && cl < 200 && bl < 200) {
                            /* Swift's `guard parts.count == 3 else`: the test
                             * in Aether's words, `length(parts) != 3`, not
                             * `!(parts.count == 3)` (a model tester's round
                             * 612, the `count` left for the next round). */
                            char cond[260];
                            aetherSwiftGuardTest(g0, cl, cond, sizeof(cond));
                            snprintf(hint, sizeof(hint), "write the opposite test, `if %s { %.*s%s }`.",
                                     cond, bl, bi, semi);
                            useHint = hint;
                        }
                    }
                }
                /* `import "fmt"`, `import math`: the hint's `use "module_name";`
                 * led to `use "fmt";`, a module that is not there (a model
                 * tester's Go series, checked ahead of round 457). */
                bool importWord = strcmp(fk->word, "import") == 0 || strcmp(fk->word, "include") == 0 ||
                                  strcmp(fk->word, "require") == 0 || strcmp(fk->word, "using") == 0 ||
                                  strcmp(fk->word, "from") == 0;
                if (importWord) {
                    ReaToken next = aetherPeekToken(p);
                    char lib[48] = "";
                    if (next.start && next.length > 0 && next.length < 40) {
                        const char *s = next.start;
                        int len = (int)next.length;
                        if (len >= 2 && (s[0] == '"' || s[0] == '<')) { s++; len -= 2; }
                        if (len > 0) snprintf(lib, sizeof(lib), "%.*s", len, s);
                    }
                    if (aetherIsForeignStdLib(lib)) {
                        snprintf(hint, sizeof(hint),
                                 "Aether's builtins need no import: leave out this line (`%.40s` is another "
                                 "language's library); `use \"name\";` is for a module file of your own.", lib);
                        useHint = hint;
                    } else if (strcmp(fk->word, "using") == 0 && strcmp(lib, "namespace") == 0) {
                        /* C++'s `using namespace std;` was told `use "module_name";`. */
                        useHint = "Aether has no namespaces, and its builtins need no import: leave out this line.";
                    }
                }
                /* `return 0, err` (Go, Python): several values, which Aether
                 * returns as one tuple (a model tester's Go series, checked
                 * ahead of round 464). */
                if (strcmp(fk->word, "return") == 0 && p->current.start) {
                    const char *a = p->current.start + p->current.length, *c;
                    while (*a == ' ' || *a == '\t') a++;
                    int depth = 0, commas = 0;
                    for (c = a; *c && *c != '\n' && c - a < 120; c++) {
                        if (*c == '"') { for (c++; *c && *c != '"' && *c != '\n'; c++) if (*c == '\\' && c[1]) c++; if (*c != '"') break; continue; }
                        if (*c == '(' || *c == '[' || *c == '{') depth++;
                        else if ((*c == ')' || *c == ']') && depth > 0) depth--;
                        else if (*c == '}' && depth == 0) break;
                        else if (*c == '}') depth--;
                        else if (*c == ';' && depth == 0) break;
                        else if (*c == ',' && depth == 0) commas++;
                    }
                    const char *e = c;
                    while (e > a && (e[-1] == ' ' || e[-1] == '\t')) e--;
                    if (commas > 0 && e > a && e - a < 100) {
                        snprintf(hint, sizeof(hint), "Aether returns with `ret`, and several values as one tuple: "
                                 "`ret (%.*s);`, in a function declared `-> (A, B)`.", (int)(e - a), a);
                        useHint = hint;
                    } else if (commas == 0 && e > a && e - a < 80 && *a != '.' &&
                               !memchr(a, '?', (size_t)(e - a))) {
                        /* the line's own value: `ret n * 2;` (a model tester's
                         * Swift series, walked ahead of round 606) */
                        bool tern = false;
                        for (const char *q = a; q + 4 <= e; q++)
                            if (strncmp(q, " if ", 4) == 0) { tern = true; break; }
                        if (!tern) {
                            snprintf(hint, sizeof(hint), "Aether returns with `ret`: write `ret %.*s;`.", (int)(e - a), a);
                            useHint = hint;
                        }
                    }
                }
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                                     detail, useHint);
                p->foreignReportedAt = p->current.start;
            }
            p->hadError = true;
            return NULL;
        }
    }
    /* Expression statement or assignment. */
    p->stmtStartAt = p->current.start;
    int exprLine = p->current.line;
    AST *expr = parseExpr(p);
    if (!expr) return NULL;
    if (aetherTailRejectJuxtaposed(p) || aetherTailRejectDiscarded(p, expr, exprLine)) {
        freeAST(expr);
        return NULL;
    }
    if (p->current.type == REA_TOKEN_SEMICOLON) {
        aetherAdvance(p);
    }
    if (expr->type == AST_ASSIGN) {
        return aetherLowerAssignStatement(p, expr);
    }
    if (aetherIsMapMutatorCall(expr)) {
        return aetherLowerMapMutatorStmt(p, expr);
    }
    AST *stmt = newASTNode(AST_EXPR_STMT, expr->token);
    setLeft(stmt, expr);
    return stmt;
}

/* Wraps parseStatementInner to flush any object literals hoisted while
 * parsing this statement's expressions (see the parsePrimary bare-object-
 * literal branch). Uses a mark/release pattern on p->pendingObjLits rather
 * than assuming the list is empty on entry: parseStatementInner recurses
 * into parseStatement for nested single-statement bodies (an unbraced `if`/
 * `loop` body), and each such nested call already flushes its own hoists
 * before returning here, so in practice the mark is always the count at
 * entry -- but marking explicitly keeps this correct regardless of that
 * nesting shape rather than relying on it.
 *
 * When hoists exist, the result is an AST_COMPOUND (i_val==1) containing the
 * flattened hoisted var-decl/field-assign statements followed by the real
 * statement, in that order -- parseBlock already knows how to splice an
 * i_val==1 compound's children in as siblings (used for the let-position
 * object-literal expansion), so this composes with zero changes there. */
AST *parseStatement(AetherParser *p) {
    int mark = p->pendingObjLitCount;
    int callBase = p->stmtCallBase, callCount = p->stmtCallCount;
    p->stmtCallBase = p->stmtCallCount;
    AST *stmt = parseStatementInner(p);
    p->stmtCallCount = callCount;
    p->stmtCallBase = callBase;
    /* W4-47: literal arguments of a statement-level call, bound to temps that
     * run after this statement's other hoists (they may reference them). */
    AST *argHoists = aetherHoistCallLiteralArgs(p, stmt);
    if (argHoists) pushPendingObjLit(p, argHoists);
    AST *wrapper = aetherTakePendingHoists(p, mark);
    if (!wrapper) {
        return stmt;
    }
    wrapper->i_val = 1;
    /* `stmt` may itself be a declaration-group splice (i_val==1) -- e.g. the
     * let-position concat/append/object-init expansions, which put the new
     * variable's decl inside that compound. Flatten it in rather than nesting
     * it, exactly as the hoists above are flattened: parseBlock only splices
     * ONE level, so a splice compound nested under this wrapper would survive
     * as a real block and scope the declared variable away from the following
     * statements. That is what broke `let r: Int[] = a[1..3] + b;` -- the slice
     * hoist forced this wrapper to exist, the concat splice became its child,
     * and every later use of `r` reported "[SCOPE-001] identifier 'r' not in
     * scope". Either half alone is fine; only the combination nests. */
    if (stmt) {
        if (stmt->type == AST_COMPOUND && stmt->i_val == 1) {
            for (int i = 0; i < stmt->child_count; i++) {
                if (stmt->children[i]) addChild(wrapper, stmt->children[i]);
                stmt->children[i] = NULL;
            }
            stmt->child_count = 0;
            freeAST(stmt);
        } else {
            addChild(wrapper, stmt);
        }
    }
    return wrapper;
}

AST *parseBlock(AetherParser *p) {
    bool isIfBody = g_aetherNextBlockIsIfBody;
    g_aetherNextBlockIsIfBody = false;
    if (p->current.type != REA_TOKEN_LEFT_BRACE) return NULL;
    int openLine = p->current.line;
    int openIndent = aetherLineIndent(p->lexer.source, p->current.start);
    int bodyIndent = -1;
    aetherAdvance(p); /* consume '{' */
    if (g_aetherOpenBlockDepth == 0) {
        g_aetherMarginFnLine = 0;
        g_aetherSlipLine = g_aetherSlipOpenLine = g_aetherSlipCloseLine = 0;
    }
    if (g_aetherOpenBlockDepth >= 0 && g_aetherOpenBlockDepth < AETHER_OPEN_BLOCKS_MAX)
        g_aetherOpenBlockLines[g_aetherOpenBlockDepth] = openLine;
    g_aetherOpenBlockDepth++;
    AST *block = newASTNode(AST_COMPOUND, NULL);
    while (p->current.type != REA_TOKEN_RIGHT_BRACE && p->current.type != REA_TOKEN_EOF) {
        int col = aetherTokenStartsLine(p->lexer.source, p->current.start);
        if (col >= 0 && p->current.line > openLine) {
            if (bodyIndent < 0)
                bodyIndent = col;
            else if (!g_aetherSlipLine && openIndent >= 0 && bodyIndent > openIndent && col <= openIndent) {
                g_aetherSlipLine = p->current.line;
                g_aetherSlipOpenLine = openLine;
                g_aetherSlipCloseLine = 0;
            }
        }
        if (!g_aetherMarginFnLine && isAetherKeyword(&p->current, "fn") && p->current.start &&
            (p->current.start == p->lexer.source || p->current.start[-1] == '\n')) {
            ReaToken nameTok = aetherPeekToken(p);
            g_aetherMarginFnLine = p->current.line;
            snprintf(g_aetherMarginFnName, sizeof(g_aetherMarginFnName), "%.*s",
                     nameTok.length > 40 ? 40 : (int)nameTok.length, nameTok.start ? nameTok.start : "");
        }
        AST *stmt = parseStatement(p);
        if (!stmt) {
            /* A NULL statement with no reported error means the parser stalled
             * on a token it cannot start a statement with. Silently breaking
             * here used to truncate the rest of the block; make it a hard
             * SYN-001 instead. */
            if (!p->hadError) {
                const char *at = p->current.start ? p->current.start : "";
                /* `if c { ... else if d:` with the `}` missing: "this `else` has
                 * no `if` before it" when one is right above (a model tester's
                 * round 409). */
                bool elseInIfBody = isIfBody && p->current.type == REA_TOKEN_ELSE;
                bool elseIfNext = elseInIfBody && aetherPeekToken(p).type == REA_TOKEN_IF;
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                        "unexpected token in block; expected a statement.",
                        strncmp(at, "--", 2) == 0 && isspace((unsigned char)at[2])
                            ? "a comment starts with `//`."
                        : elseIfNext
                            ? "close the `if` body with `}` before the `else`: `} else if c { ... }`."
                        : elseInIfBody
                            ? "close the `if` body with `}` before the `else`: `} else { ... }`."
                        : p->current.type == REA_TOKEN_ELSE
                            ? "this `else` has no `if` before it: an `if` takes one `else`, the last."
                        : strncmp(at, "++", 2) == 0 || strncmp(at, "--", 2) == 0
                            ? "Aether has no `++` or `--`: write `x += 1;` or `x -= 1;`."
                            : NULL);
                p->hadError = true;
            }
            break;
        }
        /* Splice a declaration-group wrapper (object-init expansion, i_val==1) so
         * its var-decl + field assignments become siblings of this block -- the
         * flat shape the rewriter emits, keeping the new variable in scope for
         * later statements. */
        if (stmt->type == AST_COMPOUND && stmt->i_val == 1) {
            for (int i = 0; i < stmt->child_count; i++) {
                if (stmt->children[i]) addChild(block, stmt->children[i]);
                stmt->children[i] = NULL;
            }
            stmt->child_count = 0;
            freeAST(stmt);
            continue;
        }
        addChild(block, stmt);
    }
    if (p->current.type == REA_TOKEN_RIGHT_BRACE) {
        if (g_aetherSlipOpenLine == openLine && g_aetherSlipLine && !g_aetherSlipCloseLine)
            g_aetherSlipCloseLine = p->current.line;
        aetherAdvance(p);
    } else if (!p->hadError) {
        char msg[200];
        /* The indentation says which `}` is missing: the head line named only
         * the outermost block, and a `}` added at the foot compiled with the
         * second loop inside the first, printing wrong counts (a model
         * tester's round 562 asked about it). */
        if (g_aetherSlipLine && g_aetherSlipOpenLine && g_aetherSlipOpenLine != openLine)
            snprintf(msg, sizeof(msg),
                     "expected '}' to close block (opened at line %d); by the indentation, the `}` missing is "
                     "the one of line %d's block, above line %d, not one at the end.",
                     openLine, g_aetherSlipOpenLine, g_aetherSlipLine);
        else
            snprintf(msg, sizeof(msg), "expected '}' to close block (opened at line %d).", openLine);
        /* Several blocks open, or a left-margin `fn` inside them: say where. */
        char hint[720];
        char lines[240];
        hint[0] = '\0';
        int depth = aetherOpenBlocksList(lines, sizeof(lines));
        if (depth > 1) {
            size_t used = (size_t)snprintf(hint, sizeof(hint), "%d blocks are still open at the end: %s.",
                                           depth, lines);
            if (g_aetherMarginFnLine && used < sizeof(hint))
                snprintf(hint + used, sizeof(hint) - used,
                         " `fn %s` on line %d starts at the left margin inside them: their `}`s belong above it.",
                         g_aetherMarginFnName, g_aetherMarginFnLine);
        } else if (g_aetherMarginFnLine) {
            snprintf(hint, sizeof(hint),
                     "`fn %s` on line %d starts at the left margin inside this block: its `}` belongs above it.",
                     g_aetherMarginFnName, g_aetherMarginFnLine);
        }
        const char *slip = aetherIndentSlipNote();
        if (*slip) {
            size_t used = strlen(hint);
            snprintf(hint + used, sizeof(hint) - used, "%s", used ? slip : slip + 1);
        }
        /* `loop line in lines {` above C#'s own `{` on the next line: two
         * blocks opened where one was meant (a model tester's round 586). */
        if (!hint[0]) aetherDoubledBraceNote(p->lexer.source, hint, sizeof(hint));
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser", msg,
                             hint[0] ? hint : NULL);
        p->hadError = true;
    }
    if (g_aetherOpenBlockDepth > 0) g_aetherOpenBlockDepth--;
    return block;
}

/* ------------------------------------------------------------------ */
/* Function declarations                                               */
/* ------------------------------------------------------------------ */

static void aetherFreePending(AetherPendingContracts *pending) {
    if (!pending) return;
    free(pending->preExpr);
    free(pending->postExpr);
    pending->preExpr = NULL;
    pending->postExpr = NULL;
    pending->isPure = 0;
    pending->costLine = 0;
}

/* Parse a parenthesized type list `(T, U, ...)` (a tuple type) from the raw text
 * span [start,end). On success fills `*outItems` with malloc'd Aether type-name
 * strings (caller frees) and returns true. Returns false if the span is not a
 * tuple type (e.g. a scalar like `Int`, or `()`), mirroring translate.c
 * parseTupleTypeList: requires a leading '(' and at least one ',' inside. */
static bool parseTupleTypeList(const char *start, const char *end,
                              char ***outItems, size_t *outCount) {
    if (!start || !end || end <= start) return false;
    while (start < end && isspace((unsigned char)*start)) start++;
    const char *tail = end;
    while (tail > start && isspace((unsigned char)tail[-1])) tail--;
    if (tail - start < 2 || *start != '(' || tail[-1] != ')') return false;
    const char *inner = start + 1;
    const char *innerEnd = tail - 1;

    char **items = NULL;
    size_t count = 0, cap = 0;
    const char *cursor = inner;
    int depth = 0;
    bool sawComma = false;
    const char *segStart = cursor;
    while (cursor <= innerEnd) {
        char c = (cursor < innerEnd) ? *cursor : ',';
        if (cursor < innerEnd && (c == '(' || c == '[')) depth++;
        else if (cursor < innerEnd && (c == ')' || c == ']')) depth--;
        if ((cursor == innerEnd) || (c == ',' && depth == 0)) {
            if (cursor < innerEnd) sawComma = true;
            const char *s = segStart, *e = cursor;
            while (s < e && isspace((unsigned char)*s)) s++;
            while (e > s && isspace((unsigned char)e[-1])) e--;
            if (e <= s) { /* empty segment -> not a valid tuple type */
                for (size_t i = 0; i < count; i++) free(items[i]);
                free(items);
                return false;
            }
            if (count == cap) {
                size_t nc = cap ? cap * 2 : 4;
                char **ni = (char **)realloc(items, nc * sizeof(char *));
                if (!ni) { for (size_t i = 0; i < count; i++) free(items[i]); free(items); return false; }
                items = ni; cap = nc;
            }
            char *seg = (char *)malloc((size_t)(e - s) + 1);
            if (!seg) { for (size_t i = 0; i < count; i++) free(items[i]); free(items); return false; }
            memcpy(seg, s, (size_t)(e - s));
            seg[e - s] = '\0';
            items[count++] = seg;
            segStart = cursor + 1;
        }
        cursor++;
    }
    if (!sawComma || count < 2) {
        for (size_t i = 0; i < count; i++) free(items[i]);
        free(items);
        return false;
    }
    *outItems = items;
    *outCount = count;
    return true;
}

/* W4-25: tuple annotations. Exported wrapper over parseTupleTypeList. */
bool aetherParseTupleTypeList(const char *start, const char *end, char ***outItems,
                              size_t *outCount) {
    return parseTupleTypeList(start, end, outItems, outCount);
}

/* One annotated tuple item against a signature item: same name, or two
 * spellings of one builtin type (`Float` / `Real`), with the same `[]` rank. */
static bool aetherTupleItemMatches(const char *a, const char *b) {
    if (!a || !b) return false;
    if (strcasecmp(a, b) == 0) return true;
    int ra = aetherTypeNameRank(a), rb = aetherTypeNameRank(b);
    if (ra != rb) return false;
    size_t la = strlen(a) - 2 * (size_t)ra, lb = strlen(b) - 2 * (size_t)rb;
    VarType va = TYPE_UNKNOWN, vb = TYPE_UNKNOWN;
    const char *na = NULL, *nb = NULL;
    return mapAetherType(a, la, &na, &va) && mapAetherType(b, lb, &nb, &vb) && va == vb;
}

bool aetherTupleItemsMatch(char **ann, size_t annCount, char **sig, size_t sigCount) {
    if (annCount != sigCount) return false;
    for (size_t i = 0; i < annCount; i++)
        if (!aetherTupleItemMatches(ann[i], sig[i])) return false;
    return true;
}

/* "(Int, Text)" into buf. */
const char *aetherFormatTupleItems(char **items, size_t count, char *buf, size_t n) {
    size_t used = (size_t)snprintf(buf, n, "(");
    for (size_t i = 0; i < count && used < n; i++)
        used += (size_t)snprintf(buf + used, n - used, "%s%s", i ? ", " : "", items[i]);
    if (used < n) snprintf(buf + used, n - used, ")");
    return buf;
}

void aetherFreeTupleItems(char **items, size_t count) {
    for (size_t i = 0; i < count; i++) free(items[i]);
    free(items);
}

/* TUP-001's hint: a record with the tuple's own item types, `(Int, Real)[]` ->
 * `type Pair { a: Int; b: Real; }` (a model tester's round 398: it always said
 * `b: Int`). `ts` is the `(`; the end is found here. Int fields when the item
 * types cannot be read. */
static void aetherTupleRecordHint(const char *ts, const char *then, char *buf, size_t n) {
    char fields[200];
    size_t used = 0;
    fields[0] = '\0';
    const char *te = ts;
    int depth = 0;
    while (te && *te && *te != '\n') {
        if (*te == '(') depth++;
        else if (*te == ')' && --depth == 0) { te++; break; }
        te++;
    }
    char **items = NULL;
    size_t count = 0;
    if (ts && depth == 0 && aetherParseTupleTypeList(ts, te, &items, &count) &&
        count >= 2 && count <= 8) {
        for (size_t i = 0; i < count && used < sizeof(fields); i++)
            used += (size_t)snprintf(fields + used, sizeof(fields) - used, "%c: %s; ",
                                     (char)('a' + i), items[i]);
    }
    if (items) aetherFreeTupleItems(items, count);
    if (!fields[0] || used >= sizeof(fields))
        snprintf(fields, sizeof(fields), "a: Int; b: Int; ");
    snprintf(buf, n, "use a record: `type Pair { %s}`, then %s", fields, then);
}

/* A tuple type where only a return type may have one: a parameter, a record
 * field, an array element. TUP-001 instead of a generic SYN-001 (and, for a
 * parameter, the cascade into "must declare an explicit return type"). */
static bool aetherRejectTupleTypeHere(AetherParser *p, const char *where) {
    if (p->current.type != REA_TOKEN_LEFT_PAREN) return false;
    char detail[160];
    char hint[320];
    snprintf(detail, sizeof(detail),
             "tuple types are return types only; a %s cannot have one.", where);
    aetherTupleRecordHint(p->current.start, "`Pair` here", hint, sizeof(hint));
    reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "tuple", detail, hint);
    p->hadError = true;
    return true;
}

/* Does the source text at `c`, where a type belongs, spell a function type?
 * `fn (Int) -> Bool`, `(Int) -> Bool`, `Int -> Bool`, `Fn(Int)`, a bare `fn`.
 * Reads the rest of the physical line only. */
static bool aetherTextIsFunctionType(const char *c) {
    static const char *const names[] = {"fn", "Fn", "func", "Func", "function", "Function",
                                        "Callable", "lambda", NULL};
    const char *start = c;
    if (*c == '(') {
        int depth = 0;
        for (; *c && *c != '\n'; c++) {
            if (*c == '(') depth++;
            else if (*c == ')' && --depth == 0) { c++; break; }
        }
        if (depth != 0) return false;
    } else if (isalpha((unsigned char)*c) || *c == '_') {
        while (isalnum((unsigned char)*c) || *c == '_') c++;
        size_t len = (size_t)(c - start);
        const char *next = c;
        while (*next == ' ' || *next == '\t') next++;
        for (int i = 0; names[i]; i++) {
            if (strlen(names[i]) != len || strncmp(names[i], start, len) != 0) continue;
            if (i == 0 || *next == '(' || (*next == '[' && next[1] != ']')) return true;
        }
        /* `Int[] -> Bool`, `Map[Text, Int] -> Bool`. */
        while (*c == '[') {
            while (*c && *c != '\n' && *c != ']') c++;
            if (*c != ']') return false;
            c++;
        }
    } else {
        return false;
    }
    while (*c == ' ' || *c == '\t') c++;
    return c[0] == '-' && c[1] == '>';
}

/* `[]Int`, `List<Int>`, `Array[Int]`: another language's list type. */
static bool aetherRejectForeignListType(AetherParser *p) {
    static const char *const names[] = {"List", "Array", "Vec", "Vector", "Seq", "Slice", "list", "array", NULL};
    const char *at = p->current.start;
    if (!at || p->forwardScan) return false;
    /* Rust's `Option<Player>` and `Result<i32, String>`, "missing operator or
     * `=` between `Option` and `<`?" or "unexpected token '<'" until now (a
     * model tester's Rust series, checked ahead of round 488). */
    if ((strncmp(at, "Option<", 7) == 0 || strncmp(at, "Result<", 7) == 0) && p->lexer.source) {
        bool isResult = at[0] == 'R';
        const char *in = at + 7;
        while (*in == ' ' || *in == '\t') in++;
        int inLen = 0;
        while (inLen < 40 && (isalnum((unsigned char)in[inLen]) || in[inLen] == '_')) inLen++;
        int depth = 0;
        const char *close = NULL;
        for (const char *c = at + 6; *c && *c != '\n' && c - at < 100; c++) {
            if (*c == '<') depth++;
            else if (*c == '>' && --depth == 0) { close = c; break; }
        }
        /* The name the type belongs to: `best: Option<...>`, after `let` or
         * not; none for a return type. */
        const char *b = at;
        while (b > p->lexer.source && (b[-1] == ' ' || b[-1] == '\t')) b--;
        char name[48] = "";
        bool isLet = false;
        if (b > p->lexer.source && b[-1] == ':') {
            const char *ne = b - 1;
            while (ne > p->lexer.source && (ne[-1] == ' ' || ne[-1] == '\t')) ne--;
            const char *ns = ne;
            while (ns > p->lexer.source && (isalnum((unsigned char)ns[-1]) || ns[-1] == '_')) ns--;
            if (ne > ns && ne - ns < 40) {
                snprintf(name, sizeof(name), "%.*s", (int)(ne - ns), ns);
                const char *k = ns;
                while (k > p->lexer.source && (k[-1] == ' ' || k[-1] == '\t')) k--;
                if (k - p->lexer.source >= 3 && strncmp(k - 3, "let", 3) == 0) isLet = true;
                else if (k - p->lexer.source >= 7 && strncmp(k - 7, "let mut", 7) == 0) isLet = true;
            }
        }
        char detail[180], hint[360];
        if (close)
            snprintf(detail, sizeof(detail), "`%.*s` is Rust's, and Aether has no %s type.",
                     (int)(close + 1 - at), at, isResult ? "Result" : "Option");
        else
            snprintf(detail, sizeof(detail), "`%s<...>` is Rust's, and Aether has no %s type.",
                     isResult ? "Result" : "Option", isResult ? "Result" : "Option");
        const char *scalar = inLen > 0 ? aetherForeignTypeWord(in, inLen) : NULL;
        bool record = inLen > 0 && !scalar && isupper((unsigned char)in[0]);
        const char *sc = scalar ? scalar : "Int";
        const char *art = sc[0] == 'I' ? "an" : "a";
        if (isResult || (!name[0] && !record)) {
            snprintf(hint, sizeof(hint), "return a tuple whose Bool says it worked, `-> (%s, Bool)`, the way "
                     "`try_parse_int(t)` gives `(Int, Bool)`.", record ? "Int" : sc);
            if (record)
                snprintf(hint, sizeof(hint), "return a tuple whose Bool says it worked, `-> (%.*s, Bool)`, the way "
                         "`try_parse_int(t)` gives `(Int, Bool)`.", inLen, in);
        } else if (record && isLet) {
            snprintf(hint, sizeof(hint), "a record may be `nil`: `let %s: %.*s = nil;`, tested with `%s != nil`.",
                     name, inLen, in, name);
        } else if (record && name[0]) {
            snprintf(hint, sizeof(hint), "a record may be `nil`: write `%s: %.*s` and pass `nil` for none, tested "
                     "with `%s != nil`.", name, inLen, in, name);
        } else if (record) {
            snprintf(hint, sizeof(hint), "a record may be `nil`: return `%.*s`, with `nil` for none, tested with "
                     "`!= nil`.", inLen, in);
        } else {
            snprintf(hint, sizeof(hint), "%s %s is never nil: keep a Bool beside it, `let found = false;`, and set "
                     "it with the value.", art, sc);
        }
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
        p->hadError = true;
        return true;
    }
    const char *inner = NULL;
    if (at[0] == '[' && at[1] == ']') {
        inner = at + 2;
    } else {
        for (int i = 0; names[i] && !inner; i++) {
            size_t len = strlen(names[i]);
            if (strncmp(at, names[i], len) != 0) continue;
            if (at[len] == '<' || (at[len] == '[' && isalpha((unsigned char)at[len + 1]))) inner = at + len + 1;
        }
    }
    /* Rust's `Vec<&str>`: the element type after its borrow. */
    if (inner && *inner == '&') inner++;
    if (!inner || !isalpha((unsigned char)*inner)) return false;
    int n = 0;
    while (isalnum((unsigned char)inner[n]) || inner[n] == '_') n++;
    char hint[120];
    /* `Vec<i32>` was told `i32[]`, a type Aether does not have (a model
     * tester's Rust series, checked ahead of round 485). */
    const char *elem = aetherForeignTypeWord(inner, n);
    if (elem)
        snprintf(hint, sizeof(hint), "write `%s[]`.", elem);
    else
        snprintf(hint, sizeof(hint), "write `%.*s[]`.", n > 50 ? 50 : n, inner);
    reportAetherAstErrorWithCode(p->current.line, "SYN-001",
                                 "the type of a list is the type of its values and then `[]`.", hint);
    p->hadError = true;
    return true;
}

/* FUNC-001 for a function type in a declaration (a model tester, 2026-12-02):
 * `less: fn (Rec, Rec) -> Bool` was "expected ')' to close parameter list" and
 * `less: (Rec, Rec) -> Bool` advice to make the tuple a record. `what` is the
 * rest of "a function is not a value: ". */
static bool aetherRejectFunctionTypeHere(AetherParser *p, const char *what) {
    if (!p->current.start || !aetherTextIsFunctionType(p->current.start)) return false;
    char detail[200];
    snprintf(detail, sizeof(detail), "a function is not a value: %s.", what);
    reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "nested-fn", detail,
                         "pass a value that says which one to use, such as a `Bool` or a "
                         "`Text`, and branch with `if` to call each by its name.");
    p->hadError = true;
    return true;
}

/* Advance the lexer past the remainder of the physical line that contains
 * `p->current` (used after capturing an `@`-annotation's raw expression text).
 * Resets the token FIFO and re-primes `current` on the next line. */
static void aetherResyncToNextLine(AetherParser *p) {
    const char *src = p->lexer.source;
    /* p->current.start points into the source; walk to the next newline. */
    const char *at = p->current.start;
    /* Guard: if start is NULL (synthetic), fall back to lexer pos. */
    if (!at) at = src + p->lexer.pos;
    const char *nl = at;
    while (*nl && *nl != '\n') nl++;
    size_t newPos = (size_t)((*nl == '\n') ? (nl + 1 - src) : (nl - src));
    p->lexer.pos = newPos;
    if (*nl == '\n') p->lexer.line++;
    p->queueHead = 0;
    p->queueCount = 0;
    aetherAdvance(p);
}

/* Return a pointer to the start of an unquoted `//` line comment within
 * [start, lineEnd), or lineEnd if there is none. String ("...") and char
 * ('...') literals -- honoring backslash escapes -- are skipped so a `//`
 * inside a literal (e.g. `result != "http://x"`) is not mistaken for a
 * comment. This mirrors the literal/comment handling in semantic.c's
 * sanitizeAetherSourceForSemanticScan, keeping the parser's raw contract-text
 * capture in step with the comment-sanitized text the semantic layer scans. */
static const char *aetherAnnotationExprEnd(const char *start, const char *lineEnd) {
    const char *c = start;
    while (c < lineEnd) {
        if (*c == '"' || *c == '\'') {
            char quote = *c++;
            while (c < lineEnd && *c != quote) {
                c += (*c == '\\' && c + 1 < lineEnd) ? 2 : 1;
            }
            if (c < lineEnd) c++; /* consume the closing quote */
            continue;
        }
        if (*c == '/' && c + 1 < lineEnd && c[1] == '/') {
            return c;
        }
        c++;
    }
    return lineEnd;
}

/* Collect a run of `@pre`/`@post`/`@pure`/`@cost` annotation lines that precede a
 * `fn`/method decl into `p->pending`. The shared Rea lexer yields `@` as
 * REA_TOKEN_UNKNOWN("@"); we read the directive identifier, then capture the rest
 * of the physical line as the raw contract expression (alias/method-scope/tuple
 * rewriting happens when the guard is built). `@pure`/`@cost` carry no codegen --
 * the semantic layer validates them on the source text -- so we just skip them.
 * Detached/empty/misplaced annotations are diagnosed by semantic.c; here we are
 * permissive so the parser produces an AST and the text-based checks fire. */
/* A contract written after a signature, on its line (`fn half(n: Int) -> Int
 * @pre n > 0 {`) or between it and the `{` line, was told to "join clauses
 * with &&" or that it "must annotate the next function declaration" (a model
 * tester, 2026-11-30): the signature had already parsed as a declaration with
 * no body. `at` is the annotation's `@`. Returns true when it reported. */
static bool aetherReportContractAfterSignature(AetherParser *p, const char *at,
                                               const char *directive, size_t dlen) {
    const char *src = p->lexer.source;
    if (!src || !at || at <= src || p->forwardScan) return false;
    const char *ls = at;
    while (ls > src && ls[-1] != '\n') ls--;
    const char *sig = NULL, *sigEnd = NULL;
    const char *b = ls;
    while (b < at && (*b == ' ' || *b == '\t')) b++;
    if (b < at) {
        sig = b; /* text before the `@` on its own line */
        sigEnd = at;
    } else {
        const char *e = ls; /* one past the previous line's end */
        while (e > src) {
            e--; /* at that line's '\n' */
            const char *s = e;
            while (s > src && s[-1] != '\n') s--;
            const char *t = s;
            while (t < e && (*t == ' ' || *t == '\t' || *t == '\r')) t++;
            if (t < e) { sig = t; sigEnd = e; break; }
            e = s;
        }
    }
    if (!sig) return false;
    const char *f = sig;
    if (sigEnd - f > 7 && strncmp(f, "export", 6) == 0 && isspace((unsigned char)f[6])) {
        f += 6;
        while (f < sigEnd && isspace((unsigned char)*f)) f++;
    }
    if (!(sigEnd - f > 3 && strncmp(f, "fn", 2) == 0 && isspace((unsigned char)f[2]))) return false;
    for (const char *c = f; c < sigEnd; c++) {
        if (*c == '{' || *c == '}' || *c == ';' || (*c == '/' && c + 1 < sigEnd && c[1] == '/'))
            return false;
    }
    const char *n = f + 2;
    while (n < sigEnd && isspace((unsigned char)*n)) n++;
    const char *ne = n;
    while (ne < sigEnd && (isalnum((unsigned char)*ne) || *ne == '_' || *ne == '.')) ne++;
    if (ne == n) return false;
    int nameLen = (int)(ne - n) > 60 ? 60 : (int)(ne - n);
    int dl = (int)dlen > 8 ? 8 : (int)dlen;
    char detail[256];
    char hint[256];
    snprintf(detail, sizeof(detail),
             "@%.*s comes after the signature of `fn %.*s`: a contract goes on its own line "
             "directly above the `fn` line.", dl, directive, nameLen, n);
    snprintf(hint, sizeof(hint),
             "move the @%.*s line up, above `fn %.*s(...)`, and end the signature with `{`.",
             dl, directive, nameLen, n);
    reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "contract", detail, hint);
    p->hadError = true;
    return true;
}

/* Is a contract's text `{ ... }` or an unclosed `{ ...`? A map literal that is
 * compared, `{"a": 1} != m`, is an expression and stays one. */
static bool aetherContractAllInBraces(const char *text) {
    if (text[0] != '{') return false;
    int depth = 0;
    bool inText = false;
    for (const char *c = text; *c; c++) {
        if (inText) {
            if (*c == '\\' && c[1]) c++;
            else if (*c == '"') inText = false;
        } else if (*c == '"') {
            inText = true;
        } else if (*c == '{') {
            depth++;
        } else if (*c == '}' && --depth == 0) {
            c++;
            while (isspace((unsigned char)*c) || *c == ';') c++;
            return *c == '\0';
        }
    }
    return true;
}

/* The operator a contract's text ends with (`@pre a > 0 &&`), or NULL. */
static const char *aetherContractOpenOperator(const char *text) {
    static const char *const ops[] = {"&&", "||", "==", "!=", "<=", ">=", "<", ">", "+", "-", "*", "/", NULL};
    size_t n = strlen(text);
    for (int i = 0; ops[i]; i++) {
        size_t k = strlen(ops[i]);
        if (n >= k && strcmp(text + n - k, ops[i]) == 0) return ops[i];
    }
    return NULL;
}

static void collectPendingAnnotations(AetherParser *p) {
    p->pendingAnnotCount = 0;
    while (p->current.type == REA_TOKEN_UNKNOWN &&
           p->current.length == 1 && p->current.start && p->current.start[0] == '@') {
        const char *lineStart = p->current.start;          /* at the '@' */
        const char *lineEnd = lineStart;
        while (*lineEnd && *lineEnd != '\n') lineEnd++;
        /* Identify directive: skip '@', read the keyword. */
        const char *d = lineStart + 1;
        const char *dEnd = d;
        while (dEnd < lineEnd && (isalnum((unsigned char)*dEnd) || *dEnd == '_')) dEnd++;
        size_t dlen = (size_t)(dEnd - d);
        if (p->pendingAnnotCount == 0 && aetherReportContractAfterSignature(p, lineStart, d, dlen)) {
            return;
        }
        /* Record the first annotation of this run for a possible detached-annotation
         * diagnostic (ANN-001), emitted by the caller if no `fn` follows. */
        if (p->pendingAnnotCount == 0) {
            size_t n = dlen < sizeof(p->pendingAnnotName) - 1 ? dlen : sizeof(p->pendingAnnotName) - 1;
            memcpy(p->pendingAnnotName, d, n);
            p->pendingAnnotName[n] = '\0';
            p->pendingAnnotLine = p->current.line;
            p->pendingAnnotEmpty = false;
        }
        p->pendingAnnotCount++;
        /* Raw expression = trimmed remainder of the line after the directive,
         * stopping at a trailing `//` line comment so comment text is never
         * lowered into the contract guard. A `//` inside a string literal is
         * preserved. */
        const char *exprStart = dEnd;
        while (exprStart < lineEnd && isspace((unsigned char)*exprStart)) exprStart++;
        const char *exprEnd = aetherAnnotationExprEnd(exprStart, lineEnd);
        if (exprEnd < lineEnd) {
            /* `@pre n // 2 > 0` lowered to `@pre n`: judge the comment (DIV-002). */
            const char *tail = exprEnd;
            while (tail > exprStart && isspace((unsigned char)tail[-1])) tail--;
            if (tail > exprStart && (isalnum((unsigned char)tail[-1]) || tail[-1] == '_' ||
                                     tail[-1] == ')' || tail[-1] == ']'))
                aetherJudgeSlashComment(p, exprEnd, p->current.line);
        }
        while (exprEnd > exprStart && isspace((unsigned char)exprEnd[-1])) exprEnd--;
        char *exprText = NULL;
        if (exprEnd > exprStart) {
            exprText = (char *)malloc((size_t)(exprEnd - exprStart) + 1);
            if (exprText) {
                memcpy(exprText, exprStart, (size_t)(exprEnd - exprStart));
                exprText[exprEnd - exprStart] = '\0';
            }
        }
        /* `@post { result > 0 }`, another language's form (archived model
         * programs, 2026-12-02): the text went to the guard parse as a map
         * literal, and the error landed on the next `fn`. */
        if (exprText && aetherContractAllInBraces(exprText) &&
            ((dlen == 3 && strncmp(d, "pre", 3) == 0) || (dlen == 4 && strncmp(d, "post", 4) == 0))) {
            const char *in = exprText + 1;
            while (*in && isspace((unsigned char)*in)) in++;
            size_t n = strlen(in);
            while (n > 0 && (isspace((unsigned char)in[n - 1]) || in[n - 1] == ';')) n--;
            if (n > 0 && in[n - 1] == '}') n--;
            while (n > 0 && (isspace((unsigned char)in[n - 1]) || in[n - 1] == ';')) n--;
            if (n > 60) n = 0;
            char detail[120], hint[160];
            snprintf(detail, sizeof(detail), "a @%.*s condition is not written in braces.", (int)dlen, d);
            snprintf(hint, sizeof(hint), "write the condition after @%.*s on its own line: `@%.*s %.*s`.",
                     (int)dlen, d, (int)dlen, d, n > 0 ? (int)n : 10,
                     n > 0 ? in : dlen == 3 ? "amount > 0" : "result > 0");
            if (!p->forwardScan)
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "contract",
                                     detail, hint);
            p->hadError = true;
            free(exprText);
            return;
        }
        bool isContract = (dlen == 3 && strncmp(d, "pre", 3) == 0) ||
                          (dlen == 4 && strncmp(d, "post", 4) == 0);
        if (isContract && !exprText && p->pendingAnnotCount == 1) p->pendingAnnotEmpty = true;
        /* `@pre a > 0 &&` with the rest on the next line. */
        const char *openOp = isContract && exprText ? aetherContractOpenOperator(exprText) : NULL;
        if (openOp) {
            char detail[160], hint[160];
            snprintf(detail, sizeof(detail), "a @%.*s condition is one line, and this one ends with `%s`.",
                     (int)dlen, d, openOp);
            snprintf(hint, sizeof(hint), "write the whole condition on the @%.*s line, or use one @%.*s "
                     "line for each part.", (int)dlen, d, (int)dlen, d);
            if (!p->forwardScan)
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "contract",
                                     detail, hint);
            p->hadError = true;
            free(exprText);
            return;
        }
        if (dlen == 3 && strncmp(d, "pre", 3) == 0 && p->pending.preLine == 0)
            p->pending.preLine = p->current.line;
        if (dlen == 4 && strncmp(d, "post", 4) == 0 && p->pending.postLine == 0)
            p->pending.postLine = p->current.line;
        if (dlen == 3 && strncmp(d, "pre", 3) == 0) {
            if (aetherCheckContractClauseEnd(p, "pre", exprText, p->current.line)) {
                free(exprText);
                return;
            }
            p->pending.preExpr = appendContractExprText(p->pending.preExpr, exprText);
        } else if (dlen == 4 && strncmp(d, "post", 4) == 0) {
            if (aetherCheckContractClauseEnd(p, "post", exprText, p->current.line)) {
                free(exprText);
                return;
            }
            p->pending.postExpr = appendContractExprText(p->pending.postExpr, exprText);
        } else if (dlen == 4 && strncmp(d, "pure", 4) == 0) {
            /* @pure has no codegen, but the fact is recorded on the upcoming fn
             * decl so the AST purity checks (ANN-001) know which functions are
             * pure. */
            p->pending.isPure = 1;
        } else if (dlen == 4 && strncmp(d, "cost", 4) == 0 && exprText && p->pending.costLine == 0) {
            /* @cost stays decorative unless the run asks for --check-cost (D118);
             * semantic.c validates the form, so this reads it leniently. */
            const char *c = exprText;
            while (*c == ' ' || *c == '\t') c++;
            if (isdigit((unsigned char)*c)) {
                long long n = 0;
                while (isdigit((unsigned char)*c) && n < 1000000000000LL) n = n * 10 + (*c++ - '0');
                while (*c == ' ' || *c == '\t') c++;
                size_t ul = 0;
                while (isalpha((unsigned char)c[ul]) && ul + 1 < sizeof(p->pending.costUnit)) ul++;
                memcpy(p->pending.costUnit, c, ul);
                p->pending.costUnit[ul] = '\0';
                p->pending.costN = n;
                p->pending.costMs = strcmp(p->pending.costUnit, "ms") == 0 ? n
                                    : strcmp(p->pending.costUnit, "s") == 0 ? n * 1000 : -1;
                p->pending.costLine = p->current.line;
            }
        }
        /* `@pure fn fb() -> Bool { ret true; }` on one line: the resync below
         * skipped the rest of the line, so `fb` was never declared and the
         * @pure fell on the next fn, `main`, which was then faulted for its
         * println, after two "@pure does not take arguments" (a model tester,
         * 2026-12-01). @pre/@post have this case in aetherCheckContractClauseEnd. */
        if (exprText && ((dlen == 4 && strncmp(d, "pure", 4) == 0) ||
                         (dlen == 4 && strncmp(d, "cost", 4) == 0))) {
            const char *f = exprText;
            if (strncmp(f, "export", 6) == 0 && isspace((unsigned char)f[6])) {
                f += 6;
                while (*f && isspace((unsigned char)*f)) f++;
            }
            if (strncmp(f, "fn", 2) == 0 && isspace((unsigned char)f[2])) {
                const char *n = f + 2;
                while (*n && isspace((unsigned char)*n)) n++;
                int nameLen = 0;
                while (n[nameLen] && (isalnum((unsigned char)n[nameLen]) || n[nameLen] == '_') &&
                       nameLen < 60)
                    nameLen++;
                char detail[200], hint[160];
                snprintf(detail, sizeof(detail),
                         "@%.4s and `fn %.*s` share a line; an annotation takes its whole line.", d,
                         nameLen, n);
                snprintf(hint, sizeof(hint),
                         "put the @%.4s on its own line, directly above the `fn` line.", d);
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "contract",
                                     detail, hint);
                p->hadError = true;
                free(exprText);
                return;
            }
        }
        free(exprText);
        aetherResyncToNextLine(p);
    }
}

/* --check-cost (D118, the owner's choice of 2026-12-05): a function with an
 * `@cost N ms` or `@cost N s` budget reads the clock on entry,
 *
 *     let __aether_cost_t0: Int = aether_clock_ms();
 *
 * and notes the call at each exit, `aether_cost_note("name", budgetMs,
 * __aether_cost_t0);`, after the returned value is computed (staged in a temp
 * of the declared return type when it is more than a name or a literal). The
 * engine tallies the notes and, at exit, warns on stderr for each budget a call
 * ran over. The nodes are the compiler's own: outside the fx fence and the
 * @pure check. Without the flag @cost stays decorative. */
static AST *aetherCostNoteStmt(const char *fnName, long long budgetMs, int line) {
    Token *tok = newToken(TOKEN_IDENTIFIER, "aether_cost_note", line, 0);
    AST *call = newASTNode(AST_PROCEDURE_CALL, tok);
    Token *nameTok = newToken(TOKEN_STRING_CONST, fnName, line, 0);
    AST *nameLit = newASTNode(AST_STRING, nameTok);
    setTypeAST(nameLit, TYPE_STRING);
    addChild(call, nameLit);
    addChild(call, aetherBuildIntConst((long)budgetMs, line));
    addChild(call, buildVarRef("__aether_cost_t0", TYPE_INT64, line));
    setTypeAST(call, TYPE_VOID);
    aetherAstRegisterSynthesizedSubtree(call);
    AST *stmt = newASTNode(AST_EXPR_STMT, call->token);
    setLeft(stmt, call);
    return stmt;
}

static bool aetherCostSimpleValue(const AST *v) {
    return !v || v->type == AST_VARIABLE || v->type == AST_NUMBER || v->type == AST_STRING ||
           v->type == AST_BOOLEAN || v->type == AST_NIL;
}

/* The statement that replaces `ret ...;`: the note, then the return. */
static AST *aetherCostWrapReturn(AetherParser *p, AST *ret, const char *fnName, long long budgetMs,
                                 const char *retTypeName) {
    int line = ret->token ? ret->token->line : 0;
    AST *block = newASTNode(AST_COMPOUND, NULL);
    if (!aetherCostSimpleValue(ret->left) && retTypeName) {
        char name[48];
        snprintf(name, sizeof(name), "__aether_cost_r_%d", p->nextObjLitId++);
        AST *value = ret->left;
        VarType vt = value->var_type;
        ret->left = NULL;
        AST *decl = buildTypedLetDecl(name, retTypeName, value, line);
        if (decl) {
            addChild(block, decl);
            setLeft(ret, buildVarRef(name, vt, line));
        } else {
            setLeft(ret, NULL); /* buildTypedLetDecl freed the value */
            freeAST(block);
            return NULL;
        }
    }
    addChild(block, aetherCostNoteStmt(fnName, budgetMs, line));
    addChild(block, ret);
    return block;
}

static bool aetherCostWalk(AetherParser *p, AST **slot, const char *fnName, long long budgetMs,
                           const char *retTypeName) {
    AST *n = *slot;
    if (!n) return true;
    if (n->type == AST_FUNCTION_DECL || n->type == AST_PROCEDURE_DECL) return true;
    if (n->type == AST_RETURN) {
        AST *parent = n->parent;
        AST *wrapped = aetherCostWrapReturn(p, n, fnName, budgetMs, retTypeName);
        if (!wrapped) return false;
        *slot = wrapped;
        wrapped->parent = parent;
        return true;
    }
    if (!aetherCostWalk(p, &n->left, fnName, budgetMs, retTypeName)) return false;
    if (n->left) n->left->parent = n;
    if (!aetherCostWalk(p, &n->right, fnName, budgetMs, retTypeName)) return false;
    if (n->right) n->right->parent = n;
    if (!aetherCostWalk(p, &n->extra, fnName, budgetMs, retTypeName)) return false;
    if (n->extra) n->extra->parent = n;
    for (int i = 0; i < n->child_count; i++) {
        if (!aetherCostWalk(p, &n->children[i], fnName, budgetMs, retTypeName)) return false;
        if (n->children[i]) n->children[i]->parent = n;
    }
    return true;
}

static void aetherInstrumentCost(AetherParser *p, AST *block, const char *fnName, long long budgetMs,
                                 const char *retTypeName, bool isVoid, int line) {
    if (!aetherCostWalk(p, &block, fnName, budgetMs, retTypeName)) {
        p->hadError = true;
        return;
    }
    Token *callTok = newToken(TOKEN_IDENTIFIER, "aether_clock_ms", line, 0);
    AST *clock = newASTNode(AST_PROCEDURE_CALL, callTok);
    setTypeAST(clock, TYPE_INT64);
    aetherAstRegisterSynthesizedSubtree(clock);
    Token *intTok = newToken(TOKEN_IDENTIFIER, "int", line, 0);
    AST *intType = newASTNode(AST_TYPE_IDENTIFIER, intTok);
    setTypeAST(intType, TYPE_INT64);
    AST *decl = newASTNode(AST_VAR_DECL, NULL);
    addChild(decl, buildVarRef("__aether_cost_t0", TYPE_INT64, line));
    setLeft(decl, clock);
    setRight(decl, intType);
    setTypeAST(decl, TYPE_INT64);
    addChild(block, NULL); /* grow by one slot: the clock read goes first */
    for (int i = block->child_count - 1; i > 0; i--) block->children[i] = block->children[i - 1];
    block->children[0] = decl;
    decl->parent = block;
    if (isVoid) {
        AST *last = block->child_count > 0 ? block->children[block->child_count - 1] : NULL;
        if (!last || last->type != AST_COMPOUND || last->child_count == 0 ||
            last->children[last->child_count - 1]->type != AST_RETURN)
            addChild(block, aetherCostNoteStmt(fnName, budgetMs, line));
    }
}

/* fn NAME ( [name: Type, ...] ) [ -> RetType ] { body }
 *
 * Mirrors rea parseFunctionDecl: a function with a non-void return type is
 * AST_FUNCTION_DECL with the return-type node on `right` and the body on
 * `extra`; a void function is AST_PROCEDURE_DECL with the body on `right` and
 * no return-type node. Params are AST_VAR_DECL nodes moved into the decl's
 * children[].
 *
 * When parsed inside a `type` body (p->currentClassName set), this is a METHOD:
 * the name is mangled to ClassName.method, an implicit `myself` pointer param is
 * injected first, the node is flagged virtual with its v-table slot, and a
 * bare-name alias is registered so `obj.method(...)` resolves -- all exactly as
 * rea's parseFunctionDecl does for class methods. */
/* A type name of another language or Aether's own, and its Aether spelling:
 * `string` -> `Text`, `int` -> `Int`. NULL when `w` is not one. */
static const char *aetherForeignTypeWord(const char *w, int len) {
    static const struct { const char *word; const char *aether; } kTypes[] = {
        { "string", "Text" }, { "str", "Text" }, { "String", "Text" }, { "Text", "Text" }, { "char", "Text" },
        { "int", "Int" }, { "int64", "Int" }, { "int32", "Int" }, { "i64", "Int" }, { "i32", "Int" },
        { "long", "Int" }, { "Int", "Int" }, { "usize", "Int" }, { "isize", "Int" },
        { "u64", "Int" }, { "u32", "Int" }, { "u16", "Int" }, { "u8", "Int" }, { "i16", "Int" },
        { "i8", "Int" }, { "f32", "Real" },
        { "float", "Real" }, { "float64", "Real" }, { "f64", "Real" }, { "double", "Real" }, { "Real", "Real" },
        { "bool", "Bool" }, { "boolean", "Bool" }, { "Bool", "Bool" },
    };
    for (size_t i = 0; w && i < sizeof(kTypes) / sizeof(kTypes[0]); i++)
        if ((int)strlen(kTypes[i].word) == len && strncmp(w, kTypes[i].word, (size_t)len) == 0)
            return kTypes[i].aether;
    return NULL;
}

/* `name string` (Go, the type second) or `string name` (C, the type first),
 * written where Aether wants `name: Type`: the hint said "the name comes
 * first: `string: name`" for Go's order too (a model tester's Go series,
 * round 459). */
static void aetherNameTypeHint(char *hint, size_t n, const char *first, int firstLen,
                               const char *second, int secondLen, const char *what) {
    const char *secondType = aetherForeignTypeWord(second, secondLen);
    const char *firstType = aetherForeignTypeWord(first, firstLen);
    if (secondType && !firstType)
        snprintf(hint, n, "a %s is `name: Type`, with `:`: `%.*s: %s`.", what, firstLen, first, secondType);
    else if (firstType)
        snprintf(hint, n, "the name comes first: `%.*s: %s`.", secondLen, second, firstType);
    else
        snprintf(hint, n, "the name comes first: `%.*s: %.*s`.", secondLen, second, firstLen, first);
}

static AST *parseFnDecl(AetherParser *p) {
    int fnLine = p->current.line; /* line of the `fn` keyword, for diagnostics */
    const bool isNested = p->inNestedFn; /* D62: lifted, registered by its host */
    aetherAdvance(p); /* consume 'fn' */

    if (!aetherTokenIsIdentifierLike(&p->current) || aetherIsAetherTextKeyword(&p->current)) {
        /* A reserved word/operator where the name should be (e.g. `fn div()`,
         * `fn new()`, `fn loop()`): name the collision instead of the bare parse error. */
        if (!reportReservedMemberName(&p->current,
                                      p->currentClassName ? "method" : "function")) {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected function name after 'fn'.", NULL);
        }
        p->hadError = true;
        return NULL;
    }
    /* A method named like its own type (names ignore case: `fn box` in
     * `type Box`) becomes the engine's constructor, which `new Box()` then
     * calls with the wrong frame: "VM Error: Local slot index 1 out of
     * range" at run time. Aether has no constructors, so name the collision. */
    if (p->currentClassName && !isNested &&
        (size_t)p->current.length == strlen(p->currentClassName) &&
        strncasecmp(p->current.start, p->currentClassName, (size_t)p->current.length) == 0) {
        char detail[200];
        snprintf(detail, sizeof(detail),
                 "method '%.*s' has the same name as its type '%s' (two names may not "
                 "differ only by case).",
                 (int)p->current.length, p->current.start, p->currentClassName);
        reportAetherAstErrorWithCode(p->current.line, "NAME-001", detail,
                                     "rename the method. Aether has no constructor methods: "
                                     "allocate with `new T { field: value }`, or write a "
                                     "top-level factory `fn`.");
        p->hadError = true;
        return NULL;
    }
    /* `fn __init__` is Python's constructor. Aether has none, and a method of
     * that name compiled as an ordinary method that nothing ever calls: `new P()`
     * left the object zero-valued and exit 0. Rejected before the signature is
     * read, so the missing-`->` error never leads the repair into that form.
     * `init` and `constructor` stay legal method names. */
    if (p->current.length == 8 && strncmp(p->current.start, "__init__", 8) == 0) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "'__init__' is not a constructor: Aether has no constructor methods, "
                "so nothing would ever call it.",
                "allocate with `new T { field: value }` (or `new T()` then set fields), "
                "or write a top-level factory `fn` with a non-reserved name.");
        p->hadError = true;
        return NULL;
    }
    Token *nameTok = currentAsIdentifier(p);
    if (!nameTok) return NULL;
    /* W4-12, interim until W4-46: the front end synthesizes calls to length,
     * setlength, copy and halt (array copies and loops, Text foreach and
     * slices, contract failures), and those calls resolve through user scope.
     * A user `fn length(v: Vec) -> Real` therefore broke every array-parameter
     * function and Text foreach, far from the cause; a method of that name is
     * reached the same way from inside its type's other methods. */
    if (!p->forwardScan && nameTok->value) {
        static const char *const kCompilerCalls[] = { "length", "setlength", "copy", "halt" };
        for (size_t i = 0; i < sizeof(kCompilerCalls) / sizeof(kCompilerCalls[0]); i++) {
            if (strcasecmp(nameTok->value, kCompilerCalls[i]) != 0) continue;
            char detail[200], hint[160];
            snprintf(detail, sizeof(detail),
                     "the compiler calls `%s` itself (arrays, Text, contracts), so a %s "
                     "named '%s' would capture those calls.",
                     kCompilerCalls[i], p->currentClassName ? "method" : "function",
                     nameTok->value);
            snprintf(hint, sizeof(hint), "rename it, for example `size`, `count` or `%s_of`.",
                     kCompilerCalls[i]);
            reportAetherAstErrorWithCode(p->current.line, "NAME-001", detail, hint);
            p->hadError = true;
            freeToken(nameTok);
            return NULL;
        }
    }
    /* A function may share a builtin's name (`fn rename(xs: Int[])`, `fn
     * pow(b: Int, e: Int) -> Int`): calls then reach the function. These names
     * are the exception, because the toolchain handles a call to them by name
     * whatever is declared: the compiler turns them into dedicated operations
     * (`printf` silently returned 0; `lock(xs)` failed with "Mutex id must be
     * integer"), or the TOON / MStream checks type the call from the builtin's
     * signature. A method is reached through its receiver and is not affected. */
    if (!p->forwardScan && nameTok->value && !p->currentClassName) {
        static const char *const kHandledByName[] = {
            "print", "println", "printf", "write", "writeln", "assignfile", "closefile",
            "createthread", "waitforthread", "lock", "unlock", "destroy", "mutex",
            "rcmutex", "yyjsongetbool", "yyjsonhasindex", "yyjsonhaskey", "yyjsonisnull",
        };
        bool handled = aetherIsNameTypedBuiltin(nameTok->value) != 0;
        for (size_t i = 0; !handled && i < sizeof(kHandledByName) / sizeof(kHandledByName[0]); i++) {
            handled = strcasecmp(nameTok->value, kHandledByName[i]) == 0;
        }
        if (handled) {
            char detail[240];
            snprintf(detail, sizeof(detail),
                     "a function named '%s' collides with the builtin `%s`, which the "
                     "compiler handles by name, so calls would not reach the function.",
                     nameTok->value, nameTok->value);
            reportAetherAstErrorWithCode(p->current.line, "NAME-001", detail,
                                         "rename the function, for example with a `my_` prefix "
                                         "or a name that says what it does.");
            p->hadError = true;
            freeToken(nameTok);
            return NULL;
        }
    }
    aetherAdvance(p); /* consume function name */

    /* Method: mangle name to ClassName.method and reserve a v-table slot. */
    bool isMethod = (p->currentClassName != NULL);
    int methodIndex = -1;
    if (isMethod && nameTok->value) {
        methodIndex = p->currentMethodIndex++;
        size_t ln = strlen(p->currentClassName) + 1 + strlen(nameTok->value) + 1;
        char *m = (char *)malloc(ln);
        if (m) {
            snprintf(m, ln, "%s.%s", p->currentClassName, nameTok->value);
            free(nameTok->value);
            nameTok->value = m;
            nameTok->length = strlen(m);
        }
    }

    if (p->current.type != REA_TOKEN_LEFT_PAREN) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected '(' after function name.",
                p->current.start && *p->current.start == '<'
                    ? "Aether has no `<T>` functions: write one function for each type." : NULL);
        p->hadError = true;
        freeToken(nameTok);
        return NULL;
    }
    aetherAdvance(p); /* consume '(' */

    /* Function scope: parameters and body-local declarations recorded in the
     * binding table from here on belong to THIS function only. Top-level
     * const/let, imported-module bindings and function return types (which
     * live in funcReturns) stay visible program-wide; a local that shadows a
     * global is restored on exit. Every return below this point must go
     * through bindingScopeLeave. */
    bindingScopeEnter(p->bindings);

    AST *params = newASTNode(AST_COMPOUND, NULL);
    /* Inject the implicit `myself` receiver as the first method parameter, byte
     * for byte as rea parseFunctionDecl (~line 2679):
     *   VAR_DECL[ VARIABLE("myself",POINTER) ], right=POINTER_TYPE->TYPE_REFERENCE(Class,RECORD). */
    if (isMethod) {
        Token *ptypeTok = newToken(TOKEN_IDENTIFIER, p->currentClassName, p->current.line, 0);
        AST *refNode = newASTNode(AST_TYPE_REFERENCE, ptypeTok);
        setTypeAST(refNode, TYPE_RECORD);
        AST *ptrNode = newASTNode(AST_POINTER_TYPE, NULL);
        setTypeAST(ptrNode, TYPE_POINTER);
        setRight(ptrNode, refNode);
        Token *selfTok = newToken(TOKEN_IDENTIFIER, "myself", p->current.line, 0);
        AST *selfVar = newASTNode(AST_VARIABLE, selfTok);
        setTypeAST(selfVar, TYPE_POINTER);
        AST *selfDecl = newASTNode(AST_VAR_DECL, NULL);
        addChild(selfDecl, selfVar);
        setRight(selfDecl, ptrNode);
        setTypeAST(selfDecl, TYPE_POINTER);
        addChild(params, selfDecl);
    }
    /* First parameter's name + Aether type name, captured for extension-method
     * detection below (`fn f(self: T, ...)` at top level lowers to a UFCS method
     * on T). Only meaningful when this is NOT already a `type`-body method. */
    char *firstParamName = NULL;
    char *firstParamAetherType = NULL;
    bool sawAnyParam = false;
    while (p->current.type != REA_TOKEN_RIGHT_PAREN && p->current.type != REA_TOKEN_EOF) {
        /* A type-body method may explicitly name its receiver `self` (bare or
         * `self: Type`). The implicit `myself` injected above already serves as the
         * receiver, so consume and skip it (body `self.<field>` maps to `myself`, as
         * for the implicit form). Extension methods at top level (isMethod=false)
         * keep `self` as a real first param and are unaffected. */
        if (isMethod && !sawAnyParam && p->current.type == REA_TOKEN_IDENTIFIER &&
            tokTextIs(&p->current, "self")) {
            aetherAdvance(p); /* consume 'self' */
            if (p->current.type == REA_TOKEN_COLON) {
                aetherAdvance(p); /* consume ':' */
                VarType st = TYPE_UNKNOWN; char *sat = NULL;
                AST *stype = parseTypeWithArraySuffix(p, &st, &sat);
                free(sat);
                if (stype) freeAST(stype); /* receiver type is the enclosing class */
            }
            if (p->current.type == REA_TOKEN_COMMA) aetherAdvance(p);
            continue; /* myself is the receiver; do not add `self` as a param */
        }
        /* `const xs: Int[]` or C++'s `const std::vector<int>& v`: "'const' is a
         * reserved keyword and cannot be used as a parameter name", with
         * "rename it (e.g. `constValue`)" (a walk-ahead of a model tester's C++
         * habits). */
        if (!aetherTokenIsIdentifierLike(&p->current) && !p->hadError && p->current.start &&
            (tokTextIs(&p->current, "const") || tokTextIs(&p->current, "let") ||
             tokTextIs(&p->current, "var"))) {
            const char *c = p->current.start + p->current.length;
            while (*c == ' ' || *c == '\t') c++;
            char ty[96], hint[200], detail[96];
            const char *nm = NULL;
            int nl = 0;
            const char *w1 = c;
            while (isalnum((unsigned char)*c) || *c == '_') c++;
            int w1l = (int)(c - w1);
            const char *after1 = c;
            while (*after1 == ' ' || *after1 == '\t') after1++;
            if (w1l > 0 && *after1 == ':' && after1[1] != ':') {
                nm = w1;
                nl = w1l;
                const char *ts = after1 + 1;
                while (*ts == ' ' || *ts == '\t') ts++;
                int tl = 0;
                while (tl < 60 && ts[tl] && ts[tl] != ',' && ts[tl] != ')' && ts[tl] != '\n') tl++;
                while (tl > 0 && (ts[tl - 1] == ' ' || ts[tl - 1] == '\t')) tl--;
                snprintf(ty, sizeof(ty), "%.*s", tl, ts);
            } else {
                const char *te = aetherJavaType(w1, ty, sizeof(ty), 0);
                if (te && ty[0]) {
                    while (*te == '&' || *te == '*' || *te == ' ' || *te == '\t') te++;
                    nm = te;
                    while (isalnum((unsigned char)*te) || *te == '_') te++;
                    nl = (int)(te - nm);
                }
            }
            if (nm && nl > 0 && nl < 40 && ty[0]) {
                snprintf(detail, sizeof(detail), "a parameter has no `%.*s`.", (int)p->current.length, p->current.start);
                snprintf(hint, sizeof(hint), "write `%.*s: %s`.",
                         nl, nm, ty);
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser", detail, hint);
                p->hadError = true;
                break;
            }
        }
        if (!aetherTokenIsIdentifierLike(&p->current)) {
            if (!reportReservedMemberName(&p->current, "parameter"))
                reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected parameter name.",
                    p->current.start && strncmp(p->current.start, "..", 2) == 0
                        ? "Aether has no `...` parameters: take a list, `xs: Int[]`." : NULL);
            p->hadError = true;
            break;
        }
        Token *paramNameTok = currentAsIdentifier(p);
        if (!paramNameTok) { p->hadError = true; break; }
        aetherAdvance(p); /* consume param name */

        if (p->current.type != REA_TOKEN_COLON) {
            char hint[200];
            const char *labelDetail = NULL;
            const char *pn = paramNameTok->value ? paramNameTok->value : "name";
            hint[0] = '\0';
            if (aetherTokenIsIdentifierLike(&p->current)) {
                int cn = p->current.length > 40 ? 40 : (int)p->current.length;
                const char *colon = p->current.start + p->current.length;
                while (*colon == ' ' || *colon == '\t') colon++;
                if (strcmp(pn, "let") == 0 || strcmp(pn, "mut") == 0 || strcmp(pn, "var") == 0 ||
                    strcmp(pn, "const") == 0 || strcmp(pn, "ref") == 0)
                    snprintf(hint, sizeof(hint), "a parameter has no `%s`: write `%.*s: Type`.", pn, cn, p->current.start);
                /* Swift's `_ x: Int` and `from a: Int`, "the name comes first:
                 * `x: _`" until now (a walk-ahead of a model tester's Swift habits). */
                else if (*colon == ':' && colon[1] != ':' && !aetherForeignTypeWord(pn, (int)strlen(pn))) {
                    const char *ty = colon + 1;
                    while (*ty == ' ' || *ty == '\t') ty++;
                    int tl = 0;
                    while (tl < 40 && (isalnum((unsigned char)ty[tl]) || ty[tl] == '_' || ty[tl] == '[' || ty[tl] == ']')) tl++;
                    const char *mapped = aetherForeignTypeWord(ty, tl);
                    if (mapped) { ty = mapped; tl = (int)strlen(mapped); }
                    labelDetail = "Aether has no argument labels.";
                    snprintf(hint, sizeof(hint), "write the parameter as `%.*s: %.*s`, with no `%.20s`, and call with the value alone.",
                             cn, p->current.start, tl > 0 ? tl : 4, tl > 0 ? ty : "Type", pn);
                } else
                    aetherNameTypeHint(hint, sizeof(hint), pn, (int)strlen(pn), p->current.start, cn, "parameter");
            } else if (p->current.type == REA_TOKEN_COMMA || p->current.type == REA_TOKEN_RIGHT_PAREN) {
                snprintf(hint, sizeof(hint), "each parameter has its own type: `%.40s: Int`.", pn);
            }
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    labelDetail ? labelDetail : "expected ':' after parameter name.", hint[0] ? hint : NULL);
            p->hadError = true;
            freeToken(paramNameTok);
            break;
        }
        aetherAdvance(p); /* consume ':' */

        if (p->current.type == REA_TOKEN_RIGHT_PAREN || p->current.type == REA_TOKEN_COMMA ||
            p->current.type == REA_TOKEN_EOF) {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected parameter type.", NULL);
            p->hadError = true;
            freeToken(paramNameTok);
            break;
        }
        VarType pvtype = TYPE_UNKNOWN;
        char *pAetherType = NULL;
        if (aetherRejectFunctionTypeHere(p, "a parameter cannot have a function type") ||
            aetherRejectTupleTypeHere(p, "parameter")) { freeToken(paramNameTok); break; }
        AST *ptypeNode = parseTypeWithArraySuffix(p, &pvtype, &pAetherType);
        if (!ptypeNode) { freeToken(paramNameTok); free(pAetherType); p->hadError = true; break; }
        /* Bind the param's name -> its Aether type name so body inference resolves it
         * the way let-decls do: `let e = arr[i]` -> element type, `let m = n` -> Int.
         * Harmless for scalars; required for `arr: Int[]` element inference. */
        if (paramNameTok->value && pAetherType) {
            bindingTableSet(p->bindings, paramNameTok->value, pAetherType);
        }
        /* `fn f(a: Int, a: Int)`: both are the same name, and the last value won
         * without a word. It ran on 1.0, so it is a warning (D75). */
        for (int i = 0; !p->forwardScan && paramNameTok->value && i < params->child_count; i++) {
            AST *seen = params->children[i];
            if (!seen || seen->child_count < 1 || !seen->children[0] || !seen->children[0]->token ||
                !seen->children[0]->token->value ||
                strcmp(seen->children[0]->token->value, paramNameTok->value) != 0)
                continue;
            char twice[160];
            snprintf(twice, sizeof(twice), "two parameters are named '%.60s': rename one of them.",
                     paramNameTok->value);
            aetherSemanticReportCoded("NAME-001", "redeclaration", paramNameTok->line > 0 ? paramNameTok->line : fnLine,
                                      twice, 0);
            break;
        }
        if (!sawAnyParam) {
            sawAnyParam = true;
            firstParamName = paramNameTok->value ? strdup(paramNameTok->value) : NULL;
            firstParamAetherType = pAetherType; /* take ownership */
            pAetherType = NULL;
        }
        free(pAetherType);

        AST *paramVar = newASTNode(AST_VARIABLE, paramNameTok);
        setTypeAST(paramVar, pvtype);
        AST *paramDecl = newASTNode(AST_VAR_DECL, NULL);
        addChild(paramDecl, paramVar);
        setRight(paramDecl, ptypeNode);
        setTypeAST(paramDecl, pvtype);
        addChild(params, paramDecl);

        if (p->current.type == REA_TOKEN_COMMA) {
            aetherAdvance(p);
        } else {
            break;
        }
    }
    if (p->current.type == REA_TOKEN_RIGHT_PAREN) {
        aetherAdvance(p);
    } else if (!p->hadError) {
        const char *hint = NULL;
        if (p->current.type == REA_TOKEN_EQUAL)
            hint = "Aether has no default values: give every value in the call.";
        else if (p->current.type == REA_TOKEN_SEMICOLON)
            hint = "separate parameters with `,`.";
        else if (p->current.type == REA_TOKEN_QUESTION)
            hint = "Aether has no optional types: `nil` stands for a record that is not set.";
        else if (p->current.start && (*p->current.start == '&' || *p->current.start == '*'))
            hint = "a parameter is a copy of its value: return the new value instead.";
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected ')' to close parameter list.", hint);
        p->hadError = true;
    }
    /* A parameter-list error is the whole story: stop here. Carrying on used to
     * reach the `->` check below at whatever token the list stalled on and add
     * a false "functions must declare an explicit return type" even when the
     * signature has `-> Int`, pointing the repair at the wrong fix. */
    if (p->hadError) {
        free(firstParamName);
        free(firstParamAetherType);
        freeAST(params);
        freeToken(nameTok);
        aetherFreePending(&p->pending);
        bindingScopeLeave(p->bindings);
        return NULL;
    }

    /* Extension method: a top-level `fn f(self: T, ...)` whose first parameter is
     * self-like (`self`/`my`/`myself`) and typed as a user type T. The rewriter
     * lowers this to a free function (un-mangled) whose body's `self` references
     * become `myself`, and rewrites call sites `f(recv, ...)` -> `recv.f(...)`
     * (UFCS). We mirror that: register T.f so call sites can detect it, rename the
     * first param's variable to `myself` so the body resolves, and set the class
     * context for the body so bare `self` lowers to `myself`. The function name is
     * NOT mangled and no v-table slot is reserved. */
    bool isExtensionMethod = false;
    char *extClassName = NULL;
    if (!isMethod && firstParamName && firstParamAetherType &&
        (strcmp(firstParamName, "self") == 0 || strcmp(firstParamName, "my") == 0 ||
         strcmp(firstParamName, "myself") == 0) &&
        /* The receiver type must be a user type (not a builtin scalar/array). */
        strchr(firstParamAetherType, '[') == NULL) {
        VarType probe = TYPE_UNKNOWN; const char *reaName = NULL;
        bool isBuiltin = mapAetherType(firstParamAetherType, strlen(firstParamAetherType),
                                       &reaName, &probe);
        if (!isBuiltin) {
            isExtensionMethod = true;
            extClassName = strdup(firstParamAetherType);
            /* Rename the first param's variable to `myself` (rea's semantic does
             * this; doing it here lets the body's `myself` references bind). */
            if (params->child_count > 0 && params->children[0] &&
                params->children[0]->child_count > 0) {
                AST *pv = params->children[0]->children[0];
                if (pv && pv->token && pv->token->value) {
                    free(pv->token->value);
                    pv->token->value = strdup("myself");
                    if (pv->token->value) pv->token->length = strlen(pv->token->value);
                }
            }
        }
    }
    free(firstParamName);
    free(firstParamAetherType);
    p->lastFnWasExtension = isExtensionMethod;

    /* An explicit '-> RetType' is REQUIRED (SYN-001), matching the rewriter,
     * which rejects any `fn` lacking a declared return type. */
    AST *returnTypeNode = NULL;
    VarType vtype = TYPE_VOID;
    char *retTypeName = NULL; /* Aether return-type name, for the return table */
    bool hasTupleReturn = false;
    char **tupleItemTypes = NULL;
    size_t tupleItemCount = 0;
    const AetherTupleSig *tupleSig = NULL;
    if (p->current.type != REA_TOKEN_ARROW) {
        /* `fn step(k: Int): Text {`, another language's colon form (a model
         * tester, 2026-12-02): name the arrow and the type written. */
        if (p->current.type == REA_TOKEN_COLON) {
            AetherParseMark colonMark = aetherMarkSave(p);
            aetherAdvance(p);
            char typeText[64] = "T";
            /* The type as written, `Int[]` or `Map<Text, Int>`, up to the `{`
             * or the end of the line. */
            if (p->current.type == REA_TOKEN_IDENTIFIER && p->current.start && p->current.length > 0) {
                const char *s = p->current.start;
                size_t n = 0;
                while (s[n] && s[n] != '{' && s[n] != '\n' && n + 1 < sizeof(typeText))
                    n++;
                while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r'))
                    n--;
                if (n > 0 && (s[n] == '{' || s[n] == '\n' || s[n] == '\0' || s[n] == ' ' || s[n] == '\t' || s[n] == '\r'))
                    snprintf(typeText, sizeof(typeText), "%.*s", (int)n, s);
                else
                    snprintf(typeText, sizeof(typeText), "%.*s",
                             (int)(p->current.length < (int)sizeof(typeText) ? p->current.length : 0), s);
                if (!typeText[0])
                    snprintf(typeText, sizeof(typeText), "T");
            }
            aetherMarkRestore(p, &colonMark);
            char detail[160], hint[200];
            snprintf(detail, sizeof(detail),
                     "a return type follows `->`, not `:`.");
            snprintf(hint, sizeof(hint), "write `fn %s(...) -> %s { ... }`.",
                     nameTok && nameTok->value ? nameTok->value : "name", typeText);
            reportAetherAstError(aetherSemanticGetSourcePath(), fnLine, "function", detail, hint);
        } else if (p->current.start && strncmp(p->current.start, "=>", 2) == 0) {
        reportAetherAstError(aetherSemanticGetSourcePath(), fnLine, "function",
                             "a return type follows `->`, not `=>`.", "write `fn name(...) -> Int { ... }`.");
        } else {
        /* Rust's `fn main() {` (a model tester's round 484): the hint can
         * name the function. */
        char hint[200];
        const char *fname = nameTok && nameTok->value ? nameTok->value : NULL;
        if (fname && strcmp(fname, "main") == 0)
            snprintf(hint, sizeof(hint), "write `fn main() -> Void { ... }`: every function names its "
                     "return type, `Void` when it returns nothing.");
        else if (fname && strlen(fname) < 60)
            snprintf(hint, sizeof(hint), "write `fn %s(...) -> Void { ... }`, or replace `Void` with "
                     "the type it returns.", fname);
        else
            snprintf(hint, sizeof(hint), "write `fn name(args) -> Void { ... }` or replace `Void` with "
                     "the actual return type.");
        reportAetherAstError(aetherSemanticGetSourcePath(), fnLine, "function",
                             "functions must declare an explicit return type.", hint);
        }
        p->hadError = true;
        freeAST(params);
        freeToken(nameTok);
        aetherFreePending(&p->pending);
        bindingScopeLeave(p->bindings);
        return NULL;
    }
    if (p->current.type == REA_TOKEN_ARROW) {
        aetherAdvance(p); /* consume '->' */
        if (p->current.type == REA_TOKEN_LEFT_BRACE || p->current.type == REA_TOKEN_EOF) {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected return type after '->'.", NULL);
            p->hadError = true;
        } else if (aetherRejectFunctionTypeHere(p, "a function cannot return one")) {
            /* reported */
        } else if (p->current.type == REA_TOKEN_LEFT_PAREN) {
            /* Tuple return type `-> (T, U, ...)`. Capture the raw `(...)` text
             * from the source and split it. Tuple returns are only supported on
             * top-level functions (matching the rewriter), not methods. */
            const char *tupleStart = p->current.start;
            const char *tupleEnd = tupleStart;
            int depth = 0;
            while (*tupleEnd) {
                if (*tupleEnd == '(') depth++;
                else if (*tupleEnd == ')') { depth--; if (depth == 0) { tupleEnd++; break; } }
                else if (*tupleEnd == '\n') break;
                tupleEnd++;
            }
            if (parseTupleTypeList(tupleStart, tupleEnd, &tupleItemTypes, &tupleItemCount)) {
                /* D118: a method's signature, registered as `Type.method` by the
                 * pre-pass (a method on a type's own lines; else the error). */
                if (isMethod && !(nameTok->value &&
                                  tupleTableGet(p->tuples, nameTok->value, strlen(nameTok->value)))) {
                    reportAetherAstError(aetherSemanticGetSourcePath(), fnLine, "tuple",
                                         "tuple return types are currently only supported on top-level functions.",
                                         "return a record/object from methods, or move tuple-return logic to a top-level helper function.");
                    p->hadError = true;
                } else {
                    hasTupleReturn = true;
                    /* The tuple signature + synthesized record type were
                     * registered in the top-level forward-decl pre-pass; look
                     * the signature up by name and resolve the return type to
                     * its synthesized record (reentrant record-by-value
                     * lowering -- see buildSyntheticTupleRecordType), the same
                     * way any other record-returning function resolves. */
                    tupleSig = tupleTableGet(p->tuples, nameTok->value,
                                             nameTok->value ? strlen(nameTok->value) : 0);
                    if (tupleSig) {
                        char synthName[40];
                        aetherTupleSyntheticTypeName(synthName, sizeof(synthName), tupleSig->typeId);
                        returnTypeNode = buildTypeNode(synthName, strlen(synthName), fnLine, &vtype);
                        /* Unlike the scalar/record branch, parseTypeWithArraySuffix
                         * (which normally fills retTypeName) never runs here -- so
                         * without this, p->funcReturns never learns this function's
                         * return type, and `let t = pair();` type inference
                         * (inferLetTypeName) would silently see no recorded return
                         * type and fail to infer `t`'s type at all. */
                        retTypeName = strdup(synthName);
                    } else {
                        vtype = TYPE_VOID;
                        returnTypeNode = NULL;
                    }
                }
                /* Re-sync the lexer past the `(...)` we read straight from source. */
                p->lexer.pos = (size_t)(tupleEnd - p->lexer.source);
                p->queueHead = 0; p->queueCount = 0;
                aetherAdvance(p);
                /* `-> (Int, Text)[]`: the `[]` was read as an expression beside the body
                 * ("missing operator or `=` between `]` and `{`", a model tester,
                 * 2026-12-03). */
                if (p->current.type == REA_TOKEN_LEFT_BRACKET && !p->hadError) {
                    if (!p->forwardScan) {
                        char hint[320];
                        aetherTupleRecordHint(tupleStart, "`Pair[]`", hint, sizeof(hint));
                        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "tuple",
                                             "tuple types are return types only; an array element "
                                             "cannot be a tuple.", hint);
                    }
                    p->hadError = true;
                    freeAST(params);
                    freeToken(nameTok);
                    aetherFreePending(&p->pending);
                    bindingScopeLeave(p->bindings);
                    return NULL;
                }
            } else {
                /* Not a tuple type after all: fall through to scalar parsing. */
                returnTypeNode = parseTypeWithArraySuffix(p, &vtype, &retTypeName);
            }
        } else {
            returnTypeNode = parseTypeWithArraySuffix(p, &vtype, &retTypeName);
        }
    }
    /* The body in another language's form; each was "unexpected token ':'; this
     * construct could not be parsed". */
    if (!p->hadError && !p->forwardScan &&
        (p->current.type == REA_TOKEN_COLON || p->current.type == REA_TOKEN_EQUAL ||
         p->current.type == REA_TOKEN_COMMA)) {
        bool comma = p->current.type == REA_TOKEN_COMMA;
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                comma ? "a function returns one value." : "a function's body is written in braces.",
                comma ? "to return two, write `-> (Int, Int)` and `ret (a, b);`."
                      : "write `fn name(...) -> Int { ret ...; }`.");
        p->hadError = true;
    }

    /* Record the (possibly-mangled) function/method name -> Aether return type
     * so inferred `let x = f(...)` / `x = recv.method(...)` can resolve it, the
     * way the rewriter's function table does. Recorded before the body so a
     * recursive call inside the body could resolve too. */
    if (retTypeName && nameTok->value && p->funcReturns) {
        bindingTableSet(p->funcReturns, nameTok->value, retTypeName);
        /* Extension method: also register T.fnName so call-site UFCS rewriting can
         * detect `f(recv,...)` as `recv.f(...)` (mirrors the rewriter's function
         * table, which keys extension methods under the receiver type). */
        if (isExtensionMethod && extClassName) {
            size_t qn = strlen(AETHER_EXT_METHOD_PREFIX) + strlen(extClassName) + 1 +
                        strlen(nameTok->value) + 1;
            char *q = (char *)malloc(qn);
            if (q) {
                snprintf(q, qn, "%s.%s", extClassName, nameTok->value);
                bindingTableSet(p->funcReturns, q, retTypeName);
                /* The UFCS key, written for extension methods only. */
                snprintf(q, qn, AETHER_EXT_METHOD_PREFIX "%s.%s", extClassName, nameTok->value);
                bindingTableSet(p->funcReturns, q, retTypeName);
                free(q);
            }
        }
    }
    /* Retain the return-type name (transfer ownership) for the duration of the
     * body, so a `@post` predicate's bare `result` can be resolved and its
     * comparability type-checked (see checkContractComparisons). A Void fn has no
     * meaningful `result`. Freed in the context-restore below. */
    char *fnReturnTypeName = (vtype != TYPE_VOID) ? retTypeName : NULL;
    if (vtype == TYPE_VOID) free(retTypeName);
    retTypeName = NULL;

    /* --- Contract + tuple body context (MILESTONE 3) --- */
    /* Take ownership of the pending @pre/@post collected before this decl. The
     * post-expr text is rewritten for tuple result slots (`result.N` ->
     * `__aether_tuple_<id>_item<N>`) here so parseRet / the guard builder see a
     * plain expression. Method field-prefix + builtin aliasing happen
     * automatically in parseExprFromText. */
    char *preExpr = p->pending.preExpr;
    char *postExpr = p->pending.postExpr;
    int fnIsPure = p->pending.isPure;
    int preLine = p->pending.preLine, postLine = p->pending.postLine;
    int costLine = p->pending.costLine;
    long long costMs = p->pending.costMs, costN = p->pending.costN;
    char costUnit[8];
    memcpy(costUnit, p->pending.costUnit, sizeof(costUnit));
    p->pending.preExpr = NULL;
    p->pending.postExpr = NULL;
    p->pending.isPure = 0;
    p->pending.costLine = 0;
    p->pending.preLine = 0;
    p->pending.postLine = 0;

    /* Register this declaration (and its @pure state) for the AST purity
     * checks. Methods are registered under both the mangled `Type.method`
     * name (the decl token) and the bare method name (what a call site's
     * AST_PROCEDURE_CALL token carries). */
    if (nameTok->value) {
        int fnReturnsReal = (vtype == TYPE_REAL || vtype == TYPE_DOUBLE ||
                             vtype == TYPE_FLOAT || vtype == TYPE_LONG_DOUBLE);
        if (isNested) {
            /* Registered under its lifted name by aetherLiftNestedFns, with
             * this @pure state (D65). Its declared name shadows a same-named
             * builtin only in its host (aetherIsNestedFnName). */
            p->nestedFnPure = fnIsPure != 0;
        } else {
            aetherAstRegisterFunctionPurity(nameTok->value, fnIsPure);
            aetherAstRegisterFunctionReturnsReal(nameTok->value, fnReturnsReal);
            if (isMethod) {
                const char *dot = strrchr(nameTok->value, '.');
                if (dot && dot[1]) {
                    aetherAstRegisterFunctionPurity(dot + 1, fnIsPure);
                    aetherAstRegisterFunctionReturnsReal(dot + 1, fnReturnsReal);
                }
            } else {
                /* Not a `type { ... }`-body method: this bare name shadows any
                 * same-named vm_builtin for FX-001/ANN-001 purposes (see the
                 * `swap` collision writeup in docs/ideas_and_todo.md). */
                aetherAstRegisterTopLevelFunction(nameTok->value);
            }
        }
    }
    /* A tuple-return @post must reference positional slots (`result.0`/`result.1`),
     * not a bare `result`. Match the rewriter's ANN-001 diagnostic for an invalid
     * bare `result` reference. (forwardScan suppresses output; the real pass
     * reports it.) */
    if (hasTupleReturn && postExpr && !p->forwardScan) {
        const char *s = postExpr;
        bool bareResult = false;
        while (*s) {
            if (strncmp(s, "result", 6) == 0 &&
                (s == postExpr || !(isalnum((unsigned char)s[-1]) || s[-1] == '_')) &&
                !(isalnum((unsigned char)s[6]) || s[6] == '_')) {
                const char *after = s + 6;
                while (*after == ' ' || *after == '\t') after++;
                if (*after != '.') { bareResult = true; break; }
            }
            s++;
        }
        /* `result.5` on a pair named a compiler field, 'item5' on class
         * '__AetherTuple1', and `result.x` a missing `result`. */
        bool inText = false;
        for (const char *c = postExpr; *c && !bareResult; c++) {
            if (inText) {
                if (*c == '\\' && c[1]) c++;
                else if (*c == '"') inText = false;
                continue;
            }
            if (*c == '"') { inText = true; continue; }
            if (strncmp(c, "result.", 7) != 0 ||
                (c != postExpr && (isalnum((unsigned char)c[-1]) || c[-1] == '_' || c[-1] == '.')))
                continue;
            const char *slot = c + 7;
            size_t n = 0;
            while (isalnum((unsigned char)slot[n]) || slot[n] == '_') n++;
            bool digits = n > 0 && n < 4;
            for (size_t i = 0; i < n; i++) digits = digits && isdigit((unsigned char)slot[i]);
            size_t count = tupleSig ? tupleSig->itemCount : tupleItemCount;
            if (n == 0 || count == 0 || (digits && (size_t)atoi(slot) < count)) continue;
            char detail[160], hint[120];
            snprintf(detail, sizeof(detail), "`result.%.*s` is not a slot of the result (tuple has %zu elements).",
                     (int)(n > 40 ? 40 : n), slot, count);
            snprintf(hint, sizeof(hint), "valid slots are `result.0` through `result.%zu`.", count - 1);
            reportAetherAstError(aetherSemanticGetSourcePath(), postLine > 0 ? postLine : fnLine, "tuple",
                                 detail, hint);
            p->hadError = true;
            freeAST(params);
            if (returnTypeNode) freeAST(returnTypeNode);
            freeToken(nameTok);
            free(preExpr);
            free(postExpr);
            free(fnReturnTypeName);
            bindingScopeLeave(p->bindings);
            return NULL;
        }
        if (bareResult) {
            reportAetherAstError(aetherSemanticGetSourcePath(), fnLine, "contract",
                                 "tuple-return @post checks must reference slots explicitly, for example `result.0` or `result.1`.",
                                 "use positional tuple slots in @post, for example `result.0` and `result.1`.");
            p->hadError = true;
            freeAST(params);
            if (returnTypeNode) freeAST(returnTypeNode);
            freeToken(nameTok);
            free(preExpr);
            free(postExpr);
            free(fnReturnTypeName);
            bindingScopeLeave(p->bindings);
            return NULL;
        }
    }
    /* Unlike the old global-slot lowering, `result.N` -> field-access rewriting
     * cannot happen once here: each `ret (a,b);` site now builds its own
     * per-call-site temp record variable (buildTempRecordReturn), so the
     * rewrite target name differs per site. parseTupleReturn does this
     * per-site via aetherRewriteTupleResultRefs, using the still-untouched
     * `postExpr` text captured below in p->currentPostExpr. */

    const AetherTupleSig *prevTupleSig = p->currentTupleSig;
    const char *prevPostExpr = p->currentPostExpr;
    const char *prevFnName = p->currentFunctionName;
    const char *prevReturnTypeName = p->currentReturnTypeName;
    bool prevIsMethod = p->currentFunctionIsMethod;
    p->currentTupleSig = hasTupleReturn ? tupleSig : NULL;
    /* The guard message uses the unmangled name (e.g. "area"), matching the
     * rewriter, which prints `failed in <name>` from the source token. */
    const char *guardName = nameTok->value ? nameTok->value : "";
    if (isMethod && guardName) {
        const char *dot = strrchr(guardName, '.');
        if (dot && dot[1]) guardName = dot + 1;
    }
    p->currentFunctionName = guardName;
    p->currentFunctionIsMethod = isMethod;
    p->currentReturnTypeName = fnReturnTypeName;
    p->currentPostExpr = postExpr; /* parseRet consumes it for value/tuple returns */
    int prevPostLine = p->contractPostLine;
    p->contractPostLine = postLine;

    /* Body. */
    VarType prevType = p->currentFunctionType;
    int prevDepth = p->functionDepth;
    p->currentFunctionType = vtype;
    p->functionDepth++;
    /* For an extension method, set the class context so the body's bare `self`
     * lowers to `myself` (parsePrimary) and `self.method()` mangles to T.method,
     * exactly as the rewriter's rewriteMethodScopedExpr does. Restored below. */
    const char *prevExtClass = p->currentClassName;
    if (isExtensionMethod && extClassName) {
        p->currentClassName = extClassName;
    }
    /* D62: the body of a free top-level function may declare nested fns. */
    bool prevNestedHost = p->nestedHost;
    bool hostsNested = !isNested && !p->forwardScan && !isMethod && !isExtensionMethod &&
                       prevDepth == 0 && !(p->currentModuleName && *p->currentModuleName);
    p->nestedHost = hostsNested;

    AST *block = NULL;
    bool hasBody = false;
    int bodyEndLine = 0;
    if (p->current.type == REA_TOKEN_LEFT_BRACE) {
        if (p->forwardScan) {
            /* Forward-declaration pre-pass: emit a body-less prototype (the rewriter
             * emits `RetType name(params);`). Skip the body by brace-matching rather
             * than parsing it, so body-level diagnostics fire only in the real pass
             * (avoids double-reporting an error for an invalid body). */
            int depth = 0;
            while (p->current.type != REA_TOKEN_EOF) {
                if (p->current.type == REA_TOKEN_LEFT_BRACE) depth++;
                else if (p->current.type == REA_TOKEN_RIGHT_BRACE) {
                    depth--;
                    if (depth == 0) { aetherAdvance(p); break; }
                }
                aetherAdvance(p);
            }
            hasBody = false;
        } else {
            block = parseBlock(p);
            bodyEndLine = p->prevLine;
            hasBody = true;
        }
    }

    if (isExtensionMethod) {
        p->currentClassName = prevExtClass;
    }
    free(extClassName);
    extClassName = NULL;
    p->currentFunctionType = prevType;
    p->functionDepth = prevDepth;
    p->nestedHost = prevNestedHost;
    if (hostsNested && p->nestedFnCount > 0) {
        /* For a call from outside the host: "identifier 'report' not in scope"
         * did not say that braces left open had made `report` a nested
         * function (a model tester's round 426). */
        aetherNoteNestedFnNames(p, nameTok->value);
        if (block && !p->hadError) {
            aetherLiftNestedFns(p, params, block, nameTok->value ? nameTok->value : "fn");
        }
        aetherFreeNestedFns(p);
    }

    /* Non-Void function whose body has top-level statements but never returns a
     * value: a fallthrough path (FLOW-001), matching the rewriter. Checked before
     * @pre/@post guard injection so an injected guard does not count as the
     * fallthrough statement. Tuple-return fns are no longer exempt: each `ret
     * (a,b);` lowers to a real value-bearing `return` (see parseTupleReturn),
     * so a genuine fallthrough in a tuple fn is now a real, catchable bug
     * instead of a silently-void-shaped escape. */
    if (hasBody && block && !p->hadError && vtype != TYPE_VOID &&
        aetherExperiment()->tail == AETHER_TAIL_RET && !postExpr && !p->currentTupleSig) {
        aetherTailRetBlock(p, block);
    }
    /* W4-04: every path, not just "some `ret <value>` exists somewhere". An
     * `if`-only body (`if n < 0 { ret -1; } if n > 0 { ret 1; }`) used to pass
     * and return nil at run time. An empty body is left to the declaration
     * checks, as before. */
    if (hasBody && block && !p->hadError && vtype != TYPE_VOID &&
        block->child_count > 0 && !astStmtNeverFallsThrough(block)) {
        /* Where the body ends: a model added `ret marks;` beside a `ret` inside
         * an `if` whose `}` it never saw, and met the same message again (a
         * model tester's round 422; the body ran on past the next function). */
        char flowHint[900];
        int n = snprintf(flowHint, sizeof(flowHint), "%s",
                         "every path must end in `ret value;` -- an `if` with no `else`, or a loop that can finish, falls through to the closing `}`: add a final `ret`, or declare the function `-> Void` if it only performs side effects.");
        if (bodyEndLine > fnLine && n > 0 && (size_t)n < sizeof(flowHint))
            n += snprintf(flowHint + n, sizeof(flowHint) - (size_t)n,
                     " The body of `%.60s` runs from line %d to line %d: the final `ret` goes just above "
                     "the `}` on line %d, outside every `if` and loop.",
                     nameTok && nameTok->value ? nameTok->value : "fn", fnLine, bodyEndLine, bodyEndLine);
        /* A body whose indentation and braces disagree: the `}` the writer
         * left out is the likelier fix than another `ret` (rounds 421 to 429). */
        if (g_aetherSlipLine >= fnLine && g_aetherSlipLine <= bodyEndLine && n > 0 &&
            (size_t)n < sizeof(flowHint))
            snprintf(flowHint + n, sizeof(flowHint) - (size_t)n, "%s", aetherIndentSlipNote());
        reportAetherAstError(aetherSemanticGetSourcePath(), fnLine, "function",
                             "non-Void functions have a fallthrough path with no return value.", flowHint);
        p->hadError = true;
    }

    /* Value-copy array parameters at the call boundary: Aether's contract
     * (the ARR-001 model -- "arrays are value-copied at the call boundary")
     * vs. the VM's dynamic arrays, which are reference types by design. A
     * literal-built argument arrives as a static ArrayObj and copies on
     * write, but a concat-/setlength-built argument arrives aliased, so
     * `v[i] = x` inside the body would silently mutate the caller's array.
     * Prepend one un-alias step per array-typed parameter (see
     * buildArrayUnaliasStmtRank) so both construction styles behave
     * identically.
     * Runs after the FLOW-001 check above (a synthesized statement must not
     * turn an empty non-Void body into a "fallthrough path") and before the
     * @pre injection below (the guard still lands at children[0]; copies
     * never change parameter values, so guard-vs-copy order is immaterial). */
    /* AETHER_EXPERIMENT=arrays=ref (D8 census, src/aether/experiment.h): array
     * parameters by reference and no prologue copy. The forward prototype gets
     * the same marks, since the compiler reads parameter modes from it. */
    bool arraysByRef = aetherExperiment()->arrays == AETHER_ARRAYS_REF;
    if (arraysByRef) {
        for (int pi = 0; pi < params->child_count; pi++) {
            AST *paramDecl = params->children[pi];
            if (paramDecl && paramDecl->var_type == TYPE_ARRAY) paramDecl->by_ref = 1;
        }
    }
    if (hasBody && block && !p->hadError && !arraysByRef) {
        for (int pi = params->child_count - 1; pi >= 0; pi--) {
            AST *paramDecl = params->children[pi];
            if (!paramDecl || paramDecl->var_type != TYPE_ARRAY ||
                paramDecl->child_count == 0 || !paramDecl->children[0] ||
                paramDecl->children[0]->type != AST_VARIABLE ||
                !paramDecl->children[0]->token || !paramDecl->children[0]->token->value)
                continue;
            /* A nested parameter the body writes through its rows (`t[i][j] =
             * v`) is copied at every level; one it only reads keeps the
             * top-level copy, so a read-only grid helper stays O(rows). */
            int paramRank = 0;
            for (const AST *t = paramDecl->right; t && t->type == AST_ARRAY_TYPE; t = t->right)
                paramRank++;
            if (paramRank < 2 ||
                !aetherBodyWritesNested(block, paramDecl->children[0]->token->value))
                paramRank = 1;
            AST *copyStmt = buildArrayUnaliasStmtRank(paramDecl->children[0], paramRank, fnLine);
            addChild(block, NULL); /* grow capacity by one slot */
            for (int i = block->child_count - 1; i > 0; i--) {
                block->children[i] = block->children[i - 1];
            }
            block->children[0] = copyStmt;
            copyStmt->parent = block;
        }
    }

    /* Inject the @pre guard at the very start of the body, exactly where the
     * rewriter emits it (immediately after the opening brace). */
    if (block && preExpr && !p->hadError) {
        p->contractPreLine = preLine;
        AST *guard = buildContractGuard(p, preExpr, "pre", guardName, fnLine);
        if (guard) {
            addChild(block, NULL); /* grow capacity by one slot */
            for (int i = block->child_count - 1; i > 0; i--) {
                block->children[i] = block->children[i - 1];
            }
            block->children[0] = guard;
            guard->parent = block;
        }
    }
    /* A VOID function with a @post gets its guard before the implicit
     * fall-through close (no `result` to stage), matching the rewriter. Tuple and
     * value-returning fns handle @post at each `ret` instead; tuple fns are no
     * longer TYPE_VOID (they resolve to their synthesized record type), so this
     * condition already excludes them without an explicit !hasTupleReturn. */
    if (block && postExpr && !p->hadError && vtype == TYPE_VOID) {
        AST *guard = buildContractGuard(p, postExpr, "post", guardName, fnLine);
        if (guard) addChild(block, guard);
    }
    if (block && costLine > 0 && !p->hadError && !p->forwardScan && pscalCheckCostRequested()) {
        const char *costName = nameTok->value ? nameTok->value : "fn";
        if (costMs >= 0) {
            aetherInstrumentCost(p, block, costName, costMs, fnReturnTypeName, vtype == TYPE_VOID, fnLine);
        } else {
            char detail[240];
            if (costUnit[0])
                snprintf(detail, sizeof(detail),
                         "`@cost %lld %s` on `%s` is not checked: --check-cost times calls in "
                         "milliseconds, so it checks `ms` and `s` budgets only.",
                         costN, costUnit, costName);
            else
                snprintf(detail, sizeof(detail),
                         "`@cost %lld` on `%s` names no unit, so --check-cost does not check it: "
                         "write `@cost %lld ms` for a budget in milliseconds.",
                         costN, costName, costN);
            aetherSemanticReportCoded("COST-001", "contract", costLine, detail, 0);
        }
    }

    /* Restore the enclosing function's contract/tuple context. */
    p->currentTupleSig = prevTupleSig;
    p->currentPostExpr = prevPostExpr;
    p->contractPostLine = prevPostLine;
    p->currentFunctionName = prevFnName;
    p->currentReturnTypeName = prevReturnTypeName;
    p->currentFunctionIsMethod = prevIsMethod;
    free(preExpr);
    free(postExpr);
    free(fnReturnTypeName);
    bindingScopeLeave(p->bindings);

    if (p->hadError) {
        freeAST(params);
        if (returnTypeNode) freeAST(returnTypeNode);
        if (block) freeAST(block);
        freeToken(nameTok);
        return NULL;
    }

    /* If a non-void function declared no '->' return type but the body returns
     * a value, that is a user error; for Milestone 1 we follow the explicit
     * '->'. A Void function uses AST_PROCEDURE_DECL. */
    AST *func = (vtype == TYPE_VOID) ? newASTNode(AST_PROCEDURE_DECL, nameTok)
                                     : newASTNode(AST_FUNCTION_DECL, nameTok);
    /* Methods participate in the v-table (rea sets is_virtual + i_val=slot). */
    if (methodIndex >= 0) {
        func->is_virtual = true;
        func->i_val = methodIndex;
    }

    /* Move params into the function node's children[] (rea does this move). */
    if (params->child_count > 0) {
        func->children = params->children;
        func->child_count = params->child_count;
        func->child_capacity = params->child_capacity;
        for (int i = 0; i < func->child_count; i++) {
            if (func->children[i]) func->children[i]->parent = func;
        }
        params->children = NULL;
        params->child_count = 0;
        params->child_capacity = 0;
    }
    freeAST(params);

    if (vtype == TYPE_VOID) {
        setRight(func, block);          /* procedure: body on right, no ret type */
        if (returnTypeNode) freeAST(returnTypeNode);
    } else {
        setRight(func, returnTypeNode); /* function: return type on right */
        setExtra(func, block);          /*           body on extra */
    }
    setTypeAST(func, vtype);

    /* Inside a `mod { }` body, register under the module-qualified key
     * ("ModuleName.funcname") -- mirroring rea's own parser (ReaParser.inModule
     * / .currentModuleName in parser.c) and the qualified key rea's semantic
     * analysis registers module exports under (ensureModuleProcedureSymbol) and
     * the compiler reads back from (current_compilation_unit_name). Without
     * this, a bare, never-updated stub got registered here for module member
     * functions too, and the compiler's call-site lookup tries the bare name
     * FIRST -- finding that stale (arity always 0) stub instead of ever
     * reaching the qualified, correctly-arity'd symbol, so one module function
     * calling a sibling failed with a bogus "expects 0 arguments" error. */
    const char *regName = nameTok->value ? nameTok->value : "";
    char qualifiedName[MAX_SYMBOL_LENGTH * 2 + 2];
    if (p->currentModuleName && *p->currentModuleName) {
        snprintf(qualifiedName, sizeof(qualifiedName), "%s.%s", p->currentModuleName, regName);
        regName = qualifiedName;
    }
    /* A `use`d dependency file is parsed via its own, independent parse call
     * (loadModuleRecursive), after the program's own entry file already
     * registered its own top-level `main`. Without this guard, a dependency
     * file's stray top-level `main` (declared outside any `mod { }` block,
     * e.g. for the file's own standalone testing) reuses-and-overwrites the
     * entry file's already-registered bare "main" symbol, silently making
     * the dependency's main the program's entry point instead. Mirrors the
     * identical guard in rea's own parser.c function-registration tail. */
    bool suppressRegistration = !isMethod && !(p->currentModuleName && *p->currentModuleName) &&
                                 reaFrontendIsParsingLibraryFile() &&
                                 strcasecmp(regName, "main") == 0;
    if (!suppressRegistration && !isNested) {
        registerFunctionSymbol(func, regName, vtype, hasBody, isMethod);
    }
    return func;
}

/* ------------------------------------------------------------------ */
/* Nested functions (D62)                                              */
/* ------------------------------------------------------------------ */

/* A local or parameter of the host function, as a nested function sees it:
 * the declaring node is its identity (two `x`s in different blocks are two
 * entries). Nothing here is owned. */
typedef struct {
    const char *name;
    AST *decl;          /* VAR_DECL (local or parameter) or CONST_DECL */
    AST *typeNode;      /* the declared type node, or NULL (an untyped const) */
    VarType vt;
    AST *constValue;    /* a CONST_DECL's value, to type an untyped const */
} AetherNestedVis;

typedef struct AetherNestedFn {
    AST *func;          /* the parsed fn, with its own parameters only */
    char *name;         /* the name it was declared with */
    char *liftedName;
    char *retTypeName;  /* Aether return type name; NULL for Void */
    int id;             /* its marker's id */
    int line;
    bool reached;       /* the host walk has passed its marker */
    AST *scope;         /* the host block that declares it */
    AetherNestedVis *vis;   /* host locals visible at the declaration */
    int visCount;
    AetherNestedVis **caps; /* what it reads, transitively through siblings */
    int capCount;
    AetherNestedVis **writes; /* D64: the captures it assigns, also transitively */
    int *writeLines;          /* where each write (or the call that makes it) is */
    int writeCount;
    bool isPure;              /* D65: `@pure` above it */
} AetherNestedFn;

/* Each nested fn's name, host and line, for the SCOPE-001 hint of a call from
 * outside the host (a model tester's round 426). */
static void aetherNoteNestedFnNames(AetherParser *p, const char *hostName) {
    for (int i = 0; i < p->nestedFnCount; i++)
        aetherDiagNoteNestedFn(p->nestedFns[i].name, hostName, p->nestedFns[i].line);
}

typedef struct {
    AetherNestedVis *items;
    int count, cap;
} AetherNestedVisStack;

typedef struct {
    AST *call;
    int fn;                 /* index of the nested fn it calls */
    int from;               /* -1: the host body; else the calling nested fn */
    AetherNestedVis *vis;   /* host only: locals visible at the call */
    int visCount;
    const AST *parBlock;    /* the `par` block whose branch makes the call, or NULL */
    int parBranch;
} AetherNestedCall;

/* A host local named as an argument of a `par` branch's call (D64's par rule). */
typedef struct {
    const AST *parBlock;
    int parBranch;
    AetherNestedVis *v;
} AetherNestedParArg;

typedef struct {
    AetherParser *p;
    AetherNestedVisStack stack;
    AST **scopes;           /* the host blocks enclosing the walk position */
    int scopeCount, scopeCap;
    AetherNestedCall *calls;
    int callCount, callCap;
    const AST *parBlock;    /* the `par` branch the walk is inside, if any */
    int parBranch;
    AetherNestedParArg *parArgs;
    int parArgCount, parArgCap;
    bool failed;
} AetherNestedWalk;

static void nestedVisPush(AetherNestedVisStack *s, AetherNestedVis v) {
    if (s->count == s->cap) {
        int nc = s->cap ? s->cap * 2 : 16;
        AetherNestedVis *g = (AetherNestedVis *)realloc(s->items, (size_t)nc * sizeof(*g));
        if (!g) return;
        s->items = g;
        s->cap = nc;
    }
    s->items[s->count++] = v;
}

static AetherNestedVis *nestedVisSnapshot(const AetherNestedVisStack *s) {
    if (s->count == 0) return NULL;
    AetherNestedVis *copy = (AetherNestedVis *)malloc((size_t)s->count * sizeof(*copy));
    if (copy) memcpy(copy, s->items, (size_t)s->count * sizeof(*copy));
    return copy;
}

/* The innermost entry named `name` (Aether names ignore case), or NULL. */
static AetherNestedVis *nestedVisFind(AetherNestedVis *vis, int count, const char *name) {
    for (int i = count - 1; i >= 0; i--) {
        if (vis[i].name && strcasecmp(vis[i].name, name) == 0) return &vis[i];
    }
    return NULL;
}

static int nestedFnIndex(const AetherParser *p, const char *name) {
    if (!name) return -1;
    for (int i = 0; i < p->nestedFnCount; i++) {
        if (strcasecmp(p->nestedFns[i].name, name) == 0) return i;
    }
    return -1;
}

/* A function the front end writes itself (the worker of `par i in a..b`,
 * D118): registered like a lifted nested fn, its prototype and body queued in
 * liftedDecls for the program's top level. Takes `func`. */
static AST *nestedPrototype(AST *func);
void aetherRegisterSynthesizedFn(AetherParser *p, AST *func) {
    if (!p || !func || !func->token || !func->token->value) return;
    const char *name = func->token->value;
    aetherAstRegisterFunctionPurity(name, 0);
    aetherAstRegisterFunctionReturnsReal(name, 0);
    aetherAstRegisterTopLevelFunction(name);
    AST *proto = nestedPrototype(func);
    registerFunctionSymbol(func, name, func->var_type, true, false);
    if (!p->liftedDecls) p->liftedDecls = newASTNode(AST_COMPOUND, NULL);
    if (proto) addChild(p->liftedDecls, proto);
    addChild(p->liftedDecls, func);
}

/* A nested fn (D62) of the host being parsed, declared so far: inside its
 * host it shadows a builtin of the same name, as a top-level fn does
 * everywhere. */
bool aetherIsNestedFnName(const AetherParser *p, const char *name) {
    return p && nestedFnIndex(p, name) >= 0;
}

#define AETHER_NESTED_MARKER "__aether_nestedfn_"

static int nestedMarkerId(const AST *n) {
    if (!n || n->type != AST_COMPOUND || !n->token || !n->token->value) return -1;
    size_t ml = strlen(AETHER_NESTED_MARKER);
    if (strncmp(n->token->value, AETHER_NESTED_MARKER, ml) != 0) return -1;
    return atoi(n->token->value + ml);
}

static bool nestedIsCall(const AST *n) {
    return n && n->type == AST_PROCEDURE_CALL && !n->left &&
           n->token && n->token->value;
}

/* A record literal's `field: value` (an ASSIGN whose token is `:`): its left
 * side is a field name, not a variable. A field access's right side is a
 * field name too; the walks below skip both. */
static bool nestedIsFieldInit(const AST *n) {
    return n && n->type == AST_ASSIGN && n->token && n->token->value &&
           strcmp(n->token->value, ":") == 0;
}

static void nestedReport(AetherNestedWalk *w, int line, const char *kind, const char *detail,
                         const char *hint) {
    reportAetherAstError(aetherSemanticGetSourcePath(), line, kind, detail, hint);
    w->failed = true;
}

static void nestedValueUse(AetherNestedWalk *w, const char *name, int line) {
    char detail[240];
    snprintf(detail, sizeof(detail),
             "the nested function '%s' is not a value: it cannot be stored, passed or "
             "returned.", name);
    char hint[200];
    snprintf(hint, sizeof(hint), "call it directly, `%s(...)`, with its arguments.", name);
    nestedReport(w, line, "nested-fn", detail, hint);
}

static void nestedAddCall(AetherNestedWalk *w, AST *call, int fn, int from) {
    if (w->callCount == w->callCap) {
        int nc = w->callCap ? w->callCap * 2 : 16;
        AetherNestedCall *g = (AetherNestedCall *)realloc(w->calls, (size_t)nc * sizeof(*g));
        if (!g) { w->failed = true; return; }
        w->calls = g;
        w->callCap = nc;
    }
    AetherNestedCall *c = &w->calls[w->callCount++];
    c->call = call;
    c->fn = fn;
    c->from = from;
    c->vis = from < 0 ? nestedVisSnapshot(&w->stack) : NULL;
    c->visCount = from < 0 ? w->stack.count : 0;
    c->parBlock = w->parBlock;
    c->parBranch = w->parBranch;
}

/* `__aether_par_<N> = spawn call;`, one branch of a lowered `par` block
 * (parseParBlock): its branch number N, or 0. */
static int nestedParBranch(const AST *decl) {
    if (!decl || decl->type != AST_VAR_DECL || decl->child_count != 1 || !decl->left ||
        decl->left->type != AST_THREAD_SPAWN) return 0;
    const AST *v = decl->children[0];
    static const char kPrefix[] = "__aether_par_";
    if (!v || !v->token || !v->token->value ||
        strncmp(v->token->value, kPrefix, sizeof(kPrefix) - 1) != 0) return 0;
    return atoi(v->token->value + sizeof(kPrefix) - 1);
}


typedef struct {
    const char **items;
    int count, cap;
} AetherNameSet;

static bool nameSetHas(const AetherNameSet *s, const char *name) {
    for (int i = 0; i < s->count; i++) {
        if (strcasecmp(s->items[i], name) == 0) return true;
    }
    return false;
}

static void nestedCollectReads(const AST *n, AetherNameSet *out);

/* The host locals a `par` branch's call reads through its arguments (`work(xs)`
 * reads `xs` in that branch's thread), for D64's par rule. `vis` is what the
 * call sees; `own`, inside a nested fn, its own names (not host locals). */
static void nestedNoteParArgs(AetherNestedWalk *w, const AST *call, AetherNestedVis *vis,
                              int visCount, const AetherNameSet *own) {
    if (!call) return;
    AetherNameSet reads = {0};
    for (int i = 0; i < call->child_count; i++) nestedCollectReads(call->children[i], &reads);
    if (call->left) nestedCollectReads(call->left, &reads);
    for (int i = 0; i < reads.count; i++) {
        if (own && nameSetHas(own, reads.items[i])) continue;
        AetherNestedVis *v = nestedVisFind(vis, visCount, reads.items[i]);
        if (!v) continue;
        if (w->parArgCount == w->parArgCap) {
            int nc = w->parArgCap ? w->parArgCap * 2 : 16;
            AetherNestedParArg *g =
                (AetherNestedParArg *)realloc(w->parArgs, (size_t)nc * sizeof(*g));
            if (!g) break;
            w->parArgs = g;
            w->parArgCap = nc;
        }
        AetherNestedParArg *a = &w->parArgs[w->parArgCount++];
        a->parBlock = w->parBlock;
        a->parBranch = w->parBranch;
        a->v = v;
    }
    free(reads.items);
}

/* Walk the host body in order, tracking which host locals are visible: the
 * declaration point of each nested fn (its marker), and every host call to
 * one, with what is visible there. */
static void nestedWalkHost(AetherNestedWalk *w, AST *n) {
    if (!n || w->failed) return;
    AetherParser *p = w->p;
    int id = nestedMarkerId(n);
    if (id >= 0) {
        for (int i = 0; i < p->nestedFnCount; i++) {
            AetherNestedFn *f = &p->nestedFns[i];
            if (f->id != id) continue;
            f->reached = true;
            f->scope = w->scopeCount > 0 ? w->scopes[w->scopeCount - 1] : NULL;
            f->vis = nestedVisSnapshot(&w->stack);
            f->visCount = w->stack.count;
        }
        return;
    }
    switch (n->type) {
        case AST_VAR_DECL:
            if (nestedParBranch(n) > 0) {
                const AST *prevBlock = w->parBlock;
                int prevBranch = w->parBranch;
                w->parBlock = n->parent;
                w->parBranch = nestedParBranch(n);
                nestedNoteParArgs(w, n->left->left, w->stack.items, w->stack.count, NULL);
                nestedWalkHost(w, n->left);
                w->parBlock = prevBlock;
                w->parBranch = prevBranch;
                return;
            }
            nestedWalkHost(w, n->left);
            for (int i = 0; i < n->child_count; i++) {
                AST *v = n->children[i];
                if (!v || v->type != AST_VARIABLE || !v->token || !v->token->value) continue;
                AetherNestedVis e = { v->token->value, n, n->right, n->var_type, NULL };
                nestedVisPush(&w->stack, e);
            }
            return;
        case AST_CONST_DECL:
            nestedWalkHost(w, n->left);
            if (n->token && n->token->value) {
                AetherNestedVis e = { n->token->value, n, n->right, n->var_type, n->left };
                nestedVisPush(&w->stack, e);
            }
            return;
        case AST_COMPOUND: {
            int mark = w->stack.count;
            if (w->scopeCount == w->scopeCap) {
                int nc = w->scopeCap ? w->scopeCap * 2 : 16;
                AST **g = (AST **)realloc(w->scopes, (size_t)nc * sizeof(*g));
                if (!g) { w->failed = true; return; }
                w->scopes = g;
                w->scopeCap = nc;
            }
            w->scopes[w->scopeCount++] = n;
            for (int i = 0; i < n->child_count; i++) nestedWalkHost(w, n->children[i]);
            nestedWalkHost(w, n->left);
            nestedWalkHost(w, n->right);
            nestedWalkHost(w, n->extra);
            w->scopeCount--;
            w->stack.count = mark;
            return;
        }
        case AST_VARIABLE:
            if (n->token && n->token->value && nestedFnIndex(p, n->token->value) >= 0 &&
                !nestedVisFind(w->stack.items, w->stack.count, n->token->value)) {
                nestedValueUse(w, n->token->value, n->token->line);
            }
            return;
        case AST_FIELD_ACCESS:
            nestedWalkHost(w, n->left);
            return;
        default:
            if (nestedIsFieldInit(n)) {
                nestedWalkHost(w, n->right);
                return;
            }
            break;
    }
    if (nestedIsCall(n)) {
        int fi = nestedFnIndex(p, n->token->value);
        if (fi >= 0) nestedAddCall(w, n, fi, -1);
    }
    nestedWalkHost(w, n->left);
    nestedWalkHost(w, n->right);
    nestedWalkHost(w, n->extra);
    for (int i = 0; i < n->child_count; i++) nestedWalkHost(w, n->children[i]);
}

static void nameSetAdd(AetherNameSet *s, const char *name) {
    if (!name || nameSetHas(s, name)) return;
    if (s->count == s->cap) {
        int nc = s->cap ? s->cap * 2 : 16;
        const char **g = (const char **)realloc(s->items, (size_t)nc * sizeof(*g));
        if (!g) return;
        s->items = g;
        s->cap = nc;
    }
    s->items[s->count++] = name;
}

/* Every name the nested fn declares (parameters, locals, loop variables,
 * consts, compiler temps): none of them is a capture. */
static void nestedCollectDecls(const AST *n, AetherNameSet *out) {
    if (!n) return;
    if (n->type == AST_VAR_DECL) {
        for (int i = 0; i < n->child_count; i++) {
            const AST *v = n->children[i];
            if (v && v->type == AST_VARIABLE && v->token) nameSetAdd(out, v->token->value);
        }
    } else if (n->type == AST_CONST_DECL && n->token) {
        nameSetAdd(out, n->token->value);
    }
    nestedCollectDecls(n->left, out);
    nestedCollectDecls(n->right, out);
    nestedCollectDecls(n->extra, out);
    for (int i = 0; i < n->child_count; i++) nestedCollectDecls(n->children[i], out);
}

static void nestedCollectReads(const AST *n, AetherNameSet *out) {
    if (!n) return;
    if (n->type == AST_VARIABLE && n->token) nameSetAdd(out, n->token->value);
    if (n->type == AST_FIELD_ACCESS) { nestedCollectReads(n->left, out); return; }
    if (nestedIsFieldInit(n)) { nestedCollectReads(n->right, out); return; }
    nestedCollectReads(n->left, out);
    nestedCollectReads(n->right, out);
    nestedCollectReads(n->extra, out);
    for (int i = 0; i < n->child_count; i++) nestedCollectReads(n->children[i], out);
}

static void nestedPushDecl(const AST *n, AetherNestedVisStack *scopes) {
    if (n->type == AST_CONST_DECL && n->token && n->token->value) {
        AetherNestedVis e = { n->token->value, (AST *)n, NULL, n->var_type, NULL };
        nestedVisPush(scopes, e);
    }
    for (int i = 0; n->type == AST_VAR_DECL && i < n->child_count; i++) {
        const AST *v = n->children[i];
        if (!v || v->type != AST_VARIABLE || !v->token || !v->token->value) continue;
        AetherNestedVis e = { v->token->value, (AST *)n, NULL, n->var_type, NULL };
        nestedVisPush(scopes, e);
    }
}

/* The names a nested fn uses where none of its own declarations is in scope: `scopes`
 * holds the declarations in scope, innermost last. */
static void nestedCollectFree(const AST *n, AetherNestedVisStack *scopes, AetherNameSet *out) {
    if (!n) return;
    if (n->type == AST_VARIABLE) {
        if (n->token && n->token->value &&
            !nestedVisFind(scopes->items, scopes->count, n->token->value))
            nameSetAdd(out, n->token->value);
        return;
    }
    if (n->type == AST_FIELD_ACCESS) { nestedCollectFree(n->left, scopes, out); return; }
    if (nestedIsFieldInit(n)) { nestedCollectFree(n->right, scopes, out); return; }
    if (n->type == AST_VAR_DECL || n->type == AST_CONST_DECL) {
        nestedPushDecl(n, scopes);
        nestedCollectFree(n->left, scopes, out);
        return;
    }
    int mark = scopes->count;
    nestedCollectFree(n->left, scopes, out);
    nestedCollectFree(n->right, scopes, out);
    nestedCollectFree(n->extra, scopes, out);
    for (int i = 0; i < n->child_count; i++) nestedCollectFree(n->children[i], scopes, out);
    if (n->type == AST_COMPOUND) scopes->count = mark;
}

/* Is `name` one of the nested fn's own declarations where it makes `call`? */
static bool nestedCallIsShadowed(const AST *n, const AST *call, const char *name,
                                 AetherNestedVisStack *scopes, bool *found) {
    if (!n || *found) return false;
    if (n == call) {
        *found = true;
        return nestedVisFind(scopes->items, scopes->count, name) != NULL;
    }
    int mark = scopes->count;
    /* A declaration's own initializer already sees the new name. */
    nestedPushDecl(n, scopes);
    bool hit = nestedCallIsShadowed(n->left, call, name, scopes, found) ||
               nestedCallIsShadowed(n->right, call, name, scopes, found) ||
               nestedCallIsShadowed(n->extra, call, name, scopes, found);
    for (int i = 0; i < n->child_count && !*found; i++)
        hit = nestedCallIsShadowed(n->children[i], call, name, scopes, found);
    if (*found) return hit;
    if (n->type == AST_COMPOUND) scopes->count = mark;
    return false;
}

/* Takes a name out of the nested fn's own names when one of its inner blocks declares
 * it and the fn uses the host's variable of that name elsewhere: `if n > 0 { let n: Int
 * = 40; ... }` read no `n` at all and was "identifier 'n' not in scope" (2026-12-03).
 * The capture is a parameter, and the inner `let` hides it in its block. A name the
 * fn's own top block or its parameters declare stays its own. */
static void nestedDropInnerShadows(const AetherNestedFn *f, const AST *body, AetherNameSet *own) {
    AetherNameSet top = {0}, freeNames = {0};
    for (int i = 0; i < f->func->child_count; i++) nestedCollectDecls(f->func->children[i], &top);
    for (const AST *b = body; b; b = b->type == AST_COMPOUND && b->child_count == 1 && b->children[0] &&
                                          b->children[0]->type == AST_COMPOUND ? b->children[0] : NULL) {
        for (int i = 0; i < b->child_count; i++) {
            const AST *d = b->children[i];
            if (d && (d->type == AST_VAR_DECL || d->type == AST_CONST_DECL)) {
                if (d->type == AST_CONST_DECL && d->token) nameSetAdd(&top, d->token->value);
                for (int j = 0; d->type == AST_VAR_DECL && j < d->child_count; j++)
                    if (d->children[j] && d->children[j]->token) nameSetAdd(&top, d->children[j]->token->value);
            }
        }
    }
    AetherNestedVisStack scopes = {0};
    nestedCollectFree(body, &scopes, &freeNames);
    free(scopes.items);
    int kept = 0;
    for (int i = 0; i < own->count; i++) {
        const char *name = own->items[i];
        if (!nameSetHas(&top, name) && nameSetHas(&freeNames, name) &&
            nestedVisFind(f->vis, f->visCount, name))
            continue;
        own->items[kept++] = name;
    }
    own->count = kept;
    free(top.items);
    free(freeNames.items);
}

/* The variable an assignment target writes when it names the whole value or
 * an element of it (`x`, `xs[i]`, `g[i][j]`); NULL when the write goes
 * through a field (`st.count`, `ps[i].age`): records are shared, so that is
 * the allowed way to change state from a nested function. */
static const char *nestedWriteRoot(const AST *lv) {
    while (lv) {
        if (lv->type == AST_VARIABLE) return lv->token ? lv->token->value : NULL;
        if (lv->type != AST_ARRAY_ACCESS) return NULL;
        lv = lv->left;
    }
    return NULL;
}

static int nestedNodeLine(const AST *n) {
    if (!n) return 0;
    if (n->token && n->token->line > 0) return n->token->line;
    int l = nestedNodeLine(n->left);
    if (!l) l = nestedNodeLine(n->right);
    for (int i = 0; !l && i < n->child_count; i++) l = nestedNodeLine(n->children[i]);
    return l;
}

static bool nestedWritesHas(const AetherNestedFn *f, const AetherNestedVis *v) {
    for (int i = 0; i < f->writeCount; i++) {
        if (f->writes[i]->decl == v->decl && strcasecmp(f->writes[i]->name, v->name) == 0) return true;
    }
    return false;
}

static void nestedCapsAdd(AetherNestedFn *f, AetherNestedVis *v);

static bool nestedWritesAdd(AetherNestedFn *f, AetherNestedVis *v, int line) {
    if (nestedWritesHas(f, v)) return false;
    AetherNestedVis **g =
        (AetherNestedVis **)realloc(f->writes, (size_t)(f->writeCount + 1) * sizeof(*g));
    if (!g) return false;
    f->writes = g;
    int *gl = (int *)realloc(f->writeLines, (size_t)(f->writeCount + 1) * sizeof(*gl));
    if (!gl) return false;
    f->writeLines = gl;
    f->writes[f->writeCount] = v;
    f->writeLines[f->writeCount] = line;
    f->writeCount++;
    nestedCapsAdd(f, v);
    return true;
}

/* D64: the host locals the nested fn assigns, writes an element of, or resizes.
 * Calls that resize or step a variable in place (`setlength`, `inc`, `dec`) are
 * writes too: the array `+` lowering emits `setlength`. A write through a field
 * (`st.count = ...`) is not: records are shared already. Each written capture
 * becomes a by-reference parameter of the lifted fn, so the write reaches the
 * host's variable. */
static void nestedCollectWrites(AetherNestedWalk *w, AetherNestedFn *f, const AST *n,
                                const AetherNameSet *own) {
    if (!n || w->failed) return;
    const char *root = NULL;
    if (nestedIsFieldInit(n)) {
        nestedCollectWrites(w, f, n->right, own);
        return;
    }
    if (n->type == AST_ASSIGN) {
        root = nestedWriteRoot(n->left);
    } else if (nestedIsCall(n) && n->child_count > 0 &&
               (strcasecmp(n->token->value, "setlength") == 0 ||
                strcasecmp(n->token->value, "inc") == 0 ||
                strcasecmp(n->token->value, "dec") == 0 ||
                /* D68: the map writers (`m[k] = v`, `remove(m, k)`, a write
                 * into a stored value) change the map variable. */
                strcmp(n->token->value, "aether_map_set") == 0 ||
                strcmp(n->token->value, "aether_map_remove") == 0 ||
                strcmp(n->token->value, "aether_map_take") == 0)) {
        root = nestedWriteRoot(n->children[0]);
    }
    AetherNestedVis *v = (root && !nameSetHas(own, root)) ? nestedVisFind(f->vis, f->visCount, root)
                                                          : NULL;
    if (v) {
        /* A write to an inner variable that hides the name is not one to the host's. */
        const AST *body = f->func->type == AST_PROCEDURE_DECL ? f->func->right : f->func->extra;
        AetherNestedVisStack scopes = {0};
        bool found = false;
        if (nestedCallIsShadowed(body, n, root, &scopes, &found)) v = NULL;
        free(scopes.items);
    }
    if (v && v->decl && v->decl->type == AST_CONST_DECL) {
        char detail[200];
        snprintf(detail, sizeof(detail), "cannot assign to constant '%s'.", v->name);
        nestedReport(w, nestedNodeLine(n), "parser", detail,
                     "a `const` never changes: declare it with `let` if it must.");
        return;
    }
    if (v) nestedWritesAdd(f, v, nestedNodeLine(n));
    nestedCollectWrites(w, f, n->left, own);
    nestedCollectWrites(w, f, n->right, own);
    nestedCollectWrites(w, f, n->extra, own);
    for (int i = 0; i < n->child_count; i++) nestedCollectWrites(w, f, n->children[i], own);
}

/* Calls from one nested fn to itself or a sibling, and sibling names used as
 * values. */
static void nestedWalkInner(AetherNestedWalk *w, AST *n, int from, const AetherNameSet *own) {
    if (!n || w->failed) return;
    if (nestedParBranch(n) > 0) {
        const AST *prevBlock = w->parBlock;
        int prevBranch = w->parBranch;
        w->parBlock = n->parent;
        w->parBranch = nestedParBranch(n);
        AetherNestedFn *f = &w->p->nestedFns[from];
        nestedNoteParArgs(w, n->left->left, f->vis, f->visCount, own);
        nestedWalkInner(w, n->left, from, own);
        w->parBlock = prevBlock;
        w->parBranch = prevBranch;
        return;
    }
    if (n->type == AST_FIELD_ACCESS) { nestedWalkInner(w, n->left, from, own); return; }
    if (nestedIsFieldInit(n)) { nestedWalkInner(w, n->right, from, own); return; }
    if (n->type == AST_VARIABLE && n->token && n->token->value &&
        nestedFnIndex(w->p, n->token->value) >= 0 && !nameSetHas(own, n->token->value)) {
        nestedValueUse(w, n->token->value, n->token->line);
        return;
    }
    if (nestedIsCall(n)) {
        int fi = nestedFnIndex(w->p, n->token->value);
        if (fi >= 0) nestedAddCall(w, n, fi, from);
    }
    nestedWalkInner(w, n->left, from, own);
    nestedWalkInner(w, n->right, from, own);
    nestedWalkInner(w, n->extra, from, own);
    for (int i = 0; i < n->child_count; i++) nestedWalkInner(w, n->children[i], from, own);
}

static bool nestedCapsHas(const AetherNestedFn *f, const AetherNestedVis *v) {
    for (int i = 0; i < f->capCount; i++) {
        if (f->caps[i]->decl == v->decl && strcasecmp(f->caps[i]->name, v->name) == 0) return true;
    }
    return false;
}

static void nestedCapsAdd(AetherNestedFn *f, AetherNestedVis *v) {
    if (nestedCapsHas(f, v)) return;
    AetherNestedVis **g =
        (AetherNestedVis **)realloc(f->caps, (size_t)(f->capCount + 1) * sizeof(*g));
    if (!g) return;
    f->caps = g;
    f->caps[f->capCount++] = v;
}

/* The parameter declaration for capture `v` of a lifted fn: the host's own
 * type node. It gets none of the prologue copies parseFnDecl gives a declared
 * array parameter (the VM passes an array by sharing it), so a capture the
 * nested fn only reads is read uncopied, and recursion over a board array pays
 * no copy per call. A capture it writes (D64) is `by_ref`, so the write reaches
 * the host's variable; the D8 by-reference shims (experiment.c) then give a
 * written array value semantics where it is read whole (`let c = xs;`,
 * `ret xs;`) and normalise a literal-built array before a call resizes it
 * (results/decisions/arrays_2026-10-07.md, shims 2 and 3). A read-only capture
 * stays a value parameter: that is the D62 path, with nothing to shim. NULL
 * when an untyped const has no literal value to type it. */
static AST *nestedCaptureParam(const AetherNestedVis *v, int line, bool byRef) {
    AST *typeNode = v->typeNode ? copyAST(v->typeNode) : NULL;
    VarType vt = v->vt;
    if (!typeNode && v->constValue) {
        const char *tn = NULL;
        switch (v->constValue->type) {
            case AST_NUMBER:
                tn = (v->constValue->token && v->constValue->token->type == TOKEN_REAL_CONST)
                         ? "Real" : "Int";
                break;
            case AST_STRING: tn = "Text"; break;
            case AST_BOOLEAN: tn = "Bool"; break;
            default: break;
        }
        if (tn) typeNode = buildTypeNodeFromName(tn, strlen(tn), line, &vt);
    }
    if (!typeNode) return NULL;
    Token *nameTok = newToken(TOKEN_IDENTIFIER, v->name, line, 0);
    AST *var = newASTNode(AST_VARIABLE, nameTok);
    setTypeAST(var, vt);
    AST *decl = newASTNode(AST_VAR_DECL, NULL);
    addChild(decl, var);
    setRight(decl, typeNode);
    setTypeAST(decl, vt);
    decl->by_ref = byRef ? 1 : 0;
    return decl;
}

static AST *nestedPrototype(AST *func) {
    AST *proto = copyAST(func);
    if (!proto) return NULL;
    if (proto->type == AST_PROCEDURE_DECL) {
        if (proto->right) { freeAST(proto->right); proto->right = NULL; }
    } else if (proto->extra) {
        freeAST(proto->extra);
        proto->extra = NULL;
    }
    return proto;
}

/* Lambda lifting (D62, D64). Each nested fn of the host `hostName` becomes a
 * top-level fn `__aether_<host>_<name>` with one extra parameter per host local
 * it reads or writes, directly or through the siblings it calls; every call,
 * from the host or a sibling, passes those locals by name. A local it writes
 * is passed by reference, so the host's variable changes and every later read
 * sees the new value; one it only reads is passed by value, uncopied. Each
 * activation of the host passes its own variables, so a recursive host is
 * correct. The prototypes and lifted fns go to p->liftedDecls. Returns false
 * after reporting. */
static bool aetherLiftNestedFns(AetherParser *p, AST *params, AST *block, const char *hostName) {
    AetherNestedWalk w;
    memset(&w, 0, sizeof(w));
    w.p = p;
    for (int i = 0; params && i < params->child_count; i++) {
        AST *pd = params->children[i];
        if (!pd || pd->type != AST_VAR_DECL) continue;
        for (int j = 0; j < pd->child_count; j++) {
            AST *v = pd->children[j];
            if (!v || v->type != AST_VARIABLE || !v->token || !v->token->value) continue;
            AetherNestedVis e = { v->token->value, pd, pd->right, pd->var_type, NULL };
            nestedVisPush(&w.stack, e);
        }
    }
    nestedWalkHost(&w, block);

    AetherNameSet *own = (AetherNameSet *)calloc((size_t)p->nestedFnCount, sizeof(*own));
    for (int k = 0; own && !w.failed && k < p->nestedFnCount; k++) {
        AetherNestedFn *f = &p->nestedFns[k];
        AST *body = f->func->type == AST_PROCEDURE_DECL ? f->func->right : f->func->extra;
        for (int i = 0; i < f->func->child_count; i++) nestedCollectDecls(f->func->children[i], &own[k]);
        nestedCollectDecls(body, &own[k]);
        nestedDropInnerShadows(f, body, &own[k]);
        AetherNameSet reads = {0};
        nestedCollectReads(body, &reads);
        /* Direct captures: what it reads that the host has visible at its
         * declaration and it does not declare itself (innermost wins). */
        for (int i = f->visCount - 1; i >= 0; i--) {
            AetherNestedVis *v = &f->vis[i];
            if (!nameSetHas(&reads, v->name) || nameSetHas(&own[k], v->name)) continue;
            if (nestedVisFind(f->vis, f->visCount, v->name) != v) continue; /* shadowed */
            nestedCapsAdd(f, v);
        }
        free(reads.items);
        /* The @pre/@post guards are in the body already (parseFnDecl), so a
         * contract over a capture makes it a capture like any other read. */
        nestedCollectWrites(&w, f, body, &own[k]);
        nestedWalkInner(&w, body, k, &own[k]);
    }

    /* Through sibling calls, to a fixed point: a caller passes everything its
     * callee reads, so it reads that too, and it must see the same locals. */
    for (bool changed = true; changed && !w.failed;) {
        changed = false;
        for (int c = 0; c < w.callCount && !w.failed; c++) {
            AetherNestedCall *call = &w.calls[c];
            if (call->from < 0 || call->from == call->fn) continue;
            AetherNestedFn *caller = &p->nestedFns[call->from];
            AetherNestedFn *callee = &p->nestedFns[call->fn];
            for (int i = 0; i < callee->capCount; i++) {
                AetherNestedVis *cv = callee->caps[i];
                if (nestedCapsHas(caller, cv)) continue;
                AetherNestedVis *seen = nestedVisFind(caller->vis, caller->visCount, cv->name);
                if (!seen || seen->decl != cv->decl || nameSetHas(&own[call->from], cv->name)) {
                    char detail[320];
                    snprintf(detail, sizeof(detail),
                             "the nested function '%s' calls '%s', which reads '%s', but "
                             "'%s' is not visible where '%s' is declared.",
                             caller->name, callee->name, cv->name, cv->name, caller->name);
                    nestedReport(&w, nestedNodeLine(call->call), "scope", detail,
                                 "declare the local before both nested functions, or pass it "
                                 "as a parameter.");
                    break;
                }
                nestedCapsAdd(caller, seen);
                changed = true;
            }
            /* A caller passes a written capture through by reference, so its
             * callee's write reaches the host (writes are a subset of caps,
             * whose visibility the loop above checked). */
            for (int i = 0; i < callee->writeCount && !w.failed; i++) {
                AetherNestedVis *seen =
                    nestedVisFind(caller->vis, caller->visCount, callee->writes[i]->name);
                if (seen && nestedWritesAdd(caller, seen, nestedNodeLine(call->call))) changed = true;
            }
        }
    }

    /* A call hands the captures over by name: from a block of the caller that hides the
     * name, the callee would get the inner variable. */
    for (int c = 0; c < w.callCount && !w.failed; c++) {
        AetherNestedCall *call = &w.calls[c];
        if (call->from < 0) continue;
        AetherNestedFn *caller = &p->nestedFns[call->from];
        AetherNestedFn *callee = &p->nestedFns[call->fn];
        const AST *body = caller->func->type == AST_PROCEDURE_DECL ? caller->func->right : caller->func->extra;
        for (int i = 0; i < callee->capCount && !w.failed; i++) {
            const char *name = callee->caps[i]->name;
            AetherNestedVisStack scopes = {0};
            bool found = false;
            bool hidden = nestedCallIsShadowed(body, call->call, name, &scopes, &found);
            free(scopes.items);
            if (!hidden) continue;
            char detail[320];
            snprintf(detail, sizeof(detail),
                     "the nested function '%s' calls '%s', which reads '%s' of '%s', but '%s' is another "
                     "variable where it calls it.",
                     caller->name, callee->name, name, hostName, name);
            nestedReport(&w, nestedNodeLine(call->call), "scope", detail, "give the inner variable another name.");
        }
    }

    /* D65: `@pure` above a nested fn means what it means on any fn, and a
     * pure fn reads its captures as inputs; changing the enclosing function's
     * variable is a side effect, so a pure nested fn cannot write one, itself
     * or through a sibling. (Effects and calls are checked as on any fn.) */
    for (int k = 0; k < p->nestedFnCount && !w.failed; k++) {
        AetherNestedFn *f = &p->nestedFns[k];
        if (!f->isPure || f->writeCount == 0) continue;
        char detail[320];
        snprintf(detail, sizeof(detail),
                 "pure function '%s' cannot change '%s' of its enclosing function '%s': "
                 "a pure nested function may read the enclosing locals, not assign them.",
                 f->name, f->writes[0]->name, hostName);
        reportAetherAstErrorWithCode(f->writeLines[0], "ANN-001", detail,
                                     "drop `@pure`, or return the new value and assign it in "
                                     "the enclosing function.");
        w.failed = true;
    }

    /* D64's par rule: the branches of a `par` block run at once, so a local
     * that a nested fn changes in one branch must not be used by another (the
     * shared-record race PAR-001 already rejects). */
    for (int a = 0; a < w.callCount && !w.failed; a++) {
        AetherNestedCall *ca = &w.calls[a];
        if (!ca->parBlock) continue;
        AetherNestedFn *fa = &p->nestedFns[ca->fn];
        for (int i = 0; i < fa->writeCount && !w.failed; i++) {
            AetherNestedVis *x = fa->writes[i];
            const char *other = NULL;
            for (int b = 0; b < w.callCount && !other; b++) {
                AetherNestedCall *cb = &w.calls[b];
                if (cb->parBlock != ca->parBlock || cb->parBranch == ca->parBranch) continue;
                AetherNestedFn *fb = &p->nestedFns[cb->fn];
                if (nestedCapsHas(fb, x)) other = fb->name;
            }
            for (int q = 0; q < w.parArgCount && !other; q++) {
                AetherNestedParArg *u = &w.parArgs[q];
                if (u->parBlock == ca->parBlock && u->parBranch != ca->parBranch &&
                    u->v->decl == x->decl && strcasecmp(u->v->name, x->name) == 0)
                    other = "";
            }
            if (!other) continue;
            const char *path = aetherSemanticGetSourcePath();
            int line = nestedNodeLine(ca->call);
            if (path && *path) aetherDiagf("%s:%d: ", path, line);
            aetherDiagf("[PAR-001] Aether par error: the nested function '%s' changes '%s' in "
                        "one par branch, and another branch uses '%s'; the branches run at "
                        "the same time, which races.\n",
                        fa->name, x->name, x->name);
            aetherDiagf("hint: change '%s' from one par branch only, or give each branch its "
                        "own variable and combine the results after the `par { ... }` "
                        "block.\n", x->name);
            aetherReportGuideHelp("PAR-001");
            w.failed = true;
        }
    }

    /* Each call: declared before it, in a block that encloses it, with the
     * right argument count, and seeing the same locals the callee reads. */
    for (int c = 0; c < w.callCount && !w.failed; c++) {
        AetherNestedCall *call = &w.calls[c];
        AetherNestedFn *callee = &p->nestedFns[call->fn];
        int line = nestedNodeLine(call->call);
        int want = callee->func->child_count;
        int given = call->call->child_count;
        if (given != want) {
            char detail[240];
            snprintf(detail, sizeof(detail), "%s arguments for '%s': it takes %d, %d given.",
                     given > want ? "Too many" : "Too few", callee->name, want, given);
            nestedReport(&w, line, "parser", detail, NULL);
            break;
        }
        if (call->from >= 0) continue;
        if (!callee->reached) {
            char detail[240];
            snprintf(detail, sizeof(detail),
                     "the nested function '%s' is called before its declaration.", callee->name);
            nestedReport(&w, line, "scope", detail,
                         "declare a nested function above its first call.");
            break;
        }
        for (int i = 0; i < callee->capCount && !w.failed; i++) {
            AetherNestedVis *cv = callee->caps[i];
            AetherNestedVis *here = nestedVisFind(call->vis, call->visCount, cv->name);
            if (!here || here->decl != cv->decl) {
                char detail[320];
                snprintf(detail, sizeof(detail),
                         "'%s' here is not the '%s' that the nested function '%s' reads.",
                         cv->name, cv->name, callee->name);
                nestedReport(&w, line, "scope", detail,
                             "rename the inner variable, or call the function outside its "
                             "block.");
            }
        }
    }
    /* A nested fn declared in an inner block is visible only inside it. */
    for (int c = 0; c < w.callCount && !w.failed; c++) {
        AetherNestedCall *call = &w.calls[c];
        AetherNestedFn *callee = &p->nestedFns[call->fn];
        if (call->from >= 0 || !callee->scope || callee->scope == block) continue;
        bool inside = false;
        for (const AST *a = call->call; a && !inside; a = a->parent) inside = (a == callee->scope);
        if (!inside) {
            char detail[240];
            snprintf(detail, sizeof(detail),
                     "the nested function '%s' is declared inside a block and is not visible "
                     "here.", callee->name);
            nestedReport(&w, nestedNodeLine(call->call), "scope", detail,
                         "declare it directly in the function body.");
        }
    }

    bool ok = !w.failed;
    if (ok) {
        AST *protos = newASTNode(AST_COMPOUND, NULL);
        AST *defs = newASTNode(AST_COMPOUND, NULL);
        for (int k = 0; k < p->nestedFnCount; k++) {
            AetherNestedFn *f = &p->nestedFns[k];
            size_t ln = strlen(hostName) + strlen(f->name) + 16;
            f->liftedName = (char *)malloc(ln);
            if (f->liftedName) snprintf(f->liftedName, ln, "__aether_%s_%s", hostName, f->name);
        }
        for (int c = 0; c < w.callCount; c++) {
            AetherNestedCall *call = &w.calls[c];
            AetherNestedFn *callee = &p->nestedFns[call->fn];
            if (!callee->liftedName) continue;
            int line = nestedNodeLine(call->call);
            free(call->call->token->value);
            call->call->token->value = strdup(callee->liftedName);
            call->call->token->length = strlen(callee->liftedName);
            for (int i = 0; i < callee->capCount; i++) {
                addChild(call->call, buildVarRef(callee->caps[i]->name, callee->caps[i]->vt, line));
            }
        }
        for (int k = 0; k < p->nestedFnCount && ok; k++) {
            AetherNestedFn *f = &p->nestedFns[k];
            if (!f->liftedName) { ok = false; break; }
            for (int i = 0; i < f->capCount; i++) {
                bool byRef = nestedWritesHas(f, f->caps[i]);
                AST *pd = nestedCaptureParam(f->caps[i], f->line, byRef);
                if (byRef) aetherNoteByRefCaptures();
                if (!pd) {
                    char detail[240];
                    snprintf(detail, sizeof(detail),
                             "the nested function '%s' reads the const '%s', whose type it "
                             "cannot name.", f->name, f->caps[i]->name);
                    reportAetherAstError(aetherSemanticGetSourcePath(), f->line, "nested-fn",
                                         detail, "give the const a type: `const N: Int = ...;`.");
                    ok = false;
                    break;
                }
                addChild(f->func, pd);
            }
            if (!ok) break;
            free(f->func->token->value);
            f->func->token->value = strdup(f->liftedName);
            f->func->token->length = strlen(f->liftedName);
            int returnsReal = (f->func->var_type == TYPE_REAL || f->func->var_type == TYPE_DOUBLE ||
                               f->func->var_type == TYPE_FLOAT ||
                               f->func->var_type == TYPE_LONG_DOUBLE);
            aetherAstRegisterFunctionPurity(f->liftedName, f->isPure ? 1 : 0);
            aetherAstRegisterFunctionDisplayName(f->liftedName, f->name);
            aetherAstRegisterFunctionReturnsReal(f->liftedName, returnsReal);
            aetherAstRegisterTopLevelFunction(f->liftedName);
            if (f->retTypeName && p->funcReturns) {
                bindingTableSet(p->funcReturns, f->liftedName, f->retTypeName);
            }
            addChild(protos, nestedPrototype(f->func));
            registerFunctionSymbol(f->func, f->liftedName, f->func->var_type, true, false);
            addChild(defs, f->func);
            f->func = NULL; /* owned by defs */
        }
        if (ok) {
            if (!p->liftedDecls) p->liftedDecls = newASTNode(AST_COMPOUND, NULL);
            for (int i = 0; i < protos->child_count; i++) {
                addChild(p->liftedDecls, protos->children[i]);
                protos->children[i] = NULL;
            }
            for (int i = 0; i < defs->child_count; i++) {
                addChild(p->liftedDecls, defs->children[i]);
                defs->children[i] = NULL;
            }
        } else {
            p->hadError = true;
        }
        freeAST(protos);
        freeAST(defs);
    } else {
        p->hadError = true;
    }

    for (int k = 0; own && k < p->nestedFnCount; k++) free(own[k].items);
    free(own);
    for (int c = 0; c < w.callCount; c++) free(w.calls[c].vis);
    free(w.calls);
    free(w.parArgs);
    free(w.scopes);
    free(w.stack.items);
    return ok;
}

/* Release the host's nested-fn records (whatever lifting did not take). */
static void aetherFreeNestedFns(AetherParser *p) {
    for (int k = 0; k < p->nestedFnCount; k++) {
        AetherNestedFn *f = &p->nestedFns[k];
        if (f->func) freeAST(f->func);
        free(f->name);
        free(f->liftedName);
        free(f->retTypeName);
        free(f->vis);
        free(f->caps);
        free(f->writes);
        free(f->writeLines);
    }
    p->nestedFnCount = 0;
}

/* `fn NAME(...) -> T { ... }` in the body of a free top-level function (D62).
 * Parsed as any fn, with the host's locals still typed in the inference
 * table, which is restored afterwards so the nested fn's own parameters and
 * locals do not retype the host's. Returns the empty marker block that holds
 * its place in the host body. */
static AST *aetherParseNestedFn(AetherParser *p) {
    int line = p->current.line;
    AetherBindingTable *bt = p->bindings;
    size_t savedCount = bt ? bt->count : 0;
    char **savedTypes = NULL;
    if (bt && savedCount) {
        savedTypes = (char **)calloc(savedCount, sizeof(*savedTypes));
        for (size_t i = 0; savedTypes && i < savedCount; i++) {
            savedTypes[i] = bt->items[i].typeName ? strdup(bt->items[i].typeName) : NULL;
        }
    }
    bool prevHost = p->nestedHost;
    p->nestedHost = false;
    p->inNestedFn = true;
    p->nestedFnPure = false;
    AST *func = parseFnDecl(p);
    p->inNestedFn = false;
    p->nestedHost = prevHost;
    if (bt) {
        for (size_t i = savedCount; i < bt->count; i++) {
            free(bt->items[i].name);
            free(bt->items[i].typeName);
        }
        if (bt->count > savedCount) bt->count = savedCount;
        for (size_t i = 0; savedTypes && i < savedCount && i < bt->count; i++) {
            if (!savedTypes[i]) continue;
            free(bt->items[i].typeName);
            bt->items[i].typeName = savedTypes[i];
            savedTypes[i] = NULL;
        }
        for (size_t i = 0; savedTypes && i < savedCount; i++) free(savedTypes[i]);
    }
    free(savedTypes);
    if (!func) {
        p->hadError = true;
        return NULL;
    }
    if (p->nestedFnCount == p->nestedFnCap) {
        int nc = p->nestedFnCap ? p->nestedFnCap * 2 : 4;
        AetherNestedFn *g = (AetherNestedFn *)realloc(p->nestedFns, (size_t)nc * sizeof(*g));
        if (!g) { freeAST(func); p->hadError = true; return NULL; }
        p->nestedFns = g;
        p->nestedFnCap = nc;
    }
    const char *name = func->token && func->token->value ? func->token->value : "";
    if (nestedFnIndex(p, name) >= 0) {
        char detail[200];
        snprintf(detail, sizeof(detail),
                 "the nested function '%s' is declared twice in this function.", name);
        reportAetherAstError(aetherSemanticGetSourcePath(), line, "redeclaration", detail,
                             "rename one of them.");
        freeAST(func);
        p->hadError = true;
        return NULL;
    }
    AetherNestedFn *f = &p->nestedFns[p->nestedFnCount++];
    memset(f, 0, sizeof(*f));
    f->func = func;
    f->name = strdup(name);
    const char *rt = p->funcReturns ? bindingTableGet(p->funcReturns, name, strlen(name)) : NULL;
    f->retTypeName = (rt && func->var_type != TYPE_VOID) ? strdup(rt) : NULL;
    f->id = p->nextNestedFnId++;
    f->line = line;
    f->isPure = p->nestedFnPure;
    char marker[48];
    snprintf(marker, sizeof(marker), AETHER_NESTED_MARKER "%d", f->id);
    return newASTNode(AST_COMPOUND, newToken(TOKEN_IDENTIFIER, marker, line, 0));
}

/* ------------------------------------------------------------------ */
/* const declarations (top-level or block)                             */
/* ------------------------------------------------------------------ */

/* const [Type] NAME = expr;  ->  AST_CONST_DECL (token=name, left=value,
 * right=type node or NULL), mirroring rea parseConstDecl. At top level
 * (functionDepth==0) the value is folded and registered with addCompilerConstant
 * so later references resolve -- the contract for `const X = ...;
 * let y = X;`. Aether writes the type *after* the name (`const NAME: T = e`),
 * unlike Rea's `const T NAME = e`, so we accept the Aether form and build the
 * same node. The binding is recorded for inferred-let type resolution. */
static AST *parseConstDecl(AetherParser *p) {
    aetherAdvance(p); /* consume 'const' */

    if (!aetherTokenIsIdentifierLike(&p->current)) {
        if (!reportReservedMemberName(&p->current, "const"))
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected name after 'const'.", NULL);
        p->hadError = true;
        return NULL;
    }
    Token *nameTok = currentAsIdentifier(p);
    if (!nameTok) return NULL;
    aetherAdvance(p); /* consume name */

    AST *typeNode = NULL;
    VarType vtype = TYPE_UNKNOWN;
    char *declaredTypeName = NULL;
    if (p->current.type == REA_TOKEN_COLON) {
        aetherAdvance(p); /* consume ':' */
        if (p->current.type == REA_TOKEN_EOF || p->current.type == REA_TOKEN_EQUAL ||
            p->current.type == REA_TOKEN_SEMICOLON) {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected type after ':'.", NULL);
            p->hadError = true;
            freeToken(nameTok);
            return NULL;
        }
        declaredTypeName = (char *)malloc(p->current.length + 1);
        if (declaredTypeName) {
            memcpy(declaredTypeName, p->current.start, p->current.length);
            declaredTypeName[p->current.length] = '\0';
        }
        typeNode = buildTypeNode(p->current.start, p->current.length, p->current.line, &vtype);
        aetherAdvance(p); /* consume type name */
        /* `const TAGS: Text[] = [...]` and `const M: Map[Text, Int] = {...}`:
         * a const's type is one word, so the `[` after it drew "const
         * declaration requires '= value'" although the value was there (a
         * model tester, 2026-12-01). */
        if (p->current.type == REA_TOKEN_LEFT_BRACKET ||
            (declaredTypeName && strcmp(declaredTypeName, "Map") == 0)) {
            reportAetherAstErrorWithCode(
                p->current.line, "SYN-001",
                "a const holds one Int, Real, Text or Bool value: an array or a map cannot be a "
                "const.",
                /* Inside `mod` a `let` is refused too (and above it, D114): the
                 * hint led a model tester to a second refusal (its round 392). */
                g_aetherParsingModMember
                    ? "inside `mod`, export a function that returns it: `export fn tags() -> "
                      "Text[] { ret [\"a\", \"b\"]; }`, and call `tags()`."
                    : "declare it with a top-level `let`: `let TAGS: Text[] = [\"a\", \"b\"];` or `let "
                      "M: Map[Text, Int] = {\"a\": 1};`.");
            p->hadError = true;
            freeToken(nameTok);
            if (typeNode) freeAST(typeNode);
            free(declaredTypeName);
            return NULL;
        }
    }

    if (p->current.type != REA_TOKEN_EQUAL) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "const declaration requires '= value'.", NULL);
        p->hadError = true;
        freeToken(nameTok);
        if (typeNode) freeAST(typeNode);
        free(declaredTypeName);
        return NULL;
    }
    ReaToken eq = p->current;
    aetherAdvance(p); /* consume '=' */
    aetherNoteOperator(p, &eq);
    AST *value = parseExpr(p);
    if (!value) {
        aetherReportMissingExpr(p, NULL);
        freeToken(nameTok);
        if (typeNode) freeAST(typeNode);
        free(declaredTypeName);
        return NULL;
    }
    if (p->current.type == REA_TOKEN_SEMICOLON) {
        aetherAdvance(p);
    }

    /* `const ps = [1, 2];`, `const m = {"a": 1};` and, at the top level,
     * `const k = mk(1);`: with no declared type these reached the back end, which
     * printed an uncoded "L2: Constant 'ps' must be compile-time evaluable." (a
     * model tester's JavaScript series, checked ahead). */
    if (!p->forwardScan && !p->hadError) {
        bool collection = value->type == AST_ARRAY_LITERAL ||
                          (value->type == AST_PROCEDURE_CALL && value->token && value->token->value &&
                           strcmp(value->token->value, "aether_map_of") == 0);
        bool notConstant = false;
        if (!collection && p->functionDepth == 0) {
            Value cv = evaluateCompileTimeValue(value);
            notConstant = VALUE_TYPE(cv) == TYPE_VOID || VALUE_TYPE(cv) == TYPE_UNKNOWN;
            freeValue(&cv);
        }
        if (collection || notConstant) {
            char hint[320];
            if (g_aetherParsingModMember)
                snprintf(hint, sizeof(hint), "inside `mod`, export a function that returns it: `export fn %.40s() -> "
                         "T { ret ...; }`, and call `%.40s()`.", nameTok->value, nameTok->value);
            else {
                char *tn = declaredTypeName ? strdup(declaredTypeName) : inferLetTypeName(p, value);
                if (!tn && value->type == AST_ARRAY_LITERAL && value->child_count > 0 && value->children[0]) {
                    const char *en = aetherTypeNameForVarType(value->children[0]->var_type);
                    if (en) {
                        size_t len = strlen(en) + 3;
                        tn = (char *)malloc(len);
                        if (tn) snprintf(tn, len, "%s[]", en);
                    }
                }
                snprintf(hint, sizeof(hint), "declare it with a %s`let`: `let %.40s: %.60s = ...;`.",
                         p->functionDepth > 0 ? "" : "top-level ", nameTok->value, tn ? tn : "Type");
                free(tn);
            }
            reportAetherAstErrorWithCode(
                nameTok->line, "SYN-001",
                collection ? "a const holds one Int, Real, Text or Bool value: an array or a map cannot be a const."
                           : "a const's value is fixed when the program is compiled, so it cannot call a function "
                             "or read a variable.",
                hint);
            p->hadError = true;
        }
    }

    AST *node = newASTNode(AST_CONST_DECL, nameTok);
    setLeft(node, value);
    if (typeNode) setRight(node, typeNode);
    setTypeAST(node, value->var_type);

    /* Record the binding for inferred-let resolution. Prefer the explicit type
     * name; otherwise derive it from the value's computed var_type. */
    if (!declaredTypeName) {
        const char *vn = aetherTypeNameForVarType(value->var_type);
        if (vn) declaredTypeName = strdup(vn);
    }
    if (declaredTypeName)
        bindingTableSet(p->bindings, nameTok->value, declaredTypeName);

    /* Fold + register the compile-time value (rea parseConstDecl tail). Suppressed
     * during the forward-declaration pre-pass: the real pass registers it, and
     * addCompilerConstant warns on the redefinition a double registration causes. */
    {
        Value v = evaluateCompileTimeValue(value);
        if (VALUE_TYPE(v) != TYPE_VOID && VALUE_TYPE(v) != TYPE_UNKNOWN) {
            if (p->functionDepth == 0 && !p->forwardScan) {
                addCompilerConstant(nameTok->value, &v, nameTok->line);
            }
            if (!typeNode) setTypeAST(node, VALUE_TYPE(v));
        }
        freeValue(&v);
    }
    free(declaredTypeName);
    return node;
}

/* Top-level/statement dispatcher kept under a distinct name for the forward
 * declaration; const parsing is identical at either depth (parseConstDecl reads
 * functionDepth to decide on compile-time folding). */
static AST *parseConstDeclTop(AetherParser *p) {
    return parseConstDecl(p);
}

/* ------------------------------------------------------------------ */
/* Constant record-field default values (`field: Type = <const>`)      */
/* ------------------------------------------------------------------ */

/* A declared field default must be a compile-time constant: the construction
 * path (pscal-core's emitDefaultFieldInitializers) folds it with
 * evaluateCompileTimeValue and bakes the result into every `new T()` and every
 * unset field of `new T { ... }`. Allow literals, the (again constant) array
 * literal, and constant unary/binary expressions over them; reject anything
 * that reads another field, `self`, or calls a function -- those have
 * evaluation-order/purity concerns, are FIELD-003, and belong at construction
 * time (`new T { field: value }`). */
static bool aetherFieldDefaultIsConstant(const AST *e) {
    if (!e) return false;
    switch (e->type) {
        case AST_NUMBER:
        case AST_STRING:
        case AST_BOOLEAN:
        case AST_NIL:
            return true;
        case AST_UNARY_OP:
            return aetherFieldDefaultIsConstant(e->left);
        case AST_BINARY_OP:
            return aetherFieldDefaultIsConstant(e->left) &&
                   aetherFieldDefaultIsConstant(e->right);
        case AST_ARRAY_LITERAL:
            for (int i = 0; i < e->child_count; i++) {
                if (!aetherFieldDefaultIsConstant(e->children[i])) return false;
            }
            return true;
        default:
            return false;
    }
}

/* Type-check a constant field default against the field's declared type. The
 * rules mirror the scalar families Aether exposes (Int/Real/Text/Bool) plus
 * arrays and reference types; an Int default widens into a Real field. A field
 * type we do not model precisely stays permissive -- the constant guard above
 * still applies -- so inference gaps never raise a false type error. */
static bool aetherFieldDefaultTypeMatches(VarType fieldType, const AST *e) {
    if (!e) return false;
    VarType et = e->var_type;
    if (isIntegerFamilyType(fieldType)) {
        return isIntegerFamilyType(et);
    }
    if (isRealType(fieldType)) {
        return isRealType(et) || isIntegerFamilyType(et);
    }
    if (isPascalStringType(fieldType) || isPascalCharType(fieldType)) {
        return isPascalStringType(et) || isPascalCharType(et);
    }
    if (fieldType == TYPE_BOOLEAN) {
        return et == TYPE_BOOLEAN;
    }
    if (fieldType == TYPE_ARRAY) {
        return et == TYPE_ARRAY || et == TYPE_NIL;
    }
    /* A user class/record field is a pointer; only `nil` is a valid constant. */
    if (fieldType == TYPE_POINTER || fieldType == TYPE_RECORD || fieldType == TYPE_ENUM) {
        return et == TYPE_NIL;
    }
    return true;
}

/* ------------------------------------------------------------------ */
/* type (record/class) declarations                                    */
/* ------------------------------------------------------------------ */

/* type NAME { field: T; ... fn method(...) {...} }
 *
 * Lowers to the same AST a Rea `class NAME { ... }` produces (translate.c maps
 * `type ` -> `class `): an AST_RECORD_TYPE whose first member is a hidden
 * `__vtable` pointer field, followed by the data fields; methods are gathered
 * separately (with the implicit `myself` receiver). The whole thing is wrapped
 * in an AST_TYPE_DECL and returned in an is_global_scope AST_COMPOUND bundle
 * [ type-decl, method, method, ... ] for top-level flattening -- byte for byte
 * as rea parseStatement's REA_TOKEN_CLASS branch. */
/* Warn about a second `type P` in one file. The engine keeps the last one, so
 * the first was dropped without a word (a model tester, 2026-12-02). It ran on
 * 1.0, so it is a warning (D75). */
static void aetherNoteTypeDecl(AetherParser *p, const char *name, int line) {
    if (!name) return;
    for (int i = 0; i < p->typeDeclCount; i++) {
        if (strcmp(p->typeDecls[i].name, name) != 0) continue;
        char detail[220];
        snprintf(detail, sizeof(detail),
                 "type '%.60s' is declared twice (first on line %d): the first one is ignored. Rename "
                 "or delete one of them.", name, p->typeDecls[i].line);
        aetherSemanticReportCoded("NAME-001", "redeclaration", line > 0 ? line : 1, detail, 0);
        return;
    }
    AetherTypeDeclSeen *grown = (AetherTypeDeclSeen *)realloc(
        p->typeDecls, (size_t)(p->typeDeclCount + 1) * sizeof(*grown));
    if (!grown) return;
    p->typeDecls = grown;
    snprintf(grown[p->typeDeclCount].name, sizeof(grown[0].name), "%s", name);
    grown[p->typeDeclCount].line = line;
    p->typeDeclCount++;
}

/* Swift's `let name: String` and Kotlin's `val`/`var` in a record's body
 * (`kw` is the keyword, `kwLen` its length): the field is its name and type
 * alone. A literal default is kept, and an empty `[:]` or `[]` is left out,
 * since a new record's map or list starts empty. False when the text after
 * the keyword is not `name:`. */
static bool aetherReportKeywordField(const char *kw, int kwLen, int line) {
    const char *fn0 = kw + kwLen;
    while (*fn0 == ' ' || *fn0 == '\t') fn0++;
    const char *fn1 = fn0;
    while (isalnum((unsigned char)*fn1) || *fn1 == '_') fn1++;
    const char *fc = fn1;
    while (*fc == ' ' || *fc == '\t') fc++;
    if (!(fn1 > fn0 && fn1 - fn0 < 40 && !isdigit((unsigned char)*fn0) && *fc == ':'))
        return false;
    fc++;
    while (*fc == ' ' || *fc == '\t') fc++;
    char fty[100] = "";
    const char *fte = aetherJavaType(fc, fty, sizeof(fty), 0);
    char dflt[60] = "";
    const char *empty = NULL;
    if (fte && fty[0]) {
        const char *d = fte;
        while (*d == ' ' || *d == '\t') d++;
        if (*d == '=' && d[1] != '=') {
            d++;
            while (*d == ' ' || *d == '\t') d++;
            const char *de = d;
            while (*de && *de != '\n' && *de != ';' && *de != ',') de++;
            while (de > d && (de[-1] == ' ' || de[-1] == '\t' || de[-1] == '\r')) de--;
            int dl = (int)(de - d);
            if ((dl == 3 && strncmp(d, "[:]", 3) == 0) || (dl == 2 && strncmp(d, "[]", 2) == 0)) {
                empty = dl == 3 ? "[:]" : "[]";
            } else if (dl > 0 && dl < 40) {
                bool lit = (dl == 4 && strncmp(d, "true", 4) == 0) || (dl == 5 && strncmp(d, "false", 5) == 0);
                if (!lit && (d[0] == '"' && de[-1] == '"' && dl >= 2)) {
                    lit = true;
                    for (const char *q = d + 1; q < de - 1; q++)
                        if (*q == '"' || *q == '\\') { lit = false; break; }
                }
                if (!lit) {
                    const char *q = d + (*d == '-' ? 1 : 0);
                    lit = q < de && isdigit((unsigned char)*q);
                    for (; lit && q < de; q++)
                        if (!isdigit((unsigned char)*q) && *q != '.') lit = false;
                }
                if (lit) snprintf(dflt, sizeof(dflt), " = %.*s", dl, d);
            }
        }
    }
    char detail[200], hint[300];
    snprintf(detail, sizeof(detail), "a field is written without `%.*s`: `%.*s` is not Aether syntax in a type's body.",
             kwLen, kw, kwLen, kw);
    if (fte && fty[0] && empty)
        snprintf(hint, sizeof(hint), "write `%.*s: %s;`, and leave out `= %s`: a new record's %s starts empty.",
                 (int)(fn1 - fn0), fn0, fty, empty, empty[1] == ':' ? "map" : "list");
    else if (fte && fty[0])
        snprintf(hint, sizeof(hint), "write `%.*s: %s%s;`.", (int)(fn1 - fn0), fn0, fty, dflt);
    else
        snprintf(hint, sizeof(hint), "write `%.*s: Type;`.", (int)(fn1 - fn0), fn0);
    reportAetherAstErrorWithCode(line, "SYN-001", detail, hint);
    return true;
}

static AST *parseTypeDecl(AetherParser *p) {
    aetherAdvance(p); /* consume 'type' */

    if (p->current.type != REA_TOKEN_IDENTIFIER) {
        if (!reportReservedMemberName(&p->current, "type"))
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected a type name after 'type'.", NULL);
        p->hadError = true;
        return NULL;
    }
    Token *classNameTok = copyNameToken(p);
    if (!classNameTok) return NULL;
    aetherAdvance(p); /* consume type name */
    if (p->current.type == REA_TOKEN_EQUAL) {
        char hint[120];
        snprintf(hint, sizeof(hint), "write `type %.60s { field: Type; }`.", classNameTok->value);
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "a `type` has no `=` after its name.", hint);
        p->hadError = true;
        freeToken(classNameTok);
        return NULL;
    }
    /* `type Player implements Comparable<Player> {`, `extends Base`: "missing
     * operator or `=` between `implements` and `Comparable`?" (a model
     * tester's Java series, checked ahead of round 512). */
    if (p->current.type == REA_TOKEN_IDENTIFIER && p->current.start &&
        ((p->current.length == 10 && strncmp(p->current.start, "implements", 10) == 0) ||
         (p->current.length == 7 && strncmp(p->current.start, "extends", 7) == 0))) {
        const char *e = p->current.start;
        while (*e && *e != '\n' && *e != '{') e++;
        while (e > p->current.start && (e[-1] == ' ' || e[-1] == '\t')) e--;
        char detail[120], hint[240];
        snprintf(detail, sizeof(detail), "Aether has no %s.",
                 p->current.length == 7 ? "inheritance" : "interfaces");
        snprintf(hint, sizeof(hint), "write `type %.60s { ... }`, with no `%.*s`.", classNameTok->value,
                 (int)(e - p->current.start) < 80 ? (int)(e - p->current.start) : 80, p->current.start);
        reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, hint);
        p->hadError = true;
        freeToken(classNameTok);
        return NULL;
    }

    /* Build the record with the hidden vtable pointer field first. */
    AST *recordAst = newASTNode(AST_RECORD_TYPE, NULL);
    Token *vtTok = newToken(TOKEN_IDENTIFIER, "__vtable", classNameTok->line, 0);
    AST *vtVar = newASTNode(AST_VARIABLE, vtTok);
    setTypeAST(vtVar, TYPE_POINTER);
    AST *vtType = newASTNode(AST_POINTER_TYPE, NULL);
    setTypeAST(vtType, TYPE_POINTER);
    AST *vtDecl = newASTNode(AST_VAR_DECL, NULL);
    addChild(vtDecl, vtVar);
    setRight(vtDecl, vtType);
    setTypeAST(vtDecl, TYPE_POINTER);
    addChild(recordAst, vtDecl);

    if (!p->forwardScan) aetherNoteTypeDecl(p, classNameTok->value, classNameTok->line);
    AST *methods = newASTNode(AST_COMPOUND, NULL);

    const char *prevClass = p->currentClassName;
    int prevIndex = p->currentMethodIndex;
    const AetherFieldNameList *prevFields = p->classFields;
    p->currentClassName = classNameTok->value;
    p->currentMethodIndex = 0;
    /* Track this type's field names so method contract expressions can lower bare
     * field references to `myself.<field>` (rewriteMethodScopedExpr parity). */
    AetherFieldNameList fields;
    fieldNameListInit(&fields);
    p->classFields = &fields;

    if (p->current.type == REA_TOKEN_LEFT_BRACE) {
        aetherAdvance(p); /* consume '{' */
        while (p->current.type != REA_TOKEN_RIGHT_BRACE &&
               p->current.type != REA_TOKEN_EOF && !p->hadError) {
            /* Method contract annotations precede a `fn`. */
            collectPendingAnnotations(p);
            if (p->hadError) break;
            if (isAetherKeyword(&p->current, "fn")) {
                AST *m = parseFnDecl(p); /* class-aware: injects myself, mangles */
                if (m) {
                    addChild(methods, m);
                } else {
                    p->hadError = true;
                    break;
                }
            } else if (p->current.type == REA_TOKEN_IDENTIFIER &&
                       !aetherIsAetherTextKeyword(&p->current)) {
                /* A data field: NAME : Type ; */
                Token *fieldTok = currentAsIdentifier(p);
                if (!fieldTok) { p->hadError = true; break; }
                /* The engine's report had no file, line or code. */
                for (size_t i = 0; fieldTok->value && i < fields.count; i++) {
                    if (!fields.names[i] || strcasecmp(fields.names[i], fieldTok->value) != 0) continue;
                    char detail[200];
                    if (strcmp(fields.names[i], fieldTok->value) == 0)
                        snprintf(detail, sizeof(detail), "field '%.60s' is declared twice in type '%.60s'.",
                                 fieldTok->value, classNameTok->value ? classNameTok->value : "");
                    else
                        snprintf(detail, sizeof(detail), "fields '%.60s' and '%.60s' of type '%.60s' differ "
                                 "only by case.", fields.names[i], fieldTok->value,
                                 classNameTok->value ? classNameTok->value : "");
                    reportAetherAstErrorWithCode(p->current.line, "NAME-001", detail, "rename one of them.");
                    p->hadError = true;
                    break;
                }
                if (p->hadError) { freeToken(fieldTok); break; }
                if (fieldTok->value) {
                    fieldNameListAdd(&fields, fieldTok->value, strlen(fieldTok->value));
                }
                const char *fieldStart = p->current.start;
                aetherAdvance(p); /* consume field name */
                if (p->current.type != REA_TOKEN_COLON && fieldStart && fieldTok->value &&
                    (strcmp(fieldTok->value, "var") == 0 || strcmp(fieldTok->value, "val") == 0) &&
                    aetherReportKeywordField(fieldStart, 3, p->current.line)) {
                    /* Swift's and Kotlin's `var counts: [String: Int] = [:]`:
                     * `var` is a name to Aether, so this was "the name comes
                     * first: `counts: var`" (a model tester's Swift series,
                     * walked ahead of round 606). */
                    p->hadError = true;
                    freeToken(fieldTok);
                    break;
                }
                if (p->current.type != REA_TOKEN_COLON && fieldTok->value && fieldStart &&
                    aetherTokenIsIdentifierLike(&p->current) &&
                    (strcmp(fieldTok->value, "func") == 0 || strcmp(fieldTok->value, "fun") == 0 ||
                     strcmp(fieldTok->value, "def") == 0 || strcmp(fieldTok->value, "function") == 0)) {
                    /* Swift's `func add(_ w: String) {` in a type's body was
                     * "the name comes first: `add: func`" (a model tester's
                     * Swift series, walked ahead of round 606). */
                    char sw[300], mh[400];
                    if (aetherSwiftFnHint(fieldStart + strlen(fieldTok->value), sw, sizeof(sw)))
                        snprintf(mh, sizeof(mh), "a method is declared with `fn`: `%s`.", sw);
                    else
                        snprintf(mh, sizeof(mh), "a method is declared with `fn`: `fn %.*s(arg: Type) -> ReturnType "
                                 "{ ... }`.", p->current.length > 40 ? 40 : (int)p->current.length, p->current.start);
                    char detail[120];
                    snprintf(detail, sizeof(detail), "'%s' is not Aether syntax.", fieldTok->value);
                    reportAetherAstErrorWithCode(p->current.line, "SYN-001", detail, mh);
                    p->hadError = true;
                    freeToken(fieldTok);
                    break;
                }
                if (p->current.type != REA_TOKEN_COLON) {
                    /* `Int n;`, the type first. */
                    char typeFirst[400];
                    const char *hint = NULL;
                    if (aetherTokenIsIdentifierLike(&p->current) && fieldTok->value && p->current.start) {
                        aetherNameTypeHint(typeFirst, sizeof(typeFirst), fieldTok->value, (int)strlen(fieldTok->value),
                                           p->current.start, p->current.length > 50 ? 50 : (int)p->current.length,
                                           "field");
                        hint = typeFirst;
                    }
                    /* Java's members: `private String name;`, a constructor
                     * `Player(String n, int s) { this.name = n; ... }` and a
                     * method without `fn` (a model tester's Java series,
                     * checked ahead of round 503). */
                    int jmods = 0;
                    bool jfinal = false;
                    const char *jc = fieldStart ? aetherSkipJavaModifiers(fieldStart, &jmods, &jfinal) : NULL;
                    size_t cl = classNameTok->value ? strlen(classNameTok->value) : 0;
                    AetherJavaDecl jd;
                    /* Swift's `init(...)` and Kotlin's `constructor(...)` had no
                     * hint (a model tester's Swift series, walked ahead of
                     * round 606). */
                    bool ctorWord = jc && ((strncmp(jc, "init", 4) == 0 && (jc[4] == '(' ||
                                                                           (jc[4] == '?' && jc[5] == '('))) ||
                                           (strncmp(jc, "constructor", 11) == 0 && jc[11] == '('));
                    if (jc && cl && (ctorWord || (strncmp(jc, classNameTok->value, cl) == 0 && jc[cl] == '('))) {
                        char make[240];
                        size_t ml = (size_t)snprintf(make, sizeof(make), "new %s { ", classNameTok->value);
                        int shown = 0;
                        for (size_t i = 0; i + 1 < fields.count && ml < sizeof(make); i++) {
                            if (!fields.names[i]) continue;
                            ml += (size_t)snprintf(make + ml, sizeof(make) - ml, "%s%s: ...", shown ? ", " : "",
                                                   fields.names[i]);
                            shown++;
                        }
                        if (!shown && ml < sizeof(make))
                            ml += (size_t)snprintf(make + ml, sizeof(make) - ml, "field: value");
                        if (ml < sizeof(make) - 3) {
                            snprintf(typeFirst, sizeof(typeFirst), "Aether has no constructors: leave this out, and "
                                     "make the record with `%s }`.", make);
                            hint = typeFirst;
                        }
                    } else if (fieldStart && aetherScanJavaDecl(fieldStart, &jd)) {
                        if (jd.kind == '(' && jd.nameLen == 4 && strncasecmp(jd.name, "main", 4) == 0 &&
                            classNameTok->value) {
                            /* C#'s `class Program { static void Main() ... }`
                             * after `class` became `type`: the entry point is
                             * never a method (a model tester's round 580). */
                            snprintf(typeFirst, sizeof(typeFirst), "the entry point is a top-level `fn main() -> Void "
                                     "{ ... }`, never a method: leave out `type %s {` and its closing `}`.",
                                     classNameTok->value);
                            hint = typeFirst;
                        } else if (jd.kind == '(') {
                            char params[240];
                            bool any = false;
                            if (!aetherJavaParams(jd.rest, params, sizeof(params), &any))
                                snprintf(params, sizeof(params), "...");
                            snprintf(typeFirst, sizeof(typeFirst), "a method is `fn %.*s(%s) -> %s { ... }`.",
                                     jd.nameLen, jd.name, params, jd.type);
                            hint = typeFirst;
                        } else if (jmods > 0 || !hint) {
                            /* `Int n;` keeps "the name comes first" */
                            snprintf(typeFirst, sizeof(typeFirst), "a field is `%.*s: %s;`%s.", jd.nameLen, jd.name,
                                     jd.type, jd.kind == '=' ? ", and its value is given when the record is made" : "");
                            hint = typeFirst;
                        }
                    }
                    reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                            "expected ':' after field name in type.", hint);
                    p->hadError = true;
                    freeToken(fieldTok);
                    break;
                }
                aetherAdvance(p); /* consume ':' */
                VarType fvtype = TYPE_UNKNOWN;
                if (aetherRejectFunctionTypeHere(p, "a record field cannot have a function type") ||
                    aetherRejectTupleTypeHere(p, "record field")) { freeToken(fieldTok); break; }
                char *fieldTypeName = NULL;
                AST *ftypeNode = parseTypeWithArraySuffix(p, &fvtype, &fieldTypeName);
                if (!ftypeNode) { free(fieldTypeName); freeToken(fieldTok); p->hadError = true; break; }
                /* Record "Type.field" -> its declared type name: a slice whose
                 * base is a field is typed from it (aetherInferSliceBaseTypeName). */
                if (fieldTypeName && fieldTok->value && classNameTok->value && p->fieldTypes) {
                    size_t keyLen = strlen(classNameTok->value) + 1 + strlen(fieldTok->value) + 1;
                    char *key = (char *)malloc(keyLen);
                    if (key) {
                        snprintf(key, keyLen, "%s.%s", classNameTok->value, fieldTok->value);
                        bindingTableSet(p->fieldTypes, key, fieldTypeName);
                        free(key);
                    }
                    /* "Type.field#slot" -> its record slot (slot 0 is the hidden
                     * __vtable): sorted_by(xs, "field") passes the slot to the
                     * engine, whose records carry no field names. */
                    aetherRecordFieldSlot(p, classNameTok->value, fieldTok->value,
                                          (int)fields.count);
                }
                free(fieldTypeName);
                AST *fieldVar = newASTNode(AST_VARIABLE, fieldTok);
                setTypeAST(fieldVar, fvtype);
                AST *fieldDecl = newASTNode(AST_VAR_DECL, NULL);
                addChild(fieldDecl, fieldVar);
                setRight(fieldDecl, ftypeNode);
                setTypeAST(fieldDecl, fvtype);
                addChild(recordAst, fieldDecl);
                /* Optional constant default: `field: Type = <const-expr>`. The
                 * default is attached to the field's VAR_DECL `left` slot, which
                 * pscal-core's emitDefaultFieldInitializers folds and applies at
                 * construction (`new T()` and unset fields of `new T { ... }`).
                 * Only compile-time constants are allowed (FIELD-003), and the
                 * value must type-match the declared field. `=` is REA_TOKEN_EQUAL
                 * (assignment); `==` is REA_TOKEN_EQUAL_EQUAL and is not matched. */
                if (p->current.type == REA_TOKEN_EQUAL) {
                    int eqLine = p->current.line;
                    aetherAdvance(p); /* consume '=' */
                    /* A missing default keeps the field-default message below. */
                    bool noValue = (p->current.type == REA_TOKEN_SEMICOLON ||
                                    p->current.type == REA_TOKEN_COMMA ||
                                    p->current.type == REA_TOKEN_RIGHT_BRACE);
                    AST *defExpr = noValue ? NULL : parseExpr(p);
                    if (!defExpr || p->hadError) {
                        if (!p->hadError) {
                            reportAetherAstError(aetherSemanticGetSourcePath(), eqLine, "field-default",
                                    "expected a constant default value after '=' in type field.", NULL);
                        }
                        if (defExpr) freeAST(defExpr);
                        p->hadError = true;
                        break;
                    }
                    if (!aetherFieldDefaultIsConstant(defExpr)) {
                        reportAetherAstError(aetherSemanticGetSourcePath(), eqLine, "field-default",
                                "a field default must be a literal; this one is not.",
                                /* The old wording said \"set computed values at construction\" and
                                 * offered \"a constant expression\" as the remedy. Both mislead: the
                                 * check rejects a named const (`= MAX_SCORE`) and any arithmetic over
                                 * one (`= MAX_SCORE + 1`), neither of which is computed, and the
                                 * second is exactly the thing being suggested. Say literal, and name
                                 * the const case outright since it is the form a reader assumes
                                 * works. */
                                "use a literal (`= 0`, `= \"\"`, `= true`, `= []`). A named const is "
                                "NOT accepted -- `= MAX` fails just as `= MAX + 1` does. For anything "
                                "else, drop the default and set it at construction: "
                                "`new T { field: MAX + 1 }`.");
                        freeAST(defExpr);
                        p->hadError = true;
                        break;
                    }
                    /* Arrays: only the empty literal `= []` is a supported default
                     * (it matches the zero-initialized field). A populated array
                     * literal cannot be applied by the construction path, so route
                     * it to FIELD-003 instead of silently dropping the values. */
                    if (fvtype == TYPE_ARRAY && defExpr->type == AST_ARRAY_LITERAL &&
                        defExpr->child_count > 0) {
                        reportAetherAstError(aetherSemanticGetSourcePath(), eqLine, "field-default",
                                "only an empty array default (`= []`) is supported; populate array "
                                "fields at construction or in a method.",
                                "declare `xs: T[] = []` (or omit the default) and fill the array via "
                                "`new T { ... }` or method code.");
                        freeAST(defExpr);
                        p->hadError = true;
                        break;
                    }
                    if (!aetherFieldDefaultTypeMatches(fvtype, defExpr)) {
                        const char *ftName = aetherTypeNameForVarType(fvtype);
                        const char *vtName = aetherTypeNameForVarType(defExpr->var_type);
                        char detail[192];
                        snprintf(detail, sizeof(detail),
                                "field default value type mismatch: cannot use a %s default for a "
                                "field of type %s.",
                                vtName ? vtName : "non-matching", ftName ? ftName : "this");
                        reportAetherAstError(aetherSemanticGetSourcePath(), eqLine, "type", detail,
                                "make the default match the field type (e.g. `count: Int = 0`, "
                                "`name: Text = \"\"`), or set the value at construction with "
                                "`new T { field: value }`.");
                        freeAST(defExpr);
                        p->hadError = true;
                        break;
                    }
                    setLeft(fieldDecl, defExpr);
                }
                if (p->current.type == REA_TOKEN_SEMICOLON) {
                    aetherAdvance(p);
                } else if (p->current.type == REA_TOKEN_COMMA) {
                    /* `field: Type,` -- match the rewriter's type-field diagnostic
                     * (translate.c) rather than the generic "unexpected token". */
                    reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "type",
                                         "type fields must end with ';', not ','.",
                                         "write `fieldName: Type;` for each field inside a `type` block.");
                    p->hadError = true;
                    break;
                }
            } else if (p->current.type == REA_TOKEN_SEMICOLON) {
                aetherAdvance(p); /* tolerate stray semicolons */
            } else {
                /* `type Name` inside a type body: a `}` above is missing, so the
                 * next top-level type landed inside this one (round 595: a C# `{`
                 * doubled under a loop head left a block open). A field named
                 * `type` (`type: Text;`) keeps the reserved-name message. */
                if ((p->current.type == REA_TOKEN_TYPE || isAetherKeyword(&p->current, "type")) &&
                    p->current.start) {
                    const char *q = p->current.start + p->current.length;
                    while (*q == ' ' || *q == '\t') q++;
                    if (isalpha((unsigned char)*q) || *q == '_') {
                        char detail[200], hint[320] = "";
                        snprintf(detail, sizeof(detail),
                                 "a `type` declaration inside the body of `%.60s`: types do not nest, "
                                 "so a `}` above this line is missing.",
                                 classNameTok->value ? classNameTok->value : "this type");
                        if (!aetherDoubledBraceNote(p->lexer.source, hint, sizeof(hint)))
                            snprintf(hint, sizeof(hint),
                                     "close `%.60s` with its `}` above this line; every `{` needs its `}`.",
                                     classNameTok->value ? classNameTok->value : "the type");
                        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                                             detail, hint);
                        p->hadError = true;
                        break;
                    }
                }
                /* Swift's `let name: String` and Kotlin's `val`/`var` in a
                 * record's body were told "'let' is a reserved keyword and
                 * cannot be used as a field name" with "rename it (e.g.
                 * `letValue`)" (a model tester's Swift series, walked ahead of
                 * round 603). A field is its name and type alone. */
                if (p->current.start &&
                    ((p->current.length == 3 && (strncmp(p->current.start, "let", 3) == 0 ||
                                                 strncmp(p->current.start, "var", 3) == 0 ||
                                                 strncmp(p->current.start, "val", 3) == 0)) ||
                     (p->current.length == 5 && strncmp(p->current.start, "const", 5) == 0)) &&
                    aetherReportKeywordField(p->current.start, (int)p->current.length, p->current.line)) {
                    p->hadError = true;
                    break;
                }
                if (!reportReservedMemberName(&p->current, "field")) {
                    reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                            "unexpected token in type body.", NULL);
                }
                p->hadError = true;
                break;
            }
        }
        if (p->current.type == REA_TOKEN_RIGHT_BRACE) {
            aetherAdvance(p);
        } else if (!p->hadError) {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected '}' to close type body.", NULL);
            p->hadError = true;
        }
    }

    p->currentClassName = prevClass;
    p->currentMethodIndex = prevIndex;
    p->classFields = prevFields;
    fieldNameListFree(&fields);

    if (p->hadError) {
        freeAST(recordAst);
        freeAST(methods);
        freeToken(classNameTok);
        return NULL;
    }

    /* AST_TYPE_DECL(Name = record) + register the type globally. */
    AST *typeDecl = newASTNode(AST_TYPE_DECL, classNameTok);
    setLeft(typeDecl, recordAst);
    if (classNameTok->value) {
        insertType(classNameTok->value, recordAst);
    }

    /* Bundle: [ type-decl, methods... ], flagged for top-level flattening. */
    AST *bundle = newASTNode(AST_COMPOUND, NULL);
    bundle->is_global_scope = true;
    addChild(bundle, typeDecl);
    for (int i = 0; i < methods->child_count; i++) {
        addChild(bundle, methods->children[i]);
        methods->children[i] = NULL;
    }
    methods->child_count = 0;
    freeAST(methods);
    return bundle;
}

/* ------------------------------------------------------------------ */
/* Modules (use / mod / export)                                        */
/* ------------------------------------------------------------------ */

/* True if the current token is Aether's `mod` keyword. The shared Rea lexer maps
 * the 3-char lexeme "mod" to REA_TOKEN_PERCENT (Rea's modulo operator keyword),
 * so we must recognize it by token type + text rather than as an identifier. */
static bool aetherIsModKeyword(const AetherParser *p) {
    return p->current.type == REA_TOKEN_PERCENT && tokTextIs(&p->current, "mod");
}

/* `use NAME ;` / `use "NAME" ;` -> AST_USES_CLAUSE { AST_IMPORT(token=STRING path) }.
 * The rewriter lowers `use X;` to Rea `#import X;`, which rea's parseImport turns
 * into exactly this shape (the path token is always a STRING const, whether the
 * source spelled a bare identifier or a quoted string). Mirrors rea parseImport
 * for the single-import, no-alias case Aether emits. */
static AST *parseUse(AetherParser *p) {
    aetherAdvance(p); /* consume 'use' */
    if (!reaFrontendIsParsingLibraryFile()) g_aetherEntryHasUse = true;
    char *path = NULL;
    int pathLine = p->current.line;
    if (p->current.type == REA_TOKEN_STRING) {
        /* Strip the surrounding quotes, like rea parseImport. */
        size_t len = (size_t)p->current.length;
        if (len >= 2) {
            path = (char *)malloc(len - 1);
            if (path) { memcpy(path, p->current.start + 1, len - 2); path[len - 2] = '\0'; }
        }
        aetherAdvance(p);
    } else if (p->current.type == REA_TOKEN_IDENTIFIER) {
        size_t len = (size_t)p->current.length;
        path = (char *)malloc(len + 1);
        if (path) { memcpy(path, p->current.start, len); path[len] = '\0'; }
        aetherAdvance(p);
    } else {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "import",
                "expected a module name after 'use'.", NULL);
        p->hadError = true;
        return NULL;
    }
    if (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);
    if (!path) { p->hadError = true; return NULL; }

    Token *pathTok = newToken(TOKEN_STRING_CONST, path, pathLine, 0);
    free(path);
    AST *importNode = newASTNode(AST_IMPORT, pathTok);
    AST *uses = newASTNode(AST_USES_CLAUSE, NULL);
    addChild(uses, importNode);
    return uses;
}

/* Recursively flag exportable declarations as exported, mirroring rea
 * markExported (used for `export <decl>` inside a module body). */
static void aetherMarkExported(AST *node) {
    if (!node) return;
    if (node->type == AST_COMPOUND || node->type == AST_BLOCK) {
        if (node->left) aetherMarkExported(node->left);
        if (node->right) aetherMarkExported(node->right);
        if (node->extra) aetherMarkExported(node->extra);
        for (int i = 0; i < node->child_count; i++) aetherMarkExported(node->children[i]);
        return;
    }
    switch (node->type) {
        case AST_VAR_DECL: case AST_CONST_DECL: case AST_TYPE_DECL:
        case AST_FUNCTION_DECL: case AST_PROCEDURE_DECL:
            node->is_exported = true;
            break;
        default: break;
    }
}

/* Route a module-body member into the module's decls/stmts, mirroring rea
 * appendModuleNode: exportable decls + nested imports go to decls. */
static void aetherAppendModuleNode(AST *decls, AST *stmts, AST *node) {
    if (!node) return;
    if (node->type == AST_COMPOUND && node->is_global_scope) {
        for (int i = 0; i < node->child_count; i++) {
            AST *child = node->children[i];
            if (!child) continue;
            switch (child->type) {
                case AST_VAR_DECL: case AST_CONST_DECL: case AST_TYPE_DECL:
                case AST_FUNCTION_DECL: case AST_PROCEDURE_DECL:
                case AST_USES_CLAUSE: case AST_IMPORT:
                    addChild(decls, child); break;
                default: addChild(stmts, child); break;
            }
            node->children[i] = NULL;
        }
        freeAST(node);
        return;
    }
    switch (node->type) {
        case AST_VAR_DECL: case AST_CONST_DECL: case AST_TYPE_DECL:
        case AST_FUNCTION_DECL: case AST_PROCEDURE_DECL:
        case AST_USES_CLAUSE: case AST_IMPORT: case AST_MODULE:
            addChild(decls, node); break;
        default: addChild(stmts, node); break;
    }
}

/* Parse a single module-body member, handling the leading `export` qualifier.
 * `export <decl>` parses the declaration then flags it exported. Members are the
 * same declarations top-level allows (fn / type / const). */
static AST *parseModuleMember(AetherParser *p) {
    bool exported = false;
    if (p->current.type == REA_TOKEN_EXPORT || isAetherKeyword(&p->current, "export")) {
        exported = true;
        aetherAdvance(p); /* consume 'export' */
    }
    AST *decl = NULL;
    if (isAetherKeyword(&p->current, "fn")) {
        decl = parseFnDecl(p);
    } else if (p->current.type == REA_TOKEN_TYPE || isAetherKeyword(&p->current, "type")) {
        decl = parseTypeDecl(p);
    } else if (p->current.type == REA_TOKEN_CONST || isAetherKeyword(&p->current, "const")) {
        g_aetherParsingModMember = true;
        decl = parseConstDeclTop(p);
        g_aetherParsingModMember = false;
    } else if (aetherIsModKeyword(p)) {
        decl = NULL; /* nested modules are not part of Aether's surface syntax */
    } else {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected a declaration inside 'mod'.",
                tokTextIs(&p->current, "pub") || tokTextIs(&p->current, "public")
                    ? "to share a function, write `export fn`."
                : isAetherKeyword(&p->current, "let")
                    ? "a module holds functions, types and consts, and no `let`: a `const` holds one Int, Real, Text or Bool; for a list or a map, export a function that returns it, or keep the value in a record that the main file makes and passes in."
                    : "a module holds `fn`, `type` and `const`, each with `export` in front to share it.");
        p->hadError = true;
        return NULL;
    }
    if (decl && exported) aetherMarkExported(decl);
    return decl;
}

/* `mod NAME { members }` -> AST_MODULE(token=name, right=AST_BLOCK[decls,stmts]),
 * mirroring rea parseModule. The rewriter lowers `mod` to Rea `module`; the AST
 * is identical. Imported Aether module files are parsed through this same entry
 * (reaFrontendParseSource -> parseAether -> parseAetherAst). */
static AST *parseModuleDecl(AetherParser *p) {
    int modLine = p->current.line;
    aetherAdvance(p); /* consume 'mod' */
    if (p->current.type != REA_TOKEN_IDENTIFIER) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected a module name after 'mod'.", NULL);
        p->hadError = true;
        return NULL;
    }
    Token *nameTok = currentAsIdentifier(p);
    if (!nameTok) return NULL;
    aetherAdvance(p); /* consume module name */
    if (p->current.type != REA_TOKEN_LEFT_BRACE) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected '{' to begin module body.", NULL);
        p->hadError = true;
        freeToken(nameTok);
        return NULL;
    }
    aetherAdvance(p); /* consume '{' */

    if (!reaFrontendIsParsingLibraryFile() && !p->forwardScan && nameTok->value &&
        g_aetherEntryModCount < AETHER_ENTRY_MODS_MAX) {
        snprintf(g_aetherEntryMods[g_aetherEntryModCount++], sizeof(g_aetherEntryMods[0]), "%s",
                 nameTok->value);
    }
    AST *moduleNode = newASTNode(AST_MODULE, nameTok);
    AST *block = newASTNode(AST_BLOCK, NULL);
    AST *decls = newASTNode(AST_COMPOUND, NULL);
    AST *stmts = newASTNode(AST_COMPOUND, NULL);
    decls->is_global_scope = true;
    stmts->is_global_scope = true;
    addChild(block, decls);
    addChild(block, stmts);
    setRight(moduleNode, block);

    const char *prevModuleName = p->currentModuleName;
    p->currentModuleName = nameTok->value;
    while (p->current.type != REA_TOKEN_RIGHT_BRACE && p->current.type != REA_TOKEN_EOF &&
           !p->hadError) {
        collectPendingAnnotations(p);
        if (p->hadError) break;
        if (p->current.type == REA_TOKEN_SEMICOLON) { aetherAdvance(p); continue; }
        AST *member = parseModuleMember(p);
        if (!member) { if (!p->hadError) break; p->hadError = true; break; }
        aetherAppendModuleNode(decls, stmts, member);
        while (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);
    }
    p->currentModuleName = prevModuleName;
    if (p->current.type == REA_TOKEN_RIGHT_BRACE) {
        aetherAdvance(p);
    } else {
        if (!p->hadError)
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected '}' to close module body.", NULL);
        p->hadError = true;
    }
    if (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);

    (void)modLine;
    return moduleNode;
}

/* ------------------------------------------------------------------ */
/* Program entry                                                       */
/* ------------------------------------------------------------------ */

/* Append a parsed top-level declaration to `decls`/`stmts`, flattening the
 * `AST_COMPOUND` bundle that a `type` (record/class + methods) produces -- the
 * exact rea parseRea top-level handling.
 *
 * A `let` stays in `stmts`, unlike every other top-level form. It can sit
 * between two statements, and what it binds depends on everything that ran
 * before it, so hoisting it into `decls` would compile `let a = 1; a = 5;
 * let b = a;` with `b` reading `a` as it stood before the assignment. Its slot
 * is still defined ahead of the program (the compiler hoists that much -- see
 * hoistStatementGlobalSlots in pscal-core), so the binding is visible
 * everywhere regardless of where its initializer runs.
 *
 * A splice compound (i_val==1: the may-alias `let x: T[] = f();` un-alias
 * step, the concat and slice expansions, object-literal hoists) is flattened
 * the same way parseBlock flattens it. Kept whole, it compiles as a nested
 * block, which keeps its own locals, so the `let` it carries would be out of
 * scope everywhere else (SCOPE-001 at every use). */
static void appendTopLevelDecl(AST *decls, AST *stmts, AST *node) {
    if (!node) return;
    if (node->type == AST_COMPOUND && (node->is_global_scope || node->i_val == 1)) {
        for (int i = 0; i < node->child_count; i++) {
            AST *child = node->children[i];
            if (!child) continue;
            if (child->type == AST_FUNCTION_DECL ||
                child->type == AST_PROCEDURE_DECL || child->type == AST_TYPE_DECL ||
                child->type == AST_CONST_DECL) {
                addChild(decls, child);
            } else {
                addChild(stmts, child);
            }
            node->children[i] = NULL;
        }
        freeAST(node);
        return;
    }
    if (node->type == AST_FUNCTION_DECL ||
        node->type == AST_PROCEDURE_DECL || node->type == AST_TYPE_DECL ||
        node->type == AST_CONST_DECL || node->type == AST_MODULE ||
        node->type == AST_USES_CLAUSE || node->type == AST_IMPORT) {
        addChild(decls, node);
    } else {
        addChild(stmts, node);
    }
}

/* Build the synthesized record type for a tuple signature: a hidden __vtable
 * pointer field (copying parseTypeDecl's construction verbatim -- proven to
 * work for a zero-method record by the existing return_object_init_pass.aether
 * path) followed by one field per tuple item, named item0..itemN-1. Registers
 * it globally via insertType() and returns the AST_TYPE_DECL node to splice
 * into the top-level declarations, exactly like parseTypeDecl does for a
 * user-authored `type` statement. */
static AST *buildSyntheticTupleRecordType(int typeId, char **itemTypes, size_t itemCount, int line) {
    char typeName[40];
    aetherTupleSyntheticTypeName(typeName, sizeof(typeName), typeId);

    AST *recordAst = newASTNode(AST_RECORD_TYPE, NULL);

    /* Hidden vtable pointer field first, matching parseTypeDecl. */
    Token *vtTok = newToken(TOKEN_IDENTIFIER, "__vtable", line, 0);
    AST *vtVar = newASTNode(AST_VARIABLE, vtTok);
    setTypeAST(vtVar, TYPE_POINTER);
    AST *vtType = newASTNode(AST_POINTER_TYPE, NULL);
    setTypeAST(vtType, TYPE_POINTER);
    AST *vtDecl = newASTNode(AST_VAR_DECL, NULL);
    addChild(vtDecl, vtVar);
    setRight(vtDecl, vtType);
    setTypeAST(vtDecl, TYPE_POINTER);
    addChild(recordAst, vtDecl);

    for (size_t i = 0; i < itemCount; i++) {
        char fieldName[32];
        snprintf(fieldName, sizeof(fieldName), "item%zu", i);
        VarType vt = TYPE_UNKNOWN;
        /* FromName, not buildTypeNode: an item type may carry the `[]` suffix
         * (see the tuple signature table), which buildTypeNode cannot resolve.
         * The open AST_ARRAY_TYPE this yields is the same shape parseTypeDecl
         * gives a user-written `field: Int[]`, so the field initializes. */
        AST *typeNode = buildTypeNodeFromName(itemTypes[i], strlen(itemTypes[i]), line, &vt);
        if (!typeNode) { freeAST(recordAst); return NULL; }
        Token *fTok = newToken(TOKEN_IDENTIFIER, fieldName, line, 0);
        AST *fVar = newASTNode(AST_VARIABLE, fTok);
        setTypeAST(fVar, vt);
        AST *fDecl = newASTNode(AST_VAR_DECL, NULL);
        addChild(fDecl, fVar);
        setRight(fDecl, typeNode);
        setTypeAST(fDecl, vt);
        addChild(recordAst, fDecl);
    }

    Token *typeNameTok = newToken(TOKEN_IDENTIFIER, typeName, line, 0);
    AST *typeDecl = newASTNode(AST_TYPE_DECL, typeNameTok);
    setLeft(typeDecl, recordAst);
    insertType(typeName, recordAst);
    return typeDecl;
}

/* Pre-pass over the (TOON-preprocessed) source that registers tuple-return
 * function signatures and emits a synthesized record type per signature into
 * `decls` (reentrant record-by-value lowering -- see buildSyntheticTupleRecordType).
 * Scans only top-level (column-0) `fn NAME(...) -> (...)` lines; method tuple
 * returns are unsupported (handled/diagnosed in parseFnDecl). Returns false on
 * allocation failure. */
/* Does a column-0 `fn NAME` exist anywhere in `source`? */
static bool aetherSourceHasTopLevelFn(const char *source, const char *name, size_t len) {
    for (const char *c = source; c && *c;) {
        if (c[0] == 'f' && c[1] == 'n' && (c[2] == ' ' || c[2] == '\t')) {
            const char *n = c + 2;
            while (*n == ' ' || *n == '\t') n++;
            if (strncmp(n, name, len) == 0 && !(isalnum((unsigned char)n[len]) || n[len] == '_')) {
                return true;
            }
        }
        const char *nl = strchr(c, '\n');
        c = nl ? nl + 1 : NULL;
    }
    return false;
}

/* Registers the tuple return of the `fn` at `fnAt`, if it has one. `guarded`: not for a
 * name that a top-level fn took. False on allocation failure. */
static bool aetherRegisterTupleFnAt(const char *source, const char *fnAt, int lineNumber,
                                    AetherTupleTable *tuples, int *nextTupleTypeId, AST *decls,
                                    bool guarded, const char *owner, size_t ownerLen) {
    const char *c = fnAt + 2;
    while (*c == ' ' || *c == '\t') c++;
    const char *nameStart = c;
    while (isalnum((unsigned char)*c) || *c == '_') c++;
    const char *nameEnd = c;
    /* The parameter list (and the `-> RetType` that follows it) may be
     * wrapped across multiple lines for readability; a long signature
     * like
     *     fn t1(x: Real,
     *         y: Real) -> (Real, Real) {
     * has no `->` on the `fn` line itself. Scan from the opening '('
     * over the FULL source (not bounded to this line's lineEnd),
     * depth-counting parens to find where the parameter list actually
     * closes, then look for the arrow after that -- rather than only
     * ever considering text up to the first '\n'. Bail out on '{' or
     * ';' before an arrow is found so a malformed/bodyless line can't
     * run this scan away into unrelated code. */
    const char *paren = nameEnd;
    while (*paren && *paren != '(' && *paren != '{' && *paren != ';') paren++;
    const char *arrow = NULL;
    if (*paren == '(') {
        const char *scan = paren;
        int pdepth = 0;
        const char *paramsEnd = NULL;
        while (*scan) {
            if (*scan == '(') pdepth++;
            else if (*scan == ')') { pdepth--; if (pdepth == 0) { paramsEnd = scan + 1; break; } }
            scan++;
        }
        if (paramsEnd) {
            for (const char *q = paramsEnd; q[0] && q[1]; q++) {
                if (q[0] == '-' && q[1] == '>') { arrow = q + 2; break; }
                if (q[0] == '{' || q[0] == ';') break;
            }
        }
    }
    if (nameEnd > nameStart && arrow) {
        const char *rt = arrow;
        while (*rt && isspace((unsigned char)*rt)) rt++;
        if (*rt == '(') {
            /* Capture the `(...)` return-type span (also not bounded
             * to lineEnd, in case the tuple return type itself wraps). */
            const char *rtEnd = rt;
            int depth = 0;
            while (*rtEnd) {
                if (*rtEnd == '(') depth++;
                else if (*rtEnd == ')') { depth--; if (depth == 0) { rtEnd++; break; } }
                rtEnd++;
            }
            char **items = NULL;
            size_t itemCount = 0;
            /* D118: a method registers as `Type.method`, the name parseFnDecl
             * gives it, so it takes no top-level fn's name. */
            char ownerKey[160];
            if (owner && ownerLen + 2 + (size_t)(nameEnd - nameStart) > sizeof(ownerKey)) owner = NULL;
            if (owner)
                snprintf(ownerKey, sizeof(ownerKey), "%.*s.%.*s", (int)ownerLen, owner,
                         (int)(nameEnd - nameStart), nameStart);
            if (owner ? tupleTableGet(tuples, ownerKey, strlen(ownerKey)) != NULL
                      : guarded && (tupleTableGet(tuples, nameStart, (size_t)(nameEnd - nameStart)) ||
                                    aetherSourceHasTopLevelFn(source, nameStart,
                                                              (size_t)(nameEnd - nameStart)))) {
                /* a top-level fn of that name keeps it */
            } else if (parseTupleTypeList(rt, rtEnd, &items, &itemCount)) {
                size_t fnLen = owner ? strlen(ownerKey) : (size_t)(nameEnd - nameStart);
                char *fnName = (char *)malloc(fnLen + 1);
                if (!fnName) { for (size_t i = 0; i < itemCount; i++) free(items[i]); free(items); return false; }
                memcpy(fnName, owner ? ownerKey : nameStart, fnLen);
                fnName[fnLen] = '\0';
                (*nextTupleTypeId)++;
                int typeId = *nextTupleTypeId;
                if (!tupleTableSet(tuples, fnName, typeId, items, itemCount)) {
                    free(fnName); for (size_t i = 0; i < itemCount; i++) free(items[i]); free(items); return false;
                }
                AST *typeDecl = buildSyntheticTupleRecordType(typeId, items, itemCount, lineNumber);
                if (typeDecl) addChild(decls, typeDecl);
                free(fnName);
                for (size_t i = 0; i < itemCount; i++) free(items[i]);
                free(items);
            }
        }
    }
    return true;
}

/* `indented`: the second pass, over indented `fn` lines (a nested fn, D62, or
 * a method, which parseFnDecl rejects), for names no top-level fn took. */
/* D118: the type whose body follows a column-0 line, `type Name ... {` (or
 * `export type`) with the brace left open; NULL for any other column-0 line,
 * which ends a body. */
static const char *aetherTupleOwnerOfLine(const char *ls, const char *le, size_t *len) {
    *len = 0;
    if (le - ls > 7 && strncmp(ls, "export", 6) == 0 && (ls[6] == ' ' || ls[6] == '\t')) {
        ls += 6;
        while (ls < le && (*ls == ' ' || *ls == '\t')) ls++;
    }
    if (le - ls < 6 || strncmp(ls, "type", 4) != 0 || (ls[4] != ' ' && ls[4] != '\t')) return NULL;
    const char *n = ls + 4;
    while (n < le && (*n == ' ' || *n == '\t')) n++;
    const char *ne = n;
    while (ne < le && (isalnum((unsigned char)*ne) || *ne == '_')) ne++;
    int open = 0;
    for (const char *c = ne; c < le; c++) {
        if (*c == '{') open++;
        else if (*c == '}') open--;
        else if (*c == '/' && c + 1 < le && c[1] == '/') break;
    }
    if (ne == n || open <= 0) return NULL;
    *len = (size_t)(ne - n);
    return n;
}

static bool aetherRegisterTupleGlobalsPass(const char *source, AetherTupleTable *tuples,
                                           int *nextTupleTypeId, AST *decls, bool indented) {
    const char *cursor = source;
    int lineNumber = 1;
    const char *owner = NULL;
    size_t ownerLen = 0;
    while (*cursor) {
        const char *lineStart = cursor;
        const char *lineEnd = cursor;
        while (*lineEnd && *lineEnd != '\n') lineEnd++;
        if (indented) {
            if (lineStart < lineEnd && (*lineStart == ' ' || *lineStart == '\t')) {
                while (lineStart < lineEnd && (*lineStart == ' ' || *lineStart == '\t')) lineStart++;
            } else {
                /* A `//` line at the margin leaves a type's body open. */
                if (lineStart < lineEnd && !(lineStart + 1 < lineEnd && lineStart[0] == '/' && lineStart[1] == '/'))
                    owner = aetherTupleOwnerOfLine(lineStart, lineEnd, &ownerLen);
                lineStart = lineEnd; /* column 0: the first pass's */
            }
        }
        /* An `export fn` line in a `mod` is the same declaration: skipping only
         * `fn ` lines left an exported tuple-return fn unregistered, so its
         * `ret (a, b);` parsed as a parenthesised expression and the module
         * failed with SYN-001 (a model tester, 2026-11-30). */
        if (lineEnd - lineStart > 7 && strncmp(lineStart, "export", 6) == 0 &&
            (lineStart[6] == ' ' || lineStart[6] == '\t')) {
            lineStart += 6;
            while (lineStart < lineEnd && (*lineStart == ' ' || *lineStart == '\t')) lineStart++;
        }
        /* Only column-0 `fn ` lines (no leading whitespace), or in the second
         * pass the indented ones. */
        if (lineStart < lineEnd && (lineStart[0] == 'f' && lineStart[1] == 'n') &&
            (lineStart + 2 < lineEnd) &&
            (lineStart[2] == ' ' || lineStart[2] == '\t')) {
            if (!aetherRegisterTupleFnAt(source, lineStart, lineNumber, tuples, nextTupleTypeId, decls,
                                         indented, indented ? owner : NULL, ownerLen)) return false;
        }
        cursor = (*lineEnd == '\n') ? lineEnd + 1 : lineEnd;
        if (*lineEnd == '\n') lineNumber++;
    }
    return true;
}

/* The `fn`s that stand behind something else on their line (`fn a() ... fn b() -> (Int,
 * Bool) { ... }`, `type K { ... } fn b()`, a nested fn behind a statement): the line passes
 * above never saw them, so `ret (a, b);` was a parenthesised expression and SYN-001 (a
 * model tester, 2026-12-03). Text literals and comments are skipped. `topLevel`: those
 * outside every brace; else the ones inside, for names no other fn took. */
static bool aetherRegisterTupleMidLinePass(const char *source, AetherTupleTable *tuples,
                                           int *nextTupleTypeId, AST *decls, bool topLevel) {
    int lineNumber = 1, depth = 0;
    bool lineHasCode = false;
    for (const char *c = source; *c; c++) {
        if (*c == '\n') { lineNumber++; lineHasCode = false; continue; }
        if (*c == ' ' || *c == '\t' || *c == '\r') continue;
        if (c[0] == '/' && c[1] == '/') {
            while (c[1] && c[1] != '\n') c++;
            continue;
        }
        if (c[0] == '/' && c[1] == '*') {
            c += 2;
            while (*c && !(c[0] == '*' && c[1] == '/')) { if (*c == '\n') lineNumber++; c++; }
            if (!*c) break;
            c++;
            lineHasCode = true; /* a comment before the `fn` hides it from the line passes */
            continue;
        }
        if (*c == '"') {
            c++;
            while (*c && *c != '"' && *c != '\n') { if (*c == '\\' && c[1]) c++; c++; }
            if (!*c) break;
            if (*c == '\n') { lineNumber++; lineHasCode = false; continue; }
            lineHasCode = true;
            continue;
        }
        if (*c == '{') depth++;
        else if (*c == '}' && depth > 0) depth--;
        else if (isalpha((unsigned char)*c) || *c == '_') {
            const char *w = c;
            while (isalnum((unsigned char)w[1]) || w[1] == '_') w++;
            if (lineHasCode && w - c == 1 && c[0] == 'f' && c[1] == 'n' && (w[1] == ' ' || w[1] == '\t') &&
                (depth == 0) == topLevel &&
                !aetherRegisterTupleFnAt(source, c, lineNumber, tuples, nextTupleTypeId, decls, true, NULL, 0)) {
                return false;
            }
            c = w;
        }
        lineHasCode = true;
    }
    return true;
}

static bool aetherRegisterTupleGlobals(const char *source, AetherTupleTable *tuples,
                                       int *nextTupleTypeId, AST *decls) {
    return aetherRegisterTupleGlobalsPass(source, tuples, nextTupleTypeId, decls, false) &&
           aetherRegisterTupleMidLinePass(source, tuples, nextTupleTypeId, decls, true) &&
           aetherRegisterTupleGlobalsPass(source, tuples, nextTupleTypeId, decls, true) &&
           aetherRegisterTupleMidLinePass(source, tuples, nextTupleTypeId, decls, false);
}

/* Typed top-level `let`s, by name, before any body is parsed. A function
 * above `let one: R = new R { v: 4 };` that reads `one.v` saw no binding for
 * `one`, and the field read came out as "[SCOPE-001] identifier 'v' not in
 * scope" (a model tester's battery, 2026-12-02); the guide says a function may
 * read a global declared below it, which held for Int and array globals. Like
 * the tuple pre-pass, a column-0 `let NAME: Type` line is a top-level one. A
 * tuple type is left to the real pass, which maps it to its synthetic record,
 * and a name already bound (an import) is left alone. */
static void aetherRegisterTypedGlobals(const char *source, AetherBindingTable *bindings) {
    const char *cursor = source;
    while (cursor && *cursor) {
        const char *lineStart = cursor;
        const char *lineEnd = cursor;
        while (*lineEnd && *lineEnd != '\n') lineEnd++;
        cursor = (*lineEnd == '\n') ? lineEnd + 1 : lineEnd;
        if (lineEnd - lineStart < 6 || strncmp(lineStart, "let", 3) != 0 ||
            !(lineStart[3] == ' ' || lineStart[3] == '\t'))
            continue;
        const char *c = lineStart + 3;
        while (c < lineEnd && (*c == ' ' || *c == '\t')) c++;
        if (lineEnd - c > 4 && strncmp(c, "mut", 3) == 0 && (c[3] == ' ' || c[3] == '\t')) {
            c += 3;
            while (c < lineEnd && (*c == ' ' || *c == '\t')) c++;
        }
        const char *nameStart = c;
        while (c < lineEnd && (isalnum((unsigned char)*c) || *c == '_')) c++;
        const char *nameEnd = c;
        if (nameEnd == nameStart || nameEnd - nameStart >= 128) continue;
        while (c < lineEnd && (*c == ' ' || *c == '\t')) c++;
        if (c >= lineEnd || *c != ':') continue;
        c++;
        while (c < lineEnd && (*c == ' ' || *c == '\t')) c++;
        const char *typeStart = c;
        int depth = 0;
        while (c < lineEnd) {
            if (*c == '[' || *c == '(') depth++;
            else if (*c == ']' || *c == ')') depth--;
            else if (depth == 0 && (*c == '=' || *c == ';')) break;
            c++;
        }
        const char *typeEnd = c;
        while (typeEnd > typeStart && (typeEnd[-1] == ' ' || typeEnd[-1] == '\t')) typeEnd--;
        if (typeEnd == typeStart || *typeStart == '(' || typeEnd - typeStart >= 128) continue;
        char name[128], type[128];
        memcpy(name, nameStart, (size_t)(nameEnd - nameStart));
        name[nameEnd - nameStart] = '\0';
        memcpy(type, typeStart, (size_t)(typeEnd - typeStart));
        type[typeEnd - typeStart] = '\0';
        if (bindingTableGet(bindings, name, strlen(name))) continue;
        bindingTableSet(bindings, name, type);
    }
}

/* Does the scan stand on the start of a top-level declaration? */
static bool aetherForwardDeclStart(const AetherParser *p) {
    return isAetherKeyword(&p->current, "fn") || p->current.type == REA_TOKEN_TYPE ||
           isAetherKeyword(&p->current, "type") || p->current.type == REA_TOKEN_CONST ||
           isAetherKeyword(&p->current, "const") || isAetherKeyword(&p->current, "use") ||
           aetherIsModKeyword(p) ||
           (p->current.type == REA_TOKEN_UNKNOWN && p->current.length == 1 && p->current.start &&
            p->current.start[0] == '@');
}

/* Where the forward scan picks up after it stopped at offset `from` of `source`
 * (a top-level statement, or a declaration it could not parse): the first token
 * past the one at `from` that starts a top-level declaration at bracket depth 0.
 * Returns its offset, with its line in *line, or -1 when none follows or the
 * brackets never close. Before, the scan stopped there for good, so a record
 * type below a top-level statement had no known fields: `es[0].value * 3` with a
 * Real `value` of 7.5 was an Int, 22, and `sorted_by(es, "key")` was FIELD-002. */
static long aetherForwardResume(const char *source, AetherBindingTable *bindings, size_t from,
                                int fromLine, int *line) {
    AetherParser w;
    aetherParserInit(&w, source, bindings);
    w.forwardScan = true;
    w.lexer.pos = from;
    w.lexer.line = fromLine;
    aetherAdvance(&w); /* the token at `from` */
    int depth = 0;
    long found = -1;
    while (w.current.type != REA_TOKEN_EOF) {
        ReaTokenType t = w.current.type;
        if (t == REA_TOKEN_LEFT_BRACE || t == REA_TOKEN_LEFT_PAREN || t == REA_TOKEN_LEFT_BRACKET) {
            depth++;
        } else if (t == REA_TOKEN_RIGHT_BRACE || t == REA_TOKEN_RIGHT_PAREN ||
                   t == REA_TOKEN_RIGHT_BRACKET) {
            if (--depth < 0) break;
        }
        aetherAdvance(&w);
        if (depth == 0 && w.current.type != REA_TOKEN_EOF && w.current.start &&
            aetherForwardDeclStart(&w)) {
            found = (long)(w.current.start - source);
            *line = w.current.line;
            break;
        }
    }
    aetherFreePending(&w.pending);
    return found;
}

/* Forward-declaration pre-pass: parse every top-level declaration once with the
 * `forwardScan` flag set so a top-level function call that textually precedes its
 * `fn` definition resolves. The rewriter achieves this by emitting an explicit
 * `RetType name(params);` forward declaration for every top-level function; we
 * mirror that by appending each top-level function as a body-less prototype node
 * to `decls` (so rea's compiler sees the signature before the call), and discard
 * everything else (types are registered via insertType during their parse, which
 * is idempotent; top-level const folding is suppressed via forwardScan to avoid a
 * redefinition warning the real pass would trip). Shares the caller's
 * binding/return/field/tuple tables. A top-level statement, or a declaration
 * that does not parse, is stepped over to the next declaration
 * (aetherForwardResume), with a fresh parser from there. Returns true when a
 * declaration did not parse: the real pass will stop there too. */
static bool aetherRunForwardScan(const char *source, AetherBindingTable *bindings,
                                 AetherBindingTable *funcReturns,
                                 AetherBindingTable *fieldTypes, AetherTupleTable *tuples,
                                 int *nextTupleTypeId, AST *decls) {
    size_t from = 0;
    int fromLine = 1;
    bool hitError = false;
    for (;;) {
        AetherParser fp;
        aetherParserInit(&fp, source, bindings);
        fp.funcReturns = funcReturns;
        fp.fieldTypes = fieldTypes;
        fp.tuples = tuples;
        fp.nextTupleTypeId = nextTupleTypeId;
        fp.forwardScan = true;
        fp.lexer.pos = from;
        fp.lexer.line = fromLine;
        aetherAdvance(&fp);
        bool stopped = false;
        size_t stopAt = 0;
        int stopLine = 0;
        while (fp.current.type != REA_TOKEN_EOF) {
            size_t at = fp.current.start ? (size_t)(fp.current.start - source) : from;
            int atLine = fp.current.line;
            bool ok = true;
            collectPendingAnnotations(&fp);
            if (fp.hadError) {
                ok = false;
            } else if (fp.current.type == REA_TOKEN_EOF) {
                break;
            } else if (isAetherKeyword(&fp.current, "fn")) {
                AST *proto = parseFnDecl(&fp); /* body-less under forwardScan */
                if (!proto) {
                    ok = false;
                } else if (fp.lastFnWasExtension) {
                    /* The rewriter does not forward-declare extension methods (rea
                     * would see prototype + definition as duplicate T.f methods). */
                    freeAST(proto);
                } else {
                    addChild(decls, proto);    /* emit the prototype (rea forward decl) */
                }
            } else if (fp.current.type == REA_TOKEN_TYPE || isAetherKeyword(&fp.current, "type")) {
                AST *t = parseTypeDecl(&fp);   /* insertType registers it; discard node */
                if (!t) ok = false;
                freeAST(t);
            } else if (fp.current.type == REA_TOKEN_CONST || isAetherKeyword(&fp.current, "const")) {
                AST *c = parseConstDeclTop(&fp);
                if (!c) ok = false;
                freeAST(c);
            } else if (isAetherKeyword(&fp.current, "use")) {
                AST *u = parseUse(&fp);
                if (!u) ok = false;
                freeAST(u);
            } else if (aetherIsModKeyword(&fp)) {
                AST *m = parseModuleDecl(&fp);
                if (!m) ok = false;
                freeAST(m);
            } else {
                ok = false; /* a statement, or malformed: the real pass reports it */
            }
            if (!ok || fp.hadError) {
                stopped = true;
                stopAt = at;
                stopLine = atLine;
                break;
            }
        }
        if (fp.hadError) hitError = true;
        aetherFreePending(&fp.pending);
        if (!stopped) break;
        int line = 0;
        long next = aetherForwardResume(source, bindings, stopAt, stopLine, &line);
        if (next < 0 || (size_t)next <= stopAt) break;
        from = (size_t)next;
        fromLine = line;
    }
    return hitError;
}

/* Context + sink for folding an imported module's exported binding/return types
 * into the AST parser's tables (so `let x = ImportedConst;` /
 * `let y = importedFn();` infer their type). Const/let bindings go into
 * `bindings`; function return types go into `funcReturns`. */
typedef struct {
    AetherBindingTable *bindings;
    AetherBindingTable *funcReturns;
} AetherImportSinkCtx;

static void aetherImportTypeSink(void *ctxv, const char *name, const char *aetherType,
                                 int isFunction) {
    AetherImportSinkCtx *ctx = (AetherImportSinkCtx *)ctxv;
    if (!ctx || !name || !aetherType) return;
    if (isFunction) {
        if (ctx->funcReturns) bindingTableSet(ctx->funcReturns, name, aetherType);
    } else {
        if (ctx->bindings) bindingTableSet(ctx->bindings, name, aetherType);
    }
}

/* Two used modules may each export a type of one name: what they say
 * differently is recorded as "", unknown. */
static void aetherNoteImportedMember(AetherBindingTable *t, const char *key, const char *val) {
    const char *old = bindingTableGet(t, key, strlen(key));
    bindingTableSet(t, key, old && strcmp(old, val) != 0 ? "" : val);
}

/* The fields of an imported record type, under keys of their own ("use:R.f",
 * "use:R.f#slot", "use:R#methods"), and the return types of its methods
 * ("use:R.m()"): sorted_by, aetherCollectionTypeName and the map reads use them. */
static void aetherImportFieldSink(void *ctxv, const char *typeName, const char *field,
                                  const char *fieldType, int place) {
    AetherBindingTable *fieldTypes = (AetherBindingTable *)ctxv;
    char key[256], val[16];
    if (!fieldTypes || !typeName) return;
    if (!field) {
        snprintf(key, sizeof(key), "use:%s#methods", typeName);
        bindingTableSet(fieldTypes, key, "1");
        return;
    }
    if (place == 0) {
        snprintf(key, sizeof(key), "use:%s.%s()", typeName, field);
        aetherNoteImportedMember(fieldTypes, key, fieldType);
        return;
    }
    snprintf(key, sizeof(key), "use:%s.%s", typeName, field);
    aetherNoteImportedMember(fieldTypes, key, fieldType);
    snprintf(key, sizeof(key), "use:%s.%s#slot", typeName, field);
    snprintf(val, sizeof(val), "%d", place);
    aetherNoteImportedMember(fieldTypes, key, val);
}

/* The functions that the used modules export, as "use:fn:name". */
static void aetherImportFnNameSink(void *ctxv, const char *fnName, const char *module) {
    char key[256];
    (void)module;
    snprintf(key, sizeof(key), "use:fn:%s", fnName);
    bindingTableSet((AetherBindingTable *)ctxv, key, "1");
}

/* The TOON Bool accessors (toon_get_bool[_or], toon_bool_value,
 * toon_null_value, toon_has_key, toon_has_at) lower in the builtin pre-pass to
 * Yyjson* backends that return an Int 1/0, so they printed 1/0 when passed to
 * println, returned from a `-> Bool` fn or put in a Bool[] literal. Every such
 * call in value position becomes `(call != 0)`, a real Bool; the node keeps its
 * own parenthesis, so `!toon_get_bool(x)` stays correct. The engine's makeInt
 * is left alone (Rea prints it with %d). A bare call statement is left as is. */
static bool aetherIsToonBoolBackendCall(const AST *n) {
    if (!n || n->type != AST_PROCEDURE_CALL || !n->token || !n->token->value) return false;
    const char *v = n->token->value;
    return strcasecmp(v, "YyjsonGetBool") == 0 || strcasecmp(v, "YyjsonHasKey") == 0 ||
           strcasecmp(v, "YyjsonHasIndex") == 0 || strcasecmp(v, "YyjsonIsNull") == 0;
}

static void aetherWrapToonBoolCalls(AST *n);

static void aetherWrapToonBoolSlot(AST *parent, AST **slot) {
    AST *n = *slot;
    if (!n) return;
    aetherWrapToonBoolCalls(n);
    if (!aetherIsToonBoolBackendCall(n) || parent->type == AST_COMPOUND ||
        parent->type == AST_BLOCK) {
        return;
    }
    int line = n->token ? n->token->line : 0;
    Token *neTok = newToken(TOKEN_NOT_EQUAL, "!=", line, 0);
    AST *ne = newASTNode(AST_BINARY_OP, neTok);
    Token *zeroTok = newToken(TOKEN_INTEGER_CONST, "0", line, 0);
    AST *zero = newASTNode(AST_NUMBER, zeroTok);
    setTypeAST(zero, TYPE_INT64);
    zero->i_val = 0;
    setLeft(ne, n);
    setRight(ne, zero);
    setTypeAST(ne, TYPE_BOOLEAN);
    *slot = ne;
    ne->parent = parent;
}

static void aetherWrapToonBoolCalls(AST *n) {
    if (!n) return;
    aetherWrapToonBoolSlot(n, &n->left);
    aetherWrapToonBoolSlot(n, &n->right);
    aetherWrapToonBoolSlot(n, &n->extra);
    for (int i = 0; i < n->child_count; i++) {
        aetherWrapToonBoolSlot(n, &n->children[i]);
    }
}

/* Does this top-level subtree call the routine named `main` (bare, at any
 * depth: inside fx, if, loop or an argument)? Used by the entry-point rule. */
static bool aetherSubtreeCallsMain(const AST *n) {
    if (!n) return false;
    if (n->type == AST_PROCEDURE_CALL && n->token && n->token->value &&
        strcasecmp(n->token->value, "main") == 0) {
        return true;
    }
    if (aetherSubtreeCallsMain(n->left) || aetherSubtreeCallsMain(n->right) ||
        aetherSubtreeCallsMain(n->extra)) {
        return true;
    }
    for (int i = 0; i < n->child_count; i++) {
        if (aetherSubtreeCallsMain(n->children[i])) return true;
    }
    return false;
}

/* The stdlib prelude (ast_stdlib.c): fn declarations parsed from their own
 * text with the program's tables, so they join the program's declarations
 * without editing the user's source. The text is fixed and valid. */
static void aetherParsePreludeDecls(const char *text, AetherBindingTable *bindings,
                                    AetherBindingTable *funcReturns,
                                    AetherBindingTable *fieldTypes, AetherTupleTable *tuples,
                                    int *nextTupleTypeId, AST *decls, AST *stmts) {
    AetherParser pp;
    aetherParserInit(&pp, text, bindings);
    pp.funcReturns = funcReturns;
    pp.fieldTypes = fieldTypes;
    pp.tuples = tuples;
    pp.nextTupleTypeId = nextTupleTypeId;
    aetherAdvance(&pp);
    while (pp.current.type != REA_TOKEN_EOF && !pp.hadError) {
        collectPendingAnnotations(&pp);
        if (pp.hadError || !isAetherKeyword(&pp.current, "fn")) break;
        AST *fn = parseFnDecl(&pp);
        if (!fn) break;
        appendTopLevelDecl(decls, stmts, fn);
    }
    aetherFreePending(&pp.pending);
}

/* The name after the file's first `mod`, or NULL. */
static char *aetherFirstModName(const char *source) {
    const char *prev = NULL;
    size_t prevLen = 0;
    for (const char *c = source; c && *c;) {
        if (c[0] == '/' && c[1] == '/') {
            while (*c && *c != '\n') c++;
        } else if (c[0] == '/' && c[1] == '*') {
            c += 2;
            while (*c && !(c[0] == '*' && c[1] == '/')) c++;
            if (*c) c += 2;
        } else if (*c == '"') {
            c++;
            while (*c && *c != '"' && *c != '\n') c += (*c == '\\' && c[1]) ? 2 : 1;
            if (*c) c++;
            prev = NULL;
        } else if (isalpha((unsigned char)*c) || *c == '_') {
            const char *w = c;
            while (isalnum((unsigned char)*c) || *c == '_') c++;
            if (prev && prevLen == 3 && strncmp(prev, "mod", 3) == 0) {
                const char *a = c;
                while (isspace((unsigned char)*a)) a++;
                if (*a == '{') return strndup(w, (size_t)(c - w));
            }
            prev = w;
            prevLen = (size_t)(c - w);
        } else {
            if (!isspace((unsigned char)*c)) prev = NULL;
            c++;
        }
    }
    return NULL;
}

/* A module calls only the functions of its own block, so the checked functions
 * (try_parse_int, ...) that it uses are private functions of it. Beside the
 * `mod`, as in a program, they were "Function 'try_parse_int' expects 0
 * arguments, got 1.". Returns the text as a block of that module; frees the
 * text it was given. */
static char *aetherPreludeOfModule(char *prelude, const char *source) {
    char *name = prelude ? aetherFirstModName(source) : NULL;
    if (!name) return prelude;
    size_t size = strlen(prelude) + strlen(name) + 16;
    char *block = (char *)malloc(size);
    if (block) {
        snprintf(block, size, "mod %s {\n%s}\n", name, prelude);
        free(prelude);
        prelude = block;
    }
    free(name);
    return prelude;
}

/* That block, parsed, joins the module's own. */
static void aetherParseModulePrelude(const char *text, AetherBindingTable *bindings,
                                     AetherBindingTable *funcReturns, AetherBindingTable *fieldTypes,
                                     AetherTupleTable *tuples, int *nextTupleTypeId, AST *decls) {
    AetherParser pp;
    aetherParserInit(&pp, text, bindings);
    pp.funcReturns = funcReturns;
    pp.fieldTypes = fieldTypes;
    pp.tuples = tuples;
    pp.nextTupleTypeId = nextTupleTypeId;
    aetherAdvance(&pp);
    AST *extra = aetherIsModKeyword(&pp) ? parseModuleDecl(&pp) : NULL;
    aetherFreePending(&pp.pending);
    if (!extra) return;
    AST *from = extra->right && extra->right->child_count > 0 ? extra->right->children[0] : NULL;
    for (int i = 0; from && i < decls->child_count; i++) {
        AST *own = decls->children[i];
        if (!own || own->type != AST_MODULE || !own->right || own->right->child_count == 0) continue;
        for (int j = 0; j < from->child_count; j++) {
            if (from->children[j]) addChild(own->right->children[0], from->children[j]);
            from->children[j] = NULL;
        }
        break;
    }
    freeAST(extra);
}

#define AETHER_ENTRY_NOTHING_HINT \
    "add `fn main() -> Void { ... }`: a file run as a program needs an entry point."

/* The first character outside the ASCII range that is not inside a Text
 * literal or a comment, reported as SYN-001 by name. The lexer split such a
 * character into bytes, and the parse error quoted the first one alone, which a
 * terminal shows as garbage: `let café: Int` was "missing operator or `=`
 * between `caf` and `\xC3`?" (an Aether lexical battery, 2026-12-02). */
static bool aetherReportNonAsciiOutsideText(const char *s) {
    int line = 1;
    for (size_t i = 0; s[i]; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '\n') { line++; continue; }
        if (c == '/' && s[i + 1] == '/') {
            while (s[i] && s[i] != '\n') i++;
            if (!s[i]) break;
            line++;
            continue;
        }
        if (c == '/' && s[i + 1] == '*') {
            i += 2;
            while (s[i] && !(s[i] == '*' && s[i + 1] == '/')) {
                if (s[i] == '\n') line++;
                i++;
            }
            if (!s[i]) break;
            i++;
            continue;
        }
        if (c == '"') {
            i++;
            while (s[i] && s[i] != '"' && s[i] != '\n') {
                if (s[i] == '\\' && s[i + 1] && s[i + 1] != '\n') i++;
                i++;
            }
            if (!s[i]) break;
            if (s[i] == '\n') line++;
            continue;
        }
        if (c < 0x80) continue;
        /* Decode one UTF-8 character for the message. */
        uint32_t cp = 0;
        size_t n = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : (c >= 0xC0) ? 2 : 1;
        for (size_t k = 1; k < n; k++) {
            if (((unsigned char)s[i + k] & 0xC0) != 0x80) { n = 1; break; }
        }
        if (n == 1) cp = c;
        else {
            cp = c & (0xFF >> (n + 1));
            for (size_t k = 1; k < n; k++) cp = (cp << 6) | ((unsigned char)s[i + k] & 0x3F);
        }
        const char *hint;
        switch (cp) {
            case 0x201C: case 0x201D: case 0x201E: case 0x00AB: case 0x00BB:
                hint = "a curly quote: Text literals use straight double quotes, `\"...\"`.";
                break;
            case 0x2018: case 0x2019:
                hint = "a curly apostrophe: Text literals use straight double quotes, `\"...\"`.";
                break;
            case 0x00A0: case 0x2007: case 0x202F: case 0x200B: case 0xFEFF:
                hint = "an invisible space character: replace it with a plain space, or delete it.";
                break;
            case 0x2212: case 0x2013: case 0x2014: hint = "a dash: write `-`."; break;
            case 0x2264: hint = "write `<=`."; break;
            case 0x2265: hint = "write `>=`."; break;
            case 0x2260: hint = "write `!=`."; break;
            case 0x2192: hint = "write `->`."; break;
            case 0x00D7: case 0x22C5: hint = "write `*`."; break;
            case 0x00F7: hint = "write `/`, or `div` for an integer quotient."; break;
            default:
                hint = "names use ASCII letters, digits and `_` (`cafe`, not `café`); other "
                       "characters belong in a Text literal (`\"é\"`, or `\"\\u00e9\"`) or a comment.";
                break;
        }
        char detail[160];
        snprintf(detail, sizeof(detail),
                 "'%.*s' (U+%04X) is not allowed outside a Text literal or a comment.",
                 (int)n, s + i, (unsigned)cp);
        reportAetherAstErrorWithCode(line, "SYN-001", detail, hint);
        return true;
    }
    return false;
}

/* A declaration's line is its name's, not its initializer's when that starts
 * lower down: the compiler does not see a name on a line before its
 * declaration's, so `xs = xs + [` with `int_to_text(5)` on the next line stopped
 * with "'__aether_app_3_1' is a name with no value of its own" (a program by
 * Google's Carbon model, 2026-12-03). */
static void aetherSetDeclLines(AST *n) {
    if (!n) return;
    if (n->type == AST_VAR_DECL && !n->token && n->child_count > 0 && n->children[0] &&
        n->children[0]->token && n->children[0]->token->line > 0 && n->left && n->left->token &&
        n->left->token->line > n->children[0]->token->line)
        n->token = copyToken(n->children[0]->token);
    aetherSetDeclLines(n->left);
    aetherSetDeclLines(n->right);
    aetherSetDeclLines(n->extra);
    for (int i = 0; i < n->child_count; i++) aetherSetDeclLines(n->children[i]);
}

static AST *parseAetherAstFile(const char *rawSource) {
    if (!rawSource) return NULL;
    /* A UTF-8 byte-order mark at the very start is an editor's, not the
     * program's: skip it. It was SYN-001 "unexpected token" quoting its first
     * byte (an Aether lexical battery, 2026-12-02). */
    if ((unsigned char)rawSource[0] == 0xEF && (unsigned char)rawSource[1] == 0xBB &&
        (unsigned char)rawSource[2] == 0xBF)
        rawSource += 3;

    /* A module's parse adds its functions, private ones too, to the top-level
     * list; the near-name hints keep the entry file's own list from before. */
    if (reaFrontendIsParsingLibraryFile()) aetherDiagSnapshotProgramFunctions();
    if (!reaFrontendIsParsingLibraryFile()) {
        g_aetherEntryHasUse = false;
        aetherFreeDeferredCaseChecks();
        g_aetherEntryModCount = 0;
    }

    /* Entry-point rule (D16), empty file: an entry file with nothing but
     * whitespace used to exit 1 with no message at all. A `use`d module file
     * keeps its old handling. */
    if (!reaFrontendIsParsingLibraryFile()) {
        const char *c = rawSource;
        while (*c == ' ' || *c == '\t' || *c == '\n' || *c == '\r' || *c == '\f' || *c == '\v') c++;
        if (*c == '\0') {
            reportAetherAstErrorWithCode(1, "ENTRY-001", "nothing to run: the file is empty.",
                                         AETHER_ENTRY_NOTHING_HINT);
            return NULL;
        }
    }

    /* TOON pre-pass: lower `toon:` blocks to escaped string literals before the
     * lexer runs. This (and the two pre-passes below) live in ast_prepasses.c,
     * a translation unit the AST path owns -- the rewriter's line-based machinery
     * (translate.c) is never called from here, so its fragility cannot leak into
     * AST parsing. On failure a diagnostic is already reported. */
    const char *sourcePath = aetherSemanticGetSourcePath();
    aetherAstCollectImportedFunctionNames(rawSource, sourcePath, aetherNoteImportedFileFn, NULL);
    char *toonSource = aetherAstPrepassToonBlocks(rawSource, sourcePath);
    if (!toonSource) return NULL;
    /* Builtin-alias pre-pass: lower stdlib/TOON/capability call spellings to the
     * canonical pscal builtins (toon_*->Yyjson*, has_toon/string_eq/...). Runs
     * after TOON-block extraction, so a `toon:` block's `toon_parse(d)` call is
     * lowered too. toon_parse(d) always reads the variable d at run time. */
    char *joined = aetherAstJoinSplitCalls(toonSource, false);
    free(toonSource);
    if (!joined) return NULL;
    char *builtinSource = aetherAstPrepassBuiltins(joined);
    free(joined);
    if (!builtinSource) return NULL;
    /* string_eq(a, b) -> (a == b): a context-free inline-call alias. Run it as a
     * pre-pass so the AST path lowers it identically to the rewriter. */
    char *source = aetherAstPrepassInlineEq(builtinSource);
    free(builtinSource);
    if (!source) return NULL;
    if (aetherReportNonAsciiOutsideText(source)) {
        free(source);
        return NULL;
    }
    /* try_parse_int / try_parse_real are declared fns (ast_stdlib.c, D59),
     * parsed from their own text below when the source calls them. */
    char *prelude = aetherStdlibPrelude(source);
    if (reaFrontendIsParsingLibraryFile()) prelude = aetherPreludeOfModule(prelude, source);
    const bool modulePrelude = prelude && strncmp(prelude, "mod ", 4) == 0;

    AetherBindingTable bindings;
    bindingTableInit(&bindings);
    AetherBindingTable funcReturns;
    bindingTableInit(&funcReturns);
    /* Declared field types, filled by parseTypeDecl during the forward scan
     * below, so every body sees every type's fields whatever the order. */
    AetherBindingTable fieldTypes;
    bindingTableInit(&fieldTypes);
    AetherTupleTable tuples;
    tupleTableInit(&tuples);
    int nextTupleTypeId = 0;

    AetherParser p;
    aetherParserInit(&p, source, &bindings);
    p.funcReturns = &funcReturns;
    p.fieldTypes = &fieldTypes;
    p.tuples = &tuples;
    p.nextTupleTypeId = &nextTupleTypeId;
    aetherAdvance(&p);

    /* Build the AST_PROGRAM root exactly like rea parseRea: a program whose
     * `right` is an AST_BLOCK holding two AST_COMPOUND children -- declarations
     * and statements. */
    AST *program = newASTNode(AST_PROGRAM, NULL);
    AST *block = newASTNode(AST_BLOCK, NULL);
    setRight(program, block);
    AST *decls = newASTNode(AST_COMPOUND, NULL);
    AST *stmts = newASTNode(AST_COMPOUND, NULL);
    addChild(block, decls);
    addChild(block, stmts);

    /* Tuple forward decls: register tuple-return signatures + emit per-slot
     * globals before parsing bodies, so `fn ... -> (T,U)`, `ret (a,b)` and
     * `let (a,b) = call()` all resolve regardless of declaration order. */
    if (!aetherRegisterTupleGlobals(source, &tuples, &nextTupleTypeId, decls) ||
        (prelude && !aetherRegisterTupleGlobals(prelude, &tuples, &nextTupleTypeId, decls))) {
        bindingTableFree(&bindings);
        bindingTableFree(&funcReturns);
        bindingTableFree(&fieldTypes);
        tupleTableFree(&tuples);
        freeAST(program);
        free(source);
        free(prelude);
        return NULL;
    }

    /* Imported-module types: load each `use`d module and fold its exported
     * const/let binding types + fn return types into our tables, so inferred
     * `let x = ImportedConst;` / `let y = importedFn();` resolve (this mirrors
     * the rewriter's maybeLoadImportedBindings, reimplemented in ast_prepasses.c).
     * Runs before the forward scan + real parse so both see the imported types. */
    {
        AetherImportSinkCtx sinkCtx = { &bindings, &funcReturns };
        aetherAstCollectImportedTypes(rawSource, sourcePath, aetherImportTypeSink, &sinkCtx);
        aetherAstCollectImportedRecordFields(rawSource, sourcePath, aetherImportFieldSink, &fieldTypes);
        aetherAstCollectImportedFunctionNames(rawSource, sourcePath, aetherImportFnNameSink, &fieldTypes);
    }
    /* The entry file's imported functions, for the near-name hints of
     * SCOPE-001 and BUILT-002 (`label(...)` with `labelScore` exported). A
     * module's own parse leaves the entry file's list alone. */
    if (!reaFrontendIsParsingLibraryFile()) {
        aetherDiagResetImportedFunctions();
        aetherAstCollectImportedFunctionNames(rawSource, sourcePath,
                                              aetherDiagNoteImportedFunction, NULL);
    }

    /* Forward-declaration pre-pass: pre-register every top-level function/type so
     * a call that precedes its definition resolves (the rewriter emits explicit
     * forward declarations for this). Runs over the same source with throwaway
     * output; shares the tuple table (already populated above). Muted: its
     * diagnostics are redundant with (and less precise than) the real pass below,
     * so emitting them here would double-report every signature-level error. */
    aetherRegisterTypedGlobals(source, &bindings);
    int savedStderr = aetherMuteStderr();
    bool forwardScanHitError = aetherRunForwardScan(source, &bindings, &funcReturns, &fieldTypes,
                                                    &tuples, &nextTupleTypeId, decls);
    p.forwardScanHitError = forwardScanHitError;
    if (prelude) {
        aetherRunForwardScan(prelude, &bindings, &funcReturns, &fieldTypes, &tuples,
                             &nextTupleTypeId, decls);
    }
    aetherUnmuteStderr(savedStderr);
    if (prelude && !modulePrelude) {
        aetherParsePreludeDecls(prelude, &bindings, &funcReturns, &fieldTypes, &tuples,
                                &nextTupleTypeId, decls, stmts);
        free(prelude);
        prelude = NULL;
    }

    /* From here on, every diagnostic is authoritative + visible. Reset the counter
     * so the silent-failure backstop (after the loop) can tell whether this real
     * pass said anything; the forward scan's muted increments are discarded. */
    g_aetherAstDiagCount = 0;

    bool has_executable_stmt = false;
    bool stmtIsLet = false;
    int firstStmtLine = 0;
    /* C++'s `struct P { ... };`: the `;` after a `type`'s `}` is a top-level
     * statement, and ENTRY-001 said only "this file also has top-level
     * statements" (a walk-ahead of a model tester's C++ habits). */
    bool firstStmtIsSemi = false, stmtIsSemi = false;
    int stmtLine = 0;
    bool has_module_decl = false;
    while (p.current.type != REA_TOKEN_EOF && !p.hadError) {
        /* Contract annotations (`@pre/@post/@pure/@cost`) precede a `fn`. */
        collectPendingAnnotations(&p);
        if (p.hadError) break;
        /* An `@`-annotation must be followed by a `fn`; otherwise it is detached.
         * Match the rewriter's ANN-001 diagnostic, pointed at the annotation line. */
        if (p.pendingAnnotCount > 0 && !isAetherKeyword(&p.current, "fn") &&
            !isAetherKeyword(&p.current, "export")) {
            const char *path = aetherSemanticGetSourcePath();
            if (path && *path) aetherDiagf( "%s:%d: ", path, p.pendingAnnotLine);
            if (p.pendingAnnotEmpty) {
                aetherDiagf("[ANN-001] Aether contract error: @%s requires an expression.\n"
                            "hint: write the condition on the same line: `@%s amount > 0`.\n"
                            "help: see ANN-001 in the Aether guide\n",
                            p.pendingAnnotName, p.pendingAnnotName);
                p.hadError = true;
                break;
            }
            aetherDiagf(
                    "[ANN-001] Aether contract error: @%s must annotate the next function declaration.\n",
                    p.pendingAnnotName);
            aetherDiagf(
                    "help: see ANN-001 in the Aether guide\n");
            p.hadError = true;
            break;
        }
        if (p.current.type == REA_TOKEN_EOF) break;
        AST *decl = NULL;
        if (isAetherKeyword(&p.current, "fn")) {
            decl = parseFnDecl(&p);
        } else if (p.current.type == REA_TOKEN_TYPE || isAetherKeyword(&p.current, "type")) {
            decl = parseTypeDecl(&p);
        } else if (p.current.type == REA_TOKEN_CONST || isAetherKeyword(&p.current, "const")) {
            decl = parseConstDeclTop(&p);
        } else if (isAetherKeyword(&p.current, "use")) {
            decl = parseUse(&p);                 /* `use X;` -> AST_USES_CLAUSE */
        } else if (aetherIsModKeyword(&p)) {
            decl = parseModuleDecl(&p);          /* `mod X { ... }` -> AST_MODULE */
            has_module_decl = true;
        } else {
            /* Bare top-level statement: a script-style program with no explicit
             * `fn main`. parseStatement parses it; appendTopLevelDecl routes
             * var/const to globals and executable statements to the program body
             * (stmts), matching the rewriter's implicit-main wrapping. */
            stmtIsLet = isAetherKeyword(&p.current, "let");
            stmtIsSemi = p.current.type == REA_TOKEN_SEMICOLON;
            stmtLine = p.current.line;
            char letName[128] = "";
            if (stmtIsLet) {
                ReaToken nt = aetherPeekToken(&p);
                if (nt.type == REA_TOKEN_IDENTIFIER && nt.length > 0 && nt.length < (int)sizeof(letName))
                    snprintf(letName, sizeof(letName), "%.*s", (int)nt.length, nt.start);
            }
            decl = parseStatement(&p);
            /* D114: a list or a map `let` in a module's file, outside its `mod`
             * block, is never set: a function of the module that returned it
             * gave an empty list with no message, and one that indexed it
             * stopped the compiler with the uncoded "Undefined variable". An
             * Int, Real, Text or Bool `let` there works and is left alone. */
            const char *letType = decl && letName[0] && reaFrontendIsParsingLibraryFile()
                                      ? bindingTableGet(p.bindings, letName, strlen(letName))
                                      : NULL;
            if (letType && (aetherTypeNameIsArray(letType) || aetherTypeNameIsMap(letType))) {
                char detail[256], hint[256];
                snprintf(detail, sizeof(detail),
                         "the list or map '%s' is a `let` outside the module's `mod` block, where "
                         "it is never set: the module's functions would see it empty.", letName);
                snprintf(hint, sizeof(hint),
                         "inside `mod`, export a function that returns it, `export fn all_%s() -> %s "
                         "{ ret %s; }`, and call that.", letName, letType,
                         aetherTypeNameIsMap(letType) ? "{...}" : "[...]");
                reportAetherAstErrorWithCode(stmtLine, "SYN-001", detail, hint);
                freeAST(decl);
                decl = NULL;
            }
        }
        if (!decl) {
            p.hadError = true;
            break;
        }
        /* A host fn's lifted nested fns (D62) go ahead of it. */
        if (p.liftedDecls) {
            for (int i = 0; i < p.liftedDecls->child_count; i++) {
                if (p.liftedDecls->children[i]) addChild(decls, p.liftedDecls->children[i]);
                p.liftedDecls->children[i] = NULL;
            }
            freeAST(p.liftedDecls);
            p.liftedDecls = NULL;
        }
        int stmtsBefore = stmts->child_count;
        appendTopLevelDecl(decls, stmts, decl);
        /* A top-level `let` is a declaration, not user code, even when its
         * lowering splices statements after the decl (the un-alias setlength,
         * concat steps, tuple and object-literal field stores): only a
         * statement the program wrote counts as executable. */
        if (!stmtIsLet && stmts->child_count > stmtsBefore) {
            if (!has_executable_stmt) { firstStmtLine = stmtLine; firstStmtIsSemi = stmtIsSemi; }
            has_executable_stmt = true;
        }
        stmtIsLet = false;
    }

    aetherFreePending(&p.pending);

    if (modulePrelude && !p.hadError)
        aetherParseModulePrelude(prelude, &bindings, &funcReturns, &fieldTypes, &tuples,
                                 &nextTupleTypeId, decls);
    free(prelude);
    prelude = NULL;

    /* Undefined method on a record -> SCOPE-001 at compile time. The parser lowers
     * `recv.method()` on a user record to a call to the mangled global `Type.method`
     * (parsePostfix); with no such method it would otherwise degrade to an
     * undefined-global read that fails only at runtime ("Undefined global variable
     * 'Point.distance'"). Field reads are already caught (compiler.c FIELD-002);
     * this closes the same gap for method calls. Runs only on an otherwise-clean
     * parse, before the silent backstop so a precise message wins. */
    if (!p.hadError && aetherCheckMemberCalls(program, decls) > 0) {
        p.hadError = true;
    }

    /* Silent-failure backstop: a parse failure that set p.hadError but reported
     * nothing (a NULL propagated up a chain that only set the flag) used to exit 1
     * with empty stderr + empty --diagnostics-json -- the worst case for humans and
     * the LLM repair loop (nothing to react to). Emit a coded [SYN-001] anchored at
     * wherever parsing stalled so there is always something to react to. */
    if (p.hadError && g_aetherAstDiagCount == 0) {
        const char *bpath = aetherSemanticGetSourcePath();
        int bline = p.current.line > 0 ? p.current.line : 1;
        if (bpath && *bpath) aetherDiagf("%s:%d: ", bpath, bline);
        /* A `}` at the top level that closes nothing: the one left at the
         * foot of a Java file once `public class Main {` is gone, or one
         * after a block that an earlier `}` closed too soon (a model
         * tester's Java series, round 506). Where the last block above it
         * opened and closed, from the source's braces. */
        int strayOpen = 0, strayClose = 0;
        if (p.current.type == REA_TOKEN_RIGHT_BRACE && p.current.start && p.lexer.source) {
            int depth = 0, line = 1, openAt = 0;
            bool declOpen = false;
            const char *lineStart = p.lexer.source;
            for (const char *c = p.lexer.source; *c && c < p.current.start; c++) {
                if (*c == '\n') { line++; lineStart = c + 1; continue; }
                if (c[0] == '/' && c[1] == '/') { while (c[1] && c[1] != '\n') c++; continue; }
                if (*c == '"') {
                    for (c++; *c && *c != '"' && *c != '\n'; c++) if (*c == '\\' && c[1]) c++;
                    if (!*c) break;
                    if (*c == '\n') line++;
                    continue;
                }
                if (*c == '{' && depth++ == 0) {
                    /* a declaration's block: `fn`, `type`, `mod` (or `export`) starts its line */
                    const char *w = lineStart;
                    while (*w == ' ' || *w == '\t') w++;
                    declOpen = strncmp(w, "fn ", 3) == 0 || strncmp(w, "type ", 5) == 0 ||
                               strncmp(w, "mod ", 4) == 0 || strncmp(w, "export ", 7) == 0;
                    openAt = line;
                } else if (*c == '}' && depth > 0 && --depth == 0 && declOpen) {
                    strayOpen = openAt;
                    strayClose = line;
                }
            }
            if (depth != 0) strayOpen = strayClose = 0;
        }
        if (p.current.type == REA_TOKEN_EOF) {
            aetherDiagf("[SYN-001] Aether syntax error: unexpected end of input; "
                        "a declaration or statement is incomplete.\n");
        } else if (p.current.type == REA_TOKEN_RIGHT_BRACE) {
            aetherDiagf("[SYN-001] Aether syntax error: this `}` closes no `{`.\n");
        } else {
            aetherDiagf("[SYN-001] Aether syntax error: unexpected token '%.*s'; "
                        "this construct could not be parsed.\n",
                        p.current.start ? (int)p.current.length : 1,
                        p.current.start ? p.current.start : "?");
        }
        if (p.current.type == REA_TOKEN_RIGHT_BRACE && strayClose > 0) {
            aetherDiagf("hint: the last declaration above it opens at line %d and closes at line %d: leave "
                        "this `}` out, unless that one closed too soon.\n", strayOpen, strayClose);
        } else if (p.current.type == REA_TOKEN_RIGHT_BRACE) {
            aetherDiagf("hint: leave it out, or add the `{` it was meant to close.\n");
        } else if (p.current.type != REA_TOKEN_EOF && p.current.start && p.current.length == 6 &&
            strncmp(p.current.start, "export", 6) == 0) {
            /* A module file written as bare `export fn ...` lines. */
            aetherDiagf("hint: `export` marks a declaration inside a `mod Name { ... }` "
                        "block: a module file wraps its exports in one.\n");
        } else {
            aetherDiagf("hint: check this line against the Aether guide "
                        "(fn/type/let/const/loop/if/fx/par forms).\n");
        }
        aetherReportGuideHelp("SYN-001");
    }

    if (p.hadError) {
        bindingTableFree(&bindings);
        bindingTableFree(&funcReturns);
        bindingTableFree(&fieldTypes);
        tupleTableFree(&tuples);
        freeAST(program);
        free(source);
        return NULL;
    }
    bindingTableFree(&bindings);
    bindingTableFree(&funcReturns);
    bindingTableFree(&fieldTypes);
    tupleTableFree(&tuples);
    free(source);

    aetherWrapToonBoolCalls(program);
    aetherSetDeclLines(program);

    /* A `use`d dependency file is not the program, so it has no entry point to
     * invoke (see the registration guard in parseFnDecl: only the entry file's
     * own main is ever the entry point). Its top-level statements still run as
     * module initialisation, but a bare `main();` written for the file's
     * standalone self-test is dropped, and none is injected below. Compiled
     * into initialisation, that call binds to the importer's main by bare name
     * and runs it before the program starts. Identical to rea parseRea's tail. */
    if (reaFrontendIsParsingLibraryFile()) {
        int kept = 0;
        for (int i = 0; i < stmts->child_count; i++) {
            AST *s = stmts->children[i];
            AST *call = (s && s->type == AST_EXPR_STMT) ? s->left : s;
            if (call && call->type == AST_PROCEDURE_CALL && call->child_count == 0 &&
                call->token && call->token->value && strcasecmp(call->token->value, "main") == 0) {
                freeAST(s);
                continue;
            }
            stmts->children[kept++] = s;
        }
        stmts->child_count = kept;
        return program;
    }

    /* If a routine named 'main' exists and there are no top-level statements,
     * inject an implicit `main()` call so the VM runs user code on start --
     * identical to rea parseRea's tail. */
    bool has_main = false;
    bool mainIsInt = false;
    VarType mainType = TYPE_VOID;
    AST *mainDecl = NULL;
    for (int i = 0; i < decls->child_count; i++) {
        AST *d = decls->children[i];
        if (!d) continue;
        if ((d->type == AST_FUNCTION_DECL || d->type == AST_PROCEDURE_DECL) &&
            d->token && d->token->value && strcasecmp(d->token->value, "main") == 0) {
            has_main = true;
            mainDecl = d;
            if (d->type == AST_FUNCTION_DECL &&
                (d->var_type == TYPE_INT64 || d->var_type == TYPE_INT32 ||
                 d->var_type == TYPE_INTEGER)) {
                mainIsInt = true;
                mainType = d->var_type;
            }
        }
    }
    /* A top-level `let` sits in `stmts` to keep its position, but it is a
     * declaration, not user code -- a file that is nothing but bindings and a
     * `fn main` still needs the implicit call. has_executable_stmt is set in
     * the parse loop above, which knows which statements a `let` produced.
     *
     * Entry-point rule (D16, ENTRY-001; this diverges from rea parseRea, which
     * stays silent): a program that would run nothing, or would skip main, is
     * rejected. Script mode -- top-level statements and no `fn main` -- stays
     * legal. */
    {
        const char *entryMsg = NULL;
        const char *entryHint = NULL;
        int entryLine = 1;
        if (mainDecl) {
            int mainLine = mainDecl->token ? mainDecl->token->line : 1;
            if (mainDecl->child_count > 0) {
                entryMsg = "fn main takes no parameters.";
                entryHint = "write `fn main() -> Void`; read command-line arguments with "
                            "`args()` (a Text[] of the arguments after the program), "
                            "inside fx.";
                entryLine = mainLine;
            } else if (mainDecl->type == AST_FUNCTION_DECL && !mainIsInt) {
                entryMsg = "fn main must return Void or Int.";
                entryHint = "write `fn main() -> Void`, or `fn main() -> Int` to set the exit status.";
                entryLine = mainLine;
            }
        }
        if (!entryMsg && has_main && has_executable_stmt) {
            bool callsMain = false;
            for (int i = 0; i < stmts->child_count && !callsMain; i++) {
                callsMain = aetherSubtreeCallsMain(stmts->children[i]);
            }
            if (!callsMain) {
                entryMsg = firstStmtIsSemi
                               ? "fn main will not run: the `;` on this line, after a `}`, counts as a "
                                 "top-level statement."
                               : "fn main will not run: this file also has top-level statements "
                                 "(this line is the first).";
                entryHint = firstStmtIsSemi
                                ? "leave out the `;`: a `type` or a `fn` ends at its `}`."
                                : "move the top-level statements into main, or end the file with `main();`. "
                                  "Top-level `let` and `const` declarations are fine beside main.";
                entryLine = firstStmtLine;
            }
        }
        /* A file that declares a `mod` is a module file: compiled directly it
         * has nothing to run, and that is not a mistake (it is meant to be
         * `use`d), so it keeps compiling. */
        if (!entryMsg && !has_main && !has_executable_stmt && !has_module_decl) {
            entryMsg = "nothing to run: no `fn main` and no top-level statements.";
            entryHint = AETHER_ENTRY_NOTHING_HINT;
            /* `type Program { fn Main() -> Void { ... } }`: the entry point
             * inside a type (a model tester's C# series, round 580). */
            static char mainInType[320];
            char owner[96];
            const char *mainName = aetherAstSoleMethodOwner("main", owner, sizeof(owner)) ? "main"
                                   : aetherAstSoleMethodOwner("Main", owner, sizeof(owner)) ? "Main" : NULL;
            if (mainName) {
                snprintf(mainInType, sizeof(mainInType), "`%s` is a method of `%s`, and the entry point is never "
                         "a method: leave out `type %s {` and its closing `}`, and write `fn main() -> Void { ... }` "
                         "at the top level.", mainName, owner, owner);
                entryHint = mainInType;
            }
        }
        if (entryMsg) {
            reportAetherAstErrorWithCode(entryLine, "ENTRY-001", entryMsg, entryHint);
            freeAST(program);
            return NULL;
        }
    }
    if (!has_executable_stmt && has_main) {
        Token *mainTok = newToken(TOKEN_IDENTIFIER, "main", 0, 0);
        AST *call = newASTNode(AST_PROCEDURE_CALL, mainTok);
        /* `fn main() -> Int` sets the process exit status: inject
         * `halt(main())`, so `ret 2;` from main exits 2. The bare call
         * discarded the value and always exited 0. */
        if (mainIsInt) {
            setTypeAST(call, mainType);
            Token *haltTok = newToken(TOKEN_IDENTIFIER, "halt", 0, 0);
            AST *halt = newASTNode(AST_PROCEDURE_CALL, haltTok);
            addChild(halt, call);
            setTypeAST(halt, TYPE_VOID);
            /* Compiler-injected, like the contract guards' halt: outside the
             * fx fence (it would otherwise draw FX-001 on a line-0 call). */
            aetherAstRegisterSynthesizedSubtree(halt);
            call = halt;
        }
        AST *stmt = newASTNode(AST_EXPR_STMT, call->token);
        setLeft(stmt, call);
        addChild(stmts, stmt);
    }

    return program;
}

AST *parseAetherAst(const char *rawSource) {
    /* A module is parsed while the file that uses it waits. */
    AetherNameList waiting = g_aetherFileFns;
    AetherNameList waitingImports = g_aetherFileImports;
    memset(&g_aetherFileFns, 0, sizeof(g_aetherFileFns));
    memset(&g_aetherFileImports, 0, sizeof(g_aetherFileImports));
    g_aetherParsingFile++;
    AST *program = parseAetherAstFile(rawSource);
    g_aetherParsingFile--;
    nameListFree(&g_aetherFileFns);
    nameListFree(&g_aetherFileImports);
    g_aetherFileFns = waiting;
    g_aetherFileImports = waitingImports;
    return program;
}
