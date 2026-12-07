#ifndef AETHER_JULIA_HINTS_H
#define AETHER_JULIA_HINTS_H

/* The hint for a Julia program's line `line` in Aether's words, or NULL
 * otherwise (julia_hints.c). */
const char *aetherJuliaLineHint(int line);
/* The hint for a name kept in place of a Julia `x = nothing` and set before
 * that line is mended, or NULL. */
const char *aetherJuliaNothingPartHint(const char *name);
/* The hint for a map's value read in a loop that sets only its key, or NULL. */
const char *aetherJuliaLoopValueHint(const char *name, int line);
/* For rea's "not in scope": a map's value read in a loop over its keys when
 * the name is set from that map in an ended block; the hint and the use's
 * line, or NULL. */
const char *aetherLoopValueScopeHint(const char *name, int *lineOut);
/* The hint for a `}` that closes nothing because a Julia header has no `{`. */
const char *aetherJuliaBracelessHint(int line);

#endif
