/*
 * types.c -- the Aether type oracle and the typed pass (W7-24a). See types.h.
 *
 * The pass runs after reaPerformSemanticAnalysis, over the lowered AST the
 * compiler will build, so it sees every imported module and every lowering
 * (loops, tuple returns, the array un-alias prologue). It keeps its own scope
 * environment built from declaration type nodes -- the one place the AST's
 * types are trustworthy -- and asks nothing of rea's resolver.
 *
 * The core hosts no rules. With AETHER_DUMP_TYPES unset it does not run at all.
 */

#include "aether/types.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>

#include "common/name_index.h"
#include "core/globals.h"
#include "core/types.h"
#include "core/utils.h"
#include "aether/experiment.h"
#include "aether/parser.h"
#include "vm/vm_fx_policy.h"
#include "backend_ast/builtin.h"
#include "aether/semantic.h"

/* ------------------------------------------------------------------ */
/* Types                                                               */
/* ------------------------------------------------------------------ */

static AetherType mk(AetherTypeKind k) {
    AetherType t;
    memset(&t, 0, sizeof(t));
    t.kind = k;
    return t;
}

static AetherType mkNamed(AetherTypeKind k, const char *name) {
    AetherType t = mk(k);
    t.name = name;
    return t;
}

int aetherOracleIsInt(AetherType t) { return t.kind == AETHER_T_INT; }
int aetherOracleIsReal(AetherType t) { return t.kind == AETHER_T_REAL; }

static int isNumeric(AetherType t) { return t.kind == AETHER_T_INT || t.kind == AETHER_T_REAL; }

/* ------------------------------------------------------------------ */
/* Map types (D68): "Map[Text, T]" names, interned for the program     */
/* ------------------------------------------------------------------ */

static const char *internName(const char *n, size_t len) {
    static PSCAL_THREAD_LOCAL char **names = NULL;
    static PSCAL_THREAD_LOCAL int count = 0, cap = 0;
    for (int i = 0; i < count; i++)
        if (strlen(names[i]) == len && strncmp(names[i], n, len) == 0) return names[i];
    if (count == cap) {
        int ncap = cap ? cap * 2 : 16;
        char **g = (char **)realloc(names, (size_t)ncap * sizeof(char *));
        if (!g) return NULL;
        names = g;
        cap = ncap;
    }
    char *c = (char *)malloc(len + 1);
    if (!c) return NULL;
    memcpy(c, n, len);
    c[len] = '\0';
    names[count++] = c;
    return c;
}

static int isMapName(const char *n, size_t len) {
    return n && len > 5 && strncmp(n, "Map[", 4) == 0 && n[len - 1] == ']';
}

static AetherType scalarFromTypeName(const char *n, VarType fallback);

/* An Aether type from its spelling ("Int", "P[]", "Map[Text, Int[]]"). */
static AetherType typeFromAetherName(const char *n, size_t len) {
    if (!n || len == 0) return mk(AETHER_T_UNKNOWN);
    int rank = 0;
    while (len >= 2 && n[len - 2] == '[' && n[len - 1] == ']') {
        rank++;
        len -= 2;
    }
    AetherType base;
    if (isMapName(n, len)) {
        base = mkNamed(AETHER_T_MAP, internName(n, len));
    } else {
        char buf[128];
        if (len >= sizeof(buf)) return mk(AETHER_T_UNKNOWN);
        memcpy(buf, n, len);
        buf[len] = '\0';
        if (!strcmp(buf, "Int")) base = mk(AETHER_T_INT);
        else if (!strcmp(buf, "Real") || !strcmp(buf, "Float")) base = mk(AETHER_T_REAL);
        else if (!strcmp(buf, "Text") || !strcmp(buf, "String")) base = mk(AETHER_T_TEXT);
        else if (!strcmp(buf, "Bool")) base = mk(AETHER_T_BOOL);
        else if (!strcmp(buf, "MStream") || !strcmp(buf, "ToonDoc") || !strcmp(buf, "ToonNode"))
            base = mkNamed(AETHER_T_HANDLE, internName(buf, len));
        else base = mkNamed(AETHER_T_RECORD, internName(buf, len));
    }
    if (rank == 0) return base;
    AetherType t = mk(AETHER_T_ARRAY);
    t.rank = rank;
    t.elem = base.kind;
    t.name = base.name;
    return t;
}

/* The value type of a map type; UNKNOWN when the map's name is unknown. */
static AetherType mapValueType(AetherType m) {
    if (m.kind != AETHER_T_MAP || !m.name) return mk(AETHER_T_UNKNOWN);
    const char *n = m.name;
    size_t len = strlen(n);
    const char *end = n + len - 1;
    int depth = 0;
    const char *comma = NULL;
    for (const char *c = n + 4; c < end; c++) {
        if (*c == '[') depth++;
        else if (*c == ']') depth--;
        else if (*c == ',' && depth == 0) { comma = c; break; }
    }
    if (!comma) return mk(AETHER_T_UNKNOWN);
    const char *v = comma + 1;
    while (v < end && *v == ' ') v++;
    return typeFromAetherName(v, (size_t)(end - v));
}

/* D121: does a map type have Int keys ("Map[Int, T]")? */
static int mapHasIntKeys(AetherType m) {
    return m.kind == AETHER_T_MAP && m.name && !strncmp(m.name, "Map[Int,", 8);
}

static AetherType mapTypeOfKeyValue(int intKeys, AetherType v) {
    char vn[160];
    if (v.kind == AETHER_T_UNKNOWN || v.kind == AETHER_T_VOID || v.kind == AETHER_T_NIL)
        return mk(AETHER_T_MAP);
    if (v.kind == AETHER_T_CHAR) v.kind = AETHER_T_TEXT;
    aetherTypeFormat(v, vn, sizeof(vn));
    char full[200];
    snprintf(full, sizeof(full), "Map[%s, %s]", intKeys ? "Int" : "Text", vn);
    return mkNamed(AETHER_T_MAP, internName(full, strlen(full)));
}

static AetherType mapTypeOfValue(AetherType v) {
    return mapTypeOfKeyValue(0, v);
}

/* Does a map type (or an array of them) contain a record anywhere? Such a
 * map has no printed form. */
static int typeHoldsRecord(AetherType t, int depth) {
    if (depth > 8) return 0;
    if (t.kind == AETHER_T_RECORD) return 1;
    if (t.kind == AETHER_T_ARRAY) {
        if (t.elem == AETHER_T_RECORD) return 1;
        if (t.elem == AETHER_T_MAP) return typeHoldsRecord(mkNamed(AETHER_T_MAP, t.name), depth + 1);
        return 0;
    }
    if (t.kind == AETHER_T_MAP) return typeHoldsRecord(mapValueType(t), depth + 1);
    return 0;
}
static int isTextual(AetherType t) { return t.kind == AETHER_T_TEXT || t.kind == AETHER_T_CHAR; }

static AetherType fromVarType(VarType vt) {
    switch (vt) {
        case TYPE_INT64: case TYPE_INT32: case TYPE_INT16: case TYPE_INT8:
        case TYPE_UINT64: case TYPE_UINT32: case TYPE_UINT16: case TYPE_UINT8:
        case TYPE_WORD: case TYPE_BYTE:
            return mk(AETHER_T_INT);
        case TYPE_DOUBLE: case TYPE_FLOAT: case TYPE_LONG_DOUBLE:
            return mk(AETHER_T_REAL);
        case TYPE_STRING: case TYPE_UNICODE_STRING:
            return mk(AETHER_T_TEXT);
        case TYPE_CHAR: case TYPE_WIDECHAR:
            return mk(AETHER_T_CHAR);
        case TYPE_BOOLEAN:
            return mk(AETHER_T_BOOL);
        case TYPE_MEMORYSTREAM:
            return mkNamed(AETHER_T_HANDLE, "MStream");
        case TYPE_FILE:
            return mkNamed(AETHER_T_HANDLE, "File");
        case TYPE_VOID:
            return mk(AETHER_T_VOID);
        case TYPE_NIL:
            return mk(AETHER_T_NIL);
        case TYPE_ARRAY: {
            AetherType t = mk(AETHER_T_ARRAY);
            t.rank = 1;
            return t;
        }
        case TYPE_POINTER: case TYPE_RECORD:
            return mk(AETHER_T_RECORD);
        case TYPE_MAP:
            return mk(AETHER_T_MAP);
        default:
            return mk(AETHER_T_UNKNOWN);
    }
}

static AetherType scalarFromTypeName(const char *n, VarType fallback) {
    if (!n) return fromVarType(fallback);
    if (!strcasecmp(n, "int") || !strcasecmp(n, "integer") || !strcasecmp(n, "int64") ||
        !strcasecmp(n, "longint") || !strcasecmp(n, "byte") || !strcasecmp(n, "word"))
        return mk(AETHER_T_INT);
    if (!strcasecmp(n, "float") || !strcasecmp(n, "real") || !strcasecmp(n, "double"))
        return mk(AETHER_T_REAL);
    if (!strcasecmp(n, "str") || !strcasecmp(n, "string") || !strcasecmp(n, "text"))
        return mk(AETHER_T_TEXT);
    if (!strcasecmp(n, "bool") || !strcasecmp(n, "boolean")) return mk(AETHER_T_BOOL);
    if (!strcasecmp(n, "char")) return mk(AETHER_T_CHAR);
    if (!strcasecmp(n, "mstream")) return mkNamed(AETHER_T_HANDLE, "MStream");
    if (!strcasecmp(n, "file") || !strcasecmp(n, "text_file")) return mkNamed(AETHER_T_HANDLE, "File");
    if (fallback == TYPE_RECORD || fallback == TYPE_POINTER) return mkNamed(AETHER_T_RECORD, n);
    {
        AetherType t = fromVarType(fallback);
        if (t.kind == AETHER_T_UNKNOWN || t.kind == AETHER_T_RECORD) return mkNamed(AETHER_T_RECORD, n);
        return t;
    }
}

AetherType aetherTypeFromTypeNode(const AST *n, VarType fallback) {
    if (!n || astNoRoomFor(n)) return fromVarType(fallback);
    switch (n->type) {
        case AST_TYPE_IDENTIFIER:
            if (n->var_type == TYPE_MAP) {
                const char *tn = n->token ? n->token->value : NULL;
                return tn ? mkNamed(AETHER_T_MAP, internName(tn, strlen(tn))) : mk(AETHER_T_MAP);
            }
            return scalarFromTypeName(n->token ? n->token->value : NULL, n->var_type);
        case AST_TYPE_REFERENCE:
            if (n->token && n->token->value) {
                if (n->var_type == TYPE_RECORD || n->var_type == TYPE_POINTER ||
                    n->var_type == TYPE_UNKNOWN)
                    return mkNamed(AETHER_T_RECORD, n->token->value);
                return scalarFromTypeName(n->token->value, n->var_type);
            }
            return fromVarType(n->var_type);
        case AST_POINTER_TYPE:
            if (n->right) return aetherTypeFromTypeNode(n->right, TYPE_RECORD);
            return mk(AETHER_T_RECORD);
        case AST_ARRAY_TYPE: {
            const AST *e = n;
            int rank = 0;
            while (e && e->type == AST_ARRAY_TYPE) {
                rank++;
                e = e->right;
            }
            AetherType el = e ? aetherTypeFromTypeNode(e, e->var_type) : mk(AETHER_T_UNKNOWN);
            AetherType t = mk(AETHER_T_ARRAY);
            t.rank = rank;
            t.elem = el.kind;
            t.name = el.name;
            return t;
        }
        default:
            return fromVarType(fallback != TYPE_UNKNOWN ? fallback : n->var_type);
    }
}

static const char *kindName(AetherTypeKind k) {
    switch (k) {
        case AETHER_T_VOID: return "Void";
        case AETHER_T_INT: return "Int";
        case AETHER_T_REAL: return "Real";
        case AETHER_T_TEXT: return "Text";
        case AETHER_T_CHAR: return "Char";
        case AETHER_T_BOOL: return "Bool";
        case AETHER_T_NIL: return "nil";
        case AETHER_T_HANDLE: return "Handle";
        case AETHER_T_RECORD: return "Record";
        case AETHER_T_ARRAY: return "Array";
        case AETHER_T_MAP: return "Map";
        default: return "?";
    }
}

const char *aetherTypeFormat(AetherType t, char *buf, size_t n) {
    if (!buf || n == 0) return "";
    if (t.kind == AETHER_T_ARRAY) {
        const char *el = (t.elem == AETHER_T_RECORD || t.elem == AETHER_T_HANDLE ||
                          t.elem == AETHER_T_MAP) && t.name
                             ? t.name : kindName(t.elem);
        size_t used = (size_t)snprintf(buf, n, "%s", el);
        for (int i = 0; i < t.rank && used + 2 < n; i++) {
            buf[used++] = '[';
            buf[used++] = ']';
            buf[used] = '\0';
        }
        return buf;
    }
    if ((t.kind == AETHER_T_RECORD || t.kind == AETHER_T_HANDLE || t.kind == AETHER_T_MAP) &&
        t.name) {
        snprintf(buf, n, "%s", t.name);
        return buf;
    }
    snprintf(buf, n, "%s", kindName(t.kind));
    return buf;
}

/* Two map types agree when their value types do; an unnamed map (`{}`)
 * agrees with any. */
static AetherAgreement mapAgreement(const char *want, const char *have) {
    if (!want || !have) return AETHER_AGREE_COMPAT;
    if (strcmp(want, have) == 0) return AETHER_AGREE_EXACT;
    /* D121: Int keys and Text keys never agree */
    if ((strncmp(want, "Map[Int,", 8) == 0) != (strncmp(have, "Map[Int,", 8) == 0))
        return AETHER_AGREE_MISMATCH;
    AetherAgreement a = aetherTypeAgreement(mapValueType(mkNamed(AETHER_T_MAP, want)),
                                            mapValueType(mkNamed(AETHER_T_MAP, have)));
    if (a == AETHER_AGREE_NARROW) return AETHER_AGREE_MISMATCH;
    return a;
}

AetherAgreement aetherTypeAgreement(AetherType want, AetherType have) {
    if (have.kind == AETHER_T_UNKNOWN || want.kind == AETHER_T_UNKNOWN) return AETHER_AGREE_UNKNOWN;
    if (want.kind == have.kind) {
        if (want.kind == AETHER_T_MAP) return mapAgreement(want.name, have.name);
        if (want.kind == AETHER_T_RECORD) {
            if (!want.name || !have.name) return AETHER_AGREE_COMPAT;
            return strcasecmp(want.name, have.name) == 0 ? AETHER_AGREE_EXACT : AETHER_AGREE_MISMATCH;
        }
        if (want.kind == AETHER_T_ARRAY) {
            if (have.elem == AETHER_T_UNKNOWN || want.elem == AETHER_T_UNKNOWN)
                return AETHER_AGREE_COMPAT;
            if (want.rank != have.rank) return AETHER_AGREE_MISMATCH;
            if (want.elem == have.elem) {
                if (want.elem == AETHER_T_RECORD && want.name && have.name &&
                    strcasecmp(want.name, have.name) != 0)
                    return AETHER_AGREE_MISMATCH;
                if (want.elem == AETHER_T_MAP) return mapAgreement(want.name, have.name);
                return AETHER_AGREE_EXACT;
            }
            if ((want.elem == AETHER_T_TEXT && have.elem == AETHER_T_CHAR) ||
                (want.elem == AETHER_T_CHAR && have.elem == AETHER_T_TEXT) ||
                (want.elem == AETHER_T_INT && have.elem == AETHER_T_HANDLE) ||
                (want.elem == AETHER_T_HANDLE && have.elem == AETHER_T_INT))
                return AETHER_AGREE_COMPAT;
            if (want.elem == AETHER_T_REAL && have.elem == AETHER_T_INT) return AETHER_AGREE_WIDEN;
            return AETHER_AGREE_MISMATCH;
        }
        return AETHER_AGREE_EXACT;
    }
    if (want.kind == AETHER_T_REAL && have.kind == AETHER_T_INT) return AETHER_AGREE_WIDEN;
    if (want.kind == AETHER_T_INT && have.kind == AETHER_T_REAL) return AETHER_AGREE_NARROW;
    if (isTextual(want) && isTextual(have)) return AETHER_AGREE_COMPAT;
    if (have.kind == AETHER_T_NIL &&
        (want.kind == AETHER_T_RECORD || want.kind == AETHER_T_ARRAY || want.kind == AETHER_T_HANDLE))
        return AETHER_AGREE_COMPAT;
    /* Opaque handles lower to Int (TOON) or a stream slot; only the source
     * text-flow checks know them by name. */
    if ((want.kind == AETHER_T_HANDLE && have.kind == AETHER_T_INT) ||
        (want.kind == AETHER_T_INT && have.kind == AETHER_T_HANDLE))
        return AETHER_AGREE_COMPAT;
    return AETHER_AGREE_MISMATCH;
}

const char *aetherAgreementName(AetherAgreement a) {
    switch (a) {
        case AETHER_AGREE_EXACT: return "exact";
        case AETHER_AGREE_WIDEN: return "widen";
        case AETHER_AGREE_NARROW: return "narrow";
        case AETHER_AGREE_COMPAT: return "compat";
        case AETHER_AGREE_UNKNOWN: return "unknown";
        default: return "MISMATCH";
    }
}

/* ------------------------------------------------------------------ */
/* Program index: records and function signatures                      */
/* ------------------------------------------------------------------ */

typedef struct { const char *name; const AST *node; const AST *unit; } IndexEntry;
typedef struct { IndexEntry *items; int count, cap; NameIndex names; } Index;

static PSCAL_THREAD_LOCAL Index g_records;   /* name -> RECORD_TYPE */
static PSCAL_THREAD_LOCAL Index g_functions; /* name -> FUNCTION_DECL / PROCEDURE_DECL */
static PSCAL_THREAD_LOCAL Index g_globals;   /* name -> VAR_DECL / CONST_DECL (type via declTypeOf) */

static PSCAL_THREAD_LOCAL const AST *g_indexedUnit; /* the file being indexed */

static void indexAdd(Index *ix, const char *name, const AST *node) {
    if (!name) return;
    if (ix->count == ix->cap) {
        int cap = ix->cap ? ix->cap * 2 : 64;
        IndexEntry *g = (IndexEntry *)realloc(ix->items, (size_t)cap * sizeof(IndexEntry));
        if (!g) return;
        ix->items = g;
        ix->cap = cap;
    }
    if (!nameIndexAdd(&ix->names, name, strlen(name))) return;
    ix->items[ix->count].name = name;
    ix->items[ix->count].node = node;
    ix->items[ix->count].unit = g_indexedUnit;
    ix->count++;
}

static const AST *indexGet(const Index *ix, const char *name) {
    if (!name) return NULL;
    /* Later entries win: a definition follows its forward declaration. */
    for (int i = nameIndexNewest(&ix->names, name, strlen(name)); i >= 0; i = nameIndexOlder(&ix->names, i)) {
        if (strcasecmp(ix->items[i].name, name) == 0) return ix->items[i].node;
    }
    return NULL;
}

/* The one that `unit` declares. Two files may each have a function of one name. */
static const AST *indexGetIn(const Index *ix, const AST *unit, const char *name) {
    if (!name || !unit) return NULL;
    for (int i = nameIndexNewest(&ix->names, name, strlen(name)); i >= 0; i = nameIndexOlder(&ix->names, i)) {
        if (ix->items[i].unit == unit && strcasecmp(ix->items[i].name, name) == 0) return ix->items[i].node;
    }
    return NULL;
}

static void indexFree(Index *ix) {
    free(ix->items);
    nameIndexFree(&ix->names);
    memset(ix, 0, sizeof(*ix));
}

/* The program or module being walked, and whether it declares a function. */
static PSCAL_THREAD_LOCAL const AST *g_walkedUnit;

static int unitDeclaresFunction(const AST *n, const char *name) {
    if (!n || astNoRoomFor(n)) return 0;
    if ((n->type == AST_FUNCTION_DECL || n->type == AST_PROCEDURE_DECL) && n->token && n->token->value &&
        strcmp(n->token->value, name) == 0)
        return 1;
    if (unitDeclaresFunction(astOwnLeft(n), name) || unitDeclaresFunction(n->right, name) ||
        unitDeclaresFunction(n->extra, name))
        return 1;
    for (int i = 0; i < n->child_count; i++)
        if (unitDeclaresFunction(n->children[i], name)) return 1;
    return 0;
}

static void indexProgram(const AST *n, int topLevel) {
    if (!n || astNoRoomFor(n)) return;
    switch (n->type) {
        case AST_TYPE_DECL:
            if (n->token && n->token->value && n->left && n->left->type == AST_RECORD_TYPE)
                indexAdd(&g_records, n->token->value, n->left);
            topLevel = 0; /* a field is not a global: `xs: Int[]` gave a `const xs: Int` its type */
            break;
        case AST_FUNCTION_DECL:
        case AST_PROCEDURE_DECL:
            if (n->token && n->token->value) indexAdd(&g_functions, n->token->value, n);
            topLevel = 0;
            break;
        case AST_CONST_DECL:
            if (topLevel && n->token && n->token->value) indexAdd(&g_globals, n->token->value, n);
            break;
        case AST_VAR_DECL:
            if (topLevel) {
                for (int i = 0; i < n->child_count; i++) {
                    const AST *v = n->children[i];
                    if (v && v->type == AST_VARIABLE && v->token && v->token->value)
                        indexAdd(&g_globals, v->token->value, n);
                }
            }
            return; /* nothing below a declaration declares a global */
        default:
            break;
    }
    indexProgram(astOwnLeft(n), topLevel);
    indexProgram(n->right, topLevel);
    indexProgram(n->extra, topLevel);
    for (int i = 0; i < n->child_count; i++) indexProgram(n->children[i], topLevel);
}

static AetherType declTypeOf(const AST *decl) {
    if (!decl) return mk(AETHER_T_UNKNOWN);
    return aetherTypeFromTypeNode(decl->right, decl->var_type);
}

static AetherType recordFieldType(const char *recName, const char *field) {
    const AST *rec = indexGet(&g_records, recName);
    if (!rec || !field) return mk(AETHER_T_UNKNOWN);
    for (int i = 0; i < rec->child_count; i++) {
        const AST *f = rec->children[i];
        if (!f || f->type != AST_VAR_DECL) continue;
        for (int j = 0; j < f->child_count; j++) {
            const AST *v = f->children[j];
            if (v && v->token && v->token->value && strcasecmp(v->token->value, field) == 0)
                return declTypeOf(f);
        }
    }
    return mk(AETHER_T_UNKNOWN);
}

/* How `field` names a field of record `recName`: 1 exactly, 2 only when case
 * is ignored (the backend's field lookup is exact, so that one fails there),
 * 0 not at all, -1 when the record is not indexed. `*declared` gets the
 * declared spelling for 2, and the field list (comma-separated) for 0. */
static int recordFieldMatch(const char *recName, const char *field, char *declared, size_t n) {
    const AST *rec = indexGet(&g_records, recName);
    if (!rec || !field) return -1;
    int found = 0;
    size_t len = 0;
    if (n) declared[0] = '\0';
    for (int i = 0; i < rec->child_count; i++) {
        const AST *f = rec->children[i];
        if (!f || f->type != AST_VAR_DECL) continue;
        for (int j = 0; j < f->child_count; j++) {
            const AST *v = f->children[j];
            if (!v || !v->token || !v->token->value) continue;
            const char *fname = v->token->value;
            if (strncmp(fname, "__", 2) == 0) continue; /* hidden __vtable */
            if (strcmp(fname, field) == 0) return 1;
            if (strcasecmp(fname, field) == 0) {
                snprintf(declared, n, "%s", fname);
                found = 2;
            }
            if (!found && len < n) {
                int w = snprintf(declared + len, n - len, "%s%s", len ? ", " : "", fname);
                if (w > 0) len += (size_t)w;
            }
        }
    }
    return found;
}

/* A function's declared parameters: children that are VAR_DECLs. */
static int functionParamTypes(const AST *fn, AetherType *out, int max) {
    int n = 0;
    if (!fn) return 0;
    for (int i = 0; i < fn->child_count && n < max; i++) {
        const AST *p = fn->children[i];
        if (!p || p->type != AST_VAR_DECL) continue;
        AetherType t = declTypeOf(p);
        int names = 0;
        for (int j = 0; j < p->child_count; j++)
            if (p->children[j] && p->children[j]->type == AST_VARIABLE) names++;
        if (names == 0) names = 1;
        for (int j = 0; j < names && n < max; j++) out[n++] = t;
    }
    return n;
}

static AetherType functionReturnType(const AST *fn) {
    if (!fn) return mk(AETHER_T_UNKNOWN);
    if (fn->type == AST_PROCEDURE_DECL) return mk(AETHER_T_VOID);
    return aetherTypeFromTypeNode(fn->right, fn->var_type);
}

/* User function for a call node: exact (possibly `Type.method` or
 * `Module.fn`), else the receiver's type plus the bare name, else the bare
 * name of a qualified call. */
static const AST *lookupCallee(const AST *call, const AetherTypeEnv *env);

/* ------------------------------------------------------------------ */
/* Builtin return types                                                */
/* ------------------------------------------------------------------ */

/* Interim table (W7-07's role until the W7-16 manifest): canonical, lowered
 * call names, matched case-insensitively. Rows agree with builtins_json
 * wherever it states a return type (tools/check_type_oracle.py --builtins).
 * POLY: Real if any argument is Real, Int if all are Int. */
#define RET_POLY ((AetherTypeKind)100)
#define RET_RANDOM ((AetherTypeKind)101)
#define RET_TEXT_ARRAY ((AetherTypeKind)102)
#define RET_ARG0 ((AetherTypeKind)103)  /* the first argument's type */
#define RET_ELEM0 ((AetherTypeKind)104) /* the first argument's element type */
#define RET_ARRAY_OF_ARG0 ((AetherTypeKind)105) /* `[v; n]`: an array of v's type */
#define RET_INT_ARRAY ((AetherTypeKind)106)
typedef struct { const char *name; AetherTypeKind ret; const char *handle; } BuiltinRet;
static const BuiltinRet kBuiltinReturns[] = {
    /* Int */
    {"length", AETHER_T_INT, NULL}, {"ord", AETHER_T_INT, NULL}, {"pos", AETHER_T_INT, NULL},
    {"round", AETHER_T_INT, NULL}, {"trunc", AETHER_T_INT, NULL}, {"floor", AETHER_T_INT, NULL},
    {"ceil", AETHER_T_INT, NULL}, {"parse_int", AETHER_T_INT, NULL}, {"int", AETHER_T_INT, NULL},
    {"toint", AETHER_T_INT, NULL}, {"getenvint", AETHER_T_INT, NULL},
    {"paramcount", AETHER_T_INT, NULL}, {"yyjsongetlength", AETHER_T_INT, NULL},
    {"yyjsongetint", AETHER_T_INT, NULL}, {"yyjsongetintor", AETHER_T_INT, NULL}, {"httpsession", AETHER_T_INT, NULL},
    {"httprequest", AETHER_T_INT, NULL}, {"waitforthread", AETHER_T_INT, NULL},
    {"thread_spawn_named", AETHER_T_INT, NULL}, {"thread_pool_submit", AETHER_T_INT, NULL},
    {"thread_lookup", AETHER_T_INT, NULL},
    {"threadpoolsubmit", AETHER_T_INT, NULL}, {"socketcreate", AETHER_T_INT, NULL},
    {"socketaccept", AETHER_T_INT, NULL}, {"sizeof", AETHER_T_INT, NULL},
    /* Not listed: thread_get_result / threadgetresult. builtins_json says Int,
     * but tests/task_deny_pass and thread_pool_deny_pass bind it to Text (the
     * dnslookup worker's payload); until the registry settles it, unknown. */
    /* Real */
    {"sqrt", AETHER_T_REAL, NULL}, {"exp", AETHER_T_REAL, NULL}, {"ln", AETHER_T_REAL, NULL},
    {"log10", AETHER_T_REAL, NULL}, {"sin", AETHER_T_REAL, NULL}, {"cos", AETHER_T_REAL, NULL},
    {"tan", AETHER_T_REAL, NULL}, {"arctan", AETHER_T_REAL, NULL}, {"arcsin", AETHER_T_REAL, NULL},
    {"arccos", AETHER_T_REAL, NULL}, {"atan2", AETHER_T_REAL, NULL}, {"arctan2", AETHER_T_REAL, NULL},
    {"cotan", AETHER_T_REAL, NULL}, {"sinh", AETHER_T_REAL, NULL}, {"cosh", AETHER_T_REAL, NULL},
    {"tanh", AETHER_T_REAL, NULL}, {"pow", AETHER_T_REAL, NULL}, {"power", AETHER_T_REAL, NULL},
    {"real", AETHER_T_REAL, NULL}, {"double", AETHER_T_REAL, NULL}, {"todouble", AETHER_T_REAL, NULL},
    {"float", AETHER_T_REAL, NULL}, {"tofloat", AETHER_T_REAL, NULL},
    {"parse_float", AETHER_T_REAL, NULL}, {"yyjsongetnumber", AETHER_T_REAL, NULL}, {"yyjsongetnumberor", AETHER_T_REAL, NULL},
    {"realtimeclock", AETHER_T_REAL, NULL},
    /* Text */
    {"inttostr", AETHER_T_TEXT, NULL}, {"itoa", AETHER_T_TEXT, NULL}, {"copy", AETHER_T_TEXT, NULL},
    {"trim", AETHER_T_TEXT, NULL}, {"formatfloat", AETHER_T_TEXT, NULL},
    {"realtostr", AETHER_T_TEXT, NULL}, {"stringofchar", AETHER_T_TEXT, NULL},
    {"getenv", AETHER_T_TEXT, NULL}, {"paramstr", AETHER_T_TEXT, NULL},
    {"getcurrentdir", AETHER_T_TEXT, NULL}, {"mstreambuffer", AETHER_T_TEXT, NULL},
    {"systeminfo", AETHER_T_TEXT, NULL},
    {"yyjsongetstring", AETHER_T_TEXT, NULL}, {"yyjsongetstringor", AETHER_T_TEXT, NULL}, {"yyjsongettype", AETHER_T_TEXT, NULL},
    {"aetherbuiltinsjson", AETHER_T_TEXT, NULL}, {"aetherbuiltininfo", AETHER_T_TEXT, NULL},
    {"openaichatcompletions", AETHER_T_TEXT, NULL}, {"threadstatsjson", AETHER_T_TEXT, NULL},
    {"httplasterror", AETHER_T_TEXT, NULL}, {"httpgetheader", AETHER_T_TEXT, NULL},
    {"httpgetlastheaders", AETHER_T_TEXT, NULL},
    /* Char */
    {"chr", AETHER_T_CHAR, NULL}, {"upcase", AETHER_T_TEXT, NULL}, {"readkey", AETHER_T_CHAR, NULL},
    /* Bool */
    {"hasextbuiltin", AETHER_T_BOOL, NULL}, {"yyjsonhaskey", AETHER_T_BOOL, NULL},
    {"yyjsonhasindex", AETHER_T_BOOL, NULL}, {"yyjsongetbool", AETHER_T_BOOL, NULL},
    {"yyjsonisnull", AETHER_T_BOOL, NULL}, {"yyjsongetboolor", AETHER_T_BOOL, NULL},
    {"fileexists", AETHER_T_BOOL, NULL},
    {"eof", AETHER_T_BOOL, NULL}, {"parse_bool", AETHER_T_BOOL, NULL}, {"odd", AETHER_T_BOOL, NULL},
    {"httpisdone", AETHER_T_BOOL, NULL},
    /* task_status: the engine returns a Bool (true when the task succeeded).
     * Typed Int before D76, so `let ok: Bool = task_status(h)` was TYPE-001. */
    {"thread_get_status", AETHER_T_BOOL, NULL},
    /* Handles */
    {"yyjsonread", AETHER_T_HANDLE, "ToonDoc"}, {"yyjsonreadfile", AETHER_T_HANDLE, "ToonDoc"},
    {"aether_try_toon_read_file", AETHER_T_HANDLE, "ToonDoc"},
    {"yyjsongetroot", AETHER_T_HANDLE, "ToonNode"}, {"yyjsongetkey", AETHER_T_HANDLE, "ToonNode"},
    {"yyjsongetindex", AETHER_T_HANDLE, "ToonNode"},
    {"mstreamcreate", AETHER_T_HANDLE, "MStream"}, {"mstreamfromstring", AETHER_T_HANDLE, "MStream"},
    {"socketreceive", AETHER_T_HANDLE, "MStream"},
    /* The rest of the network surface (1.0-beta2), as builtins_json types it. */
    {"httperrorcode", AETHER_T_INT, NULL}, {"httprequesttofile", AETHER_T_INT, NULL},
    {"httprequestasync", AETHER_T_INT, NULL}, {"httpawait", AETHER_T_INT, NULL},
    {"httptryawait", AETHER_T_INT, NULL}, {"httprequestasynctofile", AETHER_T_INT, NULL},
    {"httpgetasyncprogress", AETHER_T_INT, NULL}, {"httpgetasynctotal", AETHER_T_INT, NULL},
    {"socketconnect", AETHER_T_INT, NULL}, {"socketbind", AETHER_T_INT, NULL},
    {"socketbindaddr", AETHER_T_INT, NULL}, {"socketlisten", AETHER_T_INT, NULL},
    {"socketsend", AETHER_T_INT, NULL}, {"socketpoll", AETHER_T_INT, NULL},
    {"socketlasterror", AETHER_T_INT, NULL},
    {"socketpeeraddr", AETHER_T_TEXT, NULL}, {"dnslookup", AETHER_T_TEXT, NULL},
    /* SQLite (pscal-core ext_builtins/sqlite), on in every standalone build
     * since 1.0-beta2. */
    {"sqliteopen", AETHER_T_INT, NULL}, {"sqliteclose", AETHER_T_INT, NULL},
    {"sqliteexec", AETHER_T_INT, NULL}, {"sqliteprepare", AETHER_T_INT, NULL},
    {"sqlitestep", AETHER_T_INT, NULL}, {"sqlitefinalize", AETHER_T_INT, NULL},
    {"sqlitereset", AETHER_T_INT, NULL}, {"sqliteclearbindings", AETHER_T_INT, NULL},
    {"sqlitebindint", AETHER_T_INT, NULL}, {"sqlitebinddouble", AETHER_T_INT, NULL},
    {"sqlitebindtext", AETHER_T_INT, NULL}, {"sqlitebindnull", AETHER_T_INT, NULL},
    {"sqlitecolumncount", AETHER_T_INT, NULL}, {"sqlitecolumnint", AETHER_T_INT, NULL},
    {"sqlitechanges", AETHER_T_INT, NULL}, {"sqlitelastinsertrowid", AETHER_T_INT, NULL},
    {"sqlitecolumntype", AETHER_T_TEXT, NULL}, {"sqlitecolumnname", AETHER_T_TEXT, NULL},
    {"sqlitecolumntext", AETHER_T_TEXT, NULL}, {"sqliteerrmsg", AETHER_T_TEXT, NULL},
    {"sqlitecolumndouble", AETHER_T_REAL, NULL},
    /* Text[] */
    {"split", RET_TEXT_ARRAY, NULL}, {"aether_read_lines", RET_TEXT_ARRAY, NULL},
    {"yyjsongetkeys", RET_TEXT_ARRAY, NULL},
    {"aether_try_read_lines_list", RET_TEXT_ARRAY, NULL},
    {"aether_try_sqlite_exec", AETHER_T_INT, NULL}, {"aether_try_sqlite_prepare", AETHER_T_INT, NULL},
    {"aether_args", RET_TEXT_ARRAY, NULL},
    /* The modern standard surface (pscal-core ext_builtins/strings/stdlib.c) */
    {"aether_upper", AETHER_T_TEXT, NULL}, {"aether_lower", AETHER_T_TEXT, NULL},
    {"aether_replace", AETHER_T_TEXT, NULL}, {"aether_repeat", AETHER_T_TEXT, NULL},
    {"aether_join", AETHER_T_TEXT, NULL}, {"aether_read_file", AETHER_T_TEXT, NULL},
    {"aether_try_read_file_text", AETHER_T_TEXT, NULL},
    {"aether_read_line", AETHER_T_TEXT, NULL}, {"aether_read_all_stdin", AETHER_T_TEXT, NULL},
    {"aether_now_text", AETHER_T_TEXT, NULL},
    {"aether_int_to_hex", AETHER_T_TEXT, NULL}, {"aether_int_to_bin", AETHER_T_TEXT, NULL},
    {"aether_contains", AETHER_T_BOOL, NULL}, {"aether_starts_with", AETHER_T_BOOL, NULL},
    {"aether_ends_with", AETHER_T_BOOL, NULL}, {"aether_delete_file", AETHER_T_BOOL, NULL},
    {"aether_rename_file", AETHER_T_BOOL, NULL}, {"aetherparseintok", AETHER_T_BOOL, NULL},
    {"aetherparserealok", AETHER_T_BOOL, NULL},
    {"aether_same", AETHER_T_BOOL, NULL}, {"aether_last_io_ok", AETHER_T_BOOL, NULL},
    {"aether_is_digit", AETHER_T_BOOL, NULL}, {"aether_is_alpha", AETHER_T_BOOL, NULL},
    {"aether_is_alnum", AETHER_T_BOOL, NULL}, {"aether_is_space", AETHER_T_BOOL, NULL},
    {"aether_is_upper", AETHER_T_BOOL, NULL}, {"aether_is_lower", AETHER_T_BOOL, NULL},
    {"aether_index_of", AETHER_T_INT, NULL}, {"aether_count", AETHER_T_INT, NULL},
    {"aether_clock_ms", AETHER_T_INT, NULL}, {"aether_mstream_length", AETHER_T_INT, NULL},
    {"aether_monotonic_ms", AETHER_T_INT, NULL}, {"aether_bit_count", AETHER_T_INT, NULL},
    {"aetherparseintvalue", AETHER_T_INT, NULL},
    {"aether_round_to", AETHER_T_REAL, NULL}, {"aetherparserealvalue", AETHER_T_REAL, NULL},
    {"aether_mstream_load", AETHER_T_HANDLE, "MStream"},
    {"aether_write_file", AETHER_T_VOID, NULL}, {"aether_append_file", AETHER_T_VOID, NULL},
    {"aether_mstream_append_text", AETHER_T_VOID, NULL},
    {"aether_sorted", RET_ARG0, NULL}, {"aether_sorted_desc", RET_ARG0, NULL},
    {"aether_sorted_by", RET_ARG0, NULL}, {"aether_sorted_by_desc", RET_ARG0, NULL},
    {"aether_reversed", RET_ARG0, NULL},
    /* D118 */
    {"aether_unique", RET_ARG0, NULL}, {"aether_mstream_bytes", RET_INT_ARRAY, NULL},
    {"aether_mstream_byte_at", AETHER_T_INT, NULL}, {"aether_binary_search", AETHER_T_INT, NULL},
    {"aether_lower_bound", AETHER_T_INT, NULL},
    {"aether_json_escape", AETHER_T_TEXT, NULL}, {"aether_toon_encode", AETHER_T_TEXT, NULL},
    {"aether_try_write_file", AETHER_T_BOOL, NULL}, {"aether_try_append_file", AETHER_T_BOOL, NULL},
    {"aether_try_mstream_save", AETHER_T_BOOL, NULL},
    {"aether_mstream_write_bytes", AETHER_T_VOID, NULL},
    {"aether_repeat_array", RET_ARRAY_OF_ARG0, NULL},
    {"aether_sum", RET_ELEM0, NULL}, {"aether_min_of", RET_ELEM0, NULL}, {"aether_max_of", RET_ELEM0, NULL},
    /* Void */
    {"setlength", AETHER_T_VOID, NULL}, {"halt", AETHER_T_VOID, NULL},
    {"yyjsondocfree", AETHER_T_VOID, NULL}, {"yyjsonfreevalue", AETHER_T_VOID, NULL},
    {"randomize", AETHER_T_VOID, NULL}, {"mstreamfree", AETHER_T_VOID, NULL},
    {"delay", AETHER_T_VOID, NULL}, {"inc", AETHER_T_VOID, NULL}, {"dec", AETHER_T_VOID, NULL},
    /* Argument-typed */
    {"abs", RET_POLY, NULL}, {"sqr", RET_POLY, NULL}, {"min", RET_POLY, NULL},
    {"max", RET_POLY, NULL}, {"clamp", RET_POLY, NULL},
    {"random", RET_RANDOM, NULL},
};

static const BuiltinRet *findBuiltin(const char *name) {
    if (!name) return NULL;
    for (size_t i = 0; i < sizeof(kBuiltinReturns) / sizeof(kBuiltinReturns[0]); i++) {
        if (strcasecmp(name, kBuiltinReturns[i].name) == 0) return &kBuiltinReturns[i];
    }
    return NULL;
}

/* Documented parameter types of the environment, working-directory, DNS,
 * HTTP, socket and SQLite builtins (1.0-beta2), which the engine only checked at run
 * time: an argument of another type is TYPE-001 at compile time. One letter
 * per parameter: I Int, T Text, B Bool, R Real, M MStream; `?` leaves a parameter the
 * engine accepts in several forms unchecked (a request body: Text, MStream or
 * nil; socket_send's data: Text or MStream; http_set_option's value: Int or
 * Text by key). Keyed by the engine name the
 * call node carries after aliasing. */
typedef struct { const char *name; const char *params; } BuiltinParamSpec;
static const BuiltinParamSpec kBuiltinParamSpecs[] = {
    {"getenv", "T"}, {"getenvint", "TI"}, {"dnslookup", "T"},
    {"httpclose", "I"}, {"httpsetheader", "ITT"}, {"httprequest", "ITT?M"},
    {"httperrorcode", "I"}, {"httplasterror", "I"}, {"httpgetheader", "IT"},
    {"httpgetlastheaders", "I"}, {"httpclearheaders", "I"}, {"httpsetoption", "IT?"},
    {"httprequesttofile", "ITT?T"}, {"httprequestasync", "ITT?"}, {"httpisdone", "I"},
    {"httpcancel", "I"}, {"httpawait", "IM"}, {"httptryawait", "IM"},
    {"httprequestasynctofile", "ITT?T"}, {"httpgetasyncprogress", "I"}, {"httpgetasynctotal", "I"},
    {"socketcreate", "II"}, {"socketconnect", "ITI"}, {"socketbind", "II"},
    {"socketbindaddr", "ITI"}, {"socketlisten", "II"}, {"socketaccept", "I"},
    {"socketpeeraddr", "I"}, {"socketsend", "I?"}, {"socketreceive", "II"},
    {"socketsetblocking", "IB"}, {"socketpoll", "III"}, {"socketclose", "I"},
    {"sqliteopen", "T"}, {"sqliteclose", "I"}, {"sqliteexec", "IT"}, {"sqliteprepare", "IT"},
    {"sqlitefinalize", "I"}, {"sqlitestep", "I"}, {"sqlitereset", "I"}, {"sqliteclearbindings", "I"},
    {"sqlitecolumncount", "I"}, {"sqlitecolumntype", "II"}, {"sqlitecolumnname", "II"},
    {"sqlitecolumnint", "II"}, {"sqlitecolumndouble", "II"}, {"sqlitecolumntext", "II"},
    {"sqlitebindint", "III"}, {"sqlitebinddouble", "IIR"}, {"sqlitebindtext", "IIT"},
    {"sqlitebindnull", "II"}, {"sqlitechanges", "I"}, {"sqlitelastinsertrowid", "I"},
    {"sqliteerrmsg", "I"},
    /* D118 */
    {"aether_mstream_byte_at", "MI"}, {"aether_mstream_bytes", "M"}, {"aether_mstream_write_bytes", "M?"},
    {"aether_try_mstream_save", "MT"}, {"aether_json_escape", "T"}, {"aether_try_write_file", "TT"},
    {"aether_try_append_file", "TT"},
};

static int builtinParamSpecType(const char *name, int index, AetherType *out) {
    if (!name) return 0;
    for (size_t i = 0; i < sizeof(kBuiltinParamSpecs) / sizeof(kBuiltinParamSpecs[0]); i++) {
        if (strcasecmp(name, kBuiltinParamSpecs[i].name) != 0) continue;
        const char *spec = kBuiltinParamSpecs[i].params;
        if (index < 0 || (size_t)index >= strlen(spec)) return 0;
        switch (spec[index]) {
            case 'I': *out = mk(AETHER_T_INT); return 1;
            case 'T': *out = mk(AETHER_T_TEXT); return 1;
            case 'B': *out = mk(AETHER_T_BOOL); return 1;
            case 'R': *out = mk(AETHER_T_REAL); return 1;
            case 'M': *out = mkNamed(AETHER_T_HANDLE, "MStream"); return 1;
            default: return 0;
        }
    }
    return 0;
}

/* Builtin parameters whose type is fixed, for argument uses. Returns the
 * kind or UNKNOWN. */
static AetherTypeKind builtinParamKind(const char *name, int index) {
    if (!name) return AETHER_T_UNKNOWN;
    if (!strcasecmp(name, "inttostr") || !strcasecmp(name, "itoa") || !strcasecmp(name, "chr"))
        return index == 0 ? AETHER_T_INT : AETHER_T_UNKNOWN;
    if (!strcasecmp(name, "copy")) return index >= 1 ? AETHER_T_INT : AETHER_T_UNKNOWN;
    if (!strcasecmp(name, "stringofchar")) return index == 1 ? AETHER_T_INT : AETHER_T_UNKNOWN;
    if (!strcasecmp(name, "setlength")) return index >= 1 ? AETHER_T_INT : AETHER_T_UNKNOWN;
    if (!strcasecmp(name, "random")) return AETHER_T_INT;
    if (!strcasecmp(name, "delay")) return AETHER_T_INT;
    if (!strcasecmp(name, "yyjsongetindex") || !strcasecmp(name, "yyjsonhasindex"))
        return index == 1 ? AETHER_T_INT : AETHER_T_UNKNOWN;
    if (!strcasecmp(name, "formatfloat") || !strcasecmp(name, "realtostr"))
        return index == 0 ? AETHER_T_REAL : AETHER_T_INT;
    if (!strcasecmp(name, "sqrt") || !strcasecmp(name, "exp") || !strcasecmp(name, "ln") ||
        !strcasecmp(name, "sin") || !strcasecmp(name, "cos") || !strcasecmp(name, "tan") ||
        !strcasecmp(name, "arctan") || !strcasecmp(name, "log10") || !strcasecmp(name, "pow") ||
        !strcasecmp(name, "power") || !strcasecmp(name, "round") || !strcasecmp(name, "trunc") ||
        !strcasecmp(name, "floor") || !strcasecmp(name, "ceil"))
        return AETHER_T_REAL;
    return AETHER_T_UNKNOWN;
}

/* ------------------------------------------------------------------ */
/* Environment                                                         */
/* ------------------------------------------------------------------ */

typedef struct { const char *name; AetherType t; } Binding;

struct AetherTypeEnv {
    Binding *items;
    int count, cap;
    int *marks;
    int depth, markCap;
    AetherType ret;        /* current function's return type, or UNKNOWN */
    const char *selfClass; /* current method's record, or NULL */
    const AST *function;   /* current FUNCTION_DECL / PROCEDURE_DECL */
};

static void envBind(AetherTypeEnv *env, const char *name, AetherType t) {
    if (!name) return;
    if (env->count == env->cap) {
        int cap = env->cap ? env->cap * 2 : 64;
        Binding *g = (Binding *)realloc(env->items, (size_t)cap * sizeof(Binding));
        if (!g) return;
        env->items = g;
        env->cap = cap;
    }
    env->items[env->count].name = name;
    env->items[env->count].t = t;
    env->count++;
}

static void envPush(AetherTypeEnv *env) {
    if (env->depth == env->markCap) {
        int cap = env->markCap ? env->markCap * 2 : 32;
        int *g = (int *)realloc(env->marks, (size_t)cap * sizeof(int));
        if (!g) return;
        env->marks = g;
        env->markCap = cap;
    }
    env->marks[env->depth++] = env->count;
}

static void envPop(AetherTypeEnv *env) {
    if (env->depth > 0) env->count = env->marks[--env->depth];
}

static int envFind(const AetherTypeEnv *env, const char *name, AetherType *out) {
    if (!name) return 0;
    for (int i = env->count - 1; i >= 0; i--) {
        if (strcasecmp(env->items[i].name, name) == 0) {
            if (out) *out = env->items[i].t;
            return 1;
        }
    }
    {
        const AST *g = indexGetIn(&g_globals, g_walkedUnit, name);
        if (!g) g = indexGet(&g_globals, name);
        if (g) {
            if (out) {
                if (g->type == AST_CONST_DECL && !g->right && g->left)
                    *out = aetherTypeOf(g->left, env);
                else
                    *out = declTypeOf(g);
            }
            return 1;
        }
    }
    return 0;
}

void aetherTypeEnvRebind(const AetherTypeEnv *cenv, const char *name, AetherType t) {
    AetherTypeEnv *env = (AetherTypeEnv *)cenv;
    if (!env || !name) return;
    for (int i = env->count - 1; i >= 0; i--) {
        if (strcasecmp(env->items[i].name, name) == 0) {
            env->items[i].t = t;
            return;
        }
    }
}

AetherType aetherTypeEnvReturnType(const AetherTypeEnv *env) {
    return env ? env->ret : mk(AETHER_T_UNKNOWN);
}

/* ------------------------------------------------------------------ */
/* The oracle                                                          */
/* ------------------------------------------------------------------ */

static const char *callName(const AST *call) {
    return (call && call->token) ? call->token->value : NULL;
}

static const AST *lookupCallee(const AST *call, const AetherTypeEnv *env) {
    const char *name = callName(call);
    if (!name) return NULL;
    const AST *fn = indexGetIn(&g_functions, g_walkedUnit, name);
    if (fn) return fn;
    const char *dot = strrchr(name, '.');
    if (dot && dot[1]) {
        /* `shapes.make`: the function of that module, whatever else is called `make`. */
        for (int i = 0; i < aetherGetLoadedModuleCount(); i++) {
            const char *module = aetherGetModuleName(i);
            if (module && strlen(module) == (size_t)(dot - name) &&
                strncasecmp(module, name, (size_t)(dot - name)) == 0) {
                fn = indexGetIn(&g_functions, aetherGetModuleAST(i), dot + 1);
                if (fn) return fn;
            }
        }
    }
    fn = indexGet(&g_functions, name);
    if (fn) return fn;
    if (call->left) {
        AetherType rt = aetherTypeOf(call->left, env);
        if (rt.kind == AETHER_T_RECORD && rt.name) {
            char q[256];
            snprintf(q, sizeof(q), "%s.%s", rt.name, dot ? dot + 1 : name);
            fn = indexGet(&g_functions, q);
            if (fn) return fn;
        }
    }
    if (dot && dot[1]) return indexGet(&g_functions, dot + 1);
    return NULL;
}

static AetherType arithmetic(AetherType l, AetherType r) {
    if (l.kind == AETHER_T_REAL && isNumeric(r)) return mk(AETHER_T_REAL);
    if (r.kind == AETHER_T_REAL && isNumeric(l)) return mk(AETHER_T_REAL);
    if (l.kind == AETHER_T_INT && r.kind == AETHER_T_INT) return mk(AETHER_T_INT);
    return mk(AETHER_T_UNKNOWN);
}

static AetherType typeOfBinary(const AST *e, const AetherTypeEnv *env) {
    TokenType tt = e->token ? e->token->type : TOKEN_UNKNOWN;
    const char *lex = (e->token && e->token->value) ? e->token->value : "";
    AetherType l = aetherTypeOf(e->left, env);
    AetherType r = aetherTypeOf(e->right, env);
    switch (tt) {
        case TOKEN_PLUS:
            if (isTextual(l) || isTextual(r)) return mk(AETHER_T_TEXT);
            if (l.kind == AETHER_T_ARRAY) return (l.elem != AETHER_T_UNKNOWN || r.kind != AETHER_T_ARRAY) ? l : r;
            if (r.kind == AETHER_T_ARRAY) return r;
            return arithmetic(l, r);
        case TOKEN_MINUS:
        case TOKEN_MUL:
            return arithmetic(l, r);
        case TOKEN_SLASH:
            /* `/` is Real-valued today (ast_parser.c parseMul forceReal; D4 open). */
            return (isNumeric(l) && isNumeric(r)) ? mk(AETHER_T_REAL) : mk(AETHER_T_UNKNOWN);
        case TOKEN_INT_DIV:
        case TOKEN_MOD:
        case TOKEN_SHL:
        case TOKEN_SHR:
            return (l.kind == AETHER_T_INT && r.kind == AETHER_T_INT) ? mk(AETHER_T_INT)
                                                                   : mk(AETHER_T_UNKNOWN);
        case TOKEN_EQUAL: case TOKEN_NOT_EQUAL: case TOKEN_LESS: case TOKEN_LESS_EQUAL:
        case TOKEN_GREATER: case TOKEN_GREATER_EQUAL: case TOKEN_IN: case TOKEN_IS:
            return mk(AETHER_T_BOOL);
        case TOKEN_AND:
        case TOKEN_OR:
        case TOKEN_XOR:
            if (strcmp(lex, "&&") == 0 || strcmp(lex, "||") == 0) return mk(AETHER_T_BOOL);
            if (l.kind == AETHER_T_BOOL && r.kind == AETHER_T_BOOL) return mk(AETHER_T_BOOL);
            if (l.kind == AETHER_T_INT && r.kind == AETHER_T_INT) return mk(AETHER_T_INT);
            return mk(AETHER_T_UNKNOWN);
        default:
            return mk(AETHER_T_UNKNOWN);
    }
}

static AetherType typeOfMapCall(const AST *e, const AetherTypeEnv *env, int *handled) {
    const char *n = callName(e);
    *handled = 0;
    if (!n || e->left || strncmp(n, "aether_map_", 11) != 0) return mk(AETHER_T_UNKNOWN);
    *handled = 1;
    if (!strcmp(n, "aether_map_of")) {
        if (e->child_count < 3) return mk(AETHER_T_MAP);
        AetherType v = aetherTypeOf(e->children[2], env);
        for (int i = 4; i < e->child_count && v.kind == AETHER_T_INT; i += 2)
            if (aetherTypeOf(e->children[i], env).kind == AETHER_T_REAL) v = mk(AETHER_T_REAL);
        return mapTypeOfKeyValue(aetherTypeOf(e->children[1], env).kind == AETHER_T_INT, v);
    }
    AetherType m = e->child_count >= 1 ? aetherTypeOf(e->children[0], env) : mk(AETHER_T_UNKNOWN);
    if (!strcmp(n, "aether_map_get") || !strcmp(n, "aether_map_get_or")) return mapValueType(m);
    if (!strcmp(n, "aether_map_has")) return mk(AETHER_T_BOOL);
    if (!strcmp(n, "aether_map_length")) return mk(AETHER_T_INT);
    if (!strcmp(n, "aether_map_keys") || !strcmp(n, "aether_map_int_keys")) {
        AetherType t = mk(AETHER_T_ARRAY);
        t.rank = 1;
        t.elem = (!strcmp(n, "aether_map_int_keys") || mapHasIntKeys(m)) ? AETHER_T_INT : AETHER_T_TEXT;
        return t;
    }
    if (!strcmp(n, "aether_map_values")) {
        AetherType v = mapValueType(m);
        if (v.kind == AETHER_T_UNKNOWN) return v;
        AetherType t = mk(AETHER_T_ARRAY);
        if (v.kind == AETHER_T_ARRAY) {
            t.rank = v.rank + 1;
            t.elem = v.elem;
        } else {
            t.rank = 1;
            t.elem = v.kind;
        }
        t.name = v.name;
        return t;
    }
    return mk(AETHER_T_VOID);
}

static AetherType typeOfCall(const AST *e, const AetherTypeEnv *env) {
    const AST *fn = lookupCallee(e, env);
    if (fn) return functionReturnType(fn);
    {
        int handled = 0;
        AetherType mt = typeOfMapCall(e, env, &handled);
        if (handled) return mt;
    }
    const BuiltinRet *b = findBuiltin(callName(e));
    /* A builtin outside the table whose signature is documented `-> Void`
     * (mstream_write_byte, mstream_save) is Void, so a binding of one is the
     * sink rule's TYPE-001, not the backend's uncoded "Cannot assign VOID". */
    if (!b) return aetherBuiltinDocumentedVoid(callName(e)) ? mk(AETHER_T_VOID) : mk(AETHER_T_UNKNOWN);
    if (b->ret == RET_TEXT_ARRAY) {
        AetherType t = mk(AETHER_T_ARRAY);
        t.rank = 1;
        t.elem = AETHER_T_TEXT;
        return t;
    }
    if (b->ret == RET_INT_ARRAY) {
        AetherType t = mk(AETHER_T_ARRAY);
        t.rank = 1;
        t.elem = AETHER_T_INT;
        return t;
    }
    if (b->ret == RET_RANDOM)
        return e->child_count == 0 ? mk(AETHER_T_REAL) : mk(AETHER_T_INT);
    if (b->ret == RET_ARRAY_OF_ARG0) {
        AetherType a = e->child_count >= 1 ? aetherTypeOf(e->children[0], env)
                                           : mk(AETHER_T_UNKNOWN);
        if (a.kind == AETHER_T_UNKNOWN) return a;
        AetherType t = mk(AETHER_T_ARRAY);
        if (a.kind == AETHER_T_ARRAY) {
            t.elem = a.elem;
            t.rank = a.rank + 1;
        } else {
            t.elem = a.kind;
            t.rank = 1;
        }
        t.name = a.name;
        return t;
    }
    if (b->ret == RET_ARG0)
        return e->child_count >= 1 ? aetherTypeOf(e->children[0], env) : mk(AETHER_T_UNKNOWN);
    if (b->ret == RET_ELEM0) {
        AetherType a = e->child_count >= 1 ? aetherTypeOf(e->children[0], env)
                                           : mk(AETHER_T_UNKNOWN);
        if (a.kind == AETHER_T_ARRAY && a.rank == 1 &&
            (a.elem == AETHER_T_INT || a.elem == AETHER_T_REAL || a.elem == AETHER_T_TEXT))
            return mk(a.elem);
        return mk(AETHER_T_UNKNOWN);
    }
    if (b->ret == RET_POLY) {
        int anyReal = 0, allInt = e->child_count > 0;
        for (int i = 0; i < e->child_count; i++) {
            AetherType a = aetherTypeOf(e->children[i], env);
            if (a.kind == AETHER_T_REAL) anyReal = 1;
            if (a.kind != AETHER_T_INT) allInt = 0;
        }
        if (anyReal) return mk(AETHER_T_REAL);
        return allInt ? mk(AETHER_T_INT) : mk(AETHER_T_UNKNOWN);
    }
    if (b->ret == AETHER_T_HANDLE) return mkNamed(AETHER_T_HANDLE, b->handle);
    return mk(b->ret);
}

AetherType aetherTypeOf(const AST *e, const AetherTypeEnv *env) {
    if (!e || astNoRoomFor(e)) return mk(AETHER_T_UNKNOWN);
    switch (e->type) {
        case AST_NUMBER:
            if (e->token && e->token->type == TOKEN_REAL_CONST) return mk(AETHER_T_REAL);
            if (e->token && (e->token->type == TOKEN_INTEGER_CONST || e->token->type == TOKEN_HEX_CONST))
                return mk(AETHER_T_INT);
            return fromVarType(e->var_type);
        case AST_STRING:
            return (e->var_type == TYPE_CHAR) ? mk(AETHER_T_CHAR) : mk(AETHER_T_TEXT);
        case AST_BOOLEAN:
            return mk(AETHER_T_BOOL);
        case AST_NIL:
            return mk(AETHER_T_NIL);
        case AST_VARIABLE: {
            const char *name = e->token ? e->token->value : NULL;
            AetherType t;
            if (name && env && envFind(env, name, &t)) return t;
            if (name && env && env->selfClass && strcasecmp(name, "myself") == 0)
                return mkNamed(AETHER_T_RECORD, env->selfClass);
            return mk(AETHER_T_UNKNOWN);
        }
        case AST_BINARY_OP:
            return typeOfBinary(e, env);
        case AST_UNARY_OP: {
            AetherType t = aetherTypeOf(e->left, env);
            /* `!` is logical: `!2` is false. TYPE-001 rejects a non-Bool
             * operand (ruleBoolOperands), and the result is a Bool either way. */
            if (e->token && e->token->type == TOKEN_NOT)
                return (t.kind == AETHER_T_BOOL || t.kind == AETHER_T_INT) ? mk(AETHER_T_BOOL)
                                                                           : mk(AETHER_T_UNKNOWN);
            return isNumeric(t) ? t : mk(AETHER_T_UNKNOWN);
        }
        case AST_TERNARY: {
            AetherType a = aetherTypeOf(e->right, env);
            AetherType b = aetherTypeOf(e->extra, env);
            if (a.kind == b.kind && a.kind != AETHER_T_RECORD && a.kind != AETHER_T_ARRAY) return a;
            if (isNumeric(a) && isNumeric(b)) return mk(AETHER_T_REAL);
            if (isTextual(a) && isTextual(b)) return mk(AETHER_T_TEXT);
            if (a.kind == AETHER_T_NIL) return b;
            if (b.kind == AETHER_T_NIL) return a;
            if (aetherTypeAgreement(a, b) == AETHER_AGREE_EXACT) return a;
            return mk(AETHER_T_UNKNOWN);
        }
        case AST_PROCEDURE_CALL:
            return typeOfCall(e, env);
        case AST_WRITE:
        case AST_WRITELN:
            return mk(AETHER_T_VOID);
        case AST_ARRAY_ACCESS: {
            AetherType base = aetherTypeOf(e->left, env);
            int k = e->child_count > 0 ? e->child_count : 1;
            if (base.kind == AETHER_T_ARRAY) {
                if (base.rank > k) {
                    base.rank -= k;
                    return base;
                }
                if (base.rank == k) {
                    AetherType el = mk(base.elem);
                    el.name = base.name;
                    return el;
                }
                return mk(AETHER_T_UNKNOWN);
            }
            if (isTextual(base) && k == 1) return mk(AETHER_T_CHAR);
            return mk(AETHER_T_UNKNOWN);
        }
        case AST_FIELD_ACCESS: {
            AetherType rt = aetherTypeOf(e->left, env);
            const char *field = e->token ? e->token->value : NULL;
            if (rt.kind == AETHER_T_RECORD && rt.name) return recordFieldType(rt.name, field);
            if ((rt.kind == AETHER_T_ARRAY || isTextual(rt)) && field && strcasecmp(field, "length") == 0)
                return mk(AETHER_T_INT);
            return mk(AETHER_T_UNKNOWN);
        }
        case AST_ARRAY_LITERAL: {
            AetherType t = mk(AETHER_T_ARRAY);
            t.rank = 1;
            if (e->child_count == 0) return t;
            AetherType el = aetherTypeOf(e->children[0], env);
            for (int i = 1; i < e->child_count && el.kind == AETHER_T_INT; i++) {
                AetherType o = aetherTypeOf(e->children[i], env);
                if (o.kind == AETHER_T_REAL) el = o;
            }
            if (el.kind == AETHER_T_ARRAY) {
                el.rank += 1;
                return el;
            }
            t.elem = el.kind;
            t.name = el.name;
            return t;
        }
        case AST_NEW:
            return (e->token && e->token->value) ? mkNamed(AETHER_T_RECORD, e->token->value)
                                                 : mk(AETHER_T_RECORD);
        case AST_FORMATTED_EXPR:
            return mk(AETHER_T_TEXT);
        case AST_ASSIGN:
            return aetherTypeOf(e->left, env);
        default:
            return mk(AETHER_T_UNKNOWN);
    }
}

/* The Aether type name of an expression with no environment (literals,
 * builtin calls, operators over those), for a hint; NULL when unknown. A Char
 * reads as Text, the only character type a program can write. Used by the
 * parser's TYPE-001 "cannot infer" hint (W6-06), before any pass has run. */
const char *aetherHintTypeName(const AST *e, char *buf, size_t n) {
    AetherType t = aetherTypeOf(e, NULL);
    if (t.kind == AETHER_T_CHAR) t.kind = AETHER_T_TEXT;
    if (t.kind == AETHER_T_ARRAY && t.elem == AETHER_T_CHAR) t.elem = AETHER_T_TEXT;
    if (t.kind == AETHER_T_UNKNOWN || t.kind == AETHER_T_VOID || t.kind == AETHER_T_NIL)
        return NULL;
    if (t.kind == AETHER_T_ARRAY && t.elem == AETHER_T_UNKNOWN) return NULL;
    if ((t.kind == AETHER_T_RECORD || t.kind == AETHER_T_HANDLE) && !t.name) return NULL;
    return aetherTypeFormat(t, buf, n);
}

/* ------------------------------------------------------------------ */
/* The walker                                                          */
/* ------------------------------------------------------------------ */

typedef struct {
    AetherTypeEnv env;
    const AetherTypedVisitor *v;
} Walker;

static AetherUse useOf(AetherUseKind k) {
    AetherUse u;
    memset(&u, 0, sizeof(u));
    u.kind = k;
    return u;
}

static AetherUse sinkUse(AetherType want, const char *label) {
    AetherUse u = useOf(AETHER_USE_SINK);
    u.want = want;
    u.sinkLabel = label;
    return u;
}

static void walkExpr(Walker *w, AST *e, AetherUse use);
static void walkStmt(Walker *w, AST *s);

static void emitSink(Walker *w, const AST *site, AST *value, AetherUse use) {
    if (w->v->onSink && value && use.kind == AETHER_USE_SINK)
        w->v->onSink(w->v->ctx, site, value, &use, &w->env);
}

static void walkValue(Walker *w, const AST *site, AST *value, AetherUse use) {
    if (!value || astNoRoomFor(value)) return;
    emitSink(w, site, value, use);
    walkExpr(w, value, use);
}

static int isWriteCall(const AST *e) {
    return e && (e->type == AST_WRITE || e->type == AST_WRITELN);
}

/* D68: a map builtin's value argument is a sink of the map's value type. */
static int walkMapCallArgs(Walker *w, AST *e, AetherUse use) {
    const char *name = callName(e);
    if (e->type != AST_PROCEDURE_CALL || e->left || !name || strncmp(name, "aether_map_", 11) != 0)
        return 0;
    if (!strcmp(name, "aether_map_of")) {
        AetherType vt = mk(AETHER_T_UNKNOWN);
        if (use.kind == AETHER_USE_SINK && use.want.kind == AETHER_T_MAP) vt = mapValueType(use.want);
        for (int i = 0; i < e->child_count; i++) {
            AST *a = e->children[i];
            if (!a) continue;
            if (i >= 2 && i % 2 == 0 && vt.kind != AETHER_T_UNKNOWN)
                walkValue(w, e, a, sinkUse(vt, "map-literal"));
            else
                walkExpr(w, a, useOf(AETHER_USE_OTHER));
        }
        return 1;
    }
    AetherType vt = e->child_count >= 1 ? mapValueType(aetherTypeOf(e->children[0], &w->env))
                                        : mk(AETHER_T_UNKNOWN);
    for (int i = 0; i < e->child_count; i++) {
        AST *a = e->children[i];
        if (!a) continue;
        if (i == 2 && vt.kind != AETHER_T_UNKNOWN && !strcmp(name, "aether_map_set"))
            walkValue(w, e, a, sinkUse(vt, "map-value"));
        else if (i == 2 && vt.kind != AETHER_T_UNKNOWN && !strcmp(name, "aether_map_get_or"))
            walkValue(w, e, a, sinkUse(vt, "map-default"));
        else
            walkExpr(w, a, useOf(AETHER_USE_BUILTIN_ARG));
    }
    return 1;
}

static void walkCallArgs(Walker *w, AST *e, AetherUse use) {
    if (walkMapCallArgs(w, e, use)) return;
    const AST *fn = (e->type == AST_PROCEDURE_CALL) ? lookupCallee(e, &w->env) : NULL;
    AetherType params[64];
    int np = fn ? functionParamTypes(fn, params, 64) : 0;
    const char *name = callName(e);
    if (e->left && !(e->child_count > 0 && e->children[0] == e->left))
        walkExpr(w, e->left, useOf(AETHER_USE_OTHER));
    for (int i = 0; i < e->child_count; i++) {
        AST *a = e->children[i];
        if (!a) continue;
        if (isWriteCall(e)) {
            walkExpr(w, a, useOf(AETHER_USE_PRINT));
        } else if (fn) {
            if (i < np) walkValue(w, e, a, sinkUse(params[i], "arg"));
            else walkExpr(w, a, useOf(AETHER_USE_CALL_ARG));
        } else if (!e->left && builtinParamSpecType(name, i, &params[0])) {
            walkValue(w, e, a, sinkUse(params[0], "builtin-param"));
        } else {
            AetherTypeKind k = builtinParamKind(name, i);
            if (k != AETHER_T_UNKNOWN) walkValue(w, e, a, sinkUse(mk(k), "builtin-arg"));
            else walkExpr(w, a, useOf(AETHER_USE_BUILTIN_ARG));
        }
    }
}

static void walkExprInner(Walker *w, AST *e, AetherUse use);

static void walkExpr(Walker *w, AST *e, AetherUse use) {
    if (!e || astNoRoomFor(e)) return;
    if (w->v->onExpr) w->v->onExpr(w->v->ctx, e, &use, &w->env);
    walkExprInner(w, e, use);
    if (w->v->onExprPost) w->v->onExprPost(w->v->ctx, e, &use, &w->env);
}

static void walkExprInner(Walker *w, AST *e, AetherUse use) {
    switch (e->type) {
        case AST_BINARY_OP: {
            TokenType tt = e->token ? e->token->type : TOKEN_UNKNOWN;
            AetherUse child;
            switch (tt) {
                case TOKEN_PLUS:
                case TOKEN_MINUS: {
                    AetherType self = aetherTypeOf(e, &w->env);
                    if (tt == TOKEN_PLUS && self.kind == AETHER_T_TEXT) child = useOf(AETHER_USE_PRINT);
                    else if (tt == TOKEN_PLUS && self.kind == AETHER_T_ARRAY) child = useOf(AETHER_USE_OTHER);
                    else child = use; /* a +/- chain carries its parent's use */
                    break;
                }
                case TOKEN_MUL: child = useOf(AETHER_USE_MUL); break;
                case TOKEN_SLASH: child = useOf(AETHER_USE_DIV); break;
                case TOKEN_INT_DIV: child = useOf(AETHER_USE_INT_DIV); break;
                case TOKEN_MOD: child = useOf(AETHER_USE_MOD); break;
                case TOKEN_EQUAL: case TOKEN_NOT_EQUAL: case TOKEN_LESS: case TOKEN_LESS_EQUAL:
                case TOKEN_GREATER: case TOKEN_GREATER_EQUAL:
                    child = useOf(AETHER_USE_COMPARE);
                    break;
                default: child = useOf(AETHER_USE_OTHER); break;
            }
            /* The upper bound of a lowered `loop i in a..b` is the right
             * operand of the loop's `i < b` / `i > b` test. */
            if (child.kind == AETHER_USE_COMPARE && aetherAstIsRangeBound(e->right)) {
                walkExpr(w, e->left, child);
                walkExpr(w, e->right, useOf(AETHER_USE_RANGE_BOUND));
                return;
            }
            walkExpr(w, e->left, child);
            walkExpr(w, e->right, child);
            return;
        }
        case AST_UNARY_OP:
            if (e->token && e->token->type == TOKEN_NOT) walkExpr(w, e->left, useOf(AETHER_USE_OTHER));
            else walkExpr(w, e->left, use);
            return;
        case AST_TERNARY:
            walkExpr(w, e->left, useOf(AETHER_USE_CONDITION));
            walkExpr(w, e->right, use);
            walkExpr(w, e->extra, use);
            return;
        case AST_PROCEDURE_CALL:
        case AST_WRITE:
        case AST_WRITELN:
            walkCallArgs(w, e, use);
            return;
        case AST_ARRAY_ACCESS:
            walkExpr(w, e->left, useOf(AETHER_USE_OTHER));
            for (int i = 0; i < e->child_count; i++) walkExpr(w, e->children[i], useOf(AETHER_USE_INDEX));
            return;
        case AST_FIELD_ACCESS:
            walkExpr(w, e->left, useOf(AETHER_USE_OTHER));
            return; /* right is the field name */
        case AST_ARRAY_LITERAL: {
            AetherUse child = useOf(AETHER_USE_OTHER);
            if (use.kind == AETHER_USE_SINK && use.want.kind == AETHER_T_ARRAY) {
                AetherType el = use.want;
                if (el.rank > 1) el.rank--;
                else {
                    AetherType s = mk(use.want.elem);
                    s.name = use.want.name;
                    el = s;
                }
                /* `[1, 2, 3.5, 4]` for an Int[]: the literal is a Real[], which
                 * the binding's TYPE-001 already says; a NARROW-001 for every
                 * element, at the wrong lines, buried it (the campaign,
                 * 2026-12-16). */
                AetherType lit = aetherTypeOf(e, &w->env);
                bool realLit = lit.kind == AETHER_T_ARRAY && lit.elem == AETHER_T_REAL && lit.rank == use.want.rank &&
                               use.want.elem == AETHER_T_INT;
                if (el.kind != AETHER_T_UNKNOWN && !realLit) child = sinkUse(el, "element");
            }
            for (int i = 0; i < e->child_count; i++) walkValue(w, e, e->children[i], child);
            return;
        }
        case AST_NEW:
            /* `new T { f: v, ... }`: extra holds ASSIGN(':') field initializers. */
            if (e->extra) {
                const char *rec = e->token ? e->token->value : NULL;
                for (int i = 0; i < e->extra->child_count; i++) {
                    AST *fi = e->extra->children[i];
                    if (fi && fi->type == AST_ASSIGN && fi->left && fi->left->token) {
                        AetherType ft = recordFieldType(rec, fi->left->token->value);
                        walkValue(w, fi, fi->right,
                                  ft.kind != AETHER_T_UNKNOWN ? sinkUse(ft, "field-init")
                                                              : useOf(AETHER_USE_OTHER));
                    } else {
                        walkStmt(w, fi);
                    }
                }
            }
            for (int i = 0; i < e->child_count; i++) walkExpr(w, e->children[i], useOf(AETHER_USE_CALL_ARG));
            return;
        case AST_FORMATTED_EXPR:
            walkExpr(w, e->left, useOf(AETHER_USE_PRINT));
            return;
        case AST_ASSIGN:
            walkStmt(w, e);
            return;
        default:
            walkExpr(w, e->left, useOf(AETHER_USE_OTHER));
            walkExpr(w, e->right, useOf(AETHER_USE_OTHER));
            walkExpr(w, e->extra, useOf(AETHER_USE_OTHER));
            for (int i = 0; i < e->child_count; i++) walkExpr(w, e->children[i], useOf(AETHER_USE_OTHER));
            return;
    }
}

static void bindDecl(Walker *w, AST *d, AetherType t) {
    for (int i = 0; i < d->child_count; i++) {
        AST *v = d->children[i];
        if (v && v->type == AST_VARIABLE && v->token && v->token->value)
            envBind(&w->env, v->token->value, t);
    }
}

static void walkFunction(Walker *w, AST *fn) {
    if (!fn->right && !fn->extra) return; /* forward declaration */
    AetherTypeEnv saved = w->env;
    AetherType ret = functionReturnType(fn);
    const char *name = fn->token ? fn->token->value : NULL;
    const char *dot = name ? strrchr(name, '.') : NULL;
    char selfBuf[256];
    envPush(&w->env);
    w->env.ret = ret;
    w->env.function = fn;
    w->env.selfClass = NULL;
    for (int i = 0; i < fn->child_count; i++) {
        AST *p = fn->children[i];
        if (p && p->type == AST_VAR_DECL) bindDecl(w, p, declTypeOf(p));
    }
    if (dot) {
        size_t n = (size_t)(dot - name);
        if (n < sizeof(selfBuf)) {
            memcpy(selfBuf, name, n);
            selfBuf[n] = '\0';
            if (indexGet(&g_records, selfBuf)) {
                /* The receiver's name is stable for the walk: index it. */
                const AST *rec = indexGet(&g_records, selfBuf);
                for (int i = 0; i < g_records.count; i++)
                    if (g_records.items[i].node == rec) w->env.selfClass = g_records.items[i].name;
            }
        }
    }
    AST *body = (fn->type == AST_FUNCTION_DECL) ? fn->extra : fn->right;
    if (!body) body = fn->extra ? fn->extra : fn->right;
    walkStmt(w, body);
    envPop(&w->env);
    w->env.ret = saved.ret;
    w->env.function = saved.function;
    w->env.selfClass = saved.selfClass;
}

static void walkStmt(Walker *w, AST *s) {
    if (!s || astNoRoomFor(s)) return;
    switch (s->type) {
        case AST_PROGRAM:
            walkStmt(w, s->right);
            walkStmt(w, astOwnLeft(s));
            return;
        case AST_BLOCK:
            for (int i = 0; i < s->child_count; i++) walkStmt(w, s->children[i]);
            return;
        case AST_COMPOUND:
            envPush(&w->env);
            for (int i = 0; i < s->child_count; i++) walkStmt(w, s->children[i]);
            envPop(&w->env);
            return;
        case AST_VAR_DECL: {
            AetherType t = declTypeOf(s);
            if (s->left) {
                /* A range loop's hidden counters (its low bound, its upper
                 * bound since D83, a run-time step) are range-bound uses. */
                if (aetherAstIsRangeBound(s->left)) walkExpr(w, s->left, useOf(AETHER_USE_RANGE_BOUND));
                else if (aetherAstDeclHasExplicitType(s)) walkValue(w, s, s->left, sinkUse(t, "let"));
                else walkExpr(w, s->left, useOf(AETHER_USE_INFERRED));
            }
            bindDecl(w, s, t);
            if (w->v->onDecl) w->v->onDecl(w->v->ctx, s, &w->env);
            return;
        }
        case AST_CONST_DECL: {
            if (s->left) {
                if (s->right) walkValue(w, s, s->left, sinkUse(declTypeOf(s), "const"));
                else walkExpr(w, s->left, useOf(AETHER_USE_INFERRED));
            }
            if (s->token && s->token->value)
                envBind(&w->env, s->token->value,
                        s->right ? declTypeOf(s) : aetherTypeOf(s->left, &w->env));
            return;
        }
        case AST_TYPE_DECL:
            if (s->left && s->left->type == AST_RECORD_TYPE) {
                for (int i = 0; i < s->left->child_count; i++) {
                    AST *f = s->left->children[i];
                    if (f && f->type == AST_VAR_DECL && f->left)
                        walkValue(w, f, f->left, sinkUse(declTypeOf(f), "field-default"));
                }
            }
            return;
        case AST_FUNCTION_DECL:
        case AST_PROCEDURE_DECL:
            walkFunction(w, s);
            return;
        case AST_ASSIGN: {
            AetherType lt = aetherTypeOf(s->left, &w->env);
            TokenType op = s->token ? s->token->type : TOKEN_ASSIGN;
            /* lvalue: only its index expressions are values */
            if (s->left && s->left->type == AST_ARRAY_ACCESS) {
                walkExpr(w, s->left->left, useOf(AETHER_USE_OTHER));
                for (int i = 0; i < s->left->child_count; i++)
                    walkExpr(w, s->left->children[i], useOf(AETHER_USE_INDEX));
            } else if (s->left && s->left->type == AST_FIELD_ACCESS) {
                /* The target itself, so a rule can check the field name. */
                if (w->v->onExpr) {
                    AetherUse u = useOf(AETHER_USE_OTHER);
                    w->v->onExpr(w->v->ctx, s->left, &u, &w->env);
                }
                walkExpr(w, s->left->left, useOf(AETHER_USE_OTHER));
            }
            /* `n += x`: the value is a sink too (NARROW-001 judges it). */
            if (op != TOKEN_ASSIGN && lt.kind != AETHER_T_UNKNOWN)
                emitSink(w, s, s->right, sinkUse(lt, "compound"));
            if (op == TOKEN_ASSIGN && lt.kind != AETHER_T_UNKNOWN)
                walkValue(w, s, s->right, sinkUse(lt, "assign"));
            else if (op == TOKEN_ASSIGN)
                walkExpr(w, s->right, useOf(AETHER_USE_OTHER));
            else if (op == TOKEN_MUL)
                walkExpr(w, s->right, useOf(AETHER_USE_MUL));
            else if (op == TOKEN_SLASH)
                walkExpr(w, s->right, useOf(AETHER_USE_DIV));
            else if (op == TOKEN_MOD)
                walkExpr(w, s->right, useOf(AETHER_USE_MOD));
            else
                walkExpr(w, s->right, lt.kind != AETHER_T_UNKNOWN ? sinkUse(lt, "compound")
                                                                  : useOf(AETHER_USE_OTHER));
            return;
        }
        case AST_RETURN:
            if (s->left) {
                if (w->env.ret.kind != AETHER_T_UNKNOWN && w->env.ret.kind != AETHER_T_VOID)
                    walkValue(w, s, s->left, sinkUse(w->env.ret, "ret"));
                else
                    walkExpr(w, s->left, useOf(w->env.ret.kind == AETHER_T_VOID ? AETHER_USE_VOID_RET
                                                                                : AETHER_USE_OTHER));
            }
            return;
        case AST_IF:
            walkExpr(w, s->left, useOf(AETHER_USE_CONDITION));
            walkStmt(w, s->right);
            walkStmt(w, s->extra);
            return;
        case AST_WHILE:
        case AST_REPEAT:
            walkExpr(w, s->left, useOf(AETHER_USE_CONDITION));
            walkStmt(w, s->right);
            for (int i = 0; i < s->child_count; i++) walkStmt(w, s->children[i]);
            return;
        case AST_EXPR_STMT:
            walkExpr(w, s->left, useOf(AETHER_USE_NONE));
            for (int i = 0; i < s->child_count; i++) walkExpr(w, s->children[i], useOf(AETHER_USE_NONE));
            return;
        case AST_PROCEDURE_CALL:
        case AST_WRITE:
        case AST_WRITELN:
        case AST_BINARY_OP:
        case AST_UNARY_OP:
        case AST_VARIABLE:
        case AST_NUMBER:
        case AST_STRING:
        case AST_ARRAY_ACCESS:
        case AST_FIELD_ACCESS:
        case AST_TERNARY:
            walkExpr(w, s, useOf(AETHER_USE_NONE));
            return;
        default:
            walkStmt(w, astOwnLeft(s));
            walkStmt(w, s->right);
            walkStmt(w, s->extra);
            for (int i = 0; i < s->child_count; i++) walkStmt(w, s->children[i]);
            return;
    }
}

void aetherTypedWalk(AST *root, const AetherTypedVisitor *visitor) {
    Walker w;
    memset(&w, 0, sizeof(w));
    w.v = visitor;
    indexFree(&g_records);
    indexFree(&g_functions);
    indexFree(&g_globals);
    int modules = aetherGetLoadedModuleCount();
    for (int i = 0; i < modules; i++) {
        g_indexedUnit = aetherGetModuleAST(i);
        indexProgram(g_indexedUnit, 1);
    }
    g_indexedUnit = root;
    indexProgram(root, 1);
    g_indexedUnit = NULL;
    for (int i = 0; i < modules; i++) {
        AST *m = aetherGetModuleAST(i);
        if (!m || m == root) continue;
        /* A rule's diagnostic names the module's file, not the importer's. */
        const char *path = aetherGetModulePath(i);
        const char *saved = path ? aetherSemanticSwapReportPath(path) : NULL;
        g_walkedUnit = m;
        walkStmt(&w, m);
        if (path) aetherSemanticSwapReportPath(saved);
    }
    g_walkedUnit = root;
    walkStmt(&w, root);
    g_walkedUnit = NULL;
    free(w.env.items);
    free(w.env.marks);
    indexFree(&g_records);
    indexFree(&g_functions);
    indexFree(&g_globals);
}

/* ------------------------------------------------------------------ */
/* Rules hosted on the oracle (release L1)                             */
/* ------------------------------------------------------------------ */

/* The first rules on the typed pass. Each judges a POSITIVE static type only:
 * an operand the oracle cannot type is never reported. They run after rea's
 * semantic pass and the AETHER_EXPERIMENT arms (an arm may rewrite `/`). */

typedef struct {
    int reported;
    int fileLines[32]; /* W4-32: a forward declaration repeats its params */
    int fileLineCount;
    const AST *voidSaid; /* the last call reported as a value that returns nothing */
    const AST *rowsSaid; /* a literal told once: Text[][] rows, or `[xs, v]` */
} RuleCtx;

static void compareSourceLine(int line, char *buf, size_t n);

static int nodeLine(const AST *n);

/* JavaScript's `(totals[name] || 0) + pts`, the default for a key that is not
 * there yet, on line `line`: `get(totals, name, 0)` into `out` and the text as
 * written into `what`. It drew two TYPE-001s, "`+` needs numbers ... to count a
 * Bool" and "`||` joins two Bools ... compare it first" (a model tester's
 * JavaScript series, walked ahead of round 1189). */
static bool jsKeyDefault(int line, char *out, size_t n, char *what, size_t wn) {
    const char *s = aetherGetLastSource();
    if (!s || line < 1) return false;
    for (int l = 1; l < line && s; l++) {
        s = strchr(s, '\n');
        if (s) s++;
    }
    if (!s) return false;
    const char *le = strchr(s, '\n');
    if (!le) le = s + strlen(s);
    for (const char *o = s; o + 2 <= le; o++) {
        if (o[0] != '|' || o[1] != '|') continue;
        const char *r = o;
        while (r > s && r[-1] == ' ') r--;
        if (r <= s || r[-1] != ']') continue;
        int d = 0;
        const char *lb = r - 1;
        for (; lb >= s; lb--) {
            if (*lb == ']') d++;
            else if (*lb == '[' && --d == 0) break;
        }
        if (lb < s || d != 0) continue;
        const char *m0 = lb;
        while (m0 > s && (isalnum((unsigned char)m0[-1]) || m0[-1] == '_')) m0--;
        if (m0 == lb || lb - m0 > 40 || isdigit((unsigned char)*m0)) continue;
        const char *d0 = o + 2;
        while (d0 < le && *d0 == ' ') d0++;
        const char *d1 = d0;
        if (d1 < le && *d1 == '"') {
            d1++;
            while (d1 < le && *d1 != '"') d1++;
            if (d1 >= le) continue;
            d1++;
        } else if (d1 + 1 < le && (!strncmp(d1, "[]", 2) || !strncmp(d1, "{}", 2))) {
            d1 += 2;
        } else {
            if (d1 < le && *d1 == '-') d1++;
            while (d1 < le && (isdigit((unsigned char)*d1) || *d1 == '.')) d1++;
        }
        if (d1 == d0 || d1 - d0 > 30) continue;
        int kl = (int)(r - 1 - (lb + 1));
        if (kl <= 0 || kl > 60) continue;
        snprintf(out, n, "get(%.*s, %.*s, %.*s)", (int)(lb - m0), m0, kl, lb + 1, (int)(d1 - d0), d0);
        snprintf(what, wn, "%.*s[%.*s] || %.*s", (int)(lb - m0), m0, kl, lb + 1, (int)(d1 - d0), d0);
        return true;
    }
    return false;
}

static void ruleReport(RuleCtx *c, const AST *at, const char *detail) {
    int line = nodeLine(at);
    aetherSemanticReportCoded("TYPE-001", "type", line > 0 ? line : 1, detail, 1);
    c->reported++;
}

/* int(x) / real(x) and their cast spellings, one argument. */
static const char *numberCastName(const AST *e) {
    const char *n = callName(e);
    if (!n || e->type != AST_PROCEDURE_CALL || e->child_count != 1) return NULL;
    if (!strcasecmp(n, "int") || !strcasecmp(n, "toint")) return "int";
    if (!strcasecmp(n, "real") || !strcasecmp(n, "double") || !strcasecmp(n, "todouble") ||
        !strcasecmp(n, "float") || !strcasecmp(n, "tofloat"))
        return "real";
    return NULL;
}

/* W4-19: a statically Real value where only an Int works. `/` is always real
 * division, so `n / 10 % 10`, `int_to_text(a / b)` and `s[n / 2]` compiled and
 * then stopped with an uncoded VM error ("Operands for 'mod' must be
 * integers", "IntToStr requires an integer-compatible argument", "String/Char
 * index must be an integer"). A Real into an Int `let`/assign/ret/argument
 * keeps its D1 sink truncation (NARROW-001) and is not judged here. Off while
 * an AETHER_EXPERIMENT div arm owns `/`. */
/* The source line with each `/` inside `[...]` written `div`: Go's and C's
 * `sorted[n/2]` and `buckets[m/10*10]`, where `/` is an integer quotient
 * (a model tester's second Go series, walked ahead of round 1008: the hint
 * named `a div b` and not the line). False when no `/` is inside brackets. */
static int bracketDivLine(int line, char *out, size_t n) {
    char src[400];
    compareSourceLine(line, src, sizeof(src));
    const char *b = src;
    while (*b == ' ' || *b == '\t') b++;
    /* the bracket contents that hold a `/`, each written with `div` wherever
     * it stands on the line (`get(buckets, m/10*10, 0)` too) */
    const char *seg[6];
    int segLen[6], ns = 0;
    for (const char *c = b; *c && ns < 6; c++) {
        if (*c == '"') {
            for (c++; *c && *c != '"'; c++)
                if (*c == '\\' && c[1]) c++;
            if (!*c) break;
            continue;
        }
        if (*c != '[') continue;
        int d = 1, slash = 0;
        const char *e = c + 1;
        for (; *e && d > 0; e++) {
            if (*e == '[') d++;
            else if (*e == ']') d--;
            else if (*e == '/' && e[1] != '/') slash = 1;
        }
        if (d != 0) break;
        if (slash && e - c - 2 > 0 && e - c - 2 < 80) {
            seg[ns] = c + 1;
            segLen[ns++] = (int)(e - c - 2);
        }
    }
    if (ns == 0) return 0;
    size_t o = 0;
    int changed = 0;
    for (const char *c = b; *c && o + 8 < n;) {
        if (*c == '/' && c[1] == '/') break;
        int k = 0;
        for (; k < ns; k++)
            if (!strncmp(c, seg[k], (size_t)segLen[k])) break;
        if (k < ns) {
            for (const char *q = c; q < c + segLen[k] && o + 8 < n; q++) {
                if (*q == '/') {
                    while (o > 0 && out[o - 1] == ' ') o--;
                    memcpy(out + o, " div ", 5);
                    o += 5;
                    while (q[1] == ' ') q++;
                    changed = 1;
                } else {
                    out[o++] = *q;
                }
            }
            c += segLen[k];
            continue;
        }
        out[o++] = *c++;
    }
    while (o > 0 && (out[o - 1] == ' ' || out[o - 1] == '\r')) o--;
    out[o] = '\0';
    return changed && o + 8 < n;
}

/* `buckets[k] += 1;` on a map whose values are Int or Real, told as
 * `buckets[k] = get(buckets, k, 0) + 1;`: `+=` on a new key stops the program
 * (a model tester's second Go series, round 1040: the told `div` line ran into
 * AETH-RUNTIME-MAP-KEY). `mt` is the map's type, `Map[Int, Int]`. */
static int mapIncrementTold(const char *line, const char *mt, char *out, size_t n) {
    const char *vt = mt ? strrchr(mt, ',') : NULL;
    if (!vt) return 0;
    vt++;
    while (*vt == ' ') vt++;
    const char *def = !strncmp(vt, "Int]", 4) ? "0" : !strncmp(vt, "Real]", 5) ? "0.0" : NULL;
    if (!def) return 0;
    const char *a = line;
    while (*a == ' ' || *a == '\t') a++;
    const char *ne = a;
    while (isalnum((unsigned char)*ne) || *ne == '_') ne++;
    if (ne == a || *ne != '[') return 0;
    const char *ks = ne + 1, *ke = ks;
    int d = 1;
    for (; *ke && d > 0; ke++) {
        if (*ke == '[') d++;
        else if (*ke == ']') d--;
    }
    if (d != 0) return 0;
    ke--; /* at the `]` */
    const char *op = ke + 1;
    while (*op == ' ') op++;
    if ((op[0] != '+' && op[0] != '-') || op[1] != '=') return 0;
    const char *es = op + 2;
    while (*es == ' ') es++;
    const char *ee = strchr(es, ';');
    if (!ee || ee == es) return 0;
    for (const char *r = ee + 1; *r; r++)
        if (*r != ' ' && *r != '\t' && *r != '\r') return 0;
    while (ee > es && ee[-1] == ' ') ee--;
    int simple = 1;
    for (const char *c = es; c < ee; c++)
        if (!(isalnum((unsigned char)*c) || *c == '_' || *c == '.')) simple = 0;
    int paren = op[0] == '-' && !simple;
    int w = snprintf(out, n, "%.*s[%.*s] = get(%.*s, %.*s, %s) %c %s%.*s%s;", (int)(ne - a), a, (int)(ke - ks), ks,
                     (int)(ne - a), a, (int)(ke - ks), ks, def, op[0], paren ? "(" : "", (int)(ee - es), es,
                     paren ? ")" : "");
    return w > 0 && (size_t)w < n;
}

/* Whether `e` holds a `/` anywhere: `sorted[n/2-1]` is a `-` over a `/`. */
static int holdsSlash(const AST *e) {
    if (!e || astNoRoomFor(e)) return 0;
    if (e->type == AST_BINARY_OP && e->token && e->token->type == TOKEN_SLASH) return 1;
    if (e->type != AST_BINARY_OP && e->type != AST_UNARY_OP) return 0;
    for (int i = 0; i < e->child_count; i++)
        if (holdsSlash(e->children[i])) return 1;
    return holdsSlash(astOwnLeft(e)) || holdsSlash(e->right);
}

static void reportRealInIntPosition(RuleCtx *c, const AST *at, const char *where) {
    char detail[700];
    /* `div` is the fix only for a quotient; `x % y` on two Real variables
     * needs a conversion, not a different division. */
    int quotient = at && at->type == AST_BINARY_OP && at->token && at->token->type == TOKEN_SLASH;
    char fixed[400];
    int line = nodeLine(at);
    static PSCAL_THREAD_LOCAL int lastDivLine = 0;
    static PSCAL_THREAD_LOCAL char lastDivText[400];
    if (!strcmp(where, "an index") && line > 0 && holdsSlash(at) && bracketDivLine(line, fixed, sizeof(fixed))) {
        /* the line once: `sorted[n/2-1]+sorted[n/2]` is two indexes */
        if (line == lastDivLine && !strcmp(fixed, lastDivText)) {
            c->reported++;
            return;
        }
        lastDivLine = line;
        snprintf(lastDivText, sizeof(lastDivText), "%s", fixed);
        snprintf(detail, sizeof(detail),
                 "this value is Real, and an index needs an Int: `/` is real division and `div` the integer "
                 "quotient, so line %d is `%s`.", line, fixed);
    } else if (quotient)
        snprintf(detail, sizeof(detail),
                 "this value is Real, and %s needs an Int: write `a div b` for an integer "
                 "quotient (`/` is real division), or trunc(x).",
                 where);
    else
        snprintf(detail, sizeof(detail),
                 "this value is Real, and %s needs an Int: convert it with trunc(x) or "
                 "round(x).",
                 where);
    ruleReport(c, at, detail);
}

static int realRulesOn(void) {
    return aetherExperiment()->div == AETHER_DIV_CURRENT;
}

/* W4-17: a value whose type the oracle knows, stored where a different type is
 * declared. `fn g() -> Text { ret 5; }`, `xs[0] = "z"` on an Int[], a `Q`
 * passed for a `P` parameter and `let a: A = new B { ... }` all compiled; the
 * VM then stored the wrong value (a record read by slot handed back B's data
 * through A's field) or stopped later with an uncoded "Type mismatch". Only
 * an outright MISMATCH is judged: Int into Real widens, Real into Int keeps
 * its D1 truncation (NARROW-001), and anything the oracle cannot type passes. */
static const char *sinkWhere(const char *label) {
    if (!label) return NULL;
    if (!strcmp(label, "let") || !strcmp(label, "const")) return "this binding is declared";
    if (!strcmp(label, "assign")) return "the assignment target is";
    if (!strcmp(label, "ret")) return "the function returns";
    if (!strcmp(label, "arg") || !strcmp(label, "builtin-param")) return "this parameter is";
    if (!strcmp(label, "element")) return "the array's elements are";
    if (!strcmp(label, "field-init")) return "this field is";
    if (!strcmp(label, "map-value") || !strcmp(label, "map-literal") ||
        !strcmp(label, "map-default"))
        return "the map's values are";
    return NULL;
}

static int isMapLiteralCall(const AST *e) {
    const char *n = callName(e);
    return e && e->type == AST_PROCEDURE_CALL && !e->left && n && !strcmp(n, "aether_map_of");
}

static VarType varTypeOfOracle(AetherType t) {
    switch (t.kind) {
        case AETHER_T_INT: return TYPE_INT64;
        case AETHER_T_REAL: return TYPE_DOUBLE;
        case AETHER_T_TEXT: case AETHER_T_CHAR: return TYPE_UNICODE_STRING;
        case AETHER_T_BOOL: return TYPE_BOOLEAN;
        case AETHER_T_ARRAY: return TYPE_ARRAY;
        case AETHER_T_MAP: return TYPE_MAP;
        case AETHER_T_RECORD: return TYPE_POINTER;
        default: return TYPE_UNKNOWN;
    }
}

/* D68: a map literal bound to a declared map type stores that value type
 * (aether_map_of's first argument), so `{}` and Int values into a Real map
 * are typed by the declaration. */
static void fixMapLiteralCode(const AST *value, AetherType want) {
    if (!isMapLiteralCall(value) || want.kind != AETHER_T_MAP || !want.name) return;
    VarType vt = varTypeOfOracle(mapValueType(want));
    if (vt == TYPE_UNKNOWN || value->child_count < 1 || !value->children[0]) return;
    AST *code = value->children[0];
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", (int)vt);
    if (code->token) {
        free(code->token->value);
        code->token->value = strdup(buf);
        code->token->length = strlen(buf);
    }
    code->i_val = (int)vt;
}

static int isTupleSlotAssign(const AST *site);

/* The conversion between two scalar types. One list for every pair
 * ("int_to_text, parse_int, int, ...") left the reader to find the call that
 * fits, and for a Bool into Text there is none (a model tester's hundred and
 * twelfth round, 2026-12-02). */
static const char *scalarConversionAdvice(AetherTypeKind want, AetherTypeKind have) {
    static const struct {
        AetherTypeKind want, have;
        const char *advice;
    } rows[] = {
        { AETHER_T_INT, AETHER_T_BOOL, "Write `int(b)` for 1 or 0, or fix the declaration." },
        { AETHER_T_INT, AETHER_T_TEXT, "Write `parse_int(t)`, or `try_parse_int(t)` to check it, or "
                                       "fix the declaration." },
        { AETHER_T_REAL, AETHER_T_BOOL, "Write `real(b)` for 1.0 or 0.0, or fix the declaration." },
        { AETHER_T_REAL, AETHER_T_TEXT, "Write `parse_float(t)`, or `try_parse_real(t)` to check it, "
                                        "or fix the declaration." },
        { AETHER_T_BOOL, AETHER_T_INT, "Compare it, `n != 0`, or fix the declaration." },
        { AETHER_T_BOOL, AETHER_T_REAL, "Compare it, `x != 0.0`, or fix the declaration." },
        { AETHER_T_BOOL, AETHER_T_TEXT, "Compare it, `t == \"true\"`, or fix the declaration." },
        { AETHER_T_TEXT, AETHER_T_INT, "Write `int_to_text(n)`, or fix the declaration." },
        { AETHER_T_TEXT, AETHER_T_REAL, "Write `real_to_text(x)`, or `format_float(x, 2)` for two "
                                        "decimals, or fix the declaration." },
        { AETHER_T_TEXT, AETHER_T_BOOL, "Write `if b { \"true\" } else { \"false\" }`, or fix the "
                                        "declaration." },
        /* Go's `ret (n, nil)` in a function declared `-> (Int, Bool)` (a model
         * tester's Go series, checked ahead of round 481): nil is for a
         * record, a list or a handle only. */
        { AETHER_T_BOOL, AETHER_T_NIL, "A Bool is never nil: write `true` or `false` (in a result "
                                       "like `try_parse_int`'s `(Int, Bool)`, `true` says the value "
                                       "is good), or fix the declaration." },
        { AETHER_T_INT, AETHER_T_NIL, "An Int is never nil: write a number, such as `0`, or fix the "
                                      "declaration." },
        { AETHER_T_REAL, AETHER_T_NIL, "A Real is never nil: write a number, such as `0.0`, or fix "
                                       "the declaration." },
        { AETHER_T_TEXT, AETHER_T_NIL, "A Text is never nil: write `\"\"` for none, or fix the "
                                       "declaration." },
    };
    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++)
        if (rows[i].want == want && rows[i].have == have) return rows[i].advice;
    return "Use a value of the declared type, or fix the declaration.";
}

/* The same by the types' names, for the statement scan in semantic.c, or NULL
 * when there is no conversion to name. */
const char *aetherScalarConversionAdvice(const char *want, const char *have) {
    static const struct { const char *name; AetherTypeKind kind; } names[] = {
        { "Int", AETHER_T_INT }, { "Real", AETHER_T_REAL }, { "Bool", AETHER_T_BOOL },
        { "Text", AETHER_T_TEXT },
    };
    const AetherTypeKind *w = NULL, *h = NULL;
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (want && !strcmp(names[i].name, want)) w = &names[i].kind;
        if (have && !strcmp(names[i].name, have)) h = &names[i].kind;
    }
    return w && h && *w != *h ? scalarConversionAdvice(*w, *h) : NULL;
}

/* The text of the call `name(...)` on source line `line`, its arguments as
 * written; 0 when the line does not hold it. */
static int callTextOnLine(int line, const char *name, char *out, size_t n) {
    const char *src = aetherGetLastSource();
    if (!src || line <= 0 || !name || !*name) return 0;
    for (int l = 1; l < line && *src; src++)
        if (*src == '\n') l++;
    const char *end = strchr(src, '\n');
    if (!end) end = src + strlen(src);
    size_t len = strlen(name);
    for (const char *q = src; q + len < end; q++) {
        if (strncmp(q, name, len) || q[len] != '(') continue;
        if (q > src && (isalnum((unsigned char)q[-1]) || q[-1] == '_' || q[-1] == '.')) continue;
        int depth = 0;
        char inStr = 0;
        for (const char *r = q + len; r < end; r++) {
            if (inStr) {
                if (*r == '\\' && r + 1 < end) r++;
                else if (*r == inStr) inStr = 0;
                continue;
            }
            if (*r == '"' || *r == '\'') inStr = *r;
            else if (*r == '(') depth++;
            else if (*r == ')' && --depth == 0) {
                size_t m = (size_t)(r + 1 - q);
                if (m >= n) return 0;
                memcpy(out, q, m);
                out[m] = '\0';
                return 1;
            }
        }
        return 0;
    }
    return 0;
}

/* `doc = try_toon_parse_file(p);` and `let doc: ToonDoc = try_toon_parse_file(p);`:
 * a checked call's pair stored in one name. The message said "the assignment
 * target is Int" (a ToonDoc is an Int to this oracle) and "Take it apart first,
 * `let (a, b) = f();`", which a model could not fit to a name declared before
 * an `fx` block: 31 archived first attempts in the boards of 2026-12-02 and
 * 2026-12-07, 23 of them still failing after their repairs. It now names the
 * call and the target and gives the line. */
static int tryPairIntoOne(RuleCtx *c, const AST *site, const AST *value, const char *label) {
    const char *vn = callName(value);
    if (!vn || !value || value->type != AST_PROCEDURE_CALL || !site || !label) return 0;
    const char *shown = pscalAetherNameForBuiltin(vn);
    if (!shown) shown = vn;
    if (!strncasecmp(shown, "aether_", 7)) shown += 7;
    if (strncmp(shown, "try_", 4) != 0) return 0;
    const char *target = NULL;
    int isLet = !strcmp(label, "let");
    if (!strcmp(label, "assign") && site->type == AST_ASSIGN && site->left &&
        site->left->type == AST_VARIABLE && site->left->token)
        target = site->left->token->value;
    else if (isLet && site->type == AST_VAR_DECL && site->child_count == 1 && site->children[0] &&
             site->children[0]->type == AST_VARIABLE && site->children[0]->token)
        target = site->children[0]->token->value;
    if (!target || !*target || strlen(target) > 60) return 0;
    int line = nodeLine(value);
    if (line <= 0) line = nodeLine(site);
    char call[300];
    if (!callTextOnLine(line, shown, call, sizeof(call))) snprintf(call, sizeof(call), "%s(...)", shown);
    char detail[400];
    static PSCAL_THREAD_LOCAL char hint[900];
    snprintf(detail, sizeof(detail),
             "type mismatch: `%s` returns a pair, its value and a Bool, and `%s` holds one value.",
             shown, target);
    if (isLet)
        snprintf(hint, sizeof(hint), "take the pair apart where it is declared: `let (%s, %sOk) = %s;` "
                 "(`%sOk` is false when it failed)", target, target, call, target);
    else
        snprintf(hint, sizeof(hint), "take the pair into new names and keep the value: `let (%s2, %sOk) = "
                 "%s; %s = %s2;` (`%sOk` is false when it failed)", target, target, call, target, target,
                 target);
    aetherSemanticSetNextHint(hint);
    aetherSemanticReportCoded("TYPE-001", "type", line > 0 ? line : 1, detail, 1);
    c->reported++;
    return 1;
}

static int callIsKnownVoid(const AST *e, const AetherTypeEnv *env);
static int refusedVoidCall(const AST *e, const AetherTypeEnv *env);

static void ruleSinkMismatch(RuleCtx *c, const AST *site, const AST *value, const AetherUse *use,
                             const AetherTypeEnv *env) {
    fixMapLiteralCode(value, use->want);
    /* A map literal's values are each judged against the value type. */
    if (isMapLiteralCall(value) && use->want.kind == AETHER_T_MAP) return;
    const char *where = sinkWhere(use->sinkLabel);
    if (!where) return;
    if (c->rowsSaid && site == c->rowsSaid && !strcmp(use->sinkLabel, "element")) return;
    if (use->sinkLabel && !strcmp(use->sinkLabel, "assign") && isTupleSlotAssign(site))
        where = "this tuple slot is";
    AetherType have = aetherTypeOf(value, env);
    if (aetherTypeAgreement(use->want, have) != AETHER_AGREE_MISMATCH) return;
    /* `sorted(m)` of a map: ruleSortedMap says what to write instead. */
    if (have.kind == AETHER_T_MAP && value && value->type == AST_PROCEDURE_CALL && value->child_count > 0) {
        const char *sn = callName(value);
        if (sn && strncasecmp(sn, "aether_", 7) == 0) sn += 7;
        if (sn && !strcasecmp(sn, "sorted") && aetherTypeOf(value->children[0], env).kind == AETHER_T_MAP)
            return;
    }
    char want[160], got[160], detail[640];
    aetherTypeFormat(use->want, want, sizeof(want));
    aetherTypeFormat(have, got, sizeof(got));
    int scalars = use->want.kind != AETHER_T_RECORD && use->want.kind != AETHER_T_ARRAY &&
                  have.kind != AETHER_T_RECORD && have.kind != AETHER_T_ARRAY;
    const char *vn = callName(value);
    if (vn && !strcasecmp(vn, "thread_get_status") && have.kind == AETHER_T_BOOL) {
        /* D76: task_status was documented `-> Int` until 2026-10-21. */
        snprintf(detail, sizeof(detail),
                 "type mismatch: %s %s, but task_status returns Bool (true when the task "
                 "succeeded). Declare it Bool, or test it directly: `if task_status(h) { ... }`.",
                 where, want);
        ruleReport(c, value, detail);
        return;
    }
    /* A TOON handle into a scalar: no conversion reaches the data, a getter
     * does (reported by an agent testing 1.0-beta16). */
    if (have.kind == AETHER_T_HANDLE && have.name &&
        (!strcmp(have.name, "ToonDoc") || !strcmp(have.name, "ToonNode")) &&
        (use->want.kind == AETHER_T_TEXT || use->want.kind == AETHER_T_INT ||
         use->want.kind == AETHER_T_REAL || use->want.kind == AETHER_T_BOOL)) {
        int isDoc = !strcmp(have.name, "ToonDoc");
        snprintf(detail, sizeof(detail),
                 "%s %s, but this value is a %s, an opaque TOON handle. Read a value "
                 "through a getter: %s`toon_get_text(root, \"key\")` (or toon_get_int, "
                 "toon_get_real, toon_get_bool).",
                 where, want, have.name,
                 isDoc ? "`let root: ToonNode = toon_root(doc);`, then " : "");
        int line = nodeLine(value);
        aetherSemanticReportCoded("TOON-001", "type", line > 0 ? line : 1, detail, 1);
        c->reported++;
        return;
    }
    /* `let n: Int = write_file(p, s);`: there is nothing to convert. */
    if (have.kind == AETHER_T_VOID && value && value->type == AST_PROCEDURE_CALL) {
        if (c->voidSaid == value) return;
        /* `sorted(show())`: the argument returns nothing, and the call's own rule says so. */
        if (!callIsKnownVoid(value, env))
            for (int i = 0; i < value->child_count; i++)
                if (refusedVoidCall(value->children[i], env)) return;
        const char *shown = vn ? pscalAetherNameForBuiltin(vn) : NULL;
        if (!shown) shown = vn;
        if (shown && strncasecmp(shown, "aether_", 7) == 0) shown += 7;
        snprintf(detail, sizeof(detail),
                 "%s returns nothing, so there is no value to store here: call it as a "
                 "statement, `%s(...);`.",
                 shown ? shown : "this call", shown ? shown : "f");
        ruleReport(c, value, detail);
        return;
    }
    /* A tuple's record name is the front end's own. */
    int tuple = strncmp(got, "__AetherTuple", 13) == 0;
    if (tuple && tryPairIntoOne(c, site, value, use->sinkLabel)) return;
    /* `let m: Map[Text, Int] = [];` (PHP's `array()` mended to a list) and
     * `let xs: Text[] = {};`: the two brackets name the two collections. The
     * empty list has no token of its own, so it was told on line 1, as "?[]"
     * (checked ahead of a model tester's seven hundred and fiftieth round,
     * 2026-12-07). */
    int emptyList = value && value->type == AST_ARRAY_LITERAL && value->child_count == 0;
    const char *collection = NULL;
    if (use->want.kind == AETHER_T_MAP && have.kind == AETHER_T_ARRAY)
        collection = emptyList ? "An empty map is `{}`; `[]` is an empty list."
                               : "A map is written `{\"a\": 1}`, `{}` when empty; `[...]` is a list.";
    else if (use->want.kind == AETHER_T_ARRAY && have.kind == AETHER_T_MAP && isMapLiteralCall(value))
        collection = "A list is written `[\"a\", \"b\"]`, `[]` when empty; `{...}` is a map.";
    /* `let grid: Text[][] = ["..#", "#.."];`: rows written as Text make a
     * Text[], and `grid[r][c]` still reads one character (two of the
     * benchmark's failing first attempts, 2026-12-08). Told once, at the
     * binding's line, and not again for each row. */
    if (!strcmp(use->sinkLabel, "let") && !strcmp(want, "Text[][]") && !strcmp(got, "Text[]") && value &&
        value->type == AST_ARRAY_LITERAL && value->child_count > 0) {
        int rows = 1;
        for (int i = 0; i < value->child_count && rows; i++)
            rows = value->children[i] && value->children[i]->type == AST_STRING;
        char text[400] = "";
        int at = nodeLine(value);
        for (int back = 0; rows && at - back >= 1 && back < 3; back++) {
            compareSourceLine(at - back, text, sizeof(text));
            if (strstr(text, "Text[][]")) { at -= back; break; }
            text[0] = '\0';
        }
        const char *tt = text[0] ? strstr(text, "Text[][]") : NULL;
        const char *ls = text;
        while (*ls == ' ' || *ls == '\t') ls++;
        const char *nm = strncmp(ls, "let ", 4) == 0 ? ls + 4 : NULL;
        size_t nl = 0;
        while (nm && (isalnum((unsigned char)nm[nl]) || nm[nl] == '_')) nl++;
        if (rows && tt && nl && strlen(ls) < 200) {
            char hint[640];
            snprintf(hint, sizeof(hint),
                     "a row written as a Text is one value, so `%.*s` is a `Text[]`, and `%.*s[r][c]` still reads "
                     "row r's character c: line %d is `%.*sText[]%s`.",
                     (int)nl, nm, (int)nl, nm, at, (int)(tt - ls), ls, tt + 8);
            snprintf(detail, sizeof(detail), "type mismatch: %s %s, but this value is %s.", where, want, got);
            aetherSemanticSetNextHint(hint);
            aetherSemanticReportCoded("TYPE-001", "type", at, detail, 1);
            c->reported++;
            c->rowsSaid = value;
            return;
        }
    }
    /* ... and the same grid passed to a function declared with `grid: Text[][]`:
     * its header, when it names Text[][] once. */
    if (!strcmp(use->sinkLabel, "arg") && !strcmp(want, "Text[][]") && !strcmp(got, "Text[]") && site &&
        site->type == AST_PROCEDURE_CALL) {
        const AST *fn = lookupCallee(site, env);
        const char *fname = callName(site);
        int at = fn ? nodeLine(fn) : 0;
        char text[400] = "";
        if (at > 0) compareSourceLine(at, text, sizeof(text));
        const char *tt = strstr(text, "Text[][]");
        const char *ls = text;
        while (*ls == ' ' || *ls == '\t') ls++;
        if (tt && !strstr(tt + 8, "Text[][]") && strncmp(ls, "fn ", 3) == 0 && strlen(ls) < 200 && fname) {
            char hint[640];
            snprintf(hint, sizeof(hint),
                     "a grid of rows written as Text is a `Text[]`, and `grid[r][c]` still reads row r's "
                     "character c: `%s`'s parameter takes it as one, line %d is `%.*sText[]%s`.",
                     fname, at, (int)(tt - ls), ls, tt + 8);
            snprintf(detail, sizeof(detail), "type mismatch: %s %s, but this value is %s.", where, want, got);
            aetherSemanticSetNextHint(hint);
            int line = nodeLine(value);
            aetherSemanticReportCoded("TYPE-001", "type", line > 0 ? line : at, detail, 1);
            c->reported++;
            return;
        }
    }
    /* `vals[city] = [vals[city], temp];`: MATLAB's `[xs, v]` joins, and
     * Aether's makes a list whose first item is the list itself (a model
     * tester's round 1267, MATLAB; it had no hint). */
    if (value && value->type == AST_ARRAY_LITERAL && value->child_count >= 2 &&
        use->want.kind == AETHER_T_ARRAY && have.kind == AETHER_T_ARRAY) {
        size_t wl = strlen(want);
        int at = nodeLine(value);
        char text[400] = "";
        if (strlen(got) == wl + 2 && strncmp(got, want, wl) == 0 && !strcmp(got + wl, "[]") && at > 0)
            compareSourceLine(at, text, sizeof(text));
        const char *ls = text;
        while (*ls == ' ' || *ls == '\t') ls++;
        const char *eq = text[0] && strncmp(ls, "let ", 4) != 0 ? strstr(ls, " = [") : NULL;
        const char *end = eq ? ls + strlen(ls) : NULL;
        while (end && end > ls && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) end--;
        if (end && end > ls && end[-1] == ';') end--;
        if (eq && end > eq + 4 && end[-1] == ']') {
            size_t ll = (size_t)(eq - ls);
            const char *in = eq + 4, *ie = end - 1;
            while (in < ie && *in == ' ') in++;
            if (ll > 0 && ll < 120 && (size_t)(ie - in) > ll && strncmp(in, ls, ll) == 0) {
                const char *r = in + ll;
                while (r < ie && *r == ' ') r++;
                if (r < ie && *r == ',') {
                    r++;
                    while (r < ie && *r == ' ') r++;
                    if (r < ie && ie - r < 160) {
                        char hint[700];
                        snprintf(hint, sizeof(hint),
                                 "`[%.*s]` is a list of %d items, the first of them the list itself: MATLAB's `[xs, v]` "
                                 "adds `v` to `xs`, and in Aether `+` does: line %d is `%.*s = %.*s + [%.*s];`.",
                                 (int)(ie - in), in, value->child_count, at, (int)ll, ls, (int)ll, ls, (int)(ie - r), r);
                        snprintf(detail, sizeof(detail), "type mismatch: %s %s, but this value is %s.", where, want, got);
                        aetherSemanticSetNextHint(hint);
                        aetherSemanticReportCoded("TYPE-001", "type", at, detail, 1);
                        c->reported++;
                        /* and not again for its first item, "the array's
                         * elements are Real, but this value is Real[]"
                         * (round 1273) */
                        c->rowsSaid = value;
                        return;
                    }
                }
            }
        }
    }
    snprintf(detail, sizeof(detail), "type mismatch: %s %s, but this value is %s. %s",
             where, want, tuple ? "a tuple" : emptyList ? "an empty list" : got,
             tuple ? "Take it apart first, `let (a, b) = f();`, and use one part." :
             collection ? collection :
             scalars ? scalarConversionAdvice(use->want.kind, have.kind)
                     : "Use a value of the declared type, or fix the declaration.");
    int line = nodeLine(value);
    for (int i = 0; line <= 0 && site && i < site->child_count; i++)
        line = nodeLine(site->children[i]);
    if (line <= 0) line = nodeLine(site);
    aetherSemanticReportCoded("TYPE-001", "type", line > 0 ? line : 1, detail, 1);
    c->reported++;
}

/* `ret (a, b);` lowers to field stores into a `__aether_retobj_N` temp
 * (buildTupleReturnFromItems), so a slot's value reaches the sinks as an
 * assignment to that temp's field. */
static int isTupleSlotAssign(const AST *site) {
    if (!site || site->type != AST_ASSIGN || !site->left || site->left->type != AST_FIELD_ACCESS)
        return 0;
    const AST *base = site->left->left;
    return base && base->type == AST_VARIABLE && base->token && base->token->value &&
           !strncmp(base->token->value, "__aether_retobj_", 16);
}

/* NARROW-001's test with the typed pass behind it: an element of a Real[], a Real
 * field or tuple slot, a Real map value, round_to(x, 1), sum(reals) and
 * max(x, y) of Reals were truncated in an Int place with no warning, because
 * aetherNarrowingRealReason reads no types (the tester's round 178, 2026-12-03). A
 * division of two Ints stays quiet, alone and inside a sum, as it does there. */
static const char *typedRealReason(const AST *e, const AetherTypeEnv *env, int depth) {
    if (!e || astNoRoomFor(e) || depth > 6) return NULL;
    const char *r = aetherNarrowingRealReason(e);
    if (r) return r;
    int real = aetherTypeOf(e, env).kind == AETHER_T_REAL;
    switch (e->type) {
        case AST_VARIABLE:
            return real ? "a Real value" : NULL;
        case AST_ARRAY_ACCESS:
            return real ? "an element of a Real array" : NULL;
        case AST_FIELD_ACCESS: {
            if (!real) return NULL;
            const char *f = e->token ? e->token->value : NULL;
            return f && strncmp(f, "item", 4) == 0 && f[4] >= '0' && f[4] <= '9'
                       ? "a Real tuple slot" : "a Real field";
        }
        case AST_UNARY_OP:
            return typedRealReason(astOwnLeft(e), env, depth + 1);
        case AST_BINARY_OP: {
            TokenType tt = e->token ? e->token->type : TOKEN_UNKNOWN;
            if (!real || (tt != TOKEN_PLUS && tt != TOKEN_MINUS && tt != TOKEN_MUL && tt != TOKEN_SLASH))
                return NULL;
            r = typedRealReason(astOwnLeft(e), env, depth + 1);
            return r ? r : typedRealReason(e->right, env, depth + 1);
        }
        case AST_TERNARY:
            return typedRealReason(e->right, env, depth + 1) || typedRealReason(e->extra, env, depth + 1)
                       ? "an if-expression with a Real branch" : NULL;
        case AST_PROCEDURE_CALL: {
            const char *name = callName(e);
            if (!name) return NULL;
            if (!lookupCallee(e, env) &&
                (!strcasecmp(name, "min") || !strcasecmp(name, "max") || !strcasecmp(name, "clamp") ||
                 !strcasecmp(name, "abs") || !strcasecmp(name, "sqr"))) {
                for (int i = 0; i < e->child_count; i++)
                    if ((r = typedRealReason(e->children[i], env, depth + 1))) return r;
                return NULL;
            }
            if (!real) return NULL;
            if (!strncmp(name, "aether_map_get", 14)) return "a Real map value";
            return lookupCallee(e, env) ? "a function declared to return Real" : "a Real-returning builtin";
        }
        default:
            return NULL;
    }
}

/* The declared name a `let`, a `const` or an assignment to a variable writes. */
static const char *sinkVariableName(const AST *site) {
    if (!site) return NULL;
    if (site->type == AST_CONST_DECL) return site->token ? site->token->value : NULL;
    if (site->type == AST_ASSIGN)
        return site->left && site->left->type == AST_VARIABLE && site->left->token ? site->left->token->value
                                                                                   : NULL;
    if (site->type == AST_VAR_DECL)
        for (int i = 0; i < site->child_count; i++) {
            const AST *v = site->children[i];
            if (v && v->type == AST_VARIABLE && v->token && v->token->value) return v->token->value;
        }
    return NULL;
}

/* NARROW-001 (warning) at the sinks semantic.c's walker cannot see: a Real
 * passed to an Int parameter, returned from an Int function, given to an Int
 * field, element or map value. Each truncated in silence, while `let n: Int =
 * 3.7;` and `n = 3.7;` warned (a model tester's fourteenth round, 2026-12-01:
 * `f(2.5)` passed 2, `ret 2.5` returned 2, `new Pt { x: 2.5 }` stored 2). The
 * `let` and `const` sinks, and an assignment to a plain variable, are
 * aetherWalkNarrowing's where the value needs no types; the rest is judged here. */
static void ruleSinkNarrowing(RuleCtx *c, const AST *site, const AST *value,
                              const AetherUse *use, const AetherTypeEnv *env) {
    const char *label = use->sinkLabel;
    if (!label || use->want.kind != AETHER_T_INT) return;
    const char *target;
    if (!strcmp(label, "let") || !strcmp(label, "const") ||
        ((!strcmp(label, "assign") || !strcmp(label, "compound")) && site &&
         site->type == AST_ASSIGN && site->left && site->left->type == AST_VARIABLE)) {
        /* aetherWalkNarrowing has warned where it needs no types. */
        if (aetherNarrowingRealReason(value)) return;
        const char *why = typedRealReason(value, env, 0);
        if (!why) return;
        char name[96], text[480], keep[200] = "";
        const char *raw = sinkVariableName(site);
        aetherNarrowingTargetName(raw, name, sizeof(name));
        /* `let grand = 0;` then `grand += e.n;`: TypeScript's one `number`
         * made an Int, and the total lost its cents with only "write int(...)"
         * said (a model tester's TypeScript series, walked ahead of round
         * 696). An assignment names the Real declaration. */
        if (site && site->type == AST_ASSIGN && raw && strlen(raw) < 40)
            snprintf(keep, sizeof(keep), " To keep it, declare it Real where it is made, `let %s: Real = 0.0;` for "
                     "`let %s = 0;`.", raw, raw);
        snprintf(text, sizeof(text),
                 "%s is Int, but the value assigned is %s; the fractional part is discarded "
                 "silently.%s Write int(...) if the truncation is intended.",
                 name, why, keep);
        int at = nodeLine(value);
        aetherSemanticReportCoded("NARROW-001", "narrowing", at > 0 ? at : 1, text, 0);
        return;
    }
    if (!strcmp(label, "arg")) target = "this parameter is Int, but the value passed";
    else if (!strcmp(label, "ret")) target = "the function returns Int, but this value";
    else if (!strcmp(label, "field-init") || !strcmp(label, "field-default"))
        target = "this field is Int, but its value";
    else if (!strcmp(label, "assign") && isTupleSlotAssign(site))
        target = "this tuple slot is Int, but this value";
    else if ((!strcmp(label, "assign") || !strcmp(label, "compound")) && site &&
             site->type == AST_ASSIGN && site->left && site->left->type != AST_VARIABLE)
        target = "the assignment target is Int, but this value";
    else if (!strcmp(label, "element")) target = "the array's elements are Int, but this value";
    else if (!strcmp(label, "map-value") || !strcmp(label, "map-literal") ||
             !strcmp(label, "map-default"))
        target = "the map's values are Int, but this value";
    else return;
    /* Int / Int stays quiet here as it does in a `let` (the D4 experiment owns
     * `/` in an Int position). A map is judged by the untyped test only: there it
     * is an error, and a program that ran keeps running (D75). */
    const char *reason = strncmp(label, "map-", 4) ? typedRealReason(value, env, 0)
                                                   : aetherNarrowingRealReason(value);
    if (!reason) return;
    char detail[640];
    if (!strncmp(label, "map-", 4)) {
        /* A map does not truncate: `m["b"] = 2.9` on a Map[Text, Int] kept 2.9,
         * and `m["a"] + m["b"]` was Real arithmetic (the fifteenth round). */
        snprintf(detail, sizeof(detail),
                 "%s is %s, and a map stores it unchanged, so the map would hold a Real. "
                 "Convert it, int(x) or round(x), or declare the map Map[Text, Real].",
                 target, reason);
        ruleReport(c, value, detail);
        return;
    }
    /* `new TextKey { item: i, revenue: revenue[i] }` with `revenue: Int`
     * declared: "Write int(...)" only, and the program printed `apple: 7
     * sold, 3.00` for 3.50 in the wrong order (a model tester's Ruby series,
     * its round 1219 program walked ahead). The field's declaration is named. */
    char keep[240] = "";
    if (!strcmp(label, "field-init") && site && site->type == AST_ASSIGN && site->left && site->left->token &&
        site->left->token->value) {
        const char *f = site->left->token->value, *src = aetherGetLastSource();
        size_t fl = strlen(f);
        for (const char *ty = src && fl < 48 ? strstr(src, "type ") : NULL; ty && !keep[0]; ty = strstr(ty + 1, "type ")) {
            if (ty > src && ty[-1] != '\n' && ty[-1] != ' ' && ty[-1] != '\t') continue;
            const char *n0 = ty + 5;
            while (*n0 == ' ') n0++;
            const char *n1 = n0;
            while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
            const char *o = n1;
            while (*o == ' ') o++;
            if (n1 == n0 || n1 - n0 > 60 || *o != '{') continue;
            const char *e = strchr(o, '}');
            if (!e) break;
            for (const char *x = o + 1; x + fl < e; x++) {
                if (strncmp(x, f, fl) != 0 || isalnum((unsigned char)x[-1]) || x[-1] == '_' ||
                    isalnum((unsigned char)x[fl]) || x[fl] == '_')
                    continue;
                const char *c = x + fl;
                while (*c == ' ') c++;
                if (*c != ':') continue;
                c++;
                while (*c == ' ') c++;
                if (strncmp(c, "Int", 3) != 0 || isalnum((unsigned char)c[3]) || c[3] == '_') continue;
                int ln = 1;
                for (const char *q = src; q < ty; q++) ln += *q == '\n';
                snprintf(keep, sizeof(keep), " To keep it, declare the field Real, `%s: Real;` in line %d's `type %.*s`.",
                         f, ln, (int)(n1 - n0), n0);
                break;
            }
        }
    }
    snprintf(detail, sizeof(detail),
             "%s is %s; the fractional part is discarded silently.%s Write int(...) if the "
             "truncation is intended.",
             target, reason, keep);
    int line = nodeLine(value);
    aetherSemanticReportCoded("NARROW-001", "narrowing", line > 0 ? line : 1, detail, 0);
}

/* `e` -> `e <op> k`, in place: the node becomes the operation, its copy the left
 * operand. An operator, since a program may have its own `real` or `int`. */
static void wrapElement(AST *value, TokenType op, const char *opText, TokenType kind, const char *k, VarType type) {
    AST *arg = copyAST(value);
    int line = nodeLine(value);
    Token *opTok = arg ? newToken(op, opText, line, 0) : NULL;
    Token *kTok = opTok ? newToken(kind, k, line, 0) : NULL;
    if (!kTok) {
        if (opTok) freeToken(opTok);
        if (arg) freeAST(arg);
        return;
    }
    AST *num = newASTNode(kind == TOKEN_STRING_CONST ? AST_STRING : AST_NUMBER, kTok);
    setTypeAST(num, type);
    if (type == TYPE_INT64) num->i_val = 1;
    AST *node = newASTNode(AST_BINARY_OP, opTok);
    setLeft(node, arg);
    setRight(node, num);
    setTypeAST(node, type);
    AST *parent = value->parent;
    AST old = *value;
    *value = *node;
    *node = old;
    value->parent = parent;
    if (value->left) value->left->parent = value;
    if (value->right) value->right->parent = value;
    freeAST(node);
}

/* The elements of a list built in place, made the list's own element type. The
 * engine types a literal by its first element's annotation, which says INT64 for
 * `x * 3` and REAL for `max(n, 1)`: `let z: Real[] = [x * 3];` kept 7 of 7.5,
 * `let z: Real[] = [0, 0]; z[0] = 0.5;` kept 0, and an Int[] of `max(n, 1)` held 3.0
 * (2026-12-03). An Int in a Real[] becomes a Real here, and a value the typed pass
 * knows gets its annotation. */
static void realizeElement(AST *value, AetherTypeKind want, const AetherTypeEnv *env, int depth) {
    if (!value || astNoRoomFor(value) || depth > 8) return;
    if (value->type == AST_UNARY_OP && value->left && value->left->type == AST_NUMBER)
        realizeElement(value->left, want, env, depth + 1);
    if (value->type == AST_TERNARY) {
        realizeElement(value->right, want, env, depth + 1);
        realizeElement(value->extra, want, env, depth + 1);
    }
    AetherTypeKind have = aetherTypeOf(value, env).kind;
    if (want == AETHER_T_INT) {
        const char *n = callName(value);
        if (have == AETHER_T_INT && value->type == AST_PROCEDURE_CALL && !value->left && n && !lookupCallee(value, env) &&
            (!strcasecmp(n, "min") || !strcasecmp(n, "max") || !strcasecmp(n, "clamp")))
            wrapElement(value, TOKEN_INT_DIV, "div", TOKEN_INTEGER_CONST, "1", TYPE_INT64);
        return;
    }
    if (want == AETHER_T_TEXT) {
        /* Two characters joined are annotated INTEGER; one character is the engine's. */
        if (value->type == AST_BINARY_OP && (have == AETHER_T_TEXT || have == AETHER_T_CHAR))
            value->var_type = TYPE_UNICODE_STRING;
        /* A character of a call's, a literal's or an element's Text has no annotation. */
        if (value->type == AST_ARRAY_ACCESS && have == AETHER_T_CHAR && value->left &&
            value->left->type != AST_VARIABLE && value->left->type != AST_FIELD_ACCESS)
            wrapElement(value, TOKEN_PLUS, "+", TOKEN_STRING_CONST, "", TYPE_UNICODE_STRING);
        return;
    }
    if (want != AETHER_T_REAL || (have != AETHER_T_INT && have != AETHER_T_REAL)) return;
    if (value->type == AST_NUMBER && value->token && value->token->type != TOKEN_REAL_CONST) {
        size_t n = value->token->value ? strlen(value->token->value) : 0;
        char *text = n ? (char *)malloc(n + 3) : NULL;
        if (text) {
            memcpy(text, value->token->value, n);
            memcpy(text + n, ".0", 3);
            free(value->token->value);
            value->token->value = text;
            value->token->length = n + 2;
            value->token->type = TOKEN_REAL_CONST;
            value->var_type = TYPE_REAL;
        }
        return;
    }
    if (have == AETHER_T_INT) {
        wrapElement(value, TOKEN_PLUS, "+", TOKEN_REAL_CONST, "0.0", TYPE_REAL);
        return;
    }
    value->var_type = TYPE_REAL;
}

static void realizeArray(AST *value, AetherType want, const AetherTypeEnv *env, int depth) {
    if (!value || astNoRoomFor(value) || depth > 16 || want.kind != AETHER_T_ARRAY ||
        (want.elem != AETHER_T_REAL && want.elem != AETHER_T_INT && want.elem != AETHER_T_TEXT))
        return;
    const char *n = callName(value);
    if (value->type == AST_ARRAY_LITERAL) {
        for (int i = 0; i < value->child_count; i++) {
            if (want.rank > 1) {
                AetherType row = want;
                row.rank--;
                realizeArray(value->children[i], row, env, depth + 1);
            } else {
                realizeElement(value->children[i], want.elem, env, 0);
            }
        }
    } else if (value->type == AST_TERNARY) {
        realizeArray(value->right, want, env, depth + 1);
        realizeArray(value->extra, want, env, depth + 1);
    } else if (value->type == AST_BINARY_OP && value->token && value->token->type == TOKEN_PLUS) {
        realizeArray(astOwnLeft(value), want, env, depth + 1);
        realizeArray(value->right, want, env, depth + 1);
    } else if (value->type == AST_PROCEDURE_CALL && !value->left && n && !strcmp(n, "aether_repeat_array") &&
               value->child_count > 0) {
        if (want.rank > 1) {
            AetherType row = want;
            row.rank--;
            realizeArray(value->children[0], row, env, depth + 1);
        } else {
            realizeElement(value->children[0], want.elem, env, 0);
        }
    }
}

/* A list built where nothing declares its type (`sum([x * 3, 1])`, `zs == [x * 3]`): its
 * elements are Reals when one of them is. */
static void realizeLooseLiteral(AST *e, const AetherTypeEnv *env) {
    if (!e || e->type != AST_ARRAY_LITERAL || e->child_count == 0) return;
    int real = 0, text = 0;
    for (int i = 0; i < e->child_count; i++) {
        AetherTypeKind k = aetherTypeOf(e->children[i], env).kind;
        if (k == AETHER_T_TEXT || k == AETHER_T_CHAR) text++;
        else if (k != AETHER_T_INT && k != AETHER_T_REAL) return;
        if (k == AETHER_T_REAL) real = 1;
    }
    if (text && text != e->child_count) return;
    AetherType want = mk(AETHER_T_ARRAY);
    want.elem = text ? AETHER_T_TEXT : real ? AETHER_T_REAL : AETHER_T_INT;
    want.rank = 1;
    realizeArray(e, want, env, 0);
}

/* `p.n += "y"` on an Int field and `p.b += 1` on a Bool field compiled; the
 * parser judges a name or an element target, whose type it knows. TYPE-001,
 * as `p.n = p.n + "y"` is (D129). */
static void ruleCompoundField(RuleCtx *c, const AST *site, const AST *value, const AetherUse *use,
                              const AetherTypeEnv *env) {
    if (!use->sinkLabel || strcmp(use->sinkLabel, "compound") != 0) return;
    if (!site || site->type != AST_ASSIGN || !site->left || site->left->type != AST_FIELD_ACCESS ||
        !site->token || site->right != value)
        return;
    AetherTypeKind lk = use->want.kind;
    if (lk != AETHER_T_INT && lk != AETHER_T_REAL && lk != AETHER_T_BOOL) return;
    AetherType rt = aetherTypeOf(value, env);
    if (rt.kind == AETHER_T_UNKNOWN) return;
    if (lk != AETHER_T_BOOL && rt.kind != AETHER_T_TEXT) return;
    const char *op;
    switch (site->token->type) {
        case TOKEN_PLUS: op = "+"; break;
        case TOKEN_MINUS: op = "-"; break;
        case TOKEN_MUL: op = "*"; break;
        case TOKEN_SLASH: op = "/"; break;
        case TOKEN_MOD: op = "%"; break;
        default: return;
    }
    char tl[96], tr[96], detail[320];
    aetherTypeFormat(use->want, tl, sizeof(tl));
    aetherTypeFormat(rt, tr, sizeof(tr));
    snprintf(detail, sizeof(detail),
             "`%s=` puts %s %.20s value into %s %.20s, as `x = x %s v` would: make the types match first.", op,
             strchr("AEIOU", tr[0]) ? "an" : "a", tr, strchr("AEIOU", tl[0]) ? "an" : "a", tl, op);
    ruleReport(c, value, detail);
}

static void ruleSink(void *vctx, const AST *site, const AST *value, const AetherUse *use,
                     const AetherTypeEnv *env) {
    RuleCtx *c = (RuleCtx *)vctx;
    realizeArray((AST *)value, use->want, env, 0);
    ruleSinkMismatch(c, site, value, use, env);
    ruleSinkNarrowing(c, site, value, use, env);
    ruleCompoundField(c, site, value, use, env);
    if (!realRulesOn() || !use->sinkLabel || strcmp(use->sinkLabel, "builtin-arg") != 0 ||
        use->want.kind != AETHER_T_INT)
        return;
    const char *n = callName(site);
    const char *shown = NULL;
    if (n && (!strcasecmp(n, "inttostr") || !strcasecmp(n, "itoa"))) shown = "int_to_text";
    else if (n && !strcasecmp(n, "chr")) shown = "chr";
    else if (n && !strcasecmp(n, "copy")) shown = "copy";
    if (!shown || aetherTypeOf(value, env).kind != AETHER_T_REAL) return;
    char where[48];
    /* A Text slice lowers to copy(): the program never wrote that name. */
    if (!strcmp(shown, "copy")) snprintf(where, sizeof(where), "a slice bound");
    else snprintf(where, sizeof(where), "%s()", shown);
    reportRealInIntPosition(c, value, where);
}

/* FIELD-002 for a field the record does not declare. The backend reported
 * these itself, with no code and no file: "L2: Compiler error: Unknown field
 * 'Count'." (a case slip on `count`) and "field 'y' not found in record
 * initializer for 'P'". */
static void ruleFieldName(RuleCtx *c, const AST *at, const char *rec, const char *field) {
    if (!rec || !field) return;
    char declared[256];
    int m = recordFieldMatch(rec, field, declared, sizeof(declared));
    if (m != 0 && m != 2) return;
    char detail[512];
    if (m == 2)
        snprintf(detail, sizeof(detail),
                 "Unknown field '%s' on type '%s': field names are case-sensitive, and the "
                 "field is spelled '%s'.",
                 field, rec, declared);
    else
        snprintf(detail, sizeof(detail),
                 "Unknown field '%s' on type '%s'. Its fields are: %s.", field, rec,
                 declared[0] ? declared : "(none)");
    int line = nodeLine(at);
    aetherSemanticReportCoded("FIELD-002", "field", line > 0 ? line : 1, detail, 1);
    c->reported++;
}

/* True if record type `name` can reach itself through its fields (directly, or
 * through a field of another record type or an array of records). `==` on such
 * a type could recurse without end, so it is REC-001 (D24). */
static int recordReaches(const char *from, const char *target, const char **seen, int nseen) {
    const AST *rec = indexGet(&g_records, from);
    if (!rec || nseen >= 64) return 0;
    for (int i = 0; i < nseen; i++)
        if (strcasecmp(seen[i], from) == 0) return 0;
    seen[nseen++] = from;
    for (int i = 0; i < rec->child_count; i++) {
        const AST *f = rec->children[i];
        if (!f || f->type != AST_VAR_DECL) continue;
        AetherType ft = declTypeOf(f);
        const char *next = NULL;
        if (ft.kind == AETHER_T_RECORD) next = ft.name;
        else if (ft.kind == AETHER_T_ARRAY && ft.elem == AETHER_T_RECORD) next = ft.name;
        if (!next) continue;
        if (strcasecmp(next, target) == 0) return 1;
        if (recordReaches(next, target, seen, nseen)) return 1;
    }
    return 0;
}

static int recordIsSelfReferential(const char *name);

/* D68: map keys are Text; a map is not an array, a number or another type. */
static int ruleMapExpr(RuleCtx *c, AST *e, const AetherTypeEnv *env) {
    const char *n = callName(e);
    if (e->type == AST_PROCEDURE_CALL && !e->left && n && strncmp(n, "aether_map_", 11) == 0 &&
        strcmp(n, "aether_map_of") != 0 && e->child_count >= 2 &&
        (!strcmp(n, "aether_map_get") || !strcmp(n, "aether_map_get_or") ||
         !strcmp(n, "aether_map_has") || !strcmp(n, "aether_map_set") ||
         !strcmp(n, "aether_map_remove") || !strcmp(n, "aether_map_take"))) {
        AetherType m = aetherTypeOf(e->children[0], env);
        AetherType k = aetherTypeOf(e->children[1], env);
        if (m.kind != AETHER_T_MAP && m.kind != AETHER_T_UNKNOWN) {
            char got[160], detail[400];
            aetherTypeFormat(m, got, sizeof(got));
            const char *shown = !strcmp(n, "aether_map_has") ? "has" : !strcmp(n, "aether_map_remove")
                                    ? "remove" : !strcmp(n, "aether_map_get_or") ? "get" : "this";
            /* `remove(key, m)`: the key first (a model tester, 2026-12-03). */
            int swapped = k.kind == AETHER_T_MAP;
            snprintf(detail, sizeof(detail),
                     "%s works on a map (`Map[Text, T]`), but this value is %s.%s%s%s",
                     shown, got, swapped ? " The map comes first: `" : "",
                     swapped ? shown : "",
                     !swapped ? "" : !strcmp(shown, "get") ? "(m, key, default)`." : "(m, key)`.");
            ruleReport(c, e->children[0], detail);
            return 1;
        }
        if (mapHasIntKeys(m)) {
            /* D121: an Int-keyed map takes Int keys */
            if (k.kind != AETHER_T_UNKNOWN && k.kind != AETHER_T_INT) {
                char got[160], mt[160], detail[800];
                aetherTypeFormat(k, got, sizeof(got));
                aetherTypeFormat(m, mt, sizeof(mt));
                /* `get(adj, int_to_text(u), [])` into a `Map[Int, Int[]]`:
                 * the Text-keys habit (the benchmark's graph programs) */
                const AST *ka = e->children[1];
                const char *kn = callName(ka);
                const char *inner = (kn && (!strcasecmp(kn, "inttostr") || !strcasecmp(kn, "int_to_text")) &&
                                     ka->child_count == 1 && ka->children[0] &&
                                     ka->children[0]->type == AST_VARIABLE && ka->children[0]->token)
                                        ? ka->children[0]->token->value : NULL;
                char conv[480];
                if (kn && (!strcasecmp(kn, "inttostr") || !strcasecmp(kn, "int_to_text")))
                    snprintf(conv, sizeof(conv), " The key is the Int itself: write `%s`, not `int_to_text(%s)`.",
                             inner ? inner : "k", inner ? inner : "k");
                else
                    snprintf(conv, sizeof(conv), "%s", isTextual(k) ? " Convert it with parse_int(k), or declare the map `Map[Text, T]`." : "");
                /* `buckets[m/10*10]`: Go's integer quotient (a model tester's
                 * second Go series, walked ahead of round 1008) */
                char fixed[400];
                int kl = nodeLine(ka);
                char incr[400];
                if (!conv[0] && k.kind == AETHER_T_REAL && holdsSlash(ka) && kl > 0 &&
                    bracketDivLine(kl, fixed, sizeof(fixed))) {
                    if (mapIncrementTold(fixed, mt, incr, sizeof(incr))) {
                        const char *opc = strstr(fixed, "-=") ? "-=" : "+=";
                        snprintf(conv, sizeof(conv), " `/` is real division and `div` the integer quotient, so line "
                                 "%d is `%.250s`: a new key starts at 0, where `%s` would stop the program.", kl, incr,
                                 opc);
                    }
                    else
                        snprintf(conv, sizeof(conv), " `/` is real division and `div` the integer quotient, so line "
                                 "%d is `%.150s`.", kl, fixed);
                }
                snprintf(detail, sizeof(detail), "a key of this map is Int (`%s`), but this key is %s.%s", mt,
                         got, conv);
                ruleReport(c, e->children[1], detail);
                return 1;
            }
            return 0;
        }
        if (k.kind != AETHER_T_UNKNOWN && !isTextual(k)) {
            char got[160], mt[160], detail[480];
            aetherTypeFormat(k, got, sizeof(got));
            aetherTypeFormat(m.kind == AETHER_T_MAP && m.name ? m : mkNamed(AETHER_T_MAP, "Map[Text, T]"),
                             mt, sizeof(mt));
            snprintf(detail, sizeof(detail),
                     "a map key is Text (`%s`), but this key is %s.%s", mt, got,
                     k.kind == AETHER_T_INT ? " Convert it with int_to_text(k), or declare the map `Map[Int, T]`." : "");
            ruleReport(c, e->children[1], detail);
            return 1;
        }
        return 0;
    }
    if (e->type == AST_ARRAY_ACCESS && aetherTypeOf(e->left, env).kind == AETHER_T_MAP) {
        ruleReport(c, e,
                   "this map is indexed where its type cannot be named at parse time; bind it "
                   "to a typed local first: `let m: Map[Text, T] = ...; m[k]`.");
        return 1;
    }
    if (e->type == AST_BINARY_OP && e->token) {
        AetherType l = aetherTypeOf(e->left, env), r = aetherTypeOf(e->right, env);
        if (l.kind != AETHER_T_MAP && r.kind != AETHER_T_MAP) return 0;
        TokenType tt = e->token->type;
        char lt[160], rt[160], detail[640];
        aetherTypeFormat(l, lt, sizeof(lt));
        aetherTypeFormat(r, rt, sizeof(rt));
        if (tt == TOKEN_EQUAL || tt == TOKEN_NOT_EQUAL) {
            if (l.kind == AETHER_T_UNKNOWN || r.kind == AETHER_T_UNKNOWN) return 0;
            if (aetherTypeAgreement(l, r) != AETHER_AGREE_MISMATCH &&
                aetherTypeAgreement(r, l) != AETHER_AGREE_MISMATCH) {
                /* D24: values compare structurally, so a map of a
                 * self-referential record type is REC-001, as the record is. */
                AetherType v = mapValueType(l.kind == AETHER_T_MAP ? l : r);
                while (v.kind == AETHER_T_MAP) v = mapValueType(v);
                const char *rn = (v.kind == AETHER_T_RECORD ||
                                  (v.kind == AETHER_T_ARRAY && v.elem == AETHER_T_RECORD)) ? v.name : NULL;
                if (rn && recordIsSelfReferential(rn)) {
                    snprintf(detail, sizeof(detail),
                             "`==` compares maps by their values, and the values' type %s reaches "
                             "itself through its fields, so the comparison could recurse without "
                             "end. Compare the keys and the fields you mean.",
                             rn);
                    int line = nodeLine(e);
                    aetherSemanticReportCoded("REC-001", "record-compare", line > 0 ? line : 1,
                                              detail, 1);
                    c->reported++;
                    return 1;
                }
                return 0;
            }
            snprintf(detail, sizeof(detail),
                     "cannot compare %s with %s: `==` compares two maps of the same type.", lt, rt);
            ruleReport(c, e, detail);
            return 1;
        }
        if (tt == TOKEN_LESS || tt == TOKEN_LESS_EQUAL || tt == TOKEN_GREATER ||
            tt == TOKEN_GREATER_EQUAL) {
            ruleReport(c, e, "maps have no order: compare them only with `==` and `!=`.");
            return 1;
        }
        if (tt == TOKEN_PLUS || tt == TOKEN_MINUS || tt == TOKEN_MUL || tt == TOKEN_SLASH ||
            tt == TOKEN_INT_DIV || tt == TOKEN_MOD) {
            snprintf(detail, sizeof(detail),
                     "a map is not a number or Text (%s %s %s): to add an entry write "
                     "`m[k] = v;`; to merge maps, loop over the keys of one.",
                     lt, e->token->value ? e->token->value : "?", rt);
            ruleReport(c, e, detail);
            return 1;
        }
    }
    if (isWriteCall(e)) {
        for (int i = 0; i < e->child_count; i++) {
            const AST *a = e->children[i];
            if (a && a->type == AST_FORMATTED_EXPR) a = a->left;
            AetherType t = a ? aetherTypeOf(a, env) : mk(AETHER_T_UNKNOWN);
            if (t.kind == AETHER_T_MAP && typeHoldsRecord(t, 0)) {
                ruleReport(c, e,
                           "a map whose values are records has no printed form: loop over "
                           "its keys and print the fields (`loop k in m { ... m[k].f ... }`).");
                return 1;
            }
        }
    }
    return 0;
}

static int recordIsSelfReferential(const char *name) {
    const char *seen[64];
    return name && recordReaches(name, name, seen, 0);
}

/* D87: min, max and clamp compare numbers. The engine read any other value as
 * 0, so `let c: Real = min("apple", "pear")` printed 0.0, `clamp` on Text gave
 * 0 and a Text binding drew an uncoded "Cannot assign REAL to string". */
static int ruleNumericSelection(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    const char *name = callName(e);
    if (!name || e->type != AST_PROCEDURE_CALL) return 0;
    int isMin = !strcasecmp(name, "min"), isMax = !strcasecmp(name, "max");
    if (!isMin && !isMax && strcasecmp(name, "clamp") != 0) return 0;
    if (lookupCallee(e, env)) return 0;
    for (int i = 0; i < e->child_count; i++) {
        AetherType at = aetherTypeOf(e->children[i], env);
        if (at.kind == AETHER_T_UNKNOWN || at.kind == AETHER_T_INT || at.kind == AETHER_T_REAL ||
            at.kind == AETHER_T_BOOL)
            continue;
        char got[96], fix[128], detail[384];
        aetherTypeFormat(at, got, sizeof(got));
        fix[0] = '\0';
        if (at.kind == AETHER_T_TEXT)
            snprintf(fix, sizeof(fix), ": compare Text with `<` (`if a < b { ... }`)");
        else if (at.kind == AETHER_T_ARRAY && (isMin || isMax))
            snprintf(fix, sizeof(fix), ": for the %s element of an array write `%s(xs)`",
                     isMin ? "smallest" : "largest", isMin ? "min_of" : "max_of");
        snprintf(detail, sizeof(detail),
                 "%s() compares numbers (Int, Real or Bool), and this value is %s%s.",
                 isMin ? "min" : isMax ? "max" : "clamp", got, fix);
        ruleReport(c, e->children[i], detail);
        return 1;
    }
    return 0;
}

/* D106: the number functions read any other value as 0 and went on:
 * `sqrt("9")` was 0.0, `pow(2, "9")` 1.0, `floor([9, 4])` 0 and `bool("false")`
 * false. A handle is an Int here and an unknown type passes, as before. */
static int ruleNumberFunction(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    static const char *const names[] = {
        "sqrt", "pow", "power", "floor", "ceil", "exp", "ln", "log10", "sin", "cos", "tan",
        "cotan", "arcsin", "arccos", "arctan", "atan2", "sinh", "cosh", "tanh", "int", "bool",
    };
    const char *name = callName(e);
    const char *fn = NULL;
    if (!name || e->type != AST_PROCEDURE_CALL) return 0;
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (!strcasecmp(name, names[i])) fn = names[i];
    if (!fn || lookupCallee(e, env)) return 0;
    int cast = !strcmp(fn, "int") || !strcmp(fn, "bool");
    for (int i = 0; i < e->child_count; i++) {
        AetherType at = aetherTypeOf(e->children[i], env);
        int text = isTextual(at);
        if (!text && at.kind != AETHER_T_ARRAY && at.kind != AETHER_T_MAP &&
            at.kind != AETHER_T_RECORD)
            continue;
        if (text && !strcmp(fn, "int")) continue; /* its own message below */
        char got[96], fix[160], detail[448];
        int tuple = at.kind == AETHER_T_RECORD && at.name &&
                    !strncmp(at.name, "__AetherTuple", 13);
        if (tuple) snprintf(got, sizeof(got), "a tuple");
        else aetherTypeFormat(at, got, sizeof(got));
        if (text && !strcmp(fn, "bool"))
            snprintf(fix, sizeof(fix), "compare it, `t == \"true\"`, or read it with parse_bool(t).");
        else if (text)
            snprintf(fix, sizeof(fix), "turn it into a number first with parse_int(t) or parse_float(t).");
        else if (at.kind == AETHER_T_ARRAY)
            snprintf(fix, sizeof(fix), "call it on each element, `loop x in xs { let y = %s(x%s); }`.", fn,
                     !strcmp(fn, "pow") || !strcmp(fn, "power") ? ", 2" : !strcmp(fn, "atan2") ? ", 1.0" : "");
        else if (tuple)
            snprintf(fix, sizeof(fix), "call it on one part, `%s(t.0)`.", fn);
        else if (at.kind == AETHER_T_RECORD)
            snprintf(fix, sizeof(fix), "call it on a field, `%s(p.x)`.", fn);
        else
            snprintf(fix, sizeof(fix), "call it on one value, `%s(m[key])`.", fn);
        snprintf(detail, sizeof(detail), "%s() %s, and this value is %s: %s", fn,
                 cast ? "converts a number" : "works on numbers", got, fix);
        ruleReport(c, e->children[i], detail);
        return 1;
    }
    return 0;
}

/* D88: `&`, `|` and `^` combine two Ints bit by bit, or two Bools. An Int with
 * a Bool had no type here, so it passed every sink check and the VM read the
 * Int as a Bool: `let b: Bool = 7 & (3 != 0)` printed true while
 * `let b: Bool = 6 & 4` was TYPE-001. The parser reports the unparenthesised
 * `flags & mask != 0` as PREC-001; this catches every other mix. */
static int ruleMixedBitwise(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    if (e->type != AST_BINARY_OP || !e->token || !e->token->value) return 0;
    if (e->token->type != TOKEN_AND && e->token->type != TOKEN_OR && e->token->type != TOKEN_XOR)
        return 0;
    const char *op = e->token->value;
    if (!strcmp(op, "&&") || !strcmp(op, "||")) return 0;
    AetherTypeKind l = aetherTypeOf(e->left, env).kind, r = aetherTypeOf(e->right, env).kind;
    if (!((l == AETHER_T_INT && r == AETHER_T_BOOL) || (l == AETHER_T_BOOL && r == AETHER_T_INT)))
        return 0;
    /* Name the Int side as written when it is a name or a literal; the
     * bitwise repair keeps placeholders, since the mask is not in the code. */
    const AST *intSide = (l == AETHER_T_INT) ? e->left : e->right;
    const char *intText = NULL;
    if ((intSide->type == AST_VARIABLE || intSide->type == AST_NUMBER) && intSide->token &&
        intSide->token->value && strlen(intSide->token->value) < 48)
        intText = intSide->token->value;
    char shown[64] = "";
    if (intText) snprintf(shown, sizeof(shown), ", `%s`,", intText);
    char detail[448];
    snprintf(detail, sizeof(detail),
             "`%s` combines two Ints bit by bit, or two Bools, and here the left side%s is %s "
             "and the right side%s is %s: compare the Int first, `%s != 0`, or, for a mask "
             "test, compare the bitwise result, `(a %s b) != 0`.",
             op, l == AETHER_T_INT ? shown : "", l == AETHER_T_INT ? "Int" : "Bool",
             l == AETHER_T_INT ? "" : shown, l == AETHER_T_INT ? "Bool" : "Int",
             intText ? intText : "n", op);
    ruleReport(c, e, detail);
    return 1;
}

/* `task_spawn("sleep", "s", "60")` compiled, and the task failed on its worker
 * with "sleep requires an integer argument." (task_wait returned 0 for it
 * before 2026-12-01-3; a model tester, 2026-12-01). The two targets a task
 * runs take one argument of a known type. Only a literal argument is judged:
 * a value held in a variable keeps the run-time failure (and its fixtures). */
static int ruleTaskArgType(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    const char *name = callName(e);
    if (!name || e->type != AST_PROCEDURE_CALL || e->child_count < 3) return 0;
    const AST *arg = e->children[2];
    if (!arg || (arg->type != AST_STRING && arg->type != AST_NUMBER && arg->type != AST_BOOLEAN))
        return 0;
    int queue = !strcasecmp(name, "thread_pool_submit");
    if (!queue && strcasecmp(name, "thread_spawn_named") != 0) return 0;
    const AST *t = e->children[0];
    if (!t || t->type != AST_STRING || !t->token || !t->token->value) return 0;
    const char *target = t->token->value;
    AetherTypeKind want;
    if (!strcasecmp(target, "sleep")) want = AETHER_T_INT;
    else if (!strcasecmp(target, "dns_lookup")) want = AETHER_T_TEXT;
    else return 0;
    AetherType got = aetherTypeOf(e->children[2], env);
    if (got.kind == AETHER_T_UNKNOWN || got.kind == want) return 0;
    char gotText[96], detail[384];
    aetherTypeFormat(got, gotText, sizeof(gotText));
    snprintf(detail, sizeof(detail),
             "`%s(\"%s\", ...)` hands its third argument to %s, which takes %s, but this "
             "argument is %s%s.",
             queue ? "task_queue" : "task_spawn", target, target,
             want == AETHER_T_INT ? "an Int (milliseconds)" : "a Text (a host name)", gotText,
             want == AETHER_T_INT && got.kind == AETHER_T_TEXT ? ": write 60, not \"60\"" : "");
    ruleReport(c, e->children[2], detail);
    return 1;
}

/* FUNC-001 at compile time: task_spawn and task_queue run an allow-listed
 * builtin by name. A literal target naming the program's own function, a
 * builtin that cannot run on a worker, or no builtin at all compiled and
 * stopped at run time with an engine line that named the engine. */
static int ruleTaskTarget(RuleCtx *c, const AST *e) {
    const char *name = callName(e);
    if (!name || e->type != AST_PROCEDURE_CALL || e->child_count < 1) return 0;
    int queue = !strcasecmp(name, "thread_pool_submit");
    if (!queue && strcasecmp(name, "thread_spawn_named") != 0) return 0;
    const AST *t = e->children[0];
    if (!t || t->type != AST_STRING || !t->token || !t->token->value) return 0;
    const char *target = t->token->value;
    int kind = pscalTaskTargetKind(target);
    if (kind == 1) return 0;
    const char *op = queue ? "task_queue" : "task_spawn";
    char detail[448];
    if (aetherAstIsTopLevelUserFunction(target))
        snprintf(detail, sizeof(detail),
                 "`%s` runs a builtin by name, and '%s' is your own function: functions are not "
                 "values. To run it concurrently, call it inside `par { ... }`.", op, target);
    else if (kind == 0)
        snprintf(detail, sizeof(detail),
                 "'%s' cannot run as a task: `%s` runs sleep or dns_lookup. Call %s directly, "
                 "or run your own code concurrently in `par { ... }`; for HTTP, use "
                 "http_request_async and http_await.",
                 target, op, target);
    else
        snprintf(detail, sizeof(detail),
                 "'%s' is not a builtin: `%s` runs sleep or dns_lookup, by name; for HTTP, use "
                 "http_request_async and http_await.", target, op);
    int line = nodeLine(e);
    aetherSemanticReportCoded("FUNC-001", "type", line > 0 ? line : 1, detail, 1);
    c->reported++;
    return 1;
}

/* FUNC-001, a warning: `xs(0)` and `n(0)` on a variable, where no function has
 * the name. It compiles and stops at run time, but for a number equal to a
 * function's place in the bytecode, which calls that function. */
static void ruleCalledValue(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    (void)c;
    const char *name = callName(e);
    AetherType t;
    if (e->type != AST_PROCEDURE_CALL || !name || e->left || !env || !envFind(env, name, &t) ||
        getVmBuiltinID(name) >= 0 || unitDeclaresFunction(g_walkedUnit, name))
        return;
    if (t.kind == AETHER_T_UNKNOWN || t.kind == AETHER_T_NIL) return;
    char ty[96], detail[320];
    if (lookupCallee(e, env)) {
        /* An imported function called by its short name: the variable wins. */
        snprintf(detail, sizeof(detail),
                 "'%.60s' is a variable here, and it hides the imported function '%.60s', so it cannot be called. "
                 "Rename the variable, or call the function with its module's name.", name, name);
        int callLine = nodeLine(e);
        aetherSemanticReportCoded("FUNC-001", "type", callLine > 0 ? callLine : 1, detail, 0);
        return;
    }
    aetherTypeFormat(t, ty, sizeof(ty));
    const char *fix = t.kind == AETHER_T_ARRAY ? " A list's element is read with brackets, `xs[0]`."
                    : t.kind == AETHER_T_MAP   ? " A map's value is read with brackets, `m[key]`."
                    : t.kind == AETHER_T_TEXT  ? " A character is read with brackets, `t[0]`."
                                               : "";
    /* `parts(1)` with one plain argument: the index as the program writes it */
    const AST *arg = e->child_count == 1 ? e->children[0] : NULL;
    const char *av = arg && arg->token && arg->token->value && strlen(arg->token->value) < 40 &&
                             ((arg->type == AST_NUMBER && arg->token->type == TOKEN_INTEGER_CONST) ||
                              arg->type == AST_VARIABLE || arg->type == AST_STRING)
                         ? arg->token->value
                         : NULL;
    if (av && (t.kind == AETHER_T_ARRAY || t.kind == AETHER_T_MAP || t.kind == AETHER_T_TEXT)) {
        const char *q = arg->type == AST_STRING ? "\"" : "";
        snprintf(detail, sizeof(detail),
                 "'%.60s' is a variable (%s), not a function, so `%s(%s%s%s)` cannot call it. %s in brackets: "
                 "`%s[%s%s%s]`.", name, ty, name, q, av, q,
                 t.kind == AETHER_T_MAP ? "A map's key is" : "An index is", name, q, av, q);
    } else
        snprintf(detail, sizeof(detail), "'%.60s' is a variable (%s), not a function, so it cannot be called.%s",
                 name, ty, fix);
    int line = nodeLine(e);
    aetherSemanticReportCoded("FUNC-001", "type", line > 0 ? line : 1, detail, 0);
}

/* Array `+` builds a new array only where the front end lowers it into append
 * steps: the whole value of a `let`, an assignment or a `ret`. Inside another
 * expression (a call argument, `len(xs + ys)`) it compiled and stopped at run
 * time with "Operands must be numbers for arithmetic operation '+' ... Got
 * ARRAY and ARRAY". A call's argument is bound to a temp by the parser (D118,
 * aetherHoistArrayConcatArg) unless another call of the statement ran first. */
static int ruleArrayPlus(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    if (e->type != AST_BINARY_OP || !e->token || e->token->type != TOKEN_PLUS) return 0;
    AetherType lt = aetherTypeOf(e->left, env), rt = aetherTypeOf(e->right, env);
    if (lt.kind != AETHER_T_ARRAY || rt.kind != AETHER_T_ARRAY) return 0;
    char ty[96];
    aetherTypeFormat(lt, ty, sizeof(ty));
    if (strchr(ty, '?') || !strcmp(ty, "[]")) aetherTypeFormat(rt, ty, sizeof(ty));
    if (strchr(ty, '?') || !strcmp(ty, "[]")) snprintf(ty, sizeof(ty), "T[]");
    const char *lhs = (e->left->type == AST_VARIABLE && e->left->token && e->left->token->value &&
                       strlen(e->left->token->value) < 48 &&
                       strncmp(e->left->token->value, "__aether_", 9) != 0) /* a slice's temp */
                          ? e->left->token->value
                          : "xs";
    char detail[448];
    snprintf(detail, sizeof(detail),
             "array `+` makes a new array only as the whole value of a `let`, an assignment "
             "or a `ret`, not inside another expression: bind it first, "
             "`let next: %s = %s + ...;`, then use `next`.",
             ty, lhs);
    ruleReport(c, e, detail);
    return 1;
}

/* D24: `==` / `!=` on records and tuples compares field by field. Two
 * different record types never compare equal, so that is a TYPE-001; a
 * self-referential type is REC-001, with `same(a, b)` as the identity test. */
static void ruleRecordCompare(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    AetherType lt = aetherTypeOf(e->left, env);
    AetherType rt = aetherTypeOf(e->right, env);
    const char *ln = NULL, *rn = NULL;
    if (lt.kind == AETHER_T_RECORD) ln = lt.name;
    else if (lt.kind == AETHER_T_ARRAY && lt.elem == AETHER_T_RECORD) ln = lt.name;
    if (rt.kind == AETHER_T_RECORD) rn = rt.name;
    else if (rt.kind == AETHER_T_ARRAY && rt.elem == AETHER_T_RECORD) rn = rt.name;
    if (!ln || !rn) return;
    char detail[320];
    if (strcasecmp(ln, rn) != 0) {
        snprintf(detail, sizeof(detail),
                 "a %s is compared with a %s: values of two different types are never equal. "
                 "Compare the fields you mean.",
                 ln, rn);
        ruleReport(c, e, detail);
        return;
    }
    if (recordIsSelfReferential(ln)) {
        snprintf(detail, sizeof(detail),
                 "`==` compares records field by field, and %s reaches itself through its "
                 "fields, so the comparison could recurse without end. Use `same(a, b)` to "
                 "test whether two values are the same record, or compare the fields you mean.",
                 ln);
        int line = nodeLine(e);
        aetherSemanticReportCoded("REC-001", "record-compare", line > 0 ? line : 1, detail, 1);
        c->reported++;
    }
}

/* Arithmetic other than `+` (which joins Text) on a Text operand. `s[i]` is
 * a one-character Text, and the engine computed `s[0] - 1` from its
 * character code (96 for "abc") and `-s[0]` as -97; `t - 1` on a whole Text
 * failed only at run time. */
static int ruleTextArithmetic(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    const AST *operand = NULL;
    const char *op = NULL;
    if (e->type == AST_BINARY_OP && e->token) {
        switch (e->token->type) {
            case TOKEN_MINUS: op = "-"; break;
            case TOKEN_MUL: op = "*"; break;
            case TOKEN_SLASH: op = "/"; break;
            case TOKEN_INT_DIV: op = "div"; break;
            case TOKEN_MOD: op = "%"; break;
            case TOKEN_SHL: op = "shl"; break;
            case TOKEN_SHR: op = "shr"; break;
            default: return 0;
        }
        if (isTextual(aetherTypeOf(e->left, env))) operand = e->left;
        else if (isTextual(aetherTypeOf(e->right, env))) operand = e->right;
    } else if (e->type == AST_UNARY_OP && e->token &&
               (e->token->type == TOKEN_MINUS || e->token->type == TOKEN_PLUS)) {
        op = e->token->type == TOKEN_MINUS ? "unary -" : "unary +";
        if (isTextual(aetherTypeOf(e->left, env))) operand = e->left;
    }
    if (!operand) return 0;
    char detail[320];
    /* Python's and Ruby's `"=" * 40`: a Text repeated (a walk-ahead of a
     * model tester's habits, Ruby's). */
    if (e->type == AST_BINARY_OP && e->token->type == TOKEN_MUL) {
        const AST *num = operand == e->left ? e->right : e->left;
        if (aetherTypeOf(num, env).kind == AETHER_T_INT) {
            char ts[64] = "s", ns[48] = "n";
            if (operand->type == AST_STRING && operand->token && operand->token->value &&
                strlen(operand->token->value) < 40 && !strpbrk(operand->token->value, "\"\\\n\t"))
                snprintf(ts, sizeof(ts), "\"%s\"", operand->token->value);
            else if (operand->type == AST_VARIABLE && operand->token && operand->token->value &&
                     strlen(operand->token->value) < 40)
                snprintf(ts, sizeof(ts), "%s", operand->token->value);
            if ((num->type == AST_NUMBER || num->type == AST_VARIABLE) && num->token && num->token->value &&
                strlen(num->token->value) < 40)
                snprintf(ns, sizeof(ns), "%s", num->token->value);
            snprintf(detail, sizeof(detail),
                     "`*` needs numbers, but an operand is Text: a Text is repeated with `repeat(%s, %s)`.", ts, ns);
            ruleReport(c, e, detail);
            return 1;
        }
    }
    snprintf(detail, sizeof(detail),
             "`%s` needs numbers, but an operand is Text: for a character's code use "
             "ord(c) (`ord(s[i]) - ord(\"0\")`), for the number in a Text parse_int(t) "
             "or parse_float(t).",
             op);
    ruleReport(c, e, detail);
    return 1;
}

/* The name a call was written with: `toon_len`, `len`, not the engine's
 * `YyjsonGetLength`, `length`. */
static const char *surfaceCallName(const AST *call) {
    const char *n = callName(call);
    const char *s = aetherAstCallSurfaceName(call);
    if (!s && n && call->token) s = aetherAstAliasSurfaceAtLine(call->token->line, n);
    /* A program writes `length` itself, and the listing's first Aether name
     * for the engine's `length` is `string_len`. */
    if (!s && n && !strcasecmp(n, "length")) return "length";
    if (!s && n) s = pscalAetherNameForBuiltin(n);
    return s ? s : n;
}

static bool isToonReaderName(const char *n) {
    return n && (!strncasecmp(n, "yyjsonget", 9) || !strcasecmp(n, "yyjsonhaskey") ||
                 !strcasecmp(n, "yyjsonhasindex") || !strcasecmp(n, "yyjsonisnull"));
}

static bool isToonHandle(AetherType t) {
    return t.kind == AETHER_T_HANDLE && t.name &&
           (!strcmp(t.name, "ToonNode") || !strcmp(t.name, "ToonDoc"));
}

/* LEN-001 at compile time: `len` handed a TOON handle or a scalar, or a TOON
 * reader (`toon_len`, `toon_at`, `toon_key`, `toon_get_*`) handed an Aether
 * value. All of these compiled and then stopped with the engine's uncoded
 * "Length expects a string or array argument." or "YyjsonGetLength expects a
 * single value handle.", naming no Aether builtin. */
static int ruleToonCrossing(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    if (e->type != AST_PROCEDURE_CALL || e->child_count < 1) return 0;
    const char *n = callName(e);
    if (!n) return 0;
    const AST *arg = e->children[0];
    AetherType at = aetherTypeOf(arg, env);
    if (at.kind == AETHER_T_UNKNOWN) return 0;
    char argText[96], have[96], detail[512];
    if (arg->type == AST_VARIABLE && arg->token && arg->token->value)
        snprintf(argText, sizeof(argText), "'%s'", arg->token->value);
    else
        snprintf(argText, sizeof(argText), "its argument");
    const char *argName = (arg->type == AST_VARIABLE && arg->token && arg->token->value)
                              ? arg->token->value
                              : (isToonHandle(at) && !strcmp(at.name, "ToonDoc")) ? "doc"
                              : isToonHandle(at) ? "node" : "x";
    aetherTypeFormat(at, have, sizeof(have));
    const char *shown = surfaceCallName(e);
    int line = nodeLine(e);
    if (!strcasecmp(n, "length") && e->child_count == 1) {
        if (isToonHandle(at)) {
            if (!strcmp(at.name, "ToonDoc"))
                snprintf(detail, sizeof(detail),
                         "`%s` counts an array, a Text or a map, and %s is a ToonDoc: count its "
                         "root array with `toon_len(toon_root(%s))`.", shown, argText, argName);
            else
                snprintf(detail, sizeof(detail),
                         "`%s` counts an array, a Text or a map, and %s is a ToonNode: count a "
                         "TOON array with `toon_len(%s)`.", shown, argText, argName);
            aetherSemanticReportCoded("TOON-001", "type", line > 0 ? line : 1, detail, 1);
            c->reported++;
            return 1;
        }
        /* An Int is judged only when it cannot be a handle: a handle variable,
         * or a call returning a ToonNode, is typed as the Int it lowers to, and
         * semantic.c names those (validateLengthOfHandle). A literal or
         * arithmetic, `length(n + 1)`, stopped at run time with
         * AETH-RUNTIME-LEN (a model tester, 2026-12-02). */
        bool intValue = at.kind == AETHER_T_INT &&
                        (arg->type == AST_NUMBER || arg->type == AST_BINARY_OP ||
                         arg->type == AST_UNARY_OP);
        if (at.kind == AETHER_T_REAL || at.kind == AETHER_T_BOOL || at.kind == AETHER_T_RECORD ||
            intValue) {
            snprintf(detail, sizeof(detail),
                     "`%s` counts an array, a Text or a map, and %s is %s.", shown, argText, have);
            ruleReport(c, e, detail);
            return 1;
        }
        return 0;
    }
    bool toonReader = isToonReaderName(n);
    /* An Int may be a handle variable (handles lower to Int), so only a value
     * that cannot be one is judged. */
    if (!toonReader || (at.kind != AETHER_T_ARRAY && at.kind != AETHER_T_TEXT &&
                        at.kind != AETHER_T_MAP && at.kind != AETHER_T_REAL &&
                        at.kind != AETHER_T_BOOL && at.kind != AETHER_T_RECORD))
        return 0;
    /* `toon_get_int(node, key)` reaches here as the key read nested in the
     * Int read: name the call the program wrote. */
    const AST *outer = e;
    while (outer->parent && outer->parent->type == AST_PROCEDURE_CALL &&
           outer->parent->child_count > 0 && outer->parent->children[0] == outer &&
           isToonReaderName(callName(outer->parent)))
        outer = outer->parent;
    if (outer != e) shown = surfaceCallName(outer);
    char fix[256];
    if (!strcasecmp(n, "yyjsongetlength"))
        snprintf(fix, sizeof(fix), "count it with `len(%s)`", argName);
    else if (!strcasecmp(n, "yyjsongetindex"))
        snprintf(fix, sizeof(fix), "index it with `%s[i]`", argName);
    else
        snprintf(fix, sizeof(fix),
                 "parse TOON or JSON text first: `let doc: ToonDoc = toon_parse(text);`, then "
                 "read `toon_root(doc)`");
    snprintf(detail, sizeof(detail), "`%s` reads a TOON node, and %s is %s: %s.", shown, argText,
             have, fix);
    aetherSemanticReportCoded("TOON-001", "type", line > 0 ? line : 1, detail, 1);
    c->reported++;
    return 1;
}

/* An if-expression (`if c { a } else { b }`, `c ? a : b`) whose branches have
 * two types. resolveConditionalType left it untyped, no rule judged it, and the
 * program stopped with the uncoded "Type mismatch: Cannot assign STRING to
 * integer." only when the other branch ran (a model tester's fourteenth round,
 * 2026-12-01). Int with Real, Text with a character and nil with a record
 * agree, as at every other sink. */
static int ruleTernaryBranches(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    if (e->type != AST_TERNARY || !e->right || !e->extra) return 0;
    AetherType a = aetherTypeOf(e->right, env), b = aetherTypeOf(e->extra, env);
    if (a.kind == AETHER_T_UNKNOWN || b.kind == AETHER_T_UNKNOWN) return 0;
    if (a.kind == AETHER_T_NIL || b.kind == AETHER_T_NIL) return 0;
    if (aetherTypeAgreement(a, b) != AETHER_AGREE_MISMATCH ||
        aetherTypeAgreement(b, a) != AETHER_AGREE_MISMATCH)
        return 0;
    char ta[96], tb[96], detail[448];
    aetherTypeFormat(a, ta, sizeof(ta));
    aetherTypeFormat(b, tb, sizeof(tb));
    /* `toon_key_or(node, "items", [])` lowers to a conditional, so a program
     * with no if-expression was told about its branches (an archived model
     * program, 2026-12-02). */
    if (a.kind == AETHER_T_HANDLE && b.kind != AETHER_T_HANDLE && !strcmp(ta, "ToonNode")) {
        snprintf(detail, sizeof(detail),
                 "the fallback for a ToonNode must be a ToonNode, but this one is %s: use "
                 "`toon_null()`, an empty node (its `toon_len` is 0).",
                 b.kind == AETHER_T_ARRAY && tb[0] == '?' ? "an array" : tb);
        ruleReport(c, e, detail);
        return 1;
    }
    snprintf(detail, sizeof(detail),
             "the two branches of this if-expression have different types, %s and %s, so "
             "its value has no one type. Give both branches the same type (convert one with "
             "int_to_text, parse_int, ...), or use an if statement.",
             ta, tb);
    ruleReport(c, e, detail);
    return 1;
}

static const char *comparisonOp(const AST *e) {
    if (e->type != AST_BINARY_OP || !e->token) return NULL;
    switch (e->token->type) {
        case TOKEN_EQUAL: return "==";
        case TOKEN_NOT_EQUAL: return "!=";
        case TOKEN_LESS: return "<";
        case TOKEN_LESS_EQUAL: return "<=";
        case TOKEN_GREATER: return ">";
        case TOKEN_GREATER_EQUAL: return ">=";
        default: return NULL;
    }
}

/* A comparison across Text, Bool and numbers. `"1" == 1` and `s < 3` compiled
 * and stopped at run time with the engine's "Operands not comparable for
 * operator '='. Left operand: UNICODESTRING, Right operand: INT64.", and
 * `1 < true` was silently false (the fourteenth round). Int with Real compares
 * as numbers, as documented. */
static int isToonBoolBackendCall(const AST *n) {
    if (!n || n->type != AST_PROCEDURE_CALL || !n->token || !n->token->value) return 0;
    const char *v = n->token->value;
    return !strcasecmp(v, "YyjsonGetBool") || !strcasecmp(v, "YyjsonHasKey") ||
           !strcasecmp(v, "YyjsonHasIndex") || !strcasecmp(v, "YyjsonIsNull");
}

/* Line `line` of the program's source, copied into buf ("" past the end). */
static void compareSourceLine(int line, char *buf, size_t n) {
    buf[0] = '\0';
    const char *w = aetherGetLastSource();
    for (int l = 1; w && *w && l < line; l++) {
        w = strchr(w, '\n');
        if (w) w++;
    }
    if (!w || !*w || line < 1) return;
    size_t k = strcspn(w, "\n");
    if (k >= n) return;
    memcpy(buf, w, k);
    buf[k] = '\0';
}

static int operandChar(char ch) {
    return isalnum((unsigned char)ch) || ch == '_' || ch == '.' || ch == '[' || ch == ']';
}

static int edgeWord(const char *w, size_t n) {
    static const char *const words[] = {"if", "while", "ret", "return", "and", "or", "loop"};
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++)
        if (strlen(words[i]) == n && !strncmp(w, words[i], n)) return 1;
    return 0;
}

/* What may stand before a compare's left operand so that the operand is the
 * whole side: the line's start, `(`, `,`, `{`, an `=` of a binding, `&&`,
 * `||`, or `if`/`while`/`ret`/`and`/`or`. `a + b == 3` reads `b` and is
 * refused, since `b` is not the side compared. */
static int operandEdgeBefore(const char *src, const char *lb) {
    const char *p = lb;
    while (p > src && (p[-1] == ' ' || p[-1] == '\t')) p--;
    if (p == src) return 1;
    char c = p[-1];
    if (c == '(' || c == ',' || c == '{') return 1;
    if (c == '=') return p - 1 == src || !strchr("=!<>+-*/%", p[-2]);
    if ((c == '&' || c == '|') && p - 1 > src && p[-2] == c) return 1;
    if (isalpha((unsigned char)c)) {
        const char *w = p;
        while (w > src && isalpha((unsigned char)w[-1])) w--;
        return edgeWord(w, (size_t)(p - w));
    }
    return 0;
}

/* What may follow the right operand: the line's end, `)`, `,`, `{`, `;`,
 * `&&`, `||`, or `and`/`or`. */
static int operandEdgeAfter(const char *re) {
    const char *p = re;
    while (*p == ' ' || *p == '\t') p++;
    if (!*p || *p == ')' || *p == ',' || *p == '{' || *p == ';') return 1;
    if ((*p == '&' || *p == '|') && p[1] == *p) return 1;
    if (!strncmp(p, "//", 2)) return 1;
    if (isalpha((unsigned char)*p)) {
        const char *w = p;
        while (isalpha((unsigned char)*w)) w++;
        return (w - p == 3 && !strncmp(p, "and", 3)) || (w - p == 2 && !strncmp(p, "or", 2));
    }
    return 0;
}

/* The two operands of the line's one ` op `, as plain spellings (`km`,
 * `best[0]`, `t.name`); 0 when the line shows anything else around it (a call,
 * a sum, two such operators). */
static int compareOperandsText(const char *src, const char *op, char *ls, size_t ln, char *rs,
                               size_t rn) {
    char pat[8];
    snprintf(pat, sizeof(pat), " %s ", op);
    const char *at = strstr(src, pat);
    if (!at || strstr(at + 1, pat)) return 0;
    const char *le = at, *lb = at;
    while (lb > src && operandChar(lb[-1])) lb--;
    const char *rb = at + strlen(pat), *re = rb;
    while (*re && operandChar(*re)) re++;
    if (lb == le || re == rb || !operandEdgeBefore(src, lb) || !operandEdgeAfter(re)) return 0;
    /* a name, or a whole number for the number's side */
    for (const char *s = lb, *e = le; s; s = (s == lb ? rb : NULL), e = re) {
        if (isalpha((unsigned char)*s) || *s == '_') continue;
        for (const char *p = s; p < e; p++)
            if (!isdigit((unsigned char)*p)) return 0;
    }
    for (const char *s = lb, *e = le; s; s = (s == lb ? rb : NULL), e = re) {
        int depth = 0;
        for (const char *p = s; p < e; p++) {
            if (*p == '[') depth++;
            else if (*p == ']' && --depth < 0) return 0;
        }
        if (depth) return 0;
    }
    if ((size_t)(le - lb) >= ln || (size_t)(re - rb) >= rn) return 0;
    memcpy(ls, lb, (size_t)(le - lb));
    ls[le - lb] = '\0';
    memcpy(rs, rb, (size_t)(re - rb));
    rs[re - rb] = '\0';
    return 1;
}

/* `best[0]` where the program fills `best` with a list literal whose part 0 is
 * not a number made Text and whose one other part is `int_to_text(...)`: the
 * number the compare wants is that part. Writes "`best[0]` is set from `city`
 * on line 37, and the number is `best[1]`" into buf. parse_int of a Text that
 * is not a number is 0, so `km > parse_int(best[0])` would run and pick the
 * wrong row (round 818's `best = [city, int_to_text(km)]`). */
static int listPartNumberHint(const char *text, char *buf, size_t n) {
    char name[64];
    const char *br = strchr(text, '[');
    if (!br || (size_t)(br - text) >= sizeof(name)) return 0;
    char *end = NULL;
    long k = strtol(br + 1, &end, 10);
    if (end == br + 1 || strcmp(end, "]") != 0 || k < 0 || k > 8) return 0;
    memcpy(name, text, (size_t)(br - text));
    name[br - text] = '\0';
    if (strchr(name, '.') || strchr(name, '[')) return 0;
    const char *src = aetherGetLastSource();
    size_t nl = strlen(name);
    int line = 1;
    for (const char *w = src; w && *w; line++) {
        const char *eol = strchr(w, '\n');
        const char *p = w;
        while (*p == ' ' || *p == '\t') p++;
        if (!strncmp(p, "let ", 4)) p += 4;
        if (!strncmp(p, name, nl) && !operandChar(p[nl])) {
            const char *q = p + nl;
            while (*q == ' ') q++;
            if (*q == ':') q = strchr(q, '=');
            if (q && (!eol || q < eol) && q[0] == '=' && q[1] != '=') {
                q++;
                while (*q == ' ') q++;
                if (*q == '[') {
                    /* the literal's top-level parts */
                    const char *part[9];
                    size_t plen[9];
                    int np = 0, depth = 0;
                    const char *s = q + 1, *x = q + 1;
                    for (; *x && (!eol || x < eol) && np < 9; x++) {
                        if (*x == '"') {
                            for (x++; *x && *x != '"' && (!eol || x < eol); x++)
                                if (*x == '\\' && x[1]) x++;
                            if (*x != '"') break;
                            continue;
                        }
                        if (*x == '(' || *x == '[') depth++;
                        else if ((*x == ')' || *x == ']') && depth > 0) depth--;
                        else if ((*x == ',' || *x == ']') && depth == 0) {
                            while (*s == ' ') s++;
                            part[np] = s;
                            plen[np++] = (size_t)(x - s);
                            s = x + 1;
                            if (*x == ']') break;
                        }
                    }
                    int num = -1, nums = 0;
                    for (int i = 0; i < np && *x == ']'; i++)
                        if (plen[i] > 12 && !strncmp(part[i], "int_to_text(", 12)) {
                            num = i;
                            nums++;
                        }
                    if (nums == 1 && num != k && k < np && part[k][0] != '"' &&
                        plen[k] < 48) {
                        snprintf(buf, n,
                                 "`%s` is set from `%.*s` on line %d, and the number is "
                                 "`%s[%d]`: compare with `parse_int(%s[%d])`",
                                 text, (int)plen[k], part[k], line, name, num, name, num);
                        return 1;
                    }
                }
            }
        }
        w = eol ? eol + 1 : NULL;
    }
    return 0;
}

static int ruleScalarCompare(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    const char *op = comparisonOp(e);
    if (!op) return 0;
    /* aetherWrapToonBoolSlot's own `(YyjsonGetBool(...) != 0)`: the backend
     * returns an Int 1/0 that the oracle types as the surface Bool. */
    if (isToonBoolBackendCall(e->left) || isToonBoolBackendCall(e->right)) return 0;
    AetherType l = aetherTypeOf(e->left, env), r = aetherTypeOf(e->right, env);
    int lt = isTextual(l), rt = isTextual(r);
    int lb = l.kind == AETHER_T_BOOL, rb = r.kind == AETHER_T_BOOL;
    int ln = isNumeric(l), rn = isNumeric(r);
    /* `p == 0` with a record and `a < b` between records compiled and
     * stopped with the back end's uncoded "Operands not comparable" /
     * "Invalid operator for pointer comparison" when they ran (the campaign,
     * 2026-12-16). Warnings: a branch that never runs them ran (D75). */
    {
        int lr = l.kind == AETHER_T_RECORD, rr = r.kind == AETHER_T_RECORD;
        int eqOp = !strcmp(op, "==") || !strcmp(op, "!=");
        const char *msg = NULL;
        char rdetail[300];
        if ((lr && (rt || rb || rn)) || (rr && (lt || lb || ln))) {
            char tl[96], tr[96];
            aetherTypeFormat(l, tl, sizeof(tl));
            aetherTypeFormat(r, tr, sizeof(tr));
            snprintf(rdetail, sizeof(rdetail),
                     "`%s` compares %s %s with %s %s, which never compare: compare a field (`p.x == 0`), "
                     "or the record with `nil`.", op,
                     strchr("AEIOU", tl[0]) ? "an" : "a", tl, strchr("AEIOU", tr[0]) ? "an" : "a", tr);
            msg = rdetail;
        } else if (lr && rr && !eqOp) {
            snprintf(rdetail, sizeof(rdetail),
                     "records have no order, so `%s` cannot compare them: compare a field "
                     "(`a.n %s b.n`).", op, op);
            msg = rdetail;
        }
        if (msg) {
            int at = nodeLine(e);
            aetherSemanticReportCoded("TYPE-001", "type", at > 0 ? at : 1, msg, 1);
            return 0;
        }
    }
    if (!((lt && (rn || rb)) || (rt && (ln || lb)) || (lb && rn) || (rb && ln))) return 0;
    char tl[96], tr[96], detail[768];
    aetherTypeFormat(l, tl, sizeof(tl));
    aetherTypeFormat(r, tr, sizeof(tr));
    int n = snprintf(detail, sizeof(detail),
                     "`%s` compares %s %s with %s %s, and values of different types never "
                     "compare. ",
                     op, strchr("AEIOU", tl[0]) ? "an" : "a", tl,
                     strchr("AEIOU", tr[0]) ? "an" : "a", tr);
    /* A number and a Text the line spells plainly: name both, and say what
     * parse_int does with a Text that is not a number. */
    char line[512], ls[96], rs[96], part[256];
    if ((l.kind == AETHER_T_TEXT && rn) || (r.kind == AETHER_T_TEXT && ln))
        compareSourceLine(nodeLine(e), line, sizeof(line));
    else line[0] = '\0';
    if (line[0] && compareOperandsText(line, op, ls, sizeof(ls), rs, sizeof(rs))) {
        const char *ts = lt ? ls : rs, *ns = lt ? rs : ls;
        int eq = !strcmp(op, "==") || !strcmp(op, "!=");
        if (listPartNumberHint(ts, part, sizeof(part)))
            snprintf(detail + n, sizeof(detail) - (size_t)n, "%s.", part);
        else
            snprintf(detail + n, sizeof(detail) - (size_t)n,
                     "Convert one side first: `parse_int(%s)` if it holds a number (parse_int "
                     "gives 0 for a Text that does not start with one)%s%s%s.",
                     ts, eq ? ", or `int_to_text(" : "", eq ? ns : "", eq ? ")`" : "");
    } else {
        snprintf(detail + n, sizeof(detail) - (size_t)n,
                 "Convert one side first: int_to_text(n) or parse_int(t) for a number and a "
                 "Text; for a Bool, compare it with true or false, or the number with 0.");
    }
    ruleReport(c, e, detail);
    return 1;
}

/* An array beside a single value: `loop queue < 0 {` (a benchmark BFS)
 * compiled and stopped at run time with the backend's uncoded "Operands not
 * comparable for operator '<'. Left operand: ARRAY, Right operand: INTEGER."
 * (A map beside one has ruleMapExpr's error.) */
static int ruleArrayScalarCompare(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    const char *op = comparisonOp(e);
    if (!op) return 0;
    AetherType l = aetherTypeOf(e->left, env), r = aetherTypeOf(e->right, env);
    int la = l.kind == AETHER_T_ARRAY, ra = r.kind == AETHER_T_ARRAY;
    if (la == ra) return 0;
    AetherType arr = la ? l : r, one = la ? r : l;
    if (!(isNumeric(one) || isTextual(one) || one.kind == AETHER_T_BOOL)) return 0;
    const AST *an = la ? e->left : e->right;
    const char *nm = (an && an->type == AST_VARIABLE && an->token && an->token->value)
                         ? an->token->value : "xs";
    char ta[96], to[96], detail[640];
    aetherTypeFormat(arr, ta, sizeof(ta));
    aetherTypeFormat(one, to, sizeof(to));
    snprintf(detail, sizeof(detail),
             "`%s` compares %s %s with %s %s, and an array never compares with a single "
             "value. Compare its length (`length(%s) %s ...`) or one of its elements "
             "(`%s[i] %s ...`).",
             op, strchr("AEIOU", ta[0]) ? "an" : "a", ta,
             strchr("AEIOU", to[0]) ? "an" : "a", to, nm, op, nm, op);
    ruleReport(c, e, detail);
    return 1;
}

/* `sorted(m)` of a map, Python's sorted(dict) for its keys in order (a model
 * tester's round 1005): it compiled and stopped at run time with
 * AETH-RUNTIME-ARG-TYPE, and in a typed `let` the error said only that the
 * value is a Map. */
static int ruleSortedMap(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    if (e->type != AST_PROCEDURE_CALL || e->child_count < 1) return 0;
    const char *fn = callName(e);
    if (!fn) return 0;
    if (strncasecmp(fn, "aether_", 7) == 0) fn += 7;
    if (strcasecmp(fn, "sorted") != 0) return 0;
    const AST *a = e->children[0];
    AetherType t = aetherTypeOf(a, env);
    if (t.kind != AETHER_T_MAP) return 0;
    const char *nm = (a && a->type == AST_VARIABLE && a->token && a->token->value) ? a->token->value : "m";
    char tm[96], detail[512];
    aetherTypeFormat(t, tm, sizeof(tm));
    snprintf(detail, sizeof(detail),
             "sorted() takes an array, and `%s` is a %s. Its keys in order are "
             "`sorted(keys(%s))`; its values in order, `sorted(values(%s))`.",
             nm, tm, nm, nm);
    ruleReport(c, e, detail);
    return 1;
}

static int isLogicalOpText(const char *v) {
    return v && (!strcmp(v, "&&") || !strcmp(v, "||") || !strcasecmp(v, "and") ||
                 !strcasecmp(v, "or"));
}

/* Bool where a number is needed, and a number or Text where a Bool is. `true +
 * true` printed 2, `x && y` on two Ints was true, `0 || 3` true and `!2`
 * false, all with no message, while `if 1 { }` is TYPE-001 (the fourteenth
 * round). `+` with a Text side joins text and is left alone. */
static int ruleBoolOperands(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    if (!e->token) return 0;
    char detail[448], ty[96];
    if (e->type == AST_BINARY_OP) {
        int logical = (e->token->type == TOKEN_AND || e->token->type == TOKEN_OR) &&
                      isLogicalOpText(e->token->value);
        AetherType l = aetherTypeOf(e->left, env), r = aetherTypeOf(e->right, env);
        if (logical) {
            const AST *side = NULL;
            AetherType st = l;
            if (l.kind != AETHER_T_UNKNOWN && l.kind != AETHER_T_BOOL &&
                (isNumeric(l) || isTextual(l))) {
                side = e->left;
            } else if (r.kind != AETHER_T_UNKNOWN && r.kind != AETHER_T_BOOL &&
                       (isNumeric(r) || isTextual(r))) {
                side = e->right;
                st = r;
            }
            if (!side) return 0;
            char jsGet[160], jsWhat[160];
            if (e->token->type == TOKEN_OR && side == e->left &&
                jsKeyDefault(nodeLine(e), jsGet, sizeof(jsGet), jsWhat, sizeof(jsWhat))) {
                snprintf(detail, sizeof(detail),
                         "`%s` is JavaScript's default for a key that is not there yet, and here `||` joins "
                         "two Bools: Aether writes it `%s`.", jsWhat, jsGet);
                ruleReport(c, e, detail);
                return 1;
            }
            aetherTypeFormat(st, ty, sizeof(ty));
            snprintf(detail, sizeof(detail),
                     "`%s` joins two Bools, but this side is %s: compare it first, `n != 0` "
                     "for a number or `t != \"\"` for a Text.",
                     e->token->value, ty);
            ruleReport(c, side, detail);
            return 1;
        }
        const char *op = NULL;
        switch (e->token->type) {
            case TOKEN_PLUS: op = "+"; break;
            case TOKEN_MINUS: op = "-"; break;
            case TOKEN_MUL: op = "*"; break;
            case TOKEN_SLASH: op = "/"; break;
            case TOKEN_INT_DIV: op = "div"; break;
            case TOKEN_MOD: op = "%"; break;
            default: return 0;
        }
        if (e->token->type == TOKEN_PLUS && (isTextual(l) || isTextual(r))) {
            /* `"xs = " + xs` joined the list's place in memory, "ARRAY(dims:1,
             * ...)". It ran on 1.0, so it is a warning (D75). */
            AetherType other = isTextual(l) ? r : l;
            if (other.kind == AETHER_T_ARRAY || other.kind == AETHER_T_RECORD) {
                snprintf(detail, sizeof(detail), other.kind == AETHER_T_ARRAY
                         ? "a list joined to a Text gives its place in memory, not its values: join them "
                           "with `join(ts, \", \")` (a Text[]) or a loop."
                         : "a record joined to a Text gives its inside layout: join its fields, "
                           "`\"n = \" + p.n`.");
                int at = nodeLine(e);
                aetherSemanticReportCoded("TYPE-001", "type", at > 0 ? at : 1, detail, 0);
            }
            return 0;
        }
        if (l.kind != AETHER_T_BOOL && r.kind != AETHER_T_BOOL) return 0;
        /* `(totals[name] || 0) + pts`: the `||` tells it whole (jsKeyDefault). */
        {
            const AST *bo = l.kind == AETHER_T_BOOL ? e->left : e->right;
            char jsGet[160], jsWhat[160];
            if (bo && bo->type == AST_BINARY_OP && bo->token && bo->token->type == TOKEN_OR &&
                jsKeyDefault(nodeLine(e), jsGet, sizeof(jsGet), jsWhat, sizeof(jsWhat)))
                return 0;
        }
        snprintf(detail, sizeof(detail),
                 "`%s` needs numbers, but an operand is Bool: to count a Bool, use "
                 "`if b { 1 } else { 0 }`.",
                 op);
        ruleReport(c, e, detail);
        return 1;
    }
    if (e->type == AST_UNARY_OP && e->token->type == TOKEN_NOT) {
        AetherType t = aetherTypeOf(e->left, env);
        /* The `!` of a contract's guard is the compiler's (buildContractGuard). */
        if (e->token->value && e->token->value[0] == '@') {
            /* `@pre ok = true` sets ok and always passes. It ran on 1.0, so it
             * warns (D75); on a value that is not a Bool it never ran. */
            if (t.kind == AETHER_T_BOOL && e->left && e->left->type == AST_ASSIGN) {
                snprintf(detail, sizeof(detail),
                         "this %s assigns with `=`, so it changes the value and always passes when it "
                         "sets true: write `==` to test equality.",
                         e->token->value);
                aetherSemanticReportCoded("ANN-001", "contract", e->token->line > 0 ? e->token->line : 1,
                                          detail, 0);
                return 0;
            }
            if (t.kind == AETHER_T_UNKNOWN || t.kind == AETHER_T_BOOL) return 0;
            if (e->left && e->left->type == AST_ASSIGN) {
                ruleReport(c, e, "`=` assigns, it does not compare: write `==` to test equality "
                                 "(an assignment is not a condition).");
                return 1;
            }
            aetherTypeFormat(t, ty, sizeof(ty));
            snprintf(detail, sizeof(detail),
                     "a %s condition must be Bool, but this value is %s: compare it "
                     "explicitly (`n != 0`, `s != \"\"`, `length(xs) > 0`).",
                     e->token->value, ty);
            ruleReport(c, e, detail);
            return 1;
        }
        if (!isNumeric(t) && !isTextual(t)) return 0;
        /* D99: `!n` on an Int asks whether it is zero, as on 1.0. */
        if (t.kind == AETHER_T_INT) return 0;
        aetherTypeFormat(t, ty, sizeof(ty));
        /* `if not name {` on a Text (a model tester's Python series, round
         * 1238): the test in the name's own words */
        const char *vn = e->left && e->left->type == AST_VARIABLE && e->left->token ? e->left->token->value : NULL;
        if (vn && strlen(vn) < 64 && isTextual(t))
            snprintf(detail, sizeof(detail),
                     "`!` negates a Bool, but `%s` is %s: write `%s == \"\"` to test that it is empty.", vn, ty, vn);
        else if (vn && strlen(vn) < 64 && t.kind == AETHER_T_REAL)
            snprintf(detail, sizeof(detail),
                     "`!` negates a Bool, but `%s` is %s: write `%s == 0.0` to test that it is zero.", vn, ty, vn);
        else
            snprintf(detail, sizeof(detail),
                     "`!` negates a Bool, but this value is %s: write `n == 0` for a number or "
                     "`t == \"\"` for a Text.",
                     ty);
        ruleReport(c, e, detail);
        return 1;
    }
    if (e->type == AST_UNARY_OP &&
        (e->token->type == TOKEN_MINUS || e->token->type == TOKEN_PLUS) &&
        aetherTypeOf(e->left, env).kind == AETHER_T_BOOL) {
        snprintf(detail, sizeof(detail),
                 "unary `%s` needs a number, but this value is Bool.",
                 e->token->type == TOKEN_MINUS ? "-" : "+");
        ruleReport(c, e, detail);
        return 1;
    }
    return 0;
}

/* 1 when `e` calls a fn declared `-> Void` or a builtin the table lists as
 * returning nothing. Map builtins and unknown names answer 0. */
static int callIsKnownVoid(const AST *e, const AetherTypeEnv *env) {
    if (!e || e->type != AST_PROCEDURE_CALL) return 0;
    const AST *fn = lookupCallee(e, env);
    if (fn) return fn->type == AST_PROCEDURE_DECL;
    const char *n = callName(e);
    if (!n || strncasecmp(n, "aether_map_", 11) == 0) return 0;
    const BuiltinRet *b = findBuiltin(n);
    if (b) return b->ret == AETHER_T_VOID;
    /* Not in the table: the return type its builtins_json signature documents.
     * `println("ok=", mstream_write_byte(ms, 68))` (the engine's
     * mstreamappendbyte, missing above) printed `<VOID_TYPE>` and ran on, where
     * write_file in the same place is TYPE-001 (a model tester, 2026-12-02). */
    return aetherBuiltinDocumentedVoid(n);
}

int aetherCallIsKnownVoid(const AST *e) {
    return callIsKnownVoid(e, NULL);
}

/* A call that returns nothing, used as a value. `println(write_file(p, s))`
 * stopped in the backend with "Built-in procedure 'aether_write_file' cannot
 * be used as a function in an expression": no code, no file, and a name no
 * program can write (a model tester, 2026-11-30). A declared binding already
 * gets TYPE-001 through the sink rule. Only plain value positions are judged:
 * `par` lowers its branch statements into calls whose arguments are the
 * branches' own Void calls, which the walker sees as arguments. */
static void reportVoidValue(RuleCtx *c, const AST *e) {
    if (c->voidSaid == e) return;
    c->voidSaid = e;
    const char *fname = callName(e);
    /* The name the program wrote, not the engine's (mstreamappendbyte). */
    const char *written = fname ? pscalAetherNameForBuiltin(fname) : NULL;
    if (written) fname = written;
    else if (fname && strcasecmp(fname, "halt") == 0) fname = "exit";
    else if (fname && strncasecmp(fname, "aether_", 7) == 0) fname += 7;
    char detail[256];
    snprintf(detail, sizeof(detail),
             "%s returns nothing, so it cannot be used as a value: call it as a statement, "
             "`%s(...);`.",
             fname ? fname : "this call", fname ? fname : "f");
    ruleReport(c, e, detail);
}

/* The uses of a value that ruleVoidValue judges by itself. */
static int voidUseJudged(AetherUseKind k) {
    switch (k) {
        case AETHER_USE_PRINT: case AETHER_USE_COMPARE: case AETHER_USE_MUL:
        case AETHER_USE_DIV: case AETHER_USE_MOD: case AETHER_USE_INT_DIV:
        case AETHER_USE_INDEX: case AETHER_USE_RANGE_BOUND: case AETHER_USE_CONDITION:
            return 1;
        default:
            return 0;
    }
}

/* The engine refuses a routine that returns nothing as a value wherever it stands,
 * but not a method: some programs run with one. */
static int refusedVoidCall(const AST *e, const AetherTypeEnv *env) {
    return e && e->type == AST_PROCEDURE_CALL && !e->left && callIsKnownVoid(e, env);
}

static int ruleVoidValue(RuleCtx *c, const AST *e, const AetherUse *use, const AetherTypeEnv *env) {
    if (voidUseJudged(use->kind)) {
        if (!callIsKnownVoid(e, env)) return 0;
    } else if (use->kind == AETHER_USE_INFERRED || use->kind == AETHER_USE_VOID_RET) {
        if (!refusedVoidCall(e, env)) return 0;
    } else {
        return 0;
    }
    reportVoidValue(c, e);
    return 1;
}

/* The same call as an operand or as a builtin's argument: `1 + show()`, `!show()`,
 * `abs(show())`, `t[0..show()]` stopped in the backend with "Procedure 'show' cannot
 * be used as a function.", no code and no hint (a model tester, 2026-12-03). A
 * thread's call is the child of its own node, so it is never an operand here. */
static int ruleVoidOperands(RuleCtx *c, const AST *e, const AetherTypeEnv *env) {
    int said = 0;
    if (e->type == AST_BINARY_OP || e->type == AST_UNARY_OP) {
        const AST *side[2] = {e->left, e->type == AST_BINARY_OP ? e->right : NULL};
        for (int i = 0; i < 2; i++)
            if (refusedVoidCall(side[i], env)) { reportVoidValue(c, side[i]); said = 1; }
    } else if (e->type == AST_PROCEDURE_CALL && !e->left && !lookupCallee(e, env)) {
        for (int i = 0; i < e->child_count; i++)
            if (refusedVoidCall(e->children[i], env)) { reportVoidValue(c, e->children[i]); said = 1; }
    }
    return said;
}

static void ruleExpr(void *vctx, AST *e, const AetherUse *use, const AetherTypeEnv *env) {
    RuleCtx *c = (RuleCtx *)vctx;
    realizeLooseLiteral(e, env);
    if (ruleVoidValue(c, e, use, env)) return;
    if (ruleVoidOperands(c, e, env)) return;
    if (ruleToonCrossing(c, e, env)) return;
    if (ruleMapExpr(c, e, env)) return;
    if (ruleTernaryBranches(c, e, env)) return;
    if (ruleScalarCompare(c, e, env)) return;
    if (ruleArrayScalarCompare(c, e, env)) return;
    if (ruleSortedMap(c, e, env)) return;
    if (ruleBoolOperands(c, e, env)) return;
    if (ruleTextArithmetic(c, e, env)) return;
    /* D8 V-strict: a call statement that hands over an array and throws away
     * the array it returns (`sortDesc(xs);`, `sorted(xs);`) leaves xs as it
     * was, because arrays are values. A map (D68) is a value the same way. */
    AetherTypeKind retKind = aetherTypeOf(e, env).kind;
    if (use->kind == AETHER_USE_NONE && e->type == AST_PROCEDURE_CALL &&
        (retKind == AETHER_T_ARRAY || retKind == AETHER_T_MAP)) {
        int isMap = retKind == AETHER_T_MAP;
        for (int i = 0; i < e->child_count; i++) {
            const AST *a = e->children[i];
            if (!a || aetherTypeOf(a, env).kind != retKind) continue;
            char shown[96], detail[768];
            const char *fname = callName(e);
            if (fname && strncasecmp(fname, "aether_", 7) == 0) fname += 7;
            if (a->type == AST_VARIABLE && a->token && a->token->value)
                snprintf(shown, sizeof(shown), "%s", a->token->value);
            else
                snprintf(shown, sizeof(shown), isMap ? "m" : "xs");
            snprintf(detail, sizeof(detail),
                     "the %s %s() returns is thrown away. %s are values, so the call "
                     "cannot change `%s` itself: return it and reassign, `%s = %s(%s%s)`.",
                     isMap ? "map" : "array", fname ? fname : "f", isMap ? "Maps" : "Arrays",
                     shown, shown, fname ? fname : "f", shown, e->child_count > 1 ? ", ..." : "");
            int line = nodeLine(e);
            aetherSemanticReportCoded("ARR-001", "array-mutation", line > 0 ? line : 1, detail, 1);
            c->reported++;
            break;
        }
    }
    if (e->type == AST_BINARY_OP && e->token &&
        (e->token->type == TOKEN_EQUAL || e->token->type == TOKEN_NOT_EQUAL)) {
        ruleRecordCompare(c, e, env);
    }
    if (ruleNumericSelection(c, e, env)) return;
    if (ruleNumberFunction(c, e, env)) return;
    if (ruleMixedBitwise(c, e, env)) return;
    if (ruleTaskTarget(c, e)) return;
    ruleCalledValue(c, e, env);
    if (ruleTaskArgType(c, e, env)) return;
    if (ruleArrayPlus(c, e, env)) return;
    /* same(a, b) is identity, which only records have. */
    if (e->type == AST_PROCEDURE_CALL && callName(e) && strcasecmp(callName(e), "aether_same") == 0) {
        for (int i = 0; i < e->child_count; i++) {
            AetherType at = aetherTypeOf(e->children[i], env);
            if (at.kind == AETHER_T_UNKNOWN || at.kind == AETHER_T_RECORD || at.kind == AETHER_T_NIL)
                continue;
            char got[96], detail[256];
            aetherTypeFormat(at, got, sizeof(got));
            snprintf(detail, sizeof(detail),
                     "same() tests whether two records are the same record; this value is %s. "
                     "Compare values with `==`.",
                     got);
            ruleReport(c, e->children[i], detail);
            break;
        }
    }
    if (e->type == AST_FIELD_ACCESS && e->right && e->right->token && e->right->token->value) {
        AetherType rt = aetherTypeOf(e->left, env);
        if (rt.kind == AETHER_T_RECORD && rt.name)
            ruleFieldName(c, e, rt.name, e->right->token->value);
        return;
    }
    if (e->type == AST_NEW && e->extra && e->token && e->token->value) {
        for (int i = 0; i < e->extra->child_count; i++) {
            const AST *fi = e->extra->children[i];
            if (fi && fi->type == AST_ASSIGN && fi->left && fi->left->token && fi->left->token->value) {
                ruleFieldName(c, fi, e->token->value, fi->left->token->value);
                /* The last value won without a word; it ran on 1.0 (D75). */
                for (int k = 0; k < i; k++) {
                    const AST *fk = e->extra->children[k];
                    if (!fk || fk->type != AST_ASSIGN || !fk->left || !fk->left->token ||
                        !fk->left->token->value ||
                        strcmp(fk->left->token->value, fi->left->token->value) != 0)
                        continue;
                    char twice[200];
                    snprintf(twice, sizeof(twice),
                             "field '%.60s' is given twice in this record: the first value is ignored. "
                             "Delete one of them.", fi->left->token->value);
                    int at = nodeLine(fi);
                    aetherSemanticReportCoded("NAME-001", "redeclaration", at > 0 ? at : 1, twice, 0);
                    break;
                }
            }
        }
    }
    /* A condition must be a Bool. `if x = 2 { ... }` assigned 2 to x and took
     * the branch (an assignment is an expression in the shared engine, and an
     * Int is truthy there), and `if n { ... }` on an Int ran as `n != 0`. */
    if (use->kind == AETHER_USE_CONDITION) {
        if (e->type == AST_ASSIGN) {
            ruleReport(c, e,
                       "`=` assigns, it does not compare: write `==` to test equality "
                       "(an assignment is not a condition).");
            return;
        }
        AetherType ct = aetherTypeOf(e, env);
        if (ct.kind != AETHER_T_UNKNOWN && ct.kind != AETHER_T_BOOL) {
            char got[96], detail[256];
            aetherTypeFormat(ct, got, sizeof(got));
            snprintf(detail, sizeof(detail),
                     "a condition must be Bool, but this value is %s: compare it "
                     "explicitly (`n != 0`, `s != \"\"`, `length(xs) > 0`).",
                     got);
            ruleReport(c, e, detail);
            return;
        }
    }
    if (realRulesOn() && (use->kind == AETHER_USE_MOD || use->kind == AETHER_USE_INT_DIV) &&
        aetherTypeOf(e, env).kind == AETHER_T_REAL) {
        /* One report per operator: when both operands are Real, the left one
         * speaks for the expression. */
        const AST *op = e->parent;
        if (op && op->type == AST_BINARY_OP && op->right == e && op->left &&
            aetherTypeOf(op->left, env).kind == AETHER_T_REAL)
            return;
        reportRealInIntPosition(c, e, use->kind == AETHER_USE_MOD ? "`%`" : "`div`");
        return;
    }
    /* D4 B+: `/` is always Real, so a quotient that reaches an Int-only place
     * is a coded error rather than a silent truncation: an index (array or
     * Text; `xs[n / 2]` used to index 1 for 3.5 / 2 = 1.75) and a range bound
     * (D18: `loop i in 0..n / 2`, its lower bound and its step). */
    if (realRulesOn() && aetherTypeOf(e, env).kind == AETHER_T_REAL) {
        if (use->kind == AETHER_USE_INDEX) {
            reportRealInIntPosition(c, e, "an index");
            return;
        }
        if (use->kind == AETHER_USE_RANGE_BOUND || aetherAstIsRangeBound(e)) {
            reportRealInIntPosition(c, e, "a loop range bound");
            return;
        }
    }
    /* `word[flag]` with a Bool index ran as 0 or 1: TYPE-001 (D130). */
    if (use->kind == AETHER_USE_INDEX) {
        /* (a Text range bound is checked where the loop is parsed: the
         * bound registry here is keyed by address, which a freed node's
         * successor can reuse.) A Text index keeps its run-time
         * AETH-RUNTIME-INDEX-KEY (D75). */
        AetherType bt = aetherTypeOf(e, env);
        if (bt.kind == AETHER_T_BOOL) {
            int at = nodeLine(e);
            aetherSemanticReportCoded("TYPE-001", "type", at > 0 ? at : 1,
                                      "an index is an Int, but this value is Bool: write `if b { 1 } else { 0 }` "
                                      "for 1 when true and 0 when false.", 1);
            return;
        }
    }
    if (realRulesOn() && e->type == AST_BINARY_OP && e->token &&
        (e->token->type == TOKEN_SHL || e->token->type == TOKEN_SHR) &&
        (aetherTypeOf(e->left, env).kind == AETHER_T_REAL ||
         aetherTypeOf(e->right, env).kind == AETHER_T_REAL)) {
        reportRealInIntPosition(c, e, e->token->type == TOKEN_SHL ? "`shl`" : "`shr`");
        return;
    }
    /* W8-15 (D14): an array printed the VM's `ARRAY(dims:1, ...)` header and
     * exited 0. There is no array output format for a model to guess.
     * A record or a tuple printed the VM's pointer dump, `POINTER(@0x... ->
     * RECORD{...})`, with a heap address that changes from run to run and
     * nameless fields, and exited 0: the same rule, by D14's reasoning. */
    if (isWriteCall(e)) {
        const char *fn = e->type == AST_WRITELN ? "println" : "print";
        for (int i = 0; i < e->child_count; i++) {
            const AST *a = e->children[i];
            if (a && a->type == AST_FORMATTED_EXPR) a = a->left;
            if (!a) continue;
            AetherType t = aetherTypeOf(a, env);
            char detail[200];
            if (t.kind == AETHER_T_ARRAY) {
                snprintf(detail, sizeof detail,
                         "%s cannot print an array: loop over it and print each "
                         "element (`loop x in xs { ... }`).", fn);
            } else if (t.kind == AETHER_T_RECORD && t.name &&
                       strncmp(t.name, "__AetherTuple", 13) == 0) {
                snprintf(detail, sizeof detail,
                         "%s cannot print a tuple: print its elements (`%s(t.0, \" \", t.1)`), "
                         "or destructure it first.", fn, fn);
            } else if (t.kind == AETHER_T_RECORD) {
                snprintf(detail, sizeof detail,
                         "%s cannot print a record%s%s: print its fields (`%s(p.x, \" \", p.y)`).",
                         fn, t.name ? " of type " : "", t.name ? t.name : "", fn);
            } else {
                continue;
            }
            ruleReport(c, e, detail);
            break;
        }
        return;
    }
    /* W8-15 (D14): int(Text) was 0, int(s[i]) the code point ("7" -> 55),
     * real(Text) an uncoded VM error. */
    const char *cast = numberCastName(e);
    if (cast && !lookupCallee(e, env) && isTextual(aetherTypeOf(e->children[0], env))) {
        char detail[256];
        snprintf(detail, sizeof(detail),
                 "%s() converts numbers, not Text: for the number in a Text use %s, for a "
                 "character code use ord(c).",
                 cast, strcmp(cast, "int") == 0 ? "parse_int(t)" : "parse_float(t)");
        ruleReport(c, e, detail);
    }
}

/* W4-32 (D34), a stopgap until File is reference-counted (W5): a File copy is
 * not retained (pscal-core utils.c), so a File passed, returned, stored in a
 * record field or copied into a second binding crashed with rc 139 and empty
 * output, or corrupted the heap and exited 0. Delete with W5's File retain. */
/* By VarType: `File` lowers to rea's `text` keyword, whose type node the
 * oracle's name table would read as Text. */
static int isFileDecl(const AST *decl) {
    return decl && (decl->var_type == TYPE_FILE || (decl->right && decl->right->var_type == TYPE_FILE));
}

static void reportFileStopgap(RuleCtx *c, const AST *at, const char *what) {
    int line = nodeLine(at);
    for (int i = 0; i < c->fileLineCount; i++)
        if (c->fileLines[i] == line) return;
    if (c->fileLineCount < 32) c->fileLines[c->fileLineCount++] = line;
    char detail[320];
    snprintf(detail, sizeof(detail),
             "a File cannot be %s yet: its copies are not tracked and the program crashes. "
             "Use one top-level `let f: File;` that helpers read, or pass the path as Text "
             "and open the file in the helper.",
             what);
    ruleReport(c, at, detail);
}

static void fileScan(RuleCtx *c, const AST *n) {
    if (!n || astNoRoomFor(n)) return;
    switch (n->type) {
        case AST_FUNCTION_DECL:
        case AST_PROCEDURE_DECL:
            for (int i = 0; i < n->child_count; i++) {
                const AST *prm = n->children[i];
                if (prm && prm->type == AST_VAR_DECL && isFileDecl(prm))
                    reportFileStopgap(c, prm, "a parameter");
            }
            if (n->type == AST_FUNCTION_DECL && n->var_type == TYPE_FILE)
                reportFileStopgap(c, n->right ? n->right : n, "a return value");
            break;
        case AST_TYPE_DECL:
            if (n->left && n->left->type == AST_RECORD_TYPE) {
                for (int i = 0; i < n->left->child_count; i++) {
                    const AST *f = n->left->children[i];
                    if (f && f->type == AST_VAR_DECL && isFileDecl(f))
                        reportFileStopgap(c, f, "a record field");
                }
            }
            return;
        case AST_VAR_DECL:
            if (n->left && isFileDecl(n)) reportFileStopgap(c, n, "copied into a `let`");
            return;
        case AST_ASSIGN:
            if (n->left && n->left->type == AST_VARIABLE && n->left->var_type == TYPE_FILE)
                reportFileStopgap(c, n, "assigned to another File");
            break;
        default:
            break;
    }
    fileScan(c, astOwnLeft(n));
    fileScan(c, n->right);
    fileScan(c, n->extra);
    for (int i = 0; i < n->child_count; i++) fileScan(c, n->children[i]);
}

void aetherTypedRules(AST *root) {
    if (!root) return;
    RuleCtx c;
    memset(&c, 0, sizeof(c));
    fileScan(&c, root);
    AetherTypedVisitor v;
    memset(&v, 0, sizeof(v));
    v.ctx = &c;
    v.onExpr = ruleExpr;
    v.onSink = ruleSink;
    aetherTypedWalk(root, &v);
}

/* ------------------------------------------------------------------ */
/* The dump (AETHER_DUMP_TYPES)                                        */
/* ------------------------------------------------------------------ */

typedef struct {
    FILE *out;
    const char *path;
} DumpCtx;

static int nodeLine(const AST *n) {
    for (int depth = 0; n && depth < 8; depth++) {
        if (n->token && n->token->line > 0) return n->token->line;
        n = n->left ? n->left : (n->child_count > 0 ? n->children[0] : NULL);
    }
    return 0;
}

static void dumpSink(void *vctx, const AST *site, const AST *value, const AetherUse *use,
                     const AetherTypeEnv *env) {
    DumpCtx *d = (DumpCtx *)vctx;
    char want[96], have[96];
    AetherType t = aetherTypeOf(value, env);
    AetherAgreement a = aetherTypeAgreement(use->want, t);
    int line = nodeLine(value);
    if (line <= 0) line = nodeLine(site);
    fprintf(d->out, "%d\t%s\t%s\t%s\t%s\t%s\n", line, use->sinkLabel ? use->sinkLabel : "sink",
            astTypeToString(value->type), aetherTypeFormat(use->want, want, sizeof(want)),
            aetherTypeFormat(t, have, sizeof(have)), aetherAgreementName(a));
}

void aetherTypedPass(AST *root) {
    const char *target = aetherDumpTypesTarget();
    if (!target || !root) return;
    DumpCtx d;
    int toStdout = strcmp(target, "1") == 0;
    d.out = toStdout ? stdout : fopen(target, "w");
    d.path = aetherSemanticGetSourcePath();
    if (!d.out) {
        fprintf(stderr, "AETHER_DUMP_TYPES: cannot open '%s' for writing.\n", target);
        return;
    }
    fprintf(d.out, "# aether type oracle: line\tsink\texpr\tdeclared\toracle\tagreement\n");
    AetherTypedVisitor v;
    memset(&v, 0, sizeof(v));
    v.ctx = &d;
    v.onSink = dumpSink;
    aetherTypedWalk(root, &v);
    if (toStdout) {
        fflush(stdout);
        exit(pascal_semantic_error_count > 0 ? 1 : 0);
    }
    fclose(d.out);
}
