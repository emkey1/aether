#ifndef AETHER_LUA_HINTS_H
#define AETHER_LUA_HINTS_H

/* A parse error's line, when the program is Lua, in Aether's words; NULL
 * otherwise (lua_hints.c). */
const char *aetherLuaLineHint(int line);

/* SCOPE-001 for Lua's `table`, `string`, `io` or `math`: each line that uses
 * it, in Aether's words; NULL otherwise. */
const char *aetherLuaLibraryHint(const char *ident);

#endif
