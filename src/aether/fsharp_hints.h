#ifndef AETHER_FSHARP_HINTS_H
#define AETHER_FSHARP_HINTS_H

#include <stdbool.h>

/* An F# program's line in Aether's words (fsharp_hints.c), or NULL. */
const char *aetherFSharpLineHint(int line);

/* Whether the source is plainly F#. */
bool aetherLooksLikeFSharp(const char *src);

#endif
