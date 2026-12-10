#ifndef AETHER_SWIFT_HINTS_H
#define AETHER_SWIFT_HINTS_H

#include <stdbool.h>

/* A Swift program's line in Aether's words (swift_hints.c), or NULL. */
const char *aetherSwiftLineHint(int line);

/* Whether the source is plainly Swift. */
bool aetherLooksLikeSwift(const char *src);

#endif
