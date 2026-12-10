#ifndef AETHER_MATLAB_HINTS_H
#define AETHER_MATLAB_HINTS_H

#include <stdbool.h>

/* A parse error's line, when the program is MATLAB (or Octave), in Aether's
 * words, with the next few lines of the same kind; NULL otherwise
 * (matlab_hints.c). */
const char *aetherMatlabLineHint(int line);

/* True when src is plainly MATLAB: the other languages' line hints leave
 * such a program alone (Lua's and Julia's `function ... end` and `~=` are
 * MATLAB's too). */
bool aetherLooksLikeMatlab(const char *src);

/* SCOPE-001 on a name a MATLAB program sets with no `let`: its first
 * assignment in the function at or before useLine (the whole program when
 * useLine is 0), in Aether's words; NULL otherwise. */
const char *aetherMatlabNoLetHint(const char *name, int useLine);

/* SCOPE-001 on a name a MATLAB program calls (`numel(xs)`): the first line
 * that calls it, in Aether's words; NULL otherwise. */
const char *aetherMatlabNameHint(const char *ident);

/* SCOPE-001 on `isnan(x)` or `isNaN(x)` where `x` comes from
 * `let (x, xOk) = try_parse_real(t)`: it is `!xOk`, in any program; NULL
 * otherwise. */
const char *aetherParsedNanHint(const char *ident);

#endif
