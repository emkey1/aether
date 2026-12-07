#ifndef AETHER_DART_HINTS_H
#define AETHER_DART_HINTS_H

/* The hint for a Dart program's line `line` in Aether's words, or NULL
 * otherwise (dart_hints.c). */
const char *aetherDartLineHint(int line);

/* The same for a warning on the line, which leaves the line's error its hint. */
const char *aetherDartLineHintForWarning(int line);

#endif
