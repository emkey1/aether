#ifndef PSCAL_AETHER_PARSER_H
#define PSCAL_AETHER_PARSER_H

#include "ast/ast.h"

AST *parseAether(const char *source);
/* The tokens of source as the parser gets them, in order, with no diagnostics. */
void aetherReadTokens(const char *source,
                      void (*each)(void *context, const char *start, size_t length, const char *kind),
                      void *context);

/* The Aether recursive-descent parser. Builds the shared pscal AST directly
 * from Aether source; parseAether() is a thin wrapper over it. (The legacy
 * text rewriter this replaced was retired 2026-07-01; see docs/parser_roadmap.md.) */
AST *parseAetherAst(const char *source);
/* "the program is nested too deeply", for the line where the stack ended. */
void aetherReportNestedTooDeeply(int line);

void aetherSetStrictMode(int enable);
const char *aetherGetLastSource(void);
/* bumped by each parse: per-compile hint state keys on it */
unsigned aetherLastSourceGen(void);
/* Go's `fmt.Println(...)` on a line, and `strings.Split(...)` and the
 * like, in Aether's words (a Go walk, 2026-12-06). */
bool aetherGoPrintLineHint(const char *src, int line, char *hint, size_t n);
const char *aetherGoPackageHint(const char *pkg);
const char *aetherGoErrNilHint(const char *name);
void aetherClearLastSource(void);
/* True while the forward-declaration pre-pass (or a trial parse) has
 * stderr muted: a line reader's hint given then is never seen, so it must
 * not count as the line's hint already given. */
bool aetherStderrMuted(void);

/* --- Parser side-registries for AST-based semantic checks -------------------
 * The parser erases surface-only constructs while lowering to the shared pscal
 * AST (`fx` markers become plain blocks, `@pure` carries no codegen, builtin
 * aliases like `println` are canonicalized to `writeln`). These registries
 * preserve that information so semantic.c can run the effect-fence and purity
 * checks on the real AST instead of re-scanning source text.
 *
 * Lifetime: entries ACCUMULATE across parseAether calls (the main program and
 * each imported module are separate parses, and semantic analysis runs after
 * all of them; node pointers are unique). They are cleared only by
 * aetherAstClearSemanticRegistries(), invoked from aetherInvalidateGlobalState. */

/* Mark `block` (the AST_COMPOUND a `fx { ... }` statement lowered to) as an
 * effect region. `line` is the source line of the `fx` keyword, kept for
 * diagnostics (an empty fx block has no tokens to recover a line from). */
void aetherAstRegisterFxBlock(const AST *block, int line);
int aetherAstNodeIsFxBlock(const AST *node);
/* Line of the `fx` keyword for a registered fx block, or 0 if unregistered. */
int aetherAstFxBlockLine(const AST *node);

/* Record a function/method declaration and its @pure annotation. Methods are
 * registered under both the mangled `Type.method` name and the bare name. */
void aetherAstRegisterFunctionPurity(const char *name, int isPure);
/* Returns 1 if `name` is a declared Aether function; *isPure set when known. */
int aetherAstLookupFunctionPurity(const char *name, int *isPure);
void aetherAstRegisterFunctionReturnsReal(const char *name, int returnsReal);
/* A lifted nested fn's declared name, for diagnostics; `name` otherwise. */
void aetherAstRegisterFunctionDisplayName(const char *name, const char *displayName);
const char *aetherAstFunctionDisplayName(const char *name);
void aetherAstRegisterExplicitTypedDecl(const AST *node);
int aetherAstDeclHasExplicitType(const AST *node);
/* rea's hooks for a `use` of another language's library and for an unknown
 * field of a record declared with its names and types the wrong way round;
 * NULL when there is nothing to add. */
const char *aetherForeignLibraryHint(const char *path);
const char *aetherUnknownFieldHint(const char *record, const char *field);
int aetherAstLookupFunctionReturnsReal(const char *name, int *returnsReal);
/* The upper bound of a lowered `loop i in a..b` (see types.c). */
void aetherAstRegisterRangeBound(const AST *node);
int aetherAstIsRangeBound(const AST *node);
/* The element `let` of a lowered `loop x in xs` (see semantic.c). */
void aetherAstRegisterLoopElemDecl(const AST *node);
int aetherAstIsLoopElemDecl(const AST *node);

/* LOOP-001 (D86): a `loop x in COLL` walked in place, a variable, a field or
 * an index path (an expression and a map are copied first). The semantic pass
 * (aetherValidateForeachWrites) rejects a body that changes COLL. `coll` is
 * copied; the body is matched by identity against the finished program. */
typedef struct {
    const AST *body;
    AST *coll;
    char *loopVar;
    char *collType;
    char *elemType;
    int line;
} AetherForeachSite;
void aetherAstRegisterForeach(const AST *body, const AST *coll, const char *loopVar,
                              const char *collType, const char *elemType, int line);
const AetherForeachSite *aetherAstForeachSiteFor(const AST *body);

/* Record a top-level (non-method, i.e. not declared inside a `type { ... }`
 * body) function declaration's bare name. Used to let a user's own function
 * shadow a same-named PSCAL vm_builtin for FX-001/ANN-001 purposes: a call
 * site should be judged against the user's declaration, not a name collision
 * with an unrelated builtin (see docs/ideas_and_todo.md, the `swap` entry). */
void aetherAstRegisterTopLevelFunction(const char *name);
/* Returns 1 if `name` names a top-level user-declared function. */
int aetherAstIsTopLevelUserFunction(const char *name);
int aetherAstIsOwnTopLevelFunction(const char *name);
/* The registered top-level functions, in order (for a close-spelling hint). */
size_t aetherAstTopLevelUserFunctionCount(void);
const char *aetherAstTopLevelUserFunctionAt(size_t i);
/* The record type declaring a method named `method`, copied into `buf`, when
 * exactly one type does and no top-level function has that name; else NULL. */
const char *aetherAstSoleMethodOwner(const char *method, char *buf, size_t n);
int aetherAstTypeHasMethods(const char *type);

/* Remember the surface spelling of an aliased builtin call (e.g. the user
 * wrote `println`, the AST node says `writeln`) so diagnostics can quote the
 * name the user actually typed. Returns NULL when the call was not aliased. */
void aetherAstRegisterCallSurfaceName(const AST *call, const char *surfaceName);
const char *aetherAstCallSurfaceName(const AST *call);

/* Mark a compiler-synthesized subtree (e.g. an injected @pre/@post guard,
 * whose failure path calls writeln/halt) so the AST effect/purity checks skip
 * it: those calls are the contract machinery, not user code. */
void aetherAstRegisterSynthesizedSubtree(const AST *node);
int aetherAstNodeIsSynthesizedSubtree(const AST *node);

/* Same purpose as the per-node surface-name registry, but for aliases the
 * TEXT pre-pass (aetherAstPrepassBuiltins) rewrites before the lexer ever
 * runs -- there is no AST node to key on at that point, so the record is
 * keyed (source line, canonical name) instead. `line` 0 (no line context,
 * e.g. contract-expression re-parses) is ignored. */
void aetherAstRegisterAliasAtLine(int line, const char *canonical, const char *surface);
const char *aetherAstAliasSurfaceAtLine(int line, const char *canonical);

void aetherAstClearSemanticRegistries(void);
/* True once a `t.N` was lowered on a tuple type from another module (TUP-001
 * reports it); the field `itemN` it reads is then not reported as a name. */
bool aetherParserLoweredForeignTupleSlot(void);
/* Report the deferred D70 case checks whose name no loaded module declares;
 * returns how many it reported. Called once the modules are loaded. */
int aetherReplayDeferredCaseChecks(void);
/* The case hint for a deferred name rea is about to report as not in scope
 * (and the mark that it was reported), or NULL. */
const char *aetherDeferredCaseHint(const char *ident);
/* The hint for a `mod` written in the entry file and then used by name, or NULL. */
const char *aetherEntryFileModHint(const char *ident);

/* True if `name` is one of Aether's own builtin type spellings (Int, Real,
 * Text, Bool, Void, the accepted Float/String aliases, the opaque handles).
 * Case-sensitive, exactly like a declaration. semantic.c's TYPE-002 check
 * uses it so a name is judged by Aether's type table, not rea's resolver. */
int aetherAstIsBuiltinTypeName(const char *name);
/* The engine name an Aether builtin name aliases, or NULL (run-time lookups:
 * task_spawn targets, has_builtin). */
const char *aetherRuntimeBuiltinAlias(const char *name);
/* True for an engine builtin name Aether removed (D55, D72: the table in
 * ast_stdlib.c); builtins_json and builtin_info leave these out. */
bool aetherBuiltinNameRemoved(const char *name);
bool aetherStdlibIsPreludeFn(const char *name);

#endif
