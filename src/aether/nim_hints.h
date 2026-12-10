#ifndef AETHER_NIM_HINTS_H
#define AETHER_NIM_HINTS_H

#include <stdbool.h>

/* A Nim program's line in Aether's words (nim_hints.c), or NULL. */
const char *aetherNimLineHint(int line);

/* Whether the source is plainly Nim. */
bool aetherLooksLikeNim(const char *src);

#endif
