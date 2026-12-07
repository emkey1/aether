#ifndef PSCAL_AETHER_DIAGNOSTICS_H
#define PSCAL_AETHER_DIAGNOSTICS_H

const char *aetherInferDiagnosticCode(const char *kind, const char *detail);
void aetherReportGuideHelp(const char *code);
const char *aetherUnknownIdentifierHint(const char *ident);
const char *aetherReaUnknownIdentifierHint(const char *ident);
/* The fixed name-hint table only (`strconv`, `fmt`, `to_string`, ...): NULL when
 * the name has no entry. */
const char *aetherNameTableHint(const char *name);

/* The entry file's imported functions (`export fn` of each `use`d module),
 * recorded at parse time for the near-name hints below. */
void aetherDiagResetImportedFunctions(void);
void aetherDiagNoteImportedFunction(void *ctx, const char *fnName, const char *module);
/* Keep the entry file's own function names before the first module's parse
 * adds that module's (private ones too) to the parser's top-level list. */
void aetherDiagSnapshotProgramFunctions(void);

/* "did you mean 'clampScore(...)'?" when `ident` is a word-boundary prefix of
 * exactly one function the program declares or imports (`clamp` for
 * `clampScore`, `label` for `label_score`), with up to three listed when
 * several fit. `identIsBuiltin` says that `ident` is itself a builtin, called
 * with the wrong arguments. NULL when none fits; the result lives in a static
 * buffer. */
const char *aetherNearFunctionHint(const char *ident, int identIsBuiltin);

/* A name that a function's `@pre` or `@post` reads and that is no parameter,
 * no global and no function: the hint of its later SCOPE-001 names the
 * function's parameters (`params`, joined with ", ") and the nearest one. */
void aetherDiagNoteContractName(const char *name, const char *fnName, const char *kind,
                                const char *params);
/* A plain `name = value` where `name` has no local binding (`typeName` is the
 * value's type when known, else NULL; `locals` the function's local names,
 * joined with ", "): if `name` is then not in scope, its SCOPE-001 hint names
 * a close local, or says to declare it with `let`. */
void aetherDiagNoteBareAssign(const char *name, const char *typeName, const char *locals, int line);
void aetherDiagNoteBoundAssign(const char *name, const char *typeName);
/* A nested function `name` declared on `line` in the body of `host`: if `name`
 * is then not in scope, its SCOPE-001 hint says whose it is. */
void aetherDiagNoteNestedFn(const char *name, const char *host, int line);
/* A name read as a field, `x.name`: when the receiver's type is not a declared
 * record, the field reaches SCOPE-001 as if it were a variable. */
void aetherDiagNoteFieldName(const char *name);

#endif
