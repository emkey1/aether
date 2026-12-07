#ifndef AETHER_R_HINTS_H
#define AETHER_R_HINTS_H

#include <stdbool.h>

/* The hint for an R program's line `line` in Aether's words, or NULL
 * otherwise (r_hints.c). */
const char *aetherRLineHint(int line);

/* The engine's "identifier 'x' not in scope." on an R program, reported
 * with the line that names x in Aether's words (or not again, for a line
 * already told); false when this file has nothing to say. */
bool aetherRNotInScope(const char *ident);

#endif
