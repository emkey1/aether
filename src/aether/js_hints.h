#ifndef AETHER_JS_HINTS_H
#define AETHER_JS_HINTS_H

#include <stdbool.h>
#include <stddef.h>

/* JavaScript's expression [a, b) in Aether's words, into `out`: `Object.keys(m)`
 * as `keys(m)`, `xs.sort()` as `sorted(xs)`, `xs.join(s)` as `join(xs, s)`,
 * `.size` as `length(...)`, `[...set]` as `keys(set)`, `c ? x : y` as an
 * if-expression, `===` as `==`. False for what it does not know (js_hints.c);
 * `src` is the program, to tell a set from a list. */
bool aetherJsExprText(const char *src, const char *a, const char *b, char *out, size_t n);
/* Line `line`'s `xs.sort((a, b) => ...)` with a compare function over a map's
 * values, `totals[b] - totals[a] || a.localeCompare(b)`, as records sorted on
 * their fields; false otherwise. `recvType` is the list's type, `Text[]`. */
bool aetherJsSortHint(const char *src, int line, const char *recvType, char *out, size_t n);
/* Whether text `s` holds a JavaScript form Aether does not take as written
 * (`Object.keys`, `.sort(`, `.join(`, `.size`, `[...`, `===`, ` ? `). */
bool aetherJsTextNeedsWords(const char *s);

#endif
