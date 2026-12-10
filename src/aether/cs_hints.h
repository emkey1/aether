#ifndef AETHER_CS_HINTS_H
#define AETHER_CS_HINTS_H

#include <stdbool.h>

/* A C# program's line in Aether's words (cs_hints.c), or NULL. */
const char *aetherCsLineHint(int line);

/* Whether the source is plainly C#. */
bool aetherLooksLikeCs(const char *src);

#endif
