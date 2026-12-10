#ifndef AETHER_PY_HINTS_H
#define AETHER_PY_HINTS_H

#include <stdbool.h>

/* The hint for a Python program's line `line` in Aether's words, or NULL
 * otherwise (py_hints.c). */
const char *aetherPyLineHint(int line);

/* The same for line `line` set with no `let`, told again however often a
 * name's errors ask (the line's own errors' hints are told once). */
const char *aetherPyAssignHint(int line);
/* Whether the source checked last had a mark only Python makes, so a hint
 * may say "this is Python". */
bool aetherPyLanguageSure(void);

#endif
