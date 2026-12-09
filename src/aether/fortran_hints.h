#ifndef AETHER_FORTRAN_HINTS_H
#define AETHER_FORTRAN_HINTS_H

#include <stdbool.h>

/* A parse error's line, when the program is Fortran, in Aether's words, with
 * the next few lines of the same kind; NULL otherwise (fortran_hints.c). */
const char *aetherFortranLineHint(int line);

/* True when src is plainly Fortran (90 or later): the other languages' line
 * hints leave such a program alone (Lua's `then` and `end`, MATLAB's and
 * Julia's `end`, are Fortran's too). */
bool aetherLooksLikeFortran(const char *src);

/* SCOPE-001 on a name a Fortran program uses on a line that is still
 * Fortran (`counts(j)`, `p1 = index(...)`): the first such line, in Aether's
 * words; NULL otherwise. */
const char *aetherFortranNameHint(const char *ident);

#endif
