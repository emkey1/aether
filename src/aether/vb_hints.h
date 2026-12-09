#ifndef AETHER_VB_HINTS_H
#define AETHER_VB_HINTS_H

#include <stdbool.h>

/* Visual Basic (VB.NET) lines in Aether's words (vb_hints.c). */
const char *aetherVbLineHint(int line);
bool aetherLooksLikeVb(const char *src);
const char *aetherVbNameHint(const char *ident);

#endif
