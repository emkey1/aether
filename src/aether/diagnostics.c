#include "aether/matlab_hints.h"
#include "aether/sh_hints.h"
#include "aether/fortran_hints.h"
#include "aether/vb_hints.h"
#include "aether/diagnostics.h"
#include "core/globals.h"
#include "core/type_registry.h"
#include "aether/ast_prepasses.h"
#include "aether/parser.h"
#include "aether/semantic.h"
#include "aether/lua_hints.h"
#include "aether/julia_hints.h"
#include "aether/elixir_hints.h"
#include "aether/py_hints.h"
#include "aether/r_hints.h"
#include "backend_ast/builtin.h"
#include "vm/vm_fx_policy.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *aetherInferDiagnosticCode(const char *kind, const char *detail) {
    if (kind) {
        if (strcmp(kind, "parser") == 0) {
            return "SYN-001";
        }
        if (strcmp(kind, "compatibility") == 0 && detail) {
            if (strstr(detail, "missing import") || strstr(detail, "module")) {
                return "IMP-001";
            }
        }
        if (strcmp(kind, "effect") == 0) {
            return "FX-001";
        }
        if (strcmp(kind, "purity") == 0 || strcmp(kind, "contract") == 0) {
            return "ANN-001";
        }
        if (strcmp(kind, "import") == 0) {
            return "IMP-001";
        }
        /* A malformed `toon:` block marker (ast_prepasses.c): a syntax
         * error with its own "TOON" label. */
        if (strcmp(kind, "TOON") == 0) {
            return "SYN-001";
        }
        if (strcmp(kind, "scope") == 0) {
            return "SCOPE-001";
        }
        /* A print placeholder (`println("{} items", n)`, `"%.2f"`): W6-04, D48. */
        if (strcmp(kind, "format") == 0) {
            return "FMT-001";
        }
        /* `//` after an expression, a comment that reads as floor division:
         * W8-14, D45. */
        if (strcmp(kind, "slash-comment") == 0) {
            return "DIV-002";
        }
        /* Wrong argument count for a real builtin. Distinct from BUILT-001,
         * which is "this helper does not exist at all" -- here the name is
         * right and only the call shape is wrong, so the guide fix is the
         * signature, not the helper surface. semantic.c emits this explicitly
         * via reportAetherErrorCoded; this entry is the kind-based backstop. */
        if (strcmp(kind, "builtin") == 0) {
            return "BUILT-002";
        }
        /* Implicit Real -> Int truncation. A warning, not an error: `int(x)` is
         * the explicit spelling and is never flagged. semantic.c emits this
         * explicitly via reportAetherWarningCoded; kind-based backstop only. */
        if (strcmp(kind, "narrowing") == 0) {
            return "NARROW-001";
        }
        /* A scalar parameter its caller expects to move (D77): a warning,
         * emitted explicitly by experiment.c; kind-based backstop only. */
        if (strcmp(kind, "parameter") == 0) {
            return "PARAM-001";
        }
        if (strcmp(kind, "redeclaration") == 0) {
            return "NAME-001";
        }
        /* Tuple feature-limitation diagnostics (narrow tuple returns): a
         * tuple-return call bound to one name, destructuring a non-tuple/undefined
         * callee, an arity mismatch, or a tuple-return method. These all point at
         * the same TUP-001 guide section. Kept as a distinct "tuple" kind (not the
         * former placeholder "feature") so the code->guide map resolves and the
         * human message reads "Aether tuple parser error". Internal "tuple ...
         * rewrite failed" defects and @post-slot errors use other kinds, so they
         * are intentionally not captured here. */
        if (strcmp(kind, "tuple") == 0) {
            return "TUP-001";
        }
        /* Constant record/type field default-value boundary: a declared field
         * default that is not a compile-time constant (references another field,
         * `self`, or calls a function). Points at the FIELD-003 guide section,
         * which documents `field: Type = <const>` and directs computed values to
         * construction-time `new T { field: value }`. */
        if (strcmp(kind, "field-default") == 0) {
            return "FIELD-003";
        }
        /* Array-parameter mutation with no observable effect on the caller:
         * arrays are value-copied at the call boundary (unlike records,
         * which are pointer-backed), so an indexed write into an array
         * parameter inside a Void function never propagates back. Points
         * at the ARR-001 guide section explaining the value/reference
         * asymmetry and the mutate-and-return idiom. */
        if (strcmp(kind, "array-mutation") == 0) {
            return "ARR-001";
        }
        /* The slice sugar `v[a..b]` on a value that is not an array or a Text,
         * or whose type cannot be named where the slice is written. A
         * wrong-type-for-the-operation error. */
        if (strcmp(kind, "slice") == 0) {
            return "TYPE-001";
        }
        /* A one-dimensional array indexed twice (`let dp: Int[]; dp[i][j]`).
         * Distinct from TYPE-001 because the fix is specific and mechanical --
         * change the declaration's rank, or flatten to one index -- and worth
         * its own guide section rather than being folded into the general
         * annotate-your-types advice. */
        if (strcmp(kind, "array-rank") == 0) {
            return "ARR-002";
        }
        /* Bitwise operator whose right operand is a comparison, e.g.
         * `flags & mask != 0`. `& | ^` bind looser than the comparisons, so
         * this groups as `flags & (mask != 0)`, an Int combined with a Bool
         * (an error since D88; a warning before). Also chained comparisons
         * and a bare `not` before one (D32). */
        if (strcmp(kind, "precedence") == 0) {
            return "PREC-001";
        }
        /* A type name in a declaration that never resolved -- neither a builtin
         * type nor a `type` declared in this program or an imported module.
         * Distinct from TYPE-001, which is a real type used wrongly: here the
         * name itself does not exist, so the fix is the spelling and not the
         * usage. It earns its own code because without it the mistake is
         * completely silent -- an unresolved annotation lowers to an untyped
         * slot that accepts any value, so `-> Strng` type-checks nothing and
         * the program runs to completion. */
        if (strcmp(kind, "unknown-type") == 0) {
            return "TYPE-002";
        }
        /* A `fn` declared inside a function body (or any block). Aether has
         * no nested functions or closures (D49, D50); FUNC-001 is the rule
         * that functions are top-level names, not values. */
        if (strcmp(kind, "nested-fn") == 0) {
            return "FUNC-001";
        }
        /* Retired: under D62 a nested function assigning a local or
         * parameter of its enclosing function was FUNC-002. D64 (language
         * 2026-10-18-1) makes that legal, so nothing emits this kind; the
         * code stays reserved so archived diagnostics keep their meaning. */
        if (strcmp(kind, "nested-assign") == 0) {
            return "FUNC-002";
        }
        /* The condition of `all`/`any` (D58) is not a Bool. */
        if (strcmp(kind, "quantifier") == 0) {
            return "TYPE-001";
        }
    }

    if (!detail) {
        return NULL;
    }

    if (strstr(detail, "Unexpected token")) {
        return "SYN-001";
    }
    if (strstr(detail, "explicit return type") || strstr(detail, "a return type follows `->`")) {
        return "SYN-001";
    }
    if (strstr(detail, "type fields must end with ';', not ','")) {
        return "SYN-001";
    }
    if (strstr(detail, "cannot be used as a")) {
        /* reserved word / operator word used as a field or method name */
        return "SYN-001";
    }
    if (strstr(detail, "cannot infer the type of")) {
        return "TYPE-001";
    }
    /* A constant record-field default whose value type does not match the
     * declared field type (e.g. `value: Int = "x"`). A plain type error -- the
     * fix is to match the type or move the value to construction -- so it points
     * at the TYPE-001 guide section, not the FIELD-003 constant-boundary one. */
    if (strstr(detail, "field default value type mismatch")) {
        return "TYPE-001";
    }
    if (strstr(detail, "@pre must annotate the next function declaration") ||
        strstr(detail, "@post must annotate the next function declaration") ||
        strstr(detail, "cannot call effectful builtin") ||
        strstr(detail, "cannot call non-pure function")) {
        return "ANN-001";
    }
    if (strstr(detail, "tuple return types are not supported yet")) {
        return "TUP-001";
    }
    /* rea's "ambiguous reference to 'shared'." for a name two imported modules
     * both export was the one uncoded compile-time error a model tester met
     * (2026-11-30). One name meaning two things is NAME-001's rule. */
    if (strstr(detail, "ambiguous reference to '")) {
        return "NAME-001";
    }
    /* rea's "'x' is not exported from module 'M'." for `M.x(...)`: a name not
     * in scope through that module (a model tester, 2026-12-02). */
    if (strstr(detail, "is not exported from module '") ||
        strstr(detail, "is not a value exported from module '")) {
        return "SCOPE-001";
    }
    /* rea's "'pi' is not callable.": a module's constant that is called. */
    if (strstr(detail, "' is not callable.")) {
        return "FUNC-001";
    }
    /* `K = 5;` on a const: the code the nested-function check gives it. */
    if (strstr(detail, "cannot assign to constant '")) {
        return "SYN-001";
    }
    /* TOON handle-kind / helper-argument misuse. The argument-position patterns
     * are anchored on the toon_ helper name ("call to 'toon_...") so an
     * unrelated message that merely mentions "first argument" is not swallowed
     * into TOON-001. The cross-assign / must-use-ToonX backstops mirror the
     * semantic.c sites that now emit [TOON-001] explicitly. */
    if (strstr(detail, "opaque TOON handle") ||
        strstr(detail, "expects a ToonDoc handle") ||
        strstr(detail, "expects a ToonNode handle") ||
        strstr(detail, "cannot assign ToonDoc handle") ||
        strstr(detail, "cannot assign ToonNode handle") ||
        strstr(detail, "must use ToonDoc when initialized") ||
        strstr(detail, "must use ToonNode when initialized") ||
        (strstr(detail, "call to 'toon_") &&
         (strstr(detail, " first argument") ||
          strstr(detail, " second argument") ||
          strstr(detail, " third argument")))) {
        return "TOON-001";
    }
    /* MStream handle misuse: mirrors the semantic.c sites that emit [MS-001]
     * explicitly. Checked before the generic scalar "must use ... when
     * initialized from" backstop so stream-handle mismatches resolve here. */
    if (strstr(detail, "opaque MStream handle") ||
        strstr(detail, "expects a MStream handle") ||
        strstr(detail, "cannot assign MStream handle") ||
        strstr(detail, "must use MStream when initialized")) {
        return "MS-001";
    }
    /* Scalar binding/assignment mismatches from the semantic pass (which now
     * emits [TYPE-001] at the site; these are backstops for any uncoded copy of
     * the same wording). Checked after the ToonDoc/ToonNode block so handle
     * mismatches keep resolving to TOON-001. */
    if ((strstr(detail, "cannot assign") && strstr(detail, " binding")) ||
        (strstr(detail, "must use") && strstr(detail, "when initialized from"))) {
        return "TYPE-001";
    }
    /* An inferred `let`/`const` with neither a type annotation nor an
     * initializer to infer from (ast_parser.c parseLet). Same fix class as
     * "cannot infer the type of": annotate the type. */
    if (strstr(detail, "requires a type or an initializer")) {
        return "TYPE-001";
    }
    if (strstr(detail, "requires an fx block")) {
        return "FX-001";
    }
    if (strstr(detail, "unable to open module") ||
        strstr(detail, "a module cannot `use` a module that uses it")) {
        return "IMP-001";
    }
    if (strstr(detail, "not in scope")) {
        return "SCOPE-001";
    }
    if (strstr(detail, "Unknown field")) {
        return "FIELD-002";
    }
    /* A call that does not fit the function it names (rea's report). */
    if (strstr(detail, "Not enough arguments for '") || strstr(detail, "Too many arguments for '")) {
        return "TYPE-001";
    }
    if (strstr(detail, "fallthrough path with no return value")) {
        return "FLOW-001";
    }
    /* Empty `ret;` in a non-Void function. Distinct from FLOW-001 (fallthrough):
     * here a return statement exists but supplies no value, so the fix differs
     * ("give the return a value" vs "add a return"). */
    if (strstr(detail, "return requires a value")) {
        return "FLOW-002";
    }
    /* Non-call statement inside a `par { ... }` block. Distinct from PAR-001
     * (the shared-record data race, emitted with a hardcoded [PAR-001]); this is
     * the par-arity rule (only direct call statements are allowed). */
    if (strstr(detail, "only direct call statements")) {
        return "PAR-002";
    }

    return NULL;
}

// Emits a one-line pointer back into the language guide for a diagnostic code,
// so the compiler↔guide self-correction loop does not depend on the model
// already knowing that, e.g., FX-001 maps to the "Effects (FX-001)" section.
// No-op when code is NULL (an uncoded diagnostic). Deliberately guide-agnostic
// (no filename): the caller may have either guide in context, both, or
// neither, and all three guides key their sections on the same diagnostic code.
void aetherReportGuideHelp(const char *code) {
    if (!code) {
        return;
    }
    fprintf(stderr, "help: see %s in the Aether guide\n", code);
}

/* Repair hints for names models invent for the TOON and MStream helpers. The
 * engine prints one under "[SCOPE-001] identifier 'x' not in scope." (rea's
 * unknownIdentifierHint hook); without it the repair pass has only the name
 * and guesses again. The entries are the wrong guesses the Qwen3.8 fine-tune
 * pilot and the boards made (the full guide's "Structured data: TOON"). */
typedef struct {
    const char *wrong;
    const char *hint;
} AetherNameHint;

#define AETHER_TOON_VALUE_HINT(kind) \
    "did you mean 'toon_" kind "_value(node)'? A node's own value takes the " \
    "'_value' suffix; a field of an object node is 'toon_get_" kind "(node, key)'."

/* `null` drew "write `nil` for a record that is not set", and a TypeScript
 * function that returns `null` for none was told on its own line to return
 * `(T, Bool)`: the caller's `o == nil` then compared a record that is always
 * set (a model tester's TypeScript series, walked ahead of round 695). The Bool
 * comes first; `nil` stays for a record variable. */
#define kAetherNoNull "Aether has no `null`: a function that may have no result returns `(T, Bool)`, and its " \
                      "caller writes `let (x, ok) = f(...);` and tests `!ok`; a record variable not yet set is " \
                      "`nil`. Int, Real, Text, Bool and arrays have no empty value."
static const AetherNameHint kAetherNameHints[] = {
    { "try_toon_parse", "a Text has no checked parse: 'toon_parse(t)' stops the program when the text is not "
                        "JSON; for a file, 'let (doc, ok) = try_toon_parse_file(path);'." },
    { "try_toon_parse_text", "a Text has no checked parse: 'toon_parse(t)' stops the program when the text is "
                             "not JSON; for a file, 'let (doc, ok) = try_toon_parse_file(path);'." },
    { "toon_get_root", "did you mean 'toon_root(doc)'? It returns the document's root ToonNode." },
    { "toon_root_node", "did you mean 'toon_root(doc)'? It returns the document's root ToonNode." },
    { "toon_get_key", "did you mean 'toon_key(node, key)'? It returns the field's ToonNode." },
    { "toon_get_field", "did you mean 'toon_key(node, key)'? It returns the field's ToonNode." },
    { "toon_get_node", "did you mean 'toon_key(node, key)'? It returns the field's ToonNode." },
    { "toon_get_at", "did you mean 'toon_at(node, i)'? It returns the array element's ToonNode." },
    { "toon_get_index", "did you mean 'toon_at(node, i)'? It returns the array element's ToonNode." },
    { "toon_get_item", "did you mean 'toon_at(node, i)'? It returns the array element's ToonNode." },
    { "toon_index", "did you mean 'toon_at(node, i)'? It returns the array element's ToonNode." },
    { "toon_get_str", "did you mean 'toon_get_text(node, key)'? TOON strings are Text." },
    { "toon_get_string", "did you mean 'toon_get_text(node, key)'? TOON strings are Text." },
    { "toon_get_float", "did you mean 'toon_get_real(node, key)'?" },
    { "toon_get_double", "did you mean 'toon_get_real(node, key)'?" },
    { "toon_get_number", "did you mean 'toon_get_real(node, key)'?" },
    { "toon_get_boolean", "did you mean 'toon_get_bool(node, key)'?" },
    { "toon_int", AETHER_TOON_VALUE_HINT("int") },
    { "toon_text", AETHER_TOON_VALUE_HINT("text") },
    { "toon_str", AETHER_TOON_VALUE_HINT("text") },
    { "toon_string", AETHER_TOON_VALUE_HINT("text") },
    { "toon_bool", AETHER_TOON_VALUE_HINT("bool") },
    { "toon_real", AETHER_TOON_VALUE_HINT("real") },
    { "toon_float", AETHER_TOON_VALUE_HINT("real") },
    { "toon_length", "did you mean 'toon_len(node)'?" },
    { "toon_size", "did you mean 'toon_len(node)'?" },
    { "toon_count", "did you mean 'toon_len(node)'?" },
    { "toon_free", "did you mean 'toon_close(doc)'?" },
    { "has_toon_parser", "did you mean 'has_toon()'?" },
    { "yyjson_parse_file", "did you mean 'toon_parse_file(path)'? TOON helpers read JSON; it returns a ToonDoc." },
    { "yyjson_read_file", "did you mean 'toon_parse_file(path)'? TOON helpers read JSON; it returns a ToonDoc." },
    { "json_parse_file", "did you mean 'toon_parse_file(path)'? TOON helpers read JSON; it returns a ToonDoc." },
    { "yyjson_parse", "did you mean 'toon_parse(text)'? TOON helpers read JSON; it returns a ToonDoc." },
    { "yyjson_read", "did you mean 'toon_parse(text)'? TOON helpers read JSON; it returns a ToonDoc." },
    /* MStream: invented spellings of the snake_case family (D61, D66). */
    { "mstream_create", "did you mean 'mstream_new()'?" },
    { "mstreamnew", "did you mean 'mstream_new()'?" },
    { "mstream_from_string", "did you mean 'mstream_from_text(text)'?" },
    { "mstream_buffer", "did you mean 'mstream_text(ms)'? It returns the stream's bytes as Text." },
    { "mstream_to_text", "did you mean 'mstream_text(ms)'?" },
    { "mstream_append", "did you mean 'mstream_write_text(ms, text)' or 'mstream_write_byte(ms, b)'?" },
    { "mstream_write", "did you mean 'mstream_write_text(ms, text)' or 'mstream_write_byte(ms, b)'?" },
    { "mstream_append_bytes", "did you mean 'mstream_write_text(ms, text)'?" },
    { "mstream_write_bytes", "did you mean 'mstream_write_text(ms, text)'?" },
    { "mstream_append_string", "did you mean 'mstream_write_text(ms, text)'?" },
    { "mstream_write_string", "did you mean 'mstream_write_text(ms, text)'?" },
    { "mstream_write_str", "did you mean 'mstream_write_text(ms, text)'?" },
    { "mstream_append_str", "did you mean 'mstream_write_text(ms, text)'?" },
    { "mstream_append_char", "did you mean 'mstream_write_byte(ms, ord(ch))'?" },
    { "mstream_write_char", "did you mean 'mstream_write_byte(ms, ord(ch))'?" },
    { "mstream_put", "did you mean 'mstream_write_text(ms, text)' or 'mstream_write_byte(ms, b)'?" },
    { "mstreamappendbytes", "did you mean 'mstream_write_text(ms, text)'?" },
    { "mstreamappendtext", "did you mean 'mstream_write_text(ms, text)'?" },
    { "mstreamwritetext", "did you mean 'mstream_write_text(ms, text)'?" },
    { "mstreamwritebyte", "did you mean 'mstream_write_byte(ms, b)'?" },
    { "mstreamwrite", "did you mean 'mstream_write_text(ms, text)' or 'mstream_write_byte(ms, b)'?" },
    { "mstreamlength", "did you mean 'mstream_length(ms)'?" },
    { "mstream_size", "did you mean 'mstream_length(ms)'?" },
    { "mstream_len", "did you mean 'mstream_length(ms)'?" },
    { "mstream_load_from_file", "did you mean 'mstream_load(path)'? It returns a new MStream." },
    { "mstream_load_file", "did you mean 'mstream_load(path)'? It returns a new MStream." },
    { "mstreamloadfile", "did you mean 'mstream_load(path)'? It returns a new MStream." },
    { "mstream_save_to_file", "did you mean 'mstream_save(ms, path)'?" },
    { "mstream_close", "did you mean 'mstream_free(ms)'?" },
    /* Files, stdin, arguments and the clock (D60). */
    { "create_file", "did you mean 'write_file(path, text)'?" },
    { "write_text", "did you mean 'write_file(path, text)'?" },
    { "read_text", "did you mean 'read_file(path)'?" },
    { "file_read", "did you mean 'read_file(path)'?" },
    { "file_write", "did you mean 'write_file(path, text)'?" },
    { "remove_file", "did you mean 'delete_file(path)'?" },
    { "exists", "did you mean 'file_exists(path)'?" },
    { "path_exists", "did you mean 'file_exists(path)'?" },
    { "input", "did you mean 'read_line()'? It returns the next stdin line, \"\" at the end." },
    { "readline", "did you mean 'read_line()'?" },
    { "read_input", "did you mean 'read_line()' or 'read_all_stdin()'?" },
    { "read_stdin", "did you mean 'read_all_stdin()'?" },
    { "argv", "did you mean 'args()'? It is a Text[] of the arguments after the program." },
    { "get_args", "did you mean 'args()'?" },
    { "now", "did you mean 'now_text()' or 'clock_ms()'?" },
    { "time_ms", "did you mean 'clock_ms()'?" },
    { "current_time_ms", "did you mean 'clock_ms()'?" },
    { "monotonic", "did you mean 'monotonic_ms()'? It counts milliseconds on a clock that never steps back." },
    { "to_hex", "did you mean 'int_to_hex(n, digits)'?" },
    { "hex", "did you mean 'int_to_hex(n, digits)'?" },
    { "to_bin", "did you mean 'int_to_bin(n, digits)'?" },
    { "popcount", "did you mean 'bit_count(n)'?" },
    { "popcnt", "did you mean 'bit_count(n)'?" },
    { "gettickcount64", "did you mean 'monotonic_ms()'?" },
    { "gettickcount", "did you mean 'monotonic_ms()'?" },
    { "hexstr", "did you mean 'int_to_hex(n, digits)'?" },
    { "binstr", "did you mean 'int_to_bin(n, digits)'?" },
    /* Quantifiers are expressions, not functions (D58). */
    { "all", "write the quantifier `all x in xs: cond` (or `all i in 0..n: cond`); it is a Bool expression, in a contract too." },
    { "any", "write the quantifier `any x in xs: cond` (or `any i in 0..n: cond`); it is a Bool expression, in a contract too." },
    /* Text and arrays (D56, D57). */
    { "strlen", "did you mean 'len(s)'? It counts the characters of a Text, the elements of an "
                "array or the keys of a map." },
    { "string_length", "did you mean 'len(s)'? It counts the characters of a Text." },
    { "to_upper", "did you mean 'upper(s)'?" },
    /* C#'s `string.Format(...)`, `string.Join(...)`, `int.Parse(t)` and
     * `double.Parse(t)` (a model tester's Java series, checked ahead of round
     * 511): `int` had no hint. C++'s `string(n, '*')` names the repeat
     * (a C++ walk, 2026-12-06). */
    { "string", "to make a Text, write `int_to_text(n)`, `format_float(x, 2)` for a Real with two decimals, "
                "`join(xs, sep)`, or join with `+`: `\"\" + x`; C++'s `string(n, 'c')` is `repeat(\"c\", n)`." },
    { "int", "convert with builtins: `parse_int(t)` (or `try_parse_int(t)` to check it) and `int_to_text(n)`." },
    { "long", "convert with builtins: `parse_int(t)` (or `try_parse_int(t)` to check it) and `int_to_text(n)`." },
    { "double", "convert with builtins: `parse_float(t)` (or `try_parse_real(t)` to check it) and `format_float(x, 2)`." },
    /* Java's `String.valueOf(n)`, `String.format("%.2f", x)` and
     * `String.join(", ", xs)` (a model tester's Java series, checked ahead
     * of round 503). */
    /* Swift's `counts[String(w)]` on a word from `split` (a Swift walk ahead
     * of round 627): a Text already. */
    { "String", "to make a Text, write `int_to_text(n)`, `format_float(x, 2)` for a Real with two decimals, "
                "`join(xs, sep)`, or join with `+`: `\"\" + x`; Swift's `String(w)` of a value that is a Text "
                "already, a word from `split`, is just `w`." },
    /* Swift's `nums.indices` (a Swift walk ahead of round 627). */
    { "indices", "Swift's `xs.indices` is a loop over the positions, `loop i in 0..length(xs) { ... }`, and their "
                 "count is `length(xs)`." },
    { "sprintf", "join the parts with `+`; `format_float(x, 2)` gives a Real two decimals." },
    { "to_lower", "did you mean 'lower(s)'?" },
    { "uppercase", "did you mean 'upper(s)'?" },
    { "lowercase", "did you mean 'lower(s)'?" },
    { "tolower", "did you mean 'lower(s)'?" },
    { "startswith", "did you mean 'starts_with(s, p)'?" },
    { "endswith", "did you mean 'ends_with(s, p)'?" },
    { "indexof", "did you mean 'index_of(s, x)'? -1 when absent." },
    { "find", "did you mean 'index_of(s, x)'? -1 when absent." },
    { "substring", "take a slice: `s[a..b]` (from a, up to but not including b)." },
    { "substr", "take a slice: `s[a..b]` (from a, up to but not including b)." },
    { "slice", "take a slice: `s[a..b]` (from a, up to but not including b)." },
    { "sort", "did you mean 'sorted(xs)'? It returns a new array." },
    { "reverse", "did you mean 'reversed(xs)'? It returns a new array." },
    { "minimum", "did you mean 'min_of(xs)'?" },
    { "maximum", "did you mean 'max_of(xs)'?" },
    { "parse_int_checked", "did you mean 'try_parse_int(t)'? It returns (value, ok)." },
    { "try_parse_float", "did you mean 'try_parse_real(t)'? It returns (value, ok)." },
    { "round_half_up", "did you mean 'round_to(x, digits)'? It rounds half away from zero." },
    /* `PI`, `atan` and `ignore` are 28 of the 100 names the I9-F runs of
     * 2026-12-14 to 16 reached for in vain; the rest are their siblings. A
     * `const` cannot hold a call, and a `let` in main is not seen by another
     * function, so the constant is written out. */
    { "PI", "there is no `PI`: declare it at the top of the file, `const PI: Real = 3.141592653589793;`." },
    { "pi", "there is no `pi`: declare it at the top of the file, `const pi: Real = 3.141592653589793;`, and write "
            "`pi`, not `pi()`." },
    { "M_PI", "there is no `M_PI`: declare `const PI: Real = 3.141592653589793;` at the top of the file and write "
              "`PI`." },
    { "atan", "did you mean 'arctan(x)'? For two arguments it is 'atan2(y, x)'." },
    { "asin", "did you mean 'arcsin(x)'?" },
    { "acos", "did you mean 'arccos(x)'?" },
    { "log", "the natural logarithm is `ln(x)`, and base 10 is `log10(x)`; to print a message, write `println(...)` "
             "inside `fx { ... }`." },
    /* `ignore(delete_file(p));`: a second `let _ = ...` in one scope is
     * NAME-001, so the plain call is the form to name. */
    { "ignore", "to drop a result, write the call as a statement: `ignore(f(x));` is `f(x);`." },
    /* Character classes (D67): C/Python spellings without the underscore. */
    { "isdigit", "did you mean 'is_digit(t)'?" },
    { "isalpha", "did you mean 'is_alpha(t)'?" },
    { "isalnum", "did you mean 'is_alnum(t)'?" },
    { "isspace", "did you mean 'is_space(t)'?" },
    { "isupper", "did you mean 'is_upper(t)'?" },
    { "islower", "did you mean 'is_lower(t)'?" },
    { "is_letter", "did you mean 'is_alpha(t)'?" },
    { "is_whitespace", "did you mean 'is_space(t)'?" },
    /* Maps (D68): another language's dictionary spellings. */
    { "dict", "a map is `let m: Map[Text, Int] = {};` (Text keys); read `m[k]`, write `m[k] = v;`." },
    { "Dict", "a map is `let m: Map[Text, Int] = {};` (Text keys); read `m[k]`, write `m[k] = v;`." },
    { "HashMap", "a map is `let m: Map[Text, Int] = {};` (Text keys); read `m[k]`, write `m[k] = v;`." },
    { "Map", "a map literal is `{\"k\": v}`, and `{}` with a declared type: `let m: Map[Text, Int] = {};`." },
    { "map_new", "a map literal is `{\"k\": v}`, and `{}` with a declared type: `let m: Map[Text, Int] = {};`." },
    { "new_map", "a map literal is `{\"k\": v}`, and `{}` with a declared type: `let m: Map[Text, Int] = {};`." },
    { "has_key", "did you mean 'has(m, k)'?" },
    { "contains_key", "did you mean 'has(m, k)'?" },
    { "delete", "to take a key out of a map, write `remove(m, key);`." },
    { "put", "to store in a map, write `m[key] = value;`." },
    { "haskey", "did you mean 'has(m, k)'?" },
    /* Julia's text functions, once its blocks and `tryparse` are mended and the
     * program no longer reads as Julia (a model tester's round 1180: `strip`
     * had no hint). */
    { "strip", "did you mean 'trim(s)'? It trims both ends." },
    { "lstrip", "Aether's 'trim(s)' trims both ends; it has no left-only trim." },
    { "rstrip", "Aether's 'trim(s)' trims both ends; it has no right-only trim." },
    { "isempty", "write `length(x) == 0`: 'length' counts a Text's characters, a list's elements or a map's keys." },
    { "occursin", "did you mean 'contains(s, x)'? Julia's `occursin(x, s)` has the text second." },
    { "get_or", "did you mean 'get(m, k, default)'?" },
    { "get_or_default", "did you mean 'get(m, k, default)'?" },
    { "getordefault", "did you mean 'get(m, k, default)'?" },
    { "map_get", "write `m[k]`, or 'get(m, k, default)' when the key may be absent." },
    { "map_set", "write `m[k] = v;`." },
    { "map_put", "write `m[k] = v;`." },
    { "map_has", "did you mean 'has(m, k)'?" },
    { "map_remove", "did you mean 'remove(m, k)'?" },
    { "map_keys", "did you mean 'keys(m)'?" },
    { "map_len", "did you mean 'length(m)'? It counts a map's keys." },
    { "map_size", "did you mean 'length(m)'? It counts a map's keys." },
    { "map_values", "did you mean 'values(m)'?" },
    { "items", "loop over a map's keys: `loop k in m { ... m[k] ... }`." },
    { "pop", "did you mean 'remove(m, k)'? Read `m[k]` first if you need the value." },
    { "del", "did you mean 'remove(m, k)'?" },
    /* Literals as other languages spell them. Names are case-sensitive (D70),
     * so these were a bare SCOPE-001, or a TYPE-001 asking for a type. */
    { "True", "write `true`: the Bool literals are lowercase `true` and `false`." },
    { "False", "write `false`: the Bool literals are lowercase `true` and `false`." },
    { "None", kAetherNoNull },
    { "null", kAetherNoNull },
    { "NULL", kAetherNoNull },
    { "nullptr", kAetherNoNull },
    /* TypeScript's and JavaScript's `isNaN(qty)` after `parseInt(...)`: a bare
     * SCOPE-001 (a model tester's TypeScript series, walked ahead of round
     * 693). */
    { "isNaN", "Aether has no NaN: read the number with `let (n, ok) = try_parse_int(t);` (or `try_parse_real` for a "
               "Real), and `isNaN(n)` is `!ok`." },
    { "NaN", "Aether has no NaN: read a number with `let (x, ok) = try_parse_real(t);`, and test `!ok`." },
    /* TypeScript's `Array.from(revenue.entries()).sort((a, b) => b[1] - a[1])`:
     * "'from' is not a builtin or a function in this program" (a model
     * tester's TypeScript series, walked ahead of round 696). */
    { "from", "Aether has no `Array.from` and no closures: to rank a map's entries, make a record "
              "`type Entry { key: Text; n: Real; }`, fill a list with `loop k in m { es = es + [new Entry { key: k, "
              "n: m[k] }]; }`, then `sorted_by_desc(es, \"n\")`." },
    /* PHP's array functions: each a bare SCOPE-001 (a model tester's PHP
     * series, walked ahead of round 728). The arguments come in PHP's order,
     * so each hint names Aether's. */
    { "array", "a list is written `[\"a\", \"b\"]` (a `Text[]`) and a map `{\"a\": 1}` (a `Map[Text, Int]`); "
               "PHP's `array(...)` is one of them." },
    { "explode", "PHP's `explode(sep, s)` is `split(s, sep)`, the Text first; it gives a `Text[]`." },
    { "implode", "PHP's `implode(sep, xs)` is `join(xs, sep)`, the `Text[]` first." },
    { "in_array", "PHP's `in_array(v, xs)` is `contains(xs, v)`, the list first; a map's key is `has(m, k)`." },
    { "isset", "test a map's key with `has(m, k)`: `if has(counts, w) { counts[w] += 1; } else { counts[w] = 1; }`; "
               "a variable is always set, so it needs no test." },
    { "array_key_exists", "PHP's `array_key_exists(k, m)` is `has(m, k)`, the map first." },
    { "ksort", "a map is not sorted in place: read its keys in order with `loop k in sorted(keys(m)) { ... }`." },
    { "krsort", "a map is not sorted in place: read its keys in reverse order with "
                "`loop k in sorted_desc(keys(m)) { ... }`." },
    { "arsort", "a map is not sorted in place: to rank its entries by value, make a record "
                "`type Entry { key: Text; n: Int; }`, fill a list with `loop k in m { es = es + [new Entry { key: k, "
                "n: m[k] }]; }`, then `sorted_by_desc(es, \"n\")` (`sorted_by` for `asort`)." },
    { "asort", "a map is not sorted in place: to rank its entries by value, make a record "
               "`type Entry { key: Text; n: Int; }`, fill a list with `loop k in m { es = es + [new Entry { key: k, "
               "n: m[k] }]; }`, then `sorted_by(es, \"n\")` (`sorted_by_desc` for `arsort`)." },
    { "usort", "a list is not sorted in place, and functions are not values: `sorted(xs)` returns a new list, and "
               "`sorted_by(rs, \"field\")` a list of records by one field." },
    { "array_keys", "did you mean 'keys(m)'?" },
    { "array_values", "did you mean 'values(m)'?" },
    { "array_sum", "did you mean 'sum(xs)'?" },
    { "array_push", "add to a list with `xs = xs + [v];`." },
    { "strtolower", "did you mean 'lower(s)'?" },
    { "strtoupper", "did you mean 'upper(s)'?" },
    { "str_repeat", "did you mean 'repeat(s, n)'?" },
    { "str_replace", "PHP's `str_replace(from, to, s)` is `replace(s, from, to)`, the Text first." },
    { "intval", "did you mean 'parse_int(t)'? `try_parse_int(t)` gives (value, ok) to check it." },
    { "floatval", "did you mean 'parse_float(t)'? `try_parse_real(t)` gives (value, ok) to check it." },
    { "number_format", "did you mean 'format_float(x, 2)'? It gives a Real with two decimals." },
    { "PHP_EOL", "`println(...)` ends the line itself; a newline inside a Text is `\"\\n\"`." },
    { "print_r", "print a `Text[]` with `println(join(xs, \", \"))`; any list with `loop x in xs { println(x); }`." },
    { "var_dump", "print a `Text[]` with `println(join(xs, \", \"))`; any list with `loop x in xs { println(x); }`." },
    { "strval", "did you mean 'int_to_text(n)'? `format_float(x, 2)` for a Real." },
    { "str_pad", "pad with `repeat`: `s + repeat(\" \", w - length(s))` on the right, "
                 "`repeat(\" \", w - length(s)) + s` on the left." },
    { "strpos", "did you mean 'index_of(s, x)'? It gives -1 when `x` is absent (`0` is a match at the start)." },
    { "substr_count", "did you mean 'count(s, x)'? It counts the places where x stands in s." },
    /* `parseInt(parts[1])` drew "did you mean 'parse_int(...)'?", and the
     * `isNaN(qty)` two lines on then cost another round to undo it (a model
     * tester's TypeScript series, walked ahead of round 695). */
    /* each named the other: `parseFloat` on the next line cost a round of
     * its own (a model tester's round 701) */
    { "parseInt", "write `parse_int(t)`, which gives 0 for text that is not a number; where the program tests "
                  "the text, as `isNaN` does, write `let (n, ok) = try_parse_int(t);` and test `!ok`. "
                  "`parseFloat` is `parse_float` and `try_parse_real` the same way." },
    { "parseFloat", "write `parse_float(t)`, which gives 0.0 for text that is not a number; where the program "
                    "tests the text, as `isNaN` does, write `let (x, ok) = try_parse_real(t);` and test `!ok`. "
                    "`parseInt` is `parse_int` and `try_parse_int` the same way." },
    /* C++'s `getline(ss, city, ',')` over a `stringstream`, or `getline(cin,
     * line)` (a model tester's C++ series, walked ahead of round 640: a bare
     * SCOPE-001). */
    { "getline", "Aether has no `getline`: `split(line, \",\")` gives a line's parts as a list, `parts[0]`, "
                 "`parts[1]`, and `length(parts) < 2` finds a line with too few; `read_line()` reads a line of "
                 "stdin." },
    /* C++'s `accumulate(temps[k], 0)` given the list itself (a model
     * tester's round 655: a bare SCOPE-001). */
    { "accumulate", "Aether has no `accumulate`: a list's total is `sum(xs)`, and `real(sum(xs))` gives it as a "
                    "Real." },
    { "stoi", "convert with `parse_int(t)`, or `let (n, ok) = try_parse_int(t);` to check it." },
    { "atoi", "convert with `parse_int(t)`, or `let (n, ok) = try_parse_int(t);` to check it." },
    { "stod", "convert with `parse_float(t)`, or `let (x, ok) = try_parse_real(t);` to check it." },
    { "atof", "convert with `parse_float(t)`, or `let (x, ok) = try_parse_real(t);` to check it." },
    { "range", "Aether has no range(): write `loop i in 0..n { ... }` (n is excluded)." },
    /* Swift's and Python's `zip(a, b)` (a model tester's Swift series, walked
     * ahead of round 611). */
    { "zip", "Aether has no zip: loop over the positions, `loop i in 0..min(length(a), length(b)) { let x = a[i]; "
             "let y = b[i]; ... }`." },
    /* Swift's `Array(grid.reversed())` and `Array(repeating: 0, count: n)` (a
     * Swift walk ahead of round 616). */
    { "Array", "Aether has no `Array(...)`: a list is used as it is, `reversed(xs)`, and n copies of a value are "
               "`[0; n]`." },
    /* Ruby's `next if c` (a walk-ahead of a model tester's habits, Ruby's). */
    { "next", "go on to the loop's next turn with `continue;`: `next if c` is `if c { continue; }`." },
    /* Rust's Option and Result values (a model tester's Rust series, checked
     * ahead of round 488). */
    { "Some", "Aether has no Option: write the value itself; a record that is not set is `nil`." },
    { "Ok", "Aether has no Result: return a tuple whose Bool says it worked, `ret (v, true);`." },
    { "Err", "Aether has no Result: return a tuple whose Bool says it worked, `ret (0, false);`." },
    /* Another language's to-string call (a model tester, 2026-12-02: a bare
     * SCOPE-001 with no hint). */
    { "to_string", "there is no to_string: write `int_to_text(n)` or `real_to_text(r)`, or "
                   "join with `+`: `\"n=\" + n` (a Bool joins as \"true\"/\"false\")." },
    { "tostring", "there is no tostring: write `int_to_text(n)` or `real_to_text(r)`, or join "
                  "with `+`: `\"n=\" + n`." },
    { "to_str", "there is no to_str: write `int_to_text(n)` or `real_to_text(r)`, or join with "
                "`+`: `\"n=\" + n`." },
    { "to_text", "there is no to_text: write `int_to_text(n)` or `real_to_text(r)`, or join with "
                 "`+`: `\"n=\" + n`." },
    { "assert", "check a function's values with `@pre` above it, or write `if !(...) { ... }`." },
    { "panic", "Aether has no exceptions; print a message and call `exit(1)` inside fx, or return a status value." },
    { "console", "print with `println(...)` inside `fx { ... }`." },
    /* JavaScript's `Object.keys(totals)` was "identifier 'Object' not in
     * scope." with no hint (a model tester's JavaScript series, walked ahead
     * of round 1189). */
    { "Object", "`Object.keys(m)` is `keys(m)` and `Object.values(m)` is `values(m)`, each a list; for "
                "`Object.entries(m)`, loop over the keys, `loop k in m { ... m[k] ... }`." },
    /* `System.out.printf("%s %.2f%n", ...)` (a model tester's Java series,
     * checked ahead of round 503). `println(a, b)` alone read as Python's
     * print and printed `cy13.50` (checked ahead of round 508). */
    { "System", "print with `println(a, \" \", b)` inside `fx { ... }`: it puts no space between values; a Real with two decimals is `format_float(x, 2)`." },
    { "cout", "print with `println(...)` inside `fx { ... }`." },
    /* Java's classes of static helpers: a bare SCOPE-001 with no hint, or
     * "did you mean 'double(...)'?" for `Double.parseDouble` (a model
     * tester's Java series, checked ahead of round 503). */
    { "Integer", "convert with builtins: `parse_int(t)` (or `try_parse_int(t)` to check it) and `int_to_text(n)`." },
    { "Long", "convert with builtins: `parse_int(t)` (or `try_parse_int(t)` to check it) and `int_to_text(n)`." },
    { "Double", "convert with builtins: `parse_float(t)` (or `try_parse_real(t)` to check it) and `format_float(x, 2)`." },
    { "Boolean", "convert with builtins: `parse_bool(t)`, and `\"\" + b` for \"true\" or \"false\"." },
    { "Character", "the character tests are builtins: `is_digit(c)`, `is_alpha(c)`, `is_space(c)`, `is_upper(c)`, `upper(c)`." },
    { "Math", "Aether's math functions are builtins, called by name: `max(a, b)`, `min(a, b)`, `abs(x)`, `sqrt(x)`, "
              "`pow(x, y)`, `floor(x)`, `round(x)`." },
    { "Arrays", "lists are built in: `sorted(xs)` gives a sorted copy, `[a, b]` is a list, and `println(xs)` prints one." },
    { "Collections", "lists are built in: `sorted(xs)` gives a sorted copy, `reversed(xs)` a reversed one, `max_of(xs)` the largest." },
    { "Scanner", "read standard input with `read_line()` (\"\" at the end) or `read_all_stdin()`, inside `fx { ... }`." },
    { "StringBuilder", "build a Text with `s = s + t;`, or collect the parts in a `Text[]` and `join(parts, \"\")`." },
    /* Go's packages, no hint until now (a model tester's Go series, checked
     * ahead of round 455). */
    { "fmt", "print with `println(...)` inside `fx { ... }`; Aether has no `fmt` package." },
    { "strings", "Aether's text functions are builtins, called by name: `split(s, sep)`, `trim(s)`, "
                 "`contains(s, t)`, `replace(s, a, b)`, `upper(s)`, `index_of(s, t)`." },
    /* `float64(total)` was told "did you mean 'float(...)'?" (a Go walk,
     * 2026-12-06) */
    { "float64", "write `real(x)`: Aether's Real is Go's float64, and `real(n)` makes an Int one." },
    { "float32", "write `real(x)`: Aether's Real is the one float type, and `real(n)` makes an Int one." },
    { "strconv", "convert with builtins: `parse_int(t)` (or `try_parse_int(t)` to check it) and `int_to_text(n)`." },
    { "end", "a call has no named values; `print` adds no new line and `println` adds one." },
    { "sep", "a call has no named values; put the separator between the values, or use `join(xs, \", \")`." },
    { "bool_to_text", "there is no bool_to_text: `\"\" + b` is \"true\" or \"false\"." },
    { "bool_to_string", "there is no bool_to_string: `\"\" + b` is \"true\" or \"false\"." },
    /* a real failure of the benchmark, 2026-12-08 */
    { "string_bool", "there is no string_bool: `\"\" + b` is \"true\" or \"false\"." },
    { "bool_str", "there is no bool_str: `\"\" + b` is \"true\" or \"false\"." },
    { "int_to_string", "did you mean 'int_to_text(n)'?" },
    { "real_to_string", "did you mean 'real_to_text(r)'?" },
    /* The medium guide's canonical table names both, and SCOPE-001 alone did
     * not (an Aether battery over the guide's "Never Generate" list,
     * 2026-12-02). */
    { "parse_real", "write `parse_float(t)`, or `try_parse_real(t)` to check it." },
    { "Int", "`Int` is a type, not a value, and has no members such as `Int.MIN`: write the "
             "limit itself, `9223372036854775807`, or `-9223372036854775807 - 1` for the smallest." },
    /* Names that archived model programs use and that had no hint (a count over
     * 33,027 programs, 2026-12-03). */
    { "toon_key_name", "write 'toon_keys(node)[i]': 'toon_keys(node)' lists an object's keys in order." },
    { "toon_key_count", "write 'length(toon_keys(node))': 'toon_keys(node)' lists an object's keys in order." },
    { "toon_key_at", "write 'toon_keys(node)[i]': 'toon_keys(node)' lists an object's keys in order." },
    { "toon_get_keys", "did you mean 'toon_keys(node)'? It lists an object's keys in order." },
    { "toon_has", "did you mean 'toon_has_key(node, key)'?" },
    { "toon_has_field", "did you mean 'toon_has_key(node, key)'?" },
    { "toon_contains", "did you mean 'toon_has_key(node, key)'?" },
    { "toon_contains_key", "did you mean 'toon_has_key(node, key)'?" },
    { "toon_key_exists", "did you mean 'toon_has_key(node, key)'?" },
    { "toon_kind", "did you mean 'toon_type(node)'? A test such as 'toon_is_arr(node)' or 'toon_is_text(node)' is safer." },
    { "toon_type_name", "did you mean 'toon_type(node)'? A test such as 'toon_is_arr(node)' or 'toon_is_text(node)' is safer." },
    { "toon_get_type", "did you mean 'toon_type(node)'? A test such as 'toon_is_arr(node)' or 'toon_is_text(node)' is safer." },
    { "toon_type_of", "did you mean 'toon_type(node)'? A test such as 'toon_is_arr(node)' or 'toon_is_text(node)' is safer." },
    { "type_of", "there is no check of a value's type: a variable has the type it was declared with, and 'toon_type(node)' tells a ToonNode's." },
    { "typeof", "there is no check of a value's type: a variable has the type it was declared with, and 'toon_type(node)' tells a ToonNode's." },
    { "toon_is_object", "did you mean 'toon_is_obj(node)'?" },
    { "toon_is_array", "did you mean 'toon_is_arr(node)'?" },
    { "toon_is_node", "test 'toon_has_key(parent, key)' before reading the node, or 'toon_is_null(node)' after it." },
    { "toon_is_valid", "test 'toon_has_key(parent, key)' before reading the node, or 'toon_is_null(node)' after it." },
    { "toon_exists", "test 'toon_has_key(parent, key)' before reading the node, or 'toon_is_null(node)' after it." },
    { "toon_get", "did you mean 'toon_key(node, key)'? It returns the field's ToonNode." },
    { "toon_at_int", "did you mean 'toon_int_value(toon_at(node, i))'?" },
    { "toon_at_text", "did you mean 'toon_text_value(toon_at(node, i))'?" },
    { "toon_at_real", "did you mean 'toon_real_value(toon_at(node, i))'?" },
    { "toon_text_array", "read the elements in a loop: `loop i in 0..toon_len(node) { xs = xs + [toon_text_value(toon_at(node, i))]; }`." },
    { "toon_text_list", "read the elements in a loop: `loop i in 0..toon_len(node) { xs = xs + [toon_text_value(toon_at(node, i))]; }`." },
    { "toon_join", "read the elements in a loop: `loop i in 0..toon_len(node) { xs = xs + [toon_text_value(toon_at(node, i))]; }`." },
    { "toon_join_text", "read the elements in a loop: `loop i in 0..toon_len(node) { xs = xs + [toon_text_value(toon_at(node, i))]; }`." },
    { "toon_texts", "read the elements in a loop: `loop i in 0..toon_len(node) { xs = xs + [toon_text_value(toon_at(node, i))]; }`." },
    { "toon_get_array", "read the elements in a loop: `loop i in 0..toon_len(node) { xs = xs + [toon_text_value(toon_at(node, i))]; }`." },
    { "toon_array", "read the elements in a loop: `loop i in 0..toon_len(node) { xs = xs + [toon_text_value(toon_at(node, i))]; }`." },
    { "toon_list", "read the elements in a loop: `loop i in 0..toon_len(node) { xs = xs + [toon_text_value(toon_at(node, i))]; }`." },
    { "toon_append", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_new_obj", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_new_arr", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_set", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_set_at", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_set_key", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_make_node", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_new", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_new_node", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_copy", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_sorted", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_add", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_push", "a TOON document can be read but not built or changed: keep the values in your own records and arrays." },
    { "toon_empty_arr", "did you mean 'toon_null()'? It is an always-null node, for the fallback of 'toon_key_or'." },
    { "toon_empty_obj", "did you mean 'toon_null()'? It is an always-null node, for the fallback of 'toon_key_or'." },
    { "toon_empty", "did you mean 'toon_null()'? It is an always-null node, for the fallback of 'toon_key_or'." },
    { "toon_node_null", "did you mean 'toon_null()'? It is an always-null node, for the fallback of 'toon_key_or'." },
    { "to_json", "did you mean 'toon_encode(v)'? It writes a value, records included, as JSON text." },
    { "json_encode", "did you mean 'toon_encode(v)'? It writes a value, records included, as JSON text." },
    { "json_dumps", "did you mean 'toon_encode(v)'? It writes a value, records included, as JSON text." },
    { "json_stringify", "did you mean 'toon_encode(v)'? It writes a value, records included, as JSON text." },
    { "toon_write", "did you mean 'toon_encode(v)'? It writes a value, records included, as JSON text." },
    { "toon_stringify", "did you mean 'toon_encode(v)'? It writes a value, records included, as JSON text." },
    { "json_serialize", "did you mean 'toon_encode(v)'? It writes a value, records included, as JSON text." },
    { "parse_json_file", "did you mean 'toon_parse_file(path)'? It reads JSON and returns a ToonDoc." },
    { "load_json", "did you mean 'toon_parse_file(path)'? It reads JSON and returns a ToonDoc." },
    { "read_json", "did you mean 'toon_parse_file(path)'? It reads JSON and returns a ToonDoc." },
    { "json_load", "did you mean 'toon_parse_file(path)'? It reads JSON and returns a ToonDoc." },
    { "json_parse", "did you mean 'toon_parse(text)'? It reads JSON and returns a ToonDoc." },
    { "from_json", "did you mean 'toon_parse(text)'? It reads JSON and returns a ToonDoc." },
    { "json_loads", "did you mean 'toon_parse(text)'? It reads JSON and returns a ToonDoc." },
    { "mstream_write_file", "did you mean 'mstream_save(ms, path)'?" },
    { "mstream_to_file", "did you mean 'mstream_save(ms, path)'?" },
    { "mstream_open", "did you mean 'mstream_load(path)'? It returns a new MStream." },
    { "mstream_from_file", "did you mean 'mstream_load(path)'? It returns a new MStream." },
    { "mstream_read_file", "did you mean 'mstream_load(path)'? It returns a new MStream." },
    { "mstream_read_text", "did you mean 'mstream_text(ms)'? It returns the stream's bytes as Text." },
    { "mstream_read_all", "did you mean 'mstream_text(ms)'? It returns the stream's bytes as Text." },
    { "mstream_read_to_end", "did you mean 'mstream_text(ms)'? It returns the stream's bytes as Text." },
    { "mstream_body", "did you mean 'mstream_text(ms)'? It returns the stream's bytes as Text." },
    { "mstream_buf", "did you mean 'mstream_text(ms)'? It returns the stream's bytes as Text." },
    { "mstream_read", "did you mean 'mstream_text(ms)'? It returns the stream's bytes as Text." },
    { "mstream_get_text", "did you mean 'mstream_text(ms)'? It returns the stream's bytes as Text." },
    { "create_mstream", "did you mean 'mstream_new()'?" },
    { "mstream_init", "did you mean 'mstream_new()'?" },
    { "mstream_release", "did you mean 'mstream_free(ms)'?" },
    { "mstream_destroy", "did you mean 'mstream_free(ms)'?" },
    { "file_delete", "did you mean 'delete_file(path)'?" },
    { "unlink", "did you mean 'delete_file(path)'?" },
    { "delete_path", "did you mean 'delete_file(path)'?" },
    { "file_open", "a file is not opened or closed: 'read_file(path)', 'read_lines(path)', 'write_file(path, text)' and 'append_file(path, text)' take its path." },
    { "open_file", "a file is not opened or closed: 'read_file(path)', 'read_lines(path)', 'write_file(path, text)' and 'append_file(path, text)' take its path." },
    { "fopen", "a file is not opened or closed: 'read_file(path)', 'read_lines(path)', 'write_file(path, text)' and 'append_file(path, text)' take its path." },
    { "file_create", "a file is not opened or closed: 'read_file(path)', 'read_lines(path)', 'write_file(path, text)' and 'append_file(path, text)' take its path." },
    { "file_close", "a file is not opened or closed: 'read_file(path)', 'read_lines(path)', 'write_file(path, text)' and 'append_file(path, text)' take its path." },
    { "close_file", "a file is not opened or closed: 'read_file(path)', 'read_lines(path)', 'write_file(path, text)' and 'append_file(path, text)' take its path." },
    { "fclose", "a file is not opened or closed: 'read_file(path)', 'read_lines(path)', 'write_file(path, text)' and 'append_file(path, text)' take its path." },
    { "toon_file_close", "a file is not opened or closed: 'read_file(path)', 'read_lines(path)', 'write_file(path, text)' and 'append_file(path, text)' take its path." },
    { "toon_file_open", "a file is not opened or closed: 'read_file(path)', 'read_lines(path)', 'write_file(path, text)' and 'append_file(path, text)' take its path." },
    { "file_append", "did you mean 'append_file(path, text)'? End a line with \"\\n\" yourself." },
    { "file_write_append", "did you mean 'append_file(path, text)'? End a line with \"\\n\" yourself." },
    { "file_write_line", "did you mean 'append_file(path, text)'? End a line with \"\\n\" yourself." },
    { "write_line", "did you mean 'append_file(path, text)'? End a line with \"\\n\" yourself." },
    { "file_read_lines", "did you mean 'read_lines(path)'? It returns the file's lines as a Text[]." },
    { "file_read_line", "did you mean 'read_lines(path)'? It returns the file's lines as a Text[]." },
    { "file_readln", "did you mean 'read_lines(path)'? It returns the file's lines as a Text[]." },
    { "read_file_lines", "did you mean 'read_lines(path)'? It returns the file's lines as a Text[]." },
    { "formatint", "write `int_to_text(n)`; for a width w, put `repeat(\" \", w - length(s))` before it." },
    { "format_int", "write `int_to_text(n)`; for a width w, put `repeat(\" \", w - length(s))` before it." },
    { "int_to_text_len", "write `length(int_to_text(n))`." },
    { "ord_at", "did you mean 'ord(s[i])'? It reads the code of the character at i." },
    { "code_at", "did you mean 'ord(s[i])'? It reads the code of the character at i." },
    { "char_code", "did you mean 'ord(s[i])'? It reads the code of the character at i." },
    { "char_code_at", "did you mean 'ord(s[i])'? It reads the code of the character at i." },
    { "codepoint", "did you mean 'ord(s[i])'? It reads the code of the character at i." },
    { "code_point", "did you mean 'ord(s[i])'? It reads the code of the character at i." },
    { "codepoint_at", "did you mean 'ord(s[i])'? It reads the code of the character at i." },
    { "code_point_at", "did you mean 'ord(s[i])'? It reads the code of the character at i." },
    { "ascii", "did you mean 'ord(s[i])'? It reads the code of the character at i." },
    { "char_at", "take a character with an index: `s[i]`." },
    { "compare_text", "compare Texts with `==`, `<` and `>`." },
    { "text_compare", "compare Texts with `==`, `<` and `>`." },
    { "strcmp", "compare Texts with `==`, `<` and `>`." },
    { "compare", "compare Texts with `==`, `<` and `>`." },
    { "is_int", "did you mean 'try_parse_int(t)'? It returns (value, ok): `let (n, ok) = try_parse_int(t);`." },
    { "checked_parse_int", "did you mean 'try_parse_int(t)'? It returns (value, ok): `let (n, ok) = try_parse_int(t);`." },
    { "checked_parse_int_ok", "did you mean 'try_parse_int(t)'? It returns (value, ok): `let (n, ok) = try_parse_int(t);`." },
    { "is_integer", "did you mean 'try_parse_int(t)'? It returns (value, ok): `let (n, ok) = try_parse_int(t);`." },
    { "is_number", "did you mean 'try_parse_real(t)'? It returns (value, ok): `let (x, ok) = try_parse_real(t);`." },
    { "is_numeric", "did you mean 'try_parse_real(t)'? It returns (value, ok): `let (x, ok) = try_parse_real(t);`." },
    { "checked_parse_real", "did you mean 'try_parse_real(t)'? It returns (value, ok): `let (x, ok) = try_parse_real(t);`." },
    { "case_upper", "did you mean 'upper(s)'?" },
    { "text_upper", "did you mean 'upper(s)'?" },
    { "case_lower", "did you mean 'lower(s)'?" },
    { "text_lower", "did you mean 'lower(s)'?" },
    { "string_slice", "take a slice: `s[a..b]` (from a, up to but not including b)." },
    { "text_slice", "take a slice: `s[a..b]` (from a, up to but not including b)." },
    { "text_len", "did you mean 'length(s)'? It counts the characters of a Text." },
    { "text_length", "did you mean 'length(s)'? It counts the characters of a Text." },
    { "count_occurrences", "did you mean 'count(s, x)'? It counts the places where x stands in s." },
    { "count_of", "did you mean 'count(s, x)'? It counts the places where x stands in s." },
    { "find_index", "did you mean 'index_of(xs, v)'? -1 when absent." },
    { "list_index", "did you mean 'index_of(xs, v)'? -1 when absent." },
    { "map", "functions cannot be passed as values: write a loop that builds the new array, `loop x in xs { ys = ys + [f(x)]; }`." },
    { "filter", "functions cannot be passed as values: write a loop that builds the new array, `loop x in xs { ys = ys + [f(x)]; }`." },
    { "reduce", "functions cannot be passed as values: write a loop that builds the new array, `loop x in xs { ys = ys + [f(x)]; }`." },
    { "join_ints", "join takes a Text[]: build it in a loop, `parts = parts + [int_to_text(n)];`." },
    { "int_to_text_array", "join takes a Text[]: build it in a loop, `parts = parts + [int_to_text(n)];`." },
    { "ints_to_text", "join takes a Text[]: build it in a loop, `parts = parts + [int_to_text(n)];`." },
    { "distinct", "did you mean 'unique(xs)'? It keeps each value's first occurrence, in order." },
    { "dedupe", "did you mean 'unique(xs)'? It keeps each value's first occurrence, in order." },
    { "pad_right", "write `s + repeat(\" \", w - length(s))`." },
    { "pad_end", "write `s + repeat(\" \", w - length(s))`." },
    { "ljust", "write `s + repeat(\" \", w - length(s))`." },
    { "pad_left", "write `repeat(\" \", w - length(s)) + s`." },
    { "pad_start", "write `repeat(\" \", w - length(s)) + s`." },
    { "rjust", "write `repeat(\" \", w - length(s)) + s`." },
    { "cbrt", "write `pow(x, 1.0 / 3.0)`." },
    /* `@pre self.v >= 0` above `fn get(self: C)`: the guide's rule, said at
     * the error (an Aether contracts battery, 2026-12-02). */
    { "self", "`self` is bound only inside a method declared in its `type` block: move the "
              "function into `type T { ... }` (with no `self` parameter) to use it there, its "
              "`@pre`/`@post` included." },
    /* Java's, C#'s and JavaScript's `this.name` in a method, and `List.of(...)`
     * (a model tester's Java series, checked ahead of round 512): no hint. */
    { "this", "inside a method of a `type`, the record is `self`: write `self.name`." },
    { "List", "a list is written `[1, 2, 3]` and its type is `Int[]`; add with `xs = xs + [v];`." },
    { "Map", "a map is written `{\"a\": 1}` and its type is `Map[Text, Int]`." },
    /* Kotlin's `split(Regex("\\s+"))` (a walk-ahead of a model tester's
     * Kotlin series). */
    { "Regex", "Aether has no regular expressions: split on one separator, `split(s, \" \")`, and skip the "
               "empty parts, `if w != \"\" { ... }`." },
    /* Kotlin's builders (checked ahead of round 516): no hint. */
    { "listOf", "a list is written `[1, 2, 3]` and its type is `Int[]`." },
    { "arrayOf", "a list is written `[1, 2, 3]` and its type is `Int[]`." },
    { "mutableListOf", "an empty list is `[]`, typed `let xs: Int[] = [];`; a `let` is already mutable." },
    { "arrayListOf", "an empty list is `[]`, typed `let xs: Int[] = [];`; a `let` is already mutable." },
    { "mapOf", "a map is written `{\"a\": 1}` and its type is `Map[Text, Int]`." },
    { "mutableMapOf", "an empty map is `{}`, typed `let m: Map[Text, Int] = {};`; a `let` is already mutable." },
    { "hashMapOf", "an empty map is `{}`, typed `let m: Map[Text, Int] = {};`; a `let` is already mutable." },
};

static const char *aetherNameHintFor(const char *name) {
    for (size_t i = 0; i < sizeof(kAetherNameHints) / sizeof(kAetherNameHints[0]); i++) {
        if (strcmp(name, kAetherNameHints[i].wrong) == 0) {
            return kAetherNameHints[i].hint;
        }
    }
    return NULL;
}

const char *aetherNameTableHint(const char *name) {
    return name ? aetherNameHintFor(name) : NULL;
}

/* A camelCase spelling of a snake_case name (`isDigit`, `mstreamLength`,
 * `parseRow` for the program's own `parse_row`). Builtin names are snake_case
 * (D72), so the table above lists only the run-together lowercase misses; a
 * model that writes the camelCase form got no hint at all. Converts the name
 * (an `_` before an uppercase letter that follows a lowercase letter or digit,
 * or that starts a word after an acronym: `parseJSONLine` -> `parse_json_line`;
 * all lowercase) and returns, in order: the table's hint for the snake_case
 * form, the table's hint for the run-together form (`isDigit` -> `isdigit`,
 * which names the parameters), or "did you mean 'snake(...)'?" when the snake
 * form is a top-level fn of this program or a builtin. NULL otherwise. The
 * result lives in a static buffer until the next call (compiles are
 * single-threaded). */
static const char *aetherCamelCaseHint(const char *ident) {
    static PSCAL_THREAD_LOCAL char snake[128];
    static PSCAL_THREAD_LOCAL char flat[128];
    static PSCAL_THREAD_LOCAL char hint[320];
    size_t n = strlen(ident);
    size_t si = 0, fi = 0;
    bool interiorUpper = false;
    const char *found;

    if (n == 0 || n >= 64 || !islower((unsigned char)ident[0])) {
        return NULL;
    }
    for (size_t k = 0; k < n; k++) {
        unsigned char c = (unsigned char)ident[k];
        if (!isalnum(c) && c != '_') {
            return NULL;
        }
        if (isupper(c)) {
            unsigned char prev = (unsigned char)ident[k - 1];
            unsigned char next = (unsigned char)ident[k + 1];
            interiorUpper = true;
            if (prev != '_' && (islower(prev) || isdigit(prev) ||
                                (isupper(prev) && islower(next)))) {
                snake[si++] = '_';
            }
        }
        snake[si++] = (char)tolower(c);
        if (c != '_') {
            flat[fi++] = (char)tolower(c);
        }
    }
    snake[si] = '\0';
    flat[fi] = '\0';
    if (!interiorUpper) {
        return NULL;
    }
    if ((found = aetherNameHintFor(snake)) != NULL || (found = aetherNameHintFor(flat)) != NULL) {
        return found;
    }
    if (aetherAstIsTopLevelUserFunction(snake)) {
        snprintf(hint, sizeof(hint), "did you mean '%s(...)'? The program declares `fn %s`.",
                 snake, snake);
        return hint;
    }
    if (!aetherBuiltinNameRemoved(snake) &&
        (aetherRuntimeBuiltinAlias(snake) != NULL || getVmBuiltinID(snake) >= 0)) {
        snprintf(hint, sizeof(hint), "did you mean '%s(...)'? Builtin names are snake_case (D72).",
                 snake);
        return hint;
    }
    return NULL;
}

/* The run-together lowercase form of a name: `upper_case` -> `uppercase`,
 * `toUpper` -> `toupper`. Empty when it does not fit. */
static void aetherFlatName(const char *in, char *out, size_t cap) {
    size_t o = 0;
    for (; in && *in && o + 1 < cap; in++) {
        if (*in == '_') continue;
        out[o++] = (char)tolower((unsigned char)*in);
    }
    out[o] = '\0';
    if (in && *in) out[0] = '\0';
}

/* The table's hint for a name that differs from an entry only by case and
 * underscores (`upper_case` for `uppercase`, `str_len` for `strlen`). */
static const char *aetherFlatTableHint(const char *ident) {
    char flat[96], key[96];
    aetherFlatName(ident, flat, sizeof(flat));
    if (!flat[0] || strcmp(flat, ident) == 0) {
        return NULL;
    }
    for (size_t i = 0; i < sizeof(kAetherNameHints) / sizeof(kAetherNameHints[0]); i++) {
        aetherFlatName(kAetherNameHints[i].wrong, key, sizeof(key));
        if (strcmp(key, flat) == 0) {
            return kAetherNameHints[i].hint;
        }
    }
    return NULL;
}

/* Optimal string alignment distance (Damerau-Levenshtein without repeated
 * edits of a substring), or limit + 1 once it is past limit. */
static int aetherEditDistance(const char *a, const char *b, int limit) {
    size_t n = strlen(a), m = strlen(b);
    if (n > 63 || m > 63) return limit + 1;
    if ((n > m ? n - m : m - n) > (size_t)limit) return limit + 1;
    int d[64][64];
    for (size_t i = 0; i <= n; i++) d[i][0] = (int)i;
    for (size_t j = 0; j <= m; j++) d[0][j] = (int)j;
    for (size_t i = 1; i <= n; i++) {
        int rowMin = limit + 1;
        for (size_t j = 1; j <= m; j++) {
            int cost = a[i - 1] == b[j - 1] ? 0 : 1;
            int v = d[i - 1][j] + 1;
            if (d[i][j - 1] + 1 < v) v = d[i][j - 1] + 1;
            if (d[i - 1][j - 1] + cost < v) v = d[i - 1][j - 1] + cost;
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1] &&
                d[i - 2][j - 2] + 1 < v)
                v = d[i - 2][j - 2] + 1;
            d[i][j] = v;
            if (v < rowMin) rowMin = v;
        }
        if (rowMin > limit) return limit + 1;
    }
    return d[n][m];
}

/* The entry file's imported functions: each `use`d module's `export fn`s,
 * with the module's name as the `use` wrote it. Recorded by parseAetherAst
 * for the entry file only, before any module loads. */
typedef struct {
    char name[64];
    char module[64];
} AetherImportedFn;

static PSCAL_THREAD_LOCAL AetherImportedFn *g_aether_imported_fns = NULL;
static PSCAL_THREAD_LOCAL size_t g_aether_imported_fn_count = 0;
static PSCAL_THREAD_LOCAL size_t g_aether_imported_fn_cap = 0;

/* The entry file's own functions. The parser's top-level list gains every
 * function of a module as it loads, private ones included, so the list is
 * copied here when the first module starts to parse; until then the live
 * list is the entry file's. */
static PSCAL_THREAD_LOCAL char **g_aether_program_fns = NULL;
static PSCAL_THREAD_LOCAL size_t g_aether_program_fn_count = 0;
static PSCAL_THREAD_LOCAL bool g_aether_program_fns_taken = false;

void aetherDiagResetImportedFunctions(void) {
    free(g_aether_imported_fns);
    g_aether_imported_fns = NULL;
    g_aether_imported_fn_count = 0;
    g_aether_imported_fn_cap = 0;
    for (size_t i = 0; i < g_aether_program_fn_count; i++) free(g_aether_program_fns[i]);
    free(g_aether_program_fns);
    g_aether_program_fns = NULL;
    g_aether_program_fn_count = 0;
    g_aether_program_fns_taken = false;
}

void aetherDiagSnapshotProgramFunctions(void) {
    if (g_aether_program_fns_taken) return;
    g_aether_program_fns_taken = true;
    size_t n = aetherAstTopLevelUserFunctionCount();
    if (n == 0) return;
    g_aether_program_fns = (char **)calloc(n, sizeof(char *));
    if (!g_aether_program_fns) return;
    for (size_t i = 0; i < n; i++) {
        const char *name = aetherAstTopLevelUserFunctionAt(i);
        char *copy = name ? strdup(name) : NULL;
        if (copy) g_aether_program_fns[g_aether_program_fn_count++] = copy;
    }
}

/* `fn name` is in the entry file itself. */
static bool aetherIsProgramFn(const char *name) {
    if (!name) return false;
    if (!g_aether_program_fns_taken) return aetherAstIsOwnTopLevelFunction(name) != 0;
    for (size_t i = 0; i < g_aether_program_fn_count; i++) {
        if (strcmp(g_aether_program_fns[i], name) == 0) return true;
    }
    return false;
}

/* The module, as the entry file's `use` names it, that exports `fn name`;
 * NULL for the entry file's own functions and for any other name. */
static const char *aetherImportedModuleOf(const char *name) {
    if (!name || aetherIsProgramFn(name)) return NULL;
    for (size_t i = 0; i < g_aether_imported_fn_count; i++) {
        if (strcmp(g_aether_imported_fns[i].name, name) == 0) return g_aether_imported_fns[i].module;
    }
    return NULL;
}

void aetherDiagNoteImportedFunction(void *ctx, const char *fnName, const char *module) {
    (void)ctx;
    if (!fnName || !*fnName || strlen(fnName) >= sizeof(((AetherImportedFn *)0)->name)) return;
    for (size_t i = 0; i < g_aether_imported_fn_count; i++) {
        if (strcmp(g_aether_imported_fns[i].name, fnName) == 0) return;
    }
    if (g_aether_imported_fn_count == g_aether_imported_fn_cap) {
        size_t cap = g_aether_imported_fn_cap ? g_aether_imported_fn_cap * 2 : 16;
        AetherImportedFn *grown =
            (AetherImportedFn *)realloc(g_aether_imported_fns, cap * sizeof(*grown));
        if (!grown) return;
        g_aether_imported_fns = grown;
        g_aether_imported_fn_cap = cap;
    }
    AetherImportedFn *f = &g_aether_imported_fns[g_aether_imported_fn_count++];
    snprintf(f->name, sizeof(f->name), "%s", fnName);
    snprintf(f->module, sizeof(f->module), "%s", module ? module : "");
}

typedef struct {
    char flat[96];
    int limit;
    int best;
    int count;
    char name[64];
    char signature[200];
    bool userFn;
} AetherCloseName;

static void aetherCloseNameVisit(const char *name, const char *signature, bool userFn,
                                 AetherCloseName *c) {
    char flat[96];
    if (!name || !*name || name[0] == '_' || strlen(name) >= sizeof(c->name)) return;
    /* A builtin spelled with a capital is an engine spelling, not Aether's
     * (D72). The program's own names and its imports are camelCase as often
     * as not (`clampScore`), so the rule is for builtins only. */
    if (!userFn) {
        for (const char *s = name; *s; s++) {
            if (isupper((unsigned char)*s)) return;
        }
    }
    aetherFlatName(name, flat, sizeof(flat));
    if (!flat[0] || flat[0] != c->flat[0]) return;
    int d = aetherEditDistance(c->flat, flat, c->limit);
    if (d > c->limit || d > c->best) return;
    if (d == c->best && strcmp(c->name, name) == 0) return;
    if (d < c->best) {
        c->best = d;
        c->count = 0;
    }
    c->count++;
    snprintf(c->name, sizeof(c->name), "%s", name);
    snprintf(c->signature, sizeof(c->signature), "%s", signature ? signature : "");
    c->userFn = userFn;
}

static void aetherCloseBuiltinVisit(const char *name, const char *signature, void *ctx) {
    aetherCloseNameVisit(name, signature, false, (AetherCloseName *)ctx);
}

/* "did you mean 'f(...)'?", then where `fn f` is: "Module 'm' exports `fn f`."
 * for an import, "The program declares `fn f`." for the entry file's own. */
static void aetherFormatFunctionGuess(char *out, size_t outSize, const char *prefix,
                                      const char *name) {
    const char *module = aetherImportedModuleOf(name);
    if (!prefix) prefix = "";
    if (module && *module) {
        snprintf(out, outSize, "%sdid you mean '%s(...)'? Module '%s' exports `fn %s`.", prefix,
                 name, module, name);
    } else if (aetherIsProgramFn(name)) {
        snprintf(out, outSize, "%sdid you mean '%s(...)'? The program declares `fn %s`.", prefix,
                 name, name);
    } else {
        snprintf(out, outSize, "%sdid you mean '%s(...)'?", prefix, name);
    }
}

/* `ident` starts `name` and ends where a word of it ends: `clamp` for
 * `clampScore` or `clamp_score`, not for `clamped`. */
static bool aetherIsWordPrefix(const char *ident, const char *name) {
    size_t n = strlen(ident);
    if (strncmp(ident, name, n) != 0 || name[n] == '\0') return false;
    return isupper((unsigned char)name[n]) || name[n] == '_';
}

const char *aetherNearFunctionHint(const char *ident, int identIsBuiltin) {
    static PSCAL_THREAD_LOCAL char hint[400];
    const char *names[4];
    size_t found = 0;

    if (!ident || strlen(ident) < 3) return NULL;
    /* The parser's functions (the entry file's, and once modules load, theirs
     * too, of which only the exports are callable), then the imports not
     * among them yet (before modules load). */
    for (size_t i = 0; i < aetherAstTopLevelUserFunctionCount(); i++) {
        const char *name = aetherAstTopLevelUserFunctionAt(i);
        if (!name || name[0] == '_' || !aetherIsWordPrefix(ident, name)) continue;
        if (!aetherIsProgramFn(name) && !aetherImportedModuleOf(name)) continue;
        if (found < 4) names[found] = name;
        found++;
    }
    for (size_t i = 0; i < g_aether_imported_fn_count; i++) {
        const char *name = g_aether_imported_fns[i].name;
        if (!aetherIsWordPrefix(ident, name) || aetherAstIsOwnTopLevelFunction(name)) continue;
        if (found < 4) names[found] = name;
        found++;
    }
    if (found == 0 || found > 3) return NULL;
    char prefix[96] = "";
    if (identIsBuiltin) snprintf(prefix, sizeof(prefix), "'%.40s' is a builtin; ", ident);
    if (found == 1) {
        aetherFormatFunctionGuess(hint, sizeof(hint), prefix, names[0]);
        return hint;
    }
    int len = snprintf(hint, sizeof(hint), "%sdid you mean ", prefix);
    for (size_t i = 0; i < found && len > 0 && (size_t)len < sizeof(hint); i++) {
        len += snprintf(hint + len, sizeof(hint) - (size_t)len, "%s'%s(...)'",
                        i == 0 ? "" : (i + 1 == found ? " or " : ", "), names[i]);
    }
    if (len > 0 && (size_t)len < sizeof(hint)) {
        snprintf(hint + len, sizeof(hint) - (size_t)len, "?");
    }
    return hint;
}

/* A builtin or a function of this program one or two edits away from a name
 * that is not in scope (`lenght`, `starts_wiht`). Conservative, because the
 * name may be a misspelled variable instead: five characters or more, the
 * same first letter, one edit (two from seven characters), and a single
 * closest name. NULL otherwise; the result lives in a static buffer. */
static const char *aetherCloseSpellingHint(const char *ident) {
    static PSCAL_THREAD_LOCAL char hint[320];
    AetherCloseName c;
    memset(&c, 0, sizeof(c));
    aetherFlatName(ident, c.flat, sizeof(c.flat));
    size_t n = strlen(c.flat);
    if (n < 5) return NULL;
    c.limit = n >= 7 ? 2 : 1;
    c.best = c.limit + 1;
    /* The program's own names first: `countr` is more likely `counter`, a
     * misspelled local, than the builtin `count`. */
    for (size_t i = 0; i < aetherSemanticDeclaredValueCount(); i++) {
        aetherCloseNameVisit(aetherSemanticDeclaredValueAt(i), NULL, true, &c);
    }
    if (c.best <= c.limit && c.count == 1 && strcmp(c.name, ident) != 0) {
        if (aetherIsProgramFn(c.name)) {
            snprintf(hint, sizeof(hint), "did you mean '%s(...)'? The program declares `fn %s`.",
                     c.name, c.name);
        } else {
            snprintf(hint, sizeof(hint), "did you mean '%s'?", c.name);
        }
        return hint;
    }
    if (c.best <= c.limit) return NULL; /* two of the program's names fit equally */
    pscalAetherForEachBuiltinName(aetherCloseBuiltinVisit, &c);
    for (size_t i = 0; i < aetherAstTopLevelUserFunctionCount(); i++) {
        aetherCloseNameVisit(aetherAstTopLevelUserFunctionAt(i), NULL, true, &c);
    }
    for (size_t i = 0; i < g_aether_imported_fn_count; i++) {
        if (aetherAstIsOwnTopLevelFunction(g_aether_imported_fns[i].name)) continue;
        aetherCloseNameVisit(g_aether_imported_fns[i].name, NULL, true, &c);
    }
    if (c.best > c.limit || c.count != 1 || strcmp(c.name, ident) == 0) return NULL;
    if (c.userFn) {
        aetherFormatFunctionGuess(hint, sizeof(hint), NULL, c.name);
    } else if (c.signature[0]) {
        snprintf(hint, sizeof(hint), "did you mean '%s'? `%s`.", c.name, c.signature);
    } else {
        snprintf(hint, sizeof(hint), "did you mean '%s(...)'?", c.name);
    }
    return hint;
}

/* `shapes.area(...)` with no `use`, when shapes.aether is beside the program
 * (a model tester, 2026-12-02: a bare SCOPE-001). */
static const char *aetherModuleFileHint(const char *ident) {
    static PSCAL_THREAD_LOCAL char hint[240];
    const char *src = aetherSemanticGetSourcePath();
    if (!src || !ident || !*ident || strlen(ident) > 60) return NULL;
    const char *slash = strrchr(src, '/');
    char path[1024];
    int dir = slash ? (int)(slash - src) + 1 : 0;
    if (dir > 900) return NULL;
    snprintf(path, sizeof(path), "%.*s%s.aether", dir, src, ident);
    if (strcmp(path, src) == 0) return NULL;
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    char line[512];
    char modName[64];
    modName[0] = '\0';
    bool isModule = false;
    while (!isModule && fgets(line, sizeof(line), f)) {
        const char *c = line;
        while (*c == ' ' || *c == '\t') c++;
        isModule = strncmp(c, "mod ", 4) == 0;
        if (isModule) {
            const char *m = c + 4;
            while (*m == ' ' || *m == '\t') m++;
            size_t k = 0;
            while ((isalnum((unsigned char)m[k]) || m[k] == '_') && k + 1 < sizeof(modName)) k++;
            snprintf(modName, sizeof(modName), "%.*s", (int)k, m);
        }
    }
    fclose(f);
    if (!isModule) return NULL;
    /* Already used: the module has another name, and this hint would mislead. */
    bool used = false;
    f = fopen(src, "r");
    if (!f) return NULL;
    while (!used && fgets(line, sizeof(line), f)) {
        const char *c = line;
        while (*c == ' ' || *c == '\t') c++;
        used = strncmp(c, "use", 3) == 0 && strstr(c, ident) != NULL;
    }
    fclose(f);
    /* A module of that name that is used and still unknown did not compile. */
    if (used && strcasecmp(modName, ident) == 0) return NULL;
    if (used)
        snprintf(hint, sizeof(hint), "the module in %s.aether is named '%s': write `%s.name(...)`, or call its "
                                     "exports by name alone.", ident, modName, modName);
    else
        snprintf(hint, sizeof(hint), "there is a module file %s.aether beside this one: write `use \"%s\";` at "
                                     "the top.", ident, ident);
    return hint;
}

/* Names written as a map's keys with no quotes, `{a: 1}`, and whether a typed
 * declaration said the literal is a Map. */
static PSCAL_THREAD_LOCAL char g_bareMapKeys[16][64];
static PSCAL_THREAD_LOCAL bool g_bareMapKeyIsMap[16];
static PSCAL_THREAD_LOCAL int g_bareMapKeyCount = 0;

void aetherNoteBareMapKey(const char *name, int len, bool mapDeclared) {
    if (!name || len <= 0 || len >= 64 || g_bareMapKeyCount >= 16) return;
    g_bareMapKeyIsMap[g_bareMapKeyCount] = mapDeclared;
    snprintf(g_bareMapKeys[g_bareMapKeyCount++], 64, "%.*s", len, name);
}

/* `total = 0;` with no `let` before it, as Python declares: the names (and the
 * value's type when the parser could tell) of plain assignments to a name with
 * no local binding. Only read for a name that turns out not to be in scope. */
#define AETHER_BARE_ASSIGNS 32
static PSCAL_THREAD_LOCAL char g_bareAssignName[AETHER_BARE_ASSIGNS][64];
static PSCAL_THREAD_LOCAL char g_bareAssignType[AETHER_BARE_ASSIGNS][64];
static PSCAL_THREAD_LOCAL char g_bareAssignNear[AETHER_BARE_ASSIGNS][64];
static PSCAL_THREAD_LOCAL int g_bareAssignLine[AETHER_BARE_ASSIGNS];
static PSCAL_THREAD_LOCAL int g_bareAssignCount = 0;

static int aetherEditDistance(const char *a, const char *b, int limit);

void aetherDiagNoteBareAssign(const char *name, const char *typeName, const char *locals, int line) {
    if (!name || !*name || strlen(name) >= 64) return;
    for (int i = 0; i < g_bareAssignCount; i++) {
        if (strcmp(g_bareAssignName[i], name) != 0) continue;
        /* `topModule = null;`, then `topModule = name;` in a loop: the later
         * value names the type (a model tester's PHP series, walked ahead of
         * round 728) */
        if (!g_bareAssignType[i][0] && typeName && *typeName && strlen(typeName) < 64)
            snprintf(g_bareAssignType[i], 64, "%s", typeName);
        return;
    }
    if (g_bareAssignCount >= AETHER_BARE_ASSIGNS) return;
    int k = g_bareAssignCount++;
    g_bareAssignLine[k] = line;
    snprintf(g_bareAssignName[k], 64, "%s", name);
    snprintf(g_bareAssignType[k], 64, "%s",
             typeName && *typeName && strlen(typeName) < 64 ? typeName : "");
    /* `totl = 3;` beside a local `total`: a misspelling, not a new name. */
    g_bareAssignNear[k][0] = '\0';
    /* Not for names of one or two letters: `m` is one edit from every other
     * one-letter local ("did you mean `g`?", checked ahead of round 426). */
    if (locals && *locals && strlen(name) >= 3) {
        char list[400];
        snprintf(list, sizeof(list), "%s", locals);
        int limit = strlen(name) < 5 ? 1 : 2, best = limit + 1;
        char *save = NULL;
        for (char *tok = strtok_r(list, ", ", &save); tok; tok = strtok_r(NULL, ", ", &save)) {
            if (strlen(tok) < 3) continue;
            int d = aetherEditDistance(name, tok, limit);
            if (d <= limit && d < best) {
                best = d;
                snprintf(g_bareAssignNear[k], 64, "%s", tok);
            }
        }
    }
}

/* `x = v` on a name the parser still holds, as a loop's variable after its
 * loop: kept apart, and read only when the name is out of scope there (a
 * model tester's round 550, `line = ...` after `loop line in ...`). */
#define AETHER_BOUND_ASSIGNS 64
static PSCAL_THREAD_LOCAL char g_boundAssignName[AETHER_BOUND_ASSIGNS][64];
static PSCAL_THREAD_LOCAL char g_boundAssignType[AETHER_BOUND_ASSIGNS][64];
static PSCAL_THREAD_LOCAL int g_boundAssignCount = 0;

void aetherDiagNoteBoundAssign(const char *name, const char *typeName) {
    if (!name || !*name || strlen(name) >= 64) return;
    for (int i = 0; i < g_boundAssignCount; i++)
        if (strcmp(g_boundAssignName[i], name) == 0) return;
    if (g_boundAssignCount >= AETHER_BOUND_ASSIGNS) return;
    int k = g_boundAssignCount++;
    snprintf(g_boundAssignName[k], 64, "%s", name);
    snprintf(g_boundAssignType[k], 64, "%s", typeName && *typeName && strlen(typeName) < 64 ? typeName : "");
}

/* 1 when `ident` was assigned with no `let` beside a local one or two edits
 * from it, 0 when with none, -1 when it was not assigned that way. */
static int aetherBareAssignHasNear(const char *ident) {
    for (int i = 0; i < g_bareAssignCount; i++)
        if (strcmp(g_bareAssignName[i], ident) == 0) return g_bareAssignNear[i][0] ? 1 : 0;
    return -1;
}

static const char *aetherBareAssignHint(const char *ident) {
    static PSCAL_THREAD_LOCAL char hint[480];
    /* MATLAB's `lows = containers.Map();`, whichever list the name is on
     * (matlab_hints.c, a walk ahead of a model tester's round 1258) */
    {
        /* a name on a line that is still Visual Basic (vb_hints.c) */
        const char *vh = aetherVbNameHint(ident);
        if (vh) return vh;
        const char *fh = aetherFortranNameHint(ident);
        if (fh) return fh;
        const char *mh = aetherMatlabNoLetHint(ident, 0);
        if (mh) return mh;
    }
    for (int i = 0; i < g_bareAssignCount + g_boundAssignCount; i++) {
        if (i >= g_bareAssignCount) {
            int j = i - g_bareAssignCount;
            if (strcmp(g_boundAssignName[j], ident) != 0 || strcmp(ident, "_") == 0) continue;
            snprintf(hint, sizeof(hint),
                     "declare it first with `let`: `let %.60s: %.60s = ...;`. Aether has no declaration by "
                     "assignment; after the `let`, `%.60s = ...` assigns.",
                     ident, g_boundAssignType[j][0] ? g_boundAssignType[j] : "Type", ident);
            return hint;
        }
        if (strcmp(g_bareAssignName[i], ident) != 0) continue;
        /* `_ = i` (Go's discard of an unused variable): the hint said `let _:
         * Int = ...;` (a model tester's round 473). */
        if (strcmp(ident, "_") == 0)
            return "`_ = x` is Go's way to use a variable; Aether does not require one to be used, so "
                   "leave out this line.";
        /* Julia's `best = nothing` and `parts = split(line, ",")`: the line in
         * Aether's words, which `let best: Type = ...;` was not (a walk ahead of
         * a model tester's round 811) */
        if (!g_bareAssignNear[i][0] && g_bareAssignLine[i] > 0) {
            const char *part = aetherJuliaNothingPartHint(ident);
            if (part) return part;
            static PSCAL_THREAD_LOCAL char jhint[3200];
            static const char kJl[] = "this is Julia: ";
            const char *jl = aetherJuliaLineHint(g_bareAssignLine[i]);
            /* "in Aether line 16 is", not "the line is", which read as the
             * line of the error when that was another one (a walk ahead of a
             * model tester's Julia series, round 1162) */
            static const char kJl1[] = "this is Julia: in Aether the line is ";
            if (jl && strncmp(jl, kJl1, sizeof(kJl1) - 1) == 0) {
                snprintf(jhint, sizeof(jhint), "line %d sets `%.60s` with no `let`, and this is Julia: in Aether line %d is %s",
                         g_bareAssignLine[i], ident, g_bareAssignLine[i], jl + sizeof(kJl1) - 1);
                return jhint;
            }
            if (jl && strncmp(jl, kJl, sizeof(kJl) - 1) == 0) {
                snprintf(jhint, sizeof(jhint), "line %d sets `%.60s` with no `let`, and %s", g_bareAssignLine[i],
                         ident, jl);
                return jhint;
            }
            /* Elixir's `trimmed = String.trim(line)` (elixir_hints.c) */
            static const char kEx[] = "this is Elixir: ";
            const char *ex = jl ? NULL : aetherElixirLineHint(g_bareAssignLine[i]);
            if (ex && strncmp(ex, kEx, sizeof(kEx) - 1) == 0) {
                snprintf(jhint, sizeof(jhint), "line %d sets `%.60s` with no `let`, and %s", g_bareAssignLine[i],
                         ident, ex);
                return jhint;
            }
            /* Python's `sales = [...]` and `totals = {}` (py_hints.c) */
            static const char kPy[] = "this is Python: ";
            const char *py = (jl || ex) ? NULL : aetherPyAssignHint(g_bareAssignLine[i]);
            static const char kPy1[] = "this is Python: in Aether the line is ";
            if (py && strncmp(py, kPy1, sizeof(kPy1) - 1) == 0) {
                snprintf(jhint, sizeof(jhint), "line %d sets `%.60s` with no `let`%s: in Aether line %d is %s",
                         g_bareAssignLine[i], ident, aetherPyLanguageSure() ? ", and this is Python" : "",
                         g_bareAssignLine[i], py + sizeof(kPy1) - 1);
                return jhint;
            }
            if (py && strncmp(py, kPy, sizeof(kPy) - 1) == 0) {
                if (aetherPyLanguageSure())
                    snprintf(jhint, sizeof(jhint), "line %d sets `%.60s` with no `let`, and %s", g_bareAssignLine[i],
                             ident, py);
                else
                    snprintf(jhint, sizeof(jhint), "line %d sets `%.60s` with no `let`: %s", g_bareAssignLine[i],
                             ident, py + sizeof(kPy) - 1);
                return jhint;
            }
        }
        const char *type = g_bareAssignType[i][0] ? g_bareAssignType[i] : "Type";
        /* `ms = mstream_from_text(t);` with its value: `let ms: MStream =
         * mstream_from_text(t);`, where `= ...;` lost it (a real failure of
         * the benchmark, 2026-12-08) */
        if (!g_bareAssignNear[i][0] && g_bareAssignType[i][0] && g_bareAssignLine[i] > 0) {
            const char *ls = aetherGetLastSource();
            for (int l = 1; ls && l < g_bareAssignLine[i]; l++) {
                ls = strchr(ls, '\n');
                if (ls) ls++;
            }
            size_t il = strlen(ident);
            if (ls) {
                while (*ls == ' ' || *ls == '\t') ls++;
                const char *le = strchr(ls, '\n');
                if (!le) le = ls + strlen(ls);
                /* a trailing `// note` is not the value */
                for (const char *c = ls; c + 1 < le; c++) {
                    if (*c == '"') {
                        for (c++; c < le && *c != '"'; c++)
                            if (*c == '\\' && c + 1 < le) c++;
                        if (c >= le) break;
                        continue;
                    }
                    if (c[0] == '/' && c[1] == '/') { le = c; break; }
                }
                while (le > ls && (le[-1] == ' ' || le[-1] == '\t' || le[-1] == '\r')) le--;
                const char *v = ls + il;
                while (v < le && *v == ' ') v++;
                if (strncmp(ls, ident, il) == 0 && v < le && *v == '=' && v[1] != '=' && le[-1] == ';') {
                    v++;
                    while (v < le && *v == ' ') v++;
                    /* `null` and PHP's `array(...)` are not a value to keep: their own hints follow */
                    static const char *const foreign[] = {"null", "nil", "None", "undefined", "nothing", "array(",
                                                          "new Array", NULL};
                    bool keep = true;
                    for (int f = 0; foreign[f]; f++) {
                        size_t fl = strlen(foreign[f]);
                        if (strncmp(v, foreign[f], fl) == 0 &&
                            (foreign[f][fl - 1] == '(' || !(isalnum((unsigned char)v[fl]) || v[fl] == '_')))
                            keep = false;
                    }
                    if (keep && le - 1 - v > 0 && le - 1 - v < 160) {
                        snprintf(hint, sizeof(hint),
                                 "declare it first with `let`: `let %.60s: %.60s = %.*s;`. Aether has no declaration "
                                 "by assignment; after the `let`, `%.60s = ...` assigns.",
                                 ident, type, (int)(le - 1 - v), v, ident);
                        return hint;
                    }
                }
            }
        }
        if (g_bareAssignNear[i][0])
            snprintf(hint, sizeof(hint),
                     "did you mean `%.60s`? A new variable is declared first with `let`: `let %.60s: %.60s = ...;`.",
                     g_bareAssignNear[i], ident, type);
        else
            snprintf(hint, sizeof(hint),
                     "declare it first with `let`: `let %.60s: %.60s = ...;`. Aether has no declaration by "
                     "assignment; after the `let`, `%.60s = ...` assigns.",
                     ident, type, ident);
        return hint;
    }
    return NULL;
}

#define AETHER_FIELD_NAMES 64
static PSCAL_THREAD_LOCAL char g_fieldReadNames[AETHER_FIELD_NAMES][48];
static PSCAL_THREAD_LOCAL int g_fieldReadCount = 0;

void aetherDiagNoteFieldName(const char *name) {
    if (!name || !*name || strlen(name) >= 48) return;
    for (int i = 0; i < g_fieldReadCount; i++)
        if (strcmp(g_fieldReadNames[i], name) == 0) return;
    if (g_fieldReadCount >= AETHER_FIELD_NAMES) return;
    snprintf(g_fieldReadNames[g_fieldReadCount++], 48, "%s", name);
}

/* `ps[i].score` where `ps` holds a type that was never declared: the field
 * read reached SCOPE-001 as "identifier 'score' not in scope", ahead of the
 * TYPE-002 that names the cause (a model tester's JavaScript series, checked
 * ahead of round 453). */
static const char *aetherFieldReadHint(const char *ident) {
    static PSCAL_THREAD_LOCAL char hint[300];
    for (int i = 0; i < g_fieldReadCount; i++) {
        if (strcmp(g_fieldReadNames[i], ident) != 0) continue;
        snprintf(hint, sizeof(hint),
                 "if this is the field read `x.%.40s`: the value before the dot has no declared record type with a "
                 "field `%.40s`; an unknown type is reported as TYPE-002, and its `type` must be declared first.",
                 ident, ident);
        return hint;
    }
    return NULL;
}

#define AETHER_NESTED_FN_NAMES 32
static PSCAL_THREAD_LOCAL char g_nestedFnName[AETHER_NESTED_FN_NAMES][64];
static PSCAL_THREAD_LOCAL char g_nestedFnHost[AETHER_NESTED_FN_NAMES][64];
static PSCAL_THREAD_LOCAL int g_nestedFnLine[AETHER_NESTED_FN_NAMES];
static PSCAL_THREAD_LOCAL int g_nestedFnCount = 0;

void aetherDiagNoteNestedFn(const char *name, const char *host, int line) {
    if (!name || !*name || !host || !*host || strlen(name) >= 64 || strlen(host) >= 64) return;
    for (int i = 0; i < g_nestedFnCount; i++)
        if (strcmp(g_nestedFnName[i], name) == 0) return;
    if (g_nestedFnCount >= AETHER_NESTED_FN_NAMES) return;
    snprintf(g_nestedFnName[g_nestedFnCount], 64, "%s", name);
    snprintf(g_nestedFnHost[g_nestedFnCount], 64, "%s", host);
    g_nestedFnLine[g_nestedFnCount] = line;
    g_nestedFnCount++;
}

static const char *aetherNestedFnOutsideHint(const char *ident) {
    static PSCAL_THREAD_LOCAL char hint[400];
    for (int i = 0; i < g_nestedFnCount; i++) {
        if (strcmp(g_nestedFnName[i], ident) != 0) continue;
        snprintf(hint, sizeof(hint),
                 "'%s' is declared on line %d inside the body of `%s`, as a nested function, so only `%s` can "
                 "call it. If it should stand on its own, the body of `%s` needs its `}` above line %d.",
                 ident, g_nestedFnLine[i], g_nestedFnHost[i], g_nestedFnHost[i], g_nestedFnHost[i],
                 g_nestedFnLine[i]);
        return hint;
    }
    return NULL;
}

#define AETHER_CONTRACT_NAMES 32
typedef struct {
    char name[64];
    char fn[64];
    char kind[8];
    char params[200];
} AetherContractName;
static PSCAL_THREAD_LOCAL AetherContractName g_contractNames[AETHER_CONTRACT_NAMES];
static PSCAL_THREAD_LOCAL int g_contractNameCount = 0;

void aetherDiagNoteContractName(const char *name, const char *fnName, const char *kind,
                                const char *params) {
    if (!name || !*name || !fnName) return;
    for (int i = 0; i < g_contractNameCount; i++)
        if (strcmp(g_contractNames[i].name, name) == 0) return;
    if (g_contractNameCount >= AETHER_CONTRACT_NAMES) return;
    AetherContractName *c = &g_contractNames[g_contractNameCount++];
    snprintf(c->name, sizeof(c->name), "%s", name);
    snprintf(c->fn, sizeof(c->fn), "%s", fnName);
    snprintf(c->kind, sizeof(c->kind), "%s", kind ? kind : "pre");
    snprintf(c->params, sizeof(c->params), "%s", params ? params : "");
}

/* `@pre(borrower != "")` on `fn borrow(st: State, who: Text)`: it said "did you
 * mean 'borrow(...)'?" (a model tester's three hundred and eighty-second round,
 * 2026-12-04). Name what the contract can read instead. */
static const char *aetherContractNameHint(const char *ident) {
    static PSCAL_THREAD_LOCAL char hint[400];
    for (int i = 0; i < g_contractNameCount; i++) {
        const AetherContractName *c = &g_contractNames[i];
        if (strcmp(c->name, ident) != 0) continue;
        bool post = strcmp(c->kind, "post") == 0;
        char nearest[64] = "";
        int best = 3;
        char list[200];
        snprintf(list, sizeof(list), "%s", c->params);
        char *save = NULL;
        for (char *tok = strtok_r(list, ", ", &save); tok; tok = strtok_r(NULL, ", ", &save)) {
            int limit = strlen(tok) < 5 ? 1 : 2;
            int d = aetherEditDistance(ident, tok, limit);
            if (d <= limit && d < best) {
                best = d;
                snprintf(nearest, sizeof(nearest), "%s", tok);
            }
        }
        if (nearest[0])
            snprintf(hint, sizeof(hint), "did you mean `%s`? The @%s of `%s` reads its parameters (%s)%s.",
                     nearest, c->kind, c->fn, c->params[0] ? c->params : "none",
                     post ? " and `result`" : "");
        else
            snprintf(hint, sizeof(hint), "the @%s of `%s` reads its parameters (%s)%s, and globals and "
                     "functions of the program.", c->kind, c->fn, c->params[0] ? c->params : "none",
                     post ? " and `result`" : "");
        return hint;
    }
    return NULL;
}

/* `isNaN(qty) || isNaN(price)` after `let qty = parse_int(parts[1]);` and
 * `let price = parse_float(parts[2]);`: each read written with its `ok`, and
 * the test (a walk ahead of a model tester's round 702: the table's hint
 * named `try_parse_int(t)` and `isNaN(n)`). NULL when a read is not found. */
static const char *aetherIsNaNSourceHint(void) {
    static PSCAL_THREAD_LOCAL char hint[480];
    const char *src = aetherGetLastSource();
    if (!src) return NULL;
    char reads[300] = "", tests[120] = "";
    size_t rl = 0, tl = 0;
    int found = 0;
    char seen[4][40];
    for (const char *q = strstr(src, "isNaN("); q && found < 4; q = strstr(q + 6, "isNaN(")) {
        const char *ls = q;
        while (ls > src && ls[-1] != '\n') ls--;
        bool comment = false;
        for (const char *c = ls; c + 1 < q; c++)
            if (c[0] == '/' && c[1] == '/') comment = true;
        if (comment) continue;
        const char *a = q + 6, *e = a;
        while (isalnum((unsigned char)*e) || *e == '_') e++;
        if (*e != ')' || e == a || e - a >= 40) return NULL;
        char name[40];
        snprintf(name, sizeof(name), "%.*s", (int)(e - a), a);
        bool dup = false;
        for (int i = 0; i < found; i++) if (strcmp(seen[i], name) == 0) dup = true;
        if (dup) continue;
        /* `let NAME[: T] = FN(ARG);` */
        const char *d = NULL;
        char pat[60];
        snprintf(pat, sizeof(pat), "let %s", name);
        for (const char *s = strstr(src, pat); s; s = strstr(s + 1, pat)) {
            const char *c = s + strlen(pat);
            if (isalnum((unsigned char)*c) || *c == '_') continue;
            d = c;
            break;
        }
        if (!d) return NULL;
        while (*d && *d != '=' && *d != '\n' && *d != ';') d++;
        if (*d != '=') return NULL;
        d++;
        while (*d == ' ') d++;
        const char *fn = NULL;
        size_t fl = 0;
        static const struct { const char *w; const char *to; } kReads[] = {
            {"parse_int(", "try_parse_int"}, {"parseInt(", "try_parse_int"},
            {"parse_float(", "try_parse_real"}, {"parseFloat(", "try_parse_real"},
            {"parse_real(", "try_parse_real"}, {"Number(", "try_parse_real"}};
        for (size_t i = 0; i < sizeof(kReads) / sizeof(kReads[0]); i++)
            if (strncmp(d, kReads[i].w, strlen(kReads[i].w)) == 0) { fn = kReads[i].to; fl = strlen(kReads[i].w); }
        if (!fn) return NULL;
        const char *x0 = d + fl, *x1 = x0;
        int depth = 0;
        for (; *x1 && *x1 != '\n'; x1++) {
            if (*x1 == '(' || *x1 == '[') depth++;
            else if (*x1 == ']') depth--;
            else if (*x1 == ')') { if (depth == 0) break; depth--; }
        }
        if (*x1 != ')' || x1 == x0 || x1 - x0 > 60) return NULL;
        int w = snprintf(reads + rl, sizeof(reads) - rl, "%s`let (%s, %sOk) = %s(%.*s);`", found ? " and " : "",
                         name, name, fn, (int)(x1 - x0), x0);
        if (w < 0 || (size_t)w >= sizeof(reads) - rl) return NULL;
        rl += (size_t)w;
        w = snprintf(tests + tl, sizeof(tests) - tl, "%s!%sOk", found ? " || " : "", name);
        if (w < 0 || (size_t)w >= sizeof(tests) - tl) return NULL;
        tl += (size_t)w;
        snprintf(seen[found], sizeof(seen[found]), "%s", name);
        found++;
    }
    if (!found) return NULL;
    snprintf(hint, sizeof(hint), "Aether has no NaN: read %s with its `ok`, %s, and where the program tests `isNaN`, "
             "test `%s`.", found > 1 ? "each number" : "the number", reads, tests);
    return hint;
}

/* `if (o == null)` after `let (o, ok) = parseLine(line);`: the test is the
 * Bool the tuple gave, `!ok` (a model tester's round 711 wrote `o == null`
 * from the `===` hint). NULL when no such comparison follows a tuple. */
static const char *aetherNullTestSourceHint(const char *word) {
    static PSCAL_THREAD_LOCAL char hint[320];
    const char *src = aetherGetLastSource();
    if (!src || !word) return NULL;
    size_t wl = strlen(word);
    for (const char *q = strstr(src, word); q; q = strstr(q + wl, word)) {
        if (q > src && (isalnum((unsigned char)q[-1]) || q[-1] == '_')) continue;
        if (isalnum((unsigned char)q[wl]) || q[wl] == '_') continue;
        const char *b = q;
        while (b > src && b[-1] == ' ') b--;
        if (b - src < 2 || b[-1] != '=' || (b[-2] != '=' && b[-2] != '!')) continue;
        bool none = b[-2] == '=';
        const char *le = b - 2;
        while (le > src && le[-1] == ' ') le--;
        const char *l = le;
        while (l > src && (isalnum((unsigned char)l[-1]) || l[-1] == '_')) l--;
        if (le <= l || le - l >= 40) continue;
        char pat[60];
        snprintf(pat, sizeof(pat), "let (%.*s, ", (int)(le - l), l);
        const char *d = strstr(src, pat);
        if (!d || d > l) continue;
        const char *o0 = d + strlen(pat), *o1 = o0;
        while (isalnum((unsigned char)*o1) || *o1 == '_') o1++;
        if (*o1 != ')' || o1 == o0 || o1 - o0 >= 40) continue;
        snprintf(hint, sizeof(hint), "Aether has no `%s`: `%.*s %s %s` is `%s%.*s` here, the Bool `let (%.*s, %.*s)` "
                 "took: write `if %s%.*s {`.", word, (int)(le - l), l, none ? "==" : "!=", word, none ? "!" : "",
                 (int)(o1 - o0), o0, (int)(le - l), l, (int)(o1 - o0), o0, none ? "!" : "", (int)(o1 - o0), o0);
        return hint;
    }
    return NULL;
}

/* PHP's `array(...)` in typed `let`s, `let lines: Text[] = array("a", "b");`
 * and `let counts: Map[Text, Int] = array();`: the generic hint gave both
 * forms, and an empty `array()` mended to `[]` for a map was a type error
 * next (walked ahead of a model tester's round 751, 2026-12-07). The hint
 * names which declarations are lists and which are maps; NULL when no typed
 * `let` is set to `array(`. The SCOPE-001 hook has no line, so one hint
 * serves every `array` the program has. */
static const char *aetherPhpArraySourceHint(void) {
    static PSCAL_THREAD_LOCAL char hint[640];
    const char *src = aetherGetLastSource();
    if (!src) return NULL;
    const char *names[2][4];
    int lens[2][4], count[2] = { 0, 0 }; /* [0] lists, [1] maps */
    for (const char *ls = src; ls && *ls; ls = strchr(ls, '\n') ? strchr(ls, '\n') + 1 : NULL) {
        const char *n0 = ls;
        while (*n0 == ' ' || *n0 == '\t') n0++;
        if (strncmp(n0, "let ", 4) != 0) continue;
        n0 += 4;
        while (*n0 == ' ') n0++;
        if (strncmp(n0, "mut ", 4) == 0) { n0 += 4; while (*n0 == ' ') n0++; }
        const char *n1 = n0;
        while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
        if (n1 == n0 || n1 - n0 >= 32) continue;
        const char *c = n1;
        while (*c == ' ') c++;
        if (*c != ':') continue;
        const char *t0 = c + 1;
        while (*t0 == ' ') t0++;
        const char *t1 = t0;
        while (*t1 && *t1 != '=' && *t1 != '\n' && *t1 != ';') t1++;
        if (*t1 != '=' || t1[1] == '=') continue;
        const char *v = t1 + 1;
        while (t1 > t0 && t1[-1] == ' ') t1--;
        while (*v == ' ') v++;
        if (strncmp(v, "array", 5) != 0) continue;
        v += 5;
        while (*v == ' ') v++;
        if (*v != '(') continue;
        int k = t1 - t0 > 4 && strncmp(t0, "Map[", 4) == 0 ? 1
              : t1 - t0 > 2 && t1[-2] == '[' && t1[-1] == ']' ? 0 : -1;
        if (k < 0 || count[k] >= 4) continue;
        names[k][count[k]] = n0;
        lens[k][count[k]] = (int)(n1 - n0);
        count[k]++;
    }
    if (!count[0] && !count[1]) return NULL;
    char part[2][300];
    for (int k = 0; k < 2; k++) {
        size_t pl = 0;
        part[k][0] = '\0';
        for (int i = 0; i < count[k]; i++)
            pl += (size_t)snprintf(part[k] + pl, sizeof(part[k]) - pl, "%s`%.*s`",
                                   i == 0 ? "" : i == count[k] - 1 ? " and " : ", ", lens[k][i], names[k][i]);
        if (!count[k] || pl >= sizeof(part[k])) continue;
        /* a filled map, `array("db" => 3)`, stops the parser at its `=>` */
        const char *what = k == 0 ? "written `[...]` in place of `array(...)`" : "written `{}` in place of `array()`";
        snprintf(part[k] + pl, sizeof(part[k]) - pl, " %s %s, %s", count[k] > 1 ? "are" : "is",
                 k == 0 ? (count[k] > 1 ? "lists" : "a list") : (count[k] > 1 ? "maps" : "a map"), what);
    }
    snprintf(hint, sizeof(hint), "PHP's `array(...)` is a list or a map in Aether: %s%s%s.", part[0],
             count[0] && count[1] ? "; " : "", part[1]);
    return hint;
}

/* `let topModule = null;` before a loop that sets it (a model tester's PHP
 * series, walked ahead of round 730): the generic no-null hint named tuples
 * and records, not the first value the variable needs. The type comes from
 * a written one, or from a later `topModule = "..."` or `= 3`; NULL when no
 * such `let` is in the program. */
static const char *aetherNullLetSourceHint(const char *word) {
    static PSCAL_THREAD_LOCAL char hint[400];
    const char *src = aetherGetLastSource();
    if (!src || !word) return NULL;
    size_t wl = strlen(word);
    /* each line that starts `let name = null` or, with no `let`, `name = null` */
    for (const char *ls = src; ls && *ls; ls = strchr(ls, '\n') ? strchr(ls, '\n') + 1 : NULL) {
        const char *n0 = ls;
        while (*n0 == ' ' || *n0 == '\t') n0++;
        if (strncmp(n0, "let ", 4) == 0) {
            n0 += 4;
            while (*n0 == ' ') n0++;
            if (strncmp(n0, "mut ", 4) == 0) { n0 += 4; while (*n0 == ' ') n0++; }
        }
        if (!(isalpha((unsigned char)*n0) || *n0 == '_')) continue;
        const char *n1 = n0;
        while (isalnum((unsigned char)*n1) || *n1 == '_') n1++;
        if (n1 == n0 || n1 - n0 >= 40) continue;
        const char *c = n1, *t0 = NULL, *t1 = NULL;
        while (*c == ' ') c++;
        if (*c == ':') {
            t0 = c + 1;
            while (*t0 == ' ') t0++;
            t1 = t0;
            while (*t1 && *t1 != '=' && *t1 != '\n' && *t1 != ';') t1++;
            c = t1;
            while (t1 > t0 && t1[-1] == ' ') t1--;
            if (t1 <= t0 || t1 - t0 >= 40) continue;
        }
        if (*c != '=' || c[1] == '=') continue;
        c++;
        while (*c == ' ') c++;
        if (strncmp(c, word, wl) != 0 || isalnum((unsigned char)c[wl]) || c[wl] == '_') continue;
        int nl = (int)(n1 - n0);
        char type[48] = "";
        if (t0) {
            snprintf(type, sizeof(type), "%.*s", (int)(t1 - t0), t0);
        } else {
            /* a later `name = <literal>;` names the type */
            char pat[48];
            snprintf(pat, sizeof(pat), "%.*s = ", nl, n0);
            for (const char *a = strstr(c, pat); a && !type[0]; a = strstr(a + 1, pat)) {
                if (a > src && (isalnum((unsigned char)a[-1]) || a[-1] == '_' || a[-1] == '.')) continue;
                const char *v = a + strlen(pat);
                if (*v == '"') snprintf(type, sizeof(type), "Text");
                else if (isdigit((unsigned char)*v) || (*v == '-' && isdigit((unsigned char)v[1]))) {
                    const char *d = v + 1;
                    while (isdigit((unsigned char)*d)) d++;
                    snprintf(type, sizeof(type), "%s", *d == '.' && isdigit((unsigned char)d[1]) ? "Real" : "Int");
                }
            }
        }
        const char *first = strcmp(type, "Text") == 0 ? "\"\"" : strcmp(type, "Int") == 0 ? "0"
                          : strcmp(type, "Real") == 0 ? "0.0" : strcmp(type, "Bool") == 0 ? "false" : NULL;
        if (first)
            snprintf(hint, sizeof(hint), "Aether has no `%s`: give `%.*s` a first value of its type, `let %.*s: %s = "
                     "%s;`, and where the program tests it for `%s`, keep a Bool beside it, `let found: Bool = false;`, "
                     "set when it is.", word, nl, n0, nl, n0, type, first, word);
        else
            snprintf(hint, sizeof(hint), "Aether has no `%s`: give `%.*s` a first value of its type, `let %.*s: Text = "
                     "\"\";` for a Text or `let %.*s: Int = 0;` for an Int, and where the program tests it for `%s`, "
                     "keep a Bool beside it, `let found: Bool = false;`, set when it is.",
                     word, nl, n0, nl, n0, nl, n0, word);
        return hint;
    }
    return NULL;
}

/* Whether `w` (n bytes) stands at `p` as a whole word of `src`. */
static bool srcWordAt(const char *src, const char *p, const char *w, size_t n) {
    if (strncmp(p, w, n) != 0) return false;
    if (p > src && (isalnum((unsigned char)p[-1]) || p[-1] == '_')) return false;
    return !(isalnum((unsigned char)p[n]) || p[n] == '_');
}

/* Whether `p` is inside a text literal or after a `//` on its line. */
static bool srcInTextOrComment(const char *src, const char *p) {
    const char *ls = p;
    while (ls > src && ls[-1] != '\n') ls--;
    bool inText = false;
    for (const char *c = ls; c < p; c++) {
        if (inText && *c == '\\' && c + 1 < p) { c++; continue; }
        if (*c == '"') inText = !inText;
        else if (!inText && c[0] == '/' && c[1] == '/') return true;
    }
    return inText;
}

static bool srcArrayElemTypeAt(const char *src, const char *name, char *out, size_t n, int depth);

/* The element type of a list expression at `e`: a name, a slice of one
 * (`entries[0..3]`), or a sort or reversal of one (`sorted_by_desc(es,
 * "value")`). */
static bool srcListExprElemType(const char *src, const char *e, char *out, size_t n, int depth) {
    while (*e == ' ') e++;
    const char *x0 = e, *x1 = e;
    while (isalnum((unsigned char)*x1) || *x1 == '_') x1++;
    if (x1 == x0 || x1 - x0 >= 40) return false;
    char name[40];
    snprintf(name, sizeof(name), "%.*s", (int)(x1 - x0), x0);
    const char *c = x1;
    while (*c == ' ') c++;
    if (*c == '(') {
        static const char *const kSame[] = {"sorted_by", "sorted_by_desc", "sorted", "sorted_desc", "reversed",
                                            "copy"};
        for (size_t i = 0; i < sizeof(kSame) / sizeof(kSame[0]); i++)
            if (strcmp(name, kSame[i]) == 0) return srcListExprElemType(src, c + 1, out, n, depth + 1);
        return false;
    }
    if (*c == '[') {
        const char *close = c + 1;
        int d = 1;
        for (; *close && *close != '\n' && d > 0; close++) {
            if (*close == '[') d++;
            else if (*close == ']') d--;
        }
        bool slice = false;
        for (const char *k = c + 1; k + 1 < close; k++)
            if (k[0] == '.' && k[1] == '.') slice = true;
        if (!slice) return false;
    } else if (*c != ';' && *c != ',' && *c != ')') {
        return false;
    }
    return srcArrayElemTypeAt(src, name, out, n, depth + 1);
}

/* The element type `T` of the list `name` in `src`: `name: T[]` (a `let` or a
 * parameter), or `let name = <a list expression>` read back to one (a model
 * tester's round 722: `let top = entries[0..min(3, length(entries))];`). */
static bool srcArrayElemTypeAt(const char *src, const char *name, char *out, size_t n, int depth) {
    size_t nl = strlen(name);
    if (depth > 4) return false;
    for (const char *q = strstr(src, name); q; q = strstr(q + 1, name)) {
        if (!srcWordAt(src, q, name, nl)) continue;
        const char *c = q + nl;
        while (*c == ' ') c++;
        if (*c != ':') continue;
        c++;
        while (*c == ' ') c++;
        const char *t0 = c;
        while (isalnum((unsigned char)*c) || *c == '_') c++;
        if (c == t0 || c - t0 >= (long)n || c[0] != '[' || c[1] != ']') continue;
        snprintf(out, n, "%.*s", (int)(c - t0), t0);
        return true;
    }
    for (const char *q = strstr(src, "let "); q; q = strstr(q + 4, "let ")) {
        if (!srcWordAt(src, q, "let", 3)) continue;
        const char *c = q + 4;
        while (*c == ' ') c++;
        if (!srcWordAt(src, c, name, nl)) continue;
        c += nl;
        while (*c == ' ') c++;
        if (*c != '=' || c[1] == '=') continue;
        return srcListExprElemType(src, c + 1, out, n, depth);
    }
    return false;
}

static bool srcArrayElemType(const char *src, const char *name, char *out, size_t n) {
    return srcArrayElemTypeAt(src, name, out, n, 0);
}

/* The fields of `type T { a: X; b: Y; }` in `src`, as "`e.a` and `e.b`", and
 * whether `ident` is one of them. False when there is no such record. */
static bool srcRecordFields(const char *src, const char *type, const char *elem, const char *ident,
                            char *out, size_t n, bool *isField) {
    size_t tl = strlen(type);
    *isField = false;
    for (const char *q = strstr(src, "type "); q; q = strstr(q + 5, "type ")) {
        if (!srcWordAt(src, q, "type", 4)) continue;
        const char *c = q + 5;
        while (*c == ' ') c++;
        if (!srcWordAt(src, c, type, tl)) continue;
        c += tl;
        while (*c == ' ') c++;
        if (*c != '{') continue;
        c++;
        char names[4][40];
        int count = 0, depth = 1;
        bool start = true;
        for (; *c && depth > 0; c++) {
            if (*c == '{') { depth++; continue; }
            if (*c == '}') { depth--; continue; }
            if (depth != 1) continue;
            if (*c == ';' || *c == '\n') { start = true; continue; }
            if (*c == ' ' || *c == '\t') continue;
            if (!start) continue;
            start = false;
            const char *f0 = c, *f1 = c;
            while (isalnum((unsigned char)*f1) || *f1 == '_') f1++;
            const char *d = f1;
            while (*d == ' ') d++;
            if (f1 == f0 || *d != ':' || f1 - f0 >= 40) continue;
            if (strncmp(f0, "fn", 2) == 0 && f1 - f0 == 2) continue;
            if ((size_t)(f1 - f0) == strlen(ident) && strncmp(f0, ident, (size_t)(f1 - f0)) == 0) *isField = true;
            if (count < 4) snprintf(names[count++], sizeof(names[0]), "%.*s", (int)(f1 - f0), f0);
            c = f1 - 1;
        }
        if (count == 0) return false;
        size_t ol = 0;
        out[0] = '\0';
        for (int i = 0; i < count; i++) {
            int w = snprintf(out + ol, n - ol, "%s`%s.%s`", i == 0 ? "" : i + 1 == count ? " and " : ", ", elem,
                             names[i]);
            if (w < 0 || (size_t)w >= n - ol) return false;
            ol += (size_t)w;
        }
        return true;
    }
    return false;
}

/* `loop e in top { fx { println(name, ": ", format_float(rev, 2)); } }`, the
 * header mended from `for (const [name, rev] of top)` and the body left: the
 * names the destructuring gave are the element's fields (a walk ahead of a
 * model tester's round 716, where SCOPE-001 had no hint). NULL unless the name
 * is declared nowhere and every loop around a use of it names a record
 * element the same way. */
static const char *aetherLoopElementSourceHint(const char *ident) {
    static PSCAL_THREAD_LOCAL char hint[400];
    const char *src = aetherGetLastSource();
    size_t il = ident ? strlen(ident) : 0;
    if (!src || il == 0 || il >= 40) return NULL;
    char elem[40] = "", type[40] = "";
    int uses = 0;
    for (const char *q = strstr(src, ident); q; q = strstr(q + il, ident)) {
        if (!srcWordAt(src, q, ident, il) || srcInTextOrComment(src, q)) continue;
        const char *ls = q;
        while (ls > src && ls[-1] != '\n') ls--;
        const char *t = ls;
        while (*t == ' ' || *t == '\t') t++;
        /* a declaration: `let NAME`, `let (a, NAME)`, `loop NAME in`, a parameter */
        const char *b = q;
        while (b > t && b[-1] == ' ') b--;
        if ((b - t >= 3 && srcWordAt(src, b - 3, "let", 3)) || (b - t >= 4 && srcWordAt(src, b - 4, "loop", 4)) ||
            (b - t >= 5 && srcWordAt(src, b - 5, "const", 5)) || (b - t >= 3 && srcWordAt(src, b - 3, "var", 3)))
            return NULL;
        if (strncmp(t, "let (", 5) == 0 && !memchr(t, '=', (size_t)(q - t))) return NULL;
        if (strncmp(t, "fn ", 3) == 0) return NULL;
        if (q > src && q[-1] == '.') continue;
        /* a field's own name: `type Entry { key: Text; }`, `new Entry { key: k }` */
        const char *after = q + il;
        while (*after == ' ') after++;
        if (*after == ':') continue;
        /* the innermost `loop E in C {` whose body holds this use */
        const char *best = NULL, *bestE = NULL, *bestC = NULL;
        size_t bestEl = 0, bestCl = 0;
        for (const char *l = strstr(src, "loop "); l && l < q; l = strstr(l + 5, "loop ")) {
            if (!srcWordAt(src, l, "loop", 4) || srcInTextOrComment(src, l)) continue;
            const char *e0 = l + 5, *e1 = e0;
            while (isalnum((unsigned char)*e1) || *e1 == '_') e1++;
            if (e1 == e0 || strncmp(e1, " in ", 4) != 0) continue;
            const char *c0 = e1 + 4, *c1 = c0;
            while (isalnum((unsigned char)*c1) || *c1 == '_') c1++;
            const char *br = c1;
            while (*br == ' ') br++;
            if (c1 == c0 || *br != '{') continue;
            int depth = 0;
            const char *end = br;
            for (; *end; end++) {
                if (*end == '"' ) {
                    for (end++; *end && *end != '"' && *end != '\n'; end++)
                        if (*end == '\\' && end[1]) end++;
                    if (!*end) break;
                    continue;
                }
                if (*end == '{') depth++;
                else if (*end == '}' && --depth == 0) break;
            }
            if (!(br < q && q < end)) continue;
            if (!best || l > best) {
                best = l; bestE = e0; bestEl = (size_t)(e1 - e0); bestC = c0; bestCl = (size_t)(c1 - c0);
            }
        }
        if (!best || bestEl >= sizeof(elem) || bestCl >= 40) return NULL;
        char coll[40], t2[40];
        snprintf(coll, sizeof(coll), "%.*s", (int)bestCl, bestC);
        if (!srcArrayElemType(src, coll, t2, sizeof(t2))) return NULL;
        if (uses == 0) {
            snprintf(elem, sizeof(elem), "%.*s", (int)bestEl, bestE);
            snprintf(type, sizeof(type), "%s", t2);
        } else if (strlen(elem) != bestEl || strncmp(elem, bestE, bestEl) != 0 || strcmp(type, t2) != 0) {
            return NULL;
        }
        uses++;
    }
    if (uses == 0) return NULL;
    char fields[200];
    bool isField = false;
    if (!srcRecordFields(src, type, elem, ident, fields, sizeof(fields), &isField)) return NULL;
    if (isField)
        snprintf(hint, sizeof(hint), "'%s' is a field of `%s`, the element the loop around it names `%s`: write `%s.%s`.",
                 ident, type, elem, elem, ident);
    else
        snprintf(hint, sizeof(hint), "'%s' is not declared: the loop around it names its element `%s`, %s `%s`, and "
                 "reads its fields through it: %s.", ident, elem, strchr("AEIOUaeiou", type[0]) ? "an" : "a", type,
                 fields);
    return hint;
}

/* rea's hook, asked only when a name is out of scope: a map's value read in a
 * loop over its keys is told here, with its own line, and "" keeps rea's
 * "declare it before that block" from following it (a model tester's
 * round 814). */
/* Elixir's `IO.puts(...)` and `Enum.sum(xs)` reach rea's scope check, whose
 * hook is given no line: rea reports in source order, so it is the next line
 * that writes `IO.`, told in Aether's words (elixir_hints.c; a walk ahead of a
 * model tester's round 822). Reports it and gives "", or NULL. */
static const char *elixirModuleScopeHint(const char *ident) {
    static const char *const kMods[] = { "IO", "Enum", "String", "Map", "Integer", "List", "Keyword" };
    static PSCAL_THREAD_LOCAL const char *lastSrc;
    static PSCAL_THREAD_LOCAL size_t lastLen;
    static PSCAL_THREAD_LOCAL int seen[7];
    int m = -1;
    for (int i = 0; i < 7; i++)
        if (strcmp(ident, kMods[i]) == 0) m = i;
    const char *src = aetherGetLastSource();
    if (m < 0 || !src) return NULL;
    size_t len = strlen(src);
    if (src != lastSrc || len != lastLen) {
        lastSrc = src;
        lastLen = len;
        memset(seen, 0, sizeof(seen));
    }
    size_t il = strlen(ident);
    int line = 1, at = 0;
    bool inStr = false;
    /* code only: an `IO.` in a comment or a string is not the call rea saw */
    for (const char *c = src; *c && !at; c++) {
        if (*c == '\n') {
            line++;
            inStr = false;
            continue;
        }
        if (inStr) {
            if (*c == '\\' && c[1] && c[1] != '\n') c++;
            else if (*c == '"') inStr = false;
            continue;
        }
        if (*c == '"') {
            inStr = true;
            continue;
        }
        if (c[0] == '/' && c[1] == '/') {
            while (c[1] && c[1] != '\n') c++;
            continue;
        }
        if (line > seen[m] && strncmp(c, ident, il) == 0 && c[il] == '.' &&
            (c == src || !(isalnum((unsigned char)c[-1]) || c[-1] == '_' || c[-1] == '.')))
            at = line;
    }
    if (!at) return NULL;
    seen[m] = at;
    const char *h = aetherElixirLineHint(at);
    if (!h) return NULL;
    static PSCAL_THREAD_LOCAL char detail[3400];
    snprintf(detail, sizeof(detail), "identifier '%.60s' not in scope.\nhint: %s", ident, h);
    aetherSemanticReportCoded("SCOPE-001", "scope", at, detail, 1);
    return "";
}

/* A map that nothing in the program declares, read as one: `if !(has(h,
 * "nothing"))` with no other `h` in the program was a bare SCOPE-001 (a walk
 * ahead of a model tester's Perl round 851, whose `exists $h{nothing}`
 * tested a hash it never declared). Every use of the name must be a map
 * read -- `has(h, ...)`, `get(h, ...)`, `keys(h)`, `values(h)` or `h[...]`,
 * with at least one that only a map takes -- so a name declared anywhere,
 * even out of reach, gets no such hint. */
static const char *aetherUndeclaredMapHint(const char *ident) {
    static PSCAL_THREAD_LOCAL char hint[300];
    const char *src = aetherGetLastSource();
    size_t wl = ident ? strlen(ident) : 0;
    if (!src || wl == 0 || wl >= 48) return NULL;
    int reads = 0;
    bool mapOnly = false;
    for (const char *c = src; *c; c++) {
        if (*c == '"') {
            for (c++; *c && *c != '"'; c++)
                if (*c == '\\' && c[1]) c++;
            if (!*c) break;
            continue;
        }
        if (*c == '/' && c[1] == '/') {
            while (c[1] && c[1] != '\n') c++;
            continue;
        }
        if (strncmp(c, ident, wl) != 0) continue;
        if (c > src && (isalnum((unsigned char)c[-1]) || c[-1] == '_' || c[-1] == '.')) continue;
        if (isalnum((unsigned char)c[wl]) || c[wl] == '_') continue;
        const char *after = c + wl;
        while (*after == ' ') after++;
        const char *before = c;
        while (before > src && before[-1] == ' ') before--;
        if (*after == '[') {
            const char *k = after + 1;
            while (*k == ' ') k++;
            if (*k == '"') mapOnly = true;
        } else if (before > src && before[-1] == '(' && (*after == ',' || *after == ')')) {
            const char *f1 = before - 1, *f0 = f1;
            while (f0 > src && (isalnum((unsigned char)f0[-1]) || f0[-1] == '_')) f0--;
            size_t fl = (size_t)(f1 - f0);
            bool two = *after == ',', one = *after == ')';
            if (two && fl == 3 && (strncmp(f0, "has", 3) == 0 || strncmp(f0, "get", 3) == 0))
                mapOnly = true;
            else if (one && ((fl == 4 && strncmp(f0, "keys", 4) == 0) || (fl == 6 && strncmp(f0, "values", 6) == 0)))
                mapOnly = true;
            else
                return NULL;
        } else {
            return NULL;
        }
        reads++;
        c = after - 1;
    }
    if (!reads || !mapOnly) return NULL;
    snprintf(hint, sizeof(hint),
             "nothing in this program declares `%s`: a map is declared with its type before its first use, "
             "`let %s: Map[Text, Int] = {};`, and filled before it is read.",
             ident, ident);
    return hint;
}

/* `find(x)` reading `parent[x]` where `parent` is a `let` in `main`: a local of
 * another function. SCOPE-001 had no hint, or "declare it first with `let`:
 * `let parent: Int = ...;`" (union-find and memo programs in the benchmark's
 * archived first attempts, 2026-12-08). A function sees its parameters and the
 * top-level names, and a top-level `let` above it is shared and can be changed. */
static const char *aetherLocalOfOtherFnHint(const char *ident) {
    const char *src = aetherGetLastSource();
    size_t il = ident ? strlen(ident) : 0;
    if (!src || il == 0 || il > 60) return NULL;
    char fnName[64] = "", declFn[64] = "", declText[160] = "";
    int ln = 0, fnLine = 0, declLine = 0, declFns = 0;
    bool useElsewhere = false, topDecl = false;
    /* the functions that declare or take the name, by header line */
    int ownFns[32], nOwn = 0;
    int useFns[32], nUse = 0;
    for (const char *ls = src; ls && *ls; ) {
        ln++;
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *w = ls;
        while (w < le && (*w == ' ' || *w == '\t')) w++;
        bool indented = w > ls;
        if (!indented && le - w > 3 && strncmp(w, "fn ", 3) == 0) {
            const char *n0 = w + 3, *n1 = n0;
            while (n1 < le && (isalnum((unsigned char)*n1) || *n1 == '_')) n1++;
            snprintf(fnName, sizeof(fnName), "%.*s", (int)(n1 - n0 < 60 ? n1 - n0 : 60), n0);
            fnLine = ln;
            /* a parameter of that name */
            for (const char *c = n1; c + il < le; c++)
                if (strncmp(c, ident, il) == 0 && !(isalnum((unsigned char)c[-1]) || c[-1] == '_') &&
                    (c[il] == ':' || (c[il] == ' ' && c[il + 1] == ':'))) {
                    if (nOwn < 32) ownFns[nOwn++] = fnLine;
                    break;
                }
        } else if (!indented && w < le && *w != '}' && *w != '/' && *w != '@') {
            fnName[0] = '\0';
            fnLine = 0;
        }
        bool isDecl = le - w > (long)il + 4 && strncmp(w, "let ", 4) == 0 && strncmp(w + 4, ident, il) == 0 &&
                      (w[4 + il] == ':' || w[4 + il] == ' ' || w[4 + il] == '=');
        /* `loop parent in ...` and `let (parent, n) = ...` bind it too */
        if (indented && fnLine && !isDecl) {
            const char *b = NULL, *bEnd = NULL;
            if (le - w > 5 && strncmp(w, "loop ", 5) == 0) {
                /* the names before ` in `, not a loop's test */
                for (const char *c = w + 5; c + 4 <= le && !bEnd; c++) {
                    if (!(isalnum((unsigned char)*c) || *c == '_' || *c == ',' || *c == ' ')) break;
                    if (strncmp(c, " in ", 4) == 0) bEnd = c;
                }
                if (bEnd) b = w + 5;
            } else if (le - w > 5 && strncmp(w, "let (", 5) == 0) {
                b = w + 5;
                bEnd = memchr(b, ')', (size_t)(le - b));
            }
            for (const char *c = b; c && bEnd && c + il <= bEnd; c++)
                if (strncmp(c, ident, il) == 0 && !(isalnum((unsigned char)c[-1]) || c[-1] == '_') &&
                    !(isalnum((unsigned char)c[il]) || c[il] == '_')) {
                    bool seen = false;
                    for (int i = 0; i < nOwn; i++) seen = seen || ownFns[i] == fnLine;
                    if (!seen && nOwn < 32) ownFns[nOwn++] = fnLine;
                    break;
                }
        }
        if (isDecl && !indented) topDecl = true;
        if (isDecl && indented && fnLine) {
            bool seen = false;
            for (int i = 0; i < nOwn; i++) seen = seen || ownFns[i] == fnLine;
            if (!seen && nOwn < 32) ownFns[nOwn++] = fnLine;
            if (!declLine) {
                declLine = ln;
                snprintf(declFn, sizeof(declFn), "%s", fnName);
                const char *e = le;
                while (e > w && (e[-1] == ' ' || e[-1] == '\r')) e--;
                if (e - w < 110)
                    snprintf(declText, sizeof(declText), "%.*s", (int)(e - w), w);
                else {
                    const char *eq = strchr(w, '=');
                    if (eq && eq < le && eq - w < 100)
                        snprintf(declText, sizeof(declText), "%.*s= ...;", (int)(eq - w), w);
                }
                declFns++;
            }
        } else if (indented && fnLine && !isDecl) {
            /* a use, outside strings */
            bool inStr = false;
            for (const char *c = w; c + il <= le; c++) {
                if (*c == '"' && (c == w || c[-1] != '\\')) inStr = !inStr;
                if (inStr || strncmp(c, ident, il) != 0) continue;
                if (c > w && (isalnum((unsigned char)c[-1]) || c[-1] == '_' || c[-1] == '.')) continue;
                if (isalnum((unsigned char)c[il]) || c[il] == '_') continue;
                bool seen = false;
                for (int i = 0; i < nUse; i++) seen = seen || useFns[i] == fnLine;
                if (!seen && nUse < 32) useFns[nUse++] = fnLine;
                break;
            }
        }
        ls = *le ? le + 1 : le;
    }
    if (topDecl || !declLine || !declFn[0] || !declText[0]) return NULL;
    for (int i = 0; i < nUse; i++) {
        bool own = false;
        for (int j = 0; j < nOwn; j++) own = own || ownFns[j] == useFns[i];
        if (!own) useElsewhere = true;
    }
    if (!useElsewhere) return NULL;
    static PSCAL_THREAD_LOCAL char hint[480];
    static PSCAL_THREAD_LOCAL char told[64];
    static PSCAL_THREAD_LOCAL unsigned long toldSum;
    unsigned long sum = 5381;
    for (const char *c = src; *c; c++) sum = sum * 33 + (unsigned char)*c;
    /* each later use of the same name: the short form */
    if (toldSum == sum && strcmp(told, ident) == 0)
        snprintf(hint, sizeof(hint), "`%s` is a local of `%s` (line %d): move its `let` to the top level.", ident,
                 declFn, declLine);
    else
        snprintf(hint, sizeof(hint),
                 "`%s` is a local of `%s` (line %d), and a function sees only its parameters and the top-level "
                 "names: move `%s` to the top level, above the functions that use it, or pass it as a parameter.",
                 ident, declFn, declLine, declText);
    toldSum = sum;
    snprintf(told, sizeof(told), "%s", ident);
    return hint;
}

/* `println("ok = " + string_bool(ok));` was told "there is no string_bool";
 * `distance: Int.MAX,` was told the limit to write. Each is now told its own
 * line with the name's Aether in place (the benchmark's own failures, a
 * seventh batch, 2026-12-08). One occurrence per call, in line order, as the
 * engine reports them. */
static bool nlWordCh(char c) { return isalnum((unsigned char)c) || c == '_'; }

/* Each `/` inside an index written `div`: Go's `sorted[n/2]` and
 * `buckets[m/10*10]`, an integer quotient, where Aether's `/` is real division
 * and an index needs an Int. A `[` right after a name, `]` or `)` opens an
 * index; a list literal's `[` does not. False when nothing changed (a model
 * tester's second Go series, round 1040: `float64(sorted[n/2])` was told
 * `real(sorted[n/2])`, and its next run named the `/`). */
static bool nlIndexSlashToDiv(const char *in, char *out, size_t n) {
    size_t o = 0;
    int depth = 0, idx[16] = {0};
    bool changed = false;
    for (const char *c = in; *c; c++) {
        if (o + 8 >= n) return false;
        if (*c == '"' || *c == '\'') {
            char q = *c;
            out[o++] = *c;
            for (c++; *c && *c != q; c++) {
                if (o + 8 >= n) return false;
                if (*c == '\\' && c[1]) out[o++] = *c++;
                out[o++] = *c;
            }
            if (!*c) break;
            out[o++] = *c;
            continue;
        }
        if (*c == '[') {
            bool isIndex = c > in && (nlWordCh(c[-1]) || c[-1] == ']' || c[-1] == ')');
            if (depth < 16) idx[depth] = isIndex;
            depth++;
        } else if (*c == ']' && depth > 0) {
            depth--;
        } else if (*c == '/' && depth > 0 && depth <= 16 && idx[depth - 1] && c[1] != '/' && c[1] != '=' &&
                   c > in && c[-1] != '/') {
            while (o > 0 && out[o - 1] == ' ') o--;
            memcpy(out + o, " div ", 5);
            o += 5;
            while (c[1] == ' ') c++;
            changed = true;
            continue;
        }
        out[o++] = *c;
    }
    out[o] = '\0';
    return changed;
}

static bool aetherNameLineRewrite(const char *ident, const char *a, const char *b, char *out, size_t n) {
    static const char *const boolText[] = {"string_bool", "bool_str", "bool_to_text", "bool_to_string", NULL};
    static const char *const renames[][2] = {{"int_to_string", "int_to_text"}, {"real_to_string", "real_to_text"},
                                       {"float64", "real"}, {"float32", "real"}, {NULL, NULL}};
    static const char *const maxNames[] = {"MAX", "MAX_VALUE", "max", "MaxValue", NULL};
    static const char *const minNames[] = {"MIN", "MIN_VALUE", "min", "MinValue", NULL};
    int kind = 0; /* 1 bool text, 2 rename, 3 Int limit */
    const char *to = NULL;
    for (int i = 0; boolText[i]; i++)
        if (!strcmp(ident, boolText[i])) kind = 1;
    for (int i = 0; renames[i][0]; i++)
        if (!strcmp(ident, renames[i][0])) {
            kind = 2;
            to = renames[i][1];
        }
    if (!strcmp(ident, "Int")) kind = 3;
    if (!kind) return false;
    size_t il = strlen(ident);
    char buf[600];
    size_t k = 0;
    int changed = 0;
    for (const char *c = a; c < b;) {
        if (*c == '"') {
            const char *e = c + 1;
            while (e < b && *e != '"') {
                if (*e == '\\' && e + 1 < b) e++;
                e++;
            }
            if (e < b) e++;
            if (k + (size_t)(e - c) + 1 >= sizeof(buf)) return false;
            memcpy(buf + k, c, (size_t)(e - c));
            k += (size_t)(e - c);
            c = e;
            continue;
        }
        bool word = (c == a || !nlWordCh(c[-1])) && (size_t)(b - c) >= il && !strncmp(c, ident, il) &&
                    (c + il == b || !nlWordCh(c[il])) && (c == a || c[-1] != '.');
        if (word && kind == 1 && c + il < b && c[il] == '(') {
            const char *p = c + il + 1;
            int d = 1;
            const char *q = p;
            for (; q < b && d > 0; q++) {
                if (*q == '(') d++;
                else if (*q == ')') d--;
            }
            if (d) return false;
            const char *argEnd = q - 1;
            while (p < argEnd && *p == ' ') p++;
            /* after `"..." +`, the value itself; otherwise `("" + x)` */
            const char *l = c;
            while (l > a && l[-1] == ' ') l--;
            bool afterText = l > a && l[-1] == '+';
            if (afterText) {
                const char *l2 = l - 1;
                while (l2 > a && l2[-1] == ' ') l2--;
                afterText = l2 > a && l2[-1] == '"';
            }
            bool simple = true;
            for (const char *x = p; x < argEnd; x++)
                if (!nlWordCh(*x) && *x != '.') simple = false;
            const char *r = q;
            while (r < b && *r == ' ') r++;
            bool wholeArg = l > a && strchr("(,=", l[-1]) && (r == b || strchr("),;", *r));
            int w = afterText && simple ? snprintf(buf + k, sizeof(buf) - k, "%.*s", (int)(argEnd - p), p)
                    : wholeArg ? snprintf(buf + k, sizeof(buf) - k, "\"\" + %.*s", (int)(argEnd - p), p)
                               : snprintf(buf + k, sizeof(buf) - k, "(\"\" + %.*s)", (int)(argEnd - p), p);
            if (w < 0 || (size_t)w >= sizeof(buf) - k) return false;
            k += (size_t)w;
            changed++;
            c = q;
            continue;
        }
        if (word && kind == 2) {
            size_t tl = strlen(to);
            if (k + tl + 1 >= sizeof(buf)) return false;
            memcpy(buf + k, to, tl);
            k += tl;
            changed++;
            c += il;
            continue;
        }
        if (word && kind == 3 && c + il < b && c[il] == '.') {
            const char *m = c + il + 1, *me = m;
            while (me < b && nlWordCh(*me)) me++;
            int lim = 0;
            for (int i = 0; maxNames[i]; i++)
                if ((size_t)(me - m) == strlen(maxNames[i]) && !strncmp(m, maxNames[i], (size_t)(me - m))) lim = 1;
            for (int i = 0; minNames[i]; i++)
                if ((size_t)(me - m) == strlen(minNames[i]) && !strncmp(m, minNames[i], (size_t)(me - m))) lim = 2;
            if (!lim) return false;
            const char *l = c;
            while (l > a && l[-1] == ' ') l--;
            const char *r = me;
            while (r < b && *r == ' ') r++;
            bool whole = (l == a || strchr("=:(,[", l[-1])) && (r == b || strchr(";,)]}", *r));
            const char *v = lim == 1 ? "9223372036854775807"
                                     : whole ? "-9223372036854775807 - 1" : "(-9223372036854775807 - 1)";
            size_t vl = strlen(v);
            if (k + vl + 1 >= sizeof(buf)) return false;
            memcpy(buf + k, v, vl);
            k += vl;
            changed++;
            c = me;
            continue;
        }
        if (k + 2 >= sizeof(buf)) return false;
        buf[k++] = *c++;
    }
    buf[k] = '\0';
    if (!changed) return false;
    snprintf(out, n, "%s", buf);
    return true;
}

static bool nlHasWord(const char *a, const char *b, const char *w, char next) {
    size_t wl = strlen(w);
    for (const char *c = a; c < b; c++) {
        if (*c == '"') {
            for (c++; c < b && *c != '"'; c++)
                if (*c == '\\' && c + 1 < b) c++;
            continue;
        }
        if ((c == a || (!nlWordCh(c[-1]) && c[-1] != '.')) && (size_t)(b - c) >= wl && !strncmp(c, w, wl) &&
            (c + wl == b || !nlWordCh(c[wl])) && (!next || (c + wl < b && c[wl] == next)))
            return true;
    }
    return false;
}

static bool aetherNameLineNotInScope(const char *ident) {
    static PSCAL_THREAD_LOCAL const char *lastSrc;
    static PSCAL_THREAD_LOCAL size_t lastLen;
    static PSCAL_THREAD_LOCAL char seen[8][40];
    static PSCAL_THREAD_LOCAL int seenLine[8];
    static PSCAL_THREAD_LOCAL int nSeen;
    const char *src = aetherGetLastSource();
    if (!ident || !*ident || !src || strlen(ident) >= sizeof(seen[0])) return false;
    static const char *const names[] = {"string_bool", "bool_str", "bool_to_text", "bool_to_string", "int_to_string",
                                  "real_to_string", "float64", "float32", "Int", NULL};
    int which = -1;
    for (int i = 0; names[i]; i++)
        if (!strcmp(ident, names[i])) which = i;
    if (which < 0) return false;
    size_t sl = strlen(src);
    if (src != lastSrc || sl != lastLen) {
        lastSrc = src;
        lastLen = sl;
        nSeen = 0;
    }
    int after = 0, slot = -1;
    for (int i = 0; i < nSeen; i++)
        if (!strcmp(seen[i], ident)) {
            after = seenLine[i];
            slot = i;
        }
    int line = 1;
    const char *ls = src;
    while (ls && line <= after) {
        ls = strchr(ls, '\n');
        if (ls) ls++;
        line++;
    }
    for (; ls && *ls; line++) {
        const char *le = strchr(ls, '\n');
        if (!le) le = ls + strlen(ls);
        const char *a = ls, *b = le;
        while (a < b && (*a == ' ' || *a == '\t')) a++;
        for (const char *c = a; c + 1 < b; c++) {
            if (*c == '"') {
                for (c++; c < b && *c != '"'; c++)
                    if (*c == '\\' && c + 1 < b) c++;
            } else if (c[0] == '/' && c[1] == '/') {
                b = c;
                break;
            }
        }
        while (b > a && (b[-1] == ' ' || b[-1] == '\t' || b[-1] == '\r')) b--;
        char told[600];
        if (b > a && nlHasWord(a, b, ident, which < 4 ? '(' : which == 8 ? '.' : 0)) {
            if (slot < 0 && nSeen < 8) {
                slot = nSeen++;
                snprintf(seen[slot], sizeof(seen[slot]), "%s", ident);
            }
            if (slot >= 0) seenLine[slot] = line;
            /* the line the engine reports: told, or the old hint */
            if (b - a >= 300 || !aetherNameLineRewrite(ident, a, b, told, sizeof(told))) return false;
            /* the line's other such names, in the same words */
            for (int i = 0; names[i]; i++) {
                char again[600];
                if (i != which && aetherNameLineRewrite(names[i], told, told + strlen(told), again, sizeof(again)))
                    snprintf(told, sizeof(told), "%s", again);
            }
            /* an index's `/` as `div`, so the told line runs (round 1040) */
            char divd[600];
            if (nlIndexSlashToDiv(told, divd, sizeof(divd)))
                snprintf(told, sizeof(told), "%s", divd);
            char hint[1100];
            if (which < 4)
                snprintf(hint, sizeof(hint), "there is no %s: `\"\" + b` is \"true\" or \"false\", so line %d is `%s`.",
                         ident, line, told);
            else if (which < 6)
                snprintf(hint, sizeof(hint), "write `%s`: line %d is `%s`.",
                         which == 4 ? "int_to_text(n)" : "real_to_text(r)", line, told);
            else if (which < 8)
                snprintf(hint, sizeof(hint), "write `real(x)`: Aether's Real is its one float type, so line %d is `%s`.",
                         line, told);
            else
                snprintf(hint, sizeof(hint), "`Int` is a type, not a value, and has no members such as `Int.MIN` or "
                         "`Int.MAX`: with the limit itself, line %d is `%s`.", line, told);
            char detail[1300];
            snprintf(detail, sizeof(detail), "identifier '%.40s' not in scope.\nhint: %s", ident, hint);
            aetherSemanticReportCoded("SCOPE-001", "scope", line, detail, 1);
            return true;
        }
        ls = *le ? le + 1 : NULL;
    }
    return false;
}

const char *aetherReaUnknownIdentifierHint(const char *ident) {
    int line = 0;
    const char *lv = ident ? aetherLoopValueScopeHint(ident, &line) : NULL;
    if (lv && line > 0) {
        char detail[900];
        snprintf(detail, sizeof(detail), "identifier '%.60s' not in scope.\nhint: %s", ident, lv);
        aetherSemanticReportCoded("SCOPE-001", "scope", line, detail, 1);
        return "";
    }
    /* an R program's `cat(...)`, told its line (r_hints.c) */
    if (ident && aetherRNotInScope(ident)) return "";
    if (ident && aetherNameLineNotInScope(ident)) return "";
    const char *ex = ident ? elixirModuleScopeHint(ident) : NULL;
    if (ex) return ex;
    return aetherUnknownIdentifierHint(ident);
}

const char *aetherUnknownIdentifierHint(const char *ident) {
    const char *hint;

    if (!ident) {
        return NULL;
    }
    if ((hint = aetherContractNameHint(ident)) != NULL) {
        return hint;
    }
    /* Julia's `best = nothing` (a walk ahead of a model tester's round 811) */
    if (strcmp(ident, "nothing") == 0) {
        return "Aether has no `nothing`: keep a Bool beside the value that says whether it is set, "
               "`let bestFound: Bool = false;`, and test `!bestFound` where Julia tests `best === nothing`.";
    }
    /* A TOON getter called with the wrong argument count is already a
     * BUILT-002; "" tells the engine not to add a SCOPE-001 for it. */
    if (aetherAstPrepassReportedArity(ident)) {
        return "";
    }
    if ((hint = aetherDeferredCaseHint(ident)) != NULL) {
        return hint;
    }
    if ((hint = aetherEntryFileModHint(ident)) != NULL) {
        return hint;
    }
    if ((hint = aetherNestedFnOutsideHint(ident)) != NULL) {
        return hint;
    }
    if ((hint = aetherLocalOfOtherFnHint(ident)) != NULL) {
        return hint;
    }
    /* `pp.0` on a tuple from another module reads the lowered field `item0`;
     * TUP-001 on `pp`'s declaration follows, so that name is not reported. */
    if (strncmp(ident, "item", 4) == 0 && ident[4] && aetherParserLoweredForeignTupleSlot()) {
        const char *d = ident + 4;
        while (*d >= '0' && *d <= '9') d++;
        if (!*d) return "";
    }
    for (int i = 0; i < g_bareMapKeyCount; i++) {
        static PSCAL_THREAD_LOCAL char keyHint[320];
        if (strcmp(g_bareMapKeys[i], ident) != 0) continue;
        if (g_bareMapKeyIsMap[i])
            snprintf(keyHint, sizeof(keyHint), "a map's keys are Text: write `{\"%.50s\": ...}`, with quotes.", ident);
        else
            /* `{ name: "x", score: 2 }`, a JavaScript object: a record, whose
             * fields may differ in type, more often than a map (a model
             * tester's JavaScript series, 2026-12-04). */
            snprintf(keyHint, sizeof(keyHint),
                     "a record is a `type`: declare `type T { %.50s: ...; }` and write `new T { %.50s: ... }`; "
                     "a map's keys are Text, `{\"%.50s\": ...}`, with quotes.", ident, ident, ident);
        return keyHint;
    }
    /* `strings.Split(line, ":")`: the call in Aether's words (a Go walk,
     * 2026-12-06) */
    if ((hint = aetherGoPackageHint(ident)) != NULL) {
        return hint;
    }
    /* MATLAB's `m = containers.Map();` (matlab_hints.c) */
    /* `counts(j)` on a line that is still Fortran (fortran_hints.c) */
    /* `loans(m)` on a line that is still Visual Basic (vb_hints.c) */
    if ((hint = aetherVbNameHint(ident)) != NULL) return hint;
    if ((hint = aetherFortranNameHint(ident)) != NULL) return hint;
    if ((hint = aetherMatlabNameHint(ident)) != NULL) return hint;
    /* `let p1 = index(s, ',');`, `counts[nc] = 0` never declared (fortran_hints.c) */
    if ((hint = aetherFortranHabitNameHint(ident)) != NULL) return hint;
    if ((hint = aetherParsedNanHint(ident)) != NULL) return hint;
    if (strcmp(ident, "containers") == 0 && aetherLooksLikeMatlab(aetherGetLastSource()))
        return "this is MATLAB: `containers.Map()` is an empty map, `{}`, in a `let` that gives its type, "
               "`let m: Map[Text, Real] = {};`, and `m(k)` is `m[k]`.";
    /* `table.insert(names, k)` (a model tester's Lua series, walked ahead of
     * round 759) */
    if ((hint = aetherLuaLibraryHint(ident)) != NULL) {
        return hint;
    }
    /* Bash's `IFS` and `awk(...)` in a program written in Aether (sh_hints.c, a model tester's round 1333) */
    if ((hint = aetherShNameHint(ident)) != NULL) {
        return hint;
    }
    /* `if err != nil {` after the tuple became `let (n, ok) = try_...` (a
     * model tester's round 669, 2026-12-06) */
    if ((hint = aetherGoErrNilHint(ident)) != NULL) {
        return hint;
    }
    if (strcmp(ident, "isNaN") == 0 && (hint = aetherIsNaNSourceHint()) != NULL) {
        return hint;
    }
    if ((strcmp(ident, "null") == 0 || strcmp(ident, "None") == 0 || strcmp(ident, "nil") == 0 ||
         strcmp(ident, "NULL") == 0 || strcmp(ident, "undefined") == 0) &&
        ((hint = aetherNullTestSourceHint(ident)) != NULL || (hint = aetherNullLetSourceHint(ident)) != NULL)) {
        return hint;
    }
    if (strcmp(ident, "array") == 0 && (hint = aetherPhpArraySourceHint()) != NULL) {
        return hint;
    }
    if ((hint = aetherNameHintFor(ident)) != NULL) {
        return hint;
    }
    if ((hint = aetherModuleFileHint(ident)) != NULL) {
        return hint;
    }
    if ((hint = aetherLoopElementSourceHint(ident)) != NULL) {
        return hint;
    }
    /* `fn b() -> Int { ret a() + 1; }` inside a type, `a` a sibling method:
     * members are not implicit (the guide), and SCOPE-001 alone did not say
     * so (an Aether records battery, 2026-12-02). */
    {
        char owner[96];
        if (aetherAstSoleMethodOwner(ident, owner, sizeof(owner))) {
            static PSCAL_THREAD_LOCAL char methodHint[320];
            snprintf(methodHint, sizeof(methodHint),
                     "'%s' is a method of %s: inside %s's methods call it through self, "
                     "`self.%s(...)`; elsewhere call it on a %s value, `x.%s(...)`.",
                     ident, owner, owner, ident, owner, ident);
            return methodHint;
        }
    }
    /* `Dish("a", 5)` and `Dish.label(d)`: a record type used as a value. */
    {
        AST *type = lookupType(ident);
        for (int i = 0; type && type->type != AST_RECORD_TYPE && i < 8; i++)
            type = type->right != type ? type->right : NULL;
        if (type) {
            /* the record's own fields: `new Counter { counts: ... }` (a model
             * tester's Swift series, walked ahead of round 607) */
            char fields[160] = "";
            size_t fl = 0;
            int shown = 0;
            for (int i = 0; i < type->child_count && shown < 4; i++) {
                const AST *f = type->children[i];
                if (!f || f->type != AST_VAR_DECL) continue;
                for (int k = 0; k < f->child_count && shown < 4; k++) {
                    const AST *v = f->children[k];
                    if (!v || v->type != AST_VARIABLE || !v->token || !v->token->value ||
                        v->token->value[0] == '_' || strlen(v->token->value) > 30)
                        continue;
                    int w = snprintf(fields + fl, sizeof(fields) - fl, "%s%s: ...", shown ? ", " : "",
                                     v->token->value);
                    if (w < 0 || (size_t)w >= sizeof(fields) - fl) { shown = 4; break; }
                    fl += (size_t)w;
                    shown++;
                }
            }
            static PSCAL_THREAD_LOCAL char typeHint[320];
            snprintf(typeHint, sizeof(typeHint),
                     "'%.60s' is a type: make one with `new %.60s { %s }`; a method is called on a "
                     "value, `x.method(...)`.", ident, ident, fields[0] ? fields : "field: value");
            return typeHint;
        }
    }
    /* The checked SQL fns are prelude fns over engine builtins a build
     * without SQLite does not have (aetherStdlibPrelude leaves them out). */
    if (strncmp(ident, "try_sqlite_", 11) == 0 && getVmBuiltinID("aether_try_sqlite_exec") < 0) {
        return "SQLite support is not built into this compiler: rebuild aether with "
               "-DAETHER_ENABLE_SQLITE=ON (on Linux, install the libsqlite3 development package first).";
    }
    if ((hint = aetherCamelCaseHint(ident)) != NULL) {
        return hint;
    }
    if ((hint = aetherFlatTableHint(ident)) != NULL) {
        return hint;
    }
    /* `levels = array(...);` with no `let`, and a loop's `level` further on:
     * "did you mean 'level'?" named a name the assignment's line cannot see
     * (a model tester's PHP series, walked ahead of round 728). A misspelling
     * of a local in scope there is the bare-assign hint's own "did you mean". */
    if (aetherBareAssignHasNear(ident) == 0 && (hint = aetherBareAssignHint(ident)) != NULL) {
        return hint;
    }
    if ((hint = aetherCloseSpellingHint(ident)) != NULL) {
        return hint;
    }
    /* `total = 0;` with no `let` (a model tester's round 417, Python habits):
     * after a misspelling, which says more when there is one. */
    if ((hint = aetherBareAssignHint(ident)) != NULL) {
        return hint;
    }
    if ((hint = aetherFieldReadHint(ident)) != NULL) {
        return hint;
    }
    if ((hint = aetherUndeclaredMapHint(ident)) != NULL) {
        return hint;
    }
    /* A shorter guess at a declared or imported function (`label` for an
     * imported `labelScore`): the guides' MOD-001 rule, said at the error. */
    return aetherNearFunctionHint(ident, 0);
}
