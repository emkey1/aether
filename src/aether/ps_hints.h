#ifndef AETHER_PS_HINTS_H
#define AETHER_PS_HINTS_H

#include <stdbool.h>

/* PowerShell lines in Aether's words (ps_hints.c). */
const char *aetherPsLineHint(int line);
bool aetherLooksLikePs(const char *src);

#endif
