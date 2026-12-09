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

/* SCOPE-001 on `index` or on a list never declared, in a program whose lines
 * are Aether's in form and Fortran's in habit: the split, the search, the
 * appends and the declarations, told together; NULL otherwise. */
const char *aetherFortranHabitNameHint(const char *ident);

/* NAME-001 on line `line`'s `loop j in ...` under an outer `let j`, when the
 * loop searches and `j` is read after it: the search with the outer `j`,
 * written to out; false otherwise. */
#include <stddef.h>
bool aetherFortranSearchLoopHint(int line, char *out, size_t n);

#endif
