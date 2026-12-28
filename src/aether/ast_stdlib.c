/*
 * ast_stdlib.c -- the modern standard surface in the front end (D55-D61).
 *
 * Two jobs. The Pascal-era builtins the engine still has for its other front
 * ends (copy, pos, val, the File sequence, paramstr, inttostr, the unprefixed
 * mstream* names, ...) and the append verbs D66 renamed are not Aether: a call
 * to one is a SCOPE-001 whose hint names the modern form (class 2,
 * tests/surface/registry.json). And
 * sorted_by / sorted_by_desc take their field name as a literal, checked here
 * against the element type's fields (FIELD-002) and lowered to the field's
 * record slot, because the engine's records carry no field names.
 *
 * The engine half of the helpers is pscal-core's
 * src/ext_builtins/strings/stdlib.c.
 */

#include "aether/ast_internal.h"
#include "core/globals.h"

/* A removed spelling and the modern form its hint names. Matched
 * case-insensitively, as the engine resolves builtin names. */
typedef struct {
    const char *name;
    const char *hint;
} AetherRemovedBuiltin;

#define AETHER_FILE_HINT \
    "Aether has no file handles: read a whole file with `read_file(path)` (Text) or " \
    "`read_lines(path)` (Text[]); write with `write_file(path, text)` or " \
    "`append_file(path, text)`"

#define AETHER_STDIN_HINT \
    "read stdin with `read_line()` (one line, \"\" at the end) or `read_all_stdin()` " \
    "(all of it); a file with `read_lines(path)`"

static const AetherRemovedBuiltin kAetherRemovedBuiltins[] = {
    { "copy", "take a slice: `s[a..b]` (from a, up to but not including b), `s[a..]` or `s[..b]`" },
    { "pos", "write `index_of(s, needle)` (-1 when absent; the text comes first), or "
             "`contains(s, needle)`, `starts_with(s, p)`, `ends_with(s, p)`" },
    { "stringofchar", "write `repeat(s, n)`" },
    { "val", "write `let (n, ok) = try_parse_int(t);` (`ok` is false for \"\" or \"12x\")" },
    { "valreal", "write `let (x, ok) = try_parse_real(t);`" },
    { "inttostr", "write `int_to_text(n)`" },
    { "itoa", "write `int_to_text(n)`" },
    { "assign", AETHER_FILE_HINT },
    { "assignfile", AETHER_FILE_HINT },
    { "reset", AETHER_FILE_HINT },
    { "rewrite", AETHER_FILE_HINT },
    { "close", AETHER_FILE_HINT },
    { "closefile", AETHER_FILE_HINT },
    { "append", "add to an array with `xs = xs + [v];`; add to a file with "
                "`append_file(path, text)`" },
    { "eof", AETHER_STDIN_HINT },
    { "readln", AETHER_STDIN_HINT },
    { "read", AETHER_STDIN_HINT },
    { "erase", "write `delete_file(path)` (true when it was deleted)" },
    /* filesize(f) takes a file variable, which Aether has none of: it compiled
     * and always stopped with "FileSize argument must be a file variable."
     * (a model tester, 2026-12-02). */
    { "filesize", "Aether has no file handles: the length of a file's text is "
                  "`length(read_file(path))`" },
    { "rename", "write `rename_file(from, to)` (true when it was renamed)" },
    { "paramcount", "write `length(args())`: `args()` is a Text[] of the arguments after the program" },
    { "paramstr", "write `args()[i]`: `args()` is a Text[] of the arguments after the program, "
                  "`args()[0]` the first" },
    { "gettime", "write `clock_ms()` (milliseconds since 1970) or `now_text()` "
                 "(\"YYYY-MM-DD HH:MM:SS\")" },
    { "getdate", "write `now_text()` (\"YYYY-MM-DD HH:MM:SS\") or `clock_ms()`" },
    { "setlength", "arrays are values: shrink with a slice `xs = xs[..n];`, grow with "
                   "`xs = xs + [v];`" },
    /* D72: run-together names, renamed to snake_case. */
    { "fileexists", "write `file_exists(...)`: builtin names are snake_case (D72)" },
    { "formatfloat", "write `format_float(...)`: builtin names are snake_case (D72)" },
    { "getcurrentdir", "write `get_current_dir(...)`: builtin names are snake_case (D72)" },
    { "systeminfo", "write `system_info(...)`: builtin names are snake_case (D72)" },
    { "getenv", "write `get_env(...)`: builtin names are snake_case (D72)" },
    { "getenvint", "write `get_env_int(...)`: builtin names are snake_case (D72)" },
    { "realtostr", "write `real_to_text(...)`: builtin names are snake_case (D72)" },
    { "dnslookup", "write `dns_lookup(...)`: builtin names are snake_case (D72)" },
    { "httpsession", "write `http_session(...)`: builtin names are snake_case (D72)" },
    { "httpclose", "write `http_close(...)`: builtin names are snake_case (D72)" },
    { "httpsetheader", "write `http_set_header(...)`: builtin names are snake_case (D72)" },
    { "httprequest", "write `http_request(...)`: builtin names are snake_case (D72)" },
    { "httpawait", "write `http_await(...)`: builtin names are snake_case (D72)" },
    { "httpcancel", "write `http_cancel(...)`: builtin names are snake_case (D72)" },
    { "httpclearheaders", "write `http_clear_headers(...)`: builtin names are snake_case (D72)" },
    { "httperrorcode", "write `http_error_code(...)`: builtin names are snake_case (D72)" },
    { "httpgetasyncprogress", "write `http_get_async_progress(...)`: builtin names are snake_case (D72)" },
    { "httpgetasynctotal", "write `http_get_async_total(...)`: builtin names are snake_case (D72)" },
    { "httpgetheader", "write `http_get_header(...)`: builtin names are snake_case (D72)" },
    { "httpgetlastheaders", "write `http_get_last_headers(...)`: builtin names are snake_case (D72)" },
    { "httpisdone", "write `http_is_done(...)`: builtin names are snake_case (D72)" },
    { "httplasterror", "write `http_last_error(...)`: builtin names are snake_case (D72)" },
    { "httprequestasync", "write `http_request_async(...)`: builtin names are snake_case (D72)" },
    { "httprequestasynctofile", "write `http_request_async_to_file(...)`: builtin names are snake_case (D72)" },
    { "httprequesttofile", "write `http_request_to_file(...)`: builtin names are snake_case (D72)" },
    { "httpsetoption", "write `http_set_option(...)`: builtin names are snake_case (D72)" },
    { "httptryawait", "write `http_try_await(...)`: builtin names are snake_case (D72)" },
    { "socketcreate", "write `socket_create(...)`: builtin names are snake_case (D72)" },
    { "socketconnect", "write `socket_connect(...)`: builtin names are snake_case (D72)" },
    { "socketbind", "write `socket_bind(...)`: builtin names are snake_case (D72)" },
    { "socketbindaddr", "write `socket_bind_addr(...)`: builtin names are snake_case (D72)" },
    { "socketlisten", "write `socket_listen(...)`: builtin names are snake_case (D72)" },
    { "socketaccept", "write `socket_accept(...)`: builtin names are snake_case (D72)" },
    { "socketsend", "write `socket_send(...)`: builtin names are snake_case (D72)" },
    { "socketreceive", "write `socket_receive(...)`: builtin names are snake_case (D72)" },
    { "socketclose", "write `socket_close(...)`: builtin names are snake_case (D72)" },
    { "socketpeeraddr", "write `socket_peer_addr(...)`: builtin names are snake_case (D72)" },
    { "socketlasterror", "write `socket_last_error(...)`: builtin names are snake_case (D72)" },
    { "socketsetblocking", "write `socket_set_blocking(...)`: builtin names are snake_case (D72)" },
    { "socketpoll", "write `socket_poll(...)`: builtin names are snake_case (D72)" },
    { "sqliteopen", "write `sqlite_open(...)`: builtin names are snake_case (D72)" },
    { "sqliteclose", "write `sqlite_close(...)`: builtin names are snake_case (D72)" },
    { "sqliteexec", "write `sqlite_exec(...)`: builtin names are snake_case (D72)" },
    { "sqliteprepare", "write `sqlite_prepare(...)`: builtin names are snake_case (D72)" },
    { "sqlitestep", "write `sqlite_step(...)`: builtin names are snake_case (D72)" },
    { "sqlitefinalize", "write `sqlite_finalize(...)`: builtin names are snake_case (D72)" },
    { "sqlitereset", "write `sqlite_reset(...)`: builtin names are snake_case (D72)" },
    { "sqliteclearbindings", "write `sqlite_clear_bindings(...)`: builtin names are snake_case (D72)" },
    { "sqlitebindint", "write `sqlite_bind_int(...)`: builtin names are snake_case (D72)" },
    { "sqlitebinddouble", "write `sqlite_bind_double(...)`: builtin names are snake_case (D72)" },
    { "sqlitebindtext", "write `sqlite_bind_text(...)`: builtin names are snake_case (D72)" },
    { "sqlitebindnull", "write `sqlite_bind_null(...)`: builtin names are snake_case (D72)" },
    { "sqlitecolumncount", "write `sqlite_column_count(...)`: builtin names are snake_case (D72)" },
    { "sqlitecolumntype", "write `sqlite_column_type(...)`: builtin names are snake_case (D72)" },
    { "sqlitecolumnname", "write `sqlite_column_name(...)`: builtin names are snake_case (D72)" },
    { "sqlitecolumnint", "write `sqlite_column_int(...)`: builtin names are snake_case (D72)" },
    { "sqlitecolumndouble", "write `sqlite_column_double(...)`: builtin names are snake_case (D72)" },
    { "sqlitecolumntext", "write `sqlite_column_text(...)`: builtin names are snake_case (D72)" },
    { "sqlitechanges", "write `sqlite_changes(...)`: builtin names are snake_case (D72)" },
    { "sqlitelastinsertrowid", "write `sqlite_last_insert_rowid(...)`: builtin names are snake_case (D72)" },
    { "sqliteerrmsg", "write `sqlite_errmsg(...)`: builtin names are snake_case (D72)" },
    /* The task family's engine spellings. builtins_json lists them, and
     * `taskspawn(...)` compiled and stopped with the engine's uncoded
     * "TaskSpawn requires a procedure pointer or closure." (a model tester,
     * 2026-12-01). */
    { "taskspawn", "write `task_spawn(...)`: builtin names are snake_case (D72)" },
    { "taskcancel", "write `task_cancel(...)`: builtin names are snake_case (D72)" },
    { "threadcancel", "write `task_cancel(...)`: builtin names are snake_case (D72)" },
    { "threadgetresult", "write `task_result(...)`: builtin names are snake_case (D72)" },
    { "threadgetstatus", "write `task_status(...)`: builtin names are snake_case (D72)" },
    { "threadlookup", "write `task_lookup(...)`: builtin names are snake_case (D72)" },
    { "threadpause", "write `task_pause(...)`: builtin names are snake_case (D72)" },
    { "threadpoolsubmit", "write `task_queue(...)`: builtin names are snake_case (D72)" },
    { "threadresume", "write `task_resume(...)`: builtin names are snake_case (D72)" },
    { "threadsetname", "write `task_set_name(...)`: builtin names are snake_case (D72)" },
    { "threadstats", "write `task_stats()`: builtin names are snake_case (D72)" },
    { "mstreamcreate", "write `mstream_new()`" },
    { "mstreamfromstring", "write `mstream_from_text(t)`" },
    { "mstreambuffer", "write `mstream_text(ms)`" },
    { "mstreamappendbyte", "write `mstream_write_byte(ms, b)`" },
    { "mstreamloadfromfile", "write `let ms = mstream_load(path);` (it returns a new MStream)" },
    { "mstreamsavetofile", "write `mstream_save(ms, path)`" },
    { "mstreamfree", "write `mstream_free(ms)`" },
    /* D66: the 2026-10-17 append verbs, renamed to write (one name per
     * operation, D55). */
    { "mstream_append_text", "write `mstream_write_text(ms, t)` (it adds t's bytes at the end)" },
    { "mstream_append_byte", "write `mstream_write_byte(ms, b)` (it adds one byte at the end)" },
};

const char *aetherRemovedBuiltinHint(const char *name) {
    if (!name) return NULL;
    for (size_t i = 0; i < sizeof(kAetherRemovedBuiltins) / sizeof(kAetherRemovedBuiltins[0]); i++) {
        if (strcasecmp(name, kAetherRemovedBuiltins[i].name) == 0) {
            return kAetherRemovedBuiltins[i].hint;
        }
    }
    return NULL;
}

bool aetherBuiltinNameRemoved(const char *name) {
    return aetherRemovedBuiltinHint(name) != NULL;
}

/* A call to a removed builtin, by the spelling the user wrote (before any
 * alias). A user's own `fn NAME` is not ours to judge. Reports SCOPE-001 and
 * returns true when the call is rejected. */
bool aetherCheckRemovedBuiltin(AetherParser *p, const char *raw, int line) {
    if (!p || !raw || p->forwardScan || p->hadError) return false;
    const char *hint = aetherRemovedBuiltinHint(raw);
    if (!hint || aetherAstIsTopLevelUserFunction(raw) || aetherIsNestedFnName(p, raw)) return false;
    char detail[160];
    snprintf(detail, sizeof(detail), "identifier '%.64s' not in scope.", raw);
    /* Go's `xs = append(xs, v)`, with the line's own names (a Go walk,
     * 2026-12-06) */
    char goHint[480];
    if (strcmp(raw, "append") == 0 && aetherGoAppendHint(p->lexer.source, line, goHint, sizeof(goHint)))
        hint = goHint;
    /* Go's `copy(sorted, xs)`, two arrays: Pascal's slice hint did not fit
     * (a model tester's second Go series, walked ahead of round 1008). An
     * array is a value, so an assignment copies it. */
    const char *ls = p->lexer.source;
    for (int l = 1; ls && l < line; l++) {
        ls = strchr(ls, '\n');
        if (ls) ls++;
    }
    const char *cp = NULL;
    for (const char *c = ls; c && *c && *c != '\n'; c++)
        if (strncmp(c, "copy(", 5) == 0 && (c == ls || !(isalnum((unsigned char)c[-1]) || c[-1] == '_' || c[-1] == '.'))) {
            cp = c + 5;
            break;
        }
    if (strcmp(raw, "copy") == 0 && cp) {
        const char *a0 = cp, *comma = NULL, *c = cp;
        int d = 0, commas = 0;
        for (; *c && *c != '\n'; c++) {
            if (*c == '(' || *c == '[') d++;
            else if (*c == ']') d--;
            else if (*c == ')') { if (d == 0) break; d--; }
            else if (*c == ',' && d == 0) { commas++; comma = c; }
        }
        if (*c == ')' && commas == 1) {
            const char *b0 = comma + 1, *e0 = comma, *e1 = c;
            while (*a0 == ' ') a0++;
            while (*b0 == ' ') b0++;
            while (e0 > a0 && e0[-1] == ' ') e0--;
            while (e1 > b0 && e1[-1] == ' ') e1--;
            if (e0 > a0 && e1 > b0 && e0 - a0 < 60 && e1 - b0 < 60) {
                snprintf(goHint, sizeof(goHint), "an array is a value, so assigning it copies it: `%.*s = %.*s;`. "
                         "Aether has no `copy(dst, src)`.", (int)(e0 - a0), a0, (int)(e1 - b0), b0);
                hint = goHint;
            }
        }
    }
    reportAetherAstError(aetherSemanticGetSourcePath(), line, "scope", detail, hint);
    p->hadError = true;
    return true;
}

/* "Type.field#slot" -> slot, recorded by parseTypeDecl. */
void aetherRecordFieldSlot(AetherParser *p, const char *typeName, const char *field, int slot) {
    if (!p || !p->fieldTypes || !typeName || !field) return;
    char key[256];
    char val[16];
    snprintf(key, sizeof(key), "%s.%s#slot", typeName, field);
    snprintf(val, sizeof(val), "%d", slot);
    bindingTableSet(p->fieldTypes, key, val);
}

static bool aetherSortKeyTypeName(const char *t) {
    return t && (strcmp(t, "Int") == 0 || strcmp(t, "Real") == 0 || strcmp(t, "Text") == 0 ||
                 strcmp(t, "Float") == 0 || strcmp(t, "String") == 0);
}

/* The hint for a sort key the record does not have: its Int, Real and Text
 * fields by name, `key` or `value` (a C++ walk, 2026-12-06: it said "name one
 * of the type's Int, Real or Text fields" and named none). */
static const char *aetherSortableFieldsHint(AetherParser *p, const char *typeName, char *out, size_t n) {
    const char *generic = "name one of the type's Int, Real or Text fields";
    AST *rec = typeName ? lookupType(typeName) : NULL;
    if (!rec || rec->type != AST_RECORD_TYPE || !p->fieldTypes) return generic;
    char names[6][48];
    int nn = 0;
    for (int i = 0; i < rec->child_count && nn < 6; i++) {
        AST *decl = rec->children[i];
        if (!decl || decl->type != AST_VAR_DECL || decl->child_count < 1 || !decl->children[0] ||
            !decl->children[0]->token || !decl->children[0]->token->value) continue;
        const char *fname = decl->children[0]->token->value;
        if (strncmp(fname, "__", 2) == 0 || strlen(fname) > 40) continue;
        char key[160];
        snprintf(key, sizeof(key), "%.64s.%s", typeName, fname);
        if (!aetherSortKeyTypeName(bindingTableGet(p->fieldTypes, key, strlen(key)))) continue;
        snprintf(names[nn++], sizeof(names[0]), "%s", fname);
    }
    if (nn == 0) return generic;
    size_t used = (size_t)snprintf(out, n, "name a field of `%.64s` that holds an Int, Real or Text: ", typeName);
    for (int i = 0; i < nn && used < n; i++)
        used += (size_t)snprintf(out + used, n - used, "%s`\"%s\"`", i == 0 ? "" : i == nn - 1 ? " or " : ", ",
                                 names[i]);
    return out;
}

static void reportSortedByField(AetherParser *p, int line, const char *detail, const char *hint) {
    const char *path = aetherSemanticGetSourcePath();
    if (path && *path) aetherDiagf("%s:%d: ", path, line > 0 ? line : 1);
    aetherDiagf("[FIELD-002] Aether field error: %s\n", detail);
    if (hint && *hint) aetherDiagf("hint: %s\n", hint);
    aetherReportGuideHelp("FIELD-002");
    p->hadError = true;
}

/* The type of a list that inferLetTypeName does not name: a field (`h.ps`,
 * `self.ps`, `hs[0].ps`), a list literal, or a sum of lists. NULL when it is
 * none of these. */
static char *aetherSortedListTypeName(AetherParser *p, AST *e) {
    if (!e || astNoRoomFor(e)) return NULL;
    if (e->type == AST_ARRAY_LITERAL) {
        AST *first = e->child_count > 0 ? e->children[0] : NULL;
        if (!first) return NULL;
        char *elem = first->type == AST_NEW
                         ? (first->token && first->token->value ? strdup(first->token->value) : NULL)
                         : aetherInferSliceBaseTypeName(p, first);
        if (!elem) return NULL;
        size_t n = strlen(elem);
        char *out = (char *)malloc(n + 3);
        if (out) { memcpy(out, elem, n); memcpy(out + n, "[]", 3); }
        free(elem);
        return out;
    }
    if (e->type == AST_BINARY_OP) {
        if (!e->token || !e->token->value || strcmp(e->token->value, "+") != 0) return NULL;
        char *l = aetherSortedListTypeName(p, e->left);
        char *r = aetherSortedListTypeName(p, e->right);
        bool same = l && r && strcmp(l, r) == 0;
        free(r);
        if (same) return l;
        free(l);
        return NULL;
    }
    return aetherCollectionTypeName(p, e);
}

/* Does the field table hold any field of `recType`, declared here ("R.f") or
 * in a `use`d module ("use:R.f")? */
static bool aetherSortTypeHasFields(const AetherParser *p, const char *recType) {
    if (!p || !p->fieldTypes || !recType) return false;
    const char *bare = strrchr(recType, '.') ? strrchr(recType, '.') + 1 : recType;
    size_t recLen = strlen(recType), bareLen = strlen(bare);
    for (size_t i = 0; i < p->fieldTypes->count; i++) {
        const char *key = p->fieldTypes->items[i].name;
        if (!key) continue;
        if (strncmp(key, recType, recLen) == 0 && key[recLen] == '.') return true;
        if (strncmp(key, "use:", 4) == 0 && strncmp(key + 4, bare, bareLen) == 0 &&
            key[4 + bareLen] == '.')
            return true;
    }
    return false;
}

/* Does the text being parsed hold `type NAME` anywhere? */
static bool aetherSourceDeclaresType(const AetherParser *p, const char *name) {
    const char *src = p ? p->lexer.source : NULL;
    size_t nl = name ? strlen(name) : 0;
    if (!src || nl == 0) return false;
    for (const char *q = strstr(src, "type"); q; q = strstr(q + 4, "type")) {
        if (q > src && (isalnum((unsigned char)q[-1]) || q[-1] == '_')) continue;
        const char *r = q + 4;
        if (*r != ' ' && *r != '\t') continue;
        while (*r == ' ' || *r == '\t') r++;
        if (strncmp(r, name, nl) == 0 && !isalnum((unsigned char)r[nl]) && r[nl] != '_') return true;
    }
    return false;
}

/* sorted_by(xs, "field") / sorted_by_desc(xs, "field"): `xs` is an array of a
 * record type and the second argument a string literal naming one of its
 * Int, Real or Text fields. The literal becomes that field's slot. Returns
 * false (reported) when the call is rejected. */
static bool aetherLowerSortedBy(AetherParser *p, AST *call, const char *fn, int line) {
    char detail[320];
    /* A wrong argument count is semantic.c's BUILT-002. */
    if (call->child_count != 2) return true;
    AST *fieldArg = call->children[1];
    if (!fieldArg || fieldArg->type != AST_STRING || !fieldArg->token || !fieldArg->token->value) {
        snprintf(detail, sizeof(detail), "%s needs the field name as a string literal.", fn);
        reportSortedByField(p, line, detail,
                            "write the field's name in quotes, e.g. `sorted_by(people, \"age\")`");
        return false;
    }
    const char *field = fieldArg->token->value;
    AST *list = call->children[0];
    /* A sum of lists is an Int to inferLetTypeName. */
    char *arrType = list && list->type == AST_BINARY_OP ? aetherSortedListTypeName(p, list) : NULL;
    if (!arrType) arrType = inferLetTypeName(p, list);
    /* A field or a list literal stopped at run time, "element 0 has no field
     * 'n'". Only a key that is right is lowered: one that is wrong, in code
     * that never runs, stopped nothing. */
    bool guessed = false;
    if (!arrType) {
        guessed = true;
        arrType = aetherSortedListTypeName(p, list);
    }
    if (!arrType) {
        /* The element type is not known here (an imported value, say); the
         * engine still sorts by name where it can, and fails at run time with
         * the field named. Nothing to check. */
        return true;
    }
    size_t n = strlen(arrType);
    if (n < 3 || strcmp(arrType + n - 2, "[]") != 0 || aetherTypeNameRank(arrType) != 1) {
        if (guessed) {
            free(arrType);
            return true;
        }
        snprintf(detail, sizeof(detail), "%s sorts an array of records; this is a %s.", fn, arrType);
        reportSortedByField(p, line, detail,
                            "for an Int[], Real[] or Text[] write `sorted(xs)` or `sorted_desc(xs)`");
        free(arrType);
        return false;
    }
    arrType[n - 2] = '\0';
    char key[256];
    snprintf(key, sizeof(key), "%s.%s", arrType, field);
    const char *ftype = p->fieldTypes ? bindingTableGet(p->fieldTypes, key, strlen(key)) : NULL;
    snprintf(key, sizeof(key), "%s.%s#slot", arrType, field);
    const char *slot = p->fieldTypes ? bindingTableGet(p->fieldTypes, key, strlen(key)) : NULL;
    bool importedMethods = false;
    if (p->fieldTypes && (!ftype || !slot)) {
        /* A type of an imported module, `R` or `geo.R`. */
        const char *bare = strrchr(arrType, '.') ? strrchr(arrType, '.') + 1 : arrType;
        snprintf(key, sizeof(key), "use:%s.%s", bare, field);
        ftype = bindingTableGet(p->fieldTypes, key, strlen(key));
        snprintf(key, sizeof(key), "use:%s.%s#slot", bare, field);
        slot = bindingTableGet(p->fieldTypes, key, strlen(key));
        snprintf(key, sizeof(key), "use:%s#methods", bare);
        importedMethods = bindingTableGet(p->fieldTypes, key, strlen(key)) != NULL;
        if (ftype && !*ftype) ftype = NULL;
        if (slot && !*slot) slot = NULL;
    }
    VarType vt = TYPE_UNKNOWN;
    const char *reaName = NULL;
    bool scalarElem = mapAetherType(arrType, strlen(arrType), &reaName, &vt);
    if (guessed && (scalarElem || !ftype || !slot || !aetherSortKeyTypeName(ftype))) {
        free(arrType);
        return true;
    }
    if (scalarElem) {
        snprintf(detail, sizeof(detail), "%s sorts an array of records; this is a %s[].", fn, arrType);
        /* `sorted_by_desc(cities, "sum")`: the key is worked out from each
         * item, and `sorted_desc(cities)` would sort by the items themselves
         * (a model tester's Julia series, round 810) */
        bool ident = (isalpha((unsigned char)field[0]) || field[0] == '_') && strlen(field) < 40;
        for (const char *c = field; ident && *c; c++) ident = isalnum((unsigned char)*c) || *c == '_';
        char hint[900];
        /* `sorted_by_desc(keys(revenue), "revenue")`, the key a map of the
         * program's: its record field has the map's value type, `revenue:
         * Real`, not `Int`, and is filled from it (a model tester's Ruby
         * series, round 1218) */
        char vType[40] = "", coll[96] = "xs";
        if (ident && strcmp(field, "item") != 0) {
            Token *ft = newToken(TOKEN_IDENTIFIER, field, line, 0);
            AST *fv = ft ? newASTNode(AST_VARIABLE, ft) : NULL;
            if (ft) freeToken(ft);
            char *mt = fv ? aetherMapTypeNameOfExpr(p, fv) : NULL;
            if (fv) freeAST(fv);
            char want[64];
            snprintf(want, sizeof(want), "Map[%s,", arrType);
            if (mt && strncmp(mt, want, strlen(want)) == 0) {
                char *vt2 = aetherMapValueTypeName(mt);
                if (vt2 && strlen(vt2) < sizeof(vType) && aetherSortKeyTypeName(vt2)) snprintf(vType, sizeof(vType), "%s", vt2);
                free(vt2);
            }
            free(mt);
            const char *sl = vType[0] ? p->lexer.source : NULL;
            for (int l = 1; sl && l < line; l++) {
                sl = strchr(sl, '\n');
                if (sl) sl++;
            }
            char kc[64];
            snprintf(kc, sizeof(kc), "keys(%s)", field);
            if (sl) {
                const char *se = strchr(sl, '\n');
                const char *k = strstr(sl, kc);
                if (k && (!se || k < se)) snprintf(coll, sizeof(coll), "%s", kc);
            }
        }
        /* `sorted_by(keys(accounts), "Name")`, `Name` a field of the map's
         * record values: the records are `values(accounts)` (a model
         * tester's C# series, round 1368, from `accounts.Values.OrderBy(a =>
         * a.Name)`) */
        char mapName[64] = "", recType[64] = "";
        if (list && list->type == AST_PROCEDURE_CALL && !list->left && list->token && list->token->value &&
            (!strcmp(list->token->value, "keys") || !strcmp(list->token->value, "aether_map_keys")) &&
            list->child_count == 1 && list->children[0] && list->children[0]->type == AST_VARIABLE &&
            list->children[0]->token && list->children[0]->token->value &&
            strlen(list->children[0]->token->value) < sizeof(mapName)) {
            char *mt = aetherMapTypeNameOfExpr(p, list->children[0]);
            char *vt2 = mt ? aetherMapValueTypeName(mt) : NULL;
            if (vt2 && strlen(vt2) < sizeof(recType) && p->fieldTypes) {
                snprintf(key, sizeof(key), "%s.%s", vt2, field);
                const char *rf = bindingTableGet(p->fieldTypes, key, strlen(key));
                if (rf && aetherSortKeyTypeName(rf)) {
                    snprintf(mapName, sizeof(mapName), "%s", list->children[0]->token->value);
                    snprintf(recType, sizeof(recType), "%s", vt2);
                }
            }
            free(vt2);
            free(mt);
        }
        if (recType[0])
            snprintf(hint, sizeof(hint),
                     "`keys(%s)` is the map's keys; `%s(values(%s), \"%s\")` sorts its `%s`s by `%s`, and "
                     "each item is then the `%s` itself (`loop a in %s(values(%s), \"%s\") { ... a.%s ... }`); "
                     "`sorted(keys(%s))` sorts the keys themselves",
                     mapName, fn, mapName, field, recType, field, recType, fn, mapName, field, field, mapName);
        else if (vType[0])
            snprintf(hint, sizeof(hint),
                     "`sorted(xs)` or `sorted_desc(xs)` sorts the %ss themselves; to sort them by their values in "
                     "`%s`, keep each with its value in a record, `type %sKey { item: %s; %s: %s; }`, fill `let rows: "
                     "%sKey[] = [];` with `loop k in %s { rows = rows + [new %sKey { item: k, %s: %s[k] }]; }`, sort "
                     "with `%s(rows, \"%s\")`, and read `.item` from each; for ties in `item` order, sort by "
                     "\"item\" first, as the sort is stable",
                     arrType, field, arrType, arrType, field, vType, arrType, coll, arrType, field, field, fn, field);
        else if (ident && strcmp(field, "item") != 0)
            snprintf(hint, sizeof(hint),
                     "`sorted(xs)` or `sorted_desc(xs)` sorts the %ss themselves; to sort them by a value worked out "
                     "from each, here `%s`, keep each with its value in a record, `type %sKey { item: %s; %s: Int; }`, "
                     "sort a list of those with `%s(rows, \"%s\")`, and read `.item` from each",
                     arrType, field, arrType, arrType, field, fn, field);
        else
            snprintf(hint, sizeof(hint), "write `sorted(xs)` or `sorted_desc(xs)`");
        reportSortedByField(p, line, detail, hint);
        free(arrType);
        return false;
    }
    if ((!ftype || !slot) && p->forwardScanHitError && !importedMethods && !lookupType(arrType) &&
        !aetherSortTypeHasFields(p, arrType) && aetherSourceDeclaresType(p, arrType)) {
        /* The file declares this type below a declaration the forward scan could
         * not parse, so its fields were never read ahead (round 595: `type Entry`
         * under a `type Program` whose method holds C#). They are unknown, not
         * missing, and the file does not compile: its own error comes first. */
        free(arrType);
        return true;
    }
    if (!ftype || !slot) {
        snprintf(detail, sizeof(detail), "Unknown field '%.64s' in type '%.64s' (in %s).", field,
                 arrType, fn);
        /* `sorted_by_desc(items, "total")` with `fn total()` a method of
         * Item (a C++ walk, 2026-12-06) */
        char mkey[160], mhint[320];
        snprintf(mkey, sizeof(mkey), "%.64s.%.64s", arrType, field);
        if (p->funcReturns && bindingTableGet(p->funcReturns, mkey, strlen(mkey))) {
            snprintf(mhint, sizeof(mhint), "`%.64s` is a method of `%.64s`, and %s sorts by a field: keep its value in "
                     "a field, `sort_key: Real;`, set it on each record, then sort by \"sort_key\"", field, arrType, fn);
            reportSortedByField(p, line, detail, mhint);
            free(arrType);
            return false;
        }
        char fhint[320];
        reportSortedByField(p, line, detail, aetherSortableFieldsHint(p, arrType, fhint, sizeof(fhint)));
        free(arrType);
        return false;
    }
    if (!aetherSortKeyTypeName(ftype)) {
        snprintf(detail, sizeof(detail),
                 "field '%.64s' of '%.64s' is a %.64s; %s sorts by an Int, Real or Text field.",
                 field, arrType, ftype, fn);
        reportSortedByField(p, line, detail, "name one of the type's Int, Real or Text fields");
        free(arrType);
        return false;
    }
    /* A type with methods has a hidden field before the declared ones; without
     * this the field before the named one was the sort key. */
    long place = strtol(slot, NULL, 10) + (importedMethods || aetherAstTypeHasMethods(arrType) ? 1 : 0);
    free(arrType);
    AST *slotNode = aetherBuildIntConst(place, line);
    if (!slotNode) return false;
    call->children[1] = slotNode;
    slotNode->parent = call;
    freeAST(fieldArg);
    return true;
}

/* D118: toon_encode(v). The engine's records carry no field names, so the
 * call gets a second argument naming them for v's declared type:
 * "@toon-schema\n", the type, then a line for each record type it reaches,
 * "Type\t<slot> <field> <field type>\t..." (pscal-core stdlib.c reads it).
 * A value whose type is not known here keeps one argument; a record in it
 * then stops at run time with a hint to give it a declared type. */
typedef struct {
    char *s;
    size_t n, cap;
    bool failed;
} AetherSchemaText;

static void aetherSchemaAppend(AetherSchemaText *t, const char *s, size_t n) {
    if (t->failed) return;
    if (t->n + n + 1 > t->cap) {
        size_t cap = t->cap ? t->cap * 2 : 256;
        while (cap < t->n + n + 1) cap *= 2;
        char *grown = (char *)realloc(t->s, cap);
        if (!grown) { t->failed = true; return; }
        t->s = grown;
        t->cap = cap;
    }
    memcpy(t->s + t->n, s, n);
    t->n += n;
    t->s[t->n] = '\0';
}

/* The record type a type name reaches through `[]` and a map's value:
 * `P[]`, `Map[Text, P[]]` -> `P`. Writes it to `out` (empty when none). */
static void aetherSchemaBaseType(const char *t, char *out, size_t outSize) {
    out[0] = '\0';
    if (!t) return;
    char buf[256];
    snprintf(buf, sizeof(buf), "%s", t);
    for (int guard = 0; guard < 16; guard++) {
        size_t n = strlen(buf);
        while (n && buf[n - 1] == ' ') buf[--n] = '\0';
        if (n > 2 && strcmp(buf + n - 2, "[]") == 0) {
            buf[n - 2] = '\0';
            continue;
        }
        if (strncmp(buf, "Map[", 4) == 0 && n > 5 && buf[n - 1] == ']') {
            int depth = 0;
            size_t comma = 0;
            for (size_t i = 4; i + 1 < n; i++) {
                if (buf[i] == '[') depth++;
                else if (buf[i] == ']') depth--;
                else if (buf[i] == ',' && depth == 0) { comma = i; break; }
            }
            if (!comma) return;
            size_t from = comma + 1;
            while (buf[from] == ' ') from++;
            memmove(buf, buf + from, n - 1 - from);
            buf[n - 1 - from] = '\0';
            continue;
        }
        break;
    }
    snprintf(out, outSize, "%s", buf);
}

/* Appends "\tslot field type" for each field of record type `name` (its
 * "Type.field#slot" entries, in declaration order) and queues the record
 * types its fields reach. Returns false when `name` is no record type here. */
static bool aetherSchemaRecordAs(AetherParser *p, const char *keyName, const char *name,
                                 AetherSchemaText *t, char queue[][96], int *queued, int cap);

static bool aetherSchemaRecord(AetherParser *p, const char *name, AetherSchemaText *t,
                               char queue[][96], int *queued, int cap) {
    if (aetherSchemaRecordAs(p, name, name, t, queue, queued, cap)) return true;
    /* A type of a used module, `R` or `geo.R`: its "use:R.f#slot" keys. */
    const char *bare = strrchr(name, '.') ? strrchr(name, '.') + 1 : name;
    char used[112];
    snprintf(used, sizeof(used), "use:%s", bare);
    return aetherSchemaRecordAs(p, used, name, t, queue, queued, cap);
}

static bool aetherSchemaRecordAs(AetherParser *p, const char *keyName, const char *name,
                                 AetherSchemaText *t, char queue[][96], int *queued, int cap) {
    size_t nameLen = strlen(keyName);
    size_t emitLen = strlen(name);
    bool any = false;
    /* A type with methods has a hidden field before the declared ones, as
     * aetherLowerSortedBy counts it. */
    int shift = 0;
    if (strncmp(keyName, "use:", 4) == 0) {
        char mkey[160];
        snprintf(mkey, sizeof(mkey), "%s#methods", keyName);
        shift = p->fieldTypes && bindingTableGet(p->fieldTypes, mkey, strlen(mkey)) ? 1 : 0;
    } else {
        shift = aetherAstTypeHasMethods(name) ? 1 : 0;
    }
    const AetherBindingTable *ft = p->fieldTypes;
    for (size_t i = 0; ft && i < ft->count; i++) {
        const char *key = ft->items[i].name;
        size_t keyLen = key ? strlen(key) : 0;
        if (keyLen < nameLen + 7 || strncmp(key, keyName, nameLen) != 0 || key[nameLen] != '.' ||
            strcmp(key + keyLen - 5, "#slot") != 0)
            continue;
        const char *field = key + nameLen + 1;
        size_t fieldLen = keyLen - nameLen - 1 - 5;
        if (fieldLen == 0 || memchr(field, '.', fieldLen) || memchr(field, '#', fieldLen)) continue;
        char tkey[256];
        snprintf(tkey, sizeof(tkey), "%s.%.*s", keyName, (int)fieldLen, field);
        const char *ftype = bindingTableGet(ft, tkey, strlen(tkey));
        const char *slotText = ft->items[i].typeName;
        if (!ftype || !*ftype || strchr(ftype, '\t') || strchr(ftype, '\n') || !slotText || !*slotText)
            continue;
        if (!any) {
            aetherSchemaAppend(t, "\n", 1);
            aetherSchemaAppend(t, name, emitLen);
            any = true;
        }
        aetherSchemaAppend(t, "\t", 1);
        char slotBuf[24];
        snprintf(slotBuf, sizeof(slotBuf), "%ld", strtol(slotText, NULL, 10) + shift);
        aetherSchemaAppend(t, slotBuf, strlen(slotBuf));
        aetherSchemaAppend(t, " ", 1);
        aetherSchemaAppend(t, field, fieldLen);
        aetherSchemaAppend(t, " ", 1);
        aetherSchemaAppend(t, ftype, strlen(ftype));
        char base[96];
        aetherSchemaBaseType(ftype, base, sizeof(base));
        if (!base[0]) continue;
        bool seen = false;
        for (int q = 0; q < *queued && !seen; q++) seen = strcmp(queue[q], base) == 0;
        if (!seen && *queued < cap) snprintf(queue[(*queued)++], 96, "%s", base);
    }
    return any;
}

static AST *aetherBuildStringConst(const char *text, int line);

static void aetherLowerToonEncode(AetherParser *p, AST *call, int line) {
    if (call->child_count != 1 || !p->fieldTypes) return;
    AST *arg = call->children[0];
    char *type = inferLetTypeName(p, arg);
    if (!type) type = aetherSortedListTypeName(p, arg);
    if (!type) type = aetherInferSliceBaseTypeName(p, arg);
    if (!type || strchr(type, '\n') || strchr(type, '\t')) { free(type); return; }
    enum { kCap = 64 };
    char queue[kCap][96];
    int queued = 0;
    aetherSchemaBaseType(type, queue[0], sizeof(queue[0]));
    if (queue[0][0]) queued = 1;
    AetherSchemaText t = {0};
    aetherSchemaAppend(&t, "@toon-schema\n", 13);
    aetherSchemaAppend(&t, type, strlen(type));
    free(type);
    int records = 0;
    for (int q = 0; q < queued; q++)
        if (aetherSchemaRecord(p, queue[q], &t, queue, &queued, kCap)) records++;
    if (records > 0 && !t.failed) {
        AST *schema = aetherBuildStringConst(t.s, line);
        if (schema) {
            addChild(call, schema);
        }
    }
    free(t.s);
}

/* Front-end checks and lowerings of a just-parsed call to a standard-library
 * helper, by its canonical name. Returns false (reported) to reject it. */
bool aetherLowerStdlibCall(AetherParser *p, AST *call, int line) {
    if (!p || !call || call->type != AST_PROCEDURE_CALL || !call->token || !call->token->value) {
        return true;
    }
    const char *fn = call->token->value;
    if (call->left || aetherAstIsTopLevelUserFunction(fn)) return true;
    if (strcmp(fn, "aether_sorted_by") == 0 || strcmp(fn, "aether_sorted_by_desc") == 0) {
        return aetherLowerSortedBy(p, call, fn + strlen("aether_"), line);
    }
    if (strcmp(fn, "aether_toon_encode") == 0) {
        /* `toon_encode(node)` wrote the handle's number: TOON-001 (D138).
         * Here the binding still says ToonNode; past lowering a handle
         * variable is an Int. */
        if (call->child_count >= 1 && !p->forwardScan) {
            char *tn = inferLetTypeName(p, call->children[0]);
            if (tn && (strcmp(tn, "ToonNode") == 0 || strcmp(tn, "ToonDoc") == 0)) {
                char detail[300];
                snprintf(detail, sizeof(detail),
                         "`toon_encode` writes an Aether value, and this is a %s handle: read the node with the "
                         "toon_get_* builtins, or encode the record or list the JSON was made from.", tn);
                aetherSemanticReportCoded("TOON-001", "type", line, detail, 1);
            }
            free(tn);
        }
        aetherLowerToonEncode(p, call, line);
        return true;
    }
    /* D68: `length(m)` on a map. */
    if (strcasecmp(fn, "length") == 0 && call->child_count == 1) {
        char *mt = aetherMapTypeNameOfExpr(p, call->children[0]);
        if (mt) {
            free(mt);
            free(call->token->value);
            call->token->value = strdup("aether_map_length");
            call->token->length = strlen(call->token->value);
            setTypeAST(call, TYPE_INT64);
        }
        return true;
    }
    /* D121: `keys(m)` of an Int-keyed map reads its keys back as Ints. */
    if (strcmp(fn, "aether_map_keys") == 0 && call->child_count == 1) {
        char *mt = aetherMapTypeNameOfExpr(p, call->children[0]);
        if (aetherMapTypeHasIntKeys(mt)) {
            free(call->token->value);
            call->token->value = strdup("aether_map_int_keys");
            call->token->length = strlen(call->token->value);
            fn = call->token->value;
        }
        free(mt);
    }
    /* D68: the map functions' result types, for the backend. */
    if (strncmp(fn, "aether_map_", 11) == 0) {
        if (strcmp(fn, "aether_map_has") == 0) setTypeAST(call, TYPE_BOOLEAN);
        else if (strcmp(fn, "aether_map_keys") == 0 || strcmp(fn, "aether_map_int_keys") == 0 ||
                 strcmp(fn, "aether_map_values") == 0)
            setTypeAST(call, TYPE_ARRAY);
        else if (strcmp(fn, "aether_map_get_or") == 0 && call->child_count >= 1) {
            char *mt = aetherMapTypeNameOfExpr(p, call->children[0]);
            char *vt = aetherMapValueTypeName(mt);
            setTypeAST(call, aetherVarTypeForTypeName(vt));
            if (call->child_count == 3) {
                AST *d = aetherMapHoistComposite(p, call->children[2], vt, line);
                if (d && d != call->children[2]) {
                    call->children[2] = d;
                    d->parent = call;
                }
            }
            free(mt);
            free(vt);
        }
    }
    return true;
}

/* ------------------------------------------------------------------ */
/* Maps (D68): `Map[Text, T]`                                          */
/* ------------------------------------------------------------------ */

/* The front end spells a map type "Map[Text, T]" in its binding tables (T is
 * itself a type name, so "Map[Text, Int[]]" and "Map[Text, Map[Text, Int]]"
 * nest). Every map operation lowers to an Aether-private engine builtin
 * (pscal-core ext_builtins/strings/stdlib.c): `m[k]` reads through
 * aether_map_get(m, k, "m"), `m[k] = v` is the statement aether_map_set(m, k,
 * v), and a write into a stored value (`m[k][i] = v`, `m[a][b] = v`,
 * `m[k].f = v`) moves the value into a temp with aether_map_take, writes the
 * temp as any variable is written, and moves it back with aether_map_put. */

bool aetherTypeNameIsMap(const char *name) {
    if (!name) return false;
    size_t n = strlen(name);
    return n > 5 && strncmp(name, "Map[", 4) == 0 && name[n - 1] == ']' &&
           !aetherTypeNameIsArray(name);
}

/* "Map[Text, Int[]]" -> "Int[]" (malloc'd), or NULL. */
char *aetherMapValueTypeName(const char *mapName) {
    if (!aetherTypeNameIsMap(mapName)) return NULL;
    const char *inner = mapName + 4;
    size_t n = strlen(mapName);
    const char *end = mapName + n - 1; /* the closing ']' */
    int depth = 0;
    const char *comma = NULL;
    for (const char *c = inner; c < end; c++) {
        if (*c == '[') depth++;
        else if (*c == ']') depth--;
        else if (*c == ',' && depth == 0) { comma = c; break; }
    }
    if (!comma) return NULL;
    const char *v = comma + 1;
    while (v < end && *v == ' ') v++;
    size_t len = (size_t)(end - v);
    while (len > 0 && v[len - 1] == ' ') len--;
    if (len == 0) return NULL;
    char *out = (char *)malloc(len + 1);
    if (!out) return NULL;
    memcpy(out, v, len);
    out[len] = '\0';
    return out;
}

char *aetherMapTypeNameOf(const char *valueName) {
    return aetherMapTypeNameOfKey("Text", valueName);
}

/* D121: "Map[Int, T]" or "Map[Text, T]" (malloc'd); any key but Int is Text. */
char *aetherMapTypeNameOfKey(const char *keyName, const char *valueName) {
    if (!valueName) return NULL;
    const char *k = keyName && strcmp(keyName, "Int") == 0 ? "Int" : "Text";
    size_t n = strlen("Map[, ") + strlen(k) + strlen(valueName) + 2;
    char *out = (char *)malloc(n);
    if (out) snprintf(out, n, "Map[%s, %s]", k, valueName);
    return out;
}

/* D121: does the map type named `mapName` have Int keys? */
bool aetherMapTypeHasIntKeys(const char *mapName) {
    return mapName && strncmp(mapName, "Map[Int,", 8) == 0 && aetherTypeNameIsMap(mapName);
}

/* The engine VarType a value of the named Aether type has. */
VarType aetherVarTypeForTypeName(const char *name) {
    if (!name) return TYPE_UNKNOWN;
    if (aetherTypeNameIsArray(name)) return TYPE_ARRAY;
    if (aetherTypeNameIsMap(name)) return TYPE_MAP;
    const char *reaName = NULL;
    VarType vt = TYPE_UNKNOWN;
    if (mapAetherType(name, strlen(name), &reaName, &vt)) return vt;
    AST *resolved = lookupType(name);
    bool isRecord = resolved != NULL;
    releaseTransientTypeNode(resolved);
    return isRecord ? TYPE_POINTER : TYPE_UNKNOWN;
}

/* The type node of a map: AST_TYPE_IDENTIFIER named by the full Aether type
 * name, TYPE_MAP, with the value type's node on `right` (makeValueForType
 * reads the value type from it). Takes ownership of `valueNode`. */
AST *aetherBuildMapTypeNode(const char *mapName, AST *valueNode, int line) {
    Token *tok = newToken(TOKEN_IDENTIFIER, mapName, line, 0);
    AST *node = newASTNode(AST_TYPE_IDENTIFIER, tok);
    freeToken(tok);
    setTypeAST(node, TYPE_MAP);
    if (valueNode) setRight(node, valueNode);
    return node;
}

/* A map's type node from its name ("Map[Text, Int]"), or NULL. */
AST *aetherBuildMapTypeNodeFromName(const char *name, size_t len, int line, VarType *outType) {
    char *full = (char *)malloc(len + 1);
    if (!full) return NULL;
    memcpy(full, name, len);
    full[len] = '\0';
    char *valueName = aetherMapValueTypeName(full);
    if (!valueName) { free(full); return NULL; }
    VarType vvt = TYPE_UNKNOWN;
    AST *valueNode = buildTypeNodeFromName(valueName, strlen(valueName), line, &vvt);
    free(valueName);
    if (!valueNode) { free(full); return NULL; }
    AST *node = aetherBuildMapTypeNode(full, valueNode, line);
    free(full);
    if (outType) *outType = TYPE_MAP;
    return node;
}

/* The value-type code (an engine VarType) a map literal passes to
 * aether_map_of as its first argument. */
void aetherSetMapLiteralCode(AST *lit, VarType vt) {
    if (!lit || lit->child_count < 1 || !lit->children[0]) return;
    AST *code = lit->children[0];
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", (int)vt);
    if (code->token) {
        free(code->token->value);
        code->token->value = strdup(buf);
        code->token->length = strlen(buf);
    }
    code->i_val = (int)vt;
}

bool aetherIsMapLiteral(const AST *n) {
    return n && n->type == AST_PROCEDURE_CALL && !n->left && n->token && n->token->value &&
           strcmp(n->token->value, "aether_map_of") == 0 && n->child_count >= 1;
}

bool aetherIsMapGet(const AST *n) {
    return n && n->type == AST_PROCEDURE_CALL && !n->left && n->token && n->token->value &&
           strcmp(n->token->value, "aether_map_get") == 0 && n->child_count >= 2;
}

static bool aetherIsMapCallNamed(const AST *n, const char *name) {
    return n && n->type == AST_PROCEDURE_CALL && !n->left && n->token && n->token->value &&
           strcmp(n->token->value, name) == 0;
}

/* A composite literal (`[a, b]`, `[]`, `new P { x: 1 }`) is built by a
 * declaration's initializer, not by a builtin's argument: bind it to a temp
 * hoisted ahead of the statement and pass the temp. `typeName` is the type
 * the map stores (NULL: infer it from the literal). */
AST *aetherMapHoistComposite(AetherParser *p, AST *value, const char *typeName, int line) {
    if (!p || !value || p->forwardScan) return value;
    bool composite = (value->type == AST_NEW && value->extra) || value->type == AST_ARRAY_LITERAL;
    if (!composite) return value;
    char *tn = typeName ? strdup(typeName) : inferLetTypeName(p, value);
    if (!tn) return value;
    static PSCAL_THREAD_LOCAL int litSerial = 0;
    char name[48];
    snprintf(name, sizeof(name), "__aether_mlit_%d", ++litSerial);
    AST *decl = buildTypedLetDecl(name, tn, value, line);
    if (!decl) { free(tn); return NULL; }
    if (p->bindings) bindingTableSet(p->bindings, name, tn);
    VarType vt = decl->var_type;
    AST *hoist = newASTNode(AST_COMPOUND, NULL);
    hoist->i_val = 1;
    addChild(hoist, decl);
    AST *ref = buildVarRef(name, vt, line);
    aetherEmitLiteralUnalias(p, hoist, ref, decl->left,
                             aetherTypeNameIsArray(tn) ? aetherTypeNameRank(tn) : -1, line);
    free(tn);
    pushPendingObjLit(p, hoist);
    return ref;
}

/* A map read used as a record receiver (`m[k].x`, `m[k].area()`): the
 * backend types a field access only through a variable, so the read is bound
 * to a temp hoisted ahead of the statement (records are pointers, so the temp
 * is the stored record itself). */
AST *aetherMapHoistRead(AetherParser *p, AST *get, int line) {
    if (!p || !aetherIsMapGet(get) || p->forwardScan) return get;
    char *tn = inferLetTypeName(p, get);
    if (!tn) return get;
    static PSCAL_THREAD_LOCAL int readSerial = 0;
    char name[48];
    snprintf(name, sizeof(name), "%s%d",
             aetherReadsImportedMap(p, get) ? AETHER_IMPORTED_MAP_TEMP : "__aether_mr_", ++readSerial);
    AST *decl = buildTypedLetDecl(name, tn, get, line);
    if (!decl) { free(tn); return NULL; }
    if (p->bindings) bindingTableSet(p->bindings, name, tn);
    VarType vt = decl->var_type;
    free(tn);
    AST *hoist = newASTNode(AST_COMPOUND, NULL);
    hoist->i_val = 1;
    addChild(hoist, decl);
    pushPendingObjLit(p, hoist);
    return buildVarRef(name, vt, line);
}

/* Every `<map read>.field` in a just-parsed postfix chain that is not a
 * store target. */
AST *aetherMapHoistFieldReceivers(AetherParser *p, AST *node) {
    if (!node || astNoRoomFor(node)) return node;
    if (node->type == AST_FIELD_ACCESS || node->type == AST_ARRAY_ACCESS) {
        AST *l = aetherMapHoistFieldReceivers(p, node->left);
        if (node->type == AST_FIELD_ACCESS && aetherIsMapGet(l)) {
            int line = node->token ? node->token->line : 0;
            l = aetherMapHoistRead(p, l, line);
        }
        if (l != node->left) {
            node->left = NULL;
            setLeft(node, l);
        }
        return node;
    }
    if (aetherIsMapGet(node) && node->child_count >= 1) {
        AST *b = aetherMapHoistFieldReceivers(p, node->children[0]);
        if (b != node->children[0]) {
            node->children[0] = b;
            if (b) b->parent = node;
        }
    }
    return node;
}

/* A record that a library call gives, used as a receiver: `get(m, k, d).x`,
 * `values(m)[0].x`. Bound to a temp like a map read; it was "Unknown field 'x'",
 * with no code or file. `f().x` on the program's own function is
 * aetherLiftCallResult's (D118). */
static bool aetherIsLibraryCall(const AST *n) {
    return n && n->type == AST_PROCEDURE_CALL && !n->left && n->token && n->token->value &&
           !aetherIsMapGet(n) && !aetherAstIsTopLevelUserFunction(n->token->value) &&
           (strncmp(n->token->value, "aether_", 7) == 0 || getVmBuiltinID(n->token->value) >= 0);
}

/* D118: the statement's call log (AetherParser.stmtCalls). */
void aetherNoteStmtCall(AetherParser *p, AST *call) {
    if (!p || !call || p->forwardScan) return;
    if (p->stmtCallCount == p->stmtCallCap) {
        int cap = p->stmtCallCap ? p->stmtCallCap * 2 : 16;
        AST **grown = (AST **)realloc(p->stmtCalls, sizeof(AST *) * (size_t)cap);
        if (!grown) return;
        p->stmtCalls = grown;
        p->stmtCallCap = cap;
    }
    p->stmtCalls[p->stmtCallCount++] = call;
}

static bool aetherSubtreeHas(const AST *root, const AST *n) {
    if (!root || astNoRoomFor(root)) return false;
    if (root == n) return true;
    if (aetherSubtreeHas(astOwnLeft(root), n) || aetherSubtreeHas(root->right, n) ||
        aetherSubtreeHas(root->extra, n))
        return true;
    for (int i = 0; i < root->child_count; i++)
        if (aetherSubtreeHas(root->children[i], n)) return true;
    return false;
}

/* Did no call of this statement outside `expr` finish before it? A call that
 * encloses `expr` finishes after it, so it is not in the log yet. */
bool aetherNoCallBefore(AetherParser *p, const AST *expr) {
    if (!p || !expr) return false;
    for (int i = p->stmtCallBase; i < p->stmtCallCount; i++)
        if (p->stmtCalls[i] && !aetherSubtreeHas(expr, p->stmtCalls[i])) return false;
    return true;
}

/* The log's calls inside `expr`, which a hoist moves ahead of the statement:
 * they still run in their turn, so a later hoist need not wait for them. */
void aetherForgetStmtCalls(AetherParser *p, const AST *expr) {
    for (int i = p->stmtCallBase; i < p->stmtCallCount; i++)
        if (p->stmtCalls[i] && aetherSubtreeHas(expr, p->stmtCalls[i])) p->stmtCalls[i] = NULL;
}

/* Is `name` (`R` or `geo.R`) a record type that a used module exports? Its
 * fields are in the table as "use:R.f" (aetherImportFieldSink). */
bool aetherIsImportedRecordName(AetherParser *p, const char *name) {
    if (!p || !p->fieldTypes || !name || !*name) return false;
    const char *bare = strrchr(name, '.') ? strrchr(name, '.') + 1 : name;
    char prefix[112];
    int pl = snprintf(prefix, sizeof(prefix), "use:%s.", bare);
    if (pl <= 0 || pl >= (int)sizeof(prefix)) return false;
    for (size_t i = 0; i < p->fieldTypes->count; i++) {
        const char *k = p->fieldTypes->items[i].name;
        if (k && strncmp(k, prefix, (size_t)pl) == 0) return true;
    }
    return false;
}

/* D118: `pair().0`, `make_pt(3).x`, `new C().make(5).n`: the tuple or record
 * that the program's own call gives, bound to a temp ahead of the statement as
 * a library call's is below, so it can be read like a variable. Only while no
 * other call of the statement ran before it. NULL when it is not bound (the
 * caller then reports as before). */
AST *aetherLiftCallResult(AetherParser *p, AST *call, int line) {
    if (!p || !call || p->forwardScan || !aetherHoistsSpliced(p) || call->type != AST_PROCEDURE_CALL ||
        aetherIsMapGet(call) || !aetherNoCallBefore(p, call))
        return NULL;
    char *tn = inferLetTypeName(p, call);
    if (!tn) tn = aetherInferSliceBaseTypeName(p, call);
    if (!tn) return NULL;
    VarType vt = TYPE_UNKNOWN;
    AST *typeNode = buildTypeNodeFromName(tn, strlen(tn), line, &vt);
    /* A used module's exported record, `modOrderedPair(50, 8).lo`: its type is
     * not declared here until the module loads, so it was FIELD-002, "bind it
     * first", though `let r = modOrderedPair(50, 8);` was typed (another
     * model's 1.2 probes, 2026-12-06). Its fields are known ("use:R.f"). */
    if (typeNode && vt == TYPE_UNKNOWN && aetherIsImportedRecordName(p, tn)) vt = TYPE_POINTER;
    if (!typeNode || (vt != TYPE_POINTER && vt != TYPE_RECORD)) {
        if (typeNode) freeAST(typeNode);
        free(tn);
        return NULL;
    }
    static PSCAL_THREAD_LOCAL int liftSerial = 0;
    char name[48];
    snprintf(name, sizeof(name), "__aether_cv_%d", ++liftSerial);
    aetherForgetStmtCalls(p, call);
    AST *decl = newASTNode(AST_VAR_DECL, NULL);
    addChild(decl, buildVarRef(name, vt, line));
    setLeft(decl, call);
    setRight(decl, typeNode);
    setTypeAST(decl, vt);
    aetherAstRegisterExplicitTypedDecl(decl);
    if (p->bindings) bindingTableSet(p->bindings, name, tn);
    free(tn);
    AST *hoist = newASTNode(AST_COMPOUND, NULL);
    hoist->i_val = 1;
    addChild(hoist, decl);
    pushPendingObjLit(p, hoist);
    return buildVarRef(name, vt, line);
}

/* `node`, if it is a record that a library call gives (or an element of a list
 * that any call gives), bound to a temp ahead of the statement; else `node`. */
AST *aetherBindCallRecord(AetherParser *p, AST *node, int line) {
    if (!p || !node || p->forwardScan || p->detachedText) return node;
    const AST *root = node;
    while (root && root->type == AST_ARRAY_ACCESS) root = root->left;
    bool bind = root == node ? aetherIsLibraryCall(root)
                             : root && root->type == AST_PROCEDURE_CALL && !aetherIsMapGet(root);
    if (!bind) return node;
    char *tn = aetherInferSliceBaseTypeName(p, node);
    if (!tn || aetherVarTypeForTypeName(tn) != TYPE_POINTER) {
        free(tn);
        return node;
    }
    static PSCAL_THREAD_LOCAL int callSerial = 0;
    char name[48];
    snprintf(name, sizeof(name), "__aether_cr_%d", ++callSerial);
    AST *decl = buildTypedLetDecl(name, tn, node, line);
    if (decl) {
        if (p->bindings) bindingTableSet(p->bindings, name, tn);
        AST *hoist = newASTNode(AST_COMPOUND, NULL);
        hoist->i_val = 1;
        addChild(hoist, decl);
        pushPendingObjLit(p, hoist);
        node = buildVarRef(name, TYPE_POINTER, line);
    }
    free(tn);
    return node;
}

AST *aetherHoistCallReceivers(AetherParser *p, AST *node) {
    if (!p || !node || p->forwardScan || p->detachedText || astNoRoomFor(node)) return node;
    if (node->type == AST_FIELD_ACCESS || node->type == AST_ARRAY_ACCESS) {
        AST *was = node->left;
        AST *l = aetherHoistCallReceivers(p, was);
        if (node->type == AST_FIELD_ACCESS) {
            node->left = NULL; /* the chain moves into the temp's declaration */
            l = aetherBindCallRecord(p, l, node->token ? node->token->line : 0);
            setLeft(node, l);
        } else if (l != was) {
            node->left = NULL;
            setLeft(node, l);
        }
        return node;
    }
    if (aetherIsMapGet(node) && node->child_count >= 1) {
        AST *b = aetherHoistCallReceivers(p, node->children[0]);
        if (b != node->children[0]) {
            node->children[0] = b;
            if (b) b->parent = node;
        }
    }
    return node;
}

bool aetherChainHasMapGet(const AST *lv) {
    while (lv) {
        if (aetherIsMapGet(lv)) return true;
        if (lv->type == AST_ARRAY_ACCESS || lv->type == AST_FIELD_ACCESS) lv = lv->left;
        else return false;
    }
    return false;
}

/* The source spelling of a map expression for the missing-key message:
 * `counts`, `self.counts`, `groups[...]`, else "m". */
static void aetherMapExprText(const AST *e, char *buf, size_t n) {
    if (!buf || n == 0) return;
    buf[0] = '\0';
    if (!e || astNoRoomFor(e)) { snprintf(buf, n, "m"); return; }
    if (e->type == AST_VARIABLE && e->token && e->token->value) {
        const char *v = e->token->value;
        snprintf(buf, n, "%s", (strcasecmp(v, "myself") == 0 || strcasecmp(v, "my") == 0) ? "self" : v);
        return;
    }
    if (e->type == AST_FIELD_ACCESS && e->token && e->token->value) {
        char left[96];
        aetherMapExprText(e->left, left, sizeof(left));
        snprintf(buf, n, "%s.%s", left, e->token->value);
        return;
    }
    if (e->type == AST_ARRAY_ACCESS || aetherIsMapGet(e)) {
        char left[96];
        aetherMapExprText(aetherIsMapGet(e) ? e->children[0] : e->left, left, sizeof(left));
        snprintf(buf, n, "%s[...]", left);
        return;
    }
    snprintf(buf, n, "m");
}

static AST *aetherBuildStringConst(const char *text, int line) {
    Token *tok = newToken(TOKEN_STRING_CONST, text ? text : "", line, 0);
    AST *node = newASTNode(AST_STRING, tok);
    freeToken(tok);
    node->i_val = (int)strlen(text ? text : "");
    setTypeAST(node, inferStringLiteralType(text ? text : "", strlen(text ? text : "")));
    return node;
}

static AST *aetherBuildCall(const char *name, int line) {
    Token *tok = newToken(TOKEN_IDENTIFIER, name, line, 0);
    AST *call = newASTNode(AST_PROCEDURE_CALL, tok);
    freeToken(tok);
    setTypeAST(call, TYPE_UNKNOWN);
    return call;
}

static AST *aetherBuildCallStmt(AST *call) {
    AST *stmt = newASTNode(AST_EXPR_STMT, call->token);
    setLeft(stmt, call);
    return stmt;
}

/* The map type name of `base`, or NULL. */
char *aetherMapTypeNameOfExpr(AetherParser *p, AST *base) {
    char *t = aetherCollectionTypeName(p, base);
    if (t && aetherTypeNameIsMap(t)) return t;
    free(t);
    return NULL;
}

/* The same without what only a `use`d module declares: the test of a chain
 * that reads a map only another file types (aetherReadsImportedMap). */
char *aetherLocalMapTypeNameOfExpr(AetherParser *p, AST *base) {
    char *t = aetherInferSliceBaseTypeName(p, base);
    if (t && aetherTypeNameIsMap(t)) return t;
    free(t);
    return NULL;
}

/* The source spelling of a key named by a variable or a field, `w` or
 * `e.key`; false for a literal or a computed key. */
static bool aetherMapKeyText(const AST *k, char *buf, size_t n) {
    if (!k || astNoRoomFor(k) || !k->token || !k->token->value) return false;
    if (k->type == AST_VARIABLE) {
        snprintf(buf, n, "%s", k->token->value);
        return strlen(k->token->value) < 48;
    }
    if (k->type == AST_FIELD_ACCESS) {
        char left[64];
        if (!aetherMapKeyText(k->left, left, sizeof(left))) return false;
        int w = snprintf(buf, n, "%s.%s", left, k->token->value);
        return w > 0 && (size_t)w < n && w < 64;
    }
    return false;
}

/* The same, or an element named by a name or a number, `parts[0]` (a model
 * tester's round 576: `totals[parts[0]] += ...` was told the key's value). */
static bool aetherMapKeyTextOrIndex(const AST *k, char *buf, size_t n) {
    if (aetherMapKeyText(k, buf, n)) return true;
    if (!k || k->type != AST_ARRAY_ACCESS || k->child_count != 1 || !k->children[0]) return false;
    const AST *ix = k->children[0];
    if ((ix->type != AST_VARIABLE && ix->type != AST_NUMBER) || !ix->token || !ix->token->value) return false;
    char left[64];
    if (!aetherMapKeyText(k->left, left, sizeof(left))) return false;
    int w = snprintf(buf, n, "%s[%s]", left, ix->token->value);
    return w > 0 && (size_t)w < n && w < 64;
}

/* `base[key]` on a map: aether_map_get(base, key, "<base>"). Takes ownership
 * of both. A non-Text key is TYPE-001. The name may carry, after a \x1f, the
 * repair the runtime prints for a missing key: with the key as written,
 * `get(counts, w, default)`, where the runtime knew only its value, "b", and
 * a hurried model would copy the "b" (a walk-ahead of a model tester's round
 * 564). */
AST *aetherBuildMapGet(AetherParser *p, AST *base, AST *key, const char *mapType, int line) {
    char text[300], keyText[64];
    aetherMapExprText(base, text, sizeof(text));
    if (aetherMapKeyTextOrIndex(key, keyText, sizeof(keyText)) && strlen(text) < 64) {
        char mapText[64];
        snprintf(mapText, sizeof(mapText), "%s", text);
        snprintf(text, sizeof(text), "%s\x1fuse has(%s, %s) or get(%s, %s, default).", mapText, mapText,
                 keyText, mapText, keyText);
    }
    AST *call = aetherBuildCall("aether_map_get", line);
    addChild(call, base);
    addChild(call, key);
    addChild(call, aetherBuildStringConst(text, line));
    char *valueName = aetherMapValueTypeName(mapType);
    setTypeAST(call, aetherVarTypeForTypeName(valueName));
    free(valueName);
    return call;
}

static bool aetherSimpleEqual(const AST *a, const AST *b) {
    if (!a || !b || a->type != b->type || !a->token || !b->token || !a->token->value ||
        !b->token->value)
        return false;
    if (a->type != AST_STRING && a->type != AST_VARIABLE && a->type != AST_NUMBER) return false;
    return strcmp(a->token->value, b->token->value) == 0;
}

/* Two lvalue chains that name the same place: variables, fields, simple
 * indexes and simple map keys. */
bool aetherChainEqual(const AST *a, const AST *b) {
    if (!a || astNoRoomFor(a) || !b) return false;
    if (aetherIsMapGet(a) || aetherIsMapGet(b)) {
        return aetherIsMapGet(a) && aetherIsMapGet(b) &&
               aetherSimpleEqual(a->children[1], b->children[1]) &&
               aetherChainEqual(a->children[0], b->children[0]);
    }
    if (a->type != b->type) return false;
    switch (a->type) {
        case AST_VARIABLE:
            return aetherSimpleEqual(a, b);
        case AST_FIELD_ACCESS:
            return a->token && b->token && a->token->value && b->token->value &&
                   strcmp(a->token->value, b->token->value) == 0 &&
                   aetherChainEqual(a->left, b->left);
        case AST_ARRAY_ACCESS:
            if (a->child_count != b->child_count) return false;
            for (int i = 0; i < a->child_count; i++)
                if (!aetherSimpleEqual(a->children[i], b->children[i])) return false;
            return aetherChainEqual(a->left, b->left);
        default:
            return false;
    }
}

static bool aetherIsSimpleOperand(const AST *e) {
    return e && (e->type == AST_NUMBER || e->type == AST_STRING || e->type == AST_BOOLEAN ||
                 e->type == AST_NIL ||
                 (e->type == AST_VARIABLE && e->token && e->token->value &&
                  strncmp(e->token->value, "__aether_", 9) != 0));
}

/* `let NAME: TYPE = init;` registered in the binding table. */
static AST *aetherMapTempDecl(AetherParser *p, const char *name, const char *typeName, AST *init,
                              int line) {
    AST *decl = buildTypedLetDecl(name, typeName, init, line);
    if (decl && p->bindings) bindingTableSet(p->bindings, name, typeName);
    return decl;
}

/* The deepest (closest to the root) map read in an lvalue chain, and the
 * slot that holds it. */
static AST *aetherDeepestMapGet(AST **slot, AST ***outSlot) {
    AST *found = NULL;
    AST **foundSlot = NULL;
    while (slot && *slot) {
        AST *cur = *slot;
        if (aetherIsMapGet(cur)) {
            found = cur;
            foundSlot = slot;
            slot = &cur->children[0];
        } else if (cur->type == AST_ARRAY_ACCESS || cur->type == AST_FIELD_ACCESS) {
            slot = &cur->left;
        } else {
            break;
        }
    }
    *outSlot = foundSlot;
    return found;
}

static void aetherReplaceSlot(AST **slot, AST *parent, AST *with) {
    *slot = with;
    if (with) with->parent = parent;
}

/* Bracket `inner` (a statement over `__aether_mt_N`, built by buildInner from
 * the chain with the map read replaced by the temp) with take/put on the map
 * read `g`. Takes ownership of `g`. */
typedef AST *(*AetherMapInnerFn)(AetherParser *p, AST *tempRef, void *ctx);

static AST *aetherMapTakePut(AetherParser *p, AST *g, AetherMapInnerFn buildInner, void *ctx,
                             AST *outer, int line) {
    AST *base = g->children[0];
    AST *key = g->children[1];
    AST *nameLit = g->child_count >= 3 ? g->children[2] : NULL;
    if (!aetherIsLValueChain(base)) {
        reportAetherAstErrorWithCode(line, "TYPE-001",
                                     "only a map held in a variable, field or element can be "
                                     "written; this map is the result of an expression.",
                                     "bind it first: `let m2 = <expr>; m2[k] = v;`.");
        p->hadError = true;
        return NULL;
    }
    char *mapType = aetherMapTypeNameOfExpr(p, base);
    char *valueType = aetherMapValueTypeName(mapType);
    free(mapType);
    if (!valueType) {
        reportAetherAstErrorWithCode(line, "TYPE-001",
                                     "cannot name the type of this map to write into it.",
                                     "declare the map with its type: `let m: Map[Text, T] = {};`.");
        p->hadError = true;
        return NULL;
    }
    static PSCAL_THREAD_LOCAL int takeSerial = 0;
    int serial = ++takeSerial;
    /* A computed key is evaluated once, before the take. */
    if (!aetherIsSimpleOperand(key)) {
        char kname[48];
        snprintf(kname, sizeof(kname), "__aether_mk_%d", serial);
        g->children[1] = NULL;
        addChild(outer, aetherMapTempDecl(p, kname, "Text", key, line));
        key = buildVarRef(kname, TYPE_UNICODE_STRING, line);
        g->children[1] = key;
        key->parent = g;
    }
    char tname[48];
    snprintf(tname, sizeof(tname), "__aether_mt_%d", serial);
    VarType tvt = aetherVarTypeForTypeName(valueType);
    /* A record is shared, not copied: `m[k].f = v` writes it where it is, and the
     * caller of a function that does so sees the change. Taken out, `m[k].xs +=
     * [total(m)]` met a nil record. */
    if (tvt == TYPE_POINTER) {
        AST *rdecl = aetherMapTempDecl(p, tname, valueType, g, line);
        free(valueType);
        if (!rdecl) return NULL;
        addChild(outer, rdecl);
        AST *write = buildInner(p, buildVarRef(tname, tvt, line), ctx);
        if (!write) return NULL;
        addChild(outer, write);
        return outer;
    }
    AST *tdecl = aetherMapTempDecl(p, tname, valueType, NULL, line);
    free(valueType);
    if (!tdecl) return NULL;
    addChild(outer, tdecl);

    AST *take = aetherBuildCall("aether_map_take", line);
    addChild(take, copyAST(base));
    addChild(take, copyAST(key));
    addChild(take, buildVarRef(tname, tvt, line));
    if (nameLit) addChild(take, copyAST(nameLit));
    setTypeAST(take, TYPE_VOID);
    addChild(outer, aetherBuildCallStmt(take));

    AST *inner = buildInner(p, buildVarRef(tname, tvt, line), ctx);
    if (!inner) return NULL;
    addChild(outer, inner);

    AST *put = aetherBuildCall("aether_map_put", line);
    addChild(put, copyAST(base));
    addChild(put, copyAST(key));
    addChild(put, buildVarRef(tname, tvt, line));
    setTypeAST(put, TYPE_VOID);
    addChild(outer, aetherBuildCallStmt(put));
    freeAST(g);
    return outer;
}

typedef struct {
    AST *assign;      /* the assignment, its map read replaced by the temp */
    AST **gSlot;      /* where the map read sat in assign's tree */
    AST *gParent;
    AST **lmSlot;     /* `m[k] = m[k] + ...`: the `+` chain's left end */
    AST *lmParent;
} AetherMapAssignCtx;

static AST *aetherMapInnerAssign(AetherParser *p, AST *tempRef, void *vctx) {
    AetherMapAssignCtx *c = (AetherMapAssignCtx *)vctx;
    aetherReplaceSlot(c->gSlot, c->gParent, tempRef);
    /* `X = X + ...`: the `+` chain starts from the rewritten target. */
    if (c->lmSlot) aetherReplaceSlot(c->lmSlot, c->lmParent, copyAST(c->assign->left));
    return aetherLowerAssignStatement(p, c->assign);
}

/* `counts[w] += 1` on a missing key: "use has(counts, w) or get(counts, w,
 * default)" left the model to build the statement; the read is told it,
 * `counts[w] = get(counts, w, 0) + 1;`. Only `+` and `-` with a name or a
 * literal on the right, into an Int, Real or Text. */
/* The right of `m[k] OP= value` as written on its line, when the line is that
 * one statement and its left is `<mapText>[<keyText>]`: a call or an element
 * on the right (`parse_int(parts[1])`) is quoted as the source has it. */
static bool aetherCompoundRhsFromLine(AetherParser *p, int line, const char *mapText, const char *keyText,
                                      const char *op, char *out, size_t n) {
    if (!p || line < 1 || n < 2) return false;
    const char *c = p->lexer.source;
    for (int l = 1; c && *c && l < line; c++)
        if (*c == '\n') l++;
    if (!c || !*c) return false;
    const char *le = c;
    while (*le && *le != '\n') le++;
    char want[200];
    int w = snprintf(want, sizeof(want), "%s[%s]%s=", mapText, keyText, op);
    if (w <= 0 || (size_t)w >= sizeof(want)) return false;
    /* The left as `want`, spaces aside: the statement opens its line. */
    for (const char *q = want; *q; q++) {
        while (c < le && (*c == ' ' || *c == '\t')) c++;
        if (c >= le || *c != *q) return false;
        c++;
    }
    while (c < le && (*c == ' ' || *c == '\t')) c++;
    /* The right, to the statement's `;`, the line's end or a `//`. */
    const char *r = c, *re = c;
    int depth = 0;
    for (; c < le; c++) {
        if (*c == '"') {
            for (c++; c < le && *c != '"'; c++)
                if (*c == '\\' && c + 1 < le) c++;
            if (c >= le) return false;
            re = c + 1;
            continue;
        }
        if (*c == '/' && c + 1 < le && c[1] == '/') break;
        if (*c == ';') {
            const char *t = c + 1;
            while (t < le && (*t == ' ' || *t == '\t')) t++;
            if (t < le && !(*t == '/' && t + 1 < le && t[1] == '/')) return false; /* another statement */
            break;
        }
        if (*c == '(' || *c == '[') depth++;
        else if (*c == ')' || *c == ']') { if (--depth < 0) return false; }
        else if (*c == '{' || *c == '}' || *c == '\x1f') return false;
        if (*c != ' ' && *c != '\t') re = c + 1;
    }
    size_t rl = (size_t)(re - r);
    if (depth != 0 || rl == 0 || rl > 60 || rl >= n) return false;
    memcpy(out, r, rl);
    out[rl] = '\0';
    return true;
}

/* `qty[item] += q`, then `revenue[item] += q * p` and `count[item] += 1` on the
 * next lines: the run stops at the first, and a model mended one a run (a
 * model tester's Ruby series, round 1229's program walked ahead). The next
 * lines of the block that read a map's key the same way are told with it. */
static void aetherNextCompoundMapLines(AetherParser *p, int line, char *out, size_t n) {
    out[0] = '\0';
    const char *src = p ? p->lexer.source : NULL;
    if (!src || line < 1 || n < 64) return;
    const char *c = src;
    for (int l = 1; *c && l <= line; c++)
        if (*c == '\n') l++;
    int lines[4], found = 0;
    char stmt[4][240];
    for (int l = line + 1; *c && l <= line + 8 && found < 4; l++) {
        const char *ls = c, *le = c;
        while (*le && *le != '\n') le++;
        c = *le ? le + 1 : le;
        while (ls < le && (*ls == ' ' || *ls == '\t')) ls++;
        if (ls < le && *ls == '}') break;
        const char *n0 = ls, *q = ls;
        if (!(q < le && (isalpha((unsigned char)*q) || *q == '_'))) continue;
        while (q < le && (isalnum((unsigned char)*q) || *q == '_')) q++;
        size_t nl = (size_t)(q - n0);
        if (q >= le || *q != '[' || nl >= 48) continue;
        const char *k0 = q + 1;
        int depth = 1;
        for (q++; q < le && depth > 0; q++) {
            if (*q == '"') {
                for (q++; q < le && *q != '"'; q++)
                    if (*q == '\\' && q + 1 < le) q++;
                continue;
            }
            if (*q == '[') depth++;
            else if (*q == ']') depth--;
        }
        if (depth != 0) continue;
        const char *k1 = q - 1;
        while (q < le && *q == ' ') q++;
        if (q + 1 >= le || (*q != '+' && *q != '-') || q[1] != '=') continue;
        char op = *q;
        q += 2;
        while (q < le && *q == ' ') q++;
        const char *r0 = q, *r1 = q;
        bool bad = false;
        for (; q < le; q++) {
            if (*q == '"') {
                for (q++; q < le && *q != '"'; q++)
                    if (*q == '\\' && q + 1 < le) q++;
                r1 = q + 1;
                continue;
            }
            if (*q == '/' && q + 1 < le && q[1] == '/') break;
            if (*q == ';') {
                const char *t = q + 1;
                while (t < le && (*t == ' ' || *t == '\t' || *t == '\r')) t++;
                if (t < le && !(*t == '/' && t + 1 < le && t[1] == '/')) bad = true;
                break;
            }
            if (*q == '{' || *q == '}') bad = true;
            if (*q != ' ' && *q != '\t' && *q != '\r') r1 = q + 1;
        }
        if (bad || r1 == r0 || r1 - r0 > 60 || k1 - k0 > 40 || k1 <= k0) continue;
        /* a key the block set or tested first, `if !has(m, k) { m[k] = 0; }`, is not told */
        {
            const char *w0 = src;
            for (int wl = 1; *w0 && wl < line - 10; w0++)
                if (*w0 == '\n') wl++;
            char hs[120], as[120];
            snprintf(hs, sizeof(hs), "has(%.*s, %.*s)", (int)nl, n0, (int)(k1 - k0), k0);
            snprintf(as, sizeof(as), "%.*s[%.*s] =", (int)nl, n0, (int)(k1 - k0), k0);
            bool known = false;
            for (const char *s = strstr(w0, hs); s && s < ls; s = strstr(s + 1, hs)) known = true;
            for (const char *s = strstr(w0, as); s && s < ls; s = strstr(s + 1, as)) known = true;
            if (known) continue;
        }
        /* the map's value type, from `NAME: Map[K, V]` */
        char decl[64];
        snprintf(decl, sizeof(decl), "%.*s: Map[", (int)nl, n0);
        const char *d = NULL;
        for (const char *s = strstr(src, decl); s; s = strstr(s + 1, decl))
            if (s == src || !(isalnum((unsigned char)s[-1]) || s[-1] == '_')) { d = s; break; }
        if (!d) continue;
        d += strlen(decl);
        int dd = 0;
        while (*d && !(dd == 0 && *d == ',') && *d != '\n') {
            if (*d == '[') dd++;
            else if (*d == ']') dd--;
            d++;
        }
        if (*d != ',') continue;
        d++;
        while (*d == ' ') d++;
        const char *zero = !strncmp(d, "Int]", 4) ? "0" : !strncmp(d, "Real]", 5) ? "0.0"
                         : (!strncmp(d, "Text]", 5) && op == '+') ? "\"\"" : NULL;
        if (!zero) continue;
        snprintf(stmt[found], sizeof(stmt[found]), "`%.*s[%.*s] = get(%.*s, %.*s, %s) %c %.*s;`", (int)nl, n0,
                 (int)(k1 - k0), k0, (int)nl, n0, (int)(k1 - k0), k0, zero, op, (int)(r1 - r0), r0);
        lines[found++] = l;
    }
    if (!found) return;
    char where[64] = "", what[1000] = "";
    for (int k = 0; k < found; k++) {
        char w[24];
        snprintf(w, sizeof(w), "%s%d", k == 0 ? "" : (k == found - 1 ? " and " : ", "), lines[k]);
        strncat(where, w, sizeof(where) - strlen(where) - 1);
        strncat(what, k == 0 ? "" : (k == found - 1 ? " and " : ", "), sizeof(what) - strlen(what) - 1);
        strncat(what, stmt[k], sizeof(what) - strlen(what) - 1);
    }
    snprintf(out, n, " %s %s read%s the key first too: %s.", found == 1 ? "Line" : "Lines", where,
             found == 1 ? "s" : "", what);
}

static void aetherNoteCompoundMapRead(AetherParser *p, AST *g, TokenType op, const AST *rhs, int line) {
    if (!aetherIsMapGet(g) || g->child_count < 3 || !g->children[2] || !g->children[2]->token ||
        (op != TOKEN_PLUS && op != TOKEN_MINUS) || !rhs)
        return;
    char mapText[96], keyText[64], rhsText[64];
    aetherMapExprText(g->children[0], mapText, sizeof(mapText));
    /* "m" is also the text of a map it cannot write out; a map named `m`
     * was told only `has(m, k)` for `m[k] += v` (a C++ walk ahead of round
     * 630). */
    if (strcmp(mapText, "m") == 0 && !(g->children[0] && g->children[0]->type == AST_VARIABLE)) return;
    if (!aetherMapKeyTextOrIndex(g->children[1], keyText, sizeof(keyText))) {
        /* `m["a"] += 2`: a short text key as written (the same walk). */
        const AST *kk = g->children[1];
        if (!(kk && kk->type == AST_STRING && kk->token && kk->token->value && strlen(kk->token->value) < 40 &&
              !strpbrk(kk->token->value, "\"\\\n\x1f")))
            return;
        snprintf(keyText, sizeof(keyText), "\"%s\"", kk->token->value);
    }
    if ((rhs->type == AST_NUMBER || rhs->type == AST_VARIABLE) && rhs->token && rhs->token->value)
        snprintf(rhsText, sizeof(rhsText), "%s", rhs->token->value);
    else if (rhs->type == AST_STRING && rhs->token && rhs->token->value && !strpbrk(rhs->token->value, "\"\\\n") && strlen(rhs->token->value) < 40)
        snprintf(rhsText, sizeof(rhsText), "\"%s\"", rhs->token->value);
    else if (!aetherCompoundRhsFromLine(p, line, mapText, keyText, op == TOKEN_PLUS ? "+" : "-", rhsText,
                                        sizeof(rhsText)))
        return;
    char *mapType = aetherMapTypeNameOfExpr(p, g->children[0]);
    char *valueType = aetherMapValueTypeName(mapType);
    free(mapType);
    const char *zero = !valueType ? NULL : strcmp(valueType, "Int") == 0 ? "0"
                     : strcmp(valueType, "Real") == 0 ? "0.0"
                     : (strcmp(valueType, "Text") == 0 && op == TOKEN_PLUS) ? "\"\"" : NULL;
    free(valueType);
    if (!zero) return;
    const char *o = op == TOKEN_PLUS ? "+" : "-";
    char text[1400], more[1100];
    aetherNextCompoundMapLines(p, line, more, sizeof(more));
    int w = snprintf(text, sizeof(text),
                     "%s\x1f`%s[%s] %s= %s` reads the key first: write `%s[%s] = get(%s, %s, %s) %s %s;`.%s",
                     mapText, mapText, keyText, o, rhsText, mapText, keyText, mapText, keyText, zero, o, rhsText,
                     more);
    if (w < 0 || (size_t)w >= sizeof(text)) return;
    Token *t = g->children[2]->token;
    free(t->value);
    t->value = strdup(text);
    t->length = strlen(text);
    g->children[2]->i_val = (int)t->length;
}

/* `m[k] = v`, `m[k] += v`, `m[k][i] = v`, `m[a][b] = v`, `m[k].f = v`. */
AST *aetherLowerMapStore(AetherParser *p, AST *assign) {
    int line = assign->token ? assign->token->line : 0;
    TokenType op = assign->token ? assign->token->type : TOKEN_ASSIGN;
    /* A compound store into the stored value (`m[k].f += 1`, `m[k][i] += 1`)
     * stays compound: the write after the take is an ordinary one. */
    if (op != TOKEN_ASSIGN && !aetherIsMapGet(assign->left)) op = TOKEN_ASSIGN;
    /* `m[k].by[q] += v`: the record is taken first, and the write to its own map
     * is then an ordinary one. */
    if (op != TOKEN_ASSIGN) {
        AST **deepSlot = NULL;
        AST *deep = aetherDeepestMapGet(&assign->left, &deepSlot);
        if (deep && deep != assign->left && deep->parent && deep->parent->type == AST_FIELD_ACCESS)
            op = TOKEN_ASSIGN;
    }
    if (op != TOKEN_ASSIGN) {
        /* `x OP= v` -> `x = x OP v`. */
        Token *opTok = newToken(op, assign->token->value ? assign->token->value : "+", line, 0);
        AST *bin = newASTNode(AST_BINARY_OP, opTok);
        freeToken(opTok);
        setLeft(bin, copyAST(assign->left));
        aetherNoteCompoundMapRead(p, bin->left, op, assign->right, line);
        setRight(bin, assign->right);
        setTypeAST(bin, assign->left->var_type);
        assign->right = NULL;
        setRight(assign, bin);
        assign->token->type = TOKEN_ASSIGN;
        free(assign->token->value);
        assign->token->value = strdup("=");
    }
    AST **gSlot = NULL;
    AST *g = aetherDeepestMapGet(&assign->left, &gSlot);
    if (!g) return assign;
    AST *gParent = (gSlot == &assign->left) ? assign : g->parent;
    AST *rhs = assign->right;

    AetherMapAssignCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.assign = assign;
    ctx.gSlot = gSlot;
    ctx.gParent = gParent;

    if (rhs && rhs->type == AST_BINARY_OP && rhs->token && rhs->token->type == TOKEN_PLUS) {
        AST *lm = rhs;
        while (lm->left && lm->left->type == AST_BINARY_OP && lm->left->token &&
               lm->left->token->type == TOKEN_PLUS)
            lm = lm->left;
        /* The type of `m[k].f` is the record field's; unknown, `m[k].f = m[k].f + [v]`
         * was not an append, and its value fell to the Int default. */
        char *tt = (g == assign->left) ? NULL : aetherInferSliceBaseTypeName(p, assign->left);
        if (!tt && g != assign->left) tt = inferLetTypeName(p, assign->left);
        bool arrayTarget = (g == assign->left) ? g->var_type == TYPE_ARRAY
                                               : aetherTypeNameIsArray(tt);
        free(tt);
        if (arrayTarget && aetherChainEqual(lm->left, assign->left)) {
            /* `m[k] = m[k] + [v]`: append to the taken value in place. */
            AST *dup = lm->left;
            lm->left = NULL;
            freeAST(dup);
            ctx.lmSlot = &lm->left;
            ctx.lmParent = lm;
        }
    }
    if (g == assign->left && !ctx.lmSlot) {
        /* A plain store: aether_map_set(base, key, value). */
        AST *base = g->children[0];
        if (!aetherIsLValueChain(base)) {
            reportAetherAstErrorWithCode(line, "TYPE-001",
                                         "only a map held in a variable, field or element can "
                                         "be written; this map is the result of an expression.",
                                         "bind it first: `let m2 = <expr>; m2[k] = v;`.");
            p->hadError = true;
            freeAST(assign);
            return NULL;
        }
        AST *set = aetherBuildCall("aether_map_set", line);
        g->children[0] = NULL;
        addChild(set, base);
        addChild(set, g->children[1]);
        g->children[1] = NULL;
        assign->right = NULL;
        AST *before = NULL;
        {
            char *mt = aetherMapTypeNameOfExpr(p, base);
            char *vt = aetherMapValueTypeName(mt);
            if (vt && aetherTypeNameIsArray(vt) && rhs && rhs->type == AST_BINARY_OP && rhs->token &&
                rhs->token->type == TOKEN_PLUS) {
                /* `m[k] = xs + [v]`: an array `+` is built only as the whole value
                 * of an assignment, so it is the temp's. */
                static PSCAL_THREAD_LOCAL int setSerial = 0;
                char sname[48];
                snprintf(sname, sizeof(sname), "__aether_ms_%d", ++setSerial);
                AST *sdecl = aetherMapTempDecl(p, sname, vt, NULL, line);
                VarType svt = aetherVarTypeForTypeName(vt);
                AST *fill = newASTNode(AST_ASSIGN, newToken(TOKEN_ASSIGN, "=", line, 0));
                setLeft(fill, buildVarRef(sname, svt, line));
                setRight(fill, rhs);
                setTypeAST(fill, svt);
                AST *lowered = sdecl ? aetherLowerAssignStatement(p, fill) : NULL;
                if (!lowered) {
                    free(mt);
                    free(vt);
                    freeAST(set);
                    freeAST(assign);
                    return NULL;
                }
                before = newASTNode(AST_COMPOUND, NULL);
                before->i_val = 1;
                addChild(before, sdecl);
                addChild(before, lowered);
                addChild(set, buildVarRef(sname, svt, line));
            } else {
                addChild(set, aetherMapHoistComposite(p, rhs, vt, line));
            }
            free(mt);
            free(vt);
        }
        setTypeAST(set, TYPE_VOID);
        freeAST(assign); /* frees g too */
        if (before) {
            addChild(before, aetherBuildCallStmt(set));
            return before;
        }
        return aetherBuildCallStmt(set);
    }
    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1; /* splice into the surrounding block */
    /* A write into the stored value. A computed right side (it may read the
     * map) is evaluated before the take. */
    if (!ctx.lmSlot && rhs && !aetherIsSimpleOperand(rhs)) {
        char *rtype = aetherInferSliceBaseTypeName(p, assign->left);
        if (rtype && !aetherTypeNameIsArray(rtype)) {
            free(rtype);
            rtype = NULL;
        }
        if (!rtype) rtype = inferLetTypeName(p, rhs);
        if (!rtype) rtype = inferLetTypeName(p, assign->left);
        if (rtype) {
            static PSCAL_THREAD_LOCAL int valSerial = 0;
            char vname[48];
            snprintf(vname, sizeof(vname), "__aether_mv_%d", ++valSerial);
            assign->right = NULL;
            /* `m[k].f = xs + [v]`: an array `+` is built only as the whole value
             * of an assignment. */
            bool arrayPlus = aetherTypeNameIsArray(rtype) && rhs->type == AST_BINARY_OP && rhs->token &&
                             rhs->token->type == TOKEN_PLUS;
            AST *vdecl = aetherMapTempDecl(p, vname, rtype, arrayPlus ? NULL : rhs, line);
            VarType vvt = aetherVarTypeForTypeName(rtype);
            free(rtype);
            if (!vdecl) { freeAST(outer); return NULL; }
            addChild(outer, vdecl);
            if (arrayPlus) {
                Token *setTok = newToken(TOKEN_ASSIGN, "=", line, 0);
                AST *fill = newASTNode(AST_ASSIGN, setTok);
                freeToken(setTok);
                setLeft(fill, buildVarRef(vname, vvt, line));
                setRight(fill, rhs);
                setTypeAST(fill, vvt);
                AST *lowered = aetherLowerAssignStatement(p, fill);
                if (!lowered) { freeAST(outer); return NULL; }
                addChild(outer, lowered);
            }
            setRight(assign, buildVarRef(vname, vvt, line));
        }
    }
    *gSlot = NULL;
    AST *r = aetherMapTakePut(p, g, aetherMapInnerAssign, &ctx, outer, line);
    if (!r) { freeAST(outer); return NULL; }
    return r;
}

typedef struct {
    AST *call;   /* the mutating call, its map read replaced by the temp */
    AST **gSlot;
    AST *gParent;
} AetherMapCallCtx;

static AST *aetherMapInnerCall(AetherParser *p, AST *tempRef, void *vctx) {
    (void)p;
    AetherMapCallCtx *c = (AetherMapCallCtx *)vctx;
    aetherReplaceSlot(c->gSlot, c->gParent, tempRef);
    return aetherLowerMapMutatorStmt(p, c->call);
}

/* A statement call that writes its first argument (`remove(m, k)`) where the
 * argument is reached through a map read (`remove(m["a"], k)`). */
AST *aetherLowerMapMutatorStmt(AetherParser *p, AST *call) {
    if (!call || call->child_count < 1) return call;
    AST **gSlot = NULL;
    AST *g = aetherDeepestMapGet(&call->children[0], &gSlot);
    if (!g) {
        AST *stmt = newASTNode(AST_EXPR_STMT, call->token);
        setLeft(stmt, call);
        return stmt;
    }
    int line = call->token ? call->token->line : 0;
    AetherMapCallCtx ctx;
    ctx.call = call;
    ctx.gSlot = gSlot;
    ctx.gParent = (gSlot == &call->children[0]) ? call : g->parent;
    *gSlot = NULL;
    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1;
    AST *r = aetherMapTakePut(p, g, aetherMapInnerCall, &ctx, outer, line);
    if (!r) { freeAST(outer); return NULL; }
    return r;
}

bool aetherIsMapMutatorCall(const AST *e) {
    return aetherIsMapCallNamed(e, "aether_map_remove") && e->child_count >= 1 &&
           aetherChainHasMapGet(e->children[0]);
}

/* ------------------------------------------------------------------ */
/* try_parse_int / try_parse_real (D59)                                */
/* ------------------------------------------------------------------ */

/* Checked parsing returns a narrow tuple, `(value, ok)`, and tuples exist only
 * as the return type of a declared fn (D53). So the two helpers are declared
 * fns: one line of Aether each, over four hidden pure builtins, parsed from
 * their own text into the program's declarations when the source calls them
 * and does not define them itself (parseAetherAst). The user's source is never
 * edited, so no line moves and script-mode programs are unaffected. */
static const struct {
    const char *name;
    const char *decl;
} kAetherPreludeFns[] = {
    { "try_parse_int",
      "@pure\nfn try_parse_int(t: Text) -> (Int, Bool) { ret (aetherparseintvalue(t), "
      "aetherparseintok(t)); }" },
    { "try_parse_real",
      "@pure\nfn try_parse_real(t: Text) -> (Real, Bool) { ret (aetherparserealvalue(t), "
      "aetherparserealok(t)); }" },
    /* Checked I/O (D73): effectful, so a call needs `fx` like read_file
     * (aetherStdlibPreludeIsEffectful). One read; the ok flag is per thread. */
    { "try_read_file",
      "fn try_read_file(path: Text) -> (Text, Bool) { let t: Text = \"\"; let ok: Bool = false; "
      "fx { t = aether_try_read_file_text(path); ok = aether_last_io_ok(); } ret (t, ok); }" },
    { "try_read_lines",
      "fn try_read_lines(path: Text) -> (Text[], Bool) { let t: Text[] = []; let ok: Bool = false; "
      "fx { t = aether_try_read_lines_list(path); ok = aether_last_io_ok(); } ret (t, ok); }" },
    { "try_toon_parse_file",
      "fn try_toon_parse_file(path: Text) -> (ToonDoc, Bool) { let d: ToonDoc; let ok: Bool = false; "
      "fx { d = aether_try_toon_read_file(path); ok = aether_last_io_ok(); } ret (d, ok); }" },
    /* Checked SQL (1.0-beta4): sqlite_exec / sqlite_prepare stop the program
     * on a SQL error; these report it instead, and sqlite_errmsg(db) then
     * reads SQLite's message. Effectful, like the sqlite_* builtins. */
    { "try_sqlite_exec",
      "fn try_sqlite_exec(db: Int, sql: Text) -> (Int, Bool) { let rc: Int = 0; "
      "fx { rc = aether_try_sqlite_exec(db, sql); } ret (rc, rc == 0); }" },
    { "try_sqlite_prepare",
      "fn try_sqlite_prepare(db: Int, sql: Text) -> (Int, Bool) { let st: Int = -1; "
      "fx { st = aether_try_sqlite_prepare(db, sql); } ret (st, st >= 0); }" },
};

/* `name` is one of the checked functions above, in use or not. */
bool aetherStdlibIsPreludeFn(const char *name) {
    for (size_t i = 0; name && i < sizeof(kAetherPreludeFns) / sizeof(kAetherPreludeFns[0]); i++)
        if (strcmp(kAetherPreludeFns[i].name, name) == 0) return true;
    return false;
}

/* The prelude fns injected into this compile that perform effects (D73). */
static PSCAL_THREAD_LOCAL const char *g_preludeEffectful[16];
static PSCAL_THREAD_LOCAL int g_preludeEffectfulCount = 0;

bool aetherStdlibPreludeIsEffectful(const char *name) {
    if (!name) return false;
    for (int i = 0; i < g_preludeEffectfulCount; i++)
        if (strcmp(g_preludeEffectful[i], name) == 0) return true;
    return false;
}

/* Does `source` call `name(` (outside strings and comments), and does it
 * declare `fn name` itself? */
static void aetherScanPreludeUse(const char *source, const char *name, bool *called,
                                 bool *declared) {
    size_t nlen = strlen(name);
    const char *c = source;
    const char *prevWord = NULL;
    size_t prevLen = 0;
    *called = false;
    *declared = false;
    while (*c) {
        if (c[0] == '/' && c[1] == '/') {
            while (*c && *c != '\n') c++;
            continue;
        }
        if (c[0] == '/' && c[1] == '*') {
            c += 2;
            while (*c && !(c[0] == '*' && c[1] == '/')) c++;
            if (*c) c += 2;
            continue;
        }
        if (*c == '"' || *c == '\'') {
            char q = *c++;
            while (*c && *c != q) {
                if (*c == '\\' && c[1]) c++;
                c++;
            }
            if (*c) c++;
            continue;
        }
        if (isalpha((unsigned char)*c) || *c == '_') {
            const char *w = c;
            while (isalnum((unsigned char)*c) || *c == '_') c++;
            size_t wl = (size_t)(c - w);
            if (wl == nlen && strncmp(w, name, nlen) == 0) {
                bool afterFn = prevWord && prevLen == 2 && strncmp(prevWord, "fn", 2) == 0;
                const char *a = c;
                while (*a == ' ' || *a == '\t') a++;
                if (afterFn) *declared = true;
                else if (*a == '(') *called = true;
            }
            prevWord = w;
            prevLen = wl;
            continue;
        }
        if (!isspace((unsigned char)*c)) prevWord = NULL;
        c++;
    }
}

char *aetherStdlibPrelude(const char *source) {
    /* A module adds to what the program uses. */
    if (!reaFrontendIsParsingLibraryFile()) g_preludeEffectfulCount = 0;
    if (!source) return NULL;
    char prelude[2048];
    size_t used = 0;
    prelude[0] = '\0';
    for (size_t i = 0; i < sizeof(kAetherPreludeFns) / sizeof(kAetherPreludeFns[0]); i++) {
        bool called = false, declared = false;
        aetherScanPreludeUse(source, kAetherPreludeFns[i].name, &called, &declared);
        if (!called || declared) continue;
        /* A build without SQLite has no engine body for the checked SQL
         * fns: leave them undeclared, so the call is SCOPE-001 with the
         * "not built into this compiler" hint (aetherNameHintFor). */
        if (strncmp(kAetherPreludeFns[i].name, "try_sqlite_", 11) == 0 &&
            getVmBuiltinID("aether_try_sqlite_exec") < 0)
            continue;
        int n = snprintf(prelude + used, sizeof(prelude) - used, "%s\n", kAetherPreludeFns[i].decl);
        if (n < 0 || (size_t)n >= sizeof(prelude) - used) break;
        used += (size_t)n;
        if (strncmp(kAetherPreludeFns[i].name, "try_read_", 9) == 0 ||
            strncmp(kAetherPreludeFns[i].name, "try_sqlite_", 11) == 0 ||
            strcmp(kAetherPreludeFns[i].name, "try_toon_parse_file") == 0) {
            if (g_preludeEffectfulCount < 16 &&
                !aetherStdlibPreludeIsEffectful(kAetherPreludeFns[i].name))
                g_preludeEffectful[g_preludeEffectfulCount++] = kAetherPreludeFns[i].name;
        }
    }
    return used ? strdup(prelude) : NULL;
}
