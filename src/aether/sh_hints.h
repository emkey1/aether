#ifndef AETHER_SH_HINTS_H
#define AETHER_SH_HINTS_H

#include <stdbool.h>

/* Bash lines in Aether's words (sh_hints.c). */
const char *aetherShLineHint(int line);
bool aetherLooksLikeSh(const char *src);
/* `IFS` and `awk(...)` left in a program written in Aether: their hint, or NULL */
const char *aetherShNameHint(const char *ident);

#endif
