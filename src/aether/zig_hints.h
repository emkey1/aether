#ifndef AETHER_ZIG_HINTS_H
#define AETHER_ZIG_HINTS_H

#include <stdbool.h>

/* Zig lines in Aether's words (zig_hints.c): the hint for line `line` of a
 * program that is plainly Zig, or NULL. */
const char *aetherZigLineHint(int line);
bool aetherLooksLikeZig(const char *src);

#endif
