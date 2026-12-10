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
/* Ruby's expression [a, b) in Aether's words, as aetherJsExprText: methods
 * without parentheses (`xs.sort`, `m.keys`, `xs.size`), the predicates
 * `xs.empty?` and `s.include?(x)`, `format('%.2f', x)` and `'%.2f' % x. */
bool aetherRbExprText(const char *src, const char *a, const char *b, char *out, size_t n);
/* Line `line`'s `xs.sort_by { |i| [-totals[i], i] }`, assigned or followed by
 * `.each do |i|`, as records sorted on their fields; false otherwise. */
bool aetherRbSortByHint(const char *src, int line, char *out, size_t n);
bool aetherPySortedLambdaHint(const char *src, int line, char *out, size_t n);
/* Line `line`'s `name = m.select { |k, v| v == 1 }.keys.sort` (or `reject`,
 * on a map or a list) as a loop that builds `name`; false otherwise. */
bool aetherRbSelectHint(const char *src, int line, char *out, size_t n);
/* The line holding `at`, a Ruby test with `?` predicates, `next if rest.nil?
 * || item.empty?` or `if q.nil? || q < 1`, as Aether's statement: `empty?`
 * written out, `q.nil?` as the Bool of `let (q, qOk)`, any other `nil?`
 * dropped. The whole hint into `out`; false when it cannot. */
bool aetherRbCondHint(const char *src, const char *at, char *out, size_t n);

#endif
