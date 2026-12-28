/*
 * ast_lower.c -- Aether AST desugarings (lowering).
 *
 * Array append/concat/slice, tuple returns and `let (a, b) = f();`
 * destructuring, record-literal initialisation, `ret` with @post or tuple
 * shapes, foreach and range loops, and `par` blocks: each builds the shared
 * pscal AST shape the rewriter used to emit. Split out of ast_parser.c; see
 * ast_internal.h.
 */

#include "aether/ast_internal.h"
#include "core/globals.h"
#include "vm/vm_fx_policy.h"   /* pscalAetherNameForBuiltin */
#include "aether/hint_lines.h"  /* hintLineAt */
#include "aether/js_hints.h"
#include "aether/types.h"   /* aetherCallIsKnownVoid */

static void buildArrayAppendSteps(const AST *target, AST *item, int line,
                                  AST **outSetlenStmt, AST **outIdxAssign);
static bool buildArrayConcatSteps(AetherParser *p, AST *dest, AST *target, AST *other,
                                  char *otherTypeName, int line);
static int aetherRecordFieldRank(const char *className, const char *fieldName);

/* Expand a typed object-literal initializer `let x: T = T { f: v, ... };` into
 * the rea shape the rewriter produces: an AST_VAR_DECL with init = AST_NEW(T)
 * (no record-init block) followed by one AST_ASSIGN(x.f = v) per field. The
 * caller passes the already-parsed AST_NEW `lit` (built from the bare `T { }`
 * form). Returns an AST_COMPOUND[ var-decl, x.f=v ... ], or NULL on mismatch. */
AST *buildObjectInitDecl(AetherParser *p, Token *nameTok, AST *typeNode, VarType vtype,
                         const char *typeName, AST *lit, int line) {
    const char *cls = lit->token ? lit->token->value : NULL;
    /* lit is AST_NEW with extra = AST_COMPOUND of field AST_ASSIGNs. */
    AST *inits = lit->extra;
    /* Strip the record-init block off the NEW so it becomes a plain `new T()`. */
    lit->extra = NULL;

    AST *var = newASTNode(AST_VARIABLE, nameTok);
    setTypeAST(var, vtype);
    AST *decl = newASTNode(AST_VAR_DECL, NULL);
    addChild(decl, var);
    setLeft(decl, lit);
    setRight(decl, typeNode);
    setTypeAST(decl, vtype);

    AST *outer = newASTNode(AST_COMPOUND, NULL);
    /* Mark as a declaration-group wrapper (rea convention) so the block parser
     * splices these statements as siblings -- otherwise the nested COMPOUND
     * would scope the new variable away from later sibling statements. */
    outer->i_val = 1;
    addChild(outer, decl);

    if (inits) {
        for (int i = 0; i < inits->child_count; i++) {
            AST *fa = inits->children[i];
            if (!fa || fa->type != AST_ASSIGN) continue;
            AST *fieldVar = fa->left;   /* AST_VARIABLE(field) */
            AST *value = fa->right;
            if (!fieldVar || !fieldVar->token) continue;
            /* Build  x.field = value;  */
            Token *recvTok = newToken(TOKEN_IDENTIFIER, nameTok->value, line, 0);
            AST *recv = newASTNode(AST_VARIABLE, recvTok);
            setTypeAST(recv, vtype);
            Token *fldTok = newToken(TOKEN_IDENTIFIER, fieldVar->token->value, line, 0);
            AST *fldVar2 = newASTNode(AST_VARIABLE, fldTok);
            AST *fldAccess = newASTNode(AST_FIELD_ACCESS, fldTok);
            setLeft(fldAccess, recv);
            setRight(fldAccess, fldVar2);
            Token *asgnTok = newToken(TOKEN_ASSIGN, "=", line, 0);
            AST *assign = newASTNode(AST_ASSIGN, asgnTok);
            setLeft(assign, fldAccess);
            /* Move the value out of the literal's init compound. */
            setRight(assign, value);
            fa->right = NULL;
            setTypeAST(assign, value ? value->var_type : TYPE_UNKNOWN);
            addChild(outer, assign);
            /* W4-47: `x.field = xs` here is the literal's own store, which the
             * statement-level un-alias never sees. */
            aetherEmitStoreUnalias(p, outer, fldAccess, value,
                                   aetherRecordFieldRank(cls, fieldVar->token->value), line);
        }
        freeAST(inits);
    }
    (void)typeName;
    return outer;
}

/* Structural equality for the lvalue chains that can appear on both sides of an
 * array-append (`xs = xs + [v]` / `box.values = box.values + [v]`): a bare
 * variable, a field-access chain, or an array access. The rewriter's append
 * detection compares the LHS and the `+` left operand as TEXT; we compare the
 * already-parsed nodes, which is the same relation. */
/* Is `node` an assignable lvalue chain (bare variable, field-access chain, or
 * array-access chain) -- the same shapes aetherLValueEqual compares? Used to
 * validate the *assignment target* of an array-append expansion even when
 * there's no second lvalue to structurally compare it against (the `let x: T[]
 * = src + [v];` and `x = src + [v];` with `x != src` cases). */
bool aetherIsLValueChain(const AST *node) {
    if (!node) return false;
    switch (node->type) {
        case AST_VARIABLE:
            return node->token && node->token->value;
        case AST_FIELD_ACCESS:
            return node->token && node->token->value && aetherIsLValueChain(node->left);
        case AST_ARRAY_ACCESS:
            return aetherIsLValueChain(node->left);
        default:
            return false;
    }
}

bool aetherLValueEqual(const AST *a, const AST *b) {
    if (!a || !b) return false;
    if (a->type != b->type) return false;
    switch (a->type) {
        case AST_VARIABLE:
            return a->token && b->token && a->token->value && b->token->value &&
                   strcmp(a->token->value, b->token->value) == 0;
        case AST_FIELD_ACCESS:
            /* token is the field name; left is the receiver chain. */
            if (!(a->token && b->token && a->token->value && b->token->value &&
                  strcmp(a->token->value, b->token->value) == 0))
                return false;
            return aetherLValueEqual(a->left, b->left);
        case AST_ARRAY_ACCESS:
            return aetherLValueEqual(a->left, b->left);
        default:
            return false;
    }
}

/* Two index expressions that are the same value: the same literal or variable,
 * and sums and the like of those. A call is not. */
static bool aetherSameIndex(const AST *a, const AST *b) {
    if (!a || astNoRoomFor(a) || !b) return a == b;
    if (a->type != b->type || a->child_count != b->child_count) return false;
    if (a->type != AST_NUMBER && a->type != AST_STRING && a->type != AST_VARIABLE &&
        a->type != AST_BINARY_OP && a->type != AST_UNARY_OP && a->type != AST_FIELD_ACCESS &&
        a->type != AST_ARRAY_ACCESS)
        return false;
    if (!a->token != !b->token) return false;
    if (a->token && (a->token->type != b->token->type || !a->token->value || !b->token->value ||
                     strcmp(a->token->value, b->token->value) != 0))
        return false;
    if (!aetherSameIndex(astOwnLeft(a), b->left) || !aetherSameIndex(a->right, b->right)) return false;
    for (int i = 0; i < a->child_count; i++)
        if (!aetherSameIndex(a->children[i], b->children[i])) return false;
    return true;
}

/* aetherLValueEqual with the indexes: `rows[1]` is not `rows[0]`. Taken for the
 * same place, `rows[1] = rows[0] + [5]` appended to `rows[1]`. */
bool aetherLValueSame(const AST *a, const AST *b) {
    if (!aetherLValueEqual(a, b)) return false;
    for (; a && b; a = a->left, b = b->left) {
        if (a->type == AST_ARRAY_ACCESS) {
            if (a->child_count != b->child_count) return false;
            for (int i = 0; i < a->child_count; i++)
                if (!aetherSameIndex(a->children[i], b->children[i])) return false;
        } else if (a->type != AST_FIELD_ACCESS) {
            break;
        }
    }
    return true;
}

/* Does `expr` read the lvalue `target` anywhere inside it?
 *
 * Matters for self-referencing concat where the destination is on the RIGHT:
 * `ys = [0] + ys;`. That lowers to `ys = [0];` followed by steps that copy
 * `ys` in -- but the copy has already clobbered it, so the result was `0 0`
 * instead of `0 1 2`. Silently wrong data, no diagnostic. (`xs = xs + [v];`,
 * the documented append idiom, is safe only because its copy `xs = xs` is a
 * no-op.) Callers use this to hoist `other` into a temp BEFORE the copy.
 *
 * Conservative on purpose: a false positive costs one redundant temp, a false
 * negative silently corrupts data. */
bool aetherExprReadsLValue(const AST *expr, const AST *target) {
    if (!expr || astNoRoomFor(expr) || !target) return false;
    if (aetherLValueEqual(expr, target)) return true;
    /* A bare-name match anywhere is enough for the shapes that reach here;
     * comparing whole lvalue chains would miss `ys[i]` reading `ys`. */
    if (expr->type == AST_VARIABLE && target->type == AST_VARIABLE &&
        expr->token && target->token && expr->token->value && target->token->value &&
        strcmp(expr->token->value, target->token->value) == 0) {
        return true;
    }
    if (aetherExprReadsLValue(astOwnLeft(expr), target)) return true;
    if (aetherExprReadsLValue(expr->right, target)) return true;
    if (aetherExprReadsLValue(expr->extra, target)) return true;
    for (int i = 0; i < expr->child_count; i++) {
        if (aetherExprReadsLValue(expr->children[i], target)) return true;
    }
    return false;
}

/* Build `length(<target-copy>)` as an AST_PROCEDURE_CALL (INTEGER), the call the
 * rewriter emits inside its setlength/index-assign append expansion. */
static AST *buildLengthCall(const AST *target, int line) {
    Token *lenTok = newToken(TOKEN_IDENTIFIER, "length", line, 0);
    AST *call = newASTNode(AST_PROCEDURE_CALL, lenTok);
    addChild(call, copyAST((AST *)target));
    setTypeAST(call, TYPE_INTEGER);
    return call;
}

/* Build an integer constant node. */
static AST *buildIntLiteral(long v, int line) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%ld", v);
    Token *tok = newToken(TOKEN_INTEGER_CONST, buf, line, 0);
    AST *node = newASTNode(AST_NUMBER, tok);
    setTypeAST(node, TYPE_INT64);
    node->i_val = v;
    return node;
}

AST *aetherBuildIntConst(long v, int line) { return buildIntLiteral(v, line); }

/* Build the two append statements shared by every array-append expansion:
 *     setlength(target, length(target) + 1);
 *     target[length(target) - 1] = item;
 * `target` is only read (copied); ownership of `item` transfers to the
 * returned `*outIdxAssign`. */
static void buildArrayAppendSteps(const AST *target, AST *item, int line,
                                  AST **outSetlenStmt, AST **outIdxAssign) {
    Token *slTok = newToken(TOKEN_IDENTIFIER, "setlength", line, 0);
    AST *setlen = newASTNode(AST_PROCEDURE_CALL, slTok);
    addChild(setlen, copyAST((AST *)target));
    Token *plusTok = newToken(TOKEN_PLUS, "+", line, 0);
    AST *lenPlus1 = newASTNode(AST_BINARY_OP, plusTok);
    setLeft(lenPlus1, buildLengthCall(target, line));
    setRight(lenPlus1, buildIntLiteral(1, line));
    setTypeAST(lenPlus1, TYPE_INTEGER);
    addChild(setlen, lenPlus1);
    setTypeAST(setlen, TYPE_VOID);
    AST *setlenStmt = newASTNode(AST_EXPR_STMT, setlen->token);
    setLeft(setlenStmt, setlen);

    Token *minusTok = newToken(TOKEN_MINUS, "-", line, 0);
    AST *lenMinus1 = newASTNode(AST_BINARY_OP, minusTok);
    setLeft(lenMinus1, buildLengthCall(target, line));
    setRight(lenMinus1, buildIntLiteral(1, line));
    setTypeAST(lenMinus1, TYPE_INTEGER);
    AST *access = newASTNode(AST_ARRAY_ACCESS, NULL);
    setLeft(access, copyAST((AST *)target));
    addChild(access, lenMinus1);
    setTypeAST(access, TYPE_UNKNOWN);
    Token *aTok = newToken(TOKEN_ASSIGN, "=", line, 0);
    AST *idxAssign = newASTNode(AST_ASSIGN, aTok);
    setLeft(idxAssign, access);
    setRight(idxAssign, item);
    setTypeAST(idxAssign, item ? item->var_type : TYPE_UNKNOWN);

    *outSetlenStmt = setlenStmt;
    *outIdxAssign = idxAssign;
}

/* Build `setlength(target, length(target));` as a statement -- the un-aliasing
 * step spliced after any array store whose source may share the VM-level
 * ArrayObj with another live variable. SetLength always allocates a fresh
 * ArrayObj and preserves contents (see pscal-core builtin.c, "Always allocate
 * a fresh ArrayObj wrapper rather than mutating `old` in place"), so this
 * no-op resize is exactly a contents-preserving deep copy of the top level.
 * Required because the VM's dynamic arrays are reference types by design
 * (valueEnsureUnique's is_dynamic exemption -- Free/Delphi semantics that
 * Pascal/Rea rely on), while Aether's contract is that arrays are VALUE
 * types on assignment and at the call boundary (the ARR-001 model). Literal
 * arrays are static ArrayObjs and already copy-on-write; without this step,
 * concat-/setlength-built arrays silently alias instead. */
AST *buildArrayUnaliasStmt(const AST *target, int line) {
    Token *slTok = newToken(TOKEN_IDENTIFIER, "setlength", line, 0);
    AST *setlen = newASTNode(AST_PROCEDURE_CALL, slTok);
    addChild(setlen, copyAST((AST *)target));
    addChild(setlen, buildLengthCall(target, line));
    setTypeAST(setlen, TYPE_VOID);
    AST *stmt = newASTNode(AST_EXPR_STMT, setlen->token);
    setLeft(stmt, setlen);
    return stmt;
}

static AST *buildIndexLoop(const char *name, AST *low, AST *high, AST *body, int line);

/* buildArrayUnaliasStmt at every level of a nested array: the top-level copy,
 * then, when `rank` (target's static array rank) is 2 or more, one un-alias
 * per row, recursively:
 *     setlength(t, length(t));
 *     int __aether_unalias_i_<line>_<n> = 0;
 *     while (i < length(t)) { <the same for t[i] at rank - 1>; i = i + 1; }
 * The top-level step copies its elements with makeCopyOfValue, which deep-
 * copies a literal-built (static) row but only retains a dynamic one, so
 * without the row loop the rows of a copied Int[][] stayed shared when they
 * had been built by appending and were copies when they came from a literal.
 * A rank of 1 or less (or unknown, -1) emits the single top-level step. */
AST *buildArrayUnaliasStmtRank(const AST *target, int rank, int line) {
    AST *top = buildArrayUnaliasStmt(target, line);
    if (rank < 2 || astNoRoomFor(target)) return top;
    static PSCAL_THREAD_LOCAL int unaliasSerial = 0;
    char idxName[64];
    snprintf(idxName, sizeof(idxName), "__aether_unalias_i_%d_%d", line, ++unaliasSerial);
    AST *row = newASTNode(AST_ARRAY_ACCESS, NULL);
    setLeft(row, copyAST((AST *)target));
    addChild(row, buildVarRef(idxName, TYPE_INT64, line));
    setTypeAST(row, TYPE_UNKNOWN);
    AST *body = buildArrayUnaliasStmtRank(row, rank - 1, line);
    freeAST(row);
    AST *loop = buildIndexLoop(idxName, buildIntLiteral(0, line),
                               buildLengthCall(target, line), body, line);
    AST *outer = newASTNode(AST_COMPOUND, NULL);
    addChild(outer, top);
    addChild(outer, loop);
    return outer;
}

/* The variable an lvalue chain stores into, and how many indices deep:
 * `t[i][j]` and `t[i][j].f` are `t` at depth 2. NULL for any other root. */
static const AST *aetherLValueIndexRoot(const AST *lv, int *depth) {
    *depth = 0;
    while (lv) {
        if (lv->type == AST_ARRAY_ACCESS) {
            *depth += lv->child_count > 0 ? lv->child_count : 1;
            lv = lv->left;
        } else if (lv->type == AST_FIELD_ACCESS) {
            lv = lv->left;
        } else {
            break;
        }
    }
    return (lv && lv->type == AST_VARIABLE && lv->token && lv->token->value) ? lv : NULL;
}

static bool aetherStoresIntoRow(const AST *lv, const char *name) {
    int depth = 0;
    const AST *root = aetherLValueIndexRoot(lv, &depth);
    return root && depth >= 2 && strcasecmp(root->token->value, name) == 0;
}

/* Does `n` store through two or more indices of array `name` -- an assignment
 * to `t[i][j]` (or deeper), or `t[i][j]` passed to a builtin that writes its
 * argument? Such a store reaches a row, which the parameter prologue's top-
 * level copy leaves shared with the caller's. Arguments of user functions are
 * values, so `f(t[i][j])` is a read. */
bool aetherBodyWritesNested(const AST *n, const char *name) {
    if (!n || astNoRoomFor(n) || !name) return false;
    if (n->type == AST_ASSIGN && aetherStoresIntoRow(n->left, name)) return true;
    if (n->type == AST_PROCEDURE_CALL && n->token && n->token->value) {
        static const char *const writers[] = {"setlength", "val", "readln", "read", "inc",
                                              "dec", "insert", "delete", "str", NULL};
        for (int w = 0; writers[w]; w++) {
            if (strcasecmp(n->token->value, writers[w]) != 0) continue;
            for (int i = 0; i < n->child_count; i++)
                if (aetherStoresIntoRow(n->children[i], name)) return true;
        }
    }
    if (aetherBodyWritesNested(astOwnLeft(n), name) || aetherBodyWritesNested(n->right, name) ||
        aetherBodyWritesNested(n->extra, name))
        return true;
    for (int i = 0; i < n->child_count; i++)
        if (aetherBodyWritesNested(n->children[i], name)) return true;
    return false;
}

/* Array rank of field `fieldName` of record type `className`, from the
 * registered record's field declaration: 0 not an array, -1 unknown (no such
 * type or field yet). */
static int aetherRecordFieldRank(const char *className, const char *fieldName) {
    if (!className || !fieldName) return -1;
    AST *rec = lookupType(className);
    if (!rec) return -1;
    int rank = -1;
    if (rec->type == AST_RECORD_TYPE) {
        for (int i = 0; i < rec->child_count && rank < 0; i++) {
            const AST *d = rec->children[i];
            if (!d || d->type != AST_VAR_DECL) continue;
            for (int j = 0; j < d->child_count; j++) {
                const AST *v = d->children[j];
                if (!v || !v->token || !v->token->value ||
                    strcasecmp(v->token->value, fieldName) != 0) continue;
                rank = 0;
                for (const AST *t = d->right; t && t->type == AST_ARRAY_TYPE; t = t->right) rank++;
                if (rank == 0 && d->var_type == TYPE_ARRAY) rank = 1;
                break;
            }
        }
    }
    releaseTransientTypeNode(rec);
    return rank;
}

static bool aetherIsCompositeLiteral(const AST *v) {
    return v && ((v->type == AST_NEW && v->extra && v->extra->type == AST_COMPOUND) ||
                 v->type == AST_ARRAY_LITERAL);
}

/* W4-47. A record literal's field initializers and an array literal's
 * elements are stores the VM performs with a plain SET_INDIRECT, so an
 * array-valued `xs` placed there shares xs's ArrayObj (the same aliasing
 * buildArrayUnaliasStmt exists to break for `x = xs`). Once the literal has
 * been stored at `dest`, emit into `outer` one un-alias step per field or
 * element that holds an array which may alias: `setlength(dest.f, ...)`,
 * `setlength(dest[i], ...)`. A nested literal recurses with its own dest
 * path. A part whose rank is known to be 2 or more is copied at every level
 * (buildArrayUnaliasStmtRank), as `x = xs` is. `destRank` is dest's array
 * rank when known (0 not an array, -1 unknown). */
void aetherEmitLiteralUnalias(AetherParser *p, AST *outer, const AST *dest,
                              const AST *value, int destRank, int line) {
    if (!outer || astNoRoomFor(outer) || !dest || !aetherIsCompositeLiteral(value)) return;
    if (value->type == AST_NEW) {
        const char *cls = value->token ? value->token->value : NULL;
        const AST *inits = value->extra;
        for (int i = 0; i < inits->child_count; i++) {
            const AST *fa = inits->children[i];
            if (!fa || fa->type != AST_ASSIGN || !fa->left || !fa->left->token ||
                !fa->left->token->value || !fa->right)
                continue;
            Token *fldTok = newToken(TOKEN_IDENTIFIER, fa->left->token->value, line, 0);
            AST *fieldDest = newASTNode(AST_FIELD_ACCESS, fldTok);
            setLeft(fieldDest, copyAST((AST *)dest));
            setRight(fieldDest, newASTNode(AST_VARIABLE, newToken(TOKEN_IDENTIFIER,
                                                                  fa->left->token->value, line, 0)));
            aetherEmitStoreUnalias(p, outer, fieldDest, fa->right,
                                   aetherRecordFieldRank(cls, fa->left->token->value), line);
            freeAST(fieldDest);
        }
        return;
    }
    int elemRank = destRank > 0 ? destRank - 1 : -1;
    for (int i = 0; i < value->child_count; i++) {
        AST *elemDest = newASTNode(AST_ARRAY_ACCESS, NULL);
        setLeft(elemDest, copyAST((AST *)dest));
        addChild(elemDest, buildIntLiteral(i, line));
        setTypeAST(elemDest, TYPE_UNKNOWN);
        aetherEmitStoreUnalias(p, outer, elemDest, value->children[i], elemRank, line);
        freeAST(elemDest);
    }
}

/* The single store `dest = value` the front end performs for a literal's part
 * or an append's element (`t[length(t) - 1] = item`): un-alias `dest` when
 * `value` is an array that may share storage, or recurse into a literal. */
void aetherEmitStoreUnalias(AetherParser *p, AST *outer, const AST *dest,
                            const AST *value, int destRank, int line) {
    if (!outer || astNoRoomFor(outer) || !dest || !value) return;
    if (aetherIsCompositeLiteral(value)) {
        aetherEmitLiteralUnalias(p, outer, dest, value, destRank, line);
        return;
    }
    if (destRank == 0 || !aetherArrayInitMayAlias(value)) return;
    bool isArray = destRank > 0;
    if (!isArray && p) {
        char *tn = inferLetTypeName(p, (AST *)value);
        isArray = aetherTypeNameIsArray(tn);
        if (isArray) destRank = aetherTypeNameRank(tn);
        free(tn);
    }
    if (isArray) addChild(outer, buildArrayUnaliasStmtRank(dest, destRank, line));
}

/* The Aether type name of a composite literal, for a temp that holds it:
 * `new T { ... }` is a T; `[e, ...]` is the first element's type plus "[]".
 * NULL when the parser cannot name it. */
static char *aetherCompositeLiteralTypeName(AetherParser *p, const AST *lit) {
    if (!lit || astNoRoomFor(lit)) return NULL;
    if (lit->type == AST_NEW) return lit->token && lit->token->value ? strdup(lit->token->value) : NULL;
    if (lit->type != AST_ARRAY_LITERAL || lit->child_count == 0) return NULL;
    const AST *first = lit->children[0];
    char *elem = aetherIsCompositeLiteral(first) ? aetherCompositeLiteralTypeName(p, first)
                                                 : inferLetTypeName(p, (AST *)first);
    if (!elem) return NULL;
    size_t n = strlen(elem);
    char *out = (char *)malloc(n + 3);
    if (out) { memcpy(out, elem, n); memcpy(out + n, "[]", 3); }
    free(elem);
    return out;
}

static bool aetherExprHasCall(const AST *e) {
    if (!e || astNoRoomFor(e)) return false;
    if (e->type == AST_PROCEDURE_CALL) return true;
    if (aetherExprHasCall(astOwnLeft(e)) || aetherExprHasCall(e->right) || aetherExprHasCall(e->extra))
        return true;
    for (int i = 0; i < e->child_count; i++)
        if (aetherExprHasCall(e->children[i])) return true;
    return false;
}

/* W4-47, argument position: `poke(new Box { data: xs });`, `f([xs]);`. The
 * callee's prologue copies an array parameter only at depth 1 and a record
 * parameter not at all, so a write through the parameter reached xs. For a
 * call that is a whole statement (`f(...);`, `let r = f(...);`, `r = f(...);`)
 * bind each such literal argument to a temp, un-alias the temp's parts, and
 * pass the temp. Only a user function or method, and only while every earlier
 * argument is call-free, so no visible evaluation order changes. Returns the
 * statements to run before `stmt` (an i_val==1 compound), or NULL. */
AST *aetherHoistCallLiteralArgs(AetherParser *p, AST *stmt) {
    if (!p || !stmt || p->forwardScan) return NULL;
    AST *s = stmt;
    if (s->type == AST_COMPOUND && s->i_val == 1 && s->child_count > 0) s = s->children[0];
    AST *call = NULL;
    if (!s) return NULL;
    if (s->type == AST_EXPR_STMT) call = s->left;
    else if (s->type == AST_VAR_DECL) call = s->left;
    else if (s->type == AST_ASSIGN) call = s->right;
    if (!call || call->type != AST_PROCEDURE_CALL || !call->token || !call->token->value ||
        getVmBuiltinID(call->token->value) >= 0)
        return NULL;
    int line = call->token->line;
    AST *out = NULL;
    for (int i = 0; i < call->child_count; i++) {
        AST *arg = call->children[i];
        if (aetherIsCompositeLiteral(arg)) {
            char tempName[64];
            snprintf(tempName, sizeof(tempName), "__aether_arg_%d", p->nextObjLitId);
            AST *tmpRef = buildVarRef(tempName, TYPE_UNKNOWN, line);
            AST *steps = newASTNode(AST_COMPOUND, NULL);
            char *tn = aetherCompositeLiteralTypeName(p, arg);
            aetherEmitLiteralUnalias(p, steps, tmpRef, arg,
                                     aetherTypeNameIsArray(tn) ? aetherTypeNameRank(tn) : -1, line);
            freeAST(tmpRef);
            VarType vt = TYPE_UNKNOWN;
            AST *typeNode = (steps->child_count > 0 && tn)
                                ? buildTypeNodeFromName(tn, strlen(tn), line, &vt) : NULL;
            if (typeNode) {
                p->nextObjLitId++;
                bindingTableSet(p->bindings, tempName, tn);
                if (!out) { out = newASTNode(AST_COMPOUND, NULL); out->i_val = 1; }
                AST *decl = newASTNode(AST_VAR_DECL, NULL);
                addChild(decl, buildVarRef(tempName, vt, line));
                setLeft(decl, arg);
                setRight(decl, typeNode);
                setTypeAST(decl, vt);
                addChild(out, decl);
                for (int k = 0; k < steps->child_count; k++) {
                    addChild(out, steps->children[k]);
                    steps->children[k] = NULL;
                }
                steps->child_count = 0;
                AST *ref = buildVarRef(tempName, vt, line);
                call->children[i] = ref;
                ref->parent = call;
            }
            free(tn);
            freeAST(steps);
        }
        if (aetherExprHasCall(call->children[i])) break;
    }
    return out;
}

/* The line pscal-core's compiler gives a VAR_DECL (compiler.c getLine): the
 * node's own token, else its initializer's root token, else its first name. */
int aetherDeclLine(const AST *decl) {
    if (!decl) return 0;
    if (decl->token && decl->token->line > 0) return decl->token->line;
    if (decl->left && decl->left->token && decl->left->token->line > 0)
        return decl->left->token->line;
    if (decl->child_count > 0 && decl->children[0] && decl->children[0]->token &&
        decl->children[0]->token->line > 0)
        return decl->children[0]->token->line;
    return 0;
}

static void aetherRaiseTreeLine(AST *node, int minLine) {
    if (!node || astNoRoomFor(node)) return;
    if (node->token && node->token->line < minLine) node->token->line = minLine;
    aetherRaiseTreeLine(astOwnLeft(node), minLine);
    aetherRaiseTreeLine(node->right, minLine);
    aetherRaiseTreeLine(node->extra, minLine);
    for (int i = 0; i < node->child_count; i++) aetherRaiseTreeLine(node->children[i], minLine);
}

/* A lowering that declares `anchor` and then references it from synthesized
 * statements (an un-alias step, field assigns, a destructure's reads) must give
 * those references a line no earlier than the declaration's. The compiler's
 * declared-after-use rule (compiler.c, "getLine(local->decl_node) > line")
 * treats an earlier-line reference to a local as a global, so a `let` wrapped
 * before its initializer compiled clean and died with "Undefined global
 * variable" at run time (W7-04). Raise every line in `outer` below the
 * anchor's to the anchor's, except the anchor's own initializer, which keeps
 * its source lines. The user's initializer tokens are not lowered to the
 * keyword line: a hoisted `__aether_lit_N` temp referenced from them keeps its
 * own (later) line, and lowering the reference would trip the same rule. */
void aetherAlignSpliceLines(AST *outer, AST *anchor) {
    int line = aetherDeclLine(anchor);
    if (!outer || line <= 0) return;
    if (outer == anchor) {
        for (int i = 0; i < anchor->child_count; i++)
            aetherRaiseTreeLine(anchor->children[i], line);
        return;
    }
    for (int i = 0; i < outer->child_count; i++) {
        AST *c = outer->children[i];
        if (c == anchor) {
            for (int j = 0; j < c->child_count; j++) aetherRaiseTreeLine(c->children[j], line);
        } else {
            aetherRaiseTreeLine(c, line);
        }
    }
}

/* Can an array-typed initializer/RHS expression yield a value that SHARES its
 * ArrayObj with another live variable? Variables, field reads, array-element
 * reads, and calls (a fn may `ret` a global or a record field's array) all
 * can; array literals, slices, and the append/concat expansions build fresh
 * storage. Internal `__aether_*` temps are rewriter-built fresh values whose
 * names user code can never touch again, so copying them would only double
 * the work the rewriter already did. */
bool aetherArrayInitMayAlias(const AST *init) {
    if (!init) return false;
    switch (init->type) {
        case AST_VARIABLE:
            if (!init->token || !init->token->value) return false;
            return strncmp(init->token->value, "__aether_", 9) != 0;
        case AST_FIELD_ACCESS:
        case AST_ARRAY_ACCESS:
        case AST_PROCEDURE_CALL:
            return true;
        default:
            return false;
    }
}

/* Expand `target = src + [items...]` into the copy step plus a
 * setlength+indexed-assign pair per item, the rewriter's self-reassignment
 * case (translate.c translateArrayAppendLine) generalized two ways: to any
 * `src` (not just `src == target`), and to an array literal of any length
 * (0, 1, or more), not just exactly one element:
 *     target = src;                       -- only when src != target
 *     setlength(target, length(target) + 1);
 *     target[length(target) - 1] = items[0];
 *     setlength(target, length(target) + 1);
 *     target[length(target) - 1] = items[1];
 *     ...
 * When `src` is NULL or structurally equal to `target` (the original,
 * narrower self-reassignment shape this function used to require), the copy
 * step is skipped -- `target` already holds the array to extend, exactly as
 * before. This is what lets `let b: Int[] = a + [3];` and `b = a + [3];`
 * (`b` a different, already-declared array than `a`) lower the same way
 * `xs = xs + [v]` always has, instead of falling through to a raw
 * `ARRAY + ARRAY_LITERAL` binary op the VM has no operator for (previously:
 * "Runtime Error: Operands must be numbers for arithmetic operation '+'...
 * Got ARRAY and ARRAY"). `itemCount == 0` (an empty literal, `src + []`) still
 * performs the copy (when needed) with no append steps, rather than crashing.
 * Returns an AST_COMPOUND splice (i_val==1) so parseBlock flattens it; the caller
 * has already verified the shape. `assign` is consumed (its target + the items
 * are reused/freed). `items` itself (the array of pointers, not its elements)
 * is only read here -- ownership stays with the caller. */
/* Rank of the appended-to array `target` when its type can be named, else -1;
 * its elements then have rank one less (W4-47's append element store). */
static int aetherAppendTargetRank(AetherParser *p, const AST *target) {
    if (!p || !target) return -1;
    char *tn = inferLetTypeName(p, (AST *)target);
    int rank = aetherTypeNameIsArray(tn) ? aetherTypeNameRank(tn) : -1;
    free(tn);
    return rank;
}


/* The variable an lvalue chain is rooted at: `xs` for `xs`, `o.xs`, `g[i].xs`. */
static const AST *aetherLValueRoot(const AST *lv) {
    while (lv && (lv->type == AST_FIELD_ACCESS || lv->type == AST_ARRAY_ACCESS)) lv = lv->left;
    return (lv && lv->type == AST_VARIABLE) ? lv : NULL;
}

/* An appended element must see the target as it was BEFORE the append, but the
 * append steps grow the target first and evaluate the element after:
 * `t = t + [length(t)]` stored the new length, and `s = s + [s[length(s) - 1]]`
 * read the freshly zeroed slot (`7 0`, not `7 7`), silently. So an element that
 * reads the target's root variable, or makes a call (which may), is evaluated
 * into `let __aether_app_N: Elem = item;` ahead of every append step (and ahead
 * of the `target = src` copy). Plain elements stay inline: `xs = xs + [i * 2]`
 * is unchanged. Returns the element to store (the temp, or `item` itself);
 * `item` ownership transfers either way. Without a nameable element type the
 * element stays inline (the old behaviour). */
AST *aetherHoistAppendItem(AetherParser *p, AST *dest, const AST *target, AST *item,
                           int line) {
    if (!item || !dest || !target) return item;
    const AST *root = aetherLValueRoot(target);
    bool reads = root ? aetherExprReadsLValue(item, root) : aetherExprReadsLValue(item, target);
    if (!reads && !aetherExprHasCall(item)) return item;

    char *elemType = inferLetTypeName(p, (AST *)target);
    size_t n = elemType ? strlen(elemType) : 0;
    if (n > 2 && strcmp(elemType + n - 2, "[]") == 0) {
        elemType[n - 2] = '\0';
    } else {
        free(elemType);
        elemType = NULL;
    }
    if (!elemType) elemType = inferLetTypeName(p, item);
    if (!elemType) return item;

    static PSCAL_THREAD_LOCAL int appSerial = 0;
    char name[64];
    snprintf(name, sizeof(name), "__aether_app_%d_%d", line, ++appSerial);
    AST *decl = buildTypedLetDecl(name, elemType, item, line);
    free(elemType);
    if (!decl) return NULL; /* item was freed; malloc-only failure */
    VarType vt = decl->var_type;
    addChild(dest, decl);
    return buildVarRef(name, vt, line);
}

AST *buildArrayAppend(AetherParser *p, AST *assign, AST *target, AST **items, int itemCount,
                      int line, AST *src) {
    AST *copyStmt = NULL;
    int targetRank = aetherAppendTargetRank(p, target);
    if (src && !aetherLValueSame(target, src)) {
        Token *aTok = newToken(TOKEN_ASSIGN, "=", line, 0);
        AST *copyAssign = newASTNode(AST_ASSIGN, aTok);
        setLeft(copyAssign, copyAST(target));
        setRight(copyAssign, copyAST(src));
        setTypeAST(copyAssign, target->var_type);
        copyStmt = newASTNode(AST_EXPR_STMT, copyAssign->token);
        setLeft(copyStmt, copyAssign);
    }

    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1; /* splice into the surrounding block */
    for (int i = 0; i < itemCount; i++) {
        items[i] = aetherHoistAppendItem(p, outer, target, items[i], line);
    }
    if (copyStmt) addChild(outer, copyStmt);
    /* The first setlength below copies `target` at the top level only, so the
     * rows it took from a nested `src` need their own copy. */
    if (copyStmt && targetRank >= 2 && aetherArrayInitMayAlias(src))
        addChild(outer, buildArrayUnaliasStmtRank(target, targetRank, line));
    for (int i = 0; i < itemCount; i++) {
        AST *setlenStmt = NULL, *idxAssign = NULL;
        buildArrayAppendSteps(target, items[i], line, &setlenStmt, &idxAssign);
        addChild(outer, setlenStmt);
        addChild(outer, idxAssign);
        aetherEmitStoreUnalias(p, outer, idxAssign->left, idxAssign->right,
                               targetRank > 0 ? targetRank - 1 : -1, line);
    }

    /* The original assign node's target was copied; release it along with the
     * now-detached `+` expression (items were moved out, so detach them first). */
    freeAST(assign);
    return outer;
}

/* `if (COND) { aether_guard_stop(PARTS...); }` -- one array-slice bounds
 * guard; the stop is a run-time error, with the file and line (it was
 * writeln(stderr, ...) and halt(1), which gave neither). A NULL entry in
 * `parts` takes the next of `vals` (only read: copied).
 * Each guard turns a bad bound into a slice message: the copy loop's own
 * ARR-003 named an element index and hinted at appending rows, which fits a
 * loop, not `xs[1..99]` or `xs[-1..2]`. `cond` is consumed. */
static AST *buildSliceGuard(AST *cond, const char *const *parts, int nparts,
                            const AST *const *vals, int line) {
    Token *stopTok = newToken(TOKEN_IDENTIFIER, "aether_guard_stop", line, 0);
    AST *stopCall = newASTNode(AST_PROCEDURE_CALL, stopTok);
    int v = 0;
    for (int i = 0; i < nparts; i++) {
        if (!parts[i]) {
            addChild(stopCall, copyAST((AST *)vals[v++]));
            continue;
        }
        Token *strTok = newToken(TOKEN_STRING_CONST, parts[i], line, 0);
        AST *strNode = newASTNode(AST_STRING, strTok);
        strNode->i_val = (int)strlen(parts[i]);
        setTypeAST(strNode, TYPE_STRING);
        addChild(stopCall, strNode);
    }
    setTypeAST(stopCall, TYPE_VOID);

    AST *thenBlock = newASTNode(AST_COMPOUND, NULL);
    addChild(thenBlock, stopCall);
    aetherAstRegisterSynthesizedSubtree(thenBlock);
    AST *ifNode = newASTNode(AST_IF, NULL);
    setLeft(ifNode, cond);
    setRight(ifNode, thenBlock);
    return ifNode;
}

/* `L OP R` as a Bool test over copies of `l` and `r`. */
static AST *buildSliceCompare(TokenType op, const char *lexeme, const AST *l, const AST *r,
                              int line) {
    Token *opTok = newToken(op, lexeme, line, 0);
    AST *cond = newASTNode(AST_BINARY_OP, opTok);
    setLeft(cond, copyAST((AST *)l));
    setRight(cond, copyAST((AST *)r));
    setTypeAST(cond, TYPE_BOOLEAN);
    return cond;
}

/* The three guards an array slice `base[LO..HI]` runs before its copy loop:
 * the start after the end (setlength used to fail on the negative width with
 * the uncoded "SetLength: array length must be non-negative."), a negative
 * start, and an end past the array's length. `base` is a plain variable or
 * the hoisted temp, so `length(base)` is cheap. Appended to `outer`. */
static void addSliceBoundsGuards(AST *outer, const AST *base, const AST *lo, const AST *hi,
                                 int line) {
    static const char *const orderParts[] = {
        "[ARR-003] slice start ", NULL, " is past its end ", NULL,
        ".\nhint: `xs[a..b]` needs a <= b, and `xs[a..]` needs a <= length(xs)."};
    const AST *orderVals[] = {lo, hi};
    addChild(outer, buildSliceGuard(buildSliceCompare(TOKEN_LESS, "<", hi, lo, line),
                                    orderParts, 5, orderVals, line));

    AST *zero = buildIntLiteral(0, line);
    static const char *const negParts[] = {
        "[ARR-003] slice start ", NULL, " is negative.\nhint: `xs[a..b]` needs 0 <= a; "
        "the last n elements are `xs[length(xs) - n..]`."};
    const AST *negVals[] = {lo};
    addChild(outer, buildSliceGuard(buildSliceCompare(TOKEN_LESS, "<", lo, zero, line),
                                    negParts, 3, negVals, line));
    freeAST(zero);

    AST *len = buildLengthCall(base, line);
    static const char *const endParts[] = {
        "[ARR-003] slice end ", NULL, " is past the array's length ", NULL,
        ".\nhint: `xs[a..b]` needs b <= length(xs) (a Text slice is cut at its end instead)."};
    const AST *endVals[] = {hi, len};
    addChild(outer, buildSliceGuard(buildSliceCompare(TOKEN_GREATER, ">", hi, len, line),
                                    endParts, 5, endVals, line));
    freeAST(len);
}

/* The last array slice built, while its hoist is pending: `xs = xs[0..b]`
 * shrinks `xs` in place with `setlength(xs, b)` after the same guards,
 * instead of copying the kept elements one by one into a temp and assigning
 * it back. A stack popped with `st = st[0..length(st) - 1]` copied the whole
 * stack on every pop: 8,000 pops took 5.3 s (another model's showcase
 * programs, 2026-12-05). Consumed by aetherLowerSliceShrink. */
static PSCAL_THREAD_LOCAL struct {
    char temp[40];
    AST *outer;     /* the slice's hoist */
    int declAt;     /* the temp's declaration among outer's children */
    int guardsEnd;  /* outer's children from here on are the copy */
    char base[96];  /* the sliced variable */
    AST *hi;        /* a copy of the end */
} g_lastSlice;

static void aetherForgetLastSlice(void) {
    if (g_lastSlice.hi) freeAST(g_lastSlice.hi);
    memset(&g_lastSlice, 0, sizeof(g_lastSlice));
}

/* `xs = xs[0..b];` (or `xs[..b]`): the slice's hoist keeps its bound temps and
 * guards, loses its temp and copy loop, and ends with `setlength(xs, b)`; the
 * assignment itself becomes an empty splice. NULL when the statement is not
 * that shape, and the caller lowers it as before. */
AST *aetherLowerSliceShrink(AetherParser *p, AST *assign) {
    if (!p || !g_lastSlice.temp[0] || !assign || !assign->token ||
        assign->token->type != TOKEN_ASSIGN)
        return NULL;
    AST *t = assign->left, *r = assign->right;
    if (!t || !r || t->type != AST_VARIABLE || r->type != AST_VARIABLE || !t->token ||
        !r->token || !t->token->value || !r->token->value ||
        strcmp(r->token->value, g_lastSlice.temp) != 0 ||
        strcmp(t->token->value, g_lastSlice.base) != 0)
        return NULL;
    bool pending = false;
    for (int i = 0; i < p->pendingObjLitCount && !pending; i++)
        pending = p->pendingObjLits[i] == g_lastSlice.outer;
    if (!pending) return NULL;
    AST *outer = g_lastSlice.outer;
    int k = 0;
    for (int i = 0; i < outer->child_count; i++) {
        AST *c = outer->children[i];
        if (i == g_lastSlice.declAt || i >= g_lastSlice.guardsEnd) {
            if (c) freeAST(c);
            continue;
        }
        outer->children[k++] = c;
    }
    for (int i = k; i < outer->child_count; i++) outer->children[i] = NULL;
    outer->child_count = k;
    int line = assign->token->line;
    Token *slTok = newToken(TOKEN_IDENTIFIER, "setlength", line, 0);
    AST *setlen = newASTNode(AST_PROCEDURE_CALL, slTok);
    freeToken(slTok);
    AST *target = copyAST(t);
    setTypeAST(target, TYPE_ARRAY);
    addChild(setlen, target);
    addChild(setlen, g_lastSlice.hi);
    g_lastSlice.hi = NULL;
    setTypeAST(setlen, TYPE_VOID);
    AST *stmt = newASTNode(AST_EXPR_STMT, setlen->token);
    setLeft(stmt, setlen);
    addChild(outer, stmt);
    aetherForgetLastSlice();
    freeAST(assign);
    AST *empty = newASTNode(AST_COMPOUND, NULL);
    empty->i_val = 1;
    return empty;
}

/* Lower `base[lo..hi]` (slice sugar -- see the parsePostfix call site) into a
 * hoisted temp-array declaration plus a presize-and-copy loop, spliced into
 * the enclosing statement the same way buildObjectInitDecl/buildArrayAppend
 * splice theirs (an i_val==1 AST_COMPOUND, flushed by the parseStatement
 * wrapper):
 *
 *   let __aether_slice_N: T[] = [];
 *   setlength(__aether_slice_N, HI - LO);
 *   let __aether_slice_idx_N: Int = 0;
 *   while (__aether_slice_idx_N < (HI - LO)) {
 *       __aether_slice_N[__aether_slice_idx_N] = base[LO + __aether_slice_idx_N];
 *       __aether_slice_idx_N = __aether_slice_idx_N + 1;
 *   }
 *
 * The presize-then-index-assign shape mirrors buildArrayAppendSteps rather
 * than repeated `+ [item]` appends, for the same reason: it's the idiom the
 * rest of this file already uses for building arrays element-by-element.
 *
 * `base`, `lo`, `hi` are consumed (freed or moved into the result). Returns
 * an AST_VARIABLE referencing the temp slice (so the caller can keep
 * chaining postfix operations on it, exactly like the bare-object-literal
 * case in parsePrimary), or NULL on a hard failure (frees its inputs first).
 */
AST *buildArraySlice(AetherParser *p, AST *base, AST *lo, AST *hi, int line) {
    /* `hi` may be NULL: an open-ended `base[lo..]` runs to the end. */
    if (!base || !lo) {
        if (base) freeAST(base);
        if (lo) freeAST(lo);
        if (hi) freeAST(hi);
        return NULL;
    }

    /* The slice's type is its base's own type name (base is "Int[]" -> the
     * slice is also "Int[]"): the inference `let x = e;` uses, plus a base
     * reached through a record field (aetherInferSliceBaseTypeName; it only
     * reads `base`). The name decides the lowering (Text or array) and types
     * the hoisted temp, so a base with no name is an error here. It used to
     * fall back to a temp declared with no type node, which rea's resolver
     * does not count as a declaration: every such slice failed with
     * "[SCOPE-001] identifier '__aether_slice_N' not in scope", naming a temp
     * the author never wrote. */
    VarType sliceVtype = TYPE_ARRAY;
    AST *sliceTypeNode = NULL;
    char *inferredName = aetherCollectionTypeName(p, base);
    bool sliceIsText = inferredName && (strcmp(inferredName, "Text") == 0 ||
                                        strcmp(inferredName, "str") == 0 ||
                                        strcmp(inferredName, "String") == 0);
    int sliceRank = (inferredName && !sliceIsText) ? aetherTypeNameRank(inferredName) : -1;
    if (inferredName && !sliceIsText && aetherTypeNameIsArray(inferredName)) {
        sliceTypeNode = buildTypeNodeFromName(inferredName, strlen(inferredName), line,
                                              &sliceVtype);
    }
    /* Inside a contract clause (a detached sub-parser) report at the clause's
     * line, not the sub-lexer's. */
    int diagLine = (p->detachedText && p->detachedLine > 0) ? p->detachedLine : line;
    if (!sliceIsText && !sliceTypeNode) {
        if (!p->hadError) {
            const char *path = aetherSemanticGetSourcePath();
            const char *baseName = (base->type == AST_VARIABLE && base->token)
                                       ? base->token->value : NULL;
            char *fieldOwner = inferredName ? NULL : aetherSliceBaseMissingFieldOwner(p, base);
            char detail[256];
            if (inferredName) {
                snprintf(detail, sizeof(detail),
                         "cannot slice a value of type %s with `[a..b]`; a slice needs an "
                         "array (`T[]`) or a `Text`.", inferredName);
                reportAetherAstError(path, diagLine, "slice", detail,
                                     "index one element with `[i]`, or slice the array or "
                                     "Text that holds this value.");
            } else if (fieldOwner) {
                /* Not a "slice" error: the detail's wording codes it FIELD-002. */
                snprintf(detail, sizeof(detail), "Unknown field '%s' on type '%s'.",
                         base->token->value, fieldOwner);
                reportAetherAstError(path, diagLine, "field", detail,
                                     "check the field name against the `type` declaration.");
            } else if (baseName && aetherIsEnclosingTypeField(p, baseName)) {
                char hint[160];
                snprintf(detail, sizeof(detail),
                         "cannot infer the type of '%s', sliced here with `[a..b]`.", baseName);
                snprintf(hint, sizeof(hint),
                         "a field of the enclosing type is written `self.%s`: slice "
                         "`self.%s[a..b]`.", baseName, baseName);
                reportAetherAstError(path, diagLine, "slice", detail, hint);
            } else if (baseName) {
                char hint[2400];
                snprintf(detail, sizeof(detail),
                         "cannot infer the type of '%s', sliced here with `[a..b]`.", baseName);
                /* an earlier line sets it with no `let`: that line, in Aether's
                 * words (Elixir's `trimmed = String.trim(line)`, a walk ahead of
                 * a model tester's round 822) */
                if (!aetherUndeclaredAssignHint(p, baseName, diagLine, hint, sizeof(hint)))
                    snprintf(hint, sizeof(hint),
                             "declare it with its type before this line, for example "
                             "`let %s: Int[] = ...;` (or `Text`).", baseName);
                reportAetherAstError(path, diagLine, "slice", detail, hint);
            } else {
                reportAetherAstError(path, diagLine, "slice",
                        "cannot infer the type of the value sliced with `[a..b]`.",
                        "bind it to a typed `let` first, for example "
                        "`let part: Int[] = ...;` (or `Text`), then slice `part[a..b]`.");
            }
            free(fieldOwner);
        }
        p->hadError = true;
        free(inferredName);
        freeAST(base);
        freeAST(lo);
        freeAST(hi);
        return NULL;
    }
    /* An array slice hoists its temp and copy loop into the enclosing
     * statement, and a contract clause has none: the sub-parser's hoists are
     * dropped, so the guard used to fail with the same "'__aether_slice_N'
     * not in scope". (A Text slice is a plain `copy` call and is fine there.) */
    if (!sliceIsText && p->detachedText) {
        if (!p->hadError) {
            reportAetherAstError(aetherSemanticGetSourcePath(), diagLine, "contract",
                    "an array slice (`xs[a..b]`) cannot be used in a contract expression.",
                    "test the array itself, for example `length(xs) >= b` or `xs[a] > 0`, "
                    "or call a fn that takes the whole array.");
        }
        p->hadError = true;
        free(inferredName);
        freeAST(sliceTypeNode);
        freeAST(base);
        freeAST(lo);
        freeAST(hi);
        return NULL;
    }

    char tempName[40];
    char idxName[40];
    snprintf(tempName, sizeof(tempName), "__aether_slice_%d", p->nextObjLitId);
    snprintf(idxName, sizeof(idxName), "__aether_slice_idx_%d", p->nextObjLitId);
    p->nextObjLitId++;

    /* `s[a..b]` where `s` is a Text -> `copy(s, a, b - a)`.
     *
     * Slicing is the most natural way to reach for a substring, and now that
     * Text is 0-based this means exactly what `arr[a..b]` means: half-open,
     * from `a` up to but not including `b`. Since `copy`'s `start` is also
     * 0-based, the translation is direct and needs no index fixups.
     *
     * Unlike the array case below, nothing is hoisted: `copy` is an ordinary
     * expression, so the slice stays an expression and works anywhere a Text
     * does -- including the `ret s[a..b];` position that has no statement slot.
     * (Before Text was 0-based this form was rejected outright with a coded
     * TYPE-001 pointing at copy(); the rejection is what this replaces.) */
    if (sliceIsText) {
        free(inferredName);
        /* count = hi - lo, built before `lo` is handed to the call. An
         * open-ended `s[a..]` (hi == NULL) passes a count past any Text's
         * end instead: copy clamps it, so the base is evaluated once and a
         * start at or past the end gives "" as `s[a..length(s)]` does. */
        AST *count;
        if (hi) {
            Token *minusTok = newToken(TOKEN_MINUS, "-", line, 0);
            count = newASTNode(AST_BINARY_OP, minusTok);
            setLeft(count, hi);
            setRight(count, copyAST(lo));
            setTypeAST(count, TYPE_INTEGER);
        } else {
            count = buildIntLiteral(2147483647L, line);
        }

        Token *copyTok = newToken(TOKEN_IDENTIFIER, "copy", line, 0);
        AST *call = newASTNode(AST_PROCEDURE_CALL, copyTok);
        addChild(call, base);
        addChild(call, lo);
        addChild(call, count);
        setTypeAST(call, TYPE_STRING);
        return call;
    }

    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1; /* splice into the surrounding block */

    /* The copy loop below reads `base` once per element and `lo`/`hi` once
     * per pass, so a base, bound or open end that makes a call is evaluated
     * once into a temp first: `mk()[1..3]` used to call mk() per element.
     * A plain variable/field/index base stays inline (no copy). */
    if (!aetherIsLValueChain(base) || aetherExprHasCall(base)) {
        char baseName[48];
        snprintf(baseName, sizeof(baseName), "__aether_slice_base_%d", p->nextObjLitId - 1);
        AST *baseDecl = buildTypedLetDecl(baseName, inferredName, base, line);
        base = NULL;
        if (!baseDecl) {
            free(inferredName);
            freeAST(outer);
            freeAST(lo);
            if (hi) freeAST(hi);
            return NULL;
        }
        addChild(outer, baseDecl);
        bindingTableSet(p->bindings, baseName, inferredName);
        base = buildVarRef(baseName, sliceVtype, line);
    }
    /* `xs[a..]`: the end is `length(xs)`, of the (possibly hoisted) base. */
    bool hiOpen = (hi == NULL);
    if (hiOpen) hi = buildLengthCall(base, line);
    AST **bounds[2] = {&lo, &hi};
    for (int b = 0; b < 2; b++) {
        /* The open end's `length(base)` reads a plain base: cheap and pure. */
        if (!aetherExprHasCall(*bounds[b]) || (b == 1 && hiOpen)) continue;
        char boundName[48];
        snprintf(boundName, sizeof(boundName), "__aether_slice_%s_%d", b ? "hi" : "lo",
                 p->nextObjLitId - 1);
        AST *boundDecl = buildTypedLetDecl(boundName, "Int", *bounds[b], line);
        *bounds[b] = NULL;
        if (!boundDecl) {
            free(inferredName);
            freeAST(outer);
            freeAST(base);
            if (lo) freeAST(lo);
            if (hi) freeAST(hi);
            return NULL;
        }
        addChild(outer, boundDecl);
        bindingTableSet(p->bindings, boundName, "Int");
        *bounds[b] = buildVarRef(boundName, TYPE_INT64, line);
    }

    /* let __aether_slice_N: T[] = []; */
    Token *sliceNameTok = newToken(TOKEN_IDENTIFIER, tempName, line, 0);
    AST *sliceVar = newASTNode(AST_VARIABLE, sliceNameTok);
    setTypeAST(sliceVar, sliceVtype);
    AST *emptyLit = newASTNode(AST_ARRAY_LITERAL, NULL);
    setTypeAST(emptyLit, TYPE_ARRAY);
    AST *sliceDecl = newASTNode(AST_VAR_DECL, NULL);
    addChild(sliceDecl, sliceVar);
    setLeft(sliceDecl, emptyLit);
    setRight(sliceDecl, sliceTypeNode);
    setTypeAST(sliceDecl, sliceVtype);
    addChild(outer, sliceDecl);
    int sliceDeclAt = outer->child_count - 1;
    bindingTableSet(p->bindings, tempName, inferredName);
    free(inferredName);

    /* HI - LO, built once and reused for both setlength's argument and the
     * while condition (copied each use; AST nodes aren't shared). */
    Token *widthMinusTok = newToken(TOKEN_MINUS, "-", line, 0);
    AST *widthExpr = newASTNode(AST_BINARY_OP, widthMinusTok);
    setLeft(widthExpr, copyAST(hi));
    setRight(widthExpr, copyAST(lo));
    setTypeAST(widthExpr, TYPE_INTEGER);

    addSliceBoundsGuards(outer, base, lo, hi, line);
    aetherForgetLastSlice();
    if (lo->type == AST_NUMBER && lo->token && lo->token->value && strcmp(lo->token->value, "0") == 0 &&
        base->type == AST_VARIABLE && base->token && base->token->value &&
        strncmp(base->token->value, "__aether_", 9) != 0 && strlen(base->token->value) < sizeof(g_lastSlice.base)) {
        snprintf(g_lastSlice.temp, sizeof(g_lastSlice.temp), "%s", tempName);
        snprintf(g_lastSlice.base, sizeof(g_lastSlice.base), "%s", base->token->value);
        g_lastSlice.outer = outer;
        g_lastSlice.declAt = sliceDeclAt;
        g_lastSlice.guardsEnd = outer->child_count;
        g_lastSlice.hi = copyAST(hi);
    }

    /* setlength(__aether_slice_N, HI - LO); */
    Token *sliceRefTok1 = newToken(TOKEN_IDENTIFIER, tempName, line, 0);
    AST *sliceRef1 = newASTNode(AST_VARIABLE, sliceRefTok1);
    setTypeAST(sliceRef1, sliceVtype);
    Token *slTok = newToken(TOKEN_IDENTIFIER, "setlength", line, 0);
    AST *setlen = newASTNode(AST_PROCEDURE_CALL, slTok);
    addChild(setlen, sliceRef1);
    addChild(setlen, widthExpr);
    setTypeAST(setlen, TYPE_VOID);
    AST *setlenStmt = newASTNode(AST_EXPR_STMT, setlen->token);
    setLeft(setlenStmt, setlen);
    addChild(outer, setlenStmt);

    /* let __aether_slice_idx_N: Int = 0; */
    Token *idxNameTok = newToken(TOKEN_IDENTIFIER, idxName, line, 0);
    AST *idxVar = newASTNode(AST_VARIABLE, idxNameTok);
    setTypeAST(idxVar, TYPE_INT64);
    Token *intTypeTok = newToken(TOKEN_IDENTIFIER, "int", line, 0);
    AST *intTypeNode = newASTNode(AST_TYPE_IDENTIFIER, intTypeTok);
    setTypeAST(intTypeNode, TYPE_INT64);
    AST *idxDecl = newASTNode(AST_VAR_DECL, NULL);
    addChild(idxDecl, idxVar);
    setLeft(idxDecl, buildIntLiteral(0, line));
    setRight(idxDecl, intTypeNode);
    setTypeAST(idxDecl, TYPE_INT64);
    addChild(outer, idxDecl);

    /* while (__aether_slice_idx_N < (HI - LO)) { ... } */
    Token *condIdxTok = newToken(TOKEN_IDENTIFIER, idxName, line, 0);
    AST *condIdx = newASTNode(AST_VARIABLE, condIdxTok);
    setTypeAST(condIdx, TYPE_INT64);
    Token *ltTok = newToken(TOKEN_LESS, "<", line, 0);
    AST *cond = newASTNode(AST_BINARY_OP, ltTok);
    setLeft(cond, condIdx);
    setRight(cond, copyAST(widthExpr));
    setTypeAST(cond, TYPE_BOOLEAN);

    /* __aether_slice_N[__aether_slice_idx_N] = base[LO + __aether_slice_idx_N]; */
    Token *sliceRefTok2 = newToken(TOKEN_IDENTIFIER, tempName, line, 0);
    AST *sliceRef2 = newASTNode(AST_VARIABLE, sliceRefTok2);
    setTypeAST(sliceRef2, sliceVtype);
    Token *lhsIdxTok = newToken(TOKEN_IDENTIFIER, idxName, line, 0);
    AST *lhsIdx = newASTNode(AST_VARIABLE, lhsIdxTok);
    setTypeAST(lhsIdx, TYPE_INT64);
    AST *lhsAccess = newASTNode(AST_ARRAY_ACCESS, NULL);
    setLeft(lhsAccess, sliceRef2);
    addChild(lhsAccess, lhsIdx);
    setTypeAST(lhsAccess, TYPE_UNKNOWN);

    Token *srcIdxBaseTok = newToken(TOKEN_IDENTIFIER, idxName, line, 0);
    AST *srcIdxBase = newASTNode(AST_VARIABLE, srcIdxBaseTok);
    setTypeAST(srcIdxBase, TYPE_INT64);
    Token *srcPlusTok = newToken(TOKEN_PLUS, "+", line, 0);
    AST *srcIdxExpr = newASTNode(AST_BINARY_OP, srcPlusTok);
    setLeft(srcIdxExpr, copyAST(lo));
    setRight(srcIdxExpr, srcIdxBase);
    setTypeAST(srcIdxExpr, TYPE_INTEGER);
    AST *rhsAccess = newASTNode(AST_ARRAY_ACCESS, NULL);
    setLeft(rhsAccess, copyAST(base));
    addChild(rhsAccess, srcIdxExpr);
    setTypeAST(rhsAccess, TYPE_UNKNOWN);

    Token *copyAssignTok = newToken(TOKEN_ASSIGN, "=", line, 0);
    AST *copyAssign = newASTNode(AST_ASSIGN, copyAssignTok);
    setLeft(copyAssign, lhsAccess);
    setRight(copyAssign, rhsAccess);
    setTypeAST(copyAssign, sliceVtype);
    AST *copyStmt = newASTNode(AST_EXPR_STMT, copyAssign->token);
    setLeft(copyStmt, copyAssign);

    /* __aether_slice_idx_N = __aether_slice_idx_N + 1; */
    Token *postLhsTok = newToken(TOKEN_IDENTIFIER, idxName, line, 0);
    AST *postLhs = newASTNode(AST_VARIABLE, postLhsTok);
    setTypeAST(postLhs, TYPE_INT64);
    Token *postAddLhsTok = newToken(TOKEN_IDENTIFIER, idxName, line, 0);
    AST *postAddLhs = newASTNode(AST_VARIABLE, postAddLhsTok);
    setTypeAST(postAddLhs, TYPE_INT64);
    Token *postPlusTok = newToken(TOKEN_PLUS, "+", line, 0);
    AST *postAddExpr = newASTNode(AST_BINARY_OP, postPlusTok);
    setLeft(postAddExpr, postAddLhs);
    setRight(postAddExpr, buildIntLiteral(1, line));
    setTypeAST(postAddExpr, TYPE_INT64);
    Token *postAssignTok = newToken(TOKEN_ASSIGN, "=", line, 0);
    AST *postAssign = newASTNode(AST_ASSIGN, postAssignTok);
    setLeft(postAssign, postLhs);
    setRight(postAssign, postAddExpr);
    setTypeAST(postAssign, TYPE_INT64);
    AST *postStmt = newASTNode(AST_EXPR_STMT, postAssign->token);
    setLeft(postStmt, postAssign);

    AST *whileBody = newASTNode(AST_COMPOUND, NULL);
    addChild(whileBody, copyStmt);
    /* A nested base's rows: the slice gets copies, not the base's rows. */
    if (!sliceIsText && sliceRank >= 2)
        addChild(whileBody, buildArrayUnaliasStmtRank(lhsAccess, sliceRank - 1, line));
    addChild(whileBody, postStmt);
    AST *whileNode = newASTNode(AST_WHILE, NULL);
    setLeft(whileNode, cond);
    setRight(whileNode, whileBody);
    addChild(outer, whileNode);

    /* `base`, `lo`, `hi` are fully consumed now (copied where reused above,
     * originals no longer needed). */
    freeAST(base);
    freeAST(lo);
    freeAST(hi);

    pushPendingObjLit(p, outer);

    /* Reference to the temp slice for the caller to keep chaining postfix
     * operations on, exactly like the bare-object-literal case. */
    Token *refTok = newToken(TOKEN_IDENTIFIER, tempName, line, 0);
    AST *ref = newASTNode(AST_VARIABLE, refTok);
    setTypeAST(ref, sliceVtype);
    return ref;
}

/* Build a fresh reference to local `name` (a distinct AST_VARIABLE instance --
 * AST nodes form a tree, so every use site needs its own node). */
AST *buildVarRef(const char *name, VarType vt, int line) {
    Token *tok = newToken(TOKEN_IDENTIFIER, name, line, 0);
    AST *var = newASTNode(AST_VARIABLE, tok);
    setTypeAST(var, vt);
    return var;
}

/* Build `length(<name>)` as an AST_PROCEDURE_CALL (INTEGER), by variable name
 * rather than by AST (see buildVarRef -- avoids constructing then discarding
 * an extra node just to hand it to buildLengthCall). */
static AST *buildLengthCallByName(const char *name, VarType vt, int line) {
    Token *lenTok = newToken(TOKEN_IDENTIFIER, "length", line, 0);
    AST *call = newASTNode(AST_PROCEDURE_CALL, lenTok);
    addChild(call, buildVarRef(name, vt, line));
    setTypeAST(call, TYPE_INTEGER);
    return call;
}

/* Build `int <name> = low; while (<name> < high) { body; <name> = <name> + 1; }`,
 * the same lowering parseLoopRange emits for the surface `loop NAME in LOW..HIGH
 * { BODY }`, but from already-built AST nodes (`low`/`high`/`body`) rather than
 * parsed tokens -- used to build a synthetic copy loop for array concatenation.
 * Ownership of low/high/body transfers in. Returns a plain AST_COMPOUND (no
 * i_val splice marker), usable directly as one statement, exactly like
 * parseLoopRange's return value. */
static AST *buildIndexLoop(const char *name, AST *low, AST *high, AST *body, int line) {
    AST *initVar = buildVarRef(name, TYPE_INT64, line);
    Token *intTypeTok = newToken(TOKEN_IDENTIFIER, "int", line, 0);
    AST *intTypeNode = newASTNode(AST_TYPE_IDENTIFIER, intTypeTok);
    setTypeAST(intTypeNode, TYPE_INT64);
    AST *initDecl = newASTNode(AST_VAR_DECL, NULL);
    addChild(initDecl, initVar);
    setLeft(initDecl, low);
    setRight(initDecl, intTypeNode);
    setTypeAST(initDecl, TYPE_INT64);

    Token *ltTok = newToken(TOKEN_LESS, "<", line, 0);
    AST *cond = newASTNode(AST_BINARY_OP, ltTok);
    setLeft(cond, buildVarRef(name, TYPE_UNKNOWN, line));
    setRight(cond, high);
    setTypeAST(cond, TYPE_BOOLEAN);

    Token *plusTok = newToken(TOKEN_PLUS, "+", line, 0);
    AST *addExpr = newASTNode(AST_BINARY_OP, plusTok);
    setLeft(addExpr, buildVarRef(name, TYPE_UNKNOWN, line));
    setRight(addExpr, buildIntLiteral(1, line));
    setTypeAST(addExpr, promoteIntegralBinaryType(TYPE_UNKNOWN, TYPE_INT64));
    Token *assignTok = newToken(TOKEN_ASSIGN, "=", line, 0);
    AST *postAssign = newASTNode(AST_ASSIGN, assignTok);
    setLeft(postAssign, buildVarRef(name, TYPE_UNKNOWN, line));
    setRight(postAssign, addExpr);
    setTypeAST(postAssign, TYPE_UNKNOWN);
    AST *postStmt = newASTNode(AST_EXPR_STMT, postAssign->token);
    setLeft(postStmt, postAssign);

    AST *whileBody = newASTNode(AST_COMPOUND, NULL);
    addChild(whileBody, body);
    addChild(whileBody, postStmt);
    AST *whileNode = newASTNode(AST_WHILE, NULL);
    setLeft(whileNode, cond);
    setRight(whileNode, whileBody);

    AST *outer = newASTNode(AST_COMPOUND, NULL);
    addChild(outer, initDecl);
    addChild(outer, whileNode);
    return outer;
}

/* Expand `other` (an array-*valued expression*, not a literal -- the shape
 * buildArrayAppend handles) into a real concatenation onto `target`, appending
 * the resulting statements as children of `dest` in order -- genuine array
 * concatenation, e.g. `ys = ys + two;` / `let zs: T[] = ys + two;`. Previously
 * this fell through to a raw VM `ARRAY + ARRAY` binary op with no defined
 * meaning ("Runtime Error: Operands must be numbers for arithmetic operation
 * '+'... Got ARRAY and ARRAY"). Rather than a new VM opcode -- `ArrayObj`
 * ownership (refcounted dynamic arrays vs. deep-copied static arrays, the
 * `dynamic_array_refcount_mutex`) is the highest-risk type family in
 * pscal-core's own in-flight rewrite plan, and no existing runtime helper
 * builds a new array by concatenating two already-built ones -- this lowers
 * entirely to already-hardened primitives, matching the append idiom's own
 * approach:
 *     let __aether_concat_other_<line>: <OtherType> = other;  -- evaluate once
 *     let __aether_concat_base_<line>: Int = length(target);
 *     setlength(target, __aether_concat_base_<line> + length(__aether_concat_other_<line>));
 *     int __aether_concat_i_<line> = 0;
 *     while (__aether_concat_i_<line> < length(__aether_concat_other_<line>)) {
 *         target[__aether_concat_base_<line> + __aether_concat_i_<line>] =
 *             __aether_concat_other_<line>[__aether_concat_i_<line>];
 *         __aether_concat_i_<line> = __aether_concat_i_<line> + 1;
 *     }
 * `other` is hoisted into a temp local first so it's evaluated exactly once
 * even if it's a call or other expression with side effects. `otherTypeName`
 * (e.g. "Int[]", ownership transferred in) is `other`'s inferred Aether type
 * name -- inference can't run on a synthesized AST node, only on real parsed
 * source, so the caller must supply it (from inferLetTypeName on the original
 * parsed `other`). `target` is only read (copied); `dest` must already exist
 * (an AST_COMPOUND the caller splices into its own result) and the four
 * statements are appended to it in order. Returns false (and sets
 * `p->hadError`, freeing `other`) only on a malloc-only type-node build
 * failure; the caller must then discard whatever it was assembling. `other`
 * must already be detached from its original parent. */
static bool buildArrayConcatSteps(AetherParser *p, AST *dest, AST *target, AST *other,
                                  char *otherTypeName, int line) {
    int otherRank = aetherTypeNameRank(otherTypeName);
    VarType otherVt = TYPE_UNKNOWN;
    AST *otherTypeNode = buildTypeNodeFromName(otherTypeName, strlen(otherTypeName), line, &otherVt);
    free(otherTypeName);
    if (!otherTypeNode) {
        p->hadError = true;
        freeAST(other);
        return false;
    }

    /* Temp names carry a monotonic serial as well as the line. The line alone
     * was unique while only ONE concat could be lowered per statement, but a
     * chain puts several on the same line -- `mk() + mk() + mk()` emitted two
     * `__aether_concat_other_<line>` declarations and failed with "duplicate
     * variable ... in this scope". The line is kept in the name because it is
     * what makes these readable in a disassembly or a scope dump. */
    static PSCAL_THREAD_LOCAL int concatSerial = 0;
    int serial = ++concatSerial;
    char otherName[64], baseName[64], idxName[64];
    snprintf(otherName, sizeof(otherName), "__aether_concat_other_%d_%d", line, serial);
    snprintf(baseName, sizeof(baseName), "__aether_concat_base_%d_%d", line, serial);
    snprintf(idxName, sizeof(idxName), "__aether_concat_i_%d_%d", line, serial);

    /* let __aether_concat_other_<line>: <OtherType> = other; */
    AST *otherDecl = newASTNode(AST_VAR_DECL, NULL);
    addChild(otherDecl, buildVarRef(otherName, otherVt, line));
    setLeft(otherDecl, other);
    setRight(otherDecl, otherTypeNode);
    setTypeAST(otherDecl, otherVt);

    /* let __aether_concat_base_<line>: Int = length(target); */
    Token *intTypeTok = newToken(TOKEN_IDENTIFIER, "int", line, 0);
    AST *intTypeNode = newASTNode(AST_TYPE_IDENTIFIER, intTypeTok);
    setTypeAST(intTypeNode, TYPE_INT64);
    AST *baseDecl = newASTNode(AST_VAR_DECL, NULL);
    addChild(baseDecl, buildVarRef(baseName, TYPE_INT64, line));
    setLeft(baseDecl, buildLengthCall(target, line));
    setRight(baseDecl, intTypeNode);
    setTypeAST(baseDecl, TYPE_INT64);

    /* setlength(target, base + length(other)); */
    Token *slTok = newToken(TOKEN_IDENTIFIER, "setlength", line, 0);
    AST *setlen = newASTNode(AST_PROCEDURE_CALL, slTok);
    addChild(setlen, copyAST(target));
    Token *sumTok = newToken(TOKEN_PLUS, "+", line, 0);
    AST *sumExpr = newASTNode(AST_BINARY_OP, sumTok);
    setLeft(sumExpr, buildVarRef(baseName, TYPE_INT64, line));
    setRight(sumExpr, buildLengthCallByName(otherName, otherVt, line));
    setTypeAST(sumExpr, TYPE_INTEGER);
    addChild(setlen, sumExpr);
    setTypeAST(setlen, TYPE_VOID);
    AST *setlenStmt = newASTNode(AST_EXPR_STMT, setlen->token);
    setLeft(setlenStmt, setlen);

    /* target[base + i] = other[i]; -- the loop body. */
    Token *idxSumTok = newToken(TOKEN_PLUS, "+", line, 0);
    AST *idxSum = newASTNode(AST_BINARY_OP, idxSumTok);
    setLeft(idxSum, buildVarRef(baseName, TYPE_INT64, line));
    setRight(idxSum, buildVarRef(idxName, TYPE_INT64, line));
    setTypeAST(idxSum, TYPE_INTEGER);
    AST *targetIdx = newASTNode(AST_ARRAY_ACCESS, NULL);
    setLeft(targetIdx, copyAST(target));
    addChild(targetIdx, idxSum);
    setTypeAST(targetIdx, TYPE_UNKNOWN);
    AST *otherIdx = newASTNode(AST_ARRAY_ACCESS, NULL);
    setLeft(otherIdx, buildVarRef(otherName, otherVt, line));
    addChild(otherIdx, buildVarRef(idxName, TYPE_INT64, line));
    setTypeAST(otherIdx, TYPE_UNKNOWN);
    Token *copyTok = newToken(TOKEN_ASSIGN, "=", line, 0);
    AST *elemAssign = newASTNode(AST_ASSIGN, copyTok);
    setLeft(elemAssign, targetIdx);
    setRight(elemAssign, otherIdx);
    setTypeAST(elemAssign, TYPE_UNKNOWN);
    AST *elemStmt = newASTNode(AST_EXPR_STMT, elemAssign->token);
    setLeft(elemStmt, elemAssign);
    AST *loopBody = newASTNode(AST_COMPOUND, NULL);
    addChild(loopBody, elemStmt);
    /* A row copied in from a nested `other` is shared with other's row. */
    if (otherRank >= 2)
        addChild(loopBody, buildArrayUnaliasStmtRank(targetIdx, otherRank - 1, line));

    AST *loop = buildIndexLoop(idxName, buildIntLiteral(0, line),
                                buildLengthCallByName(otherName, otherVt, line),
                                loopBody, line);

    addChild(dest, otherDecl);
    addChild(dest, baseDecl);
    addChild(dest, setlenStmt);
    addChild(dest, loop);
    return true;
}

/* Statement-level wrapper for buildArrayConcatSteps: `target = src + other;`,
 * `other` an array-valued expression (not a literal). Splices in the
 * self-reassignment copy (`target = src;`, only when `src != target`, exactly
 * like buildArrayAppend) ahead of the four concatenation steps. Returns an
 * AST_COMPOUND splice (i_val==1) so parseBlock flattens it, or NULL on
 * (malloc-only) failure inside buildArrayConcatSteps. `assign` (and its
 * still-attached `src` at rhs->left) is consumed; `other` must already be
 * detached from `assign`. */
AST *buildArrayConcat(AetherParser *p, AST *assign, AST *target, AST *other,
                      char *otherTypeName, int line, AST *src) {
    AST *copyStmt = NULL;
    if (src && !aetherLValueSame(target, src)) {
        Token *aTok = newToken(TOKEN_ASSIGN, "=", line, 0);
        AST *copyAssign = newASTNode(AST_ASSIGN, aTok);
        setLeft(copyAssign, copyAST(target));
        setRight(copyAssign, copyAST(src));
        setTypeAST(copyAssign, target->var_type);
        copyStmt = newASTNode(AST_EXPR_STMT, copyAssign->token);
        setLeft(copyStmt, copyAssign);
    }

    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1; /* splice into the surrounding block */

    /* `ys = [0] + ys;` -- the destination appears in the RIGHT operand. The copy
     * below (`ys = [0]`) clobbers it before buildArrayConcatSteps hoists it into
     * its own temp, so the steps then copy in the already-overwritten value:
     * `0 0` instead of `0 1 2`, silently, with no diagnostic. Hoist `other`
     * ahead of the copy so it is captured intact.
     *
     * The mirror shape `xs = xs + [v]` (destination on the LEFT) never had this
     * problem, because there `src` IS `target` and no copy is emitted at all --
     * which is why the documented append idiom always worked and this one did
     * not. */
    if (copyStmt && aetherExprReadsLValue(other, target)) {
        VarType preVt = TYPE_UNKNOWN;
        AST *preTypeNode = buildTypeNodeFromName(otherTypeName, strlen(otherTypeName),
                                                 line, &preVt);
        if (preTypeNode) {
            static PSCAL_THREAD_LOCAL int preSerial = 0;
            char preName[64];
            snprintf(preName, sizeof(preName), "__aether_concat_pre_%d_%d", line, ++preSerial);
            AST *preDecl = newASTNode(AST_VAR_DECL, NULL);
            addChild(preDecl, buildVarRef(preName, preVt, line));
            setLeft(preDecl, other);
            setRight(preDecl, preTypeNode);
            setTypeAST(preDecl, preVt);
            addChild(outer, preDecl);
            other = buildVarRef(preName, preVt, line);
        }
        /* If the type node could not be built we fall through unhoisted rather
         * than fail the parse: the pre-existing behavior, not a regression. */
    }

    if (copyStmt) addChild(outer, copyStmt);
    int targetRank = aetherAppendTargetRank(p, target);
    if (copyStmt && targetRank >= 2 && aetherArrayInitMayAlias(src))
        addChild(outer, buildArrayUnaliasStmtRank(target, targetRank, line));
    if (!buildArrayConcatSteps(p, outer, target, other, otherTypeName, line)) {
        freeAST(assign);
        freeAST(outer);
        return NULL;
    }

    /* The original assign node's target was copied; `other` was already
     * detached by the caller. Release everything else (target, src, the now-
     * empty `+` shell). */
    freeAST(assign);
    return outer;
}

/* Peel a left-nested chain of array `+` into its operand list.
 *
 * `a + b + c` parses as `((a + b) + c)`, so the chain hangs off the LEFT spine.
 * Every lowering here rewrites `x = <chain>` into "initialize x from the chain's
 * innermost left operand, then apply one setlength+copy step per remaining
 * operand" -- which is correct for any length, because each step appends to `x`
 * in place. Before this, the decl and `ret` paths peeled exactly ONE operand and
 * left whatever remained as the initializer; for a two-term chain that remainder
 * is a plain array and everything worked, but for three or more it was still an
 * array `+`, which reached the VM and died as "Operands must be numbers for
 * arithmetic operation '+' ... Got ARRAY and ARRAY". That made `a + b + c` fail
 * while `a + b` succeeded -- and it bit the textbook shape
 * `quicksort(less) + [pivot] + quicksort(greater)`.
 *
 * On success `*initInOut` is replaced by the innermost left operand (the
 * initializer) and `*outOps` receives `*outCount` operands already in APPLY
 * order. A chain of length 1 (no array `+` at all) yields count 0 and leaves
 * `*initInOut` untouched, so callers can treat "not a chain" uniformly.
 *
 * Ownership: each operand's `items`/`other`/`otherTypeName` are detached from
 * the consumed `+` nodes and owned by the caller, which must either hand them to
 * aetherEmitConcatOperand (which consumes them) or release them with
 * aetherFreeConcatOperands. The emptied `+` shells are freed here. */
/* How many array-`+` operands hang off this expression's left spine, WITHOUT
 * consuming it. aetherCollectConcatChain destroys the `+` shells as it peels,
 * so callers that must fall through to another lowering on a short chain need
 * to know the length before committing. */
/* The type of an operand of an array `+`. A list that is a record's field or an
 * element (`a.nums`, `rows[i]`) has no type in inferLetTypeName: the sum was left
 * a raw `+`, TYPE-001 or a stop at run time. */
char *aetherArrayOperandTypeName(AetherParser *p, AST *e) {
    char *tn = inferLetTypeName(p, e);
    if (!tn && e && (e->type == AST_FIELD_ACCESS || e->type == AST_ARRAY_ACCESS))
        tn = aetherInferSliceBaseTypeName(p, e);
    return tn;
}

/* A `+` chain whose leftmost operand is a Text joins to that Text (`"xs " + xs`
 * draws TYPE-001's list-joined-to-Text warning in types.c): never an array `+`.
 * It was peeled as one, so `let t: Text = "xs " + xs;` appended the Ints to the
 * Text and said "the assignment target is Char, but this value is Int". */
bool aetherConcatChainIsTextJoin(AetherParser *p, const AST *expr) {
    const AST *cur = expr;
    while (cur && cur->type == AST_BINARY_OP && cur->token && cur->token->type == TOKEN_PLUS)
        cur = cur->left;
    if (!cur || cur == expr) return false;
    if (cur->type == AST_STRING) return true;
    char *tn = inferLetTypeName(p, (AST *)cur);
    bool text = tn && strcmp(tn, "Text") == 0;
    free(tn);
    return text;
}

int aetherConcatChainLength(AetherParser *p, const AST *expr) {
    int n = 0;
    if (aetherConcatChainIsTextJoin(p, expr)) return 0;
    const AST *cur = expr;
    while (cur && cur->type == AST_BINARY_OP && cur->token &&
           cur->token->type == TOKEN_PLUS && cur->left && cur->right) {
        if (cur->right->type != AST_ARRAY_LITERAL) {
            char *tn = aetherArrayOperandTypeName((AetherParser *)p, (AST *)cur->right);
            bool isArr = tn && aetherTypeNameIsArray(tn);
            free(tn);
            if (!isArr) break;
        }
        n++;
        cur = cur->left;
    }
    return n;
}

bool aetherCollectConcatChain(AetherParser *p, AST **initInOut,
                              AetherConcatOperand **outOps, int *outCount) {
    *outOps = NULL;
    *outCount = 0;
    AST *init = initInOut ? *initInOut : NULL;

    AetherConcatOperand *rev = NULL; /* collected right-to-left */
    int count = 0, cap = 0;
    if (aetherConcatChainIsTextJoin(p, init)) return true;

    while (init && init->type == AST_BINARY_OP && init->token &&
           init->token->type == TOKEN_PLUS && init->left && init->right) {
        bool isAppend = (init->right->type == AST_ARRAY_LITERAL);
        char *otherTypeName = NULL;
        if (!isAppend) {
            /* Only an array-*valued* right operand is a concat; this is what
             * keeps ordinary Text/Int/Real `+` out of the rewrite entirely. */
            otherTypeName = aetherArrayOperandTypeName(p, init->right);
            if (!otherTypeName || !aetherTypeNameIsArray(otherTypeName)) {
                free(otherTypeName);
                break;
            }
        }
        if (count == cap) {
            int ncap = cap ? cap * 2 : 4;
            AetherConcatOperand *grown =
                (AetherConcatOperand *)realloc(rev, sizeof(AetherConcatOperand) * (size_t)ncap);
            if (!grown) { free(otherTypeName); aetherFreeConcatOperands(rev, count, true); return false; }
            rev = grown;
            cap = ncap;
        }

        AetherConcatOperand *op = &rev[count++];
        memset(op, 0, sizeof(*op));
        op->line = init->token->line;
        if (isAppend) {
            op->itemCount = init->right->child_count;
            if (op->itemCount > 0) {
                op->items = (AST **)malloc(sizeof(AST *) * (size_t)op->itemCount);
                if (!op->items) { aetherFreeConcatOperands(rev, count, true); return false; }
                for (int i = 0; i < op->itemCount; i++) {
                    op->items[i] = init->right->children[i];
                    init->right->children[i] = NULL;
                    if (op->items[i]) op->items[i]->parent = NULL;
                }
                init->right->child_count = 0;
            }
        } else {
            op->other = init->right;
            op->otherTypeName = otherTypeName;
            init->right = NULL;
            if (op->other) op->other->parent = NULL;
        }

        AST *left = init->left;
        init->left = NULL;
        freeAST(init); /* the emptied `+` shell (and, for appends, the literal) */
        init = left;
        if (init) init->parent = NULL;
    }

    if (count > 0) {
        /* Reverse into apply order: peeled c,b -> apply b,c. */
        for (int i = 0, j = count - 1; i < j; i++, j--) {
            AetherConcatOperand tmp = rev[i];
            rev[i] = rev[j];
            rev[j] = tmp;
        }
        *initInOut = init;
    }
    *outOps = rev;
    *outCount = count;
    return true;
}

void aetherFreeConcatOperands(AetherConcatOperand *ops, int count, bool freeOwned) {
    if (!ops) return;
    if (freeOwned) {
        for (int i = 0; i < count; i++) {
            for (int k = 0; k < ops[i].itemCount; k++) freeAST(ops[i].items[k]);
            free(ops[i].items);
            freeAST(ops[i].other);
            free(ops[i].otherTypeName);
        }
    }
    free(ops);
}

/* Emit one operand's statements into `dest`, appending to `var`. Consumes the
 * operand's owned nodes either way. */
bool aetherEmitConcatOperand(AetherParser *p, AST *dest, AST *var,
                             AetherConcatOperand *op) {
    if (op->other) {
        bool ok = buildArrayConcatSteps(p, dest, var, op->other, op->otherTypeName, op->line);
        op->other = NULL;          /* consumed by buildArrayConcatSteps */
        op->otherTypeName = NULL;  /* likewise (it takes ownership) */
        return ok;
    }
    int varRank = op->itemCount > 0 ? aetherAppendTargetRank(p, var) : -1;
    for (int i = 0; i < op->itemCount; i++) {
        AST *setlenStmt = NULL, *idxAssign = NULL;
        buildArrayAppendSteps(var, op->items[i], op->line, &setlenStmt, &idxAssign);
        addChild(dest, setlenStmt);
        addChild(dest, idxAssign);
        aetherEmitStoreUnalias(p, dest, idxAssign->left, idxAssign->right,
                               varRank > 0 ? varRank - 1 : -1, op->line);
        op->items[i] = NULL; /* consumed */
    }
    free(op->items);
    op->items = NULL;
    op->itemCount = 0;
    return true;
}

/* Build an assignment `<name> = <value>;` AST (AST_ASSIGN of an AST_VARIABLE). */
static AST *buildSimpleAssign(const char *name, AST *value, int line) {
    Token *nTok = newToken(TOKEN_IDENTIFIER, name, line, 0);
    AST *var = newASTNode(AST_VARIABLE, nTok);
    setTypeAST(var, value ? value->var_type : TYPE_UNKNOWN);
    Token *aTok = newToken(TOKEN_ASSIGN, "=", line, 0);
    AST *assign = newASTNode(AST_ASSIGN, aTok);
    setLeft(assign, var);
    setRight(assign, value);
    setTypeAST(assign, value ? value->var_type : TYPE_UNKNOWN);
    return assign;
}

/* Shared "temp var + new T() + per-field assign + [guard] + return temp" skeleton
 * used by both `ret T { f: v, ... }` (buildReturnObjectInit) and tuple-return
 * lowering (parseTupleReturn). fieldNames/fieldValues are parallel arrays of
 * length fieldCount; fieldValues ownership transfers to the returned AST.
 * `tempName` is the caller-chosen temp variable identifier (must be unique per
 * ret site -- callers use "__aether_retobj_<serial>"). `guard`, if non-NULL,
 * ownership transfers and is spliced in immediately before the final return
 * (a @post check must run before control leaves the function). Returns an
 * AST_COMPOUND splice (i_val==1). */
static AST *buildTempRecordReturn(const char *typeName, VarType vtype, AST *typeNode,
                                  const char *tempName,
                                  const char **fieldNames, AST **fieldValues, size_t fieldCount,
                                  AST *guard, int line, AetherParser *unaliasP) {
    Token *newTok = newToken(TOKEN_IDENTIFIER, typeName, line, 0);
    AST *newNode = newASTNode(AST_NEW, newTok);
    setTypeAST(newNode, TYPE_POINTER);

    Token *tmpVarTok = newToken(TOKEN_IDENTIFIER, tempName, line, 0);
    AST *tmpVar = newASTNode(AST_VARIABLE, tmpVarTok);
    setTypeAST(tmpVar, vtype);
    AST *decl = newASTNode(AST_VAR_DECL, NULL);
    addChild(decl, tmpVar);
    setLeft(decl, newNode);
    setRight(decl, typeNode);
    setTypeAST(decl, vtype);

    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1; /* splice into the surrounding block */
    addChild(outer, decl);

    for (size_t i = 0; i < fieldCount; i++) {
        AST *valExpr = fieldValues[i];
        Token *recvTok = newToken(TOKEN_IDENTIFIER, tempName, line, 0);
        AST *recv = newASTNode(AST_VARIABLE, recvTok);
        setTypeAST(recv, vtype);
        Token *fldTok = newToken(TOKEN_IDENTIFIER, fieldNames[i], line, 0);
        AST *fldVar = newASTNode(AST_VARIABLE, fldTok);
        AST *fldAccess = newASTNode(AST_FIELD_ACCESS, fldTok);
        setLeft(fldAccess, recv);
        setRight(fldAccess, fldVar);
        Token *asgnTok = newToken(TOKEN_ASSIGN, "=", line, 0);
        AST *assign = newASTNode(AST_ASSIGN, asgnTok);
        setLeft(assign, fldAccess);
        setRight(assign, valExpr);
        setTypeAST(assign, valExpr ? valExpr->var_type : TYPE_UNKNOWN);
        addChild(outer, assign);
        /* W4-47: a returned record literal's array fields (`ret T { f: xs }`).
         * Tuple returns pass NULL: their destructuring `let` copies each item. */
        if (unaliasP)
            aetherEmitStoreUnalias(unaliasP, outer, fldAccess, valExpr,
                                   aetherRecordFieldRank(typeName, fieldNames[i]), line);
    }

    if (guard) addChild(outer, guard);

    Token *retTok = newToken(TOKEN_RETURN, "return", line, 0);
    AST *ret = newASTNode(AST_RETURN, retTok);
    Token *resTok = newToken(TOKEN_IDENTIFIER, tempName, line, 0);
    AST *resVar = newASTNode(AST_VARIABLE, resTok);
    setTypeAST(resVar, vtype);
    setLeft(ret, resVar);
    setTypeAST(ret, vtype);
    addChild(outer, ret);

    return outer;
}

/* Rewrite `result.N` references in a tuple @post expression to `<tempName>.itemN`
 * field access against the return statement's own per-call-site temp record
 * variable (each `ret (a,b);` site gets its own temp, so this must run per
 * site, not once up front). Returns a newly malloc'd string (caller frees), or
 * NULL on allocation failure. */
static char *aetherRewriteTupleResultRefs(const char *postExpr, const char *tempName) {
    size_t cap = strlen(postExpr) + 64;
    char *rewritten = (char *)malloc(cap);
    if (!rewritten) return NULL;
    size_t w = 0;
    const char *s = postExpr;
    while (*s) {
        if (strncmp(s, "result.", 7) == 0 &&
            (s == postExpr || !(isalnum((unsigned char)s[-1]) || s[-1] == '_' || s[-1] == '.'))) {
            const char *digits = s + 7;
            if (isdigit((unsigned char)*digits)) {
                unsigned long k = strtoul(digits, NULL, 10);
                const char *dEnd = digits;
                while (isdigit((unsigned char)*dEnd)) dEnd++;
                char repl[96];
                int rl = snprintf(repl, sizeof(repl), "%s.item%lu", tempName, k);
                while (w + (size_t)rl + 1 >= cap) {
                    cap *= 2; rewritten = (char *)realloc(rewritten, cap);
                }
                memcpy(rewritten + w, repl, (size_t)rl);
                w += (size_t)rl;
                s = dEnd;
                continue;
            }
        }
        if (w + 2 >= cap) { cap *= 2; rewritten = (char *)realloc(rewritten, cap); }
        rewritten[w++] = *s++;
    }
    rewritten[w] = '\0';
    return rewritten;
}

/* A value-returning function's @post text with each `result` (the word, not
 * `x.result` and not inside a string literal) renamed to `tempName`, the
 * per-ret temp its `ret` stages the value in (D84). Caller frees. */
static char *aetherRewriteResultRefs(const char *postExpr, const char *tempName) {
    size_t tlen = strlen(tempName);
    size_t cap = strlen(postExpr) + 64;
    char *rewritten = (char *)malloc(cap);
    if (!rewritten) return NULL;
    size_t w = 0;
    bool inString = false;
    const char *s = postExpr;
    while (*s) {
        if (inString) {
            if (*s == '\\' && s[1]) {
                if (w + 3 >= cap) { cap *= 2; rewritten = (char *)realloc(rewritten, cap); }
                rewritten[w++] = *s++;
            } else if (*s == '"') {
                inString = false;
            }
        } else if (*s == '"') {
            inString = true;
        } else if (strncmp(s, "result", 6) == 0 &&
                   (s == postExpr || !(isalnum((unsigned char)s[-1]) || s[-1] == '_' || s[-1] == '.')) &&
                   !(isalnum((unsigned char)s[6]) || s[6] == '_')) {
            while (w + tlen + 1 >= cap) { cap *= 2; rewritten = (char *)realloc(rewritten, cap); }
            memcpy(rewritten + w, tempName, tlen);
            w += tlen;
            s += 6;
            continue;
        }
        if (w + 2 >= cap) { cap *= 2; rewritten = (char *)realloc(rewritten, cap); }
        rewritten[w++] = *s++;
    }
    rewritten[w] = '\0';
    return rewritten;
}

/* ret (a, b, ...) ;  for a tuple-return function. Lowers to the reentrant
 * record-by-value shape: `__AetherTuple<id> __aether_retobj_<serial> = new
 * __AetherTuple<id>(); __aether_retobj_<serial>.item<k> = expr<k>; [@post guard;]
 * return __aether_retobj_<serial>;` -- the same VM return-by-value path an
 * ordinary record-returning function already uses (see buildReturnObjectInit),
 * so recursion/par-sharing of the same tuple-returning function is structurally
 * reentrant (each call gets its own temp + stack-copied return value) rather
 * than merely rejected. The result is an AST_COMPOUND splice (i_val==1) so
 * parseBlock flattens it into the body. */
static AST *buildTupleReturnFromItems(AetherParser *p, AST **items, size_t idx, int line);

static AST *parseTupleReturn(AetherParser *p, int line) {
    const AetherTupleSig *sig = p->currentTupleSig;
    aetherAdvance(p); /* consume '(' */
    AST *items[16];
    size_t idx = 0;
    while (p->current.type != REA_TOKEN_RIGHT_PAREN && p->current.type != REA_TOKEN_EOF) {
        AST *item = parseExpr(p);
        if (!item) { p->hadError = true; for (size_t i = 0; i < idx; i++) freeAST(items[i]); return NULL; }
        if (idx >= sig->itemCount || idx >= 16) {
            reportAetherAstError(aetherSemanticGetSourcePath(), line, "tuple",
                    "tuple return has more values than the declared return type.", NULL);
            p->hadError = true;
            freeAST(item);
            for (size_t i = 0; i < idx; i++) freeAST(items[i]);
            return NULL;
        }
        items[idx++] = item;
        if (p->current.type == REA_TOKEN_COMMA) { aetherAdvance(p); continue; }
        break;
    }
    if (p->current.type == REA_TOKEN_RIGHT_PAREN) {
        aetherAdvance(p);
    } else if (!p->hadError) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected ')' to close tuple return.", NULL);
        p->hadError = true;
        for (size_t i = 0; i < idx; i++) freeAST(items[i]);
        return NULL;
    }
    if (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);
    if (idx != sig->itemCount) {
        reportAetherAstError(aetherSemanticGetSourcePath(), line, "tuple",
                "tuple return arity does not match the declared return type.", NULL);
        p->hadError = true;
        for (size_t i = 0; i < idx; i++) freeAST(items[i]);
        return NULL;
    }
    return buildTupleReturnFromItems(p, items, idx, line);
}

/* The tuple return itself, once its `idx` (== the signature's arity) item
 * expressions are parsed: a fresh temp record of this fn's tuple type, one
 * field store per item, the @post guard, `return temp;`. `items` ownership
 * transfers. */
static AST *buildTupleReturnFromItems(AetherParser *p, AST **items, size_t idx, int line) {
    const AetherTupleSig *sig = p->currentTupleSig;
    char typeName[40];
    aetherTupleSyntheticTypeName(typeName, sizeof(typeName), sig->typeId);
    VarType vtype = TYPE_UNKNOWN;
    AST *typeNode = buildTypeNode(typeName, strlen(typeName), line, &vtype);

    char tempName[64];
    snprintf(tempName, sizeof(tempName), "__aether_retobj_%d", p->nextObjLitId++);

    const char *fieldNames[16];
    char fieldNameBufs[16][32];
    for (size_t i = 0; i < idx; i++) {
        snprintf(fieldNameBufs[i], sizeof(fieldNameBufs[i]), "item%zu", i);
        fieldNames[i] = fieldNameBufs[i];
    }

    AST *guard = NULL;
    if (p->currentPostExpr) {
        /* The guard text is re-parsed from scratch (buildContractGuard ->
         * parseExprFromText, a detached sub-parser) with no knowledge of
         * tempName's type, so `tempName.itemN` would not resolve as field
         * access without this: register the temp's synthesized record type in
         * the shared binding table first, exactly as parseLetTupleDestructure
         * does for user-facing destructured names. */
        bindingTableSet(p->bindings, tempName, typeName);
        char *rewritten = aetherRewriteTupleResultRefs(p->currentPostExpr, tempName);
        if (!rewritten) { for (size_t i = 0; i < idx; i++) freeAST(items[i]); return NULL; }
        guard = buildContractGuard(p, rewritten, "post", p->currentFunctionName, line);
        free(rewritten);
        if (!guard) { for (size_t i = 0; i < idx; i++) freeAST(items[i]); return NULL; }
    }

    return buildTempRecordReturn(typeName, vtype, typeNode, tempName,
                                 fieldNames, items, idx, guard, line, NULL);
}

/* Why `let (a, b) = name...` cannot be taken apart. The one hint ("a top-level
 * tuple-return function defined in this module") also answered a name that does
 * not exist: `let (doc, ok) = try_toon_parse(t);` was read as a rule that a
 * builtin's tuple cannot be taken apart in a function (a model tester,
 * 2026-12-02). `p->current` is the token after the name. */
static void aetherTupleCalleeHint(AetherParser *p, const char *name, char *hint, size_t size) {
    if (p->current.type == REA_TOKEN_SEMICOLON &&
        bindingTableGet(p->bindings, name, strlen(name))) {
        /* `let (name, subject, s) = parts;` on a `Text[]`, Python's unpacking
         * of a split: "read its parts as `parts.0`" fit a tuple only (a model
         * tester's Python series, round 1231's program walked ahead). */
        const char *ty = bindingTableGet(p->bindings, name, strlen(name));
        size_t tl = ty ? strlen(ty) : 0;
        if (tl > 2 && tl < 40 && strcmp(ty + tl - 2, "[]") == 0 && strchr(ty, '[') == ty + tl - 2) {
            char reads[400] = "";
            const char *ls = p->lexer.source;
            for (int l = 1; ls && *ls && l < p->current.line; ls++)
                if (*ls == '\n') l++;
            const char *lp = ls ? strstr(ls, "let (") : NULL;
            const char *le = ls ? strchr(ls, '\n') : NULL;
            if (lp && (!le || lp < le)) {
                const char *s = lp + 5;
                int idx = 0;
                size_t k = 0;
                while (*s && *s != ')' && *s != '\n' && idx < 6) {
                    while (*s == ' ' || *s == ',') s++;
                    const char *ne = s;
                    while (isalnum((unsigned char)*ne) || *ne == '_') ne++;
                    if (ne == s) break;
                    int w = snprintf(reads + k, sizeof(reads) - k, "%slet %.*s: %.*s = %s[%d];", idx ? " " : "",
                                     (int)(ne - s), s, (int)(tl - 2), ty, name, idx);
                    if (w < 0 || (size_t)w >= sizeof(reads) - k) { reads[0] = '\0'; break; }
                    k += (size_t)w;
                    idx++;
                    s = ne;
                }
                if (idx < 2) reads[0] = '\0';
            }
            if (reads[0])
                snprintf(hint, size, "`%s` is a list, `%s`, not a tuple: read it by position, `%s`.", name, ty, reads);
            else
                snprintf(hint, size, "`%s` is a list, `%s`, not a tuple: read it by position, one `let` each, "
                                     "`%s[0]`, `%s[1]` and so on.", name, ty, name, name);
            return;
        }
        snprintf(hint, size, "`%s` is a variable, not a call: if it holds a tuple, read its parts as "
                             "`%s.0` and `%s.1`.", name, name, name);
        return;
    }
    /* `let (n, err) = strconv.Atoi(line);`: another language's library, not a
     * function of the program's (a model tester's Go series, checked ahead of
     * round 462). */
    if (p->current.type == REA_TOKEN_DOT && !bindingTableGet(p->bindings, name, strlen(name))) {
        const char *lib = aetherNameTableHint(name);
        const char *m = p->current.start + 1;
        int mlen = 0;
        while (*m == ' ' || *m == '\t') m++;
        while (mlen < 60 && (isalnum((unsigned char)m[mlen]) || m[mlen] == '_')) mlen++;
        if (lib && *lib && mlen > 0 && mlen < 60) {
            snprintf(hint, size, "`%s.%.*s` is not an Aether function: %s", name, mlen, m, lib);
            return;
        }
    }
    if (p->current.type != REA_TOKEN_LEFT_PAREN) {
        snprintf(hint, size, "the callee must be a top-level tuple-return function defined in this "
                             "module; otherwise return a record/object and read its fields.");
        return;
    }
    const char *ret = p->funcReturns ? bindingTableGet(p->funcReturns, name, strlen(name)) : NULL;
    if (aetherAstIsTopLevelUserFunction(name) && !aetherAstIsOwnTopLevelFunction(name)) {
        snprintf(hint, size, "`%s` is another file's function, and a tuple does not cross `use`: let it "
                             "return a record there, and read its fields.", name);
        return;
    }
    if (ret || aetherAstIsTopLevelUserFunction(name)) {
        if (ret && strcmp(ret, "Void") != 0)
            snprintf(hint, size, "`%s` returns %s, one value: write `let x: %s = %s(...);`, or declare "
                                 "it with a tuple return type, `-> (A, B)`, or return a record and read "
                                 "its fields.", name, ret, ret, name);
        else
            snprintf(hint, size, "`%s` is not declared with a tuple return type: write `-> (A, B)` in "
                                 "its declaration and return `(a, b)`, or return a record and read its "
                                 "fields.", name);
        return;
    }
    /* println and the TOON calls carry their engine names by now. */
    const char *engine = aetherRuntimeBuiltinAlias(name);
    const char *shown = strcasecmp(name, "writeln") == 0 ? "println"
                        : strcasecmp(name, "write") == 0 ? "print"
                        : strncmp(name, "Yyjson", 6) == 0 ? pscalAetherNameForBuiltin(name) : name;
    if (!shown) shown = name;
    /* `let (v, ok) = get(memo, n, 0);`, a value and whether it was there (a
     * failure of the 1.2 board): `has` for the second. */
    if (strcmp(name, "get") == 0) {
        const char *ls = hintLineAt(aetherGetLastSource(), p->current.line);
        const char *le = ls ? strchr(ls, '\n') : NULL;
        if (ls && !le) le = ls + strlen(ls);
        while (ls && ls < le && (*ls == ' ' || *ls == '\t')) ls++;
        char a[40], b[40];
        int at = 0;
        if (ls && sscanf(ls, "let (%39[A-Za-z0-9_], %39[A-Za-z0-9_]) = get(%n", a, b, &at) == 2 && at > 0) {
            const char *args = ls + at, *c = args, *comma1 = NULL, *comma2 = NULL, *close = NULL;
            int d = 0;
            for (; c < le; c++) {
                if (*c == '"') {
                    for (c++; c < le && *c != '"'; c++)
                        if (*c == '\\') c++;
                    continue;
                }
                if (*c == '(' || *c == '[' || *c == '{') d++;
                else if ((*c == ')' || *c == ']' || *c == '}') && d > 0) d--;
                else if (*c == ')') { close = c; break; }
                else if (*c == ',' && d == 0) {
                    if (!comma1) comma1 = c;
                    else if (!comma2) comma2 = c;
                }
            }
            if (close && comma1 && comma2 && close - args < 200) {
                const char *k0 = comma1 + 1;
                while (*k0 == ' ') k0++;
                snprintf(hint, size,
                         "`get(m, k, d)` gives one value, `d` when `k` is missing, and `has(m, k)` tells whether it "
                         "is there: line %d is `let %s = has(%.*s, %.*s); let %s = get(%.*s);`.",
                         p->current.line, b, (int)(comma1 - args), args, (int)(comma2 - k0), k0, a,
                         (int)(close - args), args);
                return;
            }
        }
        snprintf(hint, size, "`get(m, k, d)` gives one value, `d` when `k` is missing, and `has(m, k)` tells "
                             "whether it is there: `let (v, ok) = get(m, k, d);` is `let ok = has(m, k); let v = "
                             "get(m, k, d);`.");
        return;
    }
    ret = aetherBuiltinReturnTypeName(engine ? engine : name);
    if (ret || engine || shown != name || getVmBuiltinID(name) >= 0) {
        char checked[160];
        snprintf(checked, sizeof(checked), "try_%s",
                 strcmp(shown, "parse_float") == 0 ? "parse_real" : shown);
        if (aetherStdlibIsPreludeFn(checked))
            snprintf(hint, size, "`%s` gives one value: `let (value, ok) = %s(...);` is the call that "
                                 "gives two.", shown, checked);
        else if (ret && strcmp(ret, "Void") != 0)
            snprintf(hint, size, "`%s` gives one value, of type %s: write `let x: %s = %s(...);`.", shown,
                     ret, ret, shown);
        else
            snprintf(hint, size, "`%s` is a builtin that does not return a tuple.", shown);
        return;
    }
    const char *known = aetherUnknownIdentifierHint(name);
    snprintf(hint, size, "there is no builtin and no function of this file named `%s`%s%s", name,
             known && *known ? ": " : " (a tuple does not cross `use`; return a record there).",
             known && *known ? known : "");
}

/* let (a, b, ...) = call();  tuple destructuring.
 *
 * Lowers to the same shape the rewriter (translateTupleDestructureLetLine)
 * emits: call the tuple-return function as a statement, then read each slot
 * global into a typed local:
 *     call();
 *     <type0> a = __aether_tuple_N_item0;
 *     <type1> b = __aether_tuple_N_item1;
 * Requires a direct call to a known tuple-return function (matching the
 * rewriter). Returns an AST_COMPOUND splice (i_val==1). Called with `current`
 * positioned at the '(' that opens the destructuring pattern. */
AST *parseLetTupleDestructure(AetherParser *p, int kwLine) {
    aetherAdvance(p); /* consume '(' */
    /* Collect the binding names. */
    char *names[16];
    size_t nameCount = 0;
    while (p->current.type != REA_TOKEN_RIGHT_PAREN && p->current.type != REA_TOKEN_EOF) {
        if (!aetherTokenIsIdentifierLike(&p->current) || nameCount >= 16) {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "tuple",
                    "expected a binding name in tuple destructuring.", NULL);
            p->hadError = true;
            for (size_t i = 0; i < nameCount; i++) free(names[i]);
            return NULL;
        }
        char *nm = (char *)malloc(p->current.length + 1);
        if (!nm) { p->hadError = true; for (size_t i = 0; i < nameCount; i++) free(names[i]); return NULL; }
        memcpy(nm, p->current.start, p->current.length);
        nm[p->current.length] = '\0';
        names[nameCount++] = nm;
        aetherAdvance(p); /* consume name */
        if (p->current.type == REA_TOKEN_COMMA) { aetherAdvance(p); continue; }
        break;
    }
    if (p->current.type == REA_TOKEN_RIGHT_PAREN) {
        aetherAdvance(p);
    } else if (!p->hadError) {
        /* `let (text: Text, ok: Bool) = f();` read as a missing bracket (a model
         * tester, 2026-12-02): the names take no types. */
        if (p->current.type == REA_TOKEN_COLON && nameCount > 0) {
            char hint[200];
            snprintf(hint, sizeof(hint),
                     "write only the names, `let (%s%s) = ...;`: the function's return type gives "
                     "each one its type.", names[0], ", ...");
            reportAetherAstErrorWithCode(p->current.line, "SYN-001",
                    "a name in `let (a, b) = ...` takes no type.", hint);
        } else if (nameCount > 0 && strcmp(names[nameCount - 1], "mut") == 0 &&
                   aetherTokenIsIdentifierLike(&p->current)) {
            /* Rust's `let (mut val, mut state) = term(state);` (four failures of
             * the 1.2 board, told no line): the line without its `mut`s. */
            char hint[600];
            const char *ls = hintLineAt(aetherGetLastSource(), p->current.line);
            char line[420];
            size_t k = 0;
            bool told = false;
            if (ls) {
                const char *le = strchr(ls, '\n');
                if (!le) le = ls + strlen(ls);
                while (ls < le && (*ls == ' ' || *ls == '\t')) ls++;
                for (const char *c = ls; c < le && k + 1 < sizeof(line); c++) {
                    if (strncmp(c, "mut ", 4) == 0 && (c == ls || c[-1] == '(' || c[-1] == ' ')) {
                        c += 3;
                        while (c + 1 < le && c[1] == ' ') c++;
                        continue;
                    }
                    line[k++] = *c;
                }
                line[k] = '\0';
                told = k > 0 && (size_t)(le - ls) < sizeof(line);
            }
            if (told)
                snprintf(hint, sizeof(hint),
                         "a name in `let (a, b) = ...` takes no `mut`: an Aether variable changes in place without "
                         "it, so line %d is `%s`.",
                         p->current.line, line);
            else
                snprintf(hint, sizeof(hint),
                         "a name in `let (a, b) = ...` takes no `mut`: an Aether variable changes in place "
                         "without it.");
            reportAetherAstErrorWithCode(p->current.line, "SYN-001",
                    "a name in `let (a, b) = ...` takes no `mut`.", hint);
        } else {
            reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                    "expected ')' to close tuple destructuring pattern.", NULL);
        }
        p->hadError = true;
        for (size_t i = 0; i < nameCount; i++) free(names[i]);
        return NULL;
    }
    /* Optional type annotation: `let (a, b): (T0, T1) = ...`. The rewriter accepts
     * and ignores it (the slot globals below carry the real per-item types); skip
     * from ':' to the '=' so the assignment check still fires. */
    const char *annStart = NULL, *annEnd = NULL;
    int annLine = kwLine;
    if (p->current.type == REA_TOKEN_COLON) {
        aetherAdvance(p); /* consume ':' */
        annStart = p->current.start;
        annLine = p->current.line;
        while (p->current.type != REA_TOKEN_EQUAL && p->current.type != REA_TOKEN_EOF &&
               p->current.type != REA_TOKEN_SEMICOLON) {
            annEnd = p->current.start + p->current.length;
            aetherAdvance(p);
        }
    }
    if (p->current.type != REA_TOKEN_EQUAL) {
        reportAetherAstError(aetherSemanticGetSourcePath(), kwLine, "tuple",
                "expected '=' in tuple destructuring.", NULL);
        p->hadError = true;
        for (size_t i = 0; i < nameCount; i++) free(names[i]);
        return NULL;
    }
    aetherAdvance(p); /* consume '=' */

    /* The right side must be a direct call `name(args)` to a tuple-return fn. */
    if (p->current.type != REA_TOKEN_IDENTIFIER) {
        reportAetherAstError(aetherSemanticGetSourcePath(), kwLine, "tuple",
                             "tuple destructuring currently requires a direct call to a known tuple-return function.",
                             "use `let tmp = fnCall();` and then read fields, or destructure a direct tuple-return call.");
        p->hadError = true;
        for (size_t i = 0; i < nameCount; i++) free(names[i]);
        return NULL;
    }
    char calleeName[128];
    size_t cl = p->current.length < sizeof(calleeName) - 1 ? p->current.length : sizeof(calleeName) - 1;
    memcpy(calleeName, p->current.start, cl);
    calleeName[cl] = '\0';
    const AetherTupleSig *sig = tupleTableGet(p->tuples, calleeName, strlen(calleeName));
    if (!sig) {
        /* D118: `let (a, b) = v.split();`, a tuple method of the receiver's
         * type, registered as `Type.method`. */
        const char *c = p->current.start + p->current.length;
        while (*c == ' ' || *c == '\t') c++;
        if (*c == '.') {
            c++;
            while (*c == ' ' || *c == '\t') c++;
            const char *m = c;
            while (isalnum((unsigned char)*c) || *c == '_') c++;
            size_t ml = (size_t)(c - m);
            while (*c == ' ' || *c == '\t') c++;
            const char *recvType = NULL;
            if (strcmp(calleeName, "self") == 0 || strcmp(calleeName, "myself") == 0)
                recvType = p->currentClassName;
            else if (p->bindings)
                recvType = bindingTableGet(p->bindings, calleeName, strlen(calleeName));
            char key[192];
            if (*c == '(' && ml > 0 && recvType &&
                (size_t)snprintf(key, sizeof(key), "%s.%.*s", recvType, (int)ml, m) < sizeof(key)) {
                sig = tupleTableGet(p->tuples, key, strlen(key));
                if (sig && strlen(calleeName) + 1 + ml < sizeof(calleeName)) {
                    size_t cl0 = strlen(calleeName);
                    snprintf(calleeName + cl0, sizeof(calleeName) - cl0, ".%.*s", (int)ml, m);
                }
            }
        }
    }
    /* `let (p, q) = cs[0].pair();`, `m["a"].pair()`, `o.c.pair()`,
     * `mk().pair()`: a tuple method on a receiver that is not a plain name was
     * TUP-001 "not a known tuple-return function", though `let t =
     * cs[0].pair();` and `cs[0].pair().1` worked (the campaign, 2026-12-17).
     * When the statement's value ends in a method call, parse it and take the
     * tuple from its type. */
    AST *preParsed = NULL;
    if (!sig && nameCount > 0) {
        const char *q = p->current.start + p->current.length;
        const char *end = q;
        int depth = 0;
        while (*end && *end != '\n' && !(*end == ';' && depth == 0)) {
            if (*end == '(' || *end == '[') depth++;
            else if (*end == ')' || *end == ']') depth--;
            end++;
        }
        const char *last = end;
        while (last > q && isspace((unsigned char)last[-1])) last--;
        bool endsInCall = last > q && last[-1] == ')';
        bool complexReceiver = *q == '[' || *q == '(' || *q == '.';
        /* Only when some type has a tuple method of the last call's name, so
         * `e.split(":")` and `get(m, k, 0)` keep their own hints below. */
        bool knownMethod = false;
        if (endsInCall && complexReceiver && p->tuples) {
            const char *c = last - 1;
            int d = 0;
            while (c >= q) {
                if (*c == ')' || *c == ']') d++;
                else if (*c == '(' || *c == '[') { if (--d == 0) break; }
                c--;
            }
            const char *ne = c;
            while (ne > q && isspace((unsigned char)ne[-1])) ne--;
            const char *ns = ne;
            while (ns > q && (isalnum((unsigned char)ns[-1]) || ns[-1] == '_')) ns--;
            const char *dot = ns;
            while (dot > q && isspace((unsigned char)dot[-1])) dot--;
            if (c >= q && ne > ns && dot > q && dot[-1] == '.') {
                size_t nl = (size_t)(ne - ns);
                for (size_t i = 0; i < p->tuples->count && !knownMethod; i++) {
                    const char *fn = p->tuples->items[i].functionName;
                    const char *fd = fn ? strrchr(fn, '.') : NULL;
                    knownMethod = fd && strlen(fd + 1) == nl && strncmp(fd + 1, ns, nl) == 0;
                }
            }
        }
        if (endsInCall && complexReceiver && knownMethod) {
            AST *expr = parseExpr(p);
            const AetherTupleSig *es = expr && !p->hadError ? aetherTupleSigOfExpr(p, expr) : NULL;
            /* A method call keeps its bare name with the receiver on the
             * left: the tuple is registered as `Type.method`. */
            if (!es && expr && !p->hadError && expr->type == AST_PROCEDURE_CALL && expr->left &&
                expr->token && expr->token->value && !strchr(expr->token->value, '.')) {
                char *rt = inferLetTypeName(p, expr->left);
                if (!rt) rt = aetherInferSliceBaseTypeName(p, expr->left);
                char key[192];
                if (rt && (size_t)snprintf(key, sizeof(key), "%s.%s", rt, expr->token->value) < sizeof(key))
                    es = tupleTableGet(p->tuples, key, strlen(key));
                free(rt);
            }
            if (es) {
                sig = es;
                preParsed = expr;
                snprintf(calleeName, sizeof(calleeName), "%s", "the method");
            } else {
                if (expr) freeAST(expr);
                if (!p->hadError)
                    reportAetherAstError(aetherSemanticGetSourcePath(), kwLine, "tuple",
                                         "tuple destructuring target is not a known tuple-return function.",
                                         "destructure a call of a function or method that returns a tuple: "
                                         "`let (a, b) = f(x);` or `let (a, b) = v.split();`.");
                p->hadError = true;
                for (size_t i = 0; i < nameCount; i++) free(names[i]);
                return NULL;
            }
        }
    }
    if (!sig) {
        char hint[480];
        const char *calleeAt = p->current.start;
        aetherAdvance(p); /* the callee's name: what follows tells a call from a variable */
        aetherTupleCalleeHint(p, calleeName, hint, sizeof(hint));
        /* `let (name, score) = e.split(":");`: a list, read by position (a
         * walk-ahead of a model tester's habits, Ruby's). */
        {
            char csv[200];
            size_t k = 0;
            csv[0] = '\0';
            for (size_t i = 0; i < nameCount && names[i]; i++) {
                int w = snprintf(csv + k, sizeof(csv) - k, "%s%s", i ? ", " : "", names[i]);
                if (w < 0 || (size_t)w >= sizeof(csv) - k) { csv[0] = '\0'; break; }
                k += (size_t)w;
            }
            if (csv[0]) aetherSplitPartsHint(calleeAt, csv, hint, sizeof(hint));
        }
        if (nameCount == 0)
            snprintf(hint, sizeof(hint), "%s",
                     "a call whose value goes unused is a statement on its own, `f(x);`, and a program's entry "
                     "is `fn main() -> Void { ... }`.");
        /* `let () =`, OCaml's entry (a model tester's round 1059): no names,
         * so no tuple; the hint tells what it is */
        reportAetherAstError(aetherSemanticGetSourcePath(), kwLine, "tuple",
                             nameCount == 0 ? "`let () =` binds no names, so it destructures nothing."
                                            : "tuple destructuring target is not a known tuple-return function.",
                             hint);
        p->hadError = true;
        for (size_t i = 0; i < nameCount; i++) free(names[i]);
        return NULL;
    }
    if (sig->itemCount != nameCount) {
        reportAetherAstError(aetherSemanticGetSourcePath(), kwLine, "tuple",
                             "tuple destructuring arity does not match the function return tuple.",
                             "make the number of bindings match the number of returned tuple elements.");
        p->hadError = true;
        for (size_t i = 0; i < nameCount; i++) free(names[i]);
        return NULL;
    }
    /* W4-25: the `: (T0, T1)` annotation used to be skipped unread, so
     * `let (name, n): (Text, Int) = info();` against `-> (Int, Text)` compiled
     * and printed the fields swapped. Check it item by item. */
    if (annStart && annEnd && annEnd > annStart) {
        char **ann = NULL;
        size_t annCount = 0;
        bool parsed = aetherParseTupleTypeList(annStart, annEnd, &ann, &annCount);
        if (!parsed || !aetherTupleItemsMatch(ann, annCount, sig->itemTypes, sig->itemCount)) {
            char have[160], want[160], detail[400];
            aetherFormatTupleItems(sig->itemTypes, sig->itemCount, want, sizeof(want));
            if (parsed) aetherFormatTupleItems(ann, annCount, have, sizeof(have));
            else snprintf(have, sizeof(have), "%.*s", (int)(annEnd - annStart), annStart);
            snprintf(detail, sizeof(detail),
                     "the annotation %s does not match %s()'s return type %s.", have,
                     calleeName, want);
            reportAetherAstError(aetherSemanticGetSourcePath(), annLine, "tuple", detail,
                                 "drop the annotation (`let (a, b) = f();`) or match the "
                                 "fn's return type");
            p->hadError = true;
            if (parsed) aetherFreeTupleItems(ann, annCount);
            for (size_t i = 0; i < nameCount; i++) free(names[i]);
            return NULL;
        }
        aetherFreeTupleItems(ann, annCount);
    }
    /* Parse the call as a full expression (handles args), yielding a
     * PROCEDURE_CALL we use as a statement. */
    AST *call = preParsed ? preParsed : parseExpr(p);
    if (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);
    if (!call) {
        p->hadError = true;
        for (size_t i = 0; i < nameCount; i++) free(names[i]);
        return NULL;
    }

    char typeName[40];
    aetherTupleSyntheticTypeName(typeName, sizeof(typeName), sig->typeId);
    VarType tmpVtype = TYPE_UNKNOWN;
    AST *tmpTypeNode = buildTypeNode(typeName, strlen(typeName), kwLine, &tmpVtype);

    char tempName[64];
    snprintf(tempName, sizeof(tempName), "__aether_tupdest_%d", p->nextObjLitId++);

    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1; /* splice into the surrounding block */

    /* <SynthType> __aether_tupdest_<serial> = <call>; -- captures the callee's
     * return-by-value record once. The VM deep-copies a record on return (see
     * returnFromCall/pscalRecordObjCopy in pscal-core), so this temp is an
     * independent snapshot: recursion or a concurrent `par` branch calling the
     * same tuple-returning function cannot alias it. */
    Token *tmpVarTok = newToken(TOKEN_IDENTIFIER, tempName, kwLine, 0);
    AST *tmpVar = newASTNode(AST_VARIABLE, tmpVarTok);
    setTypeAST(tmpVar, tmpVtype);
    AST *tmpDecl = newASTNode(AST_VAR_DECL, NULL);
    addChild(tmpDecl, tmpVar);
    setLeft(tmpDecl, call);
    setRight(tmpDecl, tmpTypeNode);
    setTypeAST(tmpDecl, tmpVtype);
    addChild(outer, tmpDecl);

    /* One typed local per binding, reading the matching field off the temp
     * record (ordinary field access, same AST shape as buildTempRecordReturn),
     * and record the binding's Aether type for downstream inference. */
    for (size_t i = 0; i < nameCount; i++) {
        char fieldName[32];
        snprintf(fieldName, sizeof(fieldName), "item%zu", i);
        VarType vt = TYPE_UNKNOWN;
        /* FromName, not buildTypeNode: itemTypes carry the `[]` suffix
         * convention (an `(Int, Int[])` signature stores "Int[]"), and
         * buildTypeNode would lookupType("Int[]") and fail. */
        AST *typeNode = buildTypeNodeFromName(sig->itemTypes[i], strlen(sig->itemTypes[i]), kwLine, &vt);

        Token *recvTok = newToken(TOKEN_IDENTIFIER, tempName, kwLine, 0);
        AST *recv = newASTNode(AST_VARIABLE, recvTok);
        setTypeAST(recv, tmpVtype);
        Token *fldTok = newToken(TOKEN_IDENTIFIER, fieldName, kwLine, 0);
        AST *fldVar = newASTNode(AST_VARIABLE, fldTok);
        AST *fldAccess = newASTNode(AST_FIELD_ACCESS, fldTok);
        setLeft(fldAccess, recv);
        setRight(fldAccess, fldVar);
        setTypeAST(fldAccess, vt);

        Token *nameTok = newToken(TOKEN_IDENTIFIER, names[i], kwLine, 0);
        AST *var = newASTNode(AST_VARIABLE, nameTok);
        setTypeAST(var, vt);
        AST *decl = newASTNode(AST_VAR_DECL, NULL);
        addChild(decl, var);
        setLeft(decl, fldAccess);
        setRight(decl, typeNode);
        setTypeAST(decl, vt);
        addChild(outer, decl);
        bindingTableSet(p->bindings, names[i], sig->itemTypes[i]);
        free(names[i]);
    }
    aetherAlignSpliceLines(outer, tmpDecl);
    return outer;
}

/* `ret T { f: v, ... } ;` -> the temp-object pattern the rewriter emits
 * (translate.c translateReturnObjectInitLine):
 *     T __aether_retobj_<serial> = new T();
 *     __aether_retobj_<serial>.f = v;   (one per field)
 *     return __aether_retobj_<serial>;
 * Returns an AST_COMPOUND splice (i_val==1) so parseBlock flattens it. The
 * current token is the type-name identifier (verified by the caller to be
 * followed by '{'). `line` is the source line of the `ret`. The temp takes the
 * per-parse serial, not the line, so two such returns on one line cannot
 * collide (W7-04). */
static AST *buildReturnObjectInit(AetherParser *p, int line) {
    Token *clsTok = copyNameToken(p);
    if (!clsTok) return NULL;
    /* Resolve the class type so the temp var-decl carries the same pointer type
     * node the rewriter's `T x = new T();` lowering produces. */
    VarType vtype = TYPE_UNKNOWN;
    AST *typeNode = buildTypeNode(clsTok->value, strlen(clsTok->value), line, &vtype);
    aetherAdvance(p); /* consume type name */

    /* Parse the `{ f: v, ... }` field list (same as the let/new object literal). */
    AST *inits = parseRecordInitBlock(p);

    const char *fieldNames[64];
    AST *fieldValues[64];
    size_t fieldCount = 0;
    if (inits) {
        for (int i = 0; i < inits->child_count && fieldCount < 64; i++) {
            AST *fa = inits->children[i];
            if (!fa || fa->type != AST_ASSIGN) continue;
            AST *fieldVar = fa->left; /* AST_VARIABLE(field) */
            if (!fieldVar || !fieldVar->token) continue;
            fieldNames[fieldCount] = fieldVar->token->value;
            fieldValues[fieldCount] = fa->right;
            fa->right = NULL; /* moved */
            fieldCount++;
        }
    }

    char tempName[64];
    snprintf(tempName, sizeof(tempName), "__aether_retobj_%d", p->nextObjLitId++);
    AST *outer = buildTempRecordReturn(clsTok->value, vtype, typeNode, tempName,
                                       fieldNames, fieldValues, fieldCount, NULL, line, p);

    if (inits) freeAST(inits);
    if (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);
    freeToken(clsTok);
    return outer;
}

/* `ret src + other;` / `ret src + [items...];` -> bind the concatenation to a
 * temp, then return the temp:
 *
 *     let __aether_ret_concat_<serial>: T[] = src;
 *     <setlength + indexed-copy steps for `other`/`items`>
 *     return __aether_ret_concat_<serial>;
 *
 * Array `+` is not a VM operation: the front end lowers it into setlength plus
 * an indexed element-copy, and those are *statements*, so they need a statement
 * position to be spliced into. A `let` declaration provides one (see the
 * hasArrayConcatInit / hasArrayAppendInit branches in parseLet); a bare `ret`
 * is an expression position, so before this the raw `+` survived to the VM and
 * died as "Operands must be numbers for arithmetic operation '+' ... Got ARRAY
 * and ARRAY". Introducing the temp turns `ret` back into a statement position,
 * which is exactly the `let c = a + b; ret c;` workaround, done by the parser.
 *
 * `value` (the parsed `+` expression) is consumed. Returns an AST_COMPOUND
 * splice (i_val==1) so parseBlock flattens it, or NULL on failure (having set
 * p->hadError). Callers detect the shape with returnArrayConcatNeedsLowering().
 *
 * `stageResultName` selects the tail: NULL emits the `return <temp>;` above,
 * while a name (the @post per-ret temp, `__aether_post_N`) emits
 * `<name> = <temp>;` instead and leaves the compound open for the caller to
 * append a @post guard and its own return -- that path stages the value
 * itself, so it needs the concat lowered *before* the guard runs rather than a
 * finished return. */
static AST *buildReturnArrayConcat(AetherParser *p, AST *value, int line,
                                   const char *stageResultName, char *bindName) {
    int concatLine = value->token->line;

    /* Peel the whole chain, not just one operand: `ret a + b + c;` is as valid
     * a shape as `ret a + b;`, and `quicksort(less) + [pivot] + quicksort(gt)`
     * is the textbook one. `base` becomes the temp's initializer and each
     * remaining operand appends to the temp in place. Previously this peeled a
     * single operand and left the rest as the initializer, so a three-term
     * chain declared the temp from a raw array `+` that reached the VM as
     * "Operands must be numbers ... Got ARRAY and ARRAY". */
    AST *base = value;
    AetherConcatOperand *ops = NULL;
    int opCount = 0;
    if (!aetherCollectConcatChain(p, &base, &ops, &opCount) || opCount == 0) {
        aetherFreeConcatOperands(ops, opCount, true);
        p->hadError = true;
        freeAST(base);
        return NULL;
    }

    /* The temp's declared type. Prefer the base's own type; fall back to the
     * first array-valued operand, since an append operand is a bare literal
     * that infers no element type of its own. */
    char *tmpTypeName = inferLetTypeName(p, base);
    if (!tmpTypeName || !aetherTypeNameIsArray(tmpTypeName)) {
        free(tmpTypeName);
        tmpTypeName = NULL;
        for (int i = 0; i < opCount && !tmpTypeName; i++) {
            if (ops[i].otherTypeName) tmpTypeName = strdup(ops[i].otherTypeName);
        }
    }
    if (!tmpTypeName) {
        /* Wording deliberately starts with "cannot infer the type of" so the
         * detail-based fallback in aetherInferDiagnosticCode tags it TYPE-001
         * rather than leaving it uncoded. */
        reportAetherAstError(aetherSemanticGetSourcePath(), concatLine, "return",
                "cannot infer the type of this array concatenation.",
                "bind it first: `let c: T[] = a + b; ret c;`.");
        p->hadError = true;
        aetherFreeConcatOperands(ops, opCount, true);
        freeAST(base);
        return NULL;
    }

    VarType tmpVt = TYPE_UNKNOWN;
    AST *tmpTypeNode = buildTypeNodeFromName(tmpTypeName, strlen(tmpTypeName),
                                             concatLine, &tmpVt);
    if (!tmpTypeNode) {
        p->hadError = true;
        free(tmpTypeName);
        aetherFreeConcatOperands(ops, opCount, true);
        freeAST(base);
        return NULL;
    }

    char tmpName[64];
    snprintf(tmpName, sizeof(tmpName), bindName ? "__aether_arg_concat_%d" : "__aether_ret_concat_%d",
             p->nextObjLitId++);
    if (bindName) snprintf(bindName, 64, "%s", tmpName);
    bindingTableSet(p->bindings, tmpName, tmpTypeName);
    int tmpRank = aetherTypeNameRank(tmpTypeName);
    free(tmpTypeName);

    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1; /* splice into the surrounding block */

    /* let __aether_ret_concat_<serial>: T[] = <chain base>; */
    AST *tmpVar = buildVarRef(tmpName, tmpVt, concatLine);
    AST *decl = newASTNode(AST_VAR_DECL, NULL);
    addChild(decl, tmpVar);
    setLeft(decl, base);
    setRight(decl, tmpTypeNode);
    setTypeAST(decl, tmpVt);
    addChild(outer, decl);

    /* Any step past the first setlength un-aliases the temp from its source for
     * free; a chain of nothing but empty literals (`ret src + [];`) emits none,
     * so it still needs the explicit un-alias. */
    bool emitsAnyStep = false;
    for (int i = 0; i < opCount; i++) {
        if (ops[i].other || ops[i].itemCount > 0) { emitsAnyStep = true; break; }
    }
    /* ... and a nested base's rows always need their own copy. */
    if (aetherArrayInitMayAlias(base) && (!emitsAnyStep || tmpRank >= 2)) {
        addChild(outer, buildArrayUnaliasStmtRank(tmpVar, tmpRank, concatLine));
    }

    /* `tmpVar` is only read (copied) by the step builders, exactly as in the
     * parseLet branch; ownership of each operand's nodes transfers in. */
    for (int i = 0; i < opCount; i++) {
        if (!aetherEmitConcatOperand(p, outer, tmpVar, &ops[i])) {
            aetherFreeConcatOperands(ops, opCount, true);
            freeAST(outer);
            return NULL;
        }
    }
    aetherFreeConcatOperands(ops, opCount, false);

    if (bindName) {
        /* D118: a call's argument; the caller passes the temp. */
    } else if (stageResultName) {
        /* __aether_post_N = __aether_ret_concat_<serial>;  (caller appends guard + return) */
        addChild(outer, buildSimpleAssign(stageResultName,
                                          buildVarRef(tmpName, tmpVt, concatLine),
                                          line));
    } else {
        /* return __aether_ret_concat_<serial>; */
        Token *retTok = newToken(TOKEN_RETURN, "return", line, 0);
        AST *ret = newASTNode(AST_RETURN, retTok);
        setLeft(ret, buildVarRef(tmpName, tmpVt, concatLine));
        setTypeAST(ret, tmpVt);
        addChild(outer, ret);
    }
    return outer;
}

/* Does `value` need the buildReturnArrayConcat lowering -- i.e. is it an array
 * `+` in return position? Mirrors the two known-good detection conditions in
 * parseLet: an array *literal* right operand is the append shape (unconditional
 * -- a literal can only be appended to an array), any other right operand is
 * the concat shape and must infer to a manifestly array ("[]"-suffixed) type so
 * ordinary Text/Int/Real `+` (string concat, arithmetic) is left untouched. */
static bool returnArrayConcatNeedsLowering(AetherParser *p, const AST *value) {
    if (!value || value->type != AST_BINARY_OP || !value->token ||
        value->token->type != TOKEN_PLUS || !value->right || !value->left) {
        return false;
    }
    if (aetherConcatChainIsTextJoin(p, value)) return false;
    if (value->right->type == AST_ARRAY_LITERAL) return true;
    char *otherTypeName = aetherArrayOperandTypeName(p, value->right);
    bool isArray = otherTypeName && aetherTypeNameIsArray(otherTypeName);
    free(otherTypeName);
    return isArray;
}

/* D118: `solve(cols + [c], n)`, `length(xs + ys)`: an array `+` that is a
 * call's argument was TYPE-001 ("only as the whole value of a `let`, an
 * assignment or a `ret`"). It is bound to a temp ahead of the statement, as
 * `ret` binds one, and the argument becomes the temp. The caller checks that
 * no call of the statement ran before it. NULL, with `arg` untouched, when it
 * is not that shape or its type is not known here (types.c then reports it). */
AST *aetherHoistArrayConcatArg(AetherParser *p, AST *arg) {
    if (!p || !arg || p->forwardScan || !aetherHoistsSpliced(p) || !arg->token ||
        !returnArrayConcatNeedsLowering(p, arg))
        return NULL;
    const AST *b = arg;
    while (b && b->type == AST_BINARY_OP && b->token && b->token->type == TOKEN_PLUS) b = b->left;
    /* The leftmost operand must be an array itself: `"xs " + xs` joins a list
     * to a Text, which keeps its own warning, and is no array `+`. */
    char *t = b ? inferLetTypeName(p, (AST *)b) : NULL;
    bool known = t && aetherTypeNameIsArray(t);
    free(t);
    if (!known && b && b->type == AST_ARRAY_LITERAL) {
        t = aetherArrayOperandTypeName(p, arg->right);
        known = t && aetherTypeNameIsArray(t);
        free(t);
    }
    if (!known) return NULL;
    aetherForgetStmtCalls(p, arg);
    int line = arg->token->line;
    char name[64] = {0};
    AST *outer = buildReturnArrayConcat(p, arg, line, NULL, name);
    if (!outer) return buildVarRef("__aether_concat_failed", TYPE_ARRAY, line);
    pushPendingObjLit(p, outer);
    return buildVarRef(name, TYPE_ARRAY, line);
}

/* `ret g(args);` / `ret t;` in a tuple-return fn: forward a value of the same
 * tuple type -- a call to a tuple fn with an equal item list, or a variable
 * bound to one. Each tuple fn has its own synthetic record type, so the value
 * is copied field by field into this fn's own tuple return (and its @post):
 *     let __aether_tupfwd_N: __AetherTuple<g> = g(args);   -- a call only
 *     ret (__aether_tupfwd_N.item0, __aether_tupfwd_N.item1);
 * Recursive-descent parsers written by models do exactly this
 * (`ret parseNumber(s, pos);`). Anything else stays TUP-001. */
static AST *parseTupleForwardReturn(AetherParser *p, int line) {
    const AetherTupleSig *mine = p->currentTupleSig;
    char want[160];
    aetherFormatTupleItems(mine->itemTypes, mine->itemCount, want, sizeof(want));
    if (p->current.type == REA_TOKEN_SEMICOLON || p->current.type == REA_TOKEN_RIGHT_BRACE ||
        p->current.type == REA_TOKEN_EOF) {
        char detail[256];
        /* FLOW-002, as `ret;` in any non-Void function (it was TUP-001) */
        snprintf(detail, sizeof(detail), "return requires a value: this function returns %s.", want);
        reportAetherAstErrorWithCode(line, "FLOW-002", detail, "return a tuple literal: `ret (a, b);`.");
        p->hadError = true;
        return NULL;
    }
    const char *valueAt = p->current.start;
    AST *value = parseExpr(p);
    if (!value) {
        aetherReportMissingExpr(p, "after 'ret'");
        p->hadError = true;
        return NULL;
    }
    const AetherTupleSig *sig = aetherTupleSigOfExpr(p, value);
    bool same = sig && aetherTupleItemsMatch(sig->itemTypes, sig->itemCount, mine->itemTypes,
                                             mine->itemCount);
    if (!same) {
        char detail[400];
        if (sig) {
            char have[160];
            aetherFormatTupleItems(sig->itemTypes, sig->itemCount, have, sizeof(have));
            snprintf(detail, sizeof(detail),
                     "this function returns %s, but the returned value is %s.", want, have);
        } else {
            snprintf(detail, sizeof(detail),
                     "a tuple-return function must return a tuple literal `(...)`, a call to a "
                     "function returning %s, or a variable holding one.", want);
        }
        /* `ret 0, err;` (Go's bare list, a model tester's round 465): quote
         * the values in the tuple literal, not `(a, b)`. */
        char hint[320], rec[200];
        snprintf(hint, sizeof(hint), "return a tuple literal built from the parts: `ret (a, b);`.");
        /* `ret { item: parts[0], qty: qty, price: price };` in a function that
         * returns `(Order, Bool)` (a walk ahead of a model tester's round
         * 702): the record written out, with its `true`. */
        if (!sig && valueAt && *valueAt == '{' && mine->itemCount == 2 && mine->itemTypes[1] &&
            strcmp(mine->itemTypes[1], "Bool") == 0 && aetherShorthandRecord(p, valueAt, rec, sizeof(rec)))
            snprintf(hint, sizeof(hint), "write `ret (%s, true);`: a record is made with `new`, and this function "
                     "returns it with a Bool.", rec);
        /* `ret null;` (TypeScript's `return null;`, a model tester's
         * TypeScript series, walked ahead of round 693): the tuple's own
         * empty values, with `false`. */
        if (!sig && valueAt && value->type == AST_VARIABLE && value->token && value->token->value &&
            aetherNullWord(value->token->value, (int)strlen(value->token->value))) {
            char none[160];
            aetherNoneTuple(p, none, sizeof(none));
            snprintf(hint, sizeof(hint), "Aether has no `%s`: for none, write `ret %s;`, and `ret (value, true);` "
                     "where there is one.", value->token->value, none);
        }
        if (!sig && p->current.type == REA_TOKEN_COMMA && valueAt && p->current.line == line) {
            const char *c = valueAt;
            int depth = 0;
            for (; *c && *c != '\n' && c - valueAt < 120; c++) {
                if (*c == '"') { for (c++; *c && *c != '"' && *c != '\n'; c++) if (*c == '\\' && c[1]) c++; if (*c != '"') break; continue; }
                if (*c == '(' || *c == '[' || *c == '{') depth++;
                else if ((*c == ')' || *c == ']') && depth > 0) depth--;
                else if (*c == '}' && depth == 0) break;
                else if (*c == '}') depth--;
                else if (*c == ';' && depth == 0) break;
            }
            const char *e = c;
            while (e > valueAt && (e[-1] == ' ' || e[-1] == '\t')) e--;
            if (e > valueAt && e - valueAt < 100)
                snprintf(hint, sizeof(hint), "put the values in parentheses: `ret (%.*s);`.", (int)(e - valueAt), valueAt);
        }
        reportAetherAstError(aetherSemanticGetSourcePath(), line, "tuple", detail, hint);
        p->hadError = true;
        freeAST(value);
        return NULL;
    }
    if (aetherTailRejectJuxtaposed(p)) {
        freeAST(value);
        return NULL;
    }
    if (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);

    char srcType[40];
    aetherTupleSyntheticTypeName(srcType, sizeof(srcType), sig->typeId);
    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1; /* splice into the surrounding block */
    AST *src = value;
    if (value->type != AST_VARIABLE) {
        char tmpName[64];
        snprintf(tmpName, sizeof(tmpName), "__aether_tupfwd_%d", p->nextObjLitId++);
        VarType tvt = TYPE_UNKNOWN;
        AST *tmpTypeNode = buildTypeNode(srcType, strlen(srcType), line, &tvt);
        AST *decl = newASTNode(AST_VAR_DECL, NULL);
        addChild(decl, buildVarRef(tmpName, tvt, line));
        setLeft(decl, value);
        setRight(decl, tmpTypeNode);
        setTypeAST(decl, tvt);
        addChild(outer, decl);
        bindingTableSet(p->bindings, tmpName, srcType);
        src = buildVarRef(tmpName, tvt, line);
    }
    AST *items[16];
    size_t n = sig->itemCount < 16 ? sig->itemCount : 16;
    for (size_t i = 0; i < n; i++) {
        char fieldName[32];
        snprintf(fieldName, sizeof(fieldName), "item%zu", i);
        VarType vt = TYPE_UNKNOWN;
        AST *tn = buildTypeNodeFromName(sig->itemTypes[i], strlen(sig->itemTypes[i]), line, &vt);
        if (tn) freeAST(tn);
        Token *fldTok = newToken(TOKEN_IDENTIFIER, fieldName, line, 0);
        AST *fldVar = newASTNode(AST_VARIABLE, fldTok);
        AST *fa = newASTNode(AST_FIELD_ACCESS, fldTok);
        setLeft(fa, copyAST(src));
        setRight(fa, fldVar);
        setTypeAST(fa, vt);
        items[i] = fa;
    }
    freeAST(src);
    AST *ret = buildTupleReturnFromItems(p, items, n, line);
    if (!ret) { freeAST(outer); return NULL; }
    addChild(outer, ret);
    return outer;
}

/* An empty `ret;` in a non-Void function, alone on line `line` (five real
 * failures of the benchmark, 2026-12-08, told only "supply a value"): right
 * after a `ret value;` it is never reached, and in a loop it was meant as the
 * next turn. */
static bool aetherBareRetHint(int line, char *out, size_t n) {
    const char *src = aetherGetLastSource();
    if (!src || line < 2) return false;
    const char *opener[64];
    int nOpen = 0, cur = 1, prevLine = 0;
    const char *ls = src, *prevStart = NULL;
    bool content = false;
    const char *c = src;
    for (; *c && cur < line; c++) {
        if (*c == '\n') {
            if (content) { prevStart = ls; prevLine = cur; }
            cur++;
            ls = c + 1;
            content = false;
            continue;
        }
        if (*c == '"') {
            content = true;
            for (c++; *c && *c != '"' && *c != '\n'; c++)
                if (*c == '\\' && c[1]) c++;
            if (*c != '"') return false;
            continue;
        }
        if (c[0] == '/' && c[1] == '/') {
            while (c[1] && c[1] != '\n') c++;
            continue;
        }
        if (*c != ' ' && *c != '\t' && *c != '\r') content = true;
        if (*c == '{') {
            if (nOpen == 64) return false;
            opener[nOpen++] = ls;
        } else if (*c == '}' && nOpen > 0) {
            nOpen--;
        }
    }
    if (cur != line) return false;
    /* the line is `ret;` alone */
    const char *a = ls;
    while (*a == ' ' || *a == '\t') a++;
    if (strncmp(a, "ret", 3) != 0) return false;
    a += 3;
    while (*a == ' ' || *a == '\t') a++;
    if (*a != ';') return false;
    a++;
    while (*a == ' ' || *a == '\t' || *a == '\r') a++;
    if (*a && *a != '\n' && !(a[0] == '/' && a[1] == '/')) return false;
    /* `ret value;` on the line above */
    if (prevStart) {
        const char *x = prevStart, *y = prevStart;
        while (*x == ' ' || *x == '\t') x++;
        while (*y && *y != '\n') y++;
        while (y > x && (y[-1] == ' ' || y[-1] == '\t' || y[-1] == '\r')) y--;
        if (strncmp(x, "ret ", 4) == 0 && y > x + 4 && y[-1] == ';') {
            snprintf(out, n, "delete line %d: the `ret` of line %d returns first, so this one is never reached.",
                     line, prevLine);
            return true;
        }
    }
    /* the innermost `loop` before the function's own line */
    for (int i = nOpen - 1; i >= 0; i--) {
        const char *x = opener[i];
        while (*x == ' ' || *x == '\t') x++;
        if (strncmp(x, "loop", 4) == 0 && (x[4] == ' ' || x[4] == '{')) {
            snprintf(out, n, "a bare `ret;` leaves the function, and this one returns a value: for the loop's next "
                     "turn, line %d is `continue;`, and `break;` leaves the loop.", line);
            return true;
        }
        if (strncmp(x, "fn ", 3) == 0 || strncmp(x, "export ", 7) == 0 || strncmp(x, "type ", 5) == 0 ||
            strncmp(x, "@", 1) == 0)
            return false;
    }
    return false;
}

/* ret [expr] ;  ->  AST_RETURN (mirrors rea parseReturn).
 *
 * Three contract/tuple-aware shapes (MILESTONE 3), matching translate.c:
 *   - tuple-return fn: `ret (a,b);`  -> per-slot writes + [post] + `return;`
 *   - @post on a value fn: `ret e;`  -> `let __aether_post_N: T; __aether_post_N = e;
 *     <post guard, its `result` renamed>; return __aether_post_N;` (D84)
 *   - otherwise: a plain AST_RETURN. */
AST *parseRet(AetherParser *p) {
    int line = p->current.line;

    /* Tuple-return function: `ret (a, b);`. */
    if (p->currentTupleSig && p->currentTupleSig->itemCount > 0) {
        aetherAdvance(p); /* consume 'ret' */
        if (p->current.type == REA_TOKEN_LEFT_PAREN) {
            return parseTupleReturn(p, line);
        }
        return parseTupleForwardReturn(p, line);
    }

    aetherAdvance(p); /* consume 'ret' */

    /* Return object-init: `ret T { f: v, ... };`. The rewriter lowers this to a
     * temp-object pattern (translateReturnObjectInitLine). Detect `IDENT {` -- the
     * only place `{` follows an identifier in expression position is an object
     * literal -- and build the temp/return splice. Not applied when a @post guard
     * is active (the rewriter stages those differently); fall through then. */
    if (p->current.type == REA_TOKEN_IDENTIFIER && !p->currentPostExpr) {
        ReaToken save = p->current;
        int savedHead = p->queueHead, savedCount = p->queueCount;
        ReaToken q0 = p->queue[0], q1 = p->queue[1], q2 = p->queue[2];
        ReaLexer savedLexer = p->lexer;
        aetherAdvance(p); /* tentatively consume the identifier */
        bool isObjInit = (p->current.type == REA_TOKEN_LEFT_BRACE);
        /* restore to the identifier */
        p->lexer = savedLexer;
        p->queueHead = savedHead; p->queueCount = savedCount;
        p->queue[0] = q0; p->queue[1] = q1; p->queue[2] = q2;
        p->current = save;
        if (isObjInit) {
            return buildReturnObjectInit(p, line);
        }
    }

    AST *value = NULL;
    if (p->current.type != REA_TOKEN_SEMICOLON && p->current.type != REA_TOKEN_RIGHT_BRACE &&
        p->current.type != REA_TOKEN_EOF) {
        value = parseExpr(p);
        /* `ret x + ;` used to return nil from a `-> Int` function, exit 0. */
        if (!value) aetherReportMissingExpr(p, "after 'ret'");
        else aetherWarnTextTemplateValue(p, value, line);
        /* `ret n * 2;` in a `-> Void` function: the value was dropped. FLOW-002's
         * mirror, an error since D128. */
        bool voidCall = false; /* `ret show();` with `show` Void: TYPE-001's already */
        if (value && value->type == AST_PROCEDURE_CALL && !value->left && value->token && value->token->value) {
            const char *rt = p->funcReturns ? bindingTableGet(p->funcReturns, value->token->value,
                                                              strlen(value->token->value))
                                            : NULL;
            voidCall = (rt && strcmp(rt, "Void") == 0) || aetherCallIsKnownVoid(value);
        }
        if (value && !voidCall && !p->forwardScan && p->functionDepth > 0 && p->currentFunctionType == TYPE_VOID)
            aetherSemanticReportCoded("FLOW-002", "function", line,
                                      "this function returns nothing (`-> Void`), so `ret` takes no value: write "
                                      "`ret;`, or declare the type it returns.", 1);
    } else if (p->currentFunctionType != TYPE_VOID) {
        /* Empty `ret;` in a non-Void function. Route through the coded path so the
         * diagnostic carries a code (FLOW-002) + guide pointer, matching its
         * FLOW-001 fallthrough sibling instead of a raw uncoded stderr line. */
        char bareHint[240];
        reportAetherAstError(aetherSemanticGetSourcePath(), line, "function",
                             "return requires a value.",
                             aetherBareRetHint(line, bareHint, sizeof(bareHint))
                                 ? bareHint
                                 : "supply a value: `ret <expr>;` (a non-Void function must "
                                   "return a value), or declare the function `-> Void`.");
        p->hadError = true;
    }
    if (value && aetherTailRejectJuxtaposed(p)) {
        freeAST(value);
        return NULL;
    }
    if (p->current.type == REA_TOKEN_SEMICOLON) {
        aetherAdvance(p);
    }
    if (p->hadError) return NULL;

    /* `ret src + other;` -- array concat/append in return position needs a
     * statement position to splice its lowering into (see
     * buildReturnArrayConcat). Under a @post guard the same lowering runs, but
     * staged into the per-ret temp ahead of the guard, in the branch just below. */
    if (value && !p->currentPostExpr && returnArrayConcatNeedsLowering(p, value)) {
        return buildReturnArrayConcat(p, value, line, NULL, NULL);
    }

    /* @post on a value-returning function: stage the value in a per-ret temp,
     * check the guard with its `result` renamed to that temp, then return it.
     * The temp is the front end's own (D84): until 2026-10-24 this staged into
     * the engine's implicit `result` local, which shadowed every user name
     * `result` (a global, a parameter) inside every value-returning function. */
    if (p->currentPostExpr && value) {
        /* Captured up front: the concat lowering below consumes (frees) `value`,
         * and the `return` tail still needs the returned type. */
        VarType resultVt = value->var_type;
        char postName[64];
        snprintf(postName, sizeof(postName), "__aether_post_%d", p->nextObjLitId++);
        AST *decl = p->currentReturnTypeName
                        ? buildTypedLetDecl(postName, p->currentReturnTypeName, NULL, line)
                        : NULL;
        if (!decl) {
            reportAetherAstError(aetherSemanticGetSourcePath(), line, "contract",
                                 "@post needs the function's declared return type to check `result`.",
                                 NULL);
            p->hadError = true;
            freeAST(value);
            return NULL;
        }
        AST *outer;
        if (returnArrayConcatNeedsLowering(p, value)) {
            /* `@post ... ret a + b;` -- lower the concat into a temp first, then
             * stage that into the per-ret temp, so the guard sees the finished
             * array rather than a raw `+` the VM has no operator for. */
            outer = buildReturnArrayConcat(p, value, line, postName, NULL);
            if (!outer) { freeAST(decl); return NULL; }
            addChild(outer, NULL); /* grow by one slot: the decl goes first */
            for (int i = outer->child_count - 1; i > 0; i--) {
                outer->children[i] = outer->children[i - 1];
            }
            outer->children[0] = decl;
            decl->parent = outer;
        } else {
            outer = newASTNode(AST_COMPOUND, NULL);
            outer->i_val = 1; /* splice into the surrounding block */
            addChild(outer, decl);
            AST *stage = buildSimpleAssign(postName, value, line);
            addChild(outer, stage);
            /* W4-47: `ret new T { f: xs };` / `ret [xs];` staged into the temp. */
            int rank = aetherTypeNameIsArray(p->currentReturnTypeName)
                           ? aetherTypeNameRank(p->currentReturnTypeName) : -1;
            aetherEmitLiteralUnalias(p, outer, stage->left, value, rank, line);
        }
        /* The guard text is re-parsed by a detached sub-parser: the binding
         * types the temp there (`result.field`, the comparability check). */
        bindingTableSet(p->bindings, postName, p->currentReturnTypeName);
        char *rewritten = aetherRewriteResultRefs(p->currentPostExpr, postName);
        AST *guard = rewritten ? buildContractGuard(p, rewritten, "post",
                                                    p->currentFunctionName, line)
                               : NULL;
        free(rewritten);
        if (!guard) { freeAST(outer); return NULL; }
        addChild(outer, guard);
        Token *retTok = newToken(TOKEN_RETURN, "return", line, 0);
        AST *ret = newASTNode(AST_RETURN, retTok);
        setLeft(ret, buildVarRef(postName, resultVt, line));
        setTypeAST(ret, resultVt);
        addChild(outer, ret);
        return outer;
    }

    /* D139: a Void function's @post was checked at its closing brace only, so
     * a method that left through `ret;` let any state through. The guard goes
     * before each bare `ret;` too, as before the closing brace. */
    if (p->currentPostExpr && !value && p->currentFunctionType == TYPE_VOID && p->functionDepth > 0) {
        AST *guard = buildContractGuard(p, p->currentPostExpr, "post", p->currentFunctionName, line);
        if (!guard) return NULL;
        AST *outer = newASTNode(AST_COMPOUND, NULL);
        outer->i_val = 1; /* splice into the surrounding block */
        addChild(outer, guard);
        Token *retTok = newToken(TOKEN_RETURN, "return", line, 0);
        addChild(outer, newASTNode(AST_RETURN, retTok));
        return outer;
    }

    /* W4-47: `ret new T { f: xs };` / `ret [xs];` -- the literal shares xs's
     * storage with the caller's copy (xs may be a field or a global). Bind it
     * to a temp first, un-alias the temp's parts, then return the temp; the
     * literal is the whole returned expression, so evaluation order holds. */
    if (value && p->currentReturnTypeName && p->functionDepth > 0 &&
        (value->type == AST_ARRAY_LITERAL || (value->type == AST_NEW && value->extra))) {
        char tempName[64];
        snprintf(tempName, sizeof(tempName), "__aether_retlit_%d", p->nextObjLitId);
        int rank = aetherTypeNameIsArray(p->currentReturnTypeName)
                       ? aetherTypeNameRank(p->currentReturnTypeName) : -1;
        AST *tmpRef = buildVarRef(tempName, TYPE_UNKNOWN, line);
        AST *steps = newASTNode(AST_COMPOUND, NULL);
        aetherEmitLiteralUnalias(p, steps, tmpRef, value, rank, line);
        VarType vt = TYPE_UNKNOWN;
        AST *typeNode = steps->child_count > 0
                            ? buildTypeNodeFromName(p->currentReturnTypeName,
                                                    strlen(p->currentReturnTypeName), line, &vt)
                            : NULL;
        freeAST(tmpRef);
        if (typeNode) {
            p->nextObjLitId++;
            AST *outer = newASTNode(AST_COMPOUND, NULL);
            outer->i_val = 1; /* splice into the surrounding block */
            AST *decl = newASTNode(AST_VAR_DECL, NULL);
            addChild(decl, buildVarRef(tempName, vt, line));
            setLeft(decl, value);
            setRight(decl, typeNode);
            setTypeAST(decl, vt);
            addChild(outer, decl);
            for (int i = 0; i < steps->child_count; i++) {
                addChild(outer, steps->children[i]);
                steps->children[i] = NULL;
            }
            steps->child_count = 0;
            freeAST(steps);
            Token *retTok = newToken(TOKEN_RETURN, "return", line, 0);
            AST *ret = newASTNode(AST_RETURN, retTok);
            setLeft(ret, buildVarRef(tempName, vt, line));
            setTypeAST(ret, vt);
            addChild(outer, ret);
            return outer;
        }
        freeAST(steps);
    }

    Token *retTok = newToken(TOKEN_RETURN, "return", line, 0);
    AST *node = newASTNode(AST_RETURN, retTok);
    setLeft(node, value);
    setTypeAST(node, value ? value->var_type : TYPE_VOID);
    return node;
}

/* Inject the loop post-step before every `continue` in a range-loop body.
 * `loop i in a..b` lowers to a while whose post-increment is the last body
 * statement, so a bare `continue` would jump straight to the condition, skip the
 * increment, and spin forever. Rewrite each `continue` to `{ post; continue; }`.
 *
 * Stop at nested loop and routine nodes: a `continue` inside them belongs to
 * that inner loop, not to this one. This is exact, not heuristic -- an inner
 * range/foreach loop has already been lowered to AST_WHILE (with its own
 * post-step spliced in) by the time the outer body is rewritten, so descending
 * into it would re-wrap the inner `continue` and advance every enclosing
 * counter too (`loop i in 0..3 { loop j in 0..3 { if j == 1 { continue; } ... } }`
 * used to bump `i` on every inner `continue`). Descend through everything else,
 * including if/match/case, which do not own `continue`. */
static AST *aetherRewriteContinueWithPost(AST *node, AST *postStmt) {
    if (!node || astNoRoomFor(node)) return NULL;
    switch (node->type) {
        case AST_WHILE:
        case AST_REPEAT:
        case AST_FOR_TO:
        case AST_FOR_DOWNTO:
        case AST_FUNCTION_DECL:
        case AST_PROCEDURE_DECL:
            return node;
        default:
            break;
    }
    if (node->type == AST_CONTINUE) {
        AST *comp = newASTNode(AST_COMPOUND, NULL);
        addChild(comp, copyAST(postStmt));
        addChild(comp, newASTNode(AST_CONTINUE, NULL));
        return comp;
    }
    /* Reattach parent links on every splice: when a CONTINUE child is replaced
     * by the new COMPOUND above, plain slot assignment would leave the
     * compound's parent NULL, orphaning the copied post-statement from the
     * scope chain -- rea semantic's upward walk then can't see the loop
     * variable's decl and reports a bogus SCOPE-001 whenever the same name is
     * bound anywhere else in the program. */
    if (astOwnLeft(node)) {
        node->left = aetherRewriteContinueWithPost(node->left, postStmt);
        if (node->left) node->left->parent = node;
    }
    node->right = aetherRewriteContinueWithPost(node->right, postStmt);
    if (node->right) node->right->parent = node;
    node->extra = aetherRewriteContinueWithPost(node->extra, postStmt);
    if (node->extra) node->extra->parent = node;
    for (int i = 0; i < node->child_count; i++) {
        if (node->children[i]) {
            node->children[i] = aetherRewriteContinueWithPost(node->children[i], postStmt);
            if (node->children[i]) node->children[i]->parent = node;
        }
    }
    return node;
}

/* Parse a range bound expression up to (but not consuming) the AE_TOKEN_DOTDOT
 * or the body-opening '{'. Bounds may be arbitrary expressions (numbers,
 * identifiers, calls, arithmetic), so reuse the full expression parser, stopping
 * the precedence ladder at the range/brace boundary. The expression parser
 * naturally stops at '{' and AE_TOKEN_DOTDOT (neither is an operator it
 * recognizes), so a plain parseExpr() call suffices. */

/* NAME in LOW..HIGH { body }  (the loop/for keyword is consumed by the caller)
 *
 * The rewriter lowers both `loop i in a..b` and `for i in a..b` to a C-style
 * half-open for loop
 *     for (int i = LOW; i < HIGH; i = i + 1) { body }
 * which rea's parseFor turns into:
 *     COMPOUND[ init-var-decl,
 *               WHILE(cond: i < HIGH,
 *                     body: COMPOUND[ body-block, post-expr-stmt ]) ]
 * We reproduce that exact structure so output matches rea's own for loop.
 *
 * The range operator is now a real AE_TOKEN_DOTDOT token (the aetherAdvance()
 * tokenizer reconstructs it despite the shared Rea lexer folding the dots), so
 * both bounds are parsed straight from the token stream as expressions -- no
 * raw-source-span workaround. Handles numeric and identifier bounds uniformly. */
/* Compile-time integer literal test: `3`, or `-3` as unary minus over a
 * literal. Used to pick the `step` comparison direction statically. */
static bool aetherConstIntValue(const AST *node, long *out) {
    if (!node || astNoRoomFor(node)) return false;
    if (node->type == AST_NUMBER && node->token && node->token->value &&
        !isRealType(node->var_type)) {
        char *end = NULL;
        long v = strtol(node->token->value, &end, 0);
        if (end && end != node->token->value && *end == '\0') { *out = v; return true; }
        return false;
    }
    if (node->type == AST_UNARY_OP && node->token && node->token->type == TOKEN_MINUS && node->left) {
        long inner;
        if (aetherConstIntValue(node->left, &inner)) { *out = -inner; return true; }
    }
    return false;
}

static AST *buildBinOp(TokenType tt, const char *lex, AST *l, AST *r, VarType vt, int line) {
    Token *tok = newToken(tt, lex, line, 0);
    AST *bin = newASTNode(AST_BINARY_OP, tok);
    setLeft(bin, l);
    setRight(bin, r);
    setTypeAST(bin, vt);
    return bin;
}

/* `int NAME = init;` -- the loop counter shape rea parseFor emits. */
static AST *buildIntCounterDecl(const char *name, AST *init, int line) {
    AST *initVar = buildVarRef(name, TYPE_INT64, line);
    Token *intTypeTok = newToken(TOKEN_IDENTIFIER, "int", line, 0);
    AST *intTypeNode = newASTNode(AST_TYPE_IDENTIFIER, intTypeTok);
    setTypeAST(intTypeNode, TYPE_INT64);
    AST *decl = newASTNode(AST_VAR_DECL, NULL);
    addChild(decl, initVar);
    setLeft(decl, init);
    setRight(decl, intTypeNode);
    setTypeAST(decl, TYPE_INT64);
    return decl;
}

/* `NAME = NAME + delta;` as an expression statement; `delta` ownership transfers. */
static AST *buildCounterPost(const char *name, AST *delta, int line) {
    AST *addExpr = buildBinOp(TOKEN_PLUS, "+", buildVarRef(name, TYPE_UNKNOWN, line), delta,
                              promoteIntegralBinaryType(TYPE_UNKNOWN, TYPE_INT64), line);
    Token *assignTok = newToken(TOKEN_ASSIGN, "=", line, 0);
    AST *postAssign = newASTNode(AST_ASSIGN, assignTok);
    setLeft(postAssign, buildVarRef(name, TYPE_UNKNOWN, line));
    setRight(postAssign, addExpr);
    setTypeAST(postAssign, TYPE_UNKNOWN);
    AST *postStmt = newASTNode(AST_EXPR_STMT, postAssign->token);
    setLeft(postStmt, postAssign);
    return postStmt;
}

/* Typed `let NAME: TypeName = init;` (the explicitly typed binding shape
 * parseLetDeclAfterKeyword emits). `init` ownership transfers. */
AST *buildTypedLetDecl(const char *name, const char *typeName, AST *init, int line) {
    VarType vt = TYPE_UNKNOWN;
    AST *typeNode = buildTypeNodeFromName(typeName, strlen(typeName), line, &vt);
    if (!typeNode) { if (init) freeAST(init); return NULL; }
    AST *decl = newASTNode(AST_VAR_DECL, NULL);
    addChild(decl, buildVarRef(name, vt, line));
    setLeft(decl, init);
    setRight(decl, typeNode);
    setTypeAST(decl, vt);
    aetherAstRegisterExplicitTypedDecl(decl);
    return decl;
}

/* `loop NAME in COLLECTION { BODY }` -- iterate an array (`T[]`), a `Text`
 * (one character at a time) or a TOON array node (`ToonNode`). Lowers to the
 * same index-loop shape the range form uses, with the element bound at the
 * top of every iteration:
 *
 *     [let __aether_seq_N: T[] = COLLECTION;]   -- only when COLLECTION is not
 *                                                  a plain variable/field/index
 *     int __aether_i_N = 0;
 *     while (__aether_i_N < length(seq)) {       -- toon_len for a ToonNode
 *         let NAME: T = seq[__aether_i_N];       -- toon_at for a ToonNode
 *         BODY
 *         __aether_i_N = __aether_i_N + 1;
 *     }
 *
 * The element type comes from the collection's inferred Aether type, which is
 * why the collection must be something the parser can type: a typed binding,
 * a call with a declared return type, a literal, or a value reached through a
 * record (`o.f`, `o.inner.f`, `self.f`, `items[i].f`, `o.inner.m()`), typed
 * the way a slice's base is (aetherInferSliceBaseTypeName). `continue` still
 * advances the index (the post-statement is spliced ahead of it, as in the
 * range loop). A row of a nested array binds through the same un-alias step a
 * `let row: Int[] = table[i];` gets, so writing to the loop variable never
 * writes through to the collection. The variable's type is registered before
 * the body is parsed so `NAME.field` and `let x = NAME;` infer inside it. */
static AST *parseForeach(AetherParser *p, const char *name, AST *coll, int line,
                         AetherLoopBodyFn bodyFn, void *bodyCtx) {
    /* The slice resolver: inferLetTypeName first, so every collection it typed
     * keeps its type, then a field reached through a record. A field used to
     * have no name here, so `loop x in o.items` was "cannot infer the type of
     * the collection" while the same field bound to a typed local looped. */
    char *collType = aetherCollectionTypeName(p, coll);
    /* D68: `loop k in m` visits a snapshot of the keys, in insertion order. */
    if (collType && aetherTypeNameIsMap(collType)) {
        bool intKeys = aetherMapTypeHasIntKeys(collType); /* D121 */
        Token *kt = newToken(TOKEN_IDENTIFIER, intKeys ? "aether_map_int_keys" : "aether_map_keys", line, 0);
        AST *keysCall = newASTNode(AST_PROCEDURE_CALL, kt);
        freeToken(kt);
        addChild(keysCall, coll);
        setTypeAST(keysCall, TYPE_ARRAY);
        coll = keysCall;
        free(collType);
        collType = strdup(intKeys ? "Int[]" : "Text[]");
    }
    char elemBuf[128];
    const char *elemType = NULL;
    bool isToon = false;
    if (collType) {
        size_t n = strlen(collType);
        if (aetherTypeNameIsArray(collType)) {
            if (n > 2 && n - 2 < sizeof(elemBuf)) {
                memcpy(elemBuf, collType, n - 2);
                elemBuf[n - 2] = '\0';
                elemType = elemBuf;
            }
        } else if (strcmp(collType, "Text") == 0 || strcmp(collType, "String") == 0) {
            elemType = "Text";
        } else if (strcmp(collType, "ToonNode") == 0) {
            elemType = "ToonNode";
            isToon = true;
        }
    }
    if (!elemType) {
        char detail[256];
        if (collType) {
            snprintf(detail, sizeof(detail),
                     "cannot iterate over a value of type %s with `loop %s in ...`; the "
                     "collection must be an array (`T[]`), a `Text`, or a `ToonNode` array.",
                     collType, name);
            char countHint[120];
            snprintf(countHint, sizeof(countHint), "to count, write `loop %.40s in 0..n { ... }`.", name);
            reportAetherAstError(aetherSemanticGetSourcePath(), line, "parser", detail,
                                 strcmp(collType, "Int") == 0 ? countHint : NULL);
        } else {
            /* The two untyped bases a slice also names (buildArraySlice): a
             * field the record type does not declare, and a bare field name
             * in a method. */
            char *fieldOwner = aetherSliceBaseMissingFieldOwner(p, coll);
            const char *collName = (coll->type == AST_VARIABLE && coll->token)
                                       ? coll->token->value : NULL;
            if (fieldOwner) {
                /* Not a "declaration" error: the detail's wording codes it FIELD-002. */
                snprintf(detail, sizeof(detail), "Unknown field '%s' on type '%s'.",
                         coll->token->value, fieldOwner);
                reportAetherAstError(aetherSemanticGetSourcePath(), line, "field", detail,
                                     "check the field name against the `type` declaration.");
            } else if (collName && aetherIsEnclosingTypeField(p, collName)) {
                char hint[160];
                snprintf(detail, sizeof(detail),
                         "cannot infer the type of the collection in `loop %s in %s`.",
                         name, collName);
                snprintf(hint, sizeof(hint),
                         "a field of the enclosing type is written `self.%s`: write "
                         "`loop %s in self.%s { ... }`.", collName, name, collName);
                reportAetherAstError(aetherSemanticGetSourcePath(), line, "declaration",
                                     detail, hint);
            } else if (coll->type == AST_ARRAY_LITERAL ||
                       (coll->type == AST_PROCEDURE_CALL && coll->child_count == 1 && coll->children[0] &&
                        coll->children[0]->type == AST_ARRAY_LITERAL && coll->token && coll->token->value &&
                        (!strcmp(coll->token->value, "iter") || !strcmp(coll->token->value, "into_iter") ||
                         !strcmp(coll->token->value, "iter_mut") || !strcmp(coll->token->value, "to_vec")))) {
                /* An array literal is never inferred (the inference policy),
                 * here as in `let xs = [1, 2];`: name the binding to write.
                 * Rust's `for lvl in ["ERROR", "WARN"].iter()` too: it was
                 * told `let items: Int[] = ...;` (a model tester's Rust
                 * series, walked ahead of round 1131). */
                const char *iterCall = coll->type == AST_ARRAY_LITERAL ? NULL : coll->token->value;
                char *elem = aetherArrayLiteralElementHint(p, iterCall ? coll->children[0] : coll);
                char hint[520];
                /* the literal as written, when the line holds it whole: a
                 * model that took `[...]` as written lost the values (the
                 * benchmark's archived first attempts, walked 2026-12-08) */
                const char *src = aetherGetLastSource();
                const char *ls = src ? hintLineAt(src, line) : NULL;
                /* `for x in [3, 4]` was quoted as `loop x in [...]` (the
                 * campaign, 2026-12-17): the keyword as written. */
                const char *kw = "loop";
                if (ls) {
                    const char *k = ls;
                    while (*k == ' ' || *k == '\t') k++;
                    if (!strncmp(k, "for ", 4)) kw = "for";
                }
                snprintf(detail, sizeof(detail),
                         "cannot infer the type of the array literal in `%s %s in [...]`.",
                         kw, name);
                const char *lit0 = NULL, *lit1 = NULL;
                if (ls) {
                    const char *le = strchr(ls, '\n');
                    if (!le) le = ls + strlen(ls);
                    const char *in = NULL;
                    for (const char *c = ls; c + 4 < le && !in; c++)
                        if (!strncmp(c, " in [", 5)) in = c + 4;
                    int depth = 0;
                    for (const char *c = in; c && c < le; c++) {
                        if (*c == '"') {
                            for (c++; c < le && *c != '"'; c++)
                                if (*c == '\\' && c + 1 < le) c++;
                            continue;
                        }
                        if (*c == '[') depth++;
                        else if (*c == ']' && --depth == 0) {
                            lit0 = in;
                            lit1 = c + 1;
                            break;
                        }
                    }
                    if (lit0 && lit1 - lit0 > 240) lit0 = NULL;
                }
                char lead[64] = "bind it";
                if (iterCall) snprintf(lead, sizeof(lead), "leave out `.%s()` and bind the list", iterCall);
                if (lit0)
                    snprintf(hint, sizeof(hint),
                             "%s to a typed `let` first: `let items: %s[] = %.*s;`, then "
                             "write `loop %s in items { ... }`.", lead, elem ? elem : "Int", (int)(lit1 - lit0), lit0,
                             name);
                else
                    snprintf(hint, sizeof(hint),
                             "%s to a typed `let` first: `let items: %s[] = [...];`, then "
                             "write `loop %s in items { ... }`.", lead, elem ? elem : "Int", name);
                free(elem);
                reportAetherAstError(aetherSemanticGetSourcePath(), line, "declaration", detail,
                                     hint);
            } else if (coll->type == AST_PROCEDURE_CALL && coll->token && coll->token->value &&
                       strcmp(coll->token->value, "range") == 0 &&
                       !aetherAstIsTopLevelUserFunction("range")) {
                /* Python's range(): a typed `let` would not help, the callee
                 * does not exist. */
                char hint[160];
                snprintf(detail, sizeof(detail), "identifier 'range' not in scope.");
                snprintf(hint, sizeof(hint),
                         "Aether has no range(): write `loop %s in 0..n { ... }` (n is excluded).",
                         name);
                reportAetherAstError(aetherSemanticGetSourcePath(), line, "scope", detail, hint);
            } else if (coll->type == AST_PROCEDURE_CALL && coll->token && coll->token->value &&
                       strcmp(coll->token->value, "zip") == 0 &&
                       !aetherAstIsTopLevelUserFunction("zip")) {
                /* Swift's and Python's zip(a, b): "bind it to a typed `let`"
                 * would not help either (walked ahead of round 612). */
                const char *za = "a", *zb = "b";
                if (coll->child_count == 2 && coll->children[0] && coll->children[1] &&
                    coll->children[0]->type == AST_VARIABLE && coll->children[0]->token &&
                    coll->children[1]->type == AST_VARIABLE && coll->children[1]->token &&
                    strlen(coll->children[0]->token->value) < 40 &&
                    strlen(coll->children[1]->token->value) < 40) {
                    za = coll->children[0]->token->value;
                    zb = coll->children[1]->token->value;
                }
                char hint[300];
                snprintf(detail, sizeof(detail), "identifier 'zip' not in scope.");
                snprintf(hint, sizeof(hint),
                         "Aether has no zip: loop over the positions, `loop i in 0..min(length(%s), "
                         "length(%s)) { let x = %s[i]; let y = %s[i]; ... }`.", za, zb, za, zb);
                reportAetherAstError(aetherSemanticGetSourcePath(), line, "scope", detail, hint);
            } else if (coll->type == AST_VARIABLE && collName && !p->forwardScan &&
                       !bindingTableGet(p->bindings, collName, strlen(collName)) &&
                       !aetherAstIsTopLevelUserFunction(collName)) {
                /* A name that is not in scope at all: say so, not "infer". */
                snprintf(detail, sizeof(detail), "identifier '%s' not in scope.", collName);
                char undeclHint[2400];
                bool hasHint = aetherUndeclaredAssignHint(p, collName, line, undeclHint, sizeof(undeclHint));
                reportAetherAstError(aetherSemanticGetSourcePath(), line, "scope", detail,
                                     hasHint ? undeclHint : NULL);
            } else {
                snprintf(detail, sizeof(detail),
                         "cannot infer the type of the collection in `loop %s in ...`.", name);
                /* C++'s and Java's bare field in a method, `loop x in cells[r]`
                 * or `loop k in keys(items)`: the field is `self.cells` (a
                 * model tester's C++ series, walked ahead of round 630). */
                const AST *base = coll;
                for (int k = 0; base && k < 4 && base->type != AST_VARIABLE; k++)
                    base = base->type == AST_ARRAY_ACCESS ? base->left
                         : (base->type == AST_PROCEDURE_CALL && base->child_count == 1) ? base->children[0]
                         : NULL;
                const char *bn = base && base->type == AST_VARIABLE && base->token ? base->token->value : NULL;
                char fieldHint[200] = "";
                if (bn && strlen(bn) < 40 && p->currentClassName && p->fieldTypes &&
                    !(p->bindings && bindingTableGet(p->bindings, bn, strlen(bn)))) {
                    char key[128];
                    snprintf(key, sizeof(key), "%s.%s", p->currentClassName, bn);
                    if (bindingTableGet(p->fieldTypes, key, strlen(key)))
                        snprintf(fieldHint, sizeof(fieldHint),
                                 "`%s` is this record's field: in a method it is `self.%s`.", bn, bn);
                }
                reportAetherAstError(aetherSemanticGetSourcePath(), line, "declaration", detail,
                                     fieldHint[0] ? fieldHint
                                     : "bind it to a typed `let` first, for example "
                                       "`let items: Int[] = ...;`, then loop over `items`.");
            }
            free(fieldOwner);
        }
        p->hadError = true;
        free(collType);
        freeAST(coll);
        return NULL;
    }

    int id = p->nextLoopId++;
    char idxName[48], seqName[48];
    snprintf(idxName, sizeof(idxName), "__aether_i_%d", id);
    AST *outer = newASTNode(AST_COMPOUND, NULL);
    AST *seqProto;                 /* the collection reference, copied at each use */
    bool hoisted = !aetherIsLValueChain(coll);
    if (hoisted) {
        snprintf(seqName, sizeof(seqName), "__aether_seq_%d", id);
        AST *seqDecl = buildTypedLetDecl(seqName, collType, coll, line);
        if (!seqDecl) { p->hadError = true; free(collType); freeAST(outer); return NULL; }
        addChild(outer, seqDecl);
        if (p->bindings) bindingTableSet(p->bindings, seqName, collType);
        seqProto = buildVarRef(seqName, TYPE_UNKNOWN, line);
    } else {
        seqProto = coll;
    }
    if (p->bindings) bindingTableSet(p->bindings, name, elemType);

    AST *body = bodyFn ? bodyFn(p, bodyCtx) : parseBlock(p);
    if (!body) {
        if (!p->hadError) {
            reportAetherAstError(aetherSemanticGetSourcePath(), line, "parser",
                                 "expected '{' to open loop body.", NULL);
        }
        p->hadError = true;
        free(collType);
        freeAST(outer);
        freeAST(seqProto);
        return NULL;
    }
    /* D86: a collection walked in place may not be changed by the body; the
     * semantic pass checks it once nested functions are lifted (LOOP-001). A
     * quantifier's body is an expression and cannot write. */
    if (!hoisted && !bodyFn && !p->forwardScan && !p->detachedText) {
        aetherAstRegisterForeach(body, seqProto, name, collType, elemType, line);
    }

    AST *lenCall;
    AST *elem;
    if (isToon) {
        Token *lenTok = newToken(TOKEN_IDENTIFIER, "YyjsonGetLength", line, 0);
        lenCall = newASTNode(AST_PROCEDURE_CALL, lenTok);
        addChild(lenCall, copyAST(seqProto));
        setTypeAST(lenCall, TYPE_INTEGER);
        aetherAstRegisterCallSurfaceName(lenCall, "toon_len");
        Token *atTok = newToken(TOKEN_IDENTIFIER, "YyjsonGetIndex", line, 0);
        elem = newASTNode(AST_PROCEDURE_CALL, atTok);
        addChild(elem, copyAST(seqProto));
        addChild(elem, buildVarRef(idxName, TYPE_UNKNOWN, line));
        setTypeAST(elem, TYPE_INT64);
        aetherAstRegisterCallSurfaceName(elem, "toon_at");
    } else {
        lenCall = buildLengthCall(seqProto, line);
        elem = newASTNode(AST_ARRAY_ACCESS, NULL);
        setLeft(elem, copyAST(seqProto));
        addChild(elem, buildVarRef(idxName, TYPE_UNKNOWN, line));
        setTypeAST(elem, TYPE_UNKNOWN);
    }
    AST *elemDecl = buildTypedLetDecl(name, elemType, elem, line);
    aetherAstRegisterLoopElemDecl(elemDecl);
    if (!elemDecl) {
        p->hadError = true;
        free(collType);
        freeAST(outer);
        freeAST(seqProto);
        freeAST(lenCall);
        freeAST(body);
        return NULL;
    }

    AST *innerBody = newASTNode(AST_COMPOUND, NULL);
    addChild(innerBody, elemDecl);
    if (aetherTypeNameIsArray(elemType)) {
        AST *elemRef = buildVarRef(name, TYPE_UNKNOWN, line);
        addChild(innerBody, buildArrayUnaliasStmtRank(elemRef, aetherTypeNameRank(elemType), line));
        freeAST(elemRef);
    }
    addChild(innerBody, body);

    AST *postStmt = buildCounterPost(idxName, buildIntLiteral(1, line), line);
    innerBody = aetherRewriteContinueWithPost(innerBody, postStmt);
    AST *whileBody = newASTNode(AST_COMPOUND, NULL);
    addChild(whileBody, innerBody);
    addChild(whileBody, postStmt);
    AST *cond = buildBinOp(TOKEN_LESS, "<", buildVarRef(idxName, TYPE_UNKNOWN, line), lenCall,
                           TYPE_BOOLEAN, line);
    AST *whileNode = newASTNode(AST_WHILE, NULL);
    setLeft(whileNode, cond);
    setRight(whileNode, whileBody);
    addChild(outer, buildIntCounterDecl(idxName, buildIntLiteral(0, line), line));
    addChild(outer, whileNode);

    freeAST(seqProto); /* every use above was a copy */
    free(collType);
    return outer;
}

/* `loop NAME in LOW..HIGH [step DELTA] { BODY }` (also spelled `for`), or the
 * foreach form `loop NAME in COLLECTION { BODY }` (parseForeach). The range
 * lowers to the C-for shape rea parseFor emits:
 *
 *     int NAME = LOW;
 *     [int __aether_step_N = DELTA;]   -- a non-literal step is evaluated once
 *     while (NAME < HIGH) { BODY; NAME = NAME + DELTA; }
 *
 * A negative literal step flips the comparison to `NAME > HIGH`; a step whose
 * sign is only known at run time tests both directions
 * (`(s > 0 && NAME < HIGH) || (s < 0 && NAME > HIGH)`), so the loop never
 * runs away in the wrong direction. A literal `step 0` is rejected. */
/* copyAST(high) for the runtime-step form's second test, registered like the
 * original so both read as a range bound. */
static AST *aetherAstRegisteredRangeBoundCopy(AST *high) {
    AST *copy = copyAST(high);
    aetherAstRegisterRangeBound(copy);
    return copy;
}

AST *parseLoopRange(AetherParser *p) {
    return parseLoopRangeWith(p, NULL, NULL);
}

/* The loop header shared by `loop`/`for` and the quantifiers (D58): with a
 * `bodyFn`, the header ends at `:` instead of `{` and bodyFn parses what
 * follows into the loop body (aetherParseQuantifier). */
AST *parseLoopRangeWith(AetherParser *p, AetherLoopBodyFn bodyFn, void *bodyCtx) {
    const ReaTokenType opener = bodyFn ? REA_TOKEN_COLON : REA_TOKEN_LEFT_BRACE;
    if (!bodyFn && aetherReportLoopHeader(p, p->current.start && p->current.type == REA_TOKEN_LEFT_PAREN
                                                 ? p->current.start : NULL))
        return NULL;
    if (!aetherTokenIsIdentifierLike(&p->current)) {
        /* `for (const p of ps)`, JavaScript's loop over a list: no hint (a
         * model tester's JavaScript series). */
        bool ofLoop = false;
        if (p->current.start && (p->current.type == REA_TOKEN_LEFT_PAREN ||
                                 isAetherKeyword(&p->current, "const") || isAetherKeyword(&p->current, "let"))) {
            for (const char *c = p->current.start; *c && *c != '\n' && *c != '{'; c++)
                if (c[0] == ' ' && c[1] == 'o' && c[2] == 'f' && c[3] == ' ') { ofLoop = true; break; }
        }
        /* The header as written, `for (const line of lines)`: `loop line in
         * lines {`; `for (const [name, rev] of top)` destructures, which a
         * loop header cannot (a model tester's TypeScript series, walked
         * ahead of round 696). */
        char ofHint[320] = "";
        if (ofLoop) {
            const char *c = p->current.start;
            if (*c == '(') c++;
            while (*c == ' ') c++;
            if (strncmp(c, "const ", 6) == 0) c += 6;
            else if (strncmp(c, "let ", 4) == 0) c += 4;
            else if (strncmp(c, "var ", 4) == 0) c += 4;
            while (*c == ' ') c++;
            const char *n0 = c, *n1;
            if (*c == '[') {
                n1 = strchr(c, ']');
                n1 = n1 ? n1 + 1 : NULL;
            } else {
                for (n1 = c; isalnum((unsigned char)*n1) || *n1 == '_'; n1++) {}
            }
            const char *x0 = n1 ? n1 : NULL;
            while (x0 && *x0 == ' ') x0++;
            if (x0 && strncmp(x0, "of ", 3) == 0) {
                x0 += 3;
                while (*x0 == ' ') x0++;
                const char *x1 = x0;
                int depth = 0;
                for (; *x1 && *x1 != '\n' && *x1 != '{'; x1++) {
                    if (*x1 == '(' || *x1 == '[') depth++;
                    else if (*x1 == ']') depth--;
                    else if (*x1 == ')') { if (depth == 0) break; depth--; }
                }
                int nl = (int)(n1 - n0), xl = (int)(x1 - x0);
                /* `for (const g of Object.keys(gameSum).sort())` was told
                 * `loop g in Object.keys(gameSum).sort() {` (a model tester's
                 * JavaScript series, walked ahead of round 1189): the list in
                 * Aether's words, `sorted(keys(gameSum))`. */
                char jsList[160];
                if (*x1 == ')' && xl > 0 && xl < 120 &&
                    aetherJsExprText(p->lexer.source, x0, x1, jsList, sizeof(jsList)) && strlen(jsList) < 100) {
                    x0 = jsList;
                    x1 = jsList + strlen(jsList);
                    xl = (int)strlen(jsList);
                    x1 = x0 + xl;
                }
                bool closed = x1 > x0 && (*x1 == ')' || x0 == jsList);
                if (closed && nl > 0 && nl < 40 && xl > 0 && xl < 100) {
                    if (*n0 == '[')
                        snprintf(ofHint, sizeof(ofHint), "a loop names one element, `loop e in %.*s { ... }`, and reads "
                                 "its parts inside: `e.field` for a record, `e[0]` for a list; a loop header has no "
                                 "`%.*s`.", xl, x0, nl, n0);
                    else
                        snprintf(ofHint, sizeof(ofHint), "write `loop %.*s in %.*s {`: no parentheses, no `const` or "
                                 "`let`, and `in` where JavaScript has `of`.", nl, n0, xl, x0);
                }
            }
        }
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected loop variable name.",
                ofHint[0] ? ofHint
                : ofLoop ? "a loop over a list is `loop p in ps { ... }`: no parentheses, no `const` or `let`, and `in` "
                           "where JavaScript has `of`."
                         : "a loop is `loop x in xs { ... }` over a list or `loop i in 0..n { ... }` over a range, "
                           "with a plain name and no parentheses.");
        p->hadError = true;
        return NULL;
    }
    /* Loop variable name; we reuse it several times so capture the lexeme. */
    size_t nlen = (size_t)p->current.length;
    char *nameBuf = (char *)malloc(nlen + 1);
    if (!nameBuf) return NULL;
    memcpy(nameBuf, p->current.start, nlen);
    nameBuf[nlen] = '\0';
    int idLine = p->current.line;
    aetherAdvance(p); /* consume loop var */

    if (!isAetherKeyword(&p->current, "in")) {
        /* `for i, x := range xs` (Go) or `for x of xs`: no hint (a model
         * tester's Go series, checked ahead of round 455). The program's
         * own names, and a map's keys (a Go walk, 2026-12-06). */
        char goRange[400];
        bool goR = p->current.start && (aetherGoRangeHint(p->lexer.source, p->current.start, nameBuf, (int)nlen,
                                                          goRange, sizeof(goRange)) ||
                                        aetherGoForClauseHint(p->current.start, nameBuf, (int)nlen, goRange,
                                                              sizeof(goRange)));
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected 'in' in loop range.",
                goR ? goRange
                : p->current.type == REA_TOKEN_COMMA
                    ? "a loop has one variable: `loop x in xs { ... }`, or for positions `loop i in 0..length(xs) "
                      "{ let x = xs[i]; ... }`; there is no `:=` or `range`."
                    : "a loop is `loop x in xs { ... }` over a list or `loop i in 0..n { ... }` over a range.");
        p->hadError = true;
        free(nameBuf);
        return NULL;
    }
    aetherAdvance(p); /* consume 'in' */

    /* Bounds are parsed at additive precedence (parseAdd), not the full
     * parseExpr ladder: parseExpr would happily keep consuming into
     * comparison/equality/logical operators, so `loop i in 0..5 && cond`
     * silently parsed as `loop i in 0..(5 && cond)` -- a Bool upper bound
     * that coerced to 0/1, turning the intended range into a single
     * iteration with no error. parseAdd still covers every legitimate bound
     * (literals, identifiers, calls, indexing, +/-/ * // /div/mod, unary,
     * parens, if-expressions), just not the operators that indicate the
     * author meant something other than a number. */
    /* No bound at all (`loop i in ..5`, `loop i in {`): the loop-header message
     * says more than parsePrimary's generic missing-expression one. */
    const char *lowStart = p->current.start;
    AST *low = (p->current.type == AE_TOKEN_DOTDOT || p->current.type == opener)
                   ? NULL : parseAdd(p);
    if (!low) {
        if (!p->hadError) {
            /* `loop i in ..5`: open bounds belong to slices only. */
            bool openLow = (p->current.type == AE_TOKEN_DOTDOT);
            reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "parser",
                    openLow ? "a loop range needs both bounds: `loop i in <low>..<high>`."
                            : "expected '<low>..<high>' or a collection after 'in' in the loop header.",
                    openLow ? "start from 0 explicitly: `loop i in 0..n { ... }`; an open "
                              "bound (`xs[..b]`, `xs[a..]`) is only a slice."
                            : NULL);
        }
        p->hadError = true;
        free(nameBuf);
        return NULL;
    }
    /* `loop NAME in COLLECTION {` -- no range operator, straight into the body. */
    if (p->current.type == opener) {
        AST *loop = parseForeach(p, nameBuf, low, idLine, bodyFn, bodyCtx);
        free(nameBuf);
        return loop;
    }
    if (p->current.type != AE_TOKEN_DOTDOT) {
        if (!p->hadError && !bodyFn && p->current.type == REA_TOKEN_COLON) {
            /* `for g in grades:`, Python's body opener: it was "expected
             * '<low>..<high>' in loop range", when a collection is fine (a
             * model tester's round 405). */
            char coll[64] = "items";
            if (lowStart && p->current.start && p->current.start > lowStart) {
                int n = (int)(p->current.start - lowStart);
                while (n > 0 && (lowStart[n - 1] == ' ' || lowStart[n - 1] == '\t')) n--;
                if (n > 0 && n < (int)sizeof(coll)) snprintf(coll, sizeof(coll), "%.*s", n, lowStart);
            }
            char hint[200];
            if (strncmp(coll, "range(", 6) == 0)
                /* `for i in range(n):` -- quoting `range(...)` back kept a
                 * builtin Aether does not have (round 415). */
                snprintf(hint, sizeof(hint),
                         "a loop body is written in braces, and Aether has no range(): "
                         "`loop %s in 0..n { ... }` (n is excluded).", nameBuf);
            else
                snprintf(hint, sizeof(hint),
                         "a loop body is written in braces: `loop %s in %s { ... }`.", nameBuf, coll);
            reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "parser",
                                 "expected '{' to open the loop body, not ':'.", hint);
        } else if (!p->hadError && !bodyFn && lowStart && p->current.start &&
                   p->current.type == REA_TOKEN_IDENTIFIER &&
                   ((p->current.length == 5 && strncmp(p->current.start, "until", 5) == 0) ||
                    (p->current.length == 6 && strncmp(p->current.start, "downTo", 6) == 0))) {
            /* `loop i in 0 until 3 {`, Kotlin's range (checked ahead of round 516). */
            const char *e = p->current.start;
            while (*e && *e != '\n' && *e != '{') e++;
            char kr[100], hint[220];
            if (aetherKotlinRange(lowStart, (int)(e - lowStart), kr, sizeof(kr)))
                snprintf(hint, sizeof(hint), "write `loop %s in %s { ... }`: the upper bound is left out.", nameBuf, kr);
            else
                snprintf(hint, sizeof(hint), "write `loop %s in 0..n { ... }`: the upper bound is left out.", nameBuf);
            char detail[64];
            snprintf(detail, sizeof(detail), "Aether has no `%.*s`: a range is `low..high`.", (int)p->current.length,
                     p->current.start);
            reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "parser", detail, hint);
        } else if (!p->hadError) reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "parser",
                bodyFn ? "expected ':' after the collection or `<low>..<high>` of `all`/`any`."
                       : "expected '<low>..<high>' in loop range.",
                bodyFn ? NULL
                       : "write `loop x in items { ... }` over a collection, or `loop i in 0..n { ... }` "
                         "over a range.");
        p->hadError = true;
        freeAST(low);
        free(nameBuf);
        return NULL;
    }
    if (low->var_type == TYPE_BOOLEAN) {
        reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "parser",
                "loop range bound must be numeric (Int/Real), not Bool -- "
                "did you mean a separate condition, e.g. `loop cond { ... }` "
                "or `if placed { break; }` inside the loop body?", NULL);
        p->hadError = true;
        freeAST(low);
        free(nameBuf);
        return NULL;
    }
    /* D4 B+ / D18: a bound is an Int place, so a Real one (`0..n / 2`) is a
     * coded error on the typed pass; registering marks it as a bound there. */
    aetherAstRegisterRangeBound(low);
    ReaToken dots = p->current;
    aetherAdvance(p); /* consume '..' */
    aetherNoteOperator(p, &dots);
    /* `0..=2`, `0...3`, `0..<3`: the last was "this value is Real", from `.3`. */
    if (dots.start && p->current.start == dots.start + 2 && !p->hadError &&
        (*p->current.start == '=' || *p->current.start == '<' || *p->current.start == '.')) {
        char detail[120];
        char mark = *p->current.start;
        snprintf(detail, sizeof(detail), "`..%c` is not Aether syntax: a range is `a..b`, and b is left out.", mark);
        /* The line's own bounds, `0..3` (a model tester's Swift series,
         * walked ahead of round 607). Swift's `0...3` takes 3 in, as Rust's
         * `0..=3` does, and was told to write `0..n`, one short; Ruby's
         * `0...3` leaves it out. */
        const char *lo1 = dots.start, *lo0 = dots.start;
        while (lo0 > p->lexer.source && lo0[-1] != '\n' && lo0 - dots.start > -40 &&
               !(lo0[-1] == ' ' && lo0 - 4 >= p->lexer.source && strncmp(lo0 - 4, " in ", 4) == 0) &&
               lo0[-1] != '(')
            lo0--;
        while (lo0 < lo1 && *lo0 == ' ') lo0++;
        const char *hi0 = p->current.start + 1, *hi1;
        while (*hi0 == ' ') hi0++;
        hi1 = hi0;
        for (int hd = 0; *hi1 && *hi1 != '\n' && *hi1 != '{' && *hi1 != ';' && hi1 - hi0 < 40; hi1++) {
            if (*hi1 == '(' || *hi1 == '[') hd++;
            else if ((*hi1 == ')' || *hi1 == ']') && hd-- == 0) break;
        }
        while (hi1 > hi0 && hi1[-1] == ' ') hi1--;
        bool own = lo1 - lo0 > 0 && lo1 - lo0 < 40 && hi1 - hi0 > 0 && hi1 - hi0 < 40 &&
                   (*hi1 == '{' || *hi1 == ')' || *hi1 == ' ' || *hi1 == ';');
        char rhint[240];
        if (own && mark == '<')
            snprintf(rhint, sizeof(rhint), "write `%.*s..%.*s`: like `..<`, it leaves %.*s out.", (int)(lo1 - lo0), lo0,
                     (int)(hi1 - hi0), hi0, (int)(hi1 - hi0), hi0);
        else if (own && mark == '=')
            snprintf(rhint, sizeof(rhint), "to include the last number, add 1 to it: `%.*s..%.*s + 1`.",
                     (int)(lo1 - lo0), lo0, (int)(hi1 - hi0), hi0);
        else if (own)
            snprintf(rhint, sizeof(rhint), "Swift's `...` takes the last number in: write `%.*s..%.*s + 1`; "
                     "Ruby's leaves it out: write `%.*s..%.*s`.", (int)(lo1 - lo0), lo0, (int)(hi1 - hi0), hi0,
                     (int)(lo1 - lo0), lo0, (int)(hi1 - hi0), hi0);
        else if (mark == '<')
            snprintf(rhint, sizeof(rhint), "write `0..n`: it counts 0, 1, ... up to n - 1.");
        else if (mark == '=')
            snprintf(rhint, sizeof(rhint), "to include the last number, add 1 to it: `0..n + 1`.");
        else
            snprintf(rhint, sizeof(rhint), "Swift's `...` takes the last number in: write `0..n + 1`; Ruby's "
                     "leaves it out: write `0..n`.");
        reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "parser", detail, rhint);
        p->hadError = true;
        freeAST(low);
        free(nameBuf);
        return NULL;
    }
    /* Both bounds and the step are evaluated once, before the first pass
     * (D83): a non-literal upper bound is read into a hidden counter, so
     * changing `n` in `loop i in 0..n` does not change the trip count. Its
     * hoists (an array slice or a record literal in it) stay queued with the
     * low bound's and run once, ahead of the loop. */
    /* `loop i in a.. {`: an open end is a slice form (`xs[a..]`), not a range. */
    if (p->current.type == opener) {
        if (!p->hadError) {
            reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "parser",
                    "a loop range needs both bounds: `loop i in <low>..<high>`.",
                    "to run to the end of an array, write `loop i in a..length(xs)` or "
                    "`loop x in xs[a..]`; with no end at all, write `loop cond { ... }`.");
        }
        p->hadError = true;
        freeAST(low);
        free(nameBuf);
        return NULL;
    }
    AST *high = parseAdd(p);
    if (!high) {
        if (!p->hadError) {
            reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "parser",
                    "could not parse loop range bounds.", NULL);
        }
        p->hadError = true;
        freeAST(low);
        free(nameBuf);
        return NULL;
    }
    if (high->var_type == TYPE_BOOLEAN) {
        reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "parser",
                "loop range bound must be numeric (Int/Real), not Bool -- "
                "did you mean a separate condition, e.g. `loop cond { ... }` "
                "or `if placed { break; }` inside the loop body?", NULL);
        p->hadError = true;
        freeAST(low);
        freeAST(high);
        free(nameBuf);
        return NULL;
    }

    /* Optional `step DELTA`. */
    AST *step = NULL;
    long stepLit = 1;
    int stepSign = 1;   /* +1 / -1 for a literal step, 0 when only known at run time */
    if (isAetherKeyword(&p->current, "step")) {
        int stepLine = p->current.line;
        aetherAdvance(p); /* consume 'step' */
        step = (p->current.type == opener) ? NULL : parseAdd(p);
        if (!step || step->var_type == TYPE_BOOLEAN) {
            if (step || !p->hadError) {
                reportAetherAstError(aetherSemanticGetSourcePath(), stepLine, "parser",
                        "expected an Int step after 'step' (for example `step 2` or `step -1`).", NULL);
            }
            p->hadError = true;
            if (step) freeAST(step);
            freeAST(low);
            freeAST(high);
            free(nameBuf);
            return NULL;
        }
        aetherAstRegisterRangeBound(step);
        if (aetherConstIntValue(step, &stepLit)) {
            if (stepLit == 0) {
                reportAetherAstError(aetherSemanticGetSourcePath(), stepLine, "parser",
                        "loop step must not be zero.", NULL);
                p->hadError = true;
                freeAST(step);
                freeAST(low);
                freeAST(high);
                free(nameBuf);
                return NULL;
            }
            stepSign = stepLit > 0 ? 1 : -1;
        } else {
            stepSign = 0;
        }
    }

    /* The loop variable is an Int for the rest of the function (the inference
     * table is flat per function, like `let`), so `let s = i;` infers. */
    if (p->bindings) bindingTableSet(p->bindings, nameBuf, "Int");

    AST *body = NULL;
    if (bodyFn) {
        body = bodyFn(p, bodyCtx);
        if (!body) {
            p->hadError = true;
            if (step) freeAST(step);
            freeAST(low);
            freeAST(high);
            free(nameBuf);
            return NULL;
        }
    } else if (p->current.type == REA_TOKEN_LEFT_BRACE) {
        body = parseBlock(p);
    } else {
        /* `for i in 0..n:`: Python's body opener got no hint (round 405). */
        char colonHint[160];
        snprintf(colonHint, sizeof(colonHint),
                 "a loop body is written in braces, not after ':': `loop %s in 0..n { ... }`.", nameBuf);
        /* `loop i in 0..3 && i < length(items) {`, C's two tests copied into
         * a range: no hint (a C++ walk, 2026-12-06). The smaller bound. */
        char andHint[240] = "";
        if ((p->current.type == REA_TOKEN_AND_AND || p->current.type == REA_TOKEN_AND ||
             isAetherKeyword(&p->current, "and")) && p->current.start && p->lexer.source) {
            const char *ls = p->current.start;
            while (ls > p->lexer.source && ls[-1] != '\n') ls--;
            const char *dots = NULL;
            for (const char *q = ls; q + 1 < p->current.start; q++)
                if (q[0] == '.' && q[1] == '.') dots = q;
            const char *a0 = dots ? dots + 2 : NULL, *a1 = p->current.start;
            while (a0 && *a0 == ' ') a0++;
            while (a0 && a1 > a0 && a1[-1] == ' ') a1--;
            const char *b0 = p->current.start + p->current.length;
            while (*b0 == ' ') b0++;
            size_t nl = strlen(nameBuf);
            if (a0 && a1 > a0 && a1 - a0 < 60 && strncmp(b0, nameBuf, nl) == 0 && !(isalnum((unsigned char)b0[nl]) ||
                                                                                     b0[nl] == '_')) {
                b0 += nl;
                while (*b0 == ' ') b0++;
                bool le = b0[0] == '<' && b0[1] == '=';
                if (b0[0] == '<') {
                    b0 += le ? 2 : 1;
                    while (*b0 == ' ') b0++;
                    const char *b1 = b0;
                    while (*b1 && *b1 != '{' && *b1 != '\n') b1++;
                    while (b1 > b0 && b1[-1] == ' ') b1--;
                    /* the low bound, after ` in ` */
                    const char *l0 = NULL;
                    for (const char *q = ls; q + 4 <= dots; q++)
                        if (strncmp(q, " in ", 4) == 0) l0 = q + 4;
                    while (l0 && *l0 == ' ') l0++;
                    const char *l1 = dots;
                    while (l0 && l1 > l0 && l1[-1] == ' ') l1--;
                    if (l0 && l1 > l0 && l1 - l0 < 40 && b1 > b0 && b1 - b0 < 60)
                        snprintf(andHint, sizeof(andHint), "a range has one upper bound, so two tests are the smaller "
                                 "of the two: `loop %s in %.*s..min(%.*s, %.*s%s) { ... }`.", nameBuf, (int)(l1 - l0),
                                 l0, (int)(a1 - a0), a0, (int)(b1 - b0), b0, le ? " + 1" : "");
                }
            }
        }
        reportAetherAstError(aetherSemanticGetSourcePath(), idLine, "parser",
                "expected '{' to open loop body.",
                andHint[0] ? andHint
                : isAetherKeyword(&p->current, "by") ? "the step is written `step`: `0..n step 2`."
                : p->current.type == REA_TOKEN_COLON ? colonHint : NULL);
        p->hadError = true;
        if (step) freeAST(step);
        freeAST(low);
        freeAST(high);
        free(nameBuf);
        return NULL;
    }

    AST *outer = newASTNode(AST_COMPOUND, NULL);
    addChild(outer, buildIntCounterDecl(nameBuf, low, idLine));

    /* `loop i in 0..upTo` with a Text bound was the back end's uncoded "Type
     * mismatch: Cannot assign UNICODESTRING to integer" (the campaign,
     * 2026-12-16). It never compiled, so an error. */
    if (!p->forwardScan && !p->hadError) {
        AST *bounds[2] = { low, high };
        for (int bi = 0; bi < 2 && !p->hadError; bi++) {
            char *tn = inferLetTypeName(p, bounds[bi]);
            if (tn && (strcmp(tn, "Text") == 0 || strcmp(tn, "String") == 0)) {
                reportAetherAstErrorWithCode(idLine, "TYPE-001",
                                             "a loop range bound is an Int, but this value is Text.",
                                             "convert it first: `parse_int(t)`.");
                p->hadError = true;
            }
            free(tn);
        }
    }
    /* D83: a literal upper bound is inlined; any other is evaluated once,
     * after the low bound and before the step, into a hidden counter that
     * every test reads. */
    aetherAstRegisterRangeBound(high);
    char highName[48];
    bool highHoisted = false;
    long highLit = 0;
    if (!aetherConstIntValue(high, &highLit)) {
        snprintf(highName, sizeof(highName), "__aether_hi_%d", p->nextLoopId++);
        addChild(outer, buildIntCounterDecl(highName, high, idLine));
        high = buildVarRef(highName, TYPE_INT64, idLine);
        highHoisted = true;
    }

    /* A literal step is inlined; any other step expression is evaluated once,
     * before the loop, into a hidden counter. */
    char stepName[48];
    bool stepHoisted = false;
    if (step && stepSign == 0) {
        snprintf(stepName, sizeof(stepName), "__aether_step_%d", p->nextLoopId++);
        addChild(outer, buildIntCounterDecl(stepName, step, idLine));
        stepHoisted = true;
    } else if (step) {
        freeAST(step); /* the literal value is carried in stepLit */
    }
    step = NULL;
#define AETHER_STEP_REF() (stepHoisted ? buildVarRef(stepName, TYPE_UNKNOWN, idLine) \
                                       : buildIntLiteral(stepLit, idLine))

    AST *cond;
    if (stepSign > 0) {
        cond = buildBinOp(TOKEN_LESS, "<", buildVarRef(nameBuf, TYPE_UNKNOWN, idLine), high,
                          TYPE_BOOLEAN, idLine);
    } else if (stepSign < 0) {
        cond = buildBinOp(TOKEN_GREATER, ">", buildVarRef(nameBuf, TYPE_UNKNOWN, idLine), high,
                          TYPE_BOOLEAN, idLine);
    } else {
        AST *up = buildBinOp(TOKEN_AND, "&&",
                buildBinOp(TOKEN_GREATER, ">", AETHER_STEP_REF(), buildIntLiteral(0, idLine),
                           TYPE_BOOLEAN, idLine),
                buildBinOp(TOKEN_LESS, "<", buildVarRef(nameBuf, TYPE_UNKNOWN, idLine), high,
                           TYPE_BOOLEAN, idLine),
                TYPE_BOOLEAN, idLine);
        AST *down = buildBinOp(TOKEN_AND, "&&",
                buildBinOp(TOKEN_LESS, "<", AETHER_STEP_REF(), buildIntLiteral(0, idLine),
                           TYPE_BOOLEAN, idLine),
                buildBinOp(TOKEN_GREATER, ">", buildVarRef(nameBuf, TYPE_UNKNOWN, idLine),
                           highHoisted ? buildVarRef(highName, TYPE_INT64, idLine)
                                       : aetherAstRegisteredRangeBoundCopy(high),
                           TYPE_BOOLEAN, idLine),
                TYPE_BOOLEAN, idLine);
        cond = buildBinOp(TOKEN_OR, "||", up, down, TYPE_BOOLEAN, idLine);
    }

    /* Post: NAME = NAME + DELTA. Rewrite `continue` in the body to run it first
     * (rea parseFor does this via rewriteContinueWithPost) -- otherwise
     * `continue` jumps to the condition, skips the increment, and the loop
     * spins forever. */
    AST *postStmt = buildCounterPost(nameBuf, AETHER_STEP_REF(), idLine);
#undef AETHER_STEP_REF
    body = aetherRewriteContinueWithPost(body, postStmt);

    /* while body = COMPOUND[ body, postStmt ]  (rea parseFor with post). */
    AST *whileBody = newASTNode(AST_COMPOUND, NULL);
    addChild(whileBody, body);
    addChild(whileBody, postStmt);
    addChild(outer, buildWhile(cond, whileBody));

    free(nameBuf);
    return outer;
}

/* Build a while loop from an already-parsed condition + body, mirroring rea
 * parseWhile: AST_WHILE(left=condition, right=body). */
AST *buildWhile(AST *cond, AST *body) {
    AST *node = newASTNode(AST_WHILE, NULL);
    setLeft(node, cond);
    setRight(node, body);
    return node;
}

/* A loop whose condition queued hoists (an array slice or a record literal in
 * it; see aetherTakePendingHoists) runs them before every test, as the
 * condition itself is evaluated before every pass:
 *
 *     while (true) {
 *         HOISTS;
 *         if (cond) { body } else { break; }
 *     }
 *
 * Spliced ahead of the loop instead, they ran once, so the condition kept
 * reading the first pass's copy. `continue` in `body` goes to the top, which
 * re-runs the hoists and the test, as it re-tests the plain loop's condition
 * (a range loop has already spliced its increment ahead of each `continue`);
 * `break` leaves the same loop. With no hoists this is buildWhile. */
AST *buildWhileWithHoists(AST *cond, AST *hoists, AST *body, int line) {
    if (!hoists) return buildWhile(cond, body);
    Token *trueTok = newToken(TOKEN_TRUE, "true", line, 0);
    AST *always = newASTNode(AST_BOOLEAN, trueTok);
    setTypeAST(always, TYPE_BOOLEAN);
    always->i_val = 1;
    AST *elseBlock = newASTNode(AST_COMPOUND, NULL);
    addChild(elseBlock, newASTNode(AST_BREAK, NULL));
    AST *test = newASTNode(AST_IF, NULL);
    setLeft(test, cond);
    setRight(test, body);
    setExtra(test, elseBlock);
    AST *whileBody = hoists; /* a plain compound: the hoists, then the test */
    whileBody->i_val = 0;
    addChild(whileBody, test);
    return buildWhile(always, whileBody);
}

/* `NAME = value;` as an expression statement; `value` ownership transfers. */
static AST *buildNameAssignStmt(const char *name, VarType vt, AST *value, int line) {
    Token *assignTok = newToken(TOKEN_ASSIGN, "=", line, 0);
    AST *assign = newASTNode(AST_ASSIGN, assignTok);
    setLeft(assign, buildVarRef(name, vt, line));
    setRight(assign, value);
    setTypeAST(assign, vt);
    AST *stmt = newASTNode(AST_EXPR_STMT, assign->token);
    setLeft(stmt, assign);
    return stmt;
}

/* Detach and return `node`'s left (or right / extra) child. */
static AST *aetherTakeLeft(AST *node) {
    AST *c = node->left; node->left = NULL; if (c) c->parent = NULL; return c;
}
static AST *aetherTakeRight(AST *node) {
    AST *c = node->right; node->right = NULL; if (c) c->parent = NULL; return c;
}
static AST *aetherTakeExtra(AST *node) {
    AST *c = node->extra; node->extra = NULL; if (c) c->parent = NULL; return c;
}

/* `left && right` / `left || right` (`bin`) whose right operand queued hoists
 * since `mark`. `&&` and `||` short-circuit, so those hoists may run only when
 * the right operand is evaluated; spliced ahead of the statement they always
 * ran, and `n <= length(xs) && total(xs[0..n]) > 0` copied the slice (and
 * failed out of bounds) even when the guard was false. Queues instead
 *
 *     let __aether_cond_N: Bool = left;
 *     if (__aether_cond_N) { HOISTS; __aether_cond_N = right; }          -- &&
 *     if (__aether_cond_N) { } else { HOISTS; __aether_cond_N = right; } -- ||
 *
 * and returns `__aether_cond_N`. The left operand's own hoists were queued
 * before `mark` and still run first. Returns `bin` itself when nothing was
 * queued, and in a contract clause (its hoists are not spliced anywhere). */
AST *aetherDeferShortCircuitHoists(AetherParser *p, AST *bin, int mark, bool isAnd) {
    if (!p || !bin || !aetherHoistsSpliced(p) || p->pendingObjLitCount <= mark) return bin;
    AST *hoists = aetherTakePendingHoists(p, mark);
    if (!hoists) return bin;
    int line = bin->token ? bin->token->line : 0;
    char name[48];
    snprintf(name, sizeof(name), "__aether_cond_%d", p->nextObjLitId++);
    AST *left = aetherTakeLeft(bin);
    AST *right = aetherTakeRight(bin);
    freeAST(bin);

    AST *decl = buildTypedLetDecl(name, "Bool", left, line);
    if (!decl) {
        p->hadError = true;
        freeAST(hoists);
        freeAST(right);
        return NULL;
    }
    if (p->bindings) bindingTableSet(p->bindings, name, "Bool");
    AST *guarded = hoists; /* a plain compound: the hoists, then the assignment */
    guarded->i_val = 0;
    addChild(guarded, buildNameAssignStmt(name, TYPE_BOOLEAN, right, line));
    AST *test = newASTNode(AST_IF, NULL);
    setLeft(test, buildVarRef(name, TYPE_BOOLEAN, line));
    if (isAnd) {
        setRight(test, guarded);
    } else {
        setRight(test, newASTNode(AST_COMPOUND, NULL));
        setExtra(test, guarded);
    }
    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1; /* splice into the surrounding block */
    addChild(outer, decl);
    addChild(outer, test);
    pushPendingObjLit(p, outer);
    return buildVarRef(name, TYPE_BOOLEAN, line);
}

/* `cond ? a : b` / `if cond { a } else { b }` (`ternary`) whose branches queued
 * hoists: `a`'s from `thenMark` to `elseMark`, `b`'s from `elseMark` on. Only
 * one branch is evaluated, so each branch's hoists must run only with it.
 * Queues
 *
 *     let __aether_cond_N: T;
 *     if (cond) { A_HOISTS; __aether_cond_N = a; } else { B_HOISTS; __aether_cond_N = b; }
 *
 * and returns `__aether_cond_N`, where T is the expression's inferred type
 * name. When T cannot be named the hoists go back on the queue and run ahead
 * of the statement, as they always did. `cond`'s own hoists were queued before
 * `thenMark` and still run first. */
AST *aetherDeferConditionalHoists(AetherParser *p, AST *ternary, int thenMark, int elseMark) {
    if (!p || !ternary || !aetherHoistsSpliced(p) || p->pendingObjLitCount <= thenMark) return ternary;
    /* A scalar result keeps the type resolveConditionalType gave the whole
     * expression (an Int and a Real branch make a Real); an array or a record
     * is named from a branch. */
    const char *scalar = aetherTypeNameForVarType(ternary->var_type);
    char *typeName = scalar ? strdup(scalar) : inferLetTypeName(p, ternary);
    int line = ternary->token ? ternary->token->line : 0;
    VarType vt = TYPE_UNKNOWN;
    AST *probe = typeName ? buildTypeNodeFromName(typeName, strlen(typeName), line, &vt) : NULL;
    if (!probe) {
        free(typeName);
        return ternary; /* untyped: the hoists stay queued, ahead of the statement */
    }
    freeAST(probe);
    AST *elseHoists = aetherTakePendingHoists(p, elseMark);
    AST *thenHoists = aetherTakePendingHoists(p, thenMark);
    char name[48];
    snprintf(name, sizeof(name), "__aether_cond_%d", p->nextObjLitId++);
    AST *cond = aetherTakeLeft(ternary);
    AST *thenExpr = aetherTakeRight(ternary);
    AST *elseExpr = aetherTakeExtra(ternary);
    freeAST(ternary);

    AST *decl = buildTypedLetDecl(name, typeName, NULL, line);
    if (!decl) {
        p->hadError = true;
        free(typeName);
        freeAST(thenHoists); freeAST(elseHoists);
        freeAST(cond); freeAST(thenExpr); freeAST(elseExpr);
        return NULL;
    }
    if (p->bindings) bindingTableSet(p->bindings, name, typeName);
    free(typeName);
    AST *thenBlock = thenHoists ? thenHoists : newASTNode(AST_COMPOUND, NULL);
    thenBlock->i_val = 0;
    addChild(thenBlock, buildNameAssignStmt(name, vt, thenExpr, line));
    AST *elseBlock = elseHoists ? elseHoists : newASTNode(AST_COMPOUND, NULL);
    elseBlock->i_val = 0;
    addChild(elseBlock, buildNameAssignStmt(name, vt, elseExpr, line));
    AST *test = newASTNode(AST_IF, NULL);
    setLeft(test, cond);
    setRight(test, thenBlock);
    setExtra(test, elseBlock);
    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1; /* splice into the surrounding block */
    addChild(outer, decl);
    addChild(outer, test);
    pushPendingObjLit(p, outer);
    return buildVarRef(name, vt, line);
}

/* ------------------------------------------------------------------ */
/* `par NAME in LO..HI { call(...); ... }` (D118)                       */
/* ------------------------------------------------------------------ */

/* The owner's choice of 2026-12-05: one worker per core, each over a share of
 * the range. The body is calls, as in `par { }`, and a call's arguments may be
 * scalars (Int, Real, Bool, Text) and `xs[NAME]`, an array indexed by the
 * loop's own name; any other array or record would be shared by the workers
 * (PAR-001, as `par { }` rejects one passed to two branches). Lowered to
 *
 *     int lo = LO;  int n = HI - lo;
 *     if (n > 0) {
 *         int w = aether_cpu_count();  if (w > n) { w = n; }
 *         T[][] part_k;  setlength(part_k, w);       -- one per array xs_k
 *         Int[] h;  setlength(h, w);
 *         loop k in 0..w { a, b = k's share;  part_k[k] = xs_k[a..b]; }
 *         loop k in 0..w { a, b;  h[k] = spawn __aether_parloop_N(part_.., a, b, scalars..); }
 *         loop k in 0..w { join h[k]; }
 *     }
 *
 * and a top-level worker
 *
 *     fn __aether_parloop_N(part_..: T[], a: Int, b: Int, scalars..) -> Void {
 *         loop j in 0..b - a { let NAME: Int = a + j;  BODY with xs_k[NAME] as part_k[j]; }
 *     }
 *
 * Every slice is made before the first worker starts, so the workers share no
 * array; a slice shares its records with xs, so a call that writes
 * `rows[i].total` writes the caller's record. Two indexes of one array that
 * hold the same record would still race, as `par { }` does today. */

#define AETHER_PARLOOP_MAX 16

typedef struct {
    AetherParser *p;
    const char *loopName;
    int line;
    char *arrays[AETHER_PARLOOP_MAX];
    char *arrayTypes[AETHER_PARLOOP_MAX];
    int arrayCount;
    char *caps[AETHER_PARLOOP_MAX * 2];
    char *capTypes[AETHER_PARLOOP_MAX * 2];
    int capCount;
    bool failed;
} AetherParLoopScan;

static void aetherParLoopFail(AetherParLoopScan *s, const char *detail, const char *hint) {
    if (s->failed) return;
    s->failed = true;
    const char *path = aetherSemanticGetSourcePath();
    if (path && *path) aetherDiagf("%s:%d: ", path, s->line);
    aetherDiagf("[PAR-001] Aether par error: %s\n", detail);
    if (hint) aetherDiagf("hint: %s\n", hint);
    aetherReportGuideHelp("PAR-001");
    s->p->hadError = true;
}

static bool aetherParLoopIsIndexed(const AetherParLoopScan *s, const AST *n) {
    return n && n->type == AST_ARRAY_ACCESS && n->left && n->left->type == AST_VARIABLE &&
           n->left->token && n->left->token->value && n->child_count == 1 && n->children[0] &&
           n->children[0]->type == AST_VARIABLE && n->children[0]->token &&
           n->children[0]->token->value && strcmp(n->children[0]->token->value, s->loopName) == 0;
}

static void aetherParLoopScan(AetherParLoopScan *s, AST *n) {
    if (!n || astNoRoomFor(n) || s->failed) return;
    if (aetherParLoopIsIndexed(s, n)) {
        const char *base = n->left->token->value;
        const char *ty = bindingTableGet(s->p->bindings, base, strlen(base));
        if (ty && aetherTypeNameIsArray(ty)) {
            for (int i = 0; i < s->arrayCount; i++)
                if (strcmp(s->arrays[i], base) == 0) return;
            if (s->arrayCount >= AETHER_PARLOOP_MAX) {
                aetherParLoopFail(s, "a par loop passes more than 16 arrays.",
                                  "pass fewer arrays, or one array of records that holds them.");
                return;
            }
            s->arrays[s->arrayCount] = strdup(base);
            s->arrayTypes[s->arrayCount] = strdup(ty);
            s->arrayCount++;
            return;
        }
    }
    /* `items[i].name`: the field's name is a VARIABLE node in `right`, which was
     * scanned as a captured name ("cannot tell the type of 'name'"; the
     * campaign, 2026-12-16). Only the record side is a value. */
    if (n->type == AST_FIELD_ACCESS) {
        const AST *rec = n->left;
        bool recordName = false;
        if (rec && rec->type == AST_VARIABLE && rec->token && rec->token->value && n->token && n->token->value &&
            strcmp(rec->token->value, s->loopName) != 0) {
            const char *rty = bindingTableGet(s->p->bindings, rec->token->value, strlen(rec->token->value));
            VarType rvt = TYPE_UNKNOWN;
            const char *rrn = NULL;
            recordName = strcmp(rec->token->value, "myself") == 0 ||
                         (rty && mapAetherType(rty, strlen(rty), &rrn, &rvt) && rvt == TYPE_RECORD);
        }
        if (recordName) {
            /* `self.scale` / `r.limit`: a field of a record every worker would
             * share (it named the internal `myself`) */
            const char *rn = strcmp(rec->token->value, "myself") == 0 ? "self" : rec->token->value;
            char detail[300], hint[300];
            snprintf(detail, sizeof(detail),
                     "`%.40s.%.40s` reads a record the workers of `par %.40s in ...` would share; a par loop "
                     "passes only scalars and `xs[%.40s]`.", rn, n->token->value, s->loopName, s->loopName);
            snprintf(hint, sizeof(hint),
                     "copy the field into a scalar before the loop, `let %.40s = %.40s.%.40s;`, and pass that.",
                     n->token->value, rn, n->token->value);
            aetherParLoopFail(s, detail, hint);
            return;
        }
        aetherParLoopScan(s, astOwnLeft(n));
        return;
    }
    if (n->type == AST_VARIABLE && n->token && n->token->value) {
        const char *name = n->token->value;
        if (strcmp(name, s->loopName) == 0) return;
        const char *ty = bindingTableGet(s->p->bindings, name, strlen(name));
        VarType vt = TYPE_UNKNOWN;
        const char *rn = NULL;
        if (ty && mapAetherType(ty, strlen(ty), &rn, &vt) && vt != TYPE_ARRAY && vt != TYPE_RECORD) {
            for (int i = 0; i < s->capCount; i++)
                if (strcmp(s->caps[i], name) == 0) return;
            if (s->capCount >= AETHER_PARLOOP_MAX * 2) {
                aetherParLoopFail(s, "a par loop passes more than 32 names.", NULL);
                return;
            }
            s->caps[s->capCount] = strdup(name);
            s->capTypes[s->capCount] = strdup(ty);
            s->capCount++;
            return;
        }
        char detail[300], hint[300];
        if (ty && aetherTypeNameIsArray(ty)) {
            snprintf(detail, sizeof(detail),
                     "array '%s' would be shared by the workers of `par %s in ...`, which run at the "
                     "same time; a par loop passes an array only as `%s[%s]`.", name, s->loopName, name,
                     s->loopName);
            snprintf(hint, sizeof(hint),
                     "pass `%s[%s]`, one element per call, or give the loop a value it needs as a "
                     "scalar `let` before it.", name, s->loopName);
        } else if (ty) {
            snprintf(detail, sizeof(detail),
                     "'%s' (%s) would be shared by the workers of `par %s in ...`, which run at the "
                     "same time; a par loop passes only scalars and `xs[%s]`.", name, ty, s->loopName,
                     s->loopName);
            snprintf(hint, sizeof(hint),
                     "copy each field of '%s' the calls read into a scalar `let` before the loop and pass "
                     "those, or keep one record per index in an array and pass `xs[%s]`.", name, s->loopName);
        } else {
            snprintf(detail, sizeof(detail),
                     "the par loop cannot tell the type of '%s'; a par loop passes only scalars and "
                     "`xs[%s]`.", name, s->loopName);
            snprintf(hint, sizeof(hint), "declare '%s' with its type before the loop.", name);
        }
        aetherParLoopFail(s, detail, hint);
        return;
    }
    aetherParLoopScan(s, astOwnLeft(n));
    aetherParLoopScan(s, n->right);
    aetherParLoopScan(s, n->extra);
    for (int i = 0; i < n->child_count; i++) aetherParLoopScan(s, n->children[i]);
}

/* xs_k[NAME] -> part_k[j] in the worker's copy of a call. */
static void aetherParLoopRetarget(const AetherParLoopScan *s, AST *n, int id) {
    if (!n || astNoRoomFor(n)) return;
    if (aetherParLoopIsIndexed(s, n)) {
        for (int k = 0; k < s->arrayCount; k++) {
            if (strcmp(n->left->token->value, s->arrays[k]) != 0) continue;
            char part[64];
            snprintf(part, sizeof(part), "__aether_pl_part%d_%d", k, id);
            free(n->left->token->value);
            n->left->token->value = strdup(part);
            n->left->token->length = strlen(part);
            char jn[48];
            snprintf(jn, sizeof(jn), "__aether_pl_j_%d", id);
            AST *ix = n->children[0];
            free(ix->token->value);
            ix->token->value = strdup(jn);
            ix->token->length = strlen(jn);
            return;
        }
    }
    aetherParLoopRetarget(s, astOwnLeft(n), id);
    aetherParLoopRetarget(s, n->right, id);
    aetherParLoopRetarget(s, n->extra, id);
    for (int i = 0; i < n->child_count; i++) aetherParLoopRetarget(s, n->children[i], id);
}

static AST *aetherParIntDecl(const char *name, AST *init, int line) {
    return buildIntCounterDecl(name, init, line);
}

static AST *aetherParExprStmt(AST *e) {
    AST *stmt = newASTNode(AST_EXPR_STMT, e->token);
    setLeft(stmt, e);
    return stmt;
}

static AST *aetherParAssign(AST *lhs, AST *rhs, int line) {
    Token *t = newToken(TOKEN_ASSIGN, "=", line, 0);
    AST *a = newASTNode(AST_ASSIGN, t);
    setLeft(a, lhs);
    setRight(a, rhs);
    setTypeAST(a, rhs ? rhs->var_type : TYPE_UNKNOWN);
    return aetherParExprStmt(a);
}

static AST *aetherParIndex(const char *base, VarType baseVt, const char *idx, int line) {
    AST *acc = newASTNode(AST_ARRAY_ACCESS, NULL);
    setLeft(acc, buildVarRef(base, baseVt, line));
    addChild(acc, buildVarRef(idx, TYPE_INT64, line));
    setTypeAST(acc, TYPE_UNKNOWN);
    return acc;
}

static AST *aetherParSetLength(const char *name, const char *count, int line) {
    Token *t = newToken(TOKEN_IDENTIFIER, "setlength", line, 0);
    AST *call = newASTNode(AST_PROCEDURE_CALL, t);
    addChild(call, buildVarRef(name, TYPE_ARRAY, line));
    addChild(call, buildVarRef(count, TYPE_INT64, line));
    setTypeAST(call, TYPE_VOID);
    return aetherParExprStmt(call);
}

/* `a = lo + (n * k) div w;  b = lo + (n * (k + 1)) div w;` for worker k. */
static void aetherParShare(AST *body, int id, const char *k, int line) {
    char lo[48], nn[48], w[48], a[48], b[48];
    snprintf(lo, sizeof(lo), "__aether_pl_lo_%d", id);
    snprintf(nn, sizeof(nn), "__aether_pl_n_%d", id);
    snprintf(w, sizeof(w), "__aether_pl_w_%d", id);
    snprintf(a, sizeof(a), "__aether_pl_a_%d", id);
    snprintf(b, sizeof(b), "__aether_pl_b_%d", id);
    for (int which = 0; which < 2; which++) {
        AST *kk = buildVarRef(k, TYPE_INT64, line);
        if (which == 1)
            kk = buildBinOp(TOKEN_PLUS, "+", kk, buildIntLiteral(1, line), TYPE_INT64, line);
        AST *prod = buildBinOp(TOKEN_MUL, "*", buildVarRef(nn, TYPE_INT64, line), kk, TYPE_INT64, line);
        AST *quot = buildBinOp(TOKEN_INT_DIV, "div", prod, buildVarRef(w, TYPE_INT64, line), TYPE_INT64, line);
        AST *sum = buildBinOp(TOKEN_PLUS, "+", buildVarRef(lo, TYPE_INT64, line), quot, TYPE_INT64, line);
        addChild(body, aetherParIntDecl(which == 0 ? a : b, sum, line));
    }
}

static AST *aetherParParam(const char *name, const char *typeName, int line) {
    VarType vt = TYPE_UNKNOWN;
    AST *typeNode = buildTypeNodeFromName(typeName, strlen(typeName), line, &vt);
    if (!typeNode) return NULL;
    AST *decl = newASTNode(AST_VAR_DECL, NULL);
    addChild(decl, buildVarRef(name, vt, line));
    setRight(decl, typeNode);
    setTypeAST(decl, vt);
    return decl;
}

static void aetherParLoopScanFree(AetherParLoopScan *s) {
    for (int i = 0; i < s->arrayCount; i++) { free(s->arrays[i]); free(s->arrayTypes[i]); }
    for (int i = 0; i < s->capCount; i++) { free(s->caps[i]); free(s->capTypes[i]); }
}

static AST *parseParLoop(AetherParser *p, int parLine) {
    /* NAME in LO..HI */
    size_t nlen = (size_t)p->current.length;
    char *name = (char *)malloc(nlen + 1);
    if (!name) return NULL;
    memcpy(name, p->current.start, nlen);
    name[nlen] = '\0';
    int line = p->current.line;
    aetherAdvance(p); /* the loop name */
    aetherAdvance(p); /* 'in' */
    AST *low = parseAdd(p);
    if (!low || p->current.type != AE_TOKEN_DOTDOT) {
        if (!p->hadError)
            reportAetherAstError(aetherSemanticGetSourcePath(), line, "parser",
                                 "a par loop runs over a range: `par i in 0..n { work(i); }`.",
                                 "for a list, run over its positions: `par i in 0..length(xs) { work(xs[i]); }`.");
        p->hadError = true;
        if (low) freeAST(low);
        free(name);
        return NULL;
    }
    aetherAstRegisterRangeBound(low);
    aetherAdvance(p); /* '..' */
    AST *high = parseAdd(p);
    if (!high || p->current.type != REA_TOKEN_LEFT_BRACE) {
        if (!p->hadError)
            reportAetherAstError(aetherSemanticGetSourcePath(), line, "parser",
                                 "expected '{' after the range of a par loop.",
                                 "a par loop is `par i in 0..n { work(i); }`, with no `step`.");
        p->hadError = true;
        freeAST(low);
        if (high) freeAST(high);
        free(name);
        return NULL;
    }
    aetherAstRegisterRangeBound(high);
    aetherAdvance(p); /* '{' */
    if (p->bindings) bindingTableSet(p->bindings, name, "Int");

    AST *calls = newASTNode(AST_COMPOUND, NULL);
    while (p->current.type != REA_TOKEN_RIGHT_BRACE && p->current.type != REA_TOKEN_EOF && !p->hadError) {
        int callLine = p->current.line;
        AST *stmt = parseStatement(p);
        if (!stmt) break;
        AST *call = stmt;
        if (stmt->type == AST_EXPR_STMT && stmt->left) {
            call = stmt->left;
            stmt->left = NULL;
            freeAST(stmt);
        }
        if (!call || call->type != AST_PROCEDURE_CALL ||
            (call->token && call->token->value && aetherIsNestedFnName(p, call->token->value))) {
            bool nested = call && call->type == AST_PROCEDURE_CALL;
            /* PAR-002, the par-body form rule (the nested case was `code: null`) */
            reportAetherAstErrorWithCode(callLine, "PAR-002",
                                 nested ? "a par loop calls top-level functions, not a nested one."
                                        : "only direct call statements are allowed inside par blocks.",
                                 nested ? "move the function out of the one it is declared in, then call it here."
                                        : "every statement in `par i in a..b { ... }` is a call of a function: put "
                                          "the work, printing included, in a `fn` and call it, e.g. "
                                          "`par i in 0..n { work(rows[i], i); }`, then print the results "
                                          "after the loop.");
            p->hadError = true;
            if (call) freeAST(call);
            break;
        }
        addChild(calls, call);
        while (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);
    }
    if (!p->hadError && p->current.type != REA_TOKEN_RIGHT_BRACE) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                             "expected '}' to close par loop.", NULL);
        p->hadError = true;
    }
    if (p->hadError) {
        freeAST(calls); freeAST(low); freeAST(high); free(name);
        return NULL;
    }
    aetherAdvance(p); /* '}' */
    /* `par i in 0..3 { }` does nothing, as `par { }` does (it was the uncoded
     * "a par loop needs at least one call") */
    if (calls->child_count == 0) {
        freeAST(low); freeAST(high); free(name);
        return calls;
    }

    AetherParLoopScan scan;
    memset(&scan, 0, sizeof(scan));
    scan.p = p;
    scan.loopName = name;
    scan.line = parLine;
    for (int i = 0; i < calls->child_count && !scan.failed; i++) {
        AST *c = calls->children[i];
        aetherParLoopScan(&scan, c->left);
        aetherParLoopScan(&scan, c->right);
        aetherParLoopScan(&scan, c->extra);
        for (int j = 0; j < c->child_count; j++) aetherParLoopScan(&scan, c->children[j]);
    }
    if (scan.failed) {
        aetherParLoopScanFree(&scan);
        freeAST(calls); freeAST(low); freeAST(high); free(name);
        return NULL;
    }

    int id = p->nextLoopId++;
    char lo[48], nn[48], w[48], hN[48], aN[48], bN[48], jN[48], kN[48], fnName[64];
    snprintf(lo, sizeof(lo), "__aether_pl_lo_%d", id);
    snprintf(nn, sizeof(nn), "__aether_pl_n_%d", id);
    snprintf(w, sizeof(w), "__aether_pl_w_%d", id);
    snprintf(hN, sizeof(hN), "__aether_pl_h_%d", id);
    snprintf(aN, sizeof(aN), "__aether_pl_a_%d", id);
    snprintf(bN, sizeof(bN), "__aether_pl_b_%d", id);
    snprintf(jN, sizeof(jN), "__aether_pl_j_%d", id);
    snprintf(kN, sizeof(kN), "__aether_pl_k_%d", id);
    snprintf(fnName, sizeof(fnName), "__aether_parloop_%d", id);

    /* The worker. */
    AST *wbody = newASTNode(AST_COMPOUND, NULL);
    AST *iter = newASTNode(AST_COMPOUND, NULL);
    addChild(iter, aetherParIntDecl(name,
                                    buildBinOp(TOKEN_PLUS, "+", buildVarRef(aN, TYPE_INT64, line),
                                               buildVarRef(jN, TYPE_INT64, line), TYPE_INT64, line),
                                    line));
    for (int i = 0; i < calls->child_count; i++) {
        AST *c = calls->children[i];
        calls->children[i] = NULL;
        aetherParLoopRetarget(&scan, c, id);
        addChild(iter, aetherParExprStmt(c));
    }
    AST *span = buildBinOp(TOKEN_MINUS, "-", buildVarRef(bN, TYPE_INT64, line),
                           buildVarRef(aN, TYPE_INT64, line), TYPE_INT64, line);
    addChild(wbody, buildIndexLoop(jN, buildIntLiteral(0, line), span, iter, line));
    Token *fnTok = newToken(TOKEN_IDENTIFIER, fnName, line, 0);
    AST *func = newASTNode(AST_PROCEDURE_DECL, fnTok);
    bool ok = true;
    for (int k = 0; k < scan.arrayCount && ok; k++) {
        char part[64];
        snprintf(part, sizeof(part), "__aether_pl_part%d_%d", k, id);
        AST *pd = aetherParParam(part, scan.arrayTypes[k], line);
        if (pd) addChild(func, pd); else ok = false;
    }
    AST *pa = aetherParParam(aN, "Int", line), *pb = aetherParParam(bN, "Int", line);
    if (pa && pb) { addChild(func, pa); addChild(func, pb); } else ok = false;
    for (int c = 0; c < scan.capCount && ok; c++) {
        AST *pd = aetherParParam(scan.caps[c], scan.capTypes[c], line);
        if (pd) addChild(func, pd); else ok = false;
    }
    setRight(func, wbody);
    setTypeAST(func, TYPE_VOID);
    if (!ok) {
        reportAetherAstError(aetherSemanticGetSourcePath(), parLine, "par",
                             "the par loop could not name the type of a value it passes.", NULL);
        p->hadError = true;
        freeAST(func);
        aetherParLoopScanFree(&scan);
        freeAST(calls); freeAST(low); freeAST(high); free(name);
        return NULL;
    }
    aetherRegisterSynthesizedFn(p, func);

    /* The caller's side. */
    AST *outer = newASTNode(AST_COMPOUND, NULL);
    addChild(outer, aetherParIntDecl(lo, low, line));
    addChild(outer, aetherParIntDecl(nn, buildBinOp(TOKEN_MINUS, "-", high, buildVarRef(lo, TYPE_INT64, line),
                                                    TYPE_INT64, line), line));
    AST *run = newASTNode(AST_COMPOUND, NULL);
    Token *cpuTok = newToken(TOKEN_IDENTIFIER, "aether_cpu_count", line, 0);
    AST *cpu = newASTNode(AST_PROCEDURE_CALL, cpuTok);
    setTypeAST(cpu, TYPE_INT64);
    aetherAstRegisterSynthesizedSubtree(cpu);
    addChild(run, aetherParIntDecl(w, cpu, line));
    AST *cap = newASTNode(AST_IF, NULL);
    setLeft(cap, buildBinOp(TOKEN_GREATER, ">", buildVarRef(w, TYPE_INT64, line),
                            buildVarRef(nn, TYPE_INT64, line), TYPE_BOOLEAN, line));
    AST *capBody = newASTNode(AST_COMPOUND, NULL);
    addChild(capBody, aetherParAssign(buildVarRef(w, TYPE_INT64, line), buildVarRef(nn, TYPE_INT64, line), line));
    setRight(cap, capBody);
    addChild(run, cap);
    for (int k = 0; k < scan.arrayCount; k++) {
        char parts[64], partsType[96];
        snprintf(parts, sizeof(parts), "__aether_pl_parts%d_%d", k, id);
        snprintf(partsType, sizeof(partsType), "%s[]", scan.arrayTypes[k]);
        AST *decl = buildTypedLetDecl(parts, partsType, NULL, line);
        if (!decl) { ok = false; break; }
        if (p->bindings) bindingTableSet(p->bindings, parts, partsType);
        addChild(run, decl);
        addChild(run, aetherParSetLength(parts, w, line));
    }
    AST *hdecl = buildTypedLetDecl(hN, "Int[]", NULL, line);
    if (!hdecl) ok = false;
    else {
        addChild(run, hdecl);
        addChild(run, aetherParSetLength(hN, w, line));
    }
    /* Every slice first. */
    if (ok && scan.arrayCount > 0) {
        AST *sbody = newASTNode(AST_COMPOUND, NULL);
        aetherParShare(sbody, id, kN, line);
        for (int k = 0; k < scan.arrayCount && ok; k++) {
            char parts[64];
            snprintf(parts, sizeof(parts), "__aether_pl_parts%d_%d", k, id);
            int mark = p->pendingObjLitCount;
            AST *slice = buildArraySlice(p, buildVarRef(scan.arrays[k], TYPE_ARRAY, line),
                                         buildVarRef(aN, TYPE_INT64, line), buildVarRef(bN, TYPE_INT64, line),
                                         line);
            if (!slice) { ok = false; break; }
            AST *hoists = aetherTakePendingHoists(p, mark);
            if (hoists) {
                /* The slice's temp is read after its copy loop: the steps go
                 * into this body itself, not a block of their own. */
                for (int h = 0; h < hoists->child_count; h++) {
                    AST *step = hoists->children[h];
                    hoists->children[h] = NULL;
                    if (!step) continue;
                    if (step->type == AST_COMPOUND && step->i_val == 1) {
                        for (int q = 0; q < step->child_count; q++) {
                            if (step->children[q]) addChild(sbody, step->children[q]);
                            step->children[q] = NULL;
                        }
                        freeAST(step);
                    } else {
                        addChild(sbody, step);
                    }
                }
                freeAST(hoists);
            }
            addChild(sbody, aetherParAssign(aetherParIndex(parts, TYPE_ARRAY, kN, line), slice, line));
        }
        addChild(run, buildIndexLoop(kN, buildIntLiteral(0, line), buildVarRef(w, TYPE_INT64, line), sbody, line));
    }
    if (ok) {
        /* Then every worker. */
        AST *spbody = newASTNode(AST_COMPOUND, NULL);
        aetherParShare(spbody, id, kN, line);
        Token *callTok = newToken(TOKEN_IDENTIFIER, fnName, line, 0);
        AST *wcall = newASTNode(AST_PROCEDURE_CALL, callTok);
        setTypeAST(wcall, TYPE_VOID);
        for (int k = 0; k < scan.arrayCount; k++) {
            char parts[64];
            snprintf(parts, sizeof(parts), "__aether_pl_parts%d_%d", k, id);
            addChild(wcall, aetherParIndex(parts, TYPE_ARRAY, kN, line));
        }
        addChild(wcall, buildVarRef(aN, TYPE_INT64, line));
        addChild(wcall, buildVarRef(bN, TYPE_INT64, line));
        for (int c = 0; c < scan.capCount; c++) {
            VarType vt = TYPE_UNKNOWN;
            const char *rn = NULL;
            mapAetherType(scan.capTypes[c], strlen(scan.capTypes[c]), &rn, &vt);
            addChild(wcall, buildVarRef(scan.caps[c], vt, line));
        }
        AST *spawn = newThreadSpawn(wcall);
        setTypeAST(spawn, TYPE_INT64);
        addChild(spbody, aetherParAssign(aetherParIndex(hN, TYPE_ARRAY, kN, line), spawn, line));
        addChild(run, buildIndexLoop(kN, buildIntLiteral(0, line), buildVarRef(w, TYPE_INT64, line), spbody, line));
        /* Then wait for them all. */
        AST *jbody = newASTNode(AST_COMPOUND, NULL);
        addChild(jbody, newThreadJoin(aetherParIndex(hN, TYPE_ARRAY, kN, line)));
        addChild(run, buildIndexLoop(kN, buildIntLiteral(0, line), buildVarRef(w, TYPE_INT64, line), jbody, line));
    }
    AST *any = newASTNode(AST_IF, NULL);
    setLeft(any, buildBinOp(TOKEN_GREATER, ">", buildVarRef(nn, TYPE_INT64, line), buildIntLiteral(0, line),
                            TYPE_BOOLEAN, line));
    setRight(any, run);
    addChild(outer, any);
    aetherParLoopScanFree(&scan);
    freeAST(calls);
    free(name);
    if (!ok) {
        if (!p->hadError)
            reportAetherAstError(aetherSemanticGetSourcePath(), parLine, "par",
                                 "the par loop could not name the type of an array it passes.", NULL);
        p->hadError = true;
        freeAST(outer);
        return NULL;
    }
    return outer;
}

/* `par { call1(); call2(); ... }` -> the spawn/join block the rewriter emits
 * (translate.c translateParallelCallLine): a nested `{ }` scope holding one
 * `int __aether_par_<N> = spawn callN();` per body call followed by a
 * `join __aether_par_<N>;` for each, in order. The handle counter restarts at 1
 * per par block (clearParBlockState resets nextHandle). Returns an AST_COMPOUND
 * (a block statement). */
AST *parseParBlock(AetherParser *p) {
    int parLine = p->current.line;
    aetherAdvance(p); /* consume 'par' */
    /* `par i in a..b { ... }` (D118). */
    if (aetherTokenIsIdentifierLike(&p->current) && p->current.start) {
        const char *q = p->current.start + p->current.length;
        while (*q == ' ' || *q == '\t') q++;
        if (q[0] == 'i' && q[1] == 'n' && !isalnum((unsigned char)q[2]) && q[2] != '_')
            return parseParLoop(p, parLine);
    }
    if (p->current.type != REA_TOKEN_LEFT_BRACE) {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected '{' to open par block.",
                "a par block lists its calls, `par { work(0); work(1); }`, or runs one per index, `par i in 0..n { work(i); }`.");
        p->hadError = true;
        return NULL;
    }
    aetherAdvance(p); /* consume '{' */

    AST *block = newASTNode(AST_COMPOUND, NULL);
    AST *joins = newASTNode(AST_COMPOUND, NULL); /* staged join statements */
    int handle = 0;
    /* Data-race guard: track which record-typed argument variable was passed to
     * which par branch. The same pointer-backed record handed to two branches is
     * written concurrently by the spawned threads -> a heap double-free
     * (SIGABRT/SIGTRAP), silent today (see PAR-001 below). Pointers into the arg
     * tokens (owned by the call nodes, which outlive this loop); no allocation. */
    AetherParSharedRec sharedRecs[64];
    int sharedRecCount = 0;
    while (p->current.type != REA_TOKEN_RIGHT_BRACE && p->current.type != REA_TOKEN_EOF &&
           !p->hadError) {
        int callLine = p->current.line;
        AST *stmt = parseStatement(p);
        if (!stmt) break;
        /* Extract the call expression from the parsed statement (a call statement is
         * AST_EXPR_STMT wrapping the call). */
        AST *call = NULL;
        if (stmt->type == AST_EXPR_STMT && stmt->left) {
            call = stmt->left;
            stmt->left = NULL;
            freeAST(stmt);
        } else {
            call = stmt; /* tolerate a bare call node */
        }
        /* Only direct call statements may appear in a par block. A non-call body
         * statement (e.g. `x = 5;` -> AST_ASSIGN, or an `fx { }` block) would
         * otherwise be wrapped in a spawn node and surface later as codegen's terse
         * "spawn expects procedure call" -- emitted twice, once with a bogus L0.
         * Reject it here with the legacy rewriter's message (translate.c: "only
         * direct call statements are allowed inside par blocks.") on the correct
         * line. The hint shows the shape: "direct call statement" alone did not
         * tell an agent testing the language what to write. */
        if (!call || call->type != AST_PROCEDURE_CALL) {
            reportAetherAstError(aetherSemanticGetSourcePath(), callLine, "par",
                                 "only direct call statements are allowed inside par blocks.",
                                 "every statement in `par { ... }` is a call of a function: put "
                                 "the work, printing included, in a `fn` and call it, e.g. "
                                 "`par { work(a, r1); work(b, r2); }`, then print the results "
                                 "after the block.");
            p->hadError = true;
            if (call) freeAST(call);
            freeAST(block);
            freeAST(joins);
            return NULL;
        }
        handle++;
        char handleName[64];
        snprintf(handleName, sizeof(handleName), "__aether_par_%d", handle);

        /* PAR-001: reject a record shared across par branches before it becomes a
         * concurrent double-free at runtime (aetherCheckParSharedRecords,
         * ast_checks.c). */
        if (aetherCheckParSharedRecords(p, call, handle, callLine, sharedRecs, &sharedRecCount,
                                        (int)(sizeof(sharedRecs) / sizeof(sharedRecs[0])))) {
            freeAST(call);
            freeAST(block);
            freeAST(joins);
            return NULL;
        }

        /* PAR-003 (tuple-return function shared across par branches) used to be
         * rejected here: tuple returns lowered to shared per-function globals,
         * so two branches calling the same tuple-returning function raced on
         * them. Now that tuple returns lower to a record returned by value
         * (each call gets its own VM-deep-copied result -- see
         * returnFromCall/pscalRecordObjCopy in pscal-core, and
         * parseTupleReturn / parseLetTupleDestructure), that defect class is
         * structurally impossible: nothing is shared, so there is nothing left
         * to detect. */

        /* int __aether_par_N = spawn <call>; */
        Token *hTok = newToken(TOKEN_IDENTIFIER, handleName, callLine, 0);
        AST *hVar = newASTNode(AST_VARIABLE, hTok);
        setTypeAST(hVar, TYPE_INT64);
        Token *intTok = newToken(TOKEN_IDENTIFIER, "int", callLine, 0);
        AST *intType = newASTNode(AST_TYPE_IDENTIFIER, intTok);
        setTypeAST(intType, TYPE_INT64);
        AST *spawnNode = newThreadSpawn(call);
        setTypeAST(spawnNode, TYPE_INT64);
        AST *decl = newASTNode(AST_VAR_DECL, NULL);
        addChild(decl, hVar);
        setLeft(decl, spawnNode);
        setRight(decl, intType);
        setTypeAST(decl, TYPE_INT64);
        addChild(block, decl);

        /* Stage  join __aether_par_N;  for after all spawns. */
        Token *jTok = newToken(TOKEN_IDENTIFIER, handleName, callLine, 0);
        AST *jVar = newASTNode(AST_VARIABLE, jTok);
        setTypeAST(jVar, TYPE_INT64);
        AST *joinNode = newThreadJoin(jVar);
        addChild(joins, joinNode);

        while (p->current.type == REA_TOKEN_SEMICOLON) aetherAdvance(p);
    }
    if (p->hadError) { /* reported where it was found */
        freeAST(block);
        freeAST(joins);
        return NULL;
    }
    if (p->current.type == REA_TOKEN_RIGHT_BRACE) {
        aetherAdvance(p);
    } else {
        reportAetherAstError(aetherSemanticGetSourcePath(), p->current.line, "parser",
                "expected '}' to close par block.", NULL);
        p->hadError = true;
    }
    /* Append the staged joins after the spawns, in order. */
    for (int i = 0; i < joins->child_count; i++) {
        addChild(block, joins->children[i]);
        joins->children[i] = NULL;
    }
    joins->child_count = 0;
    freeAST(joins);
    return block;
}

/* ------------------------------------------------------------------ */
/* Quantifiers (D58)                                                   */
/* ------------------------------------------------------------------ */

/* Whether hoists queued in this parser reach a statement: always in the main
 * parser, and in a contract clause's sub-parser, whose guard splices them
 * ahead of its test (buildContractGuard). Any other detached sub-parse drops
 * its queue, so a lowering there must not depend on it. */
bool aetherHoistsSpliced(const AetherParser *p) {
    return p && (!p->detachedText || p->contractHoists);
}

typedef struct {
    bool isAll;
    const char *resultName;
    int line;
} AetherQuantifierCtx;

static AST *buildBoolLiteral(bool v, int line) {
    Token *tok = newToken(v ? TOKEN_TRUE : TOKEN_FALSE, v ? "true" : "false", line, 0);
    AST *node = newASTNode(AST_BOOLEAN, tok);
    setTypeAST(node, TYPE_BOOLEAN);
    node->i_val = v ? 1 : 0;
    return node;
}

/* Is COND certainly not a Bool? Only shapes whose type the front end knows
 * for sure (rule 4 of the lowering contract: never trust var_type): a number
 * or string literal, arithmetic, or a name the inference table types as Int,
 * Real or Text (`all x in xs: x`). Anything else is left to the engine. */
static bool aetherQuantifierCondIsNotBool(AetherParser *p, const AST *cond) {
    if (!cond) return false;
    if (cond->type == AST_NUMBER || cond->type == AST_STRING) return true;
    if (cond->type == AST_BINARY_OP && cond->token) {
        switch (cond->token->type) {
            case TOKEN_PLUS: case TOKEN_MINUS: case TOKEN_MUL: case TOKEN_SLASH:
            case TOKEN_INT_DIV: case TOKEN_MOD:
                return true;
            default:
                return false;
        }
    }
    if (cond->type == AST_VARIABLE && cond->token && cond->token->value && p->bindings) {
        const char *t = bindingTableGet(p->bindings, cond->token->value,
                                        strlen(cond->token->value));
        return t && (strcmp(t, "Int") == 0 || strcmp(t, "Real") == 0 ||
                     strcmp(t, "Text") == 0);
    }
    return false;
}

/* The body of `all NAME in ...: COND` / `any NAME in ...: COND`, parsed after
 * the loop header has bound NAME:
 *
 *     COND_HOISTS;
 *     if (!COND) { __aether_q_N = false; break; }     -- all
 *     if (COND)  { __aether_q_N = true;  break; }     -- any
 *
 * COND's own hoists (a nested quantifier, a slice) run with each test, inside
 * the loop. COND runs to the end of the enclosing expression, as a `?:` branch
 * would: `all x in xs: x > 0 && x < 9` tests both comparisons. */
static AST *aetherQuantifierBody(AetherParser *p, void *ctxv) {
    AetherQuantifierCtx *q = (AetherQuantifierCtx *)ctxv;
    if (p->current.type != REA_TOKEN_COLON) {
        reportAetherAstError(aetherSemanticGetSourcePath(), q->line, "parser",
                "expected ':' before the condition of `all`/`any`.",
                "write `all x in xs: x > 0` or `any i in 0..n: xs[i] == t`.");
        p->hadError = true;
        return NULL;
    }
    aetherAdvance(p); /* consume ':' */
    int mark = p->pendingObjLitCount;
    AST *cond = parseExpr(p);
    if (!cond) {
        if (!p->hadError) aetherReportMissingExpr(p, "after ':' in `all`/`any`");
        p->hadError = true;
        return NULL;
    }
    if (aetherQuantifierCondIsNotBool(p, cond)) {
        reportAetherAstError(aetherSemanticGetSourcePath(), q->line, "quantifier",
                "the condition of `all`/`any` must be a Bool.",
                "compare the element, for example `all x in xs: x > 0`.");
        p->hadError = true;
        freeAST(cond);
        return NULL;
    }
    AST *hoists = aetherTakePendingHoists(p, mark);
    AST *test = cond;
    if (q->isAll) {
        Token *notTok = newToken(TOKEN_NOT, "!", q->line, 0);
        test = newASTNode(AST_UNARY_OP, notTok);
        setLeft(test, cond);
        setTypeAST(test, TYPE_BOOLEAN);
    }
    AST *decided = newASTNode(AST_COMPOUND, NULL);
    addChild(decided, buildNameAssignStmt(q->resultName, TYPE_BOOLEAN,
                                          buildBoolLiteral(!q->isAll, q->line), q->line));
    addChild(decided, newASTNode(AST_BREAK, NULL));
    AST *ifNode = newASTNode(AST_IF, NULL);
    setLeft(ifNode, test);
    setRight(ifNode, decided);
    AST *body = hoists ? hoists : newASTNode(AST_COMPOUND, NULL);
    body->i_val = 0;
    addChild(body, ifNode);
    return body;
}

/* `all NAME in COLLECTION: COND`, `any NAME in LOW..HIGH [step D]: COND`: a
 * Bool expression (D58). The header is a `loop` header (parseLoopRangeWith:
 * arrays, Text, ToonNode arrays, ranges and `step`); the loop stops at the
 * first element that decides the answer. Queues
 *
 *     let __aether_q_N: Bool = true;          -- false for `any`
 *     { <the loop over NAME, body from aetherQuantifierBody> }
 *
 * and returns `__aether_q_N`. NAME is declared inside the loop block, so it is
 * visible only in COND; an empty collection or range leaves the initial value
 * (`all` is true, `any` is false). The current token is `all` or `any`. */
AST *aetherParseQuantifier(AetherParser *p) {
    bool isAll = p->current.length == 3 && strncmp(p->current.start, "all", 3) == 0;
    int line = p->current.line;
    aetherAdvance(p); /* consume 'all' / 'any' */
    char resultName[48];
    snprintf(resultName, sizeof(resultName), "__aether_q_%d", p->nextObjLitId++);
    AetherQuantifierCtx ctx = { isAll, resultName, line };
    AST *loop = parseLoopRangeWith(p, aetherQuantifierBody, &ctx);
    if (!loop) {
        p->hadError = true;
        return NULL;
    }
    AST *decl = buildTypedLetDecl(resultName, "Bool", buildBoolLiteral(isAll, line), line);
    if (!decl) {
        freeAST(loop);
        p->hadError = true;
        return NULL;
    }
    if (p->bindings) bindingTableSet(p->bindings, resultName, "Bool");
    loop->i_val = 0; /* a real block: NAME and the loop temps stay inside it */
    AST *outer = newASTNode(AST_COMPOUND, NULL);
    outer->i_val = 1; /* splice into the surrounding block */
    addChild(outer, decl);
    addChild(outer, loop);
    pushPendingObjLit(p, outer);
    return buildVarRef(resultName, TYPE_BOOLEAN, line);
}
