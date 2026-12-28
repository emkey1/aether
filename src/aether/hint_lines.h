#ifndef AETHER_HINT_LINES_H
#define AETHER_HINT_LINES_H

/* The start of each line of the source that another language's hints read
 * (lua_hints.c, scala_hints.c, julia_hints.c), indexed once per hint. Each
 * file's lineAt walked the source from its top on every call, so a hint cost
 * the square of the program's length: an archived 4,352-line attempt took
 * 11 s on 2026-12-07-13 and passed the replay's limit once Julia's pass came.
 * Each file has its own index (the functions are static); its entry points
 * call hintLinesReset() first, so a new program is always indexed afresh. */

#include "core/globals.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *src;
    const char **starts;
    int n, cap;
} HintLines;

static PSCAL_THREAD_LOCAL HintLines g_hintLines;

/* Forget the index: the next hintLineAt builds it again. */
static inline void hintLinesReset(void) {
    g_hintLines.src = NULL;
}

/* The start of 1-based line `line` of src, or NULL (as the walk from the top
 * gave it: NULL past the last line, and for an empty last line). */
static inline const char *hintLineAt(const char *src, int line) {
    HintLines *h = &g_hintLines;
    if (!src) return NULL;
    if (h->src != src) {
        h->n = 0;
        for (const char *c = src;;) {
            if (h->n == h->cap) {
                int cap = h->cap ? h->cap * 2 : 256;
                const char **s = (const char **)realloc((void *)h->starts, (size_t)cap * sizeof(*s));
                if (!s) {
                    /* no memory for the index: walk as before */
                    h->src = NULL;
                    const char *w = src;
                    for (int l = 1; w && *w && l < line; l++) {
                        w = strchr(w, '\n');
                        if (w) w++;
                    }
                    return w && *w ? w : NULL;
                }
                h->starts = s;
                h->cap = cap;
            }
            h->starts[h->n++] = c;
            c = strchr(c, '\n');
            if (!c || !c[1]) break;
            c++;
        }
        h->src = src;
    }
    if (line < 1 || line > h->n) return NULL;
    const char *c = h->starts[line - 1];
    return *c ? c : NULL;
}

/* The number that starts at *pc, which goes past its digits. What is longer than nine digits is only "large". */
static inline int hintNumber(const char **pc, const char *end) {
    int n = 0;
    for (; *pc < end && **pc >= '0' && **pc <= '9'; (*pc)++) {
        if (n < 100000000) n = n * 10 + (**pc - '0');
    }
    return n;
}

/* The sum and the difference of numbers from the program, as `i <= 10` is `..11`. A number at the end of an Int's
 * range, or past it, stays at the end: the program hears of that number itself. */
static inline long hintPlus(long a, long b) {
    long r;
    return !__builtin_add_overflow(a, b, &r) ? r : b < 0 ? LONG_MIN : LONG_MAX;
}

static inline long hintMinus(long a, long b) {
    long r;
    return !__builtin_sub_overflow(a, b, &r) ? r : b < 0 ? LONG_MAX : LONG_MIN;
}

#endif
