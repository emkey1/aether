#!/usr/bin/env bash
set -euo pipefail

# Every file this run writes (program output, expected-output goldens,
# generated fixtures) goes in a private scratch directory that is removed on
# exit. With fixed names under /tmp, two runs on one machine (two agents, or a
# local run beside a remote one) overwrote each other's files and failed spuriously,
# and each run left a few hundred files behind. The paths below are written
# unquoted ($OUT/...), so the directory must not contain whitespace.
OUT="$(mktemp -d "${TMPDIR:-/tmp}/aether_tests.XXXXXX")"
trap 'rm -rf "$OUT"' EXIT
case "$OUT" in
    *[[:space:]]*)
        echo "scratch directory contains whitespace (check TMPDIR): $OUT" >&2
        exit 1
        ;;
esac

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# This runner ships inside the aether repo at tests/; the .aether fixtures sit
# beside it and the examples are one directory up. AETHER_BIN defaults to the
# standalone build (./build/aether); callers can override it, e.g. the umbrella
# points it at build/bin/aether over this same corpus.
TESTS_DIR="$SCRIPT_DIR"
EX_DIR="$(cd "$SCRIPT_DIR/../examples" && pwd)"
AETHER_BIN="${AETHER_BIN:-$SCRIPT_DIR/../build/aether}"
# Run from the showcase example dir so its cwd-relative "agent_payload.json"
# resolves; every other fixture uses an absolute $TESTS_DIR path.
cd "$EX_DIR/showcase"
SMOKE_FIXTURE="$TESTS_DIR/smoke.aether"
NEG_ARRAY_FIXTURE="$TESTS_DIR/negative_array_literal.aether"
STRING_PARSE_PASS_FIXTURE="$TESTS_DIR/string_parse_pass.aether"
COMPOUND_LINES_PASS_FIXTURE="$TESTS_DIR/compound_lines_pass.aether"
TOON_ALIAS_PASS_FIXTURE="$TESTS_DIR/toon_alias_pass.aether"
ALIAS_STRING_LITERAL_PASS_FIXTURE="$TESTS_DIR/alias_string_literal_pass.aether"
CONTRACT_PASS_FIXTURE="$TESTS_DIR/contracts_pass.aether"
CONTRACT_LAYOUT_PASS_FIXTURE="$TESTS_DIR/contract_layout_pass.aether"
CONTRACT_STRING_LEN_PASS_FIXTURE="$TESTS_DIR/contract_string_len_pass.aether"
CONTRACT_COMMENT_PASS_FIXTURE="$TESTS_DIR/contract_annotation_comment_pass.aether"
COST_PASS_FIXTURE="$TESTS_DIR/cost_annotation_pass.aether"
COST_ZERO_FAIL_FIXTURE="$TESTS_DIR/cost_annotation_zero_fail.aether"
COST_UNIT_FAIL_FIXTURE="$TESTS_DIR/cost_annotation_unit_fail.aether"
COST_DETACHED_FAIL_FIXTURE="$TESTS_DIR/cost_annotation_detached_fail.aether"
COST_DUPLICATE_FAIL_FIXTURE="$TESTS_DIR/cost_annotation_duplicate_fail.aether"
CONTRACT_PRE_EMPTY_FAIL_FIXTURE="$TESTS_DIR/contract_annotation_pre_empty_fail.aether"
CONTRACT_POST_DETACHED_FAIL_FIXTURE="$TESTS_DIR/contract_annotation_post_detached_fail.aether"
CONTRACT_PURE_TRAILING_FAIL_FIXTURE="$TESTS_DIR/contract_annotation_pure_trailing_fail.aether"
CONTRACT_FAIL_PRE_FIXTURE="$TESTS_DIR/contracts_fail_pre.aether"
CONTRACT_FAIL_POST_FIXTURE="$TESTS_DIR/contracts_fail_post.aether"
CONTRACT_COLLECTION_RESULT_FAIL_FIXTURE="$TESTS_DIR/contract_collection_result_fail.aether"
CONTRACT_COLLECTION_LENGTH_PASS_FIXTURE="$TESTS_DIR/contract_collection_length_pass.aether"
EFFECTS_FAIL_FIXTURE="$TESTS_DIR/effects_fail_outside_fx.aether"
FX_CROSS_LINE_CALL_FAIL_FIXTURE="$TESTS_DIR/fx_cross_line_call_fail.aether"
FX_BRACE_NEXT_LINE_PASS_FIXTURE="$TESTS_DIR/fx_brace_next_line_pass.aether"
PRINT_ALIAS_PASS_FIXTURE="$TESTS_DIR/print_alias_pass.aether"
PRINT_ALIAS_FAIL_FIXTURE="$TESTS_DIR/print_alias_fail_outside_fx.aether"
TASK_HELPERS_PASS_FIXTURE="$TESTS_DIR/task_helpers_pass.aether"
TASK_ALIAS_FAIL_FIXTURE="$TESTS_DIR/task_alias_fail_outside_fx.aether"
SLEEP_ALIAS_PASS_FIXTURE="$TESTS_DIR/sleep_alias_pass.aether"
SLEEP_ALIAS_FAIL_FIXTURE="$TESTS_DIR/sleep_alias_fail_outside_fx.aether"
HAS_BUILTIN_ALIAS_PASS_FIXTURE="$TESTS_DIR/has_builtin_alias_pass.aether"
BUILTIN_QUERY_PASS_FIXTURE="$TESTS_DIR/builtin_query_pass.aether"
AI_HELPERS_PASS_FIXTURE="$TESTS_DIR/ai_helpers_pass.aether"
AI_ALIAS_FAIL_FIXTURE="$TESTS_DIR/ai_alias_fail_outside_fx.aether"
RUNTIME_LINE_MAPPING_FAIL_FIXTURE="$TESTS_DIR/runtime_line_mapping_fail.aether"
INFERRED_BINDINGS_PASS_FIXTURE="$TESTS_DIR/inferred_bindings_pass.aether"
INFERRED_CONST_PASS_FIXTURE="$TESTS_DIR/inferred_const_pass.aether"
INFERRED_LET_UNKNOWN_FAIL_FIXTURE="$TESTS_DIR/inferred_let_unknown_fail.aether"
SCOPED_BINDINGS_PASS_FIXTURE="$TESTS_DIR/scoped_bindings_pass.aether"
SCOPED_BINDINGS_FAIL_FIXTURE="$TESTS_DIR/scoped_bindings_fail.aether"
DIAGNOSTIC_LINE_MAPPING_FAIL_FIXTURE="$TESTS_DIR/diagnostic_line_mapping_fail.aether"
FUNCTION_INFERENCE_SUPPORT_FIXTURE="$TESTS_DIR/function_inference_support"
FUNCTION_RETURN_INFERENCE_PASS_FIXTURE="$TESTS_DIR/function_return_inference_pass.aether"
FUNCTION_MISSING_RETURN_TYPE_FAIL_FIXTURE="$TESTS_DIR/function_missing_return_type_fail.aether"
FUNCTION_FORWARD_DECL_PASS_FIXTURE="$TESTS_DIR/function_forward_decl_pass.aether"
FUNCTION_MISSING_VALUE_RETURN_FAIL_FIXTURE="$TESTS_DIR/function_missing_value_return_fail.aether"
FUNCTION_EMPTY_RETURN_FAIL_FIXTURE="$TESTS_DIR/function_empty_return_fail.aether"
UNKNOWN_TYPE_ANNOTATION_JSON_FAIL_FIXTURE="$TESTS_DIR/unknown_type_annotation_json_fail.aether"
UNKNOWN_TYPE_ANNOTATION_FAIL_FIXTURE="$TESTS_DIR/unknown_type_annotation_fail.aether"
UNKNOWN_MODULE_TYPE_FAIL_FIXTURE="$TESTS_DIR/unknown_module_type_fail.aether"
MODULE_EFFECTS_FAIL_FIXTURE="$TESTS_DIR/module_effects_fail.aether"
MODULE_EFFECTS_PASS_FIXTURE="$TESTS_DIR/module_effects_pass.aether"
MODULE_ARR_PARAM_FAIL_FIXTURE="$TESTS_DIR/module_arr_param_fail.aether"
FIELD_UNKNOWN_CODED_FAIL_FIXTURE="$TESTS_DIR/field_unknown_coded_fail.aether"
UNKNOWN_TYPE_NAME_FAIL_FIXTURE="$TESTS_DIR/unknown_type_name_fail.aether"
UNKNOWN_TYPE_SCALAR_FAIL_FIXTURE="$TESTS_DIR/unknown_type_scalar_fail.aether"
LOOP_FOREACH_PASS_FIXTURE="$TESTS_DIR/loop_foreach_pass.aether"
CACHE_ROUNDTRIP_PASS_FIXTURE="$TESTS_DIR/cache_roundtrip_pass.aether"
LOOP_FOREACH_SCALAR_FAIL_FIXTURE="$TESTS_DIR/loop_foreach_scalar_fail.aether"
LOOP_STEP_PASS_FIXTURE="$TESTS_DIR/loop_step_pass.aether"
LOOP_NESTED_CONTINUE_PASS_FIXTURE="$TESTS_DIR/loop_nested_continue_pass.aether"
ARRAY_EMPTY_INDEX_FAIL_FIXTURE="$TESTS_DIR/array_empty_index_fail.aether"
DANGLING_OPERAND_FAIL_FIXTURE="$TESTS_DIR/dangling_operand_fail.aether"
PARAM_LIST_SINGLE_ERROR_FAIL_FIXTURE="$TESTS_DIR/param_list_single_error_fail.aether"
EXIT_IN_HELPER_STATUS_PASS_FIXTURE="$TESTS_DIR/exit_in_helper_status_pass.aether"
MAIN_RETURNS_INT_STATUS_PASS_FIXTURE="$TESTS_DIR/main_returns_int_status_pass.aether"
USER_FN_NAMED_EXIT_PASS_FIXTURE="$TESTS_DIR/user_fn_named_exit_pass.aether"
EXIT_NO_ARG_PASS_FIXTURE="$TESTS_DIR/exit_no_arg_pass.aether"
LOOP_STEP_ZERO_FAIL_FIXTURE="$TESTS_DIR/loop_step_zero_fail.aether"
WORD_OPERATORS_PASS_FIXTURE="$TESTS_DIR/word_operators_pass.aether"
ARRAY_EQUALITY_PASS_FIXTURE="$TESTS_DIR/array_equality_pass.aether"
IDENTIFIER_FOREIGN_KEYWORDS_PASS_FIXTURE="$TESTS_DIR/identifier_foreign_keywords_pass.aether"
FOREIGN_KEYWORD_RETURN_FAIL_FIXTURE="$TESTS_DIR/foreign_keyword_return_fail.aether"
FOREIGN_KEYWORD_MATCH_FAIL_FIXTURE="$TESTS_DIR/foreign_keyword_match_fail.aether"
TOON_DOTTED_PATH_PASS_FIXTURE="$TESTS_DIR/toon_dotted_path_pass.aether"
TYPE_ALIAS_STRING_FLOAT_PASS_FIXTURE="$TESTS_DIR/type_alias_string_float_pass.aether"
OBJECT_INFERENCE_PASS_FIXTURE="$TESTS_DIR/object_inference_pass.aether"
OBJECT_DEFAULT_INIT_PASS_FIXTURE="$TESTS_DIR/object_default_init_pass.aether"
TYPE_FUNCTION_NAME_COLLISION_PASS_FIXTURE="$TESTS_DIR/type_function_name_collision_pass.aether"
STRING_LEN_INFERENCE_PASS_FIXTURE="$TESTS_DIR/string_len_inference_pass.aether"
LEN_PROPERTY_PASS_FIXTURE="$TESTS_DIR/len_property_pass.aether"
NUMERIC_EXPR_INFERENCE_PASS_FIXTURE="$TESTS_DIR/numeric_expr_inference_pass.aether"
REAL_ASSIGNMENT_FROM_MIXED_NUMERIC_EXPR_PASS_FIXTURE="$TESTS_DIR/real_assignment_from_mixed_numeric_expr_pass.aether"
INLINE_OBJECT_METHOD_INFERENCE_PASS_FIXTURE="$TESTS_DIR/inline_object_method_inference_pass.aether"
INLINE_OBJECT_METHOD_INFERENCE_COMMENT_PASS_FIXTURE="$TESTS_DIR/inline_object_method_inference_comment_pass.aether"
TUPLE_DESTRUCTURE_PASS_FIXTURE="$TESTS_DIR/tuple_destructure_pass.aether"
TUPLE_DESTRUCTURE_FORWARD_PASS_FIXTURE="$TESTS_DIR/tuple_destructure_forward_pass.aether"
TUPLE_ARRAY_ITEM_PASS_FIXTURE="$TESTS_DIR/tuple_array_item_pass.aether"
TUPLE_POST_PASS_FIXTURE="$TESTS_DIR/tuple_post_pass.aether"
ARRAY_APPEND_PASS_FIXTURE="$TESTS_DIR/dynamic_array_append_pass.aether"
ARRAY_FIELD_INDEX_PASS_FIXTURE="$TESTS_DIR/array_field_index_pass.aether"
WIDE_RECORD_ARRAY_FIELD_PASS_FIXTURE="$TESTS_DIR/wide_record_array_field_pass.aether"
ARRAY_LITERAL_AFTER_LOOP_PASS_FIXTURE="$TESTS_DIR/array_literal_after_loop_pass.aether"
CONTINUE_LOOP_VAR_REUSE_PASS_FIXTURE="$TESTS_DIR/continue_loop_var_reuse_pass.aether"
EXTENSION_CALL_ALIAS_PASS_FIXTURE="$TESTS_DIR/extension_call_alias_pass.aether"
EXTENSION_METHOD_DOT_CALL_PASS_FIXTURE="$TESTS_DIR/extension_method_dot_call_pass.aether"
TUPLE_CHAINED_INDEX_FAIL_FIXTURE="$TESTS_DIR/tuple_index_chained_call_unsupported_fail.aether"
TUPLE_BAD_DESTRUCTURE_FAIL_FIXTURE="$TESTS_DIR/tuple_let_destructure_unsupported_fail.aether"
TUPLE_POST_INVALID_RESULT_FAIL_FIXTURE="$TESTS_DIR/tuple_post_invalid_result_fail.aether"
TUPLE_INDEX_ACCESS_PASS_FIXTURE="$TESTS_DIR/tuple_index_access_pass.aether"
TUPLE_INDEX_OUT_OF_RANGE_FAIL_FIXTURE="$TESTS_DIR/tuple_index_out_of_range_fail.aether"
PURE_PASS_FIXTURE="$TESTS_DIR/pure_pass.aether"
PURE_FAIL_EFFECTFUL_FIXTURE="$TESTS_DIR/pure_fail_effectful.aether"
PURE_FAIL_NON_PURE_CALL_FIXTURE="$TESTS_DIR/pure_fail_non_pure_call.aether"
PURE_CONTAINS_FX_FAIL_FIXTURE="$TESTS_DIR/pure_contains_fx_fail.aether"
IMPORT_MISSING_FAIL_FIXTURE="$TESTS_DIR/import_missing_fail.aether"
PAR_PASS_FIXTURE="$TESTS_DIR/par_pass.aether"
PAR_FAIL_NON_CALL_FIXTURE="$TESTS_DIR/par_fail_non_call.aether"
PAR_SHARED_RECORD_FAIL_FIXTURE="$TESTS_DIR/par_shared_record_fail.aether"
PAR_SHARED_TUPLE_CALL_PASS_FIXTURE="$TESTS_DIR/par_shared_tuple_call_pass.aether"
PAR_FORWARD_TARGET_PASS_FIXTURE="$TESTS_DIR/par_forward_target_pass.aether"
PAR_FORWARD_TARGET_MIXED_PASS_FIXTURE="$TESTS_DIR/par_forward_target_mixed_pass.aether"
PAR_FORWARD_TARGET_NESTED_PASS_FIXTURE="$TESTS_DIR/par_forward_target_nested_pass.aether"
PAR_FORWARD_TARGET_ARGS_PASS_FIXTURE="$TESTS_DIR/par_forward_target_args_pass.aether"
PAR_STDOUT_LINES_PASS_FIXTURE="$TESTS_DIR/par_stdout_lines_pass.aether"
SOCKET_ECHO_PASS_FIXTURE="$TESTS_DIR/socket_echo_pass.aether"
SOCKET_FX_FAIL_FIXTURE="$TESTS_DIR/socket_fx_fail.aether"
SOCKET_PURE_FAIL_FIXTURE="$TESTS_DIR/socket_pure_fail.aether"
SOCKET_EFFECTS_PASS_FIXTURE="$TESTS_DIR/socket_effects_pass.aether"
THREAD_RAW_FX_FAIL_FIXTURE="$TESTS_DIR/thread_raw_fx_fail.aether"
THREAD_POOL_DENY_PASS_FIXTURE="$TESTS_DIR/thread_pool_deny_pass.aether"
TASK_DENY_PASS_FIXTURE="$TESTS_DIR/task_deny_pass.aether"
METHOD_UNDEFINED_FAIL_FIXTURE="$TESTS_DIR/method_undefined_fail.aether"
UNKNOWN_CONSTRUCT_FAIL_FIXTURE="$TESTS_DIR/unknown_construct_fail.aether"
UNCLOSED_BLOCK_FAIL_FIXTURE="$TESTS_DIR/unclosed_block_fail.aether"
UNCLOSED_CALL_FAIL_FIXTURE="$TESTS_DIR/unclosed_call_fail.aether"
FIXED_SIZE_ARRAY_FAIL_FIXTURE="$TESTS_DIR/fixed_size_array_fail.aether"
WRITE_FORMAT_COLON_FAIL_FIXTURE="$TESTS_DIR/write_format_colon_fail.aether"
TUPLE_RECURSION_PASS_FIXTURE="$TESTS_DIR/tuple_recursion_pass.aether"
TUPLE_INDIRECT_RECURSION_PASS_FIXTURE="$TESTS_DIR/tuple_indirect_recursion_pass.aether"
TUPLE_MULTILINE_SIGNATURE_PASS_FIXTURE="$TESTS_DIR/tuple_multiline_signature_pass.aether"
RECURSION_PASS_FIXTURE="$TESTS_DIR/recursion_pass.aether"
RET_RECURSION_PASS_FIXTURE="$TESTS_DIR/ret_recursion_pass.aether"
RET_INT_DIVISION_PASS_FIXTURE="$TESTS_DIR/ret_int_division_pass.aether"
FOR_RANGE_PASS_FIXTURE="$TESTS_DIR/for_range_pass.aether"
LOOP_FORMS_PASS_FIXTURE="$TESTS_DIR/loop_forms_pass.aether"
ARRAY_RETURN_PASS_FIXTURE="$TESTS_DIR/array_return_pass.aether"
INLINE_IF_EXPR_PASS_FIXTURE="$TESTS_DIR/inline_if_expr_pass.aether"
INLINE_IF_CALL_ARGS_PASS_FIXTURE="$TESTS_DIR/inline_if_call_args_pass.aether"
MULTILINE_INLINE_IF_DECL_PASS_FIXTURE="$TESTS_DIR/multiline_inline_if_decl_pass.aether"
RETURN_OBJECT_INIT_PASS_FIXTURE="$TESTS_DIR/return_object_init_pass.aether"
STRING_EQ_ALIAS_PASS_FIXTURE="$TESTS_DIR/string_eq_alias_pass.aether"
MODULE_IMPORT_PASS_FIXTURE="$TESTS_DIR/module_import_pass.aether"
MODULE_PURE_EXPORT_DIRECT_PASS_FIXTURE="$TESTS_DIR/module_pure_export_direct_pass.aether"
MODULE_SUPPORT_FIXTURE="$TESTS_DIR/module_math"
MODULE_OWN_UNKNOWN_FAIL_FIXTURE="$TESTS_DIR/module_own_unknown_fail.aether"
MODULE_CONST_SUPPORT_FIXTURE="$TESTS_DIR/module_consts"
MODULE_CONST_IMPORT_PASS_FIXTURE="$TESTS_DIR/module_const_import_pass.aether"
MODULE_SHAPES_SUPPORT_FIXTURE="$TESTS_DIR/module_shapes"
MODULE_TYPE_FIELD_ACCESS_PASS_FIXTURE="$TESTS_DIR/module_type_field_access_pass.aether"
MODULE_TYPE_GLOBAL_LET_PASS_FIXTURE="$TESTS_DIR/module_type_global_let_pass.aether"
GLOBAL_LET_SOURCE_ORDER_PASS_FIXTURE="$TESTS_DIR/global_let_source_order_pass.aether"
MODULE_CALC_SUPPORT_FIXTURE="$TESTS_DIR/module_calc"
MODULE_INTRAMODULE_CALL_PASS_FIXTURE="$TESTS_DIR/module_intramodule_call_pass.aether"
MODULE_SELF_QUALIFIED_CALL_PASS_FIXTURE="$TESTS_DIR/module_self_qualified_call_pass.aether"
MODULE_VOID_PARAM_SUPPORT_FIXTURE="$TESTS_DIR/module_void_param"
MODULE_TYPE_PARAM_VOID_BARE_CALL_PASS_FIXTURE="$TESTS_DIR/module_type_param_void_bare_call_pass.aether"
MODULE_HELPER_COLLISION_A_SUPPORT_FIXTURE="$TESTS_DIR/module_helper_collision_a"
MODULE_HELPER_COLLISION_B_SUPPORT_FIXTURE="$TESTS_DIR/module_helper_collision_b"
MODULE_PRIVATE_HELPER_COLLISION_PASS_FIXTURE="$TESTS_DIR/module_private_helper_collision_pass.aether"
MODULE_LIB_WITH_MAIN_SUPPORT_FIXTURE="$TESTS_DIR/module_lib_with_main"
MODULE_IMPORTED_MAIN_NOT_ENTRY_POINT_PASS_FIXTURE="$TESTS_DIR/module_imported_main_not_entry_point_pass.aether"
MODULE_IMPORTED_MAIN_CONSUMER_PROLOGUE_PASS_FIXTURE="$TESTS_DIR/module_imported_main_consumer_prologue_pass.aether"
IF_LEADING_PAREN_SUBEXPR_PASS_FIXTURE="$TESTS_DIR/if_leading_paren_subexpr_pass.aether"
TOON_BLOCK_PASS_FIXTURE="$TESTS_DIR/toon_block_pass.aether"
TYPE_BLOCK_PASS_FIXTURE="$TESTS_DIR/type_block_pass.aether"
TYPE_FIELD_COMMA_FAIL_FIXTURE="$TESTS_DIR/type_field_comma_fail.aether"
RESERVED_FIELD_NAME_FAIL_FIXTURE="$TESTS_DIR/reserved_field_name_fail.aether"
RESERVED_METHOD_NAME_FAIL_FIXTURE="$TESTS_DIR/reserved_method_name_fail.aether"
RESERVED_NEW_METHOD_FAIL_FIXTURE="$TESTS_DIR/reserved_new_method_fail.aether"
TYPE_INIT_PASS_FIXTURE="$TESTS_DIR/type_init_pass.aether"
TYPE_INIT_PAREN_PASS_FIXTURE="$TESTS_DIR/type_init_paren_pass.aether"
TYPE_FIELD_DEFAULT_PASS_FIXTURE="$TESTS_DIR/type_field_default_pass.aether"
TYPE_FIELD_DEFAULT_NONCONST_FAIL_FIXTURE="$TESTS_DIR/type_field_default_nonconst_fail.aether"
TYPE_FIELD_DEFAULT_TYPE_MISMATCH_FAIL_FIXTURE="$TESTS_DIR/type_field_default_type_mismatch_fail.aether"
TYPE_METHOD_CONTRACTS_PASS_FIXTURE="$TESTS_DIR/type_method_contracts_pass.aether"
SELF_ALIAS_PASS_FIXTURE="$TESTS_DIR/self_alias_pass.aether"
SELF_MUTATION_PASS_FIXTURE="$TESTS_DIR/self_mutation_pass.aether"
METHOD_FIELD_INFERENCE_PASS_FIXTURE="$TESTS_DIR/method_field_inference_pass.aether"
INFERRED_OBJECT_MUTATION_PASS_FIXTURE="$TESTS_DIR/inferred_object_mutation_pass.aether"
ARRAY_RECORD_LITERAL_PASS_FIXTURE="$TESTS_DIR/array_record_literal_pass.aether"
SELF_CONDITION_METHOD_PASS_FIXTURE="$TESTS_DIR/self_condition_method_pass.aether"
LOOP_RANGE_BOOL_BOUND_FAIL_FIXTURE="$TESTS_DIR/loop_range_bool_bound_fail.aether"
TEXT_FIELD_METHOD_PARAM_PASS_FIXTURE="$TESTS_DIR/text_field_method_param_pass.aether"
TOON_JSON_HELPERS_PASS_FIXTURE="$TESTS_DIR/toon_json_helpers_pass.aether"
TOON_HANDLE_HELPERS_PASS_FIXTURE="$TESTS_DIR/toon_handle_helpers_pass.aether"
TOON_HANDLE_NIL_COMPARE_PASS_FIXTURE="$TESTS_DIR/toon_handle_nil_compare_pass.aether"
TOON_VARIABLE_PARSE_PASS_FIXTURE="$TESTS_DIR/toon_variable_parse_pass.aether"
HAS_TOON_ALIAS_PASS_FIXTURE="$TESTS_DIR/has_toon_alias_pass.aether"
TOON_HANDLE_ARITH_FAIL_FIXTURE="$TESTS_DIR/toon_handle_arithmetic_fail.aether"
TOON_HANDLE_CROSS_ASSIGN_FAIL_FIXTURE="$TESTS_DIR/toon_handle_cross_assign_fail.aether"
TOON_HANDLE_KIND_DOC_AS_NODE_FAIL_FIXTURE="$TESTS_DIR/toon_handle_kind_fail_doc_as_node.aether"
TOON_HANDLE_KIND_NODE_AS_DOC_FAIL_FIXTURE="$TESTS_DIR/toon_handle_kind_fail_node_as_doc.aether"
TOON_HANDLE_DECL_FAIL_DOC_TYPE_FIXTURE="$TESTS_DIR/toon_handle_decl_fail_doc_type.aether"
TOON_HANDLE_DECL_FAIL_NODE_TYPE_FIXTURE="$TESTS_DIR/toon_handle_decl_fail_node_type.aether"
TOON_HANDLE_REASSIGN_FAIL_FIXTURE="$TESTS_DIR/toon_handle_reassign_fail.aether"
TOON_SCALAR_DECL_FAIL_TEXT_TYPE_FIXTURE="$TESTS_DIR/toon_scalar_decl_fail_text_type.aether"
TOON_SCALAR_REASSIGN_FAIL_FIXTURE="$TESTS_DIR/toon_scalar_reassign_fail.aether"
TOON_SCALAR_CROSS_ASSIGN_FAIL_FIXTURE="$TESTS_DIR/toon_scalar_cross_assign_fail.aether"
TOON_KEY_ARG_TYPE_FAIL_FIXTURE="$TESTS_DIR/toon_key_arg_type_fail.aether"
TOON_OBJECT_KEY_ARG_TYPE_FAIL_FIXTURE="$TESTS_DIR/toon_object_key_arg_type_fail.aether"
TOON_INDEX_ARG_TYPE_FAIL_FIXTURE="$TESTS_DIR/toon_index_arg_type_fail.aether"
TOON_PARSE_ARG_TYPE_FAIL_FIXTURE="$TESTS_DIR/toon_parse_arg_type_fail.aether"
TOON_PARSE_FILE_ARG_TYPE_FAIL_FIXTURE="$TESTS_DIR/toon_parse_file_arg_type_fail.aether"
TOON_SHAPE_SCALAR_DECL_FAIL_FIXTURE="$TESTS_DIR/toon_shape_scalar_decl_fail.aether"
TOON_REAL_DECL_FAIL_FIXTURE="$TESTS_DIR/toon_real_decl_fail.aether"
TOON_TYPE_DECL_FAIL_FIXTURE="$TESTS_DIR/toon_type_decl_fail.aether"
TOON_PRESENCE_DECL_FAIL_FIXTURE="$TESTS_DIR/toon_presence_decl_fail.aether"
TOON_DEFAULTS_DECL_FAIL_FIXTURE="$TESTS_DIR/toon_defaults_decl_fail.aether"
TOON_COMMENT_ARITH_PASS_FIXTURE="$TESTS_DIR/toon_comment_arithmetic_pass.aether"
TOON_NESTED_HELPERS_PASS_FIXTURE="$TESTS_DIR/toon_nested_helpers_pass.aether"
TOON_SINGLE_CHAR_KEY_PASS_FIXTURE="$TESTS_DIR/toon_single_char_key_pass.aether"
TOON_OBJECT_ROOT_ITER_FAIL_FIXTURE="$TESTS_DIR/toon_object_root_iteration_fail.aether"
MSTREAM_HANDLE_PASS_FIXTURE="$TESTS_DIR/mstream_handle_pass.aether"
MSTREAM_DECL_INT_FAIL_FIXTURE="$TESTS_DIR/mstream_decl_int_fail.aether"
MSTREAM_HANDLE_ARITH_FAIL_FIXTURE="$TESTS_DIR/mstream_handle_arithmetic_fail.aether"
MSTREAM_CROSS_KIND_FAIL_FIXTURE="$TESTS_DIR/mstream_cross_kind_fail.aether"
SWAP_SHADOW_BUILTIN_PASS_FIXTURE="$TESTS_DIR/swap_shadow_builtin_pass.aether"
SWAP_BUILTIN_UNSHADOWED_FAIL_FIXTURE="$TESTS_DIR/swap_builtin_unshadowed_fail.aether"
HTTP_SESSION_FX_FAIL_FIXTURE="$TESTS_DIR/http_session_fx_fail.aether"
HTTP_MSTREAM_COMPILE_PASS_FIXTURE="$TESTS_DIR/http_mstream_compile_pass.aether"
LEGACY_METHOD_CALL_SHADOW_PASS_FIXTURE="$TESTS_DIR/legacy_method_call_shadow_pass.aether"
LEGACY_METHOD_CALL_UNDEFINED_FAIL_FIXTURE="$TESTS_DIR/legacy_method_call_undefined_fail.aether"
SHOWCASE_EXAMPLE="$EX_DIR/showcase/agent_report"

if [ ! -x "$AETHER_BIN" ]; then
    echo "missing aether binary: $AETHER_BIN" >&2
    exit 1
fi

# A few fixtures exercise the OpenAI ext-builtin, which depends on curl and is
# absent from minimal standalone builds (pscal-core ships SDL/curl/sqlite OFF by
# default). Detect it once via the inventory dump and skip those fixtures when it
# is not compiled in, the same way the showcase tolerates a missing yyjson. The
# umbrella build links OpenAI in, so it still runs the full set over this corpus.
HAS_OPENAI=0
if "$AETHER_BIN" --dump-ext-builtins 2>/dev/null | grep -i 'OpenAIChatCompletions' > /dev/null; then
    HAS_OPENAI=1
else
    echo "[skip] OpenAI ext-builtin not present in this binary; AI fixtures skipped" >&2
fi

for fixture in \
    "$SMOKE_FIXTURE" \
    "$COMPOUND_LINES_PASS_FIXTURE" \
    "$CONTRACT_PASS_FIXTURE" \
    "$CONTRACT_LAYOUT_PASS_FIXTURE" \
    "$CONTRACT_STRING_LEN_PASS_FIXTURE" \
    "$CONTRACT_COMMENT_PASS_FIXTURE" \
    "$COST_PASS_FIXTURE" \
    "$COST_ZERO_FAIL_FIXTURE" \
    "$COST_UNIT_FAIL_FIXTURE" \
    "$COST_DETACHED_FAIL_FIXTURE" \
    "$COST_DUPLICATE_FAIL_FIXTURE" \
    "$CONTRACT_PRE_EMPTY_FAIL_FIXTURE" \
    "$CONTRACT_POST_DETACHED_FAIL_FIXTURE" \
    "$CONTRACT_PURE_TRAILING_FAIL_FIXTURE" \
    "$CONTRACT_FAIL_PRE_FIXTURE" \
    "$CONTRACT_FAIL_POST_FIXTURE" \
    "$CONTRACT_COLLECTION_RESULT_FAIL_FIXTURE" \
    "$CONTRACT_COLLECTION_LENGTH_PASS_FIXTURE" \
    "$EFFECTS_FAIL_FIXTURE" \
    "$PRINT_ALIAS_PASS_FIXTURE" \
    "$PRINT_ALIAS_FAIL_FIXTURE" \
    "$TASK_HELPERS_PASS_FIXTURE" \
    "$TASK_ALIAS_FAIL_FIXTURE" \
    "$HAS_BUILTIN_ALIAS_PASS_FIXTURE" \
    "$AI_HELPERS_PASS_FIXTURE" \
    "$AI_ALIAS_FAIL_FIXTURE" \
    "$RUNTIME_LINE_MAPPING_FAIL_FIXTURE" \
    "$INFERRED_BINDINGS_PASS_FIXTURE" \
    "$INFERRED_CONST_PASS_FIXTURE" \
    "$INFERRED_LET_UNKNOWN_FAIL_FIXTURE" \
    "$SCOPED_BINDINGS_PASS_FIXTURE" \
    "$SCOPED_BINDINGS_FAIL_FIXTURE" \
    "$DIAGNOSTIC_LINE_MAPPING_FAIL_FIXTURE" \
    "$FUNCTION_INFERENCE_SUPPORT_FIXTURE" \
    "$FUNCTION_RETURN_INFERENCE_PASS_FIXTURE" \
    "$FUNCTION_MISSING_RETURN_TYPE_FAIL_FIXTURE" \
    "$FUNCTION_FORWARD_DECL_PASS_FIXTURE" \
    "$FUNCTION_MISSING_VALUE_RETURN_FAIL_FIXTURE" \
    "$FUNCTION_EMPTY_RETURN_FAIL_FIXTURE" \
    "$UNKNOWN_TYPE_ANNOTATION_JSON_FAIL_FIXTURE" \
    "$UNKNOWN_TYPE_ANNOTATION_FAIL_FIXTURE" \
    "$UNKNOWN_MODULE_TYPE_FAIL_FIXTURE" \
    "$MODULE_EFFECTS_FAIL_FIXTURE" \
    "$MODULE_EFFECTS_PASS_FIXTURE" \
    "$MODULE_ARR_PARAM_FAIL_FIXTURE" \
    "$FIELD_UNKNOWN_CODED_FAIL_FIXTURE" \
    "$UNKNOWN_TYPE_NAME_FAIL_FIXTURE" \
    "$UNKNOWN_TYPE_SCALAR_FAIL_FIXTURE" \
    "$TYPE_ALIAS_STRING_FLOAT_PASS_FIXTURE" \
    "$LOOP_FOREACH_PASS_FIXTURE" \
    "$CACHE_ROUNDTRIP_PASS_FIXTURE" \
    "$LOOP_FOREACH_SCALAR_FAIL_FIXTURE" \
    "$LOOP_STEP_PASS_FIXTURE" \
    "$LOOP_NESTED_CONTINUE_PASS_FIXTURE" \
    "$ARRAY_EMPTY_INDEX_FAIL_FIXTURE" \
    "$DANGLING_OPERAND_FAIL_FIXTURE" \
    "$PARAM_LIST_SINGLE_ERROR_FAIL_FIXTURE" \
    "$EXIT_IN_HELPER_STATUS_PASS_FIXTURE" \
    "$MAIN_RETURNS_INT_STATUS_PASS_FIXTURE" \
    "$USER_FN_NAMED_EXIT_PASS_FIXTURE" \
    "$EXIT_NO_ARG_PASS_FIXTURE" \
    "$LOOP_STEP_ZERO_FAIL_FIXTURE" \
    "$WORD_OPERATORS_PASS_FIXTURE" \
    "$ARRAY_EQUALITY_PASS_FIXTURE" \
    "$IDENTIFIER_FOREIGN_KEYWORDS_PASS_FIXTURE" \
    "$FOREIGN_KEYWORD_RETURN_FAIL_FIXTURE" \
    "$FOREIGN_KEYWORD_MATCH_FAIL_FIXTURE" \
    "$TOON_DOTTED_PATH_PASS_FIXTURE" \
    "$OBJECT_INFERENCE_PASS_FIXTURE" \
    "$OBJECT_DEFAULT_INIT_PASS_FIXTURE" \
    "$TYPE_FUNCTION_NAME_COLLISION_PASS_FIXTURE" \
    "$STRING_LEN_INFERENCE_PASS_FIXTURE" \
    "$LEN_PROPERTY_PASS_FIXTURE" \
    "$NUMERIC_EXPR_INFERENCE_PASS_FIXTURE" \
    "$REAL_ASSIGNMENT_FROM_MIXED_NUMERIC_EXPR_PASS_FIXTURE" \
    "$INLINE_OBJECT_METHOD_INFERENCE_PASS_FIXTURE" \
    "$INLINE_OBJECT_METHOD_INFERENCE_COMMENT_PASS_FIXTURE" \
    "$TUPLE_DESTRUCTURE_PASS_FIXTURE" \
    "$TUPLE_DESTRUCTURE_FORWARD_PASS_FIXTURE" \
    "$TUPLE_ARRAY_ITEM_PASS_FIXTURE" \
    "$TUPLE_POST_PASS_FIXTURE" \
    "$ARRAY_APPEND_PASS_FIXTURE" \
    "$ARRAY_LITERAL_AFTER_LOOP_PASS_FIXTURE" \
    "$GLOBAL_LET_SOURCE_ORDER_PASS_FIXTURE" \
    "$CONTINUE_LOOP_VAR_REUSE_PASS_FIXTURE" \
    "$EXTENSION_CALL_ALIAS_PASS_FIXTURE" \
    "$EXTENSION_METHOD_DOT_CALL_PASS_FIXTURE" \
    "$TUPLE_CHAINED_INDEX_FAIL_FIXTURE" \
    "$TUPLE_BAD_DESTRUCTURE_FAIL_FIXTURE" \
    "$TUPLE_INDEX_ACCESS_PASS_FIXTURE" \
    "$TUPLE_INDEX_OUT_OF_RANGE_FAIL_FIXTURE" \
    "$PURE_PASS_FIXTURE" \
    "$PURE_FAIL_EFFECTFUL_FIXTURE" \
    "$PURE_FAIL_NON_PURE_CALL_FIXTURE" \
    "$IMPORT_MISSING_FAIL_FIXTURE" \
    "$PAR_PASS_FIXTURE" \
    "$PAR_FAIL_NON_CALL_FIXTURE" \
    "$PAR_SHARED_RECORD_FAIL_FIXTURE" \
    "$PAR_SHARED_TUPLE_CALL_PASS_FIXTURE" \
    "$PAR_FORWARD_TARGET_PASS_FIXTURE" \
    "$PAR_FORWARD_TARGET_MIXED_PASS_FIXTURE" \
    "$PAR_FORWARD_TARGET_NESTED_PASS_FIXTURE" \
    "$PAR_FORWARD_TARGET_ARGS_PASS_FIXTURE" \
    "$PAR_STDOUT_LINES_PASS_FIXTURE" \
    "$METHOD_UNDEFINED_FAIL_FIXTURE" \
    "$UNKNOWN_CONSTRUCT_FAIL_FIXTURE" \
    "$UNCLOSED_BLOCK_FAIL_FIXTURE" \
    "$UNCLOSED_CALL_FAIL_FIXTURE" \
    "$FIXED_SIZE_ARRAY_FAIL_FIXTURE" \
    "$WRITE_FORMAT_COLON_FAIL_FIXTURE" \
    "$TUPLE_RECURSION_PASS_FIXTURE" \
    "$TUPLE_INDIRECT_RECURSION_PASS_FIXTURE" \
    "$TUPLE_MULTILINE_SIGNATURE_PASS_FIXTURE" \
    "$RECURSION_PASS_FIXTURE" \
    "$RET_RECURSION_PASS_FIXTURE" \
    "$FOR_RANGE_PASS_FIXTURE" \
    "$LOOP_FORMS_PASS_FIXTURE" \
    "$ARRAY_RETURN_PASS_FIXTURE" \
    "$INLINE_IF_EXPR_PASS_FIXTURE" \
    "$INLINE_IF_CALL_ARGS_PASS_FIXTURE" \
    "$MULTILINE_INLINE_IF_DECL_PASS_FIXTURE" \
    "$RETURN_OBJECT_INIT_PASS_FIXTURE" \
    "$STRING_EQ_ALIAS_PASS_FIXTURE" \
    "$MODULE_IMPORT_PASS_FIXTURE" \
    "$MODULE_SUPPORT_FIXTURE" \
    "$MODULE_CONST_SUPPORT_FIXTURE" \
    "$MODULE_CONST_IMPORT_PASS_FIXTURE" \
    "$MODULE_SHAPES_SUPPORT_FIXTURE" \
    "$MODULE_TYPE_FIELD_ACCESS_PASS_FIXTURE" \
    "$MODULE_TYPE_GLOBAL_LET_PASS_FIXTURE" \
    "$MODULE_CALC_SUPPORT_FIXTURE" \
    "$MODULE_INTRAMODULE_CALL_PASS_FIXTURE" \
    "$MODULE_SELF_QUALIFIED_CALL_PASS_FIXTURE" \
    "$MODULE_VOID_PARAM_SUPPORT_FIXTURE" \
    "$MODULE_TYPE_PARAM_VOID_BARE_CALL_PASS_FIXTURE" \
    "$MODULE_HELPER_COLLISION_A_SUPPORT_FIXTURE" \
    "$MODULE_HELPER_COLLISION_B_SUPPORT_FIXTURE" \
    "$MODULE_PRIVATE_HELPER_COLLISION_PASS_FIXTURE" \
    "$MODULE_LIB_WITH_MAIN_SUPPORT_FIXTURE" \
    "$MODULE_IMPORTED_MAIN_NOT_ENTRY_POINT_PASS_FIXTURE" \
    "$TOON_BLOCK_PASS_FIXTURE" \
    "$TYPE_BLOCK_PASS_FIXTURE" \
    "$TYPE_FIELD_COMMA_FAIL_FIXTURE" \
    "$RESERVED_FIELD_NAME_FAIL_FIXTURE" \
    "$RESERVED_METHOD_NAME_FAIL_FIXTURE" \
    "$RESERVED_NEW_METHOD_FAIL_FIXTURE" \
    "$TYPE_INIT_PASS_FIXTURE" \
    "$TYPE_INIT_PAREN_PASS_FIXTURE" \
    "$TYPE_FIELD_DEFAULT_PASS_FIXTURE" \
    "$TYPE_FIELD_DEFAULT_NONCONST_FAIL_FIXTURE" \
    "$TYPE_FIELD_DEFAULT_TYPE_MISMATCH_FAIL_FIXTURE" \
    "$TYPE_METHOD_CONTRACTS_PASS_FIXTURE" \
    "$SELF_ALIAS_PASS_FIXTURE" \
    "$SELF_MUTATION_PASS_FIXTURE" \
    "$METHOD_FIELD_INFERENCE_PASS_FIXTURE" \
    "$INFERRED_OBJECT_MUTATION_PASS_FIXTURE" \
    "$SELF_CONDITION_METHOD_PASS_FIXTURE" \
    "$TEXT_FIELD_METHOD_PARAM_PASS_FIXTURE" \
    "$TOON_JSON_HELPERS_PASS_FIXTURE" \
    "$TOON_HANDLE_HELPERS_PASS_FIXTURE" \
    "$TOON_HANDLE_NIL_COMPARE_PASS_FIXTURE" \
    "$TOON_VARIABLE_PARSE_PASS_FIXTURE" \
    "$HAS_TOON_ALIAS_PASS_FIXTURE" \
    "$TOON_HANDLE_ARITH_FAIL_FIXTURE" \
    "$TOON_HANDLE_CROSS_ASSIGN_FAIL_FIXTURE" \
    "$TOON_HANDLE_KIND_DOC_AS_NODE_FAIL_FIXTURE" \
    "$TOON_HANDLE_KIND_NODE_AS_DOC_FAIL_FIXTURE" \
    "$TOON_HANDLE_DECL_FAIL_DOC_TYPE_FIXTURE" \
    "$TOON_HANDLE_DECL_FAIL_NODE_TYPE_FIXTURE" \
    "$TOON_HANDLE_REASSIGN_FAIL_FIXTURE" \
    "$TOON_SCALAR_DECL_FAIL_TEXT_TYPE_FIXTURE" \
    "$TOON_SCALAR_REASSIGN_FAIL_FIXTURE" \
    "$TOON_SCALAR_CROSS_ASSIGN_FAIL_FIXTURE" \
    "$TOON_KEY_ARG_TYPE_FAIL_FIXTURE" \
    "$TOON_OBJECT_KEY_ARG_TYPE_FAIL_FIXTURE" \
    "$TOON_INDEX_ARG_TYPE_FAIL_FIXTURE" \
    "$TOON_PARSE_ARG_TYPE_FAIL_FIXTURE" \
    "$TOON_PARSE_FILE_ARG_TYPE_FAIL_FIXTURE" \
    "$TOON_SHAPE_SCALAR_DECL_FAIL_FIXTURE" \
    "$TOON_REAL_DECL_FAIL_FIXTURE" \
    "$TOON_TYPE_DECL_FAIL_FIXTURE" \
    "$TOON_PRESENCE_DECL_FAIL_FIXTURE" \
    "$TOON_DEFAULTS_DECL_FAIL_FIXTURE" \
    "$TOON_COMMENT_ARITH_PASS_FIXTURE" \
    "$TOON_NESTED_HELPERS_PASS_FIXTURE" \
    "$TOON_SINGLE_CHAR_KEY_PASS_FIXTURE" \
    "$TOON_OBJECT_ROOT_ITER_FAIL_FIXTURE" \
    "$MSTREAM_HANDLE_PASS_FIXTURE" \
    "$MSTREAM_DECL_INT_FAIL_FIXTURE" \
    "$MSTREAM_HANDLE_ARITH_FAIL_FIXTURE" \
    "$MSTREAM_CROSS_KIND_FAIL_FIXTURE" \
    "$SWAP_SHADOW_BUILTIN_PASS_FIXTURE" \
    "$SWAP_BUILTIN_UNSHADOWED_FAIL_FIXTURE" \
    "$HTTP_SESSION_FX_FAIL_FIXTURE" \
    "$SOCKET_FX_FAIL_FIXTURE" \
    "$SOCKET_PURE_FAIL_FIXTURE" \
    "$SOCKET_EFFECTS_PASS_FIXTURE" \
    "$THREAD_RAW_FX_FAIL_FIXTURE" \
    "$THREAD_POOL_DENY_PASS_FIXTURE" \
    "$TASK_DENY_PASS_FIXTURE" \
    "$HTTP_MSTREAM_COMPILE_PASS_FIXTURE" \
    "$LEGACY_METHOD_CALL_SHADOW_PASS_FIXTURE" \
    "$LEGACY_METHOD_CALL_UNDEFINED_FAIL_FIXTURE" \
    "$LOOP_RANGE_BOOL_BOUND_FAIL_FIXTURE" \
    "$SHOWCASE_EXAMPLE"
do
    if [ ! -f "$fixture" ]; then
        echo "missing fixture: $fixture" >&2
        exit 1
    fi
done

"$AETHER_BIN" --no-cache --no-run "$SMOKE_FIXTURE" >/dev/null
"$AETHER_BIN" --no-cache --dump-ast-json "$SMOKE_FIXTURE" >/dev/null
# Compound lines: a type field + method, and a fn body, sharing one physical line
# must parse (aetherNormalizeCompoundLines splits them). Regression for the two
# SYN-001 mis-parses (dropped method / untranslated inline body).
"$AETHER_BIN" --no-cache "$COMPOUND_LINES_PASS_FIXTURE" >$OUT/aether_compound_lines_pass.out
if ! printf '7 positive\n' | cmp -s - $OUT/aether_compound_lines_pass.out; then
    echo "unexpected compound-line output (regression: run-on type members / inline fn bodies)" >&2
    cat $OUT/aether_compound_lines_pass.out >&2
    exit 1
fi
# @pre/@post on a passing call must leave the result alone: inc(3) prints 4.
"$AETHER_BIN" --no-cache "$CONTRACT_PASS_FIXTURE" >$OUT/aether_contracts_pass.out
if ! printf '4\n' | cmp -s - $OUT/aether_contracts_pass.out; then
    echo "unexpected contracts_pass output" >&2
    cat $OUT/aether_contracts_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$CONTRACT_LAYOUT_PASS_FIXTURE" >$OUT/aether_contract_layout_pass.out
if ! printf '42\n' | cmp -s - $OUT/aether_contract_layout_pass.out; then
    echo "unexpected contract layout output" >&2
    cat $OUT/aether_contract_layout_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$CONTRACT_STRING_LEN_PASS_FIXTURE" >$OUT/aether_contract_string_len_pass.out
if ! printf '10\n' | cmp -s - $OUT/aether_contract_string_len_pass.out; then
    echo "unexpected contract string_len output" >&2
    cat $OUT/aether_contract_string_len_pass.out >&2
    exit 1
fi
# A `//` line comment trailing a @pre/@post annotation must be stripped before
# the contract expression is lowered to a guard (comment text is not code), and
# a `//` inside a string literal in the expression must be preserved. A leak in
# either direction turns this into a compile error instead of the 1/42 output.
"$AETHER_BIN" --no-cache "$CONTRACT_COMMENT_PASS_FIXTURE" >$OUT/aether_contract_comment_pass.out
printf '1\n42\n' >$OUT/aether_contract_comment_expected.out
if ! cmp -s $OUT/aether_contract_comment_expected.out $OUT/aether_contract_comment_pass.out; then
    echo "unexpected contract annotation comment output (regression: // comment leaked into guard, or in-literal // stripped)" >&2
    cat $OUT/aether_contract_comment_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$COST_PASS_FIXTURE" >$OUT/aether_cost_pass.out
if ! printf '42\n' | cmp -s - $OUT/aether_cost_pass.out; then
    echo "unexpected cost annotation output" >&2
    cat $OUT/aether_cost_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$PRINT_ALIAS_PASS_FIXTURE" >$OUT/aether_print_alias_pass.out
printf 'Aether print aliases\n' >$OUT/aether_print_alias_expected.out
if ! cmp -s $OUT/aether_print_alias_expected.out $OUT/aether_print_alias_pass.out; then
    echo "unexpected print alias output" >&2
    cat $OUT/aether_print_alias_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache --no-run "$ARRAY_RETURN_PASS_FIXTURE" >/dev/null
"$AETHER_BIN" --no-cache "$INLINE_IF_EXPR_PASS_FIXTURE" >$OUT/aether_inline_if_expr_pass.out
if ! printf '42\n' | cmp -s - $OUT/aether_inline_if_expr_pass.out; then
    echo "unexpected inline if expression output" >&2
    cat $OUT/aether_inline_if_expr_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$NEG_ARRAY_FIXTURE" >$OUT/aether_neg_array_pass.out
if ! printf 'neg_array = -5,-2,-4\n' | cmp -s - $OUT/aether_neg_array_pass.out; then
    echo "unexpected negative array literal output (regression: negative Int[] elements)" >&2
    cat $OUT/aether_neg_array_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$STRING_PARSE_PASS_FIXTURE" >$OUT/aether_string_parse_pass.out
printf '19\ntrue\n99\n' >$OUT/aether_string_parse_expected.out
if ! cmp -s $OUT/aether_string_parse_expected.out $OUT/aether_string_parse_pass.out; then
    echo "unexpected string/parse stdlib output (split/parse_int/parse_bool/itoa)" >&2
    cat $OUT/aether_string_parse_pass.out >&2
    exit 1
fi
# TOON aliases must resolve and dispatch to the canonical toon_* API. Accept the
# no-yyjson fallback too, since the point is that the alias names compile + run.
"$AETHER_BIN" --no-cache "$TOON_ALIAS_PASS_FIXTURE" >$OUT/aether_toon_alias_pass.out
if ! printf 'Aether 42\n' | cmp -s - $OUT/aether_toon_alias_pass.out &&
   ! printf 'toon unavailable\n' | cmp -s - $OUT/aether_toon_alias_pass.out; then
    echo "unexpected TOON alias output (parse_json/root_node/lookup_string/lookup_int/close_doc)" >&2
    cat $OUT/aether_toon_alias_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$ALIAS_STRING_LITERAL_PASS_FIXTURE" >$OUT/aether_alias_string_literal_pass.out
printf 'call sleep(5) now\nstring_eq(a,b) or len(x) or has_toon() inline\nlen=3 same=true\n' >$OUT/aether_alias_string_literal_expected.out
if ! cmp -s $OUT/aether_alias_string_literal_expected.out $OUT/aether_alias_string_literal_pass.out; then
    echo "alias lowering corrupted a string literal (or an alias outside a string broke)" >&2
    cat $OUT/aether_alias_string_literal_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$INLINE_IF_CALL_ARGS_PASS_FIXTURE" >$OUT/aether_inline_if_call_args_pass.out
printf 'status:ready\n' >$OUT/aether_inline_if_call_args_expected.out
if ! cmp -s $OUT/aether_inline_if_call_args_expected.out $OUT/aether_inline_if_call_args_pass.out; then
    echo "unexpected inline if call-arg output" >&2
    cat $OUT/aether_inline_if_call_args_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$MULTILINE_INLINE_IF_DECL_PASS_FIXTURE" >$OUT/aether_multiline_inline_if_decl_pass.out
if ! printf 'ready\n' | cmp -s - $OUT/aether_multiline_inline_if_decl_pass.out; then
    echo "unexpected multiline inline if decl output" >&2
    cat $OUT/aether_multiline_inline_if_decl_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$RETURN_OBJECT_INIT_PASS_FIXTURE" >$OUT/aether_return_object_init_pass.out
printf '7\nready\n' >$OUT/aether_return_object_init_expected.out
if ! cmp -s $OUT/aether_return_object_init_expected.out $OUT/aether_return_object_init_pass.out; then
    echo "unexpected return object init output" >&2
    cat $OUT/aether_return_object_init_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$STRING_EQ_ALIAS_PASS_FIXTURE" >$OUT/aether_string_eq_alias_pass.out
if ! printf 'ok\n' | cmp -s - $OUT/aether_string_eq_alias_pass.out; then
    echo "unexpected string_eq alias output" >&2
    cat $OUT/aether_string_eq_alias_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$TASK_HELPERS_PASS_FIXTURE" >$OUT/aether_task_helpers_pass.out
if ! grep -q '^named_ok = true$' $OUT/aether_task_helpers_pass.out; then
    echo "unexpected task helper named output" >&2
    cat $OUT/aether_task_helpers_pass.out >&2
    exit 1
fi
if ! grep -q '^pooled_ok = true$' $OUT/aether_task_helpers_pass.out; then
    echo "unexpected task helper pooled output" >&2
    cat $OUT/aether_task_helpers_pass.out >&2
    exit 1
fi
if ! grep -q '^lookup_match = true$' $OUT/aether_task_helpers_pass.out; then
    echo "unexpected task helper lookup output" >&2
    cat $OUT/aether_task_helpers_pass.out >&2
    exit 1
fi
if ! grep -Eq '^stats = [0-9]+$' $OUT/aether_task_helpers_pass.out; then
    echo "unexpected task helper stats output" >&2
    cat $OUT/aether_task_helpers_pass.out >&2
    exit 1
fi
if ! grep -Eq '^has_ai = (true|false)$' $OUT/aether_task_helpers_pass.out; then
    echo "unexpected task helper has_ai output" >&2
    cat $OUT/aether_task_helpers_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$SLEEP_ALIAS_PASS_FIXTURE" >$OUT/aether_sleep_alias_pass.out
printf 'before\nafter\n' >$OUT/aether_sleep_alias_expected.out
if ! cmp -s $OUT/aether_sleep_alias_expected.out $OUT/aether_sleep_alias_pass.out; then
    echo "unexpected sleep alias output" >&2
    cat $OUT/aether_sleep_alias_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$HAS_BUILTIN_ALIAS_PASS_FIXTURE" >$OUT/aether_has_builtin_alias_pass.out
if ! printf 'true\n' | cmp -s - $OUT/aether_has_builtin_alias_pass.out &&
   ! printf 'false\n' | cmp -s - $OUT/aether_has_builtin_alias_pass.out; then
    echo "unexpected has_builtin alias output" >&2
    cat $OUT/aether_has_builtin_alias_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$BUILTIN_QUERY_PASS_FIXTURE" >$OUT/aether_builtin_query_pass.out
printf 'true\ntrue\ntrue\ntrue\n' >$OUT/aether_builtin_query_expected.out
if ! cmp -s $OUT/aether_builtin_query_expected.out $OUT/aether_builtin_query_pass.out; then
    echo "unexpected builtin query output" >&2
    cat $OUT/aether_builtin_query_pass.out >&2
    exit 1
fi
if [ "$HAS_OPENAI" = 1 ]; then
"$AETHER_BIN" --no-cache "$AI_HELPERS_PASS_FIXTURE" >$OUT/aether_ai_helpers_pass.out
if ! grep -Eq '^has_ai = (true|false)$' $OUT/aether_ai_helpers_pass.out; then
    echo "unexpected ai helper capability output" >&2
    cat $OUT/aether_ai_helpers_pass.out >&2
    exit 1
fi
if ! grep -Eq '^has_openai = (true|false)$' $OUT/aether_ai_helpers_pass.out; then
    echo "unexpected ai helper builtin output" >&2
    cat $OUT/aether_ai_helpers_pass.out >&2
    exit 1
fi
else
    echo "[skip] ai_helpers_pass: OpenAI ext-builtin not present" >&2
fi
"$AETHER_BIN" --no-cache "$INFERRED_BINDINGS_PASS_FIXTURE" >$OUT/aether_inferred_bindings_pass.out
if grep -qx "yyjson unavailable" $OUT/aether_inferred_bindings_pass.out; then
    :
else
    printf 'Aether\n42\n3.5\ntrue\n2\n' >$OUT/aether_inferred_bindings_expected.out
    if ! cmp -s $OUT/aether_inferred_bindings_expected.out $OUT/aether_inferred_bindings_pass.out; then
        echo "unexpected inferred binding output" >&2
        cat $OUT/aether_inferred_bindings_pass.out >&2
        exit 1
    fi
fi
"$AETHER_BIN" --no-cache "$INFERRED_CONST_PASS_FIXTURE" >$OUT/aether_inferred_const_pass.out
if ! printf 'Aether\n' | cmp -s - $OUT/aether_inferred_const_pass.out; then
    echo "unexpected inferred const output" >&2
    cat $OUT/aether_inferred_const_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$FUNCTION_RETURN_INFERENCE_PASS_FIXTURE" >$OUT/aether_function_return_inference_pass.out
printf 'Aether\n42\n' >$OUT/aether_function_return_inference_expected.out
if ! cmp -s $OUT/aether_function_return_inference_expected.out $OUT/aether_function_return_inference_pass.out; then
    echo "unexpected function return inference output" >&2
    cat $OUT/aether_function_return_inference_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$FUNCTION_FORWARD_DECL_PASS_FIXTURE" >$OUT/aether_function_forward_decl_pass.out
if ! printf '42\n' | cmp -s - $OUT/aether_function_forward_decl_pass.out; then
    echo "unexpected function forward declaration output" >&2
    cat $OUT/aether_function_forward_decl_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$OBJECT_INFERENCE_PASS_FIXTURE" >$OUT/aether_object_inference_pass.out
printf '42\ntrue\n' >$OUT/aether_object_inference_expected.out
if ! cmp -s $OUT/aether_object_inference_expected.out $OUT/aether_object_inference_pass.out; then
    echo "unexpected object inference output" >&2
    cat $OUT/aether_object_inference_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$OBJECT_DEFAULT_INIT_PASS_FIXTURE" >$OUT/aether_object_default_init_pass.out
printf '1\n2\n' >$OUT/aether_object_default_init_expected.out
if ! cmp -s $OUT/aether_object_default_init_expected.out $OUT/aether_object_default_init_pass.out; then
    echo "unexpected object default init output" >&2
    cat $OUT/aether_object_default_init_pass.out >&2
    exit 1
fi
# A function whose name case-insensitively matches a type's must not be taken for
# that type's constructor. `new Widget()` used to call the free function `widget`
# with the raw object as its first argument -- a VM abort when the arities
# disagreed, and a silent extra "hijacked" line when they agreed. Exact-output
# compare, so a reappearing hijack fails the case rather than passing on a substring.
"$AETHER_BIN" --no-cache "$TYPE_FUNCTION_NAME_COLLISION_PASS_FIXTURE" >$OUT/aether_type_function_name_collision_pass.out
printf '9\n1\n' >$OUT/aether_type_function_name_collision_expected.out
if ! cmp -s $OUT/aether_type_function_name_collision_expected.out $OUT/aether_type_function_name_collision_pass.out; then
    echo "unexpected type/function name collision output" >&2
    cat $OUT/aether_type_function_name_collision_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$STRING_LEN_INFERENCE_PASS_FIXTURE" >$OUT/aether_string_len_inference_pass.out
printf 'true\nfalse\n' >$OUT/aether_string_len_inference_expected.out
if ! cmp -s $OUT/aether_string_len_inference_expected.out $OUT/aether_string_len_inference_pass.out; then
    echo "unexpected string_len inference output" >&2
    cat $OUT/aether_string_len_inference_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$LEN_PROPERTY_PASS_FIXTURE" >$OUT/aether_len_property_pass.out
printf '6\n7\n2\n' >$OUT/aether_len_property_expected.out
if ! cmp -s $OUT/aether_len_property_expected.out $OUT/aether_len_property_pass.out; then
    echo "unexpected len property output" >&2
    cat $OUT/aether_len_property_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$NUMERIC_EXPR_INFERENCE_PASS_FIXTURE" >$OUT/aether_numeric_expr_inference_pass.out
printf '8.0\n' >$OUT/aether_numeric_expr_inference_expected.out
if ! cmp -s $OUT/aether_numeric_expr_inference_expected.out $OUT/aether_numeric_expr_inference_pass.out; then
    echo "unexpected numeric expression inference output" >&2
    cat $OUT/aether_numeric_expr_inference_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$INLINE_OBJECT_METHOD_INFERENCE_PASS_FIXTURE" >$OUT/aether_inline_object_method_inference_pass.out
printf 'true\n' >$OUT/aether_inline_object_method_inference_expected.out
if ! cmp -s $OUT/aether_inline_object_method_inference_expected.out $OUT/aether_inline_object_method_inference_pass.out; then
    echo "unexpected inline object method inference output" >&2
    cat $OUT/aether_inline_object_method_inference_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$INLINE_OBJECT_METHOD_INFERENCE_COMMENT_PASS_FIXTURE" >$OUT/aether_inline_object_method_inference_comment_pass.out
if ! cmp -s $OUT/aether_inline_object_method_inference_expected.out $OUT/aether_inline_object_method_inference_comment_pass.out; then
    echo "unexpected inline object method inference with comment output" >&2
    cat $OUT/aether_inline_object_method_inference_comment_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$TUPLE_DESTRUCTURE_PASS_FIXTURE" >$OUT/aether_tuple_destructure_pass.out
printf '1\n2\n' >$OUT/aether_tuple_destructure_expected.out
if ! cmp -s $OUT/aether_tuple_destructure_expected.out $OUT/aether_tuple_destructure_pass.out; then
    echo "unexpected tuple destructure output" >&2
    cat $OUT/aether_tuple_destructure_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$TUPLE_DESTRUCTURE_FORWARD_PASS_FIXTURE" >$OUT/aether_tuple_destructure_forward_pass.out
printf 'answer 42\n' >$OUT/aether_tuple_destructure_forward_expected.out
if ! cmp -s $OUT/aether_tuple_destructure_forward_expected.out $OUT/aether_tuple_destructure_forward_pass.out; then
    echo "unexpected forward tuple destructure output" >&2
    cat $OUT/aether_tuple_destructure_forward_pass.out >&2
    exit 1
fi
# Folds stderr into the comparison on purpose: the array-item regression also
# leaked an internal "makeValueForType ... unhandled type" warning from the
# synthesized tuple record, on runs that otherwise exited 0. Any stray stderr
# byte must fail this test, not just a wrong stdout.
"$AETHER_BIN" --no-cache "$TUPLE_ARRAY_ITEM_PASS_FIXTURE" >$OUT/aether_tuple_array_item_pass.out 2>&1
printf '3 3\n4 2\n1 8\n' >$OUT/aether_tuple_array_item_expected.out
if ! cmp -s $OUT/aether_tuple_array_item_expected.out $OUT/aether_tuple_array_item_pass.out; then
    echo "unexpected tuple array-item output" >&2
    cat $OUT/aether_tuple_array_item_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$TUPLE_POST_PASS_FIXTURE" >$OUT/aether_tuple_post_pass.out
printf 'lo = 3\nhi = 8\n' >$OUT/aether_tuple_post_expected.out
if ! cmp -s $OUT/aether_tuple_post_expected.out $OUT/aether_tuple_post_pass.out; then
    echo "unexpected tuple post output" >&2
    cat $OUT/aether_tuple_post_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$ARRAY_APPEND_PASS_FIXTURE" >$OUT/aether_array_append_pass.out
printf '2\n7\n9\n' >$OUT/aether_array_append_expected.out
if ! cmp -s $OUT/aether_array_append_expected.out $OUT/aether_array_append_pass.out; then
    echo "unexpected dynamic array append output" >&2
    cat $OUT/aether_array_append_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$ARRAY_FIELD_INDEX_PASS_FIXTURE" >$OUT/aether_array_field_index_pass.out
printf '14\n' >$OUT/aether_array_field_index_expected.out
if ! cmp -s $OUT/aether_array_field_index_expected.out $OUT/aether_array_field_index_pass.out; then
    echo "unexpected array field index output" >&2
    cat $OUT/aether_array_field_index_pass.out >&2
    exit 1
fi
# Arrays behind a record's 255th field: their place needs two bytes (INIT_FIELD_ARRAY16).
"$AETHER_BIN" --no-cache "$WIDE_RECORD_ARRAY_FIELD_PASS_FIXTURE" >$OUT/aether_wide_record_array_field_pass.out 2>&1 || true
printf '0 0\n7 0 299 14 two 1.5\n' >$OUT/aether_wide_record_array_field_expected.out
if ! cmp -s $OUT/aether_wide_record_array_field_expected.out $OUT/aether_wide_record_array_field_pass.out; then
    echo "unexpected output of the record with 300 fields and arrays behind them" >&2
    cat $OUT/aether_wide_record_array_field_pass.out >&2
    exit 1
fi
# Regression: an array literal with a variable (not constant) element, in a
# `let arr: T[] = [...]` initializer, used to fail with a spurious "Type
# mismatch: Cannot assign ARRAY to integer." whenever a `loop` statement
# appeared earlier in the same function body. Root cause was the compiler's
# hidden "__array_literal_tmp" scratch local recycling a stack slot left over
# from an intlike local in a prior sibling scope (e.g. the loop counter),
# without resetting the slot's runtime type tag first.
"$AETHER_BIN" --no-cache "$ARRAY_LITERAL_AFTER_LOOP_PASS_FIXTURE" >$OUT/aether_array_literal_after_loop_pass.out
printf '1\n' >$OUT/aether_array_literal_after_loop_expected.out
if ! cmp -s $OUT/aether_array_literal_after_loop_expected.out $OUT/aether_array_literal_after_loop_pass.out; then
    echo "unexpected array-literal-after-loop output" >&2
    cat $OUT/aether_array_literal_after_loop_pass.out >&2
    exit 1
fi
# Regression: `continue` inside a `loop VAR in range` used to fail with a bogus
# [SCOPE-001] "identifier 'VAR' not in scope" (emitted twice, at the loop
# header) whenever VAR's name was also bound anywhere else in the program -- a
# plain `let VAR` in an unrelated function, or a sibling `loop VAR` in the same
# function. Root cause: the continue rewriter spliced its `{ post; continue; }`
# compound into the body without setting the compound's parent link, so the
# copied post-statement was orphaned from the scope chain and the loop
# variable's decl was invisible to rea semantic's upward walk.
"$AETHER_BIN" --no-cache "$CONTINUE_LOOP_VAR_REUSE_PASS_FIXTURE" >$OUT/aether_continue_loop_var_reuse_pass.out
printf '15\n303\n' >$OUT/aether_continue_loop_var_reuse_expected.out
if ! cmp -s $OUT/aether_continue_loop_var_reuse_expected.out $OUT/aether_continue_loop_var_reuse_pass.out; then
    echo "unexpected continue-loop-var-reuse output (bogus SCOPE-001 regression?)" >&2
    cat $OUT/aether_continue_loop_var_reuse_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$EXTENSION_CALL_ALIAS_PASS_FIXTURE" >$OUT/aether_extension_call_alias_pass.out
printf '5.0\n4\n' >$OUT/aether_extension_call_alias_expected.out
if ! cmp -s $OUT/aether_extension_call_alias_expected.out $OUT/aether_extension_call_alias_pass.out; then
    echo "unexpected extension call alias output" >&2
    cat $OUT/aether_extension_call_alias_pass.out >&2
    exit 1
fi
# A dotted call to an extension method (recv.m()) is valid UFCS and must NOT be
# a false [SCOPE-001] from the undefined-method check (the extension decl stays
# un-mangled, so the check also accepts a plain `fn m(self: T)`).
"$AETHER_BIN" --no-cache "$EXTENSION_METHOD_DOT_CALL_PASS_FIXTURE" >$OUT/aether_extension_method_dot_call_pass.out 2>&1
if ! printf '12\n' | cmp -s - $OUT/aether_extension_method_dot_call_pass.out; then
    echo "unexpected extension-method dot-call output (false SCOPE-001 regression?)" >&2
    cat $OUT/aether_extension_method_dot_call_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$TUPLE_INDEX_ACCESS_PASS_FIXTURE" >$OUT/aether_tuple_index_access_pass.out
printf '7\nhi\ntrue\n' >$OUT/aether_tuple_index_access_expected.out
if ! cmp -s $OUT/aether_tuple_index_access_expected.out $OUT/aether_tuple_index_access_pass.out; then
    echo "unexpected tuple index access output" >&2
    cat $OUT/aether_tuple_index_access_pass.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$TUPLE_INDEX_OUT_OF_RANGE_FAIL_FIXTURE" >$OUT/aether_tuple_index_oob_fail.out 2>&1; then
    echo "expected tuple index out-of-range failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "tuple index .2 is out of range" $OUT/aether_tuple_index_oob_fail.out; then
    echo "missing tuple index out-of-range failure message" >&2
    cat $OUT/aether_tuple_index_oob_fail.out >&2
    exit 1
fi
# Binding a tuple-return call to a single name is legal now that .0/.1/.2
# index access exists (the old blanket rejection predated it). Since D118 an
# index chained onto the call reads through a front-end temp, unless another
# call of the statement runs first: that case stays TUP-001.
if "$AETHER_BIN" --no-cache "$TUPLE_CHAINED_INDEX_FAIL_FIXTURE" >$OUT/aether_tuple_chained_index_fail.out 2>&1; then
    echo "expected tuple chained-index failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "tuple index .0 cannot be read straight off a call that comes after another call" $OUT/aether_tuple_chained_index_fail.out; then
    echo "missing tuple chained-index failure message" >&2
    cat $OUT/aether_tuple_chained_index_fail.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$TUPLE_BAD_DESTRUCTURE_FAIL_FIXTURE" >$OUT/aether_tuple_bad_destructure_fail.out 2>&1; then
    echo "expected tuple bad destructure failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "tuple destructuring target is not a known tuple-return function" $OUT/aether_tuple_bad_destructure_fail.out; then
    echo "missing tuple bad destructure failure message" >&2
    cat $OUT/aether_tuple_bad_destructure_fail.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$TUPLE_POST_INVALID_RESULT_FAIL_FIXTURE" >$OUT/aether_tuple_post_invalid_result_fail.out 2>&1; then
    echo "expected tuple @post positional failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "tuple-return @post checks must reference slots explicitly" $OUT/aether_tuple_post_invalid_result_fail.out; then
    echo "missing tuple @post positional failure message" >&2
    cat $OUT/aether_tuple_post_invalid_result_fail.out >&2
    exit 1
fi
# The tuple destructuring diagnostic must carry the real TUP-001 code (not the
# former placeholder `feature`) so --diagnostics-json feeds the code->guide map,
# and must include an actionable hint pointing at the record alternative.
if "$AETHER_BIN" --diagnostics-json --no-cache "$TUPLE_BAD_DESTRUCTURE_FAIL_FIXTURE" >$OUT/aether_tuple_bad_destructure_json.out 2>&1; then
    echo "expected tuple destructure diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"code":"TUP-001"' $OUT/aether_tuple_bad_destructure_json.out; then
    echo "missing tuple diagnostics-json code TUP-001 (regression: placeholder code?)" >&2
    cat $OUT/aether_tuple_bad_destructure_json.out >&2
    exit 1
fi
if ! grep -q '"hint":"[^"]*return a record and read its fields' $OUT/aether_tuple_bad_destructure_json.out; then
    echo "missing tuple diagnostics-json hint (record alternative)" >&2
    cat $OUT/aether_tuple_bad_destructure_json.out >&2
    exit 1
fi
# A @post contract comparing a whole collection to a scalar (`result > 0` on a
# `T[]` return) must be rejected at COMPILE time (ANN-001), not lowered to a
# guard that crashes the VM with "Operands not comparable" at runtime.
if "$AETHER_BIN" --no-cache "$CONTRACT_COLLECTION_RESULT_FAIL_FIXTURE" >$OUT/aether_contract_collection_result_fail.out 2>&1; then
    echo "expected collection-vs-scalar contract failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "arrays and scalars are not comparable" $OUT/aether_contract_collection_result_fail.out; then
    echo "missing collection-vs-scalar contract failure message" >&2
    cat $OUT/aether_contract_collection_result_fail.out >&2
    exit 1
fi
if ! grep -q "ANN-001" $OUT/aether_contract_collection_result_fail.out; then
    echo "collection contract diagnostic missing ANN-001 code" >&2
    cat $OUT/aether_contract_collection_result_fail.out >&2
    exit 1
fi
if grep -q "Operands not comparable" $OUT/aether_contract_collection_result_fail.out; then
    echo "collection contract crashed at runtime instead of failing at compile time" >&2
    cat $OUT/aether_contract_collection_result_fail.out >&2
    exit 1
fi
# The documented fix -- `length(result) > 0` -- must still compile and run.
"$AETHER_BIN" --no-cache "$CONTRACT_COLLECTION_LENGTH_PASS_FIXTURE" >$OUT/aether_contract_collection_length_pass.out
if ! printf '3\n' | cmp -s - $OUT/aether_contract_collection_length_pass.out; then
    echo "unexpected collection length contract output" >&2
    cat $OUT/aether_contract_collection_length_pass.out >&2
    exit 1
fi
# A @pure function calling another @pure function: twice(4) prints 6.
"$AETHER_BIN" --no-cache "$PURE_PASS_FIXTURE" >$OUT/aether_pure_pass.out
if ! printf '6\n' | cmp -s - $OUT/aether_pure_pass.out; then
    echo "unexpected pure_pass output" >&2
    cat $OUT/aether_pure_pass.out >&2
    exit 1
fi
# par_pass was a --no-run compile check for years, which is exactly why the
# forward-target silent skip (fixed 2026-08-11) survived: a dropped branch still
# exits 0, so only inspecting OUTPUT catches it. Run it and assert both branches
# ran. Each branch writes into its own result record and main prints after the
# join, so the output order is fixed and compared exactly (see
# expect_par_branches below).
"$AETHER_BIN" --no-cache "$PAR_PASS_FIXTURE" >$OUT/aether_par_pass.out
if ! printf 'worker A\nworker B\n' | cmp -s - $OUT/aether_par_pass.out; then
    echo "par branch did not run (a dropped branch prints 'not run')" >&2
    cat $OUT/aether_par_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$FOR_RANGE_PASS_FIXTURE" >$OUT/aether_for_range_pass.out
if ! printf '10\n' | cmp -s - $OUT/aether_for_range_pass.out; then
    echo "unexpected for-range output" >&2
    cat $OUT/aether_for_range_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$LOOP_FORMS_PASS_FIXTURE" >$OUT/aether_loop_forms_pass.out
printf 'total = 9\nspins = 2\n' >$OUT/aether_loop_forms_expected.out
if ! cmp -s $OUT/aether_loop_forms_expected.out $OUT/aether_loop_forms_pass.out; then
    echo "unexpected loop forms output" >&2
    cat $OUT/aether_loop_forms_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$MODULE_IMPORT_PASS_FIXTURE" >$OUT/aether_module_import_pass.out
if ! printf '42\n' | cmp -s - $OUT/aether_module_import_pass.out; then
    echo "unexpected module import output" >&2
    cat $OUT/aether_module_import_pass.out >&2
    exit 1
fi
# R1 regression: @pure above `export fn` must compile when the module FILE is
# the direct compile target (not only when imported via use).
if ! "$AETHER_BIN" --no-cache "$MODULE_PURE_EXPORT_DIRECT_PASS_FIXTURE" >$OUT/aether_module_pure_export_direct.out 2>&1; then
    echo "direct compile of a module with @pure export fn failed" >&2
    cat $OUT/aether_module_pure_export_direct.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$MODULE_CONST_IMPORT_PASS_FIXTURE" >$OUT/aether_module_const_import_pass.out
printf 'Aether\n42\n' >$OUT/aether_module_const_import_expected.out
if ! cmp -s $OUT/aether_module_const_import_expected.out $OUT/aether_module_const_import_pass.out; then
    echo "unexpected module const import output" >&2
    cat $OUT/aether_module_const_import_pass.out >&2
    exit 1
fi
# Regression: a `type` block exported from a module must stay resolvable --
# for var-decl typing and for field access -- while the importing program is
# analyzed. See rea's rea_module_type_field_access_test for the underlying fix.
"$AETHER_BIN" --no-cache "$MODULE_TYPE_FIELD_ACCESS_PASS_FIXTURE" >$OUT/aether_module_type_field_access_pass.out
if ! printf '7\n' | cmp -s - $OUT/aether_module_type_field_access_pass.out; then
    echo "unexpected module type field access output" >&2
    cat $OUT/aether_module_type_field_access_pass.out >&2
    exit 1
fi
# Regression: a top-level (global-scope) `let` typed with a module-exported
# type must resolve like a function-local one. Before rea's fix the global
# path kept the parse-time TYPE_UNKNOWN ("Cannot assign POINTER to
# UNKNOWN_VAR_TYPE"). See rea's rea_module_type_global_var_decl_test.
"$AETHER_BIN" --no-cache "$MODULE_TYPE_GLOBAL_LET_PASS_FIXTURE" >$OUT/aether_module_type_global_let_pass.out
if ! printf '7\n' | cmp -s - $OUT/aether_module_type_global_let_pass.out; then
    echo "unexpected module type global let output" >&2
    cat $OUT/aether_module_type_global_let_pass.out >&2
    exit 1
fi
# Regression: two functions declared in the same `mod { }` block must be able
# to call each other by their bare (unqualified) names, just like two
# top-level functions can. This used to fail with a bogus "Function 'timesTwo'
# expects 0 arguments" compiler error: Aether's own parser registered every
# function under its bare name regardless of module context, so the call site
# found that stale, arity-0 stub instead of ever reaching the correctly
# module-qualified symbol rea's semantic analysis registers.
"$AETHER_BIN" --no-cache "$MODULE_INTRAMODULE_CALL_PASS_FIXTURE" >$OUT/aether_module_intramodule_call_pass.out
if ! printf '12\n' | cmp -s - $OUT/aether_module_intramodule_call_pass.out; then
    echo "unexpected intra-module call output" >&2
    cat $OUT/aether_module_intramodule_call_pass.out >&2
    exit 1
fi
# Regression: a module function calling a sibling export through the
# module's own qualified name (e.g. `Calc.timesTwo(x)` from inside `mod
# Calc`) must resolve just like an external qualified caller would. This
# used to fail with "identifier 'Calc' not in scope": the qualified-call
# receiver is resolved against modules reached through `use`/`#import`, and
# a module never imports itself. See rea's rea_module_self_qualified_call_test.
"$AETHER_BIN" --no-cache "$MODULE_SELF_QUALIFIED_CALL_PASS_FIXTURE" >$OUT/aether_module_self_qualified_call_pass.out
if ! printf '12\n' | cmp -s - $OUT/aether_module_self_qualified_call_pass.out; then
    echo "unexpected self-qualified module call output" >&2
    cat $OUT/aether_module_self_qualified_call_pass.out >&2
    exit 1
fi
# Regression: a Void-returning function taking a parameter typed with a
# record exported from a different module, called as a bare statement
# (return value discarded), used to fail with "expects type VOID but got
# POINTER". The parameter's type is registered into procedure_table as an
# unresolved AST_TYPE_REFERENCE snapshot at parse time, before the module's
# `use` clause loads it; a bare-statement call reads that stale snapshot
# straight from procedure_table instead of the (correctly healed) live
# tree. See rea's semantic.c resolveForwardClassRefsInProcedureTable and
# https://github.com/emkey1/rea/issues/6.
"$AETHER_BIN" --no-cache "$MODULE_TYPE_PARAM_VOID_BARE_CALL_PASS_FIXTURE" >$OUT/aether_module_type_param_void_bare_call_pass.out
if ! printf '42\n' | cmp -s - $OUT/aether_module_type_param_void_bare_call_pass.out; then
    echo "unexpected void-param bare-call module output" >&2
    cat $OUT/aether_module_type_param_void_bare_call_pass.out >&2
    exit 1
fi
# Regression for https://github.com/emkey1/rea/issues/5 (finding #8): two
# modules each declaring their own private (non-exported) helper() of the
# same bare name must not collide. registerFunctionSymbol() (ast_parser.c)
# used to add an unscoped bare-name alias for ANY dotted symbol name --
# including "ModuleName.funcname" qualified names, not just "Class.method"
# ones -- so the second module's private helper silently reused (and never
# updated) the first module's alias, making ModB.helper unreachable by its
# own bare name and ModA.helper's implementation run in its place.
"$AETHER_BIN" --no-cache "$MODULE_PRIVATE_HELPER_COLLISION_PASS_FIXTURE" >$OUT/aether_module_private_helper_collision_pass.out
if [ "$(cat $OUT/aether_module_private_helper_collision_pass.out)" != "$(printf '2\n101')" ]; then
    echo "unexpected private-helper collision output" >&2
    cat $OUT/aether_module_private_helper_collision_pass.out >&2
    exit 1
fi
# Regression for https://github.com/emkey1/rea/issues/5 (finding #8): a
# `use`d file's own top-level main() (declared outside any `mod { }` block,
# e.g. for that file's own standalone testing) must not shadow the
# importer's own main() as the program's entry point. The bare "main"
# symbol used to be reused-and-overwritten across independently-parsed
# files just like the private-helper case above.
"$AETHER_BIN" --no-cache "$MODULE_IMPORTED_MAIN_NOT_ENTRY_POINT_PASS_FIXTURE" >$OUT/aether_module_imported_main_not_entry_point_pass.out
if ! printf 'consumer: 8\n' | cmp -s - $OUT/aether_module_imported_main_not_entry_point_pass.out; then
    echo "unexpected imported-main entry-point output" >&2
    cat $OUT/aether_module_imported_main_not_entry_point_pass.out >&2
    exit 1
fi
# Regression: the used file above has no top-level statements, so the parser
# injected its implicit `main()` call into the file's module initialisation.
# That call bound to the importer's main by bare name, which the compiler then
# compiled inline, and the program's top level jumped into it: the importer's
# prologue never ran, so its globals were undefined. A dependency file's entry
# invocation is now dropped instead.
"$AETHER_BIN" --no-cache "$MODULE_IMPORTED_MAIN_CONSUMER_PROLOGUE_PASS_FIXTURE" >$OUT/aether_module_imported_main_consumer_prologue_pass.out 2>&1
if [ "$(cat $OUT/aether_module_imported_main_consumer_prologue_pass.out)" != "consumer: 8" ]; then
    echo "imported main skipped the importer's prologue" >&2
    cat $OUT/aether_module_imported_main_consumer_prologue_pass.out >&2
    exit 1
fi
# Regression: `if (expr) && more { }` used to fail to parse. parseIfStmt
# special-cased a leading '(' as always wrapping the *whole* condition,
# so it consumed the '(' itself, called parseExpr (which only saw `a` and
# stopped at the matching ')'), then treated that ')' as closing the
# condition -- leaving `&& !c` dangling before the '{' and producing a
# bogus "unexpected token in block" error. Fixed by dropping the special
# case and handing the whole condition to parseExpr, exactly like parseLoop
# already does, since the general expression grammar parses balanced
# parens anywhere within it. See aether#7.
"$AETHER_BIN" --no-cache "$IF_LEADING_PAREN_SUBEXPR_PASS_FIXTURE" >$OUT/aether_if_leading_paren_subexpr_pass.out
if ! printf 'yes\n' | cmp -s - $OUT/aether_if_leading_paren_subexpr_pass.out; then
    echo "unexpected if-leading-paren-subexpr output" >&2
    cat $OUT/aether_if_leading_paren_subexpr_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$SHOWCASE_EXAMPLE" >$OUT/aether_showcase_example.out
if grep -qx "yyjson unavailable" $OUT/aether_showcase_example.out; then
    :
else
    printf 'job 0: planner / ready / 95\njob 1: writer / review / 81\njob 2: tester / review / 72\njob 3: auditor / blocked / 55\ntotal = 4\nready = 1\nreview = 2\nblocked = 1\n' >$OUT/aether_showcase_example_expected.out
    if ! cmp -s $OUT/aether_showcase_example_expected.out $OUT/aether_showcase_example.out; then
        echo "unexpected Aether showcase output" >&2
        cat $OUT/aether_showcase_example.out >&2
        exit 1
    fi
fi
"$AETHER_BIN" --no-cache "$TOON_BLOCK_PASS_FIXTURE" >$OUT/aether_toon_block_pass.out
printf 'users[2]{id,name,role}:\n  1,Ada,admin\n  2,Bob,user\n' >$OUT/aether_toon_block_expected.out
if ! cmp -s $OUT/aether_toon_block_expected.out $OUT/aether_toon_block_pass.out; then
    echo "unexpected TOON block output" >&2
    cat $OUT/aether_toon_block_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$TYPE_BLOCK_PASS_FIXTURE" >$OUT/aether_type_block_pass.out
if ! printf '42\n' | cmp -s - $OUT/aether_type_block_pass.out; then
    echo "unexpected type block output" >&2
    cat $OUT/aether_type_block_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$TYPE_INIT_PASS_FIXTURE" >$OUT/aether_type_init_pass.out
if ! printf '42\n' | cmp -s - $OUT/aether_type_init_pass.out; then
    echo "unexpected type init output" >&2
    cat $OUT/aether_type_init_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$TYPE_INIT_PAREN_PASS_FIXTURE" >$OUT/aether_type_init_paren_pass.out
if ! printf '7\n' | cmp -s - $OUT/aether_type_init_paren_pass.out; then
    echo "unexpected paren type init output" >&2
    cat $OUT/aether_type_init_paren_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$TYPE_METHOD_CONTRACTS_PASS_FIXTURE" >$OUT/aether_type_method_contracts_pass.out
printf 'circle=78.53981625\nrect=24.0\n' >$OUT/aether_type_method_contracts_expected.out
if ! cmp -s $OUT/aether_type_method_contracts_expected.out $OUT/aether_type_method_contracts_pass.out; then
    echo "unexpected type method contract output" >&2
    cat $OUT/aether_type_method_contracts_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$SELF_ALIAS_PASS_FIXTURE" >$OUT/aether_self_alias_pass.out
printf '41\n42\n' >$OUT/aether_self_alias_expected.out
if ! cmp -s $OUT/aether_self_alias_expected.out $OUT/aether_self_alias_pass.out; then
    echo "unexpected self alias output" >&2
    cat $OUT/aether_self_alias_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$SELF_MUTATION_PASS_FIXTURE" >$OUT/aether_self_mutation_pass.out
if ! printf '42\n' | cmp -s - $OUT/aether_self_mutation_pass.out; then
    echo "unexpected self mutation output" >&2
    cat $OUT/aether_self_mutation_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$METHOD_FIELD_INFERENCE_PASS_FIXTURE" >$OUT/aether_method_field_inference_pass.out
if ! printf '3\n' | cmp -s - $OUT/aether_method_field_inference_pass.out; then
    echo "unexpected method field inference output" >&2
    cat $OUT/aether_method_field_inference_pass.out >&2
    exit 1
fi
# Inferred object binding + statement-level `-> Void` method call: `let c = new
# Counter();` (no annotation) must resolve the pointer-backed receiver so `c.inc();`
# type-checks, matching `let c: Counter = ...`. Regression for "argument 1 to
# 'c.inc' expects type POINTER but got VOID" (inferred-let record type left UNKNOWN).
"$AETHER_BIN" --no-cache "$INFERRED_OBJECT_MUTATION_PASS_FIXTURE" >$OUT/aether_inferred_object_mutation_pass.out
if ! printf '42\n' | cmp -s - $OUT/aether_inferred_object_mutation_pass.out; then
    echo "unexpected inferred object mutation output (regression: inferred receiver POINTER/VOID)" >&2
    cat $OUT/aether_inferred_object_mutation_pass.out >&2
    exit 1
fi
# Bare object literal `T { f: v }` used as a general expression (array
# element, call argument), not just directly after `let x: T =`. Regression
# for "[SYN-001] Expected ']' to close array literal" on `[T{...}, T{...}]`.
"$AETHER_BIN" --no-cache "$ARRAY_RECORD_LITERAL_PASS_FIXTURE" >$OUT/aether_array_record_literal_pass.out
printf '3\n4\n9\n25\n2\n100\n' >$OUT/aether_array_record_literal_expected.out
if ! cmp -s $OUT/aether_array_record_literal_expected.out $OUT/aether_array_record_literal_pass.out; then
    echo "unexpected array-record-literal output (regression: object literal as a non-let-position expression)" >&2
    cat $OUT/aether_array_record_literal_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$SELF_CONDITION_METHOD_PASS_FIXTURE" >$OUT/aether_self_condition_method_pass.out
printf '35\nIN_STOCK\n' >$OUT/aether_self_condition_method_expected.out
if ! cmp -s $OUT/aether_self_condition_method_expected.out $OUT/aether_self_condition_method_pass.out; then
    echo "unexpected self condition method output" >&2
    cat $OUT/aether_self_condition_method_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$TEXT_FIELD_METHOD_PARAM_PASS_FIXTURE" >$OUT/aether_text_field_method_param_pass.out
printf 'true\nAlice\n150\n' >$OUT/aether_text_field_method_param_expected.out
if ! cmp -s $OUT/aether_text_field_method_param_expected.out $OUT/aether_text_field_method_param_pass.out; then
    echo "unexpected text field method parameter output" >&2
    cat $OUT/aether_text_field_method_param_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$TOON_JSON_HELPERS_PASS_FIXTURE" >$OUT/aether_toon_json_helpers_pass.out
if grep -qx "yyjson unavailable" $OUT/aether_toon_json_helpers_pass.out; then
    :
else
    printf 'Rea\n3\ntrue\ntrue false\ntrue true\ntrue true false\ntrue true false false\n' >$OUT/aether_toon_json_helpers_expected.out
    if ! cmp -s $OUT/aether_toon_json_helpers_expected.out $OUT/aether_toon_json_helpers_pass.out; then
        echo "unexpected TOON helper output" >&2
        cat $OUT/aether_toon_json_helpers_pass.out >&2
        exit 1
    fi
fi
"$AETHER_BIN" --no-cache "$TOON_HANDLE_HELPERS_PASS_FIXTURE" >$OUT/aether_toon_handle_helpers_pass.out
if grep -qx "yyjson unavailable" $OUT/aether_toon_handle_helpers_pass.out; then
    :
else
    printf '2\nBob\n2\n' >$OUT/aether_toon_handle_helpers_expected.out
    if ! cmp -s $OUT/aether_toon_handle_helpers_expected.out $OUT/aether_toon_handle_helpers_pass.out; then
        echo "unexpected TOON handle helper output" >&2
        cat $OUT/aether_toon_handle_helpers_pass.out >&2
        exit 1
    fi
fi
"$AETHER_BIN" --no-cache "$TOON_VARIABLE_PARSE_PASS_FIXTURE" >$OUT/aether_toon_variable_parse_pass.out
if grep -qx "yyjson unavailable" $OUT/aether_toon_variable_parse_pass.out; then
    :
else
    printf 'Aether\n42\n' >$OUT/aether_toon_variable_parse_expected.out
    if ! cmp -s $OUT/aether_toon_variable_parse_expected.out $OUT/aether_toon_variable_parse_pass.out; then
        echo "unexpected TOON variable parse output" >&2
        cat $OUT/aether_toon_variable_parse_pass.out >&2
        exit 1
    fi
fi
"$AETHER_BIN" --no-cache "$HAS_TOON_ALIAS_PASS_FIXTURE" >$OUT/aether_has_toon_alias_pass.out
if ! printf 'toon-ready\n' | cmp -s - $OUT/aether_has_toon_alias_pass.out &&
   ! printf 'toon-missing\n' | cmp -s - $OUT/aether_has_toon_alias_pass.out; then
    echo "unexpected has_toon alias output" >&2
    cat $OUT/aether_has_toon_alias_pass.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_HANDLE_ARITH_FAIL_FIXTURE" >$OUT/aether_toon_handle_arith_fail.out 2>&1; then
    echo "expected TOON handle arithmetic failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "opaque TOON handle 'doc' cannot be used in arithmetic expressions" $OUT/aether_toon_handle_arith_fail.out; then
    echo "missing TOON handle arithmetic failure message" >&2
    cat $OUT/aether_toon_handle_arith_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_HANDLE_CROSS_ASSIGN_FAIL_FIXTURE" >$OUT/aether_toon_handle_cross_assign_fail.out 2>&1; then
    echo "expected TOON handle cross-assignment failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "cannot assign ToonDoc handle 'doc' to ToonNode binding" $OUT/aether_toon_handle_cross_assign_fail.out; then
    echo "missing TOON handle cross-assignment failure message" >&2
    cat $OUT/aether_toon_handle_cross_assign_fail.out >&2
    exit 1
fi
# The opaque cross-assign must carry [TOON-001] so --diagnostics-json feeds the
# code->guide repair loop (regression: this semantic family used to be uncoded).
if "$AETHER_BIN" --diagnostics-json --no-cache "$TOON_HANDLE_CROSS_ASSIGN_FAIL_FIXTURE" >$OUT/aether_toon_handle_cross_assign_json.out 2>&1; then
    echo "expected TOON handle cross-assignment diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"code":"TOON-001"' $OUT/aether_toon_handle_cross_assign_json.out; then
    echo "missing TOON-001 code on TOON handle cross-assignment (regression: uncoded semantic diagnostic?)" >&2
    cat $OUT/aether_toon_handle_cross_assign_json.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_HANDLE_KIND_DOC_AS_NODE_FAIL_FIXTURE" >$OUT/aether_toon_handle_kind_doc_as_node_fail.out 2>&1; then
    echo "expected TOON doc-as-node failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "call to 'toon_text_value' expects a ToonNode handle, but 'doc' is ToonDoc" $OUT/aether_toon_handle_kind_doc_as_node_fail.out; then
    echo "missing TOON doc-as-node failure message" >&2
    cat $OUT/aether_toon_handle_kind_doc_as_node_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_HANDLE_KIND_NODE_AS_DOC_FAIL_FIXTURE" >$OUT/aether_toon_handle_kind_node_as_doc_fail.out 2>&1; then
    echo "expected TOON node-as-doc failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "call to 'toon_close' expects a ToonDoc handle, but 'root' is ToonNode" $OUT/aether_toon_handle_kind_node_as_doc_fail.out; then
    echo "missing TOON node-as-doc failure message" >&2
    cat $OUT/aether_toon_handle_kind_node_as_doc_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_HANDLE_DECL_FAIL_DOC_TYPE_FIXTURE" >$OUT/aether_toon_handle_decl_fail_doc_type.out 2>&1; then
    echo "expected TOON doc declaration type failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "binding for 'doc' must use ToonDoc when initialized from 'toon_parse'" $OUT/aether_toon_handle_decl_fail_doc_type.out; then
    echo "missing TOON doc declaration type failure message" >&2
    cat $OUT/aether_toon_handle_decl_fail_doc_type.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_HANDLE_DECL_FAIL_NODE_TYPE_FIXTURE" >$OUT/aether_toon_handle_decl_fail_node_type.out 2>&1; then
    echo "expected TOON node declaration type failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "binding for 'root' must use ToonNode when initialized from 'toon_root'" $OUT/aether_toon_handle_decl_fail_node_type.out; then
    echo "missing TOON node declaration type failure message" >&2
    cat $OUT/aether_toon_handle_decl_fail_node_type.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_HANDLE_REASSIGN_FAIL_FIXTURE" >$OUT/aether_toon_handle_reassign_fail.out 2>&1; then
    echo "expected TOON handle reassignment failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "binding for 'current' must use ToonDoc when initialized from 'toon_parse'" $OUT/aether_toon_handle_reassign_fail.out; then
    echo "missing TOON handle reassignment failure message" >&2
    cat $OUT/aether_toon_handle_reassign_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_SCALAR_DECL_FAIL_TEXT_TYPE_FIXTURE" >$OUT/aether_toon_scalar_decl_fail_text_type.out 2>&1; then
    echo "expected TOON scalar declaration type failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "binding for 'wrong' must use Text when initialized from 'toon_get_text'" $OUT/aether_toon_scalar_decl_fail_text_type.out; then
    echo "missing TOON scalar declaration type failure message" >&2
    cat $OUT/aether_toon_scalar_decl_fail_text_type.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_SCALAR_REASSIGN_FAIL_FIXTURE" >$OUT/aether_toon_scalar_reassign_fail.out 2>&1; then
    echo "expected TOON scalar reassignment type failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "binding for 'enabled' must use Text when initialized from 'toon_get_text'" $OUT/aether_toon_scalar_reassign_fail.out; then
    echo "missing TOON scalar reassignment type failure message" >&2
    cat $OUT/aether_toon_scalar_reassign_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_SCALAR_CROSS_ASSIGN_FAIL_FIXTURE" >$OUT/aether_toon_scalar_cross_assign_fail.out 2>&1; then
    echo "expected TOON scalar cross-assignment failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "cannot assign Text binding 'name' to Bool binding 'enabled'" $OUT/aether_toon_scalar_cross_assign_fail.out; then
    echo "missing TOON scalar cross-assignment failure message" >&2
    cat $OUT/aether_toon_scalar_cross_assign_fail.out >&2
    exit 1
fi
# The scalar assignment mismatch must carry [TYPE-001] so --diagnostics-json
# feeds the code->guide repair loop (regression: used to be uncoded).
if "$AETHER_BIN" --diagnostics-json --no-cache "$TOON_SCALAR_CROSS_ASSIGN_FAIL_FIXTURE" >$OUT/aether_toon_scalar_cross_assign_json.out 2>&1; then
    echo "expected TOON scalar cross-assignment diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"code":"TYPE-001"' $OUT/aether_toon_scalar_cross_assign_json.out; then
    echo "missing TYPE-001 code on scalar cross-assignment (regression: uncoded semantic diagnostic?)" >&2
    cat $OUT/aether_toon_scalar_cross_assign_json.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_KEY_ARG_TYPE_FAIL_FIXTURE" >$OUT/aether_toon_key_arg_type_fail.out 2>&1; then
    echo "expected TOON key argument type failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "call to 'toon_get_text' expects a Text second argument, but 'badKey' is Int" $OUT/aether_toon_key_arg_type_fail.out; then
    echo "missing TOON key argument type failure message" >&2
    cat $OUT/aether_toon_key_arg_type_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_OBJECT_KEY_ARG_TYPE_FAIL_FIXTURE" >$OUT/aether_toon_object_key_arg_type_fail.out 2>&1; then
    echo "expected TOON object-key argument type failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "call to 'toon_key' expects a Text second argument, but 'badKey' is Bool" $OUT/aether_toon_object_key_arg_type_fail.out; then
    echo "missing TOON object-key argument type failure message" >&2
    cat $OUT/aether_toon_object_key_arg_type_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_INDEX_ARG_TYPE_FAIL_FIXTURE" >$OUT/aether_toon_index_arg_type_fail.out 2>&1; then
    echo "expected TOON index argument type failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "call to 'toon_at' expects a Int second argument, but 'badIndex' is Text" $OUT/aether_toon_index_arg_type_fail.out; then
    echo "missing TOON index argument type failure message" >&2
    cat $OUT/aether_toon_index_arg_type_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_PARSE_ARG_TYPE_FAIL_FIXTURE" >$OUT/aether_toon_parse_arg_type_fail.out 2>&1; then
    echo "expected TOON parse argument type failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "call to 'toon_parse' expects a Text or TOON first argument, but 'badPayload' is Int" $OUT/aether_toon_parse_arg_type_fail.out; then
    echo "missing TOON parse argument type failure message" >&2
    cat $OUT/aether_toon_parse_arg_type_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_PARSE_FILE_ARG_TYPE_FAIL_FIXTURE" >$OUT/aether_toon_parse_file_arg_type_fail.out 2>&1; then
    echo "expected TOON parse_file argument type failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "call to 'toon_parse_file' expects a Text first argument, but 'badPath' is Bool" $OUT/aether_toon_parse_file_arg_type_fail.out; then
    echo "missing TOON parse_file argument type failure message" >&2
    cat $OUT/aether_toon_parse_file_arg_type_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_SHAPE_SCALAR_DECL_FAIL_FIXTURE" >$OUT/aether_toon_shape_scalar_decl_fail.out 2>&1; then
    echo "expected TOON shape scalar declaration type failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "binding for 'wrongLen' must use Int when initialized from 'toon_len'" $OUT/aether_toon_shape_scalar_decl_fail.out; then
    echo "missing TOON length declaration type failure message" >&2
    cat $OUT/aether_toon_shape_scalar_decl_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_REAL_DECL_FAIL_FIXTURE" >$OUT/aether_toon_real_decl_fail.out 2>&1; then
    echo "expected TOON real declaration type failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "binding for 'wrong' must use Real when initialized from 'toon_get_real'" $OUT/aether_toon_real_decl_fail.out; then
    echo "missing TOON real declaration type failure message" >&2
    cat $OUT/aether_toon_real_decl_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_TYPE_DECL_FAIL_FIXTURE" >$OUT/aether_toon_type_decl_fail.out 2>&1; then
    echo "expected TOON type inspection declaration failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "binding for 'wrongType' must use Text when initialized from 'toon_type'" $OUT/aether_toon_type_decl_fail.out; then
    echo "missing TOON type() declaration type failure message" >&2
    cat $OUT/aether_toon_type_decl_fail.out >&2
    exit 1
fi
if ! grep -q "binding for 'wrongArr' must use Bool when initialized from 'toon_is_arr'" $OUT/aether_toon_type_decl_fail.out; then
    echo "missing TOON is_arr declaration type failure message" >&2
    cat $OUT/aether_toon_type_decl_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_PRESENCE_DECL_FAIL_FIXTURE" >$OUT/aether_toon_presence_decl_fail.out 2>&1; then
    echo "expected TOON presence declaration failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "binding for 'wrongKey' must use Bool when initialized from 'toon_has_key'" $OUT/aether_toon_presence_decl_fail.out; then
    echo "missing TOON has_key declaration type failure message" >&2
    cat $OUT/aether_toon_presence_decl_fail.out >&2
    exit 1
fi
if ! grep -q "binding for 'wrongIndex' must use Bool when initialized from 'toon_has_at'" $OUT/aether_toon_presence_decl_fail.out; then
    echo "missing TOON has_at declaration type failure message" >&2
    cat $OUT/aether_toon_presence_decl_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_DEFAULTS_DECL_FAIL_FIXTURE" >$OUT/aether_toon_defaults_decl_fail.out 2>&1; then
    echo "expected TOON defaults declaration failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "call to 'toon_get_int_or' expects a Int third argument, but 'fallbackText' is Text" $OUT/aether_toon_defaults_decl_fail.out; then
    echo "missing TOON int default fallback type failure message" >&2
    cat $OUT/aether_toon_defaults_decl_fail.out >&2
    exit 1
fi
if ! grep -q "binding for 'wrongFlag' must use Bool when initialized from 'toon_get_bool_or'" $OUT/aether_toon_defaults_decl_fail.out; then
    echo "missing TOON bool default declaration type failure message" >&2
    cat $OUT/aether_toon_defaults_decl_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$COST_ZERO_FAIL_FIXTURE" >$OUT/aether_cost_zero_fail.out 2>&1; then
    echo "expected @cost zero-budget failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "@cost budget must be greater than zero" $OUT/aether_cost_zero_fail.out; then
    echo "missing @cost zero-budget failure message" >&2
    cat $OUT/aether_cost_zero_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$COST_UNIT_FAIL_FIXTURE" >$OUT/aether_cost_unit_fail.out 2>&1; then
    echo "expected @cost unit failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "unsupported @cost unit 'ticks'" $OUT/aether_cost_unit_fail.out; then
    echo "missing @cost unit failure message" >&2
    cat $OUT/aether_cost_unit_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$COST_DETACHED_FAIL_FIXTURE" >$OUT/aether_cost_detached_fail.out 2>&1; then
    echo "expected detached @cost failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "@cost must annotate the next function declaration" $OUT/aether_cost_detached_fail.out; then
    echo "missing detached @cost failure message" >&2
    cat $OUT/aether_cost_detached_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$COST_DUPLICATE_FAIL_FIXTURE" >$OUT/aether_cost_duplicate_fail.out 2>&1; then
    echo "expected duplicate @cost failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "duplicate @cost annotation before function declaration" $OUT/aether_cost_duplicate_fail.out; then
    echo "missing duplicate @cost failure message" >&2
    cat $OUT/aether_cost_duplicate_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$CONTRACT_PRE_EMPTY_FAIL_FIXTURE" >$OUT/aether_contract_pre_empty_fail.out 2>&1; then
    echo "expected empty @pre failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "@pre requires an expression" $OUT/aether_contract_pre_empty_fail.out; then
    echo "missing empty @pre failure message" >&2
    cat $OUT/aether_contract_pre_empty_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$CONTRACT_POST_DETACHED_FAIL_FIXTURE" >$OUT/aether_contract_post_detached_fail.out 2>&1; then
    echo "expected detached @post failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "@post must annotate the next function declaration" $OUT/aether_contract_post_detached_fail.out; then
    echo "missing detached @post failure message" >&2
    cat $OUT/aether_contract_post_detached_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$CONTRACT_PURE_TRAILING_FAIL_FIXTURE" >$OUT/aether_contract_pure_trailing_fail.out 2>&1; then
    echo "expected trailing @pure syntax failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "@pure does not take arguments" $OUT/aether_contract_pure_trailing_fail.out; then
    echo "missing trailing @pure syntax failure message" >&2
    cat $OUT/aether_contract_pure_trailing_fail.out >&2
    exit 1
fi

# A broken contract prints its CON-001 line on stderr, never on stdout.
if "$AETHER_BIN" --no-cache "$CONTRACT_FAIL_PRE_FIXTURE" >$OUT/aether_contract_fail_pre.out 2>$OUT/aether_contract_fail_pre.err; then
    echo "expected precondition failure but program succeeded" >&2
    exit 1
fi
if ! grep -q ":[0-9]*: \[CON-001\] Aether @pre failed in inc: " $OUT/aether_contract_fail_pre.err; then
    echo "missing CON-001 precondition failure message on stderr" >&2
    cat $OUT/aether_contract_fail_pre.err >&2
    exit 1
fi
if grep -q "failed in inc" $OUT/aether_contract_fail_pre.out; then
    echo "precondition failure message leaked onto stdout" >&2
    cat $OUT/aether_contract_fail_pre.out >&2
    exit 1
fi

# A broken contract prints its CON-001 line on stderr, never on stdout.
if "$AETHER_BIN" --no-cache "$CONTRACT_FAIL_POST_FIXTURE" >$OUT/aether_contract_fail_post.out 2>$OUT/aether_contract_fail_post.err; then
    echo "expected postcondition failure but program succeeded" >&2
    exit 1
fi
if ! grep -q ":[0-9]*: \[CON-001\] Aether @post failed in inc: " $OUT/aether_contract_fail_post.err; then
    echo "missing CON-001 postcondition failure message on stderr" >&2
    cat $OUT/aether_contract_fail_post.err >&2
    exit 1
fi
if grep -q "failed in inc" $OUT/aether_contract_fail_post.out; then
    echo "postcondition failure message leaked onto stdout" >&2
    cat $OUT/aether_contract_fail_post.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$EFFECTS_FAIL_FIXTURE" >$OUT/aether_effects_fail.out 2>&1; then
    echo "expected effect-boundary failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "Aether effect error: call to 'writeln' requires an fx block" $OUT/aether_effects_fail.out; then
    echo "missing effect-boundary failure message" >&2
    cat $OUT/aether_effects_fail.out >&2
    exit 1
fi

# The effect fence is an AST check, so token layout cannot dodge it: a call
# with its open-paren on the NEXT line (which escaped the old per-line scan)
# still needs an fx block.
if "$AETHER_BIN" --no-cache "$FX_CROSS_LINE_CALL_FAIL_FIXTURE" >$OUT/aether_fx_cross_line_call_fail.out 2>&1; then
    echo "expected cross-line effect-boundary failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "\[FX-001\] Aether effect error: call to 'println' requires an fx block" $OUT/aether_fx_cross_line_call_fail.out; then
    echo "missing cross-line effect-boundary failure message" >&2
    cat $OUT/aether_fx_cross_line_call_fail.out >&2
    exit 1
fi

# ...and conversely, `fx` with its `{` on the NEXT line is a valid effect
# block (the old per-line scan rejected it with a spurious FX-001).
"$AETHER_BIN" --no-cache "$FX_BRACE_NEXT_LINE_PASS_FIXTURE" >$OUT/aether_fx_brace_next_line_pass.out 2>&1
printf 'brace on next line\n' >$OUT/aether_fx_brace_next_line_pass_expected.out
if ! cmp -s $OUT/aether_fx_brace_next_line_pass_expected.out $OUT/aether_fx_brace_next_line_pass.out; then
    echo "unexpected fx-brace-on-next-line output" >&2
    cat $OUT/aether_fx_brace_next_line_pass.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TASK_ALIAS_FAIL_FIXTURE" >$OUT/aether_task_alias_fail.out 2>&1; then
    echo "expected task alias effect-boundary failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "Aether effect error: call to 'task_spawn' requires an fx block" $OUT/aether_task_alias_fail.out; then
    echo "missing task alias effect-boundary failure message" >&2
    cat $OUT/aether_task_alias_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$SLEEP_ALIAS_FAIL_FIXTURE" >$OUT/aether_sleep_alias_fail.out 2>&1; then
    echo "expected sleep alias effect-boundary failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "Aether effect error: call to 'sleep' requires an fx block" $OUT/aether_sleep_alias_fail.out; then
    echo "missing sleep alias effect-boundary failure message" >&2
    cat $OUT/aether_sleep_alias_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$AI_ALIAS_FAIL_FIXTURE" >$OUT/aether_ai_alias_fail.out 2>&1; then
    echo "expected ai alias effect-boundary failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "Aether effect error: call to 'ai_chat' requires an fx block" $OUT/aether_ai_alias_fail.out; then
    echo "missing ai alias effect-boundary failure message" >&2
    cat $OUT/aether_ai_alias_fail.out >&2
    exit 1
fi

if [ "$HAS_OPENAI" = 1 ]; then
if env -u OPENAI_API_KEY "$AETHER_BIN" --no-cache "$RUNTIME_LINE_MAPPING_FAIL_FIXTURE" >$OUT/aether_runtime_line_mapping_fail.out 2>&1; then
    echo "expected runtime line-mapping failure but program succeeded" >&2
    exit 1
fi
# The engine's error names the Aether builtin (ai_chat), not OpenAIChatCompletions.
if ! grep -q "ai_chat requires an API key" $OUT/aether_runtime_line_mapping_fail.out; then
    echo "missing runtime openai failure message" >&2
    cat $OUT/aether_runtime_line_mapping_fail.out >&2
    exit 1
fi
# The runtime error echoes the source path the VM was handed (leading slash
# stripped); its directory is incidental to corpus location, so match the
# basename + line, not the dir prefix the umbrella baked in (Tests/aether/).
if ! grep -qE '(^|/)runtime_line_mapping_fail\.aether:4: ai_chat requires an API key via argument or OPENAI_API_KEY\.$' $OUT/aether_runtime_line_mapping_fail.out; then
    echo "missing plain-text runtime file/line prefix" >&2
    cat $OUT/aether_runtime_line_mapping_fail.out >&2
    exit 1
fi
if ! grep -q "\\[Error Location\\] Offset: " $OUT/aether_runtime_line_mapping_fail.out; then
    echo "missing runtime error location" >&2
    cat $OUT/aether_runtime_line_mapping_fail.out >&2
    exit 1
fi
if ! grep -q "Line: 4" $OUT/aether_runtime_line_mapping_fail.out; then
    echo "missing mapped runtime line number" >&2
    cat $OUT/aether_runtime_line_mapping_fail.out >&2
    exit 1
fi
if env -u OPENAI_API_KEY "$AETHER_BIN" --diagnostics-json --no-cache "$RUNTIME_LINE_MAPPING_FAIL_FIXTURE" >$OUT/aether_runtime_line_mapping_json.out 2>&1; then
    echo "expected runtime diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"phase":"runtime"' $OUT/aether_runtime_line_mapping_json.out; then
    echo "missing runtime diagnostics-json phase" >&2
    cat $OUT/aether_runtime_line_mapping_json.out >&2
    exit 1
fi
if ! grep -q '"kind":"runtime"' $OUT/aether_runtime_line_mapping_json.out; then
    echo "missing runtime diagnostics-json kind" >&2
    cat $OUT/aether_runtime_line_mapping_json.out >&2
    exit 1
fi
if ! grep -q '"file":"'"$RUNTIME_LINE_MAPPING_FAIL_FIXTURE"'"' $OUT/aether_runtime_line_mapping_json.out; then
    echo "missing runtime diagnostics-json file path" >&2
    cat $OUT/aether_runtime_line_mapping_json.out >&2
    exit 1
fi
if ! grep -q '"line":4' $OUT/aether_runtime_line_mapping_json.out; then
    echo "missing runtime diagnostics-json line number" >&2
    cat $OUT/aether_runtime_line_mapping_json.out >&2
    exit 1
fi
if ! grep -q 'ai_chat requires an API key' $OUT/aether_runtime_line_mapping_json.out; then
    echo "missing runtime diagnostics-json message" >&2
    cat $OUT/aether_runtime_line_mapping_json.out >&2
    exit 1
fi
if env -u OPENAI_API_KEY "$AETHER_BIN" --diagnostics-toon --no-cache "$RUNTIME_LINE_MAPPING_FAIL_FIXTURE" >$OUT/aether_runtime_line_mapping_toon.out 2>&1; then
    echo "expected runtime diagnostics-toon failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '^diagnostics\[1\]{severity,phase,kind,code,file,line,column,message,hint,raw}:$' $OUT/aether_runtime_line_mapping_toon.out; then
    echo "missing runtime diagnostics-toon header" >&2
    cat $OUT/aether_runtime_line_mapping_toon.out >&2
    exit 1
fi
if ! grep -q '"error","runtime","runtime","","'"$RUNTIME_LINE_MAPPING_FAIL_FIXTURE"'",4,null,"ai_chat requires an API key via argument or OPENAI_API_KEY\."' $OUT/aether_runtime_line_mapping_toon.out; then
    echo "missing runtime diagnostics-toon row" >&2
    cat $OUT/aether_runtime_line_mapping_toon.out >&2
    exit 1
fi
else
    echo "[skip] runtime_line_mapping_fail: OpenAI ext-builtin not present" >&2
fi

if "$AETHER_BIN" --no-cache "$PRINT_ALIAS_FAIL_FIXTURE" >$OUT/aether_print_alias_fail.out 2>&1; then
    echo "expected print alias effect-boundary failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "Aether effect error: call to 'println' requires an fx block" $OUT/aether_print_alias_fail.out; then
    echo "missing print alias effect-boundary failure message" >&2
    cat $OUT/aether_print_alias_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$INFERRED_LET_UNKNOWN_FAIL_FIXTURE" >$OUT/aether_inferred_let_unknown_fail.out 2>&1; then
    echo "expected inferred let rewrite failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "Aether declaration parser error: cannot infer the type of 'answer' from its initializer" $OUT/aether_inferred_let_unknown_fail.out; then
    echo "missing inferred let rewrite failure message" >&2
    cat $OUT/aether_inferred_let_unknown_fail.out >&2
    exit 1
fi
if ! grep -q "hint: add an explicit type: \`let answer: Text = tag + 1;\` (Text + a number builds a Text)." $OUT/aether_inferred_let_unknown_fail.out; then
    echo "missing inferred let rewrite failure hint" >&2
    cat $OUT/aether_inferred_let_unknown_fail.out >&2
    exit 1
fi
if "$AETHER_BIN" --diagnostics-json --no-cache "$INFERRED_LET_UNKNOWN_FAIL_FIXTURE" >$OUT/aether_inferred_let_unknown_json.out 2>&1; then
    echo "expected inferred let rewrite failure with diagnostics-json but program succeeded" >&2
    exit 1
fi
if ! grep -q '"phase":"parser"' $OUT/aether_inferred_let_unknown_json.out; then
    echo "missing diagnostics-json parser phase" >&2
    cat $OUT/aether_inferred_let_unknown_json.out >&2
    exit 1
fi
if ! grep -q '"kind":"declaration"' $OUT/aether_inferred_let_unknown_json.out; then
    echo "missing diagnostics-json declaration kind" >&2
    cat $OUT/aether_inferred_let_unknown_json.out >&2
    exit 1
fi
# The JSON kind is the label of "Aether <kind> parser error" (a hyphenated one
# too), and "parser" for a plain parser error. It used to be "par" for nearly
# every parser diagnostic: rea's kind test matched "par" inside "parser".
for kind_case in "diag/nested_fn_deep_fail:nested-fn" "diag/slashslash_divide_fail:slash-comment" "diag/slice_no_bounds_fail:parser"; do
    kind_fx="$TESTS_DIR/fx/${kind_case%%:*}.aether"
    kind_want="${kind_case##*:}"
    "$AETHER_BIN" --diagnostics-json --no-cache --no-run "$kind_fx" >$OUT/aether_json_kind.out 2>&1 || true
    if ! grep -q "\"kind\":\"$kind_want\"" $OUT/aether_json_kind.out; then
        echo "diagnostics-json kind for $kind_fx: expected $kind_want" >&2
        cat $OUT/aether_json_kind.out >&2
        exit 1
    fi
done
if ! grep -q '"file":"'"$INFERRED_LET_UNKNOWN_FAIL_FIXTURE"'"' $OUT/aether_inferred_let_unknown_json.out; then
    echo "missing diagnostics-json file path" >&2
    cat $OUT/aether_inferred_let_unknown_json.out >&2
    exit 1
fi
# The guide-pointer `help: see <CODE> ...` line is folded into the preceding
# diagnostic's hint by the collector (no separate junk entry), so the hint is
# the original text plus the folded guide pointer.
if ! grep -q '"hint":"add an explicit type: `let answer: Text = tag + 1;` (Text + a number builds a Text). See TYPE-001 in the Aether guide.' $OUT/aether_inferred_let_unknown_json.out; then
    echo "missing diagnostics-json hint (with folded help pointer)" >&2
    cat $OUT/aether_inferred_let_unknown_json.out >&2
    exit 1
fi
# Function-scoped binding tables: same-name locals in different functions each
# keep their own type (Real vs Int `v`, Text vs Int `tag`) and a local that
# shadows a global const leaves the global Text binding intact for later
# functions. Under the old program-flat tables this drew a false [TYPE-001] on
# sum_real and mis-typed `let b = label;` as Int (a hard compile error).
"$AETHER_BIN" --no-cache "$SCOPED_BINDINGS_PASS_FIXTURE" >$OUT/aether_scoped_bindings_pass.out
printf '42\nanswer\n2.5\n3\nscoped\n42\n' >$OUT/aether_scoped_bindings_expected.out
if ! cmp -s $OUT/aether_scoped_bindings_expected.out $OUT/aether_scoped_bindings_pass.out; then
    echo "unexpected scoped bindings output (regression: cross-function binding leakage / shadowed global not restored)" >&2
    cat $OUT/aether_scoped_bindings_pass.out >&2
    exit 1
fi
# The flip side: a name declared only inside another function must NOT feed
# inference. `let copy = secret;` has nothing in scope, so the parse fails with
# the coded cannot-infer diagnostic (previously the leaked Text entry typed it
# and the error surfaced later as an undefined global).
if "$AETHER_BIN" --no-cache "$SCOPED_BINDINGS_FAIL_FIXTURE" >$OUT/aether_scoped_bindings_fail.out 2>&1; then
    echo "expected scoped bindings failure but program succeeded (regression: another function's local leaked into inference)" >&2
    exit 1
fi
if ! grep -q "\[TYPE-001\] Aether declaration parser error: cannot infer the type of 'copy' from its initializer" $OUT/aether_scoped_bindings_fail.out; then
    echo "missing scoped bindings cannot-infer diagnostic" >&2
    cat $OUT/aether_scoped_bindings_fail.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$FUNCTION_MISSING_RETURN_TYPE_FAIL_FIXTURE" >$OUT/aether_function_missing_return_type_fail.out 2>&1; then
    echo "expected missing return type rewrite failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "Aether function parser error: functions must declare an explicit return type" $OUT/aether_function_missing_return_type_fail.out; then
    echo "missing function return type rewrite failure message" >&2
    cat $OUT/aether_function_missing_return_type_fail.out >&2
    exit 1
fi
if ! grep -q "hint: write \`fn helper(...) -> Void { ... }\`, or replace \`Void\` with the type it returns." $OUT/aether_function_missing_return_type_fail.out; then
    echo "missing function return type rewrite failure hint" >&2
    cat $OUT/aether_function_missing_return_type_fail.out >&2
    exit 1
fi
if "$AETHER_BIN" --diagnostics-json --no-cache "$FUNCTION_MISSING_RETURN_TYPE_FAIL_FIXTURE" >$OUT/aether_function_missing_return_type_json.out 2>&1; then
    echo "expected missing return type diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"phase":"parser"' $OUT/aether_function_missing_return_type_json.out; then
    echo "missing function diagnostics-json phase" >&2
    cat $OUT/aether_function_missing_return_type_json.out >&2
    exit 1
fi
if ! grep -q '"line":1' $OUT/aether_function_missing_return_type_json.out; then
    echo "missing function diagnostics-json line mapping" >&2
    cat $OUT/aether_function_missing_return_type_json.out >&2
    exit 1
fi
if ! grep -q '"code":"SYN-001"' $OUT/aether_function_missing_return_type_json.out; then
    echo "missing function diagnostics-json code" >&2
    cat $OUT/aether_function_missing_return_type_json.out >&2
    exit 1
fi
if ! grep -q '"message":"Aether function parser error: functions must declare an explicit return type\."' $OUT/aether_function_missing_return_type_json.out; then
    echo "missing function diagnostics-json message" >&2
    cat $OUT/aether_function_missing_return_type_json.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$FUNCTION_MISSING_VALUE_RETURN_FAIL_FIXTURE" >$OUT/aether_function_missing_value_return_fail.out 2>&1; then
    echo "expected missing value return rewrite failure but program succeeded" >&2
    exit 1
fi
# D39 (a): its body's last statement is a bare value, so FLOW-001 names the
# discarded value (before 2026-10-24 it was the generic fallthrough message).
if ! grep -q "\[FLOW-001\] Aether parser error: value computed and discarded; Aether has no implicit return." $OUT/aether_function_missing_value_return_fail.out; then
    echo "missing value return rewrite failure message" >&2
    cat $OUT/aether_function_missing_value_return_fail.out >&2
    exit 1
fi
if ! grep -q 'hint: write `ret <expr>;`' $OUT/aether_function_missing_value_return_fail.out; then
    echo "missing value return rewrite failure hint" >&2
    cat $OUT/aether_function_missing_value_return_fail.out >&2
    exit 1
fi
# FLOW-002: an empty `ret;` in a non-Void function (a return statement exists but
# supplies no value) is a coded diagnostic, distinct from the FLOW-001 fallthrough
# rule above -- the fix differs (give the return a value vs add a return).
if "$AETHER_BIN" --no-cache "$FUNCTION_EMPTY_RETURN_FAIL_FIXTURE" >$OUT/aether_function_empty_return_fail.out 2>&1; then
    echo "expected empty-return rewrite failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "Aether function parser error: return requires a value" $OUT/aether_function_empty_return_fail.out; then
    echo "missing empty-return rewrite failure message" >&2
    cat $OUT/aether_function_empty_return_fail.out >&2
    exit 1
fi
if "$AETHER_BIN" --diagnostics-json --no-cache "$FUNCTION_EMPTY_RETURN_FAIL_FIXTURE" >$OUT/aether_function_empty_return_json.out 2>&1; then
    echo "expected empty-return diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"code":"FLOW-002"' $OUT/aether_function_empty_return_json.out; then
    echo "missing empty-return diagnostics-json code FLOW-002" >&2
    cat $OUT/aether_function_empty_return_json.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$TYPE_FIELD_COMMA_FAIL_FIXTURE" >$OUT/aether_type_field_comma_fail.out 2>&1; then
    echo "expected type field comma rewrite failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "Aether type parser error: type fields must end with ';', not ','." $OUT/aether_type_field_comma_fail.out; then
    echo "missing type field comma rewrite failure message" >&2
    cat $OUT/aether_type_field_comma_fail.out >&2
    exit 1
fi
if ! grep -q "hint: write \`fieldName: Type;\` for each field inside a \`type\` block." $OUT/aether_type_field_comma_fail.out; then
    echo "missing type field comma rewrite failure hint" >&2
    cat $OUT/aether_type_field_comma_fail.out >&2
    exit 1
fi
if "$AETHER_BIN" --diagnostics-json --no-cache "$TYPE_FIELD_COMMA_FAIL_FIXTURE" >$OUT/aether_type_field_comma_json.out 2>&1; then
    echo "expected type field comma diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"line":2' $OUT/aether_type_field_comma_json.out; then
    echo "missing type field comma diagnostics-json line mapping" >&2
    cat $OUT/aether_type_field_comma_json.out >&2
    exit 1
fi
if ! grep -q '"code":"SYN-001"' $OUT/aether_type_field_comma_json.out; then
    echo "missing type field comma diagnostics-json code" >&2
    cat $OUT/aether_type_field_comma_json.out >&2
    exit 1
fi
if ! grep -q '"message":"Aether type parser error: type fields must end with ' $OUT/aether_type_field_comma_json.out; then
    echo "missing type field comma diagnostics-json message" >&2
    cat $OUT/aether_type_field_comma_json.out >&2
    exit 1
fi
# Constant record-field defaults (`field: Type = <const>`). The positive fixture
# exercises Int/Real/Text/Bool defaults, a construction-site override (which must
# win over the default), and an unset field keeping its default -- including a
# string override longer than the default (regression: a fixed-capacity default
# must not clamp the field) and an Int default in a Real field (int->real widen).
# The negatives are the FIELD-003 constant boundary and the TYPE-001 type
# mismatch, both coded so --diagnostics-json feeds the guide map.
"$AETHER_BIN" --no-cache "$TYPE_FIELD_DEFAULT_PASS_FIXTURE" >$OUT/aether_type_field_default_pass.out
printf '3\ndef\n9\nover\n1.5\non\n' >$OUT/aether_type_field_default_expected.out
if ! cmp -s $OUT/aether_type_field_default_expected.out $OUT/aether_type_field_default_pass.out; then
    echo "unexpected constant field default output (regression: defaults / override / unset / capacity)" >&2
    cat $OUT/aether_type_field_default_pass.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$TYPE_FIELD_DEFAULT_NONCONST_FAIL_FIXTURE" >$OUT/aether_type_field_default_nonconst_fail.out 2>&1; then
    echo "expected non-constant field default failure but program succeeded" >&2
    exit 1
fi
# Wording asserted deliberately: the old message said "set computed values at
# construction" and offered "a constant expression" as the remedy, while the
# check rejects a named const and any arithmetic over one -- neither computed,
# and the second being exactly what it suggested.
if ! grep -q "a field default must be a literal" $OUT/aether_type_field_default_nonconst_fail.out; then
    echo "missing non-constant field default failure message" >&2
    cat $OUT/aether_type_field_default_nonconst_fail.out >&2
    exit 1
fi
if "$AETHER_BIN" --diagnostics-json --no-cache "$TYPE_FIELD_DEFAULT_NONCONST_FAIL_FIXTURE" >$OUT/aether_type_field_default_nonconst_json.out 2>&1; then
    echo "expected non-constant field default diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"code":"FIELD-003"' $OUT/aether_type_field_default_nonconst_json.out; then
    echo "missing non-constant field default diagnostics-json code FIELD-003" >&2
    cat $OUT/aether_type_field_default_nonconst_json.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$TYPE_FIELD_DEFAULT_TYPE_MISMATCH_FAIL_FIXTURE" >$OUT/aether_type_field_default_type_mismatch_fail.out 2>&1; then
    echo "expected field default type-mismatch failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "field default value type mismatch" $OUT/aether_type_field_default_type_mismatch_fail.out; then
    echo "missing field default type-mismatch failure message" >&2
    cat $OUT/aether_type_field_default_type_mismatch_fail.out >&2
    exit 1
fi
if "$AETHER_BIN" --diagnostics-json --no-cache "$TYPE_FIELD_DEFAULT_TYPE_MISMATCH_FAIL_FIXTURE" >$OUT/aether_type_field_default_type_mismatch_json.out 2>&1; then
    echo "expected field default type-mismatch diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"code":"TYPE-001"' $OUT/aether_type_field_default_type_mismatch_json.out; then
    echo "missing field default type-mismatch diagnostics-json code TYPE-001" >&2
    cat $OUT/aether_type_field_default_type_mismatch_json.out >&2
    exit 1
fi
# Reserved-word collisions (broadest generative-testing gap): a field or method
# named after an Aether keyword or operator word must name the collision, not the
# bare "unexpected token in type body" / "expected function name" errors. The
# Rea lexer's type-name words (word/text/int/...) and its foreign keywords
# (join/match/class/...) are ordinary identifiers since 2026-09-05-1 -- see
# IDENTIFIER_FOREIGN_KEYWORDS_PASS_FIXTURE -- so the fixtures use `for` and `div`.
if "$AETHER_BIN" --no-cache "$RESERVED_FIELD_NAME_FAIL_FIXTURE" >$OUT/aether_reserved_field.out 2>&1; then
    echo "expected reserved field-name failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "'for' is a reserved keyword and cannot be used as a field name." $OUT/aether_reserved_field.out; then
    echo "missing reserved field-name collision message" >&2
    cat $OUT/aether_reserved_field.out >&2
    exit 1
fi
if "$AETHER_BIN" --diagnostics-json --no-cache "$RESERVED_FIELD_NAME_FAIL_FIXTURE" >$OUT/aether_reserved_field_json.out 2>&1; then
    echo "expected reserved field-name diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"line":2' $OUT/aether_reserved_field_json.out; then
    echo "missing reserved field-name diagnostics-json line mapping" >&2
    cat $OUT/aether_reserved_field_json.out >&2
    exit 1
fi
if ! grep -q '"code":"SYN-001"' $OUT/aether_reserved_field_json.out; then
    echo "missing reserved field-name diagnostics-json code" >&2
    cat $OUT/aether_reserved_field_json.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$RESERVED_METHOD_NAME_FAIL_FIXTURE" >$OUT/aether_reserved_method.out 2>&1; then
    echo "expected reserved method-name failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "'div' is a reserved operator word and cannot be used as a method name." $OUT/aether_reserved_method.out; then
    echo "missing reserved method-name collision message" >&2
    cat $OUT/aether_reserved_method.out >&2
    exit 1
fi
if "$AETHER_BIN" --diagnostics-json --no-cache "$RESERVED_METHOD_NAME_FAIL_FIXTURE" >$OUT/aether_reserved_method_json.out 2>&1; then
    echo "expected reserved method-name diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"line":3' $OUT/aether_reserved_method_json.out; then
    echo "missing reserved method-name diagnostics-json line mapping" >&2
    cat $OUT/aether_reserved_method_json.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$RESERVED_NEW_METHOD_FAIL_FIXTURE" >$OUT/aether_reserved_new.out 2>&1; then
    echo "expected reserved new-method failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "'new' is a reserved keyword (the object allocator) and cannot be used as a method name." $OUT/aether_reserved_new.out; then
    echo "missing reserved new-method collision message" >&2
    cat $OUT/aether_reserved_new.out >&2
    exit 1
fi
if ! grep -q "Aether has no constructor methods" $OUT/aether_reserved_new.out; then
    echo "missing reserved new-method constructor hint" >&2
    cat $OUT/aether_reserved_new.out >&2
    exit 1
fi
if "$AETHER_BIN" --diagnostics-json --no-cache "$DIAGNOSTIC_LINE_MAPPING_FAIL_FIXTURE" >$OUT/aether_diagnostic_line_mapping_json.out 2>&1; then
    echo "expected diagnostic line-mapping failure with diagnostics-json but program succeeded" >&2
    exit 1
fi
if ! grep -q '"file":"'"$DIAGNOSTIC_LINE_MAPPING_FAIL_FIXTURE"'"' $OUT/aether_diagnostic_line_mapping_json.out; then
    echo "missing mapped diagnostics-json file path" >&2
    cat $OUT/aether_diagnostic_line_mapping_json.out >&2
    exit 1
fi
if ! grep -q '"line":8' $OUT/aether_diagnostic_line_mapping_json.out; then
    echo "missing mapped diagnostics-json loop line" >&2
    cat $OUT/aether_diagnostic_line_mapping_json.out >&2
    exit 1
fi
if ! grep -q '"line":9' $OUT/aether_diagnostic_line_mapping_json.out; then
    echo "missing mapped diagnostics-json body line" >&2
    cat $OUT/aether_diagnostic_line_mapping_json.out >&2
    exit 1
fi
# Two records: line 8's `i` and line 9's (one per name and line since 2026-12-01-8).
if "$AETHER_BIN" --diagnostics-toon --no-cache "$DIAGNOSTIC_LINE_MAPPING_FAIL_FIXTURE" >$OUT/aether_diagnostic_line_mapping_toon.out 2>&1; then
    echo "expected diagnostic line-mapping failure with diagnostics-toon but program succeeded" >&2
    exit 1
fi
if ! grep -q '^diagnostics\[2\]{severity,phase,kind,code,file,line,column,message,hint,raw}:$' $OUT/aether_diagnostic_line_mapping_toon.out; then
    echo "missing diagnostics-toon header" >&2
    cat $OUT/aether_diagnostic_line_mapping_toon.out >&2
    exit 1
fi
if ! grep -q '"scope","SCOPE-001","'"$DIAGNOSTIC_LINE_MAPPING_FAIL_FIXTURE"'".*,8,null,"identifier '\''i'\'' not in scope\."' $OUT/aether_diagnostic_line_mapping_toon.out; then
    echo "missing diagnostics-toon mapped loop line" >&2
    cat $OUT/aether_diagnostic_line_mapping_toon.out >&2
    exit 1
fi
if ! grep -q '"scope","SCOPE-001","'"$DIAGNOSTIC_LINE_MAPPING_FAIL_FIXTURE"'".*,9,null,"identifier '\''i'\'' not in scope\."' $OUT/aether_diagnostic_line_mapping_toon.out; then
    echo "missing diagnostics-toon mapped body line" >&2
    cat $OUT/aether_diagnostic_line_mapping_toon.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$PURE_FAIL_EFFECTFUL_FIXTURE" >$OUT/aether_pure_fail_effectful.out 2>&1; then
    echo "expected purity failure for effectful builtin but program succeeded" >&2
    exit 1
fi
if ! grep -q "Aether purity error: pure function 'noisy' contains an fx block calling effectful builtin 'writeln'" $OUT/aether_pure_fail_effectful.out; then
    echo "missing purity failure for effectful builtin" >&2
    cat $OUT/aether_pure_fail_effectful.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$PURE_FAIL_NON_PURE_CALL_FIXTURE" >$OUT/aether_pure_fail_non_pure_call.out 2>&1; then
    echo "expected purity failure for non-pure call but program succeeded" >&2
    exit 1
fi
if ! grep -q "Aether purity error: pure function 'wrapper' cannot call non-pure function 'noisy'" $OUT/aether_pure_fail_non_pure_call.out; then
    echo "missing purity failure for non-pure call" >&2
    cat $OUT/aether_pure_fail_non_pure_call.out >&2
    exit 1
fi

# @pure functions may not contain fx blocks at all (guide rule): the block
# itself is rejected (ANN-001), independent of what it calls.
if "$AETHER_BIN" --no-cache "$PURE_CONTAINS_FX_FAIL_FIXTURE" >$OUT/aether_pure_contains_fx_fail.out 2>&1; then
    echo "expected purity failure for fx block in pure function but program succeeded" >&2
    exit 1
fi
if ! grep -q "\[ANN-001\] Aether purity error: pure function 'shout' contains an fx block" $OUT/aether_pure_contains_fx_fail.out; then
    echo "missing purity failure for fx block in pure function" >&2
    cat $OUT/aether_pure_contains_fx_fail.out >&2
    exit 1
fi

if ! "$AETHER_BIN" --no-cache "$IMPORT_MISSING_FAIL_FIXTURE" >$OUT/aether_import_missing_fail.out 2>&1; then
    echo "missing import fixture should succeed by default" >&2
    cat $OUT/aether_import_missing_fail.out >&2
    exit 1
fi
# D82: a `use` that is not found is reported by default; it used to be silent
# unless --verbose-compat, and the program's calls into it then failed with a
# bare SCOPE-001. The warning names what it looked for.
IMPORT_MISSING_WARNING="$IMPORT_MISSING_FAIL_FIXTURE:1: warning: [IMP-001] module 'definitely_missing_aether_module' not found: looked for 'definitely_missing_aether_module' and 'definitely_missing_aether_module.aether' beside this file, in the working directory and on the import path, so its names are not defined."
if ! grep -qxF "$IMPORT_MISSING_WARNING" $OUT/aether_import_missing_fail.out; then
    echo "missing default IMP-001 warning for a missing import" >&2
    cat $OUT/aether_import_missing_fail.out >&2
    exit 1
fi
if ! "$AETHER_BIN" --no-cache --verbose-compat "$IMPORT_MISSING_FAIL_FIXTURE" >$OUT/aether_import_missing_verbose.out 2>&1; then
    echo "missing import verbose-compat run should still succeed" >&2
    cat $OUT/aether_import_missing_verbose.out >&2
    exit 1
fi
if ! grep -qxF "$IMPORT_MISSING_WARNING" $OUT/aether_import_missing_verbose.out; then
    echo "missing verbose-compat warning for ignored import" >&2
    cat $OUT/aether_import_missing_verbose.out >&2
    exit 1
fi
if ! "$AETHER_BIN" --no-cache --diagnostics-json "$IMPORT_MISSING_FAIL_FIXTURE" >$OUT/aether_import_missing_json.out 2>&1; then
    echo "missing import diagnostics-json run should succeed" >&2
    cat $OUT/aether_import_missing_json.out >&2
    exit 1
fi
# A program that compiles keeps its warnings as records (2026-10-30-1); they
# were captured away, so this output used to be empty.
if ! grep -qF '{"severity":"warning","phase":"compile","kind":"generic","code":"IMP-001"' $OUT/aether_import_missing_json.out; then
    echo "missing import diagnostics-json should carry the IMP-001 warning record" >&2
    cat $OUT/aether_import_missing_json.out >&2
    exit 1
fi
if ! "$AETHER_BIN" --no-cache --diagnostics-toon "$IMPORT_MISSING_FAIL_FIXTURE" >$OUT/aether_import_missing_toon.out 2>&1; then
    echo "missing import diagnostics-toon run should succeed" >&2
    cat $OUT/aether_import_missing_toon.out >&2
    exit 1
fi
if ! grep -qF '"warning","compile","generic","IMP-001"' $OUT/aether_import_missing_toon.out ||
   ! grep -qF 'diagnostics[1]{severity' $OUT/aether_import_missing_toon.out; then
    echo "missing import diagnostics-toon should carry the IMP-001 warning row" >&2
    cat $OUT/aether_import_missing_toon.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$PAR_FAIL_NON_CALL_FIXTURE" >$OUT/aether_par_fail_non_call.out 2>&1; then
    echo "expected par rewrite failure for non-call statement but program succeeded" >&2
    exit 1
fi
if ! grep -q "Aether par parser error: only direct call statements are allowed inside par blocks" $OUT/aether_par_fail_non_call.out; then
    echo "missing par rewrite failure message" >&2
    cat $OUT/aether_par_fail_non_call.out >&2
    exit 1
fi
# PAR-002: the par-arity rule (only direct call statements inside par) is coded,
# distinct from the PAR-001 shared-record data race below.
if "$AETHER_BIN" --diagnostics-json --no-cache "$PAR_FAIL_NON_CALL_FIXTURE" >$OUT/aether_par_fail_non_call_json.out 2>&1; then
    echo "expected par non-call diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"code":"PAR-002"' $OUT/aether_par_fail_non_call_json.out; then
    echo "missing par non-call diagnostics-json code PAR-002" >&2
    cat $OUT/aether_par_fail_non_call_json.out >&2
    exit 1
fi
# TYPE-002 through --diagnostics-json. This fixture (`let s: Nope = new Nope();`
# then `s.go()`) once asserted FIELD-002: an unresolved receiver type used to
# survive semantic analysis, so the method call reached codegen and emitted the
# raw, uncoded "Compiler error: Unknown field 'Nope.go'.", which the collector
# backfilled to FIELD-002 via frontend inference. The unknown type name is now
# rejected outright as TYPE-002 (it was briefly SCOPE-001, 2026-08-11-2), so that
# route to an uncoded backend message is closed and the program fails earlier,
# with a code emitted at the site. What this fixture proves is that the coded
# diagnostic reaches --diagnostics-json with its code intact, which the repair
# loop depends on; the FIELD-002 JSON path is covered separately below.
if "$AETHER_BIN" --diagnostics-json --no-cache "$UNKNOWN_TYPE_ANNOTATION_JSON_FAIL_FIXTURE" >$OUT/aether_unknown_type_annotation_json.out 2>&1; then
    echo "expected unknown-type diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"code":"TYPE-002"' $OUT/aether_unknown_type_annotation_json.out; then
    echo "missing unknown-type diagnostics-json code TYPE-002" >&2
    cat $OUT/aether_unknown_type_annotation_json.out >&2
    exit 1
fi
# FIELD-002 must reach --diagnostics-json carrying its code too, so the repair
# loop sees FIELD-002 rather than code:null. The live path is rea's semantic
# check on a declared `type` (a receiver of an unknown type never gets that far
# any more); the uncoded-message inference rule stays in diagnostics.c as a
# backstop for any other raw codegen path that still emits one.
if "$AETHER_BIN" --diagnostics-json --no-cache "$FIELD_UNKNOWN_CODED_FAIL_FIXTURE" >$OUT/aether_field_unknown_json.out 2>&1; then
    echo "expected unknown-field diagnostics-json failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '"code":"FIELD-002"' $OUT/aether_field_unknown_json.out; then
    echo "missing unknown-field diagnostics-json code FIELD-002" >&2
    cat $OUT/aether_field_unknown_json.out >&2
    exit 1
fi

# An unknown type name must be rejected in EVERY annotation position, not just
# the `let v: T = ...` shape that pscal-core's var-decl path caught (it resolves a
# type specifier only when it is a bare AST_TYPE_REFERENCE directly under the
# decl). The array cases are the original report: the `[]` suffix wrapped the
# reference in an AST_ARRAY_TYPE, so the base name went unvalidated and a typo'd
# element type compiled clean. Each name appears once in the fixture, so each must
# produce exactly one TYPE-002 -- a count guards against the forward-declaration
# pre-pass's duplicate copy of every signature leaking back in.
if "$AETHER_BIN" --no-cache "$UNKNOWN_TYPE_ANNOTATION_FAIL_FIXTURE" >$OUT/aether_unknown_type_annotation.out 2>&1; then
    echo "expected TYPE-002 for unknown type annotations but program succeeded" >&2
    exit 1
fi
for missing in MissingField MissingParam MissingReturn MissingTupleItem MissingLet MissingScalar; do
    count=$(grep -c "\[TYPE-002\].*unknown type '$missing'" $OUT/aether_unknown_type_annotation.out || true)
    if [ "$count" != "1" ]; then
        echo "expected exactly 1 TYPE-002 for '$missing', got $count" >&2
        cat $OUT/aether_unknown_type_annotation.out >&2
        exit 1
    fi
done

# The same check must reach imported modules, which are separate ASTs the
# main-program walk never visits, and must attribute the diagnostic to the module
# file rather than the importer. Matched on basename: the reported path is
# cwd-relative for a module resolved beside its importer.
if "$AETHER_BIN" --no-cache "$UNKNOWN_MODULE_TYPE_FAIL_FIXTURE" >$OUT/aether_unknown_module_type.out 2>&1; then
    echo "expected TYPE-002 for an unknown type inside an imported module but program succeeded" >&2
    exit 1
fi
if ! grep -q "unknown_module_type_mod:6: \[TYPE-002\].*unknown type 'MissingInModule'" $OUT/aether_unknown_module_type.out; then
    echo "missing module-attributed TYPE-002 for an unknown type inside an imported module" >&2
    cat $OUT/aether_unknown_module_type.out >&2
    exit 1
fi

# D69: an imported module follows the importer's effect rules. The walk that
# enforces FX-001 and ANN-001 ran before modules were loaded, so a module could
# call println with no fx, a module's @pure export could call an effectful
# helper, and a @pure function could call an effectful export, all silently.
if "$AETHER_BIN" --no-cache "$MODULE_EFFECTS_FAIL_FIXTURE" >$OUT/aether_module_effects_fail.out 2>&1; then
    echo "expected FX-001/ANN-001 through an imported module but program succeeded (D69)" >&2
    exit 1
fi
for expected in \
    "module_effects_mod:9: \[FX-001\].*call to 'println' requires an fx block" \
    "module_effects_mod:14: \[ANN-001\].*pure function 'twice' cannot call non-pure function 'noisy'" \
    "module_effects_fail.aether:8: \[ANN-001\].*pure function 'compute' cannot call non-pure function 'note'"
do
    if ! grep -q "$expected" $OUT/aether_module_effects_fail.out; then
        echo "missing D69 diagnostic: $expected" >&2
        cat $OUT/aether_module_effects_fail.out >&2
        exit 1
    fi
done
if ! "$AETHER_BIN" --no-cache "$MODULE_EFFECTS_PASS_FIXTURE" >$OUT/aether_module_effects_pass.out 2>&1; then
    echo "module effects pass fixture failed (D69: fx stays local through a module)" >&2
    cat $OUT/aether_module_effects_pass.out >&2
    exit 1
fi
if [ "$(cat $OUT/aether_module_effects_pass.out)" != "$(printf 'note: hi\n14 1')" ]; then
    echo "module effects pass fixture printed the wrong output" >&2
    cat $OUT/aether_module_effects_pass.out >&2
    exit 1
fi
# aether_version() (D75 addition) is the text --version prints after "Version: ",
# without the build-provenance "latest tag" that only --version shows.
printf 'fn main() -> Void {\n    fx { println(aether_version()); }\n}\n' > $OUT/aether_version_probe.aether
av_got="$("$AETHER_BIN" --no-cache $OUT/aether_version_probe.aether 2>&1)"
av_want="$("$AETHER_BIN" --version | head -1 | sed -E 's/^.*Version: //; s/ \(latest tag: [^)]*\)$//; s/, latest tag: [^)]*\)$/)/')"
if [ "$av_got" != "$av_want" ]; then
    echo "aether_version() printed '$av_got', --version says '$av_want'" >&2
    exit 1
fi
# ...and ARR-001 (D8), against the module's own file.
if "$AETHER_BIN" --no-cache "$MODULE_ARR_PARAM_FAIL_FIXTURE" >$OUT/aether_module_arr_param_fail.out 2>&1; then
    echo "expected ARR-001 inside an imported module but program succeeded (D69)" >&2
    exit 1
fi
if ! grep -q "module_arr_param_mod:5: \[ARR-001\].*array parameter 'xs' has an element written here" $OUT/aether_module_arr_param_fail.out; then
    echo "missing module-attributed ARR-001 (D69)" >&2
    cat $OUT/aether_module_arr_param_fail.out >&2
    exit 1
fi

# TYPE-002: a type name that never resolves to a builtin or a declared `type`.
# Before this check the annotation simply lowered to an untyped slot that
# accepted any value, so a foreign or misspelled type name compiled, ran, and
# produced no diagnostic at all. Each spelling must be rejected, and the ones
# with a canonical Aether equivalent must name it -- the code alone does not
# tell a reader that `Double` is spelled `Real`.
if "$AETHER_BIN" --no-cache "$UNKNOWN_TYPE_NAME_FAIL_FIXTURE" >$OUT/aether_unknown_type_name_fail.out 2>&1; then
    echo "expected unknown type name failure but program succeeded (TYPE-002 regressed?)" >&2
    exit 1
fi
for expected in \
    "unknown type 'Double' in parameter 'x' of 'scale'; did you mean 'Real'?" \
    "unknown type 'Integer' in the return type of 'scale'; did you mean 'Int'?" \
    "unknown type 'Boolean' in parameter 'flag' of 'label'; did you mean 'Bool'?" \
    "unknown type 'Zorblatt' in the return type of 'label'" \
    "unknown type 'List' in the declaration of 'items' in 'main'" \
    "unknown type 'Map' in the declaration of 'lookup' in 'main'"
do
    if ! grep -qF "$expected" $OUT/aether_unknown_type_name_fail.out; then
        echo "missing TYPE-002 diagnostic: $expected" >&2
        cat $OUT/aether_unknown_type_name_fail.out >&2
        exit 1
    fi
done
if ! grep -q "\[TYPE-002\]" $OUT/aether_unknown_type_name_fail.out; then
    echo "unknown type name diagnostic is missing its TYPE-002 code" >&2
    cat $OUT/aether_unknown_type_name_fail.out >&2
    exit 1
fi
# Each function declaration reaches the checker twice (the parser emits a
# bodiless prototype beside the definition); one mistake must still be one
# diagnostic. Six bad names in the fixture, so six TYPE-002 lines exactly.
if [ "$(grep -c "\[TYPE-002\]" $OUT/aether_unknown_type_name_fail.out)" -ne 6 ]; then
    echo "expected exactly 6 TYPE-002 diagnostics (duplicate suppression regressed?)" >&2
    cat $OUT/aether_unknown_type_name_fail.out >&2
    exit 1
fi
# Rejecting the name at semantic time also keeps the backend's internal
# "makeValueForType called with unhandled type 0 (UNKNOWN_VAR_TYPE)" note --
# which carries no code and names nothing a reader can act on -- from ever
# reaching the user on this path.
if grep -q "makeValueForType" $OUT/aether_unknown_type_name_fail.out; then
    echo "internal makeValueForType warning leaked to the user for an unknown type" >&2
    cat $OUT/aether_unknown_type_name_fail.out >&2
    exit 1
fi

# `String` and `Float` are accepted alternate spellings of `Text` and `Real`;
# a program written entirely in them must run identically to the canonical one,
# and must interoperate with it (a Float value binds to a Real, and back).
"$AETHER_BIN" --no-cache "$TYPE_ALIAS_STRING_FLOAT_PASS_FIXTURE" >$OUT/aether_type_alias_string_float_pass.out
printf '3.00\naether!\n7\n' >$OUT/aether_type_alias_string_float_expected.out
if ! cmp -s $OUT/aether_type_alias_string_float_expected.out $OUT/aether_type_alias_string_float_pass.out; then
    echo "unexpected String/Float alias output" >&2
    cat $OUT/aether_type_alias_string_float_pass.out >&2
    exit 1
fi

# PAR-001: the same pointer-backed record passed to more than one par branch is a
# concurrent double-free at runtime (SIGABRT/SIGTRAP), silent today. It must be a
# compile-time diagnostic, not a crash.
if "$AETHER_BIN" --no-cache "$PAR_SHARED_RECORD_FAIL_FIXTURE" >$OUT/aether_par_shared_record_fail.out 2>&1; then
    echo "expected PAR-001 for a record shared across par branches but program succeeded" >&2
    exit 1
fi
if ! grep -q "\[PAR-001\] Aether par error: record 'a' is shared by more than one par branch" $OUT/aether_par_shared_record_fail.out; then
    echo "missing PAR-001 shared-record diagnostic" >&2
    cat $OUT/aether_par_shared_record_fail.out >&2
    exit 1
fi

# Two par branches calling the SAME tuple-returning function used to race on
# shared __aether_tuple_N_itemK globals (PAR-003, rejected at compile time).
# Tuple returns now lower to a record returned by value (VM deep-copies on
# every return), so each spawned call gets its own independent result and
# there is nothing left to race -- this must compile and run successfully.
# par branches only support bare direct-call statements (parseParBlock), so a
# spawned call's result can't be captured/joined here; this is a compile+run
# smoke test, not an output check (see par_shared_tuple_call_pass.aether).
if ! "$AETHER_BIN" --no-cache "$PAR_SHARED_TUPLE_CALL_PASS_FIXTURE" >$OUT/aether_par_shared_tuple_call_pass.out 2>&1; then
    echo "expected par-shared-tuple-call to compile and run successfully" >&2
    cat $OUT/aether_par_shared_tuple_call_pass.out >&2
    exit 1
fi

# A par branch whose target is defined below the ENCLOSING function used to be
# silently dropped: the forward-declaration pre-pass marks every top-level fn
# defined, so spawn codegen trusted a prototype's placeholder address and spawned
# an empty stub. Nothing printed, nothing was diagnosed, exit 0 -- so these must
# assert on output. Each branch writes into its own result record and the
# fixture prints after the join, so the whole output (stderr included) is
# compared exactly and a dropped branch prints "not run". The branches used to
# print for themselves, which made the line order vary and, under load, tore a
# line about 2.5% of the time; whole-line stdout from concurrent branches is
# checked on its own by par_stdout_lines_pass below. The expected output is a
# printf-style string, e.g. 'worker A\nworker B\n'.
expect_par_branches() {
    local label="$1" fixture="$2" out="$3" expected="$4"
    if ! "$AETHER_BIN" --no-cache "$fixture" >"$out" 2>&1; then
        echo "expected $label to compile and run successfully" >&2
        cat "$out" >&2
        exit 1
    fi
    if ! printf '%b' "$expected" | cmp -s - "$out"; then
        echo "$label: unexpected output (a par branch that did not run prints 'not run')" >&2
        cat "$out" >&2
        exit 1
    fi
}

# Both targets below main.
expect_par_branches "par-forward-target" "$PAR_FORWARD_TARGET_PASS_FIXTURE" \
    $OUT/aether_par_forward_target_pass.out 'worker A\nworker B\n'
# One target above main, one below: resolution is per branch, not per block.
expect_par_branches "par-forward-target-mixed" "$PAR_FORWARD_TARGET_MIXED_PASS_FIXTURE" \
    $OUT/aether_par_forward_target_mixed_pass.out 'worker A\nworker B\n'
# par inside a helper, targets below that helper but above main: the boundary is
# the routine being compiled, not main.
expect_par_branches "par-forward-target-nested" "$PAR_FORWARD_TARGET_NESTED_PASS_FIXTURE" \
    $OUT/aether_par_forward_target_nested_pass.out 'worker A\nworker B\n'
# Branches WITH arguments take the other spawn codegen path (address as a constant
# + CALL_HOST rather than an inline THREAD_CREATE operand); it was broken too.
expect_par_branches "par-forward-target-args" "$PAR_FORWARD_TARGET_ARGS_PASS_FIXTURE" \
    $OUT/aether_par_forward_target_args_pass.out 'worker A 1\nworker B 2\n'

# Whole-line stdout from concurrent par branches: four branches each print 200
# multi-argument lines directly. Branch order is free, so the sorted lines are
# compared. pscal-core's vmBuiltinWrite holds the stream lock across one
# write/writeln call (W5-06), so a torn or merged line fails the run.
# AETHER_PAR_STDOUT_XFAIL=1 reports it as [xfail] instead, for testing against
# an engine older than that fix.
PAR_STDOUT_LINES_XFAIL="${AETHER_PAR_STDOUT_XFAIL:-0}"
"$AETHER_BIN" --no-cache "$PAR_STDOUT_LINES_PASS_FIXTURE" >$OUT/aether_par_stdout_lines_pass.out
for tag in A B C D; do
    i=0
    while [ "$i" -lt 200 ]; do
        printf 'branch %s line %d of 200\n' "$tag" "$i"
        i=$((i + 1))
    done
done | LC_ALL=C sort >$OUT/aether_par_stdout_lines_expected.out
if ! LC_ALL=C sort $OUT/aether_par_stdout_lines_pass.out | cmp -s - $OUT/aether_par_stdout_lines_expected.out; then
    if [ "$PAR_STDOUT_LINES_XFAIL" = 1 ]; then
        echo "[xfail] par_stdout_lines_pass: par branches tore or merged stdout lines (expected until vmBuiltinWrite is line-atomic)" >&2
    else
        echo "par branches tore or merged stdout lines (vmBuiltinWrite must hold the stream lock for a whole write/writeln)" >&2
        LC_ALL=C sort $OUT/aether_par_stdout_lines_pass.out | diff $OUT/aether_par_stdout_lines_expected.out - | head -20 >&2 || true
        exit 1
    fi
elif [ "$PAR_STDOUT_LINES_XFAIL" = 1 ]; then
    echo "[xpass] par_stdout_lines_pass: no torn line this run; if vmBuiltinWrite is line-atomic now, set PAR_STDOUT_LINES_XFAIL to 0" >&2
fi

# A name that a module looks for in itself and doesn't have: an error with its file and
# line. It was status 1 without a message.
if "$AETHER_BIN" --no-cache "$MODULE_OWN_UNKNOWN_FAIL_FIXTURE" >$OUT/aether_module_own_unknown_fail.out 2>&1; then
    echo "expected SCOPE-001 for a module's own unknown name but program succeeded" >&2
    exit 1
fi
if ! grep -q "Counter.aether:3: \[SCOPE-001\] identifier 'Counter.first' not in scope" $OUT/aether_module_own_unknown_fail.out; then
    echo "missing SCOPE-001 for a name that a module doesn't have" >&2
    cat $OUT/aether_module_own_unknown_fail.out >&2
    exit 1
fi

# SCOPE-001: calling a method that is not defined on a record must fail at compile
# time (parser lowers recv.method() to a Type.method global; aetherCheckMemberCalls
# verifies it exists) rather than as a late "Undefined global variable" at runtime.
if "$AETHER_BIN" --no-cache "$METHOD_UNDEFINED_FAIL_FIXTURE" >$OUT/aether_method_undefined_fail.out 2>&1; then
    echo "expected SCOPE-001 for an undefined method but program succeeded" >&2
    exit 1
fi
if ! grep -q "\[SCOPE-001\] Aether method error: method 'distance' is not defined on type 'Point'" $OUT/aether_method_undefined_fail.out; then
    echo "missing SCOPE-001 undefined-method diagnostic" >&2
    cat $OUT/aether_method_undefined_fail.out >&2
    exit 1
fi

# SYN-001 backstop: an unparseable top-level construct must never exit non-zero
# with empty stderr (the worst case for the repair loop). The silent-failure
# backstop guarantees a coded diagnostic anchored where parsing stalled.
if "$AETHER_BIN" --no-cache "$UNKNOWN_CONSTRUCT_FAIL_FIXTURE" >$OUT/aether_unknown_construct_fail.out 2>&1; then
    echo "expected SYN-001 for an unparseable construct but program succeeded" >&2
    exit 1
fi
# Accept either the parser's own anchored diagnostic ("Aether parser rewrite
# error", emitted since the block parser stopped tolerating stalled statements)
# or the silent-failure backstop's wording ("Aether syntax error"); both are
# coded SYN-001 and anchored where parsing stalled.
if ! grep -q "\[SYN-001\] Aether \(syntax\|parser\) error:" $OUT/aether_unknown_construct_fail.out; then
    echo "missing SYN-001 backstop diagnostic (silent parse failure regressed)" >&2
    cat $OUT/aether_unknown_construct_fail.out >&2
    exit 1
fi
if ! [ -s $OUT/aether_unknown_construct_fail.out ]; then
    echo "backstop produced empty output for an unparseable construct" >&2
    exit 1
fi

# Missing closing delimiters are hard SYN-001 errors, never silently tolerated
# (regression: parseBlock/parseArgListEx used to consume-if-present, so an
# unclosed body at EOF or an unclosed call arg list parsed without error).
if "$AETHER_BIN" --no-cache "$UNCLOSED_BLOCK_FAIL_FIXTURE" >$OUT/aether_unclosed_block_fail.out 2>&1; then
    echo "expected unclosed-block failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "\[SYN-001\].*expected '}' to close block (opened at line 3)" $OUT/aether_unclosed_block_fail.out; then
    echo "missing unclosed-block SYN-001 diagnostic" >&2
    cat $OUT/aether_unclosed_block_fail.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$UNCLOSED_CALL_FAIL_FIXTURE" >$OUT/aether_unclosed_call_fail.out 2>&1; then
    echo "expected unclosed-call failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "\[SYN-001\].*expected ')' to close argument list" $OUT/aether_unclosed_call_fail.out; then
    echo "missing unclosed-call SYN-001 diagnostic" >&2
    cat $OUT/aether_unclosed_call_fail.out >&2
    exit 1
fi

# A range-loop bound like `0..5 && !stop` used to be parsed by the full
# expression grammar (parseExpr), which doesn't stop at `&&`/`||`, so the
# whole `5 && !stop` silently became the upper bound -- a Bool that coerced
# to 0/1, running the loop once instead of erroring or iterating as intended.
# Bounds are now parsed at additive precedence (parseAdd), so this must be a
# hard parser error (existing "expected '{' to open loop body" path, since
# parseAdd correctly stops at `5` and leaves `&&` unconsumed).
if "$AETHER_BIN" --no-cache "$LOOP_RANGE_BOOL_BOUND_FAIL_FIXTURE" >$OUT/aether_loop_range_bool_bound_fail.out 2>&1; then
    echo "expected loop-range Bool-bound failure but program succeeded" >&2
    cat $OUT/aether_loop_range_bool_bound_fail.out >&2
    exit 1
fi
if ! grep -q "\[SYN-001\].*expected '{' to open loop body" $OUT/aether_loop_range_bool_bound_fail.out; then
    echo "missing loop-range Bool-bound SYN-001 diagnostic" >&2
    cat $OUT/aether_loop_range_bool_bound_fail.out >&2
    exit 1
fi
# Fixed-size array types (Int[3]) are a single clear SYN-001 with the Int[]
# hint, and the type parser resyncs past the ']' so no unrelated downstream
# diagnostic appears (regression: consumed '[' then abandoned the stream).
if "$AETHER_BIN" --no-cache "$FIXED_SIZE_ARRAY_FAIL_FIXTURE" >$OUT/aether_fixed_size_array_fail.out 2>&1; then
    echo "expected fixed-size array failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "\[SYN-001\].*fixed-size array types are not supported" $OUT/aether_fixed_size_array_fail.out; then
    echo "missing fixed-size array SYN-001 diagnostic" >&2
    cat $OUT/aether_fixed_size_array_fail.out >&2
    exit 1
fi
if ! grep -q "hint: use \`Int\[\]\`" $OUT/aether_fixed_size_array_fail.out; then
    echo "missing fixed-size array dynamic-array hint" >&2
    cat $OUT/aether_fixed_size_array_fail.out >&2
    exit 1
fi
if [ "$(grep -c "\[SYN-001\]" $OUT/aether_fixed_size_array_fail.out)" != "1" ]; then
    echo "fixed-size array should produce exactly one SYN-001 (stream resync regressed)" >&2
    cat $OUT/aether_fixed_size_array_fail.out >&2
    exit 1
fi
# A print format spec whose ':' is not followed by a number is SYN-001
# (regression: parseWriteArg swallowed the ':' and misaligned the stream).
if "$AETHER_BIN" --no-cache "$WRITE_FORMAT_COLON_FAIL_FIXTURE" >$OUT/aether_write_format_colon_fail.out 2>&1; then
    echo "expected write-format colon failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "\[SYN-001\].*a print width is a number written in the call" $OUT/aether_write_format_colon_fail.out; then
    echo "missing write-format colon SYN-001 diagnostic" >&2
    cat $OUT/aether_write_format_colon_fail.out >&2
    exit 1
fi
# Direct recursion in a tuple-return fn used to be rejected at compile time
# (TUP-001: tuple returns lowered to per-slot globals, so a self-call
# corrupted its own results). Tuple returns now lower to a record returned by
# value (VM deep-copies on every return -- returnFromCall/copyRecord in
# pscal-core), so each call frame gets its own independent result: this now
# compiles and produces the correct accumulated values.
"$AETHER_BIN" --no-cache "$TUPLE_RECURSION_PASS_FIXTURE" >$OUT/aether_tuple_recursion_pass.out 2>&1
printf '3\n6\n' >$OUT/aether_tuple_recursion_expected.out
if ! cmp -s $OUT/aether_tuple_recursion_expected.out $OUT/aether_tuple_recursion_pass.out; then
    echo "unexpected tuple-recursion output" >&2
    cat $OUT/aether_tuple_recursion_pass.out >&2
    exit 1
fi
# Indirect recursion through tuple-returning functions (a() calls b() calls
# a()) is the same defect class one hop removed; same reentrant record-return
# fix applies, so this also now compiles and produces correct results.
"$AETHER_BIN" --no-cache "$TUPLE_INDIRECT_RECURSION_PASS_FIXTURE" >$OUT/aether_tuple_indirect_recursion_pass.out 2>&1
printf '2\n4\n' >$OUT/aether_tuple_indirect_recursion_expected.out
if ! cmp -s $OUT/aether_tuple_indirect_recursion_expected.out $OUT/aether_tuple_indirect_recursion_pass.out; then
    echo "unexpected indirect tuple-recursion output" >&2
    cat $OUT/aether_tuple_indirect_recursion_pass.out >&2
    exit 1
fi
# A tuple-returning function whose parameter list wraps across multiple lines
# used to fail to parse its `ret (a, b);` (regression: aetherRegisterTupleGlobals's
# raw-text pre-scan bounded its '(' params / '-> (...)' search to a single
# source line, so a wrapped signature never got its tuple signature
# registered, and `ret (...)` was misparsed as a plain parenthesized
# expression -- SYN-001 "expected ')' to close parenthesized expression").
"$AETHER_BIN" --no-cache "$TUPLE_MULTILINE_SIGNATURE_PASS_FIXTURE" >$OUT/aether_tuple_multiline_signature_pass.out 2>&1
printf '7.0\n12.0\n' >$OUT/aether_tuple_multiline_signature_expected.out
if ! cmp -s $OUT/aether_tuple_multiline_signature_expected.out $OUT/aether_tuple_multiline_signature_pass.out; then
    echo "unexpected multi-line-signature tuple-return output" >&2
    cat $OUT/aether_tuple_multiline_signature_pass.out >&2
    exit 1
fi
# ...while plain (non-tuple) direct recursion still parses and runs.
"$AETHER_BIN" --no-cache "$RECURSION_PASS_FIXTURE" >$OUT/aether_recursion_pass.out 2>&1
if ! printf '2432902008176640000\n' | cmp -s - $OUT/aether_recursion_pass.out; then
    echo "unexpected non-tuple recursion output" >&2
    cat $OUT/aether_recursion_pass.out >&2
    exit 1
fi
# Recursion through an Int/Int division (which boxes a Double at the
# division site, then retypes to the callee's Int64 param) must not crash --
# regression for the setTypeValue stale-box-bits bug fixed in pscal-core#6.
"$AETHER_BIN" --no-cache "$RET_RECURSION_PASS_FIXTURE" >$OUT/aether_ret_recursion_pass.out 2>&1
if ! printf '15\n' | cmp -s - $OUT/aether_ret_recursion_pass.out; then
    echo "unexpected ret-recursion (digit sum) output" >&2
    cat $OUT/aether_ret_recursion_pass.out >&2
    exit 1
fi
# `ret expr` must coerce to the declared return type like every other typed
# sink: a `-> Int` body ending in Int/Int division returns 24, not 24.0,
# and a `-> Real` body returning an Int promotes to 5.0 -- regression
# for the returnFromCall coercion gap fixed in pscal-core.
"$AETHER_BIN" --no-cache "$RET_INT_DIVISION_PASS_FIXTURE" >$OUT/aether_ret_int_division_pass.out 2>&1
printf 'mean = 24\npromoted = 5.0\n' >$OUT/aether_ret_int_division_expected.out
if ! cmp -s $OUT/aether_ret_int_division_expected.out $OUT/aether_ret_int_division_pass.out; then
    echo "unexpected ret int-division coercion output" >&2
    cat $OUT/aether_ret_int_division_pass.out >&2
    exit 1
fi

"$AETHER_BIN" --no-cache "$TOON_COMMENT_ARITH_PASS_FIXTURE" >$OUT/aether_toon_comment_arith_pass.out
if ! printf 'Ada\n' | cmp -s - $OUT/aether_toon_comment_arith_pass.out; then
    echo "missing TOON comment arithmetic pass output" >&2
    cat $OUT/aether_toon_comment_arith_pass.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$TOON_OBJECT_ROOT_ITER_FAIL_FIXTURE" >$OUT/aether_toon_object_root_iter_fail.out 2>&1; then
    echo "expected object-root iteration failure but program succeeded" >&2
    exit 1
fi
if ! grep -q '\[AETH-RUNTIME-TOON-GET-INDEX-ARRAY\]' $OUT/aether_toon_object_root_iter_fail.out; then
    echo "missing object-root iteration runtime code" >&2
    cat $OUT/aether_toon_object_root_iter_fail.out >&2
    exit 1
fi
if ! grep -q 'toon_at expects an array ToonNode, but got object\.' $OUT/aether_toon_object_root_iter_fail.out; then
    echo "missing object-root iteration type-aware runtime error" >&2
    cat $OUT/aether_toon_object_root_iter_fail.out >&2
    exit 1
fi
if ! grep -q 'extract its array field first, for example toon_key(root, "jobs")' $OUT/aether_toon_object_root_iter_fail.out; then
    echo "missing object-root iteration hint" >&2
    cat $OUT/aether_toon_object_root_iter_fail.out >&2
    exit 1
fi

"$AETHER_BIN" --no-cache "$TOON_NESTED_HELPERS_PASS_FIXTURE" >$OUT/aether_toon_nested_helpers_pass.out
if ! printf 'Ada 91\n' | cmp -s - $OUT/aether_toon_nested_helpers_pass.out; then
    echo "missing TOON nested helper pass output" >&2
    cat $OUT/aether_toon_nested_helpers_pass.out >&2
    exit 1
fi

# MStream is a first-class opaque handle type (MS-001): declarations,
# inference, and mstream_text -> Text extraction must run end to end.
"$AETHER_BIN" --no-cache "$MSTREAM_HANDLE_PASS_FIXTURE" >$OUT/aether_mstream_handle_pass.out
printf 'aether streams\nempty ok\n' >$OUT/aether_mstream_handle_expected.out
if ! cmp -s $OUT/aether_mstream_handle_expected.out $OUT/aether_mstream_handle_pass.out; then
    echo "unexpected MStream handle pass output" >&2
    cat $OUT/aether_mstream_handle_pass.out >&2
    exit 1
fi

# `let stream: Int = mstream_from_text(...)` must be a COMPILE-time MS-001,
# not the runtime VM crash "Cannot assign MEMORY_STREAM to integer".
if "$AETHER_BIN" --no-cache "$MSTREAM_DECL_INT_FAIL_FIXTURE" >$OUT/aether_mstream_decl_int_fail.out 2>&1; then
    echo "expected MStream Int-declaration failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "binding for 'stream' must use MStream when initialized from 'mstream_from_text'" $OUT/aether_mstream_decl_int_fail.out; then
    echo "missing MStream Int-declaration failure message" >&2
    cat $OUT/aether_mstream_decl_int_fail.out >&2
    exit 1
fi
if ! grep -q "MS-001" $OUT/aether_mstream_decl_int_fail.out; then
    echo "MStream Int-declaration diagnostic missing MS-001 code" >&2
    cat $OUT/aether_mstream_decl_int_fail.out >&2
    exit 1
fi
if grep -q "Cannot assign MEMORY_STREAM to integer" $OUT/aether_mstream_decl_int_fail.out; then
    echo "MStream Int-declaration crashed at runtime instead of failing at compile time" >&2
    cat $OUT/aether_mstream_decl_int_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$MSTREAM_HANDLE_ARITH_FAIL_FIXTURE" >$OUT/aether_mstream_handle_arith_fail.out 2>&1; then
    echo "expected MStream arithmetic failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "opaque MStream handle 's' cannot be used in arithmetic expressions" $OUT/aether_mstream_handle_arith_fail.out; then
    echo "missing MStream arithmetic failure message" >&2
    cat $OUT/aether_mstream_handle_arith_fail.out >&2
    exit 1
fi

if "$AETHER_BIN" --no-cache "$MSTREAM_CROSS_KIND_FAIL_FIXTURE" >$OUT/aether_mstream_cross_kind_fail.out 2>&1; then
    echo "expected MStream cross-kind declaration failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "binding for 'doc' must use MStream when initialized from 'mstream_new'" $OUT/aether_mstream_cross_kind_fail.out; then
    echo "missing MStream cross-kind declaration failure message" >&2
    cat $OUT/aether_mstream_cross_kind_fail.out >&2
    exit 1
fi

# Networking stays fx-gated: http_session() outside fx is FX-001.
if "$AETHER_BIN" --no-cache "$HTTP_SESSION_FX_FAIL_FIXTURE" >$OUT/aether_http_session_fx_fail.out 2>&1; then
    echo "expected httpsession fx failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "call to 'http_session' requires an fx block" $OUT/aether_http_session_fx_fail.out; then
    echo "missing httpsession fx failure message" >&2
    cat $OUT/aether_http_session_fx_fail.out >&2
    exit 1
fi
if ! grep -q "FX-001" $OUT/aether_http_session_fx_fail.out; then
    echo "httpsession fx diagnostic missing FX-001 code" >&2
    cat $OUT/aether_http_session_fx_fail.out >&2
    exit 1
fi

# Raw sockets are network effects too (they were unclassified, so all three
# of these used to pass): socketcreate() outside fx is FX-001, a @pure
# function may not call it, and --deny net stops it at run time.
if "$AETHER_BIN" --no-cache "$SOCKET_FX_FAIL_FIXTURE" >$OUT/aether_socket_fx_fail.out 2>&1; then
    echo "expected socketcreate fx failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "\[FX-001\].*call to 'socket_create' requires an fx block" $OUT/aether_socket_fx_fail.out; then
    echo "missing socketcreate FX-001 failure message" >&2
    cat $OUT/aether_socket_fx_fail.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$SOCKET_PURE_FAIL_FIXTURE" >$OUT/aether_socket_pure_fail.out 2>&1; then
    echo "expected @pure socketcreate failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "pure function 'openSocket' cannot call effectful builtin 'socket_create'" $OUT/aether_socket_pure_fail.out; then
    echo "missing @pure socketcreate purity failure message" >&2
    cat $OUT/aether_socket_pure_fail.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$SOCKET_EFFECTS_PASS_FIXTURE" >$OUT/aether_socket_effects_pass.out 2>&1
if ! cmp -s <(printf 'handle ok: true\n') $OUT/aether_socket_effects_pass.out; then
    echo "unexpected socket effects output" >&2
    cat $OUT/aether_socket_effects_pass.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache --deny net "$SOCKET_EFFECTS_PASS_FIXTURE" >$OUT/aether_socket_deny_net.out 2>&1; then
    echo "expected --deny net to stop socketcreate but program succeeded" >&2
    exit 1
fi
if ! grep -qF "[AETH-RUNTIME-DENIED] socket_create is denied by --deny net in this run" $OUT/aether_socket_deny_net.out; then
    echo "missing --deny net socketcreate denial message" >&2
    cat $OUT/aether_socket_deny_net.out >&2
    exit 1
fi

# A builtin handed to a thread is sandboxed too. The raw thread builtins were
# effects like their task_*/thread_* aliases (FX-001 outside fx); since
# 2026-12-01-2 the run-together spelling is D72's (`write task_queue(...)`), so
# it never reaches the effect check. --deny net stops a dnslookup queued on the
# pool or spawned as a task before it runs; both used to print the lookup
# under --deny net,proc.
if "$AETHER_BIN" --no-cache "$THREAD_RAW_FX_FAIL_FIXTURE" >$OUT/aether_thread_raw_fx_fail.out 2>&1; then
    echo "expected threadpoolsubmit failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "write \`task_queue(...)\`: builtin names are snake_case (D72)" $OUT/aether_thread_raw_fx_fail.out; then
    echo "missing threadpoolsubmit D72 failure message" >&2
    cat $OUT/aether_thread_raw_fx_fail.out >&2
    exit 1
fi
for thread_fixture in "$THREAD_POOL_DENY_PASS_FIXTURE" "$TASK_DENY_PASS_FIXTURE"; do
    if "$AETHER_BIN" --no-cache --deny net "$thread_fixture" >$OUT/aether_thread_deny_net.out 2>&1; then
        echo "expected --deny net to stop the threaded dnslookup in $thread_fixture" >&2
        cat $OUT/aether_thread_deny_net.out >&2
        exit 1
    fi
    if ! grep -qF "[AETH-RUNTIME-DENIED] dns_lookup is denied by --deny net in this run" $OUT/aether_thread_deny_net.out; then
        echo "missing threaded dnslookup denial message for $thread_fixture" >&2
        cat $OUT/aether_thread_deny_net.out >&2
        exit 1
    fi
done

# A user-declared top-level `fn swap` shadows the same-named, effectful PSCAL
# vm_builtin for FX-001 purposes: calling the user's OWN swap from outside any
# fx block must compile and run (previously misfired FX-001 on name alone).
"$AETHER_BIN" --no-cache "$SWAP_SHADOW_BUILTIN_PASS_FIXTURE" >$OUT/aether_swap_shadow_builtin_pass.out
printf '12345\n' >$OUT/aether_swap_shadow_builtin_expected.out
if ! cmp -s $OUT/aether_swap_shadow_builtin_expected.out $OUT/aether_swap_shadow_builtin_pass.out; then
    echo "unexpected swap-shadows-builtin bubble sort output" >&2
    cat $OUT/aether_swap_shadow_builtin_pass.out >&2
    exit 1
fi

# Without a user-declared `swap`, the real vm_builtin still requires fx: the
# shadowing fix must not blanket-suppress FX-001 for the builtin itself.
if "$AETHER_BIN" --no-cache "$SWAP_BUILTIN_UNSHADOWED_FAIL_FIXTURE" >$OUT/aether_swap_builtin_unshadowed_fail.out 2>&1; then
    echo "expected swap builtin fx failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "call to 'swap' requires an fx block" $OUT/aether_swap_builtin_unshadowed_fail.out; then
    echo "missing swap builtin fx failure message" >&2
    cat $OUT/aether_swap_builtin_unshadowed_fail.out >&2
    exit 1
fi
if ! grep -q "FX-001" $OUT/aether_swap_builtin_unshadowed_fail.out; then
    echo "swap builtin fx diagnostic missing FX-001 code" >&2
    cat $OUT/aether_swap_builtin_unshadowed_fail.out >&2
    exit 1
fi

# The documented HTTP + MStream shape must COMPILE on every build (curl-less
# builds fail only at runtime, so this is a --no-run check).
"$AETHER_BIN" --no-cache --no-run "$HTTP_MSTREAM_COMPILE_PASS_FIXTURE" >/dev/null

"$AETHER_BIN" --no-cache "$TOON_SINGLE_CHAR_KEY_PASS_FIXTURE" >$OUT/aether_toon_single_char_key_pass.out
if grep -qx "yyjson unavailable" $OUT/aether_toon_single_char_key_pass.out; then
    :
else
    printf 'true\nfalse\n3.5\n0.0\n' >$OUT/aether_toon_single_char_key_expected.out
    if ! cmp -s $OUT/aether_toon_single_char_key_expected.out $OUT/aether_toon_single_char_key_pass.out; then
        echo "unexpected TOON single-char key output" >&2
        cat $OUT/aether_toon_single_char_key_pass.out >&2
        exit 1
    fi
fi

# --- One-liner block expansion (SYN-001 fix): `if c { fx {...} ret; }` and
#     friends must parse and behave exactly like their multi-line form. ---
cat > $OUT/aether_oneliner_guard.aether <<'AETH'
fn main() -> Void {
    let x: Int = 5;
    if x > 3 { fx { println("big"); } ret; }
    fx { println("end"); }
    ret;
}
AETH
"$AETHER_BIN" --no-cache $OUT/aether_oneliner_guard.aether >$OUT/aether_oneliner_guard.out 2>&1
printf 'big\n' >$OUT/aether_oneliner_guard_expected.out
if ! cmp -s $OUT/aether_oneliner_guard_expected.out $OUT/aether_oneliner_guard.out; then
    echo "unexpected one-liner guard output" >&2
    cat $OUT/aether_oneliner_guard.out >&2
    exit 1
fi

cat > $OUT/aether_oneliner_ifelse.aether <<'AETH'
fn main() -> Void {
    let x: Int = 1;
    if x > 3 { fx { println("big"); } } else { fx { println("small"); } }
    ret;
}
AETH
"$AETHER_BIN" --no-cache $OUT/aether_oneliner_ifelse.aether >$OUT/aether_oneliner_ifelse.out 2>&1
printf 'small\n' >$OUT/aether_oneliner_ifelse_expected.out
if ! cmp -s $OUT/aether_oneliner_ifelse_expected.out $OUT/aether_oneliner_ifelse.out; then
    echo "unexpected one-liner if/else output" >&2
    cat $OUT/aether_oneliner_ifelse.out >&2
    exit 1
fi

# Error reported on a line *after* a one-liner must keep the original line
# number (the expansion maps every produced line back to the source line).
cat > $OUT/aether_oneliner_linemap.aether <<'AETH'
fn main() -> Void {
    let x: Int = 5;
    if x > 3 { ret; }
    writeln("oops");
    ret;
}
AETH
"$AETHER_BIN" --no-cache $OUT/aether_oneliner_linemap.aether >$OUT/aether_oneliner_linemap.out 2>&1 || true
if ! grep -q ':4: \[FX-001\]' $OUT/aether_oneliner_linemap.out; then
    echo "one-liner expansion shifted diagnostic line numbers" >&2
    cat $OUT/aether_oneliner_linemap.out >&2
    exit 1
fi

# One-liner condition with a toon_* capability call must still resolve.
cat > $OUT/aether_oneliner_toon.aether <<'AETH'
fn main() -> Void {
    if !has_toon() {
        fx { println("yyjson unavailable"); }
        ret;
    }
    let doc: ToonDoc = toon_parse("{\"v\":7}");
    let root: ToonNode = toon_root(doc);
    let item: ToonNode = toon_key(root, "v");
    let kind: Text = "other";
    if toon_is_int(item) { kind = "int"; }
    fx { println(kind); }
    toon_close(doc);
    ret;
}
AETH
"$AETHER_BIN" --no-cache $OUT/aether_oneliner_toon.aether >$OUT/aether_oneliner_toon.out 2>&1
if grep -qx "yyjson unavailable" $OUT/aether_oneliner_toon.out; then
    :
else
    printf 'int\n' >$OUT/aether_oneliner_toon_expected.out
    if ! cmp -s $OUT/aether_oneliner_toon_expected.out $OUT/aether_oneliner_toon.out; then
        echo "unexpected one-liner toon-condition output" >&2
        cat $OUT/aether_oneliner_toon.out >&2
        exit 1
    fi
fi

# One-liner body statements must reach the SAME specialized per-statement
# handlers the main rewrite loop applies, so a body needing one lowers exactly
# like its multi-line form. A tuple `ret (a, b);` inside a one-liner guard must
# hit translateTupleReturnLine (bare translateLine leaks `return (a, b);` ->
# SYN-001 Unexpected COMMA). The minmax(3, 7) call takes the one-liner branch.
cat > $OUT/aether_oneliner_tuple_ret.aether <<'AETH'
fn minmax(a: Int, b: Int) -> (Int, Int) {
    if a <= b { ret (a, b); }
    ret (b, a);
}
fn main() -> Void {
    let (lo, hi) = minmax(3, 7);
    fx {
        println(lo);
        println(hi);
    }
    ret;
}
AETH
"$AETHER_BIN" --no-cache $OUT/aether_oneliner_tuple_ret.aether >$OUT/aether_oneliner_tuple_ret.out 2>&1
printf '3\n7\n' >$OUT/aether_oneliner_tuple_ret_expected.out
if ! cmp -s $OUT/aether_oneliner_tuple_ret_expected.out $OUT/aether_oneliner_tuple_ret.out; then
    echo "unexpected one-liner tuple-return output" >&2
    cat $OUT/aether_oneliner_tuple_ret.out >&2
    exit 1
fi

# An array append (`xs = xs + [v];`) inside a one-liner loop body must hit
# translateArrayAppendLine, not bare translateLine (which leaks ARRAY + ARRAY ->
# runtime "Operands must be numbers").
cat > $OUT/aether_oneliner_array_append.aether <<'AETH'
fn main() -> Void {
    let squares: Int[] = [];
    loop i in 0..4 { squares = squares + [i * i]; }
    let count: Int = length(squares);
    fx { println("count = ", count); }
    ret;
}
AETH
"$AETHER_BIN" --no-cache $OUT/aether_oneliner_array_append.aether >$OUT/aether_oneliner_array_append.out 2>&1
printf 'count = 4\n' >$OUT/aether_oneliner_array_append_expected.out
if ! cmp -s $OUT/aether_oneliner_array_append_expected.out $OUT/aether_oneliner_array_append.out; then
    echo "unexpected one-liner array-append output" >&2
    cat $OUT/aether_oneliner_array_append.out >&2
    exit 1
fi

# Real socket* API end to end: same-process TCP client+server pair
# coordinated with par (listener created/bound/listening before the par
# block starts, so the client branch can't race a not-yet-listening server).
# socketaccept/socketreceive block the calling task until a peer shows up, so
# this runs in the background with a hard kill after 20s instead of a bare
# foreground call — a regression here should fail loudly, not hang the suite.
"$AETHER_BIN" --no-cache "$SOCKET_ECHO_PASS_FIXTURE" >$OUT/aether_socket_echo_pass.out 2>&1 &
socket_echo_pid=$!
socket_echo_waited=0
while kill -0 "$socket_echo_pid" 2>/dev/null; do
    sleep 1
    socket_echo_waited=$((socket_echo_waited + 1))
    if [ "$socket_echo_waited" -ge 20 ]; then
        kill -9 "$socket_echo_pid" 2>/dev/null
        echo "socket echo fixture hung past 20s (accept/receive blocked with no peer?)" >&2
        exit 1
    fi
done
if ! wait "$socket_echo_pid"; then
    echo "socket echo fixture exited non-zero" >&2
    cat $OUT/aether_socket_echo_pass.out >&2
    exit 1
fi
printf 'server got: ping\nclient got: pong\ndone\n' >$OUT/aether_socket_echo_expected.out
if ! cmp -s $OUT/aether_socket_echo_expected.out $OUT/aether_socket_echo_pass.out; then
    echo "unexpected socket echo output" >&2
    cat $OUT/aether_socket_echo_pass.out >&2
    exit 1
fi

# Sockets stay out of the --fx-record journal and run live on replay. When
# they were first classified as network effects they were journaled, and
# replay broke: a replayed socketcreate hands back a descriptor that was never
# opened, socketreceive (never substitutable) runs live against it, and the
# journal's one call order cannot follow the two par branches.
socket_journal="$(mktemp -t aether_socket_journal.XXXXXX)"
for fx_mode in record replay; do
    "$AETHER_BIN" --no-cache "--fx-$fx_mode" "$socket_journal" "$SOCKET_ECHO_PASS_FIXTURE" \
        >"$OUT/aether_socket_echo_$fx_mode.out" 2>&1 &
    socket_echo_pid=$!
    socket_echo_waited=0
    while kill -0 "$socket_echo_pid" 2>/dev/null; do
        sleep 1
        socket_echo_waited=$((socket_echo_waited + 1))
        if [ "$socket_echo_waited" -ge 20 ]; then
            kill -9 "$socket_echo_pid" 2>/dev/null
            rm -f "$socket_journal"
            echo "socket echo fixture hung past 20s under --fx-$fx_mode" >&2
            exit 1
        fi
    done
    if ! wait "$socket_echo_pid"; then
        rm -f "$socket_journal"
        echo "socket echo fixture exited non-zero under --fx-$fx_mode" >&2
        cat "$OUT/aether_socket_echo_$fx_mode.out" >&2
        exit 1
    fi
    if ! cmp -s $OUT/aether_socket_echo_expected.out "$OUT/aether_socket_echo_$fx_mode.out"; then
        rm -f "$socket_journal"
        echo "socket echo fixture did not run cleanly under --fx-$fx_mode" >&2
        cat "$OUT/aether_socket_echo_$fx_mode.out" >&2
        exit 1
    fi
done
rm -f "$socket_journal"

# File type end to end: assign/rewrite/writeln/close then reset/readln/eof/
# close then erase, using Aether's own `File` type (lowers to rea's `text`
# keyword / TYPE_FILE). Regression for "no file-content read/write API
# reachable from Aether's own type system" (docs/ideas_and_todo.md). Runs from
# $OUT: the fixture writes and erases a cwd-relative file, which must not land
# in the checkout or collide with a concurrent run of the same checkout.
(cd "$OUT" && "$AETHER_BIN" --no-cache "$TESTS_DIR/file_io_pass.aether") >$OUT/aether_file_io_pass.out
printf 'read 1: alpha\nread 2: beta\nbytes=11\nrenamed=true\ndeleted=true\nexists_after_erase=false\ndelete_again=false\n' >$OUT/aether_file_io_pass_expected.out
if ! cmp -s $OUT/aether_file_io_pass_expected.out $OUT/aether_file_io_pass.out; then
    echo "unexpected one-call file I/O output (write_file/append_file/read_lines/read_file/rename_file/delete_file)" >&2
    cat $OUT/aether_file_io_pass.out >&2
    exit 1
fi

# Legacy-method-call check must look before leaping: docs/ideas_and_todo.md
# "A top-level function named `<TypeName>_word` is unconditionally rejected,
# even when correctly declared". `db_open` is a real, unambiguous top-level
# fn -- the check used to fire on the underscore split alone (`db` matches
# `DB` case-insensitively) ahead of normal call resolution.
"$AETHER_BIN" --no-cache "$LEGACY_METHOD_CALL_SHADOW_PASS_FIXTURE" >$OUT/aether_legacy_method_call_shadow_pass.out
printf '42\n' >$OUT/aether_legacy_method_call_shadow_expected.out
if ! cmp -s $OUT/aether_legacy_method_call_shadow_expected.out $OUT/aether_legacy_method_call_shadow_pass.out; then
    echo "unexpected legacy-method-call shadow output (regression: TypeName_word fn rejected despite valid declaration)" >&2
    cat $OUT/aether_legacy_method_call_shadow_pass.out >&2
    exit 1
fi
# The flip side: an underscore-prefixed call in the same shape but with no
# matching declaration anywhere must still fail to compile -- fixing the
# check to look before leaping must not silently make genuine
# undefined-identifier errors disappear.
if "$AETHER_BIN" --no-cache "$LEGACY_METHOD_CALL_UNDEFINED_FAIL_FIXTURE" >$OUT/aether_legacy_method_call_undefined_fail.out 2>&1; then
    echo "expected legacy-method-call undefined failure but program succeeded" >&2
    cat $OUT/aether_legacy_method_call_undefined_fail.out >&2
    exit 1
fi
if ! grep -q "identifier 'db_missing' not in scope" $OUT/aether_legacy_method_call_undefined_fail.out; then
    echo "missing legacy-method-call undefined-identifier diagnostic" >&2
    cat $OUT/aether_legacy_method_call_undefined_fail.out >&2
    exit 1
fi

# `xs = xs + [items...]` must lower for an array literal of ANY length, not just
# exactly one element (docs/ideas_and_todo.md "`xs + [a, b]` / `arr1 + arr2`
# ... has no VM operator"). Covers a 2-element self-reassignment append, a
# 0-element (empty-literal) append as a no-op, and a `let` initializer append
# onto a different, already-declared array.
"$AETHER_BIN" --no-cache "$TESTS_DIR/dynamic_array_append_multi_pass.aether" >$OUT/aether_array_append_multi_pass.out
printf '3\n1\n2\n3\n0\n4\n10\n20\n30\n40\n' >$OUT/aether_array_append_multi_expected.out
if ! cmp -s $OUT/aether_array_append_multi_expected.out $OUT/aether_array_append_multi_pass.out; then
    echo "unexpected multi-element array append output" >&2
    cat $OUT/aether_array_append_multi_pass.out >&2
    exit 1
fi

# `target = src + other;` where `other` is an array-*valued expression* (not a
# literal) now lowers to real concatenation instead of falling through to a raw
# VM ARRAY+ARRAY op (docs/ideas_and_todo.md, same entry). Covers the
# self-reassignment idiom (`ys = ys + two;`) and confirms a call-valued RHS
# (`xs + makeArr()`) is evaluated exactly once (callCount == 1), not twice.
"$AETHER_BIN" --no-cache "$TESTS_DIR/dynamic_array_concat_pass.aether" >$OUT/aether_array_concat_pass.out
printf '3\na\nb\nc\n1\n3\n1\n100\n200\n' >$OUT/aether_array_concat_expected.out
if ! cmp -s $OUT/aether_array_concat_expected.out $OUT/aether_array_concat_pass.out; then
    echo "unexpected array concatenation output" >&2
    cat $OUT/aether_array_concat_pass.out >&2
    exit 1
fi

# The same array-valued-expression concatenation, but as a `let` initializer
# (`let zs: T[] = xs + ys;`) rather than a self-reassignment statement --
# confirms `xs` itself is untouched (concatenation copies, doesn't mutate the
# left operand) and the declaration path lowers this the same way parseStmt's
# buildArrayConcat does.
"$AETHER_BIN" --no-cache "$TESTS_DIR/dynamic_array_concat_let_pass.aether" >$OUT/aether_array_concat_let_pass.out
printf '4\n9\n1\n2\n3\n1\n' >$OUT/aether_array_concat_let_expected.out
if ! cmp -s $OUT/aether_array_concat_let_expected.out $OUT/aether_array_concat_let_pass.out; then
    echo "unexpected let-initializer array concatenation output" >&2
    cat $OUT/aether_array_concat_let_pass.out >&2
    exit 1
fi

# A method call chained onto another method call's RESULT (`f.self_ref().mkdir(...)`)
# must resolve the receiver type through the chain, not fall back to bare-name
# builtin matching (docs/ideas_and_todo.md "A method call chained onto another
# method call's result falls back to name-only builtin matching for FX-001").
# `mkdir` here is a user method on Foo that shares its name with an effectful
# PSCAL vm_builtin; calling it via a 2-deep and 3-deep chain outside any fx
# block must NOT trip FX-001, exactly like the direct `f.mkdir(...)` call.
"$AETHER_BIN" --no-cache "$TESTS_DIR/chained_method_call_shadow_builtin_pass.aether" >$OUT/aether_chained_method_call_shadow_builtin_pass.out
printf 'true\ntrue\ntrue\n' >$OUT/aether_chained_method_call_shadow_builtin_expected.out
if ! cmp -s $OUT/aether_chained_method_call_shadow_builtin_expected.out $OUT/aether_chained_method_call_shadow_builtin_pass.out; then
    echo "unexpected chained-method-call shadow-builtin output" >&2
    cat $OUT/aether_chained_method_call_shadow_builtin_pass.out >&2
    exit 1
fi

# `s[i]` (Text bracket indexing) produces a TYPE_WIDECHAR value that
# parse_int/parse_float/parse_bool/trim used to reject with "argument must be
# a string" even though println/+/copy() tolerated it fine (docs/ideas_and_todo.md
# "s[i]'s single-character result isn't accepted everywhere a Text is"). Covers
# ASCII indexing plus a multi-byte UTF-8 codepoint and a whitespace char trimmed
# to empty.
"$AETHER_BIN" --no-cache "$TESTS_DIR/text_index_char_builtins_pass.aether" >$OUT/aether_text_index_char_builtins_pass.out
printf '5\n5.0\nfalse\n5\n\xc3\xa9\n\n' >$OUT/aether_text_index_char_builtins_expected.out
if ! cmp -s $OUT/aether_text_index_char_builtins_expected.out $OUT/aether_text_index_char_builtins_pass.out; then
    echo "unexpected output for Text-index char passed into parse_int/parse_float/parse_bool/trim" >&2
    cat $OUT/aether_text_index_char_builtins_pass.out >&2
    exit 1
fi

# Bitwise/shift operators (docs/ideas_and_todo.md "Bitwise operations don't
# exist at all, despite `xor` being reserved as if they did"): `<<`, `>>`, `&`,
# `|`, `^`/`xor` now reach the existing SHL/SHR/AND/OR/XOR VM opcodes (rea
# already lexes/parses all of these; Aether's frontend just didn't expose
# them). Covers each operator's basic result, that `&&`/`||` short-circuit
# logic is unaffected, and the precedence ladder (add < shift < comparison <
# equality < & < ^ < | < && < ||) -- including a right-hand-side-of-`&&`
# expression that must parse all the way through the new bitwise layers
# instead of stopping at equality (a regression this feature could easily
# introduce: `&&`'s operand parser has to recurse through the new rungs, not
# just skip past them).
"$AETHER_BIN" --no-cache "$TESTS_DIR/bitwise_shift_ops_pass.aether" >$OUT/aether_bitwise_shift_ops_pass.out
printf '12\n3\n2\n7\n5\n5\nfalse\ntrue\ntrue\n6\ntrue\n3\n' >$OUT/aether_bitwise_shift_ops_expected.out
if ! cmp -s $OUT/aether_bitwise_shift_ops_expected.out $OUT/aether_bitwise_shift_ops_pass.out; then
    echo "unexpected bitwise/shift operator output" >&2
    cat $OUT/aether_bitwise_shift_ops_pass.out >&2
    exit 1
fi

# A non-Int operand to a shift operator must fail with a clear diagnostic. The
# parser deliberately does not re-validate operand types (see the comment above
# parseShift in ast_parser.c); a Text operand is the typed pass's TYPE-001
# (types.c ruleTextArithmetic), and the VM-level SHL/SHR type guard remains the
# safety net for operands the typed pass cannot type.
if "$AETHER_BIN" --no-cache "$TESTS_DIR/bitwise_shift_type_mismatch_fail.aether" >$OUT/aether_bitwise_shift_type_mismatch_fail.out 2>&1; then
    echo "expected bitwise/shift type-mismatch failure but program succeeded" >&2
    cat $OUT/aether_bitwise_shift_type_mismatch_fail.out >&2
    exit 1
fi
if ! grep -q '\[TYPE-001\].*`shl` needs numbers, but an operand is Text' $OUT/aether_bitwise_shift_type_mismatch_fail.out; then
    echo "missing shift type-mismatch diagnostic" >&2
    cat $OUT/aether_bitwise_shift_type_mismatch_fail.out >&2
    exit 1
fi

# Chained `else if` in if-EXPRESSION position (statement position already
# supported this; the expression form only accepted a single `else`).
"$AETHER_BIN" --no-cache "$TESTS_DIR/else_if_expression_pass.aether" >$OUT/aether_else_if_expression_pass.out
printf 'big\nmedium\nsmall\nnon-positive\n' >$OUT/aether_else_if_expression_expected.out
if ! cmp -s $OUT/aether_else_if_expression_expected.out $OUT/aether_else_if_expression_pass.out; then
    echo "unexpected else-if-in-expression output" >&2
    cat $OUT/aether_else_if_expression_pass.out >&2
    exit 1
fi

# Array slicing sugar `xs[a..b]`: half-open range, works as a let-binding
# initializer and directly as a call argument; does not disturb the source
# array (confirms it copies rather than aliasing).
"$AETHER_BIN" --no-cache "$TESTS_DIR/array_slice_pass.aether" >$OUT/aether_array_slice_pass.out
printf 'len=3\n20\n30\n40\nsum of xs[1..4] as direct arg=90\nxs[0] unaffected=10\n' >$OUT/aether_array_slice_expected.out
if ! cmp -s $OUT/aether_array_slice_expected.out $OUT/aether_array_slice_pass.out; then
    echo "unexpected array-slice output" >&2
    cat $OUT/aether_array_slice_pass.out >&2
    exit 1
fi

# Uniform array VALUE semantics regardless of construction style: a
# concat-built (dynamic) array used to ALIAS its source on `let`-assignment,
# plain `x = y;` assignment, and at the call boundary, while a literal-built
# (static) array copied -- and the ARR-001 warning text claimed value-copy for
# both. Covers both styles at both boundaries, both mutation directions, the
# `src + []` empty-append shape, and record-field stores/reads.
"$AETHER_BIN" --no-cache "$TESTS_DIR/array_value_semantics_pass.aether" >$OUT/aether_array_value_semantics_pass.out 2>/dev/null
printf 'let-snap lit=1 con=1\nlet-rev lit=2 con=2\ncall lit=1 con=1 rets=99,99\nstmt src=3 dst=55\nappend-empty src=1 dst=44\nfield src=1 field=22 read=2\n' >$OUT/aether_array_value_semantics_expected.out
if ! cmp -s $OUT/aether_array_value_semantics_expected.out $OUT/aether_array_value_semantics_pass.out; then
    echo "unexpected array-value-semantics output (array assignment/param aliased its source?)" >&2
    cat $OUT/aether_array_value_semantics_pass.out >&2
    exit 1
fi

# Array literal of records whose hidden `__array_literal_tmp` scratch local
# recycles a stack slot last used by an unrelated Int local in an earlier
# sibling scope. Regression for a spurious "Type mismatch: Cannot assign
# ARRAY to integer." (stale intlike type tag surviving in the recycled slot).
"$AETHER_BIN" --no-cache "$TESTS_DIR/array_literal_tmp_slot_pass.aether" >$OUT/aether_array_literal_tmp_slot_pass.out
printf '1\n1\na\n' >$OUT/aether_array_literal_tmp_slot_expected.out
if ! cmp -s $OUT/aether_array_literal_tmp_slot_expected.out $OUT/aether_array_literal_tmp_slot_pass.out; then
    echo "unexpected array-literal-tmp-slot output (regression: stale intlike type tag in recycled scratch slot)" >&2
    cat $OUT/aether_array_literal_tmp_slot_pass.out >&2
    exit 1
fi

# Array `+` in return position. Array concat lowers to setlength + an indexed
# copy loop -- statements, which need a statement position to splice into. A
# `let` provides one; a bare `ret` is an expression position, so the raw `+`
# used to reach the VM and die as "Got ARRAY and ARRAY". Covers the concat,
# append and empty-append shapes, a slice operand, value semantics, the @post
# variant, and confirms non-array `+` (Text/Int) is left alone.
"$AETHER_BIN" --no-cache "$TESTS_DIR/array_concat_return_pass.aether" >$OUT/aether_array_concat_return_pass.out
printf 'joined len=4 [1234]\nappended len=4 [1278]\nempty len=2 [12]\nsliced len=3 [239]\nguarded len=4 [1234]\nsrc len=2 [12]\ntext=abcd\nint=5\n' >$OUT/aether_array_concat_return_expected.out
if ! cmp -s $OUT/aether_array_concat_return_expected.out $OUT/aether_array_concat_return_pass.out; then
    echo "unexpected array-concat-in-return output (regression: array '+' reaching the VM from ret position?)" >&2
    cat $OUT/aether_array_concat_return_pass.out >&2
    exit 1
fi

# Chained array `+`: `a + b + c` and longer, in both declaration and `ret`
# position. Both lowerings used to peel exactly ONE operand and leave the rest
# as the initializer, so two terms worked and three or more left a raw array `+`
# for the VM ("Got ARRAY and ARRAY") -- which made the textbook
# `quicksort(less) + [pivot] + quicksort(greater)` impossible to write. Covers
# mixed literal/call operands, element ORDER, five terms, an empty literal
# mid-chain, two concats on one line (their temps used to collide by name), the
# `ret` position, and value semantics.
"$AETHER_BIN" --no-cache "$TESTS_DIR/array_concat_chain_pass.aether" >$OUT/aether_array_concat_chain_pass.out
printf 'mixed: 1 2 7 8 3\nfive len=5\nwithEmpty len=2\ncalls len=6\nfromRet len=5\nx[0] after mutating mixed =1\nprepend: 0 1 2\naround : 0 1 2 3\nselfdup: 1 2 1 2\n' >$OUT/aether_array_concat_chain_expected.out
if ! cmp -s $OUT/aether_array_concat_chain_expected.out $OUT/aether_array_concat_chain_pass.out; then
    echo "unexpected chained-array-concat output (regression: a + b + c reaching the VM?)" >&2
    cat $OUT/aether_array_concat_chain_pass.out >&2
    exit 1
fi

# A slice as a direct operand of array `+`. The slice hoists statements and the
# concat expands the declaration into a splice group; parseBlock only splices
# one level, so the concat group used to survive as a nested block and scope the
# declared variable away -- `let r: Int[] = a[1..3] + b;` then reported
# "[SCOPE-001] identifier 'r' not in scope" at every later use site.
"$AETHER_BIN" --no-cache "$TESTS_DIR/array_slice_concat_operand_pass.aether" >$OUT/aether_array_slice_concat_operand_pass.out
printf 'left len=4 [2378]\nright len=4 [7812]\nboth len=4 [1234]\nappended len=3 [239]\nleft-mut len=4 [99378]\na len=4 [1234]\n' >$OUT/aether_array_slice_concat_operand_expected.out
if ! cmp -s $OUT/aether_array_slice_concat_operand_expected.out $OUT/aether_array_slice_concat_operand_pass.out; then
    echo "unexpected slice-as-concat-operand output (regression: SCOPE-001 from a nested declaration-group splice?)" >&2
    cat $OUT/aether_array_slice_concat_operand_pass.out >&2
    exit 1
fi

# Text is 0-based, uniform with arrays: s[0] is the first character, s[a..b] is
# a half-open substring, copy()'s start is 0-based, pos() is 0-based with -1
# meaning absent. The `loop i in 0..length(s)` line is the point of the change:
# it used to error on s[0], and the "obvious" 1-based repair silently dropped
# the last character. Also covers multi-byte UTF-8 (indexed by codepoint, not
# byte), copy() clamping past the end, and a prefix match returning 0 rather
# than being confused with absent.
"$AETHER_BIN" --no-cache "$TESTS_DIR/text_zero_based_pass.aether" >$OUT/aether_text_zero_based_pass.out
printf 'len=11\nfirst=h last=d\nchars: h e l l o   w o r l d\nslice=[hello][world]\nempty-slice=[]\ncopy=[hello][world]\ncopy-clamped=[world]\npos-prefix=0\npos-mid=6\npos-absent=-1\npos-empty-haystack=-1\nutf8=hé slice=[hé] len=5\nfirstWord=[hello]\n' >$OUT/aether_text_zero_based_expected.out
if ! cmp -s $OUT/aether_text_zero_based_expected.out $OUT/aether_text_zero_based_pass.out; then
    echo "unexpected 0-based Text output (string index base / copy start / pos sentinel regressed?)" >&2
    diff $OUT/aether_text_zero_based_expected.out $OUT/aether_text_zero_based_pass.out >&2 || true
    exit 1
fi

# SCOPE-001 (D55): copy() is removed; on an array (or a Text) the hint names the
# slice form.
if "$AETHER_BIN" --no-cache "$TESTS_DIR/array_copy_fail.aether" >$OUT/aether_array_copy_fail.out 2>&1; then
    echo "expected SCOPE-001 for the removed copy() but program succeeded" >&2
    exit 1
fi
if ! grep -q "\[SCOPE-001\] Aether scope parser error: identifier 'copy' not in scope." $OUT/aether_array_copy_fail.out; then
    echo "missing SCOPE-001 for the removed copy()" >&2
    cat $OUT/aether_array_copy_fail.out >&2
    exit 1
fi
if ! grep -q "s\[a..b\]" $OUT/aether_array_copy_fail.out; then
    echo "SCOPE-001 for copy() lost its slice-form hint" >&2
    cat $OUT/aether_array_copy_fail.out >&2
    exit 1
fi

# BUILT-002: wrong argument count for a fixed-arity builtin. formatfloat(r, 0, 2)
# borrows the width slot from the println-only `r:0:prec` form; it used to reach
# the VM and fail with the uncoded runtime "FormatFloat expects (numeric [,
# integer precision])", so it sailed past a --no-run gate and only died once the
# line executed. Must now be a compile-time diagnostic -- assert under --no-run
# so a regression to runtime-only detection fails this lap.
if "$AETHER_BIN" --no-cache --no-run "$TESTS_DIR/builtin_arity_fail.aether" >$OUT/aether_builtin_arity_fail.out 2>&1; then
    echo "expected BUILT-002 for formatfloat(r, 0, 2) but compilation succeeded" >&2
    exit 1
fi
if ! grep -q "\[BUILT-002\] Aether builtin error: 'format_float' takes 1 to 2 arguments, but 3 were given." $OUT/aether_builtin_arity_fail.out; then
    echo "missing BUILT-002 arity diagnostic (regressed to the uncoded runtime FormatFloat error?)" >&2
    cat $OUT/aether_builtin_arity_fail.out >&2
    exit 1
fi
# ...and the table must not over-fire: every accepted arity still compiles and
# runs, including formatfloat's one-argument form (which its published signature
# does not advertise), and a user fn / method may shadow a table name freely.
"$AETHER_BIN" --no-cache "$TESTS_DIR/builtin_arity_pass.aether" >$OUT/aether_builtin_arity_pass.out
printf '87.46 87.456700 87.4567\n3 2 9\n65 B ell\n2 x\n7 true 2\n' >$OUT/aether_builtin_arity_expected.out
if ! cmp -s $OUT/aether_builtin_arity_expected.out $OUT/aether_builtin_arity_pass.out; then
    echo "unexpected builtin-arity output (BUILT-002 table rejecting a valid arity?)" >&2
    cat $OUT/aether_builtin_arity_pass.out >&2
    exit 1
fi
"$AETHER_BIN" --no-cache "$TESTS_DIR/builtin_arity_shadow_pass.aether" >$OUT/aether_builtin_arity_shadow_pass.out
if ! printf '9 92\n' | cmp -s - $OUT/aether_builtin_arity_shadow_pass.out; then
    echo "BUILT-002 table fired on a user-shadowed name (fn max / method min)" >&2
    cat $OUT/aether_builtin_arity_shadow_pass.out >&2
    exit 1
fi

# toon_parse_string: not a builtin. Models infer it from toon_parse_file's
# `_file` suffix (one trace even hallucinated a guide citation for it), so an
# alias normalizes it to toon_parse. Whole-identifier matching must leave the
# real toon_parse / toon_parse_file names alone. Accept the no-yyjson fallback.
# The second golden line is the canonical toon_parse call beside the alias.
"$AETHER_BIN" --no-cache "$TESTS_DIR/toon_parse_string_alias_pass.aether" >$OUT/aether_toon_parse_string_alias_pass.out
if ! printf 'Aether 42\ncanonical\n' | cmp -s - $OUT/aether_toon_parse_string_alias_pass.out &&
   ! printf 'toon unavailable\n' | cmp -s - $OUT/aether_toon_parse_string_alias_pass.out; then
    echo "unexpected toon_parse_string alias output (a missing 'canonical' line means the alias broke the canonical toon_parse call beside it)" >&2
    cat $OUT/aether_toon_parse_string_alias_pass.out >&2
    exit 1
fi

# An Aether `type` with methods carried across a `use "..."` import. The imported
# module is compiled as its own unit, and compileDefinedFunction used to prefix the
# enclosing module name onto every routine it compiled -- including class-mangled
# method names, producing "stackmod.stack.push" instead of the "stack.push" that the
# semantic pass registered and that emitVTables derives "<class>_vtable" from. The
# class's vtable was therefore emitted under the module's name (stackmod_vtable) while
# `new Stack()` still pointed at stack_vtable, and any dispatch died with "Runtime
# Error: Global 'stack_vtable' not found in symbol table." Exercises a Void method, a
# method calling a sibling method, a method calling a module-private function, and a
# same-file type with methods alongside the imported one. The second, cached run also
# guards the bytecode verifier's VOID/non-VOID RETURN rule for imported Void methods.
"$AETHER_BIN" --no-cache "$TESTS_DIR/imported_type_methods_pass.aether" >$OUT/aether_imported_type_methods_pass.out
printf 'depth=3\ntop=19\nlocal=1\n' >$OUT/aether_imported_type_methods_expected.out
if ! cmp -s $OUT/aether_imported_type_methods_expected.out $OUT/aether_imported_type_methods_pass.out; then
    echo "unexpected imported-type-methods output (imported type's vtable global regressed?)" >&2
    diff $OUT/aether_imported_type_methods_expected.out $OUT/aether_imported_type_methods_pass.out >&2 || true
    exit 1
fi
"$AETHER_BIN" "$TESTS_DIR/imported_type_methods_pass.aether" >/dev/null 2>&1 || true
"$AETHER_BIN" "$TESTS_DIR/imported_type_methods_pass.aether" >$OUT/aether_imported_type_methods_cached.out 2>&1
if ! cmp -s $OUT/aether_imported_type_methods_expected.out $OUT/aether_imported_type_methods_cached.out; then
    echo "unexpected cached imported-type-methods output (cache verifier rejecting Void methods?)" >&2
    diff $OUT/aether_imported_type_methods_expected.out $OUT/aether_imported_type_methods_cached.out >&2 || true
    exit 1
fi

# has_builtin must see CORE builtins, not only extended ones. Searching only the
# extended registry made the probe inverted: has_builtin("network",
# "SocketCreate") answered false on a build where socketcreate(0) works, so a
# guard written the obvious way skipped code that would have run. The last two
# assertions are the safety half -- a name that exists nowhere must stay false.
"$AETHER_BIN" --no-cache "$TESTS_DIR/has_builtin_core_pass.aether" >$OUT/aether_has_builtin_core.out 2>&1
printf 'core     = true\ncore2    = true\nextended = true\nabsent   = false\nempty    = false\n' >$OUT/aether_has_builtin_core_expected.out
if ! cmp -s $OUT/aether_has_builtin_core_expected.out $OUT/aether_has_builtin_core.out; then
    echo "has_builtin core-registry fallback regressed" >&2
    cat $OUT/aether_has_builtin_core.out >&2
    exit 1
fi

# readln must not alias: a Text filled by its out-parameter used to be mutated
# in place, so every earlier copy shared the StringObj and tracked later reads.
# Reading a file into an array gave N copies of the last line, silently. Runs
# from $OUT for the same reason as file_io_pass: it writes a cwd-relative file.
(cd "$OUT" && "$AETHER_BIN" --no-cache "$TESTS_DIR/readln_no_alias_pass.aether") >$OUT/aether_readln_alias.out 2>&1
printf 'one two three\none two three \n' >$OUT/aether_readln_alias_expected.out
if ! cmp -s $OUT/aether_readln_alias_expected.out $OUT/aether_readln_alias.out; then
    echo "a line read into a Text aliased a later one (in-place StringObj mutation regressed?)" >&2
    cat $OUT/aether_readln_alias.out >&2
    exit 1
fi

# FIELD-003 must reject a bare named const, not just an expression over one --
# that is the form the old wording positively invited.
cat > $OUT/aether_field_default_const.aether <<'AEEOF'
const MAX_SCORE: Int = 100;
type S { m: Int = MAX_SCORE; }
fn main() -> Void { ret; }
AEEOF
if "$AETHER_BIN" --no-cache --no-run $OUT/aether_field_default_const.aether >$OUT/aether_field_default_const.out 2>&1; then
    echo "expected FIELD-003 for a named-const field default" >&2
    exit 1
fi
if ! grep -q "A named const is NOT accepted" $OUT/aether_field_default_const.out; then
    echo "FIELD-003 hint no longer names the const case" >&2
    cat $OUT/aether_field_default_const.out >&2
    exit 1
fi

# ARR-002: a one-dimensional array indexed twice. The DP-table shape -- models
# declare `Int[]` and then write dp[i][j] -- which used to compile and die at
# runtime with an uncoded "Expected a pointer to an array for element access."
if "$AETHER_BIN" --no-cache --no-run "$TESTS_DIR/array_rank_2d_fail.aether" >$OUT/aether_array_rank.out 2>&1; then
    echo "expected ARR-002 for a 1-D array indexed twice" >&2
    exit 1
fi
if ! grep -q "\[ARR-002\].*'dp' is declared 'Int\[\]'" $OUT/aether_array_rank.out; then
    echo "missing ARR-002 rank diagnostic (regressed to the uncoded runtime error?)" >&2
    cat $OUT/aether_array_rank.out >&2
    exit 1
fi
if ! grep -q "Int\[\]\[\]" $OUT/aether_array_rank.out; then
    echo "ARR-002 lost its nested-array declaration hint" >&2
    cat $OUT/aether_array_rank.out >&2
    exit 1
fi
# ...and it must not fire on a real Int[][], on a slice (which lowers through a
# temp before the second index), or on Text indexing.
"$AETHER_BIN" --no-cache "$TESTS_DIR/array_rank_2d_pass.aether" >$OUT/aether_array_rank_ok.out 2>&1
if grep -q "ARR-002" $OUT/aether_array_rank_ok.out; then
    echo "ARR-002 false positive on a genuine nested array / slice / Text" >&2
    cat $OUT/aether_array_rank_ok.out >&2
    exit 1
fi
printf '2 99 3\n20 30 b\n' >$OUT/aether_array_rank_expected.out
if ! cmp -s $OUT/aether_array_rank_expected.out $OUT/aether_array_rank_ok.out; then
    echo "unexpected nested-array output" >&2
    cat $OUT/aether_array_rank_ok.out >&2
    exit 1
fi

# SCOPE-001 over TYPE-001: an inferred `let` calling a nonexistent name used to
# report "cannot infer the type of 'db'" and advise adding an annotation, which
# then surfaced a *different* code (SCOPE-001) -- so the two spellings of one
# mistake looked like unrelated problems and the hint appeared to cause the
# second. Both must now name the unknown callee.
if "$AETHER_BIN" --no-cache --no-run "$TESTS_DIR/unknown_callee_inferred_fail.aether" >$OUT/aether_unknown_callee.out 2>&1; then
    echo "expected SCOPE-001 for an inferred let calling a nonexistent builtin" >&2
    exit 1
fi
if ! grep -q "\[SCOPE-001\].*identifier 'open_database' not in scope" $OUT/aether_unknown_callee.out; then
    echo "unknown callee in an inferred let did not report SCOPE-001 (regressed to the misleading TYPE-001?)" >&2
    cat $OUT/aether_unknown_callee.out >&2
    exit 1
fi
# ...and the redirect must stay narrow: a real builtin with no inferable return
# type still deserves TYPE-001 and the annotate hint.
"$AETHER_BIN" --no-cache --no-run "$TESTS_DIR/unknown_callee_inferred_pass.aether" >$OUT/aether_known_callee.out 2>&1 || {
    echo "annotated call to a real builtin (socketcreate) failed to compile" >&2
    cat $OUT/aether_known_callee.out >&2
    exit 1
}

# NARROW-001: implicit Real -> Int truncation used to be completely silent in
# every position. A warning, not an error, so the program must still run.
"$AETHER_BIN" --no-cache "$TESTS_DIR/narrowing_warn_pass.aether" >$OUT/aether_narrowing_warn.out 2>&1
if [ "$(grep -c '\[NARROW-001\]' $OUT/aether_narrowing_warn.out)" != "8" ]; then
    echo "expected 8 NARROW-001 warnings (literal, user fn, builtin, arithmetic, division, parse_float, random(), assignment)" >&2
    cat $OUT/aether_narrowing_warn.out >&2
    exit 1
fi
if ! grep -q 'random() -- the no-argument form returns a Real' $OUT/aether_narrowing_warn.out; then
    echo "NARROW-001 lost the random() arity-specific explanation" >&2
    exit 1
fi
# ...and it must stay quiet on everything that only LOOKS like a narrowing: the
# resolved types lie here (min/max/clamp annotate REAL though they preserve
# operand type, Int / Int annotates REAL, an inferred let reads as integral
# during the pass), so a naive check fires on ordinary integer code.
"$AETHER_BIN" --no-cache "$TESTS_DIR/narrowing_quiet_pass.aether" >$OUT/aether_narrowing_quiet.out 2>&1
if grep -q '\[NARROW-001\]' $OUT/aether_narrowing_quiet.out; then
    echo "NARROW-001 false positive on non-narrowing code" >&2
    grep '\[NARROW-001\]' $OUT/aether_narrowing_quiet.out >&2
    exit 1
fi

# Random seeding. Every `par` branch used to draw an identical stream: rand_seed
# is _Thread_local and started at the constant 1 on every worker, while
# randomize() only ever seeded the calling thread. A parallel sampler therefore
# computed the same draws in each branch and reported a confidently wrong
# aggregate, silently.
"$AETHER_BIN" --no-cache "$TESTS_DIR/random_par_streams_pass.aether" >$OUT/aether_random_par_streams.out
if ! printf 'streams: independent\n' | cmp -s - $OUT/aether_random_par_streams.out; then
    echo "par branches drew the same random stream (per-thread seeding regressed?)" >&2
    cat $OUT/aether_random_par_streams.out >&2
    exit 1
fi
# ...and the fix must not cost reproducibility: with no randomize() call the
# base seed never moves, so two runs of the same program must match exactly.
"$AETHER_BIN" --no-cache "$TESTS_DIR/random_reproducible_pass.aether" >$OUT/aether_random_repro_a.out
"$AETHER_BIN" --no-cache "$TESTS_DIR/random_reproducible_pass.aether" >$OUT/aether_random_repro_b.out
if ! cmp -s $OUT/aether_random_repro_a.out $OUT/aether_random_repro_b.out; then
    echo "an unseeded run is no longer reproducible (per-thread seeding regressed?)" >&2
    diff $OUT/aether_random_repro_a.out $OUT/aether_random_repro_b.out >&2 || true
    exit 1
fi
# randomize() must move the sequence. time(NULL) alone has whole-second
# resolution, so two runs launched back to back replayed identically; the fix
# folds in microseconds. Retry once before failing -- this is the one assertion
# here that samples entropy rather than checking a fixed value.
random_seeded_differs() {
    "$AETHER_BIN" --no-cache "$TESTS_DIR/random_seeded_pass.aether" >$OUT/aether_random_seeded_a.out
    "$AETHER_BIN" --no-cache "$TESTS_DIR/random_seeded_pass.aether" >$OUT/aether_random_seeded_b.out
    ! cmp -s $OUT/aether_random_seeded_a.out $OUT/aether_random_seeded_b.out
}
if ! random_seeded_differs && ! random_seeded_differs; then
    echo "randomize() produced the same sequence twice (sub-second entropy regressed?)" >&2
    cat $OUT/aether_random_seeded_a.out >&2
    exit 1
fi

# TYPE-002, first stage: rea's scalar keywords (Char/Byte/Word/Str/...) and
# lowercase spellings of Aether's own types used as type names. rea's resolver
# accepts these case-insensitively, so before 2026-09-05-1 they slipped past
# the check and surfaced as an uncoded "identifier 'Char' not in scope" or, in
# parameter position, an internal makeValueForType warning. They are decided
# before module loading, so the coded diagnostic is the only output.
if "$AETHER_BIN" --no-cache "$UNKNOWN_TYPE_SCALAR_FAIL_FIXTURE" >$OUT/aether_unknown_type_scalar_fail.out 2>&1; then
    echo "expected scalar type-name failure but program succeeded (TYPE-002 stage 1 regressed?)" >&2
    exit 1
fi
for expected in \
    "unknown type 'Char' in parameter 'c' of 'f'; did you mean 'Text'?" \
    "unknown type 'Byte' in parameter 'b' of 'f'; did you mean 'Int'?" \
    "unknown type 'Word' in the return type of 'f'; did you mean 'Int'?" \
    "unknown type 'Str' in the declaration of 's' in 'main'; did you mean 'Text'?" \
    "unknown type 'int' in the declaration of 'i' in 'main'; did you mean 'Int'?" \
    "unknown type 'string' in the declaration of 't' in 'main'; did you mean 'Text'?"
do
    if ! grep -qF "$expected" $OUT/aether_unknown_type_scalar_fail.out; then
        echo "missing TYPE-002 (stage 1) diagnostic: $expected" >&2
        cat $OUT/aether_unknown_type_scalar_fail.out >&2
        exit 1
    fi
done
if [ "$(grep -c "\[TYPE-002\]" $OUT/aether_unknown_type_scalar_fail.out)" -ne 6 ]; then
    echo "expected exactly 6 TYPE-002 diagnostics for the scalar fixture" >&2
    cat $OUT/aether_unknown_type_scalar_fail.out >&2
    exit 1
fi
if grep -qE "makeValueForType|not in scope" $OUT/aether_unknown_type_scalar_fail.out; then
    echo "an uncoded backend message leaked past TYPE-002 stage 1" >&2
    cat $OUT/aether_unknown_type_scalar_fail.out >&2
    exit 1
fi

# `loop NAME in COLLECTION { }` over arrays, Text, nested arrays, TOON nodes,
# call-valued collections and slices, with `continue` and the `for` spelling.
"$AETHER_BIN" --no-cache "$LOOP_FOREACH_PASS_FIXTURE" >$OUT/aether_loop_foreach_pass.out
printf 'total=6 joined=ba qty=8 odds=2\nrev=cba cells=15 table00=1\nacc=27 ksum=6\n' >$OUT/aether_loop_foreach_expected.out
if ! cmp -s $OUT/aether_loop_foreach_expected.out $OUT/aether_loop_foreach_pass.out; then
    echo "unexpected foreach loop output" >&2
    cat $OUT/aether_loop_foreach_pass.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$LOOP_FOREACH_SCALAR_FAIL_FIXTURE" >$OUT/aether_loop_foreach_scalar_fail.out 2>&1; then
    echo "expected foreach-over-scalar failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "cannot iterate over a value of type Int" $OUT/aether_loop_foreach_scalar_fail.out; then
    echo "missing foreach-over-scalar diagnostic" >&2
    cat $OUT/aether_loop_foreach_scalar_fail.out >&2
    exit 1
fi
# `loop i in a..b step n`: literal, negative, run-time signed, with continue.
"$AETHER_BIN" --no-cache "$LOOP_STEP_PASS_FIXTURE" >$OUT/aether_loop_step_pass.out
printf '0 3 6 9 \n10 6 2 \n0 3 6 9 \n9 3 \n1 3 5 7 \n' >$OUT/aether_loop_step_expected.out
if ! cmp -s $OUT/aether_loop_step_expected.out $OUT/aether_loop_step_pass.out; then
    echo "unexpected stepped loop output" >&2
    cat $OUT/aether_loop_step_pass.out >&2
    exit 1
fi
# A nested `continue` advances only its own loop. The range/foreach lowering
# used to inject its counter step into inner loops' `continue`s as well, so
# range/range printed (0,0)(1,2)(2,0)(3,2) and neighbour counts were short.
"$AETHER_BIN" --no-cache "$LOOP_NESTED_CONTINUE_PASS_FIXTURE" >$OUT/aether_loop_nested_continue_pass.out
printf '(0,0)(0,2)(1,0)(1,2)(2,0)(2,2)\n0:1 0:3 1:1 1:3 2:1 2:3 \n11 12 21 22 31 32 \n0-1 3-1 6-1 \ncount=48\ntotal=112\nneighbours=8\n.....\n.....\n.###.\n.....\n.....\n--\n.....\n..#..\n..#..\n..#..\n.....\n' >$OUT/aether_loop_nested_continue_expected.out
if ! cmp -s $OUT/aether_loop_nested_continue_expected.out $OUT/aether_loop_nested_continue_pass.out; then
    echo "unexpected nested-continue loop output" >&2
    cat $OUT/aether_loop_nested_continue_pass.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$LOOP_STEP_ZERO_FAIL_FIXTURE" >$OUT/aether_loop_step_zero_fail.out 2>&1; then
    echo "expected step-zero failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "loop step must not be zero" $OUT/aether_loop_step_zero_fail.out; then
    echo "missing step-zero diagnostic" >&2
    cat $OUT/aether_loop_step_zero_fail.out >&2
    exit 1
fi

# `and` / `or` / `not` are the word spellings of `&&` / `||` / `!`.
"$AETHER_BIN" --no-cache "$WORD_OPERATORS_PASS_FIXTURE" >$OUT/aether_word_operators_pass.out
printf 'false true true false true\nin range\nfive\n' >$OUT/aether_word_operators_expected.out
if ! cmp -s $OUT/aether_word_operators_expected.out $OUT/aether_word_operators_pass.out; then
    echo "unexpected word-operator output" >&2
    cat $OUT/aether_word_operators_pass.out >&2
    exit 1
fi

# `==` / `!=` on arrays is structural (pscal-core vm.c pscalArraysDeepEqual);
# it used to be the uncoded runtime error "Operands not comparable".
"$AETHER_BIN" --no-cache "$ARRAY_EQUALITY_PASS_FIXTURE" >$OUT/aether_array_equality_pass.out
if ! printf 'true false false true true true true false\n' | cmp -s - $OUT/aether_array_equality_pass.out; then
    echo "unexpected array equality output" >&2
    cat $OUT/aether_array_equality_pass.out >&2
    exit 1
fi

# The shared lexer's foreign keywords and type-name words are ordinary Aether
# identifiers (fields, functions, locals); the foreign *statement* keywords are
# still rejected, by text, with a hint naming the Aether form.
"$AETHER_BIN" --no-cache "$IDENTIFIER_FOREIGN_KEYWORDS_PASS_FIXTURE" >$OUT/aether_identifier_foreign_keywords_pass.out
if ! printf 'wt3truec ab 6 15 zm\n' | cmp -s - $OUT/aether_identifier_foreign_keywords_pass.out; then
    echo "unexpected output for foreign keywords used as identifiers" >&2
    cat $OUT/aether_identifier_foreign_keywords_pass.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$FOREIGN_KEYWORD_RETURN_FAIL_FIXTURE" >$OUT/aether_foreign_keyword_return_fail.out 2>&1; then
    echo "expected 'return' failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "'return' is not Aether syntax" $OUT/aether_foreign_keyword_return_fail.out || \
   ! grep -q "Aether returns with \`ret\`" $OUT/aether_foreign_keyword_return_fail.out; then
    echo "missing 'return' diagnostic or hint" >&2
    cat $OUT/aether_foreign_keyword_return_fail.out >&2
    exit 1
fi
if "$AETHER_BIN" --no-cache "$FOREIGN_KEYWORD_MATCH_FAIL_FIXTURE" >$OUT/aether_foreign_keyword_match_fail.out 2>&1; then
    echo "expected 'match' failure but program succeeded" >&2
    exit 1
fi
if ! grep -q "'match' is not Aether syntax" $OUT/aether_foreign_keyword_match_fail.out; then
    echo "missing 'match' diagnostic" >&2
    cat $OUT/aether_foreign_keyword_match_fail.out >&2
    exit 1
fi

# Dotted TOON paths walk nested objects in toon_key / toon_has_key / toon_get_*;
# a missing segment degrades; array indexes are not path segments.
"$AETHER_BIN" --no-cache "$TOON_DOTTED_PATH_PASS_FIXTURE" >$OUT/aether_toon_dotted_path_pass.out
printf 'alpha 8080 MISSING []\ntrue false false\nalpha 2 -1\n' >$OUT/aether_toon_dotted_path_expected.out
if ! cmp -s $OUT/aether_toon_dotted_path_expected.out $OUT/aether_toon_dotted_path_pass.out; then
    echo "unexpected dotted TOON path output" >&2
    cat $OUT/aether_toon_dotted_path_pass.out >&2
    exit 1
fi

# Regression: a top-level `let` initializes where it stands. The parser used to
# hoist every top-level `let` into the declaration section, so all of their
# initializers ran before the first statement and read globals as they stood
# before any assignment above them.
"$AETHER_BIN" --no-cache "$GLOBAL_LET_SOURCE_ORDER_PASS_FIXTURE" >$OUT/aether_global_let_source_order_pass.out
printf '5\n7\n6\n' >$OUT/aether_global_let_source_order_expected.out
if ! cmp -s $OUT/aether_global_let_source_order_expected.out $OUT/aether_global_let_source_order_pass.out; then
    echo "unexpected global-let source-order output" >&2
    cat $OUT/aether_global_let_source_order_pass.out >&2
    exit 1
fi

# A missing operand or index is SYN-001, not a NULL AST child. Each of these
# used to compile and run with exit 0: `if x == {` ran neither branch,
# `ret x + ;` returned nil from -> Int, `println(x + )` printed a blank line,
# and `xs[]` read whatever value was evaluated before it. Nothing may run.
# expect_syn001 FILE TEXT: the compile fails, prints nothing on stdout, and
# reports a coded SYN-001 containing TEXT.
expect_syn001() {
    local src="$1" text="$2" name
    name="$(basename "$src" .aether)"
    if "$AETHER_BIN" --no-cache "$src" >$OUT/$name.stdout 2>$OUT/$name.stderr; then
        echo "expected SYN-001 failure for $name but it ran" >&2
        cat $OUT/$name.stdout >&2
        exit 1
    fi
    if [ -s $OUT/$name.stdout ] || ! grep -q '\[SYN-001\]' $OUT/$name.stderr || \
       ! grep -qF "$text" $OUT/$name.stderr; then
        echo "missing SYN-001 '$text' for $name (or it printed output)" >&2
        cat $OUT/$name.stdout $OUT/$name.stderr >&2
        exit 1
    fi
}
expect_syn001 "$ARRAY_EMPTY_INDEX_FAIL_FIXTURE" 'empty index `[]`'
printf 'fn main() -> Void {\n    let xs: Int[] = [1, 2, 3];\n    xs[] = 4;\n    fx { println(xs[0]); }\n    ret;\n}\n' >$OUT/aether_empty_index_lvalue.aether
expect_syn001 $OUT/aether_empty_index_lvalue.aether 'empty index `[]`'
if ! grep -qF 'to append, write `xs = xs + [v];`' $OUT/aether_empty_index_lvalue.stderr; then
    echo "missing append hint for xs[] = v" >&2
    cat $OUT/aether_empty_index_lvalue.stderr >&2
    exit 1
fi
printf 'fn main() -> Void {\n    let g: Int[][] = [[1, 2], [3, 4]];\n    let i: Int = 0;\n    let a: Int = g[i][];\n    fx { println(a); }\n    ret;\n}\n' >$OUT/aether_empty_index_2d.aether
expect_syn001 $OUT/aether_empty_index_2d.aether 'empty index `[]`'
expect_syn001 "$DANGLING_OPERAND_FAIL_FIXTURE" "expected an expression after '==', found '{'"
printf 'fn f(x: Int) -> Int {\n    ret x + ;\n}\nfn main() -> Void {\n    fx { println(f(2)); }\n    ret;\n}\n' >$OUT/aether_dangling_ret.aether
expect_syn001 $OUT/aether_dangling_ret.aether "expected an expression after '+', found ';'"
printf 'fn main() -> Void {\n    let x: Int = 1;\n    fx { println(x + ); }\n    ret;\n}\n' >$OUT/aether_dangling_println.aether
expect_syn001 $OUT/aether_dangling_println.aether "expected an expression after '+', found ')'"
printf 'fn add(a: Int, b: Int) -> Int { ret a + b; }\nfn main() -> Void {\n    let x: Int = 1;\n    let y: Int = add(x * , 2);\n    fx { println(y); }\n    ret;\n}\n' >$OUT/aether_dangling_arg.aether
expect_syn001 $OUT/aether_dangling_arg.aether "expected an expression after '*', found ','"
# A bad parameter list is one diagnostic: no false "explicit return type" after it.
expect_syn001 "$PARAM_LIST_SINGLE_ERROR_FAIL_FIXTURE" "expected ')' to close parameter list"
if [ "$(grep -c '\[[A-Z][A-Z]*-[0-9][0-9]*\]' $OUT/param_list_single_error_fail.stderr)" != 1 ]; then
    echo "expected exactly one diagnostic for a bad parameter list" >&2
    cat $OUT/param_list_single_error_fail.stderr >&2
    exit 1
fi

# `exit(n)` ends the program with status n (it aliases halt); it used to be
# pscal's Exit(value), which returned n from the enclosing function and let the
# program carry on with status 0. An entry `fn main() -> Int` sets the status
# from its return value. A user's own `fn exit` shadows the alias.
# expect_status FILE RC STDOUT: the program exits RC and prints exactly STDOUT.
expect_status() {
    local src="$1" want_rc="$2" want_out="$3" name rc
    name="$(basename "$src" .aether)"
    rc=0
    "$AETHER_BIN" --no-cache "$src" >$OUT/$name.out 2>$OUT/$name.err || rc=$?
    printf "$want_out" >$OUT/$name.expected
    if [ "$rc" != "$want_rc" ] || ! cmp -s $OUT/$name.expected $OUT/$name.out; then
        echo "$name: expected exit $want_rc and the recorded output, got exit $rc" >&2
        cat $OUT/$name.out $OUT/$name.err >&2
        exit 1
    fi
}
expect_status "$EXIT_IN_HELPER_STATUS_PASS_FIXTURE" 1 'bad\n'
expect_status "$MAIN_RETURNS_INT_STATUS_PASS_FIXTURE" 2 'exiting with 2\n'
expect_status "$USER_FN_NAMED_EXIT_PASS_FIXTURE" 0 '40\nstill running\n'
expect_status "$EXIT_NO_ARG_PASS_FIXTURE" 0 'stopping\n'

# The bytecode cache round trip: the second run must load the chunk the first
# run cached and print the same. The fixture's comment lists what used to
# break it (an unreadable cache file, a crash, a phantom array element).
CACHE_HOME="$(mktemp -d)"
HOME="$CACHE_HOME" "$AETHER_BIN" --verbose "$CACHE_ROUNDTRIP_PASS_FIXTURE" >$OUT/aether_cache_roundtrip_1.out 2>$OUT/aether_cache_roundtrip_1.err
HOME="$CACHE_HOME" "$AETHER_BIN" --verbose "$CACHE_ROUNDTRIP_PASS_FIXTURE" >$OUT/aether_cache_roundtrip_2.out 2>$OUT/aether_cache_roundtrip_2.err || true
rm -rf "$CACHE_HOME"
printf 'qty=8 evens=4 empty=0 grid=5\n' >$OUT/aether_cache_roundtrip_expected.out
if ! cmp -s $OUT/aether_cache_roundtrip_expected.out $OUT/aether_cache_roundtrip_1.out; then
    echo "unexpected cache round-trip output (compiled run)" >&2
    cat $OUT/aether_cache_roundtrip_1.out $OUT/aether_cache_roundtrip_1.err >&2
    exit 1
fi
if ! grep -q '^Loaded cached bytecode' $OUT/aether_cache_roundtrip_2.err; then
    echo "second run did not load the cached bytecode" >&2
    cat $OUT/aether_cache_roundtrip_2.err >&2
    exit 1
fi
if ! cmp -s $OUT/aether_cache_roundtrip_expected.out $OUT/aether_cache_roundtrip_2.out; then
    echo "unexpected cache round-trip output (cached run)" >&2
    cat $OUT/aether_cache_roundtrip_2.out $OUT/aether_cache_roundtrip_2.err >&2
    exit 1
fi

# aether --bundle writes the program as one executable: this binary with the
# program's bytecode after it. The copy runs from another directory with no
# source, gives every word to args() (options too), keeps an Int parameter an
# Int when the argument is a division (digitSum(n / 10), as a compiled run
# does), lays out a type with a method as a compiled run does (its vtable slot
# comes from the method's PROC entry), and exits with the program's status.
BUNDLE_DIR="$(mktemp -d)"
mkdir -p "$BUNDLE_DIR/src" "$BUNDLE_DIR/elsewhere"
cat > "$BUNDLE_DIR/src/bundled.aether" <<'AE'
type Counter {
    count: Int;
    label: Text;
    fn bump(by: Int) -> Void { self.count = self.count + by; ret; }
}

fn digitSum(n: Int) -> Int {
    if n < 10 {
        ret n;
    }
    ret (n % 10) + digitSum(n / 10);
}

fn main() -> Void {
    let a: Text[];
    fx {
        a = args();
        println("params ", length(a));
        loop s in a {
            println("[", s, "]");
        }
        println(digitSum(12345));
    }
    let c: Counter = new Counter {};
    c.bump(7);
    fx { println("count ", c.count); }
    ret;
}
AE
if ! (cd "$BUNDLE_DIR/src" && "$AETHER_BIN" --bundle bundled.aether -o "$BUNDLE_DIR/bundled") >$OUT/aether_bundle_write.err 2>&1; then
    echo "aether --bundle failed" >&2
    cat $OUT/aether_bundle_write.err >&2
    rm -rf "$BUNDLE_DIR"
    exit 1
fi
mv "$BUNDLE_DIR/bundled" "$BUNDLE_DIR/elsewhere/copy"
rm -rf "$BUNDLE_DIR/src"
(cd "$BUNDLE_DIR/elsewhere" && ./copy -v "two words") >$OUT/aether_bundle.out 2>&1 || true
rm -rf "$BUNDLE_DIR"
printf 'params 2\n[-v]\n[two words]\n15\ncount 7\n' >$OUT/aether_bundle_expected.out
if ! cmp -s $OUT/aether_bundle_expected.out $OUT/aether_bundle.out; then
    echo "unexpected output from a bundled program" >&2
    cat $OUT/aether_bundle.out >&2
    exit 1
fi

# A run-time error from a bundle starts "file:line:" as one from source does,
# with the source's file name (the bundle keeps the name, not the directories).
BUNDLE_DIR="$(mktemp -d)"
if ! "$AETHER_BIN" --bundle "$CONTRACT_FAIL_PRE_FIXTURE" -o "$BUNDLE_DIR/pre" >$OUT/aether_bundle_pre_write.err 2>&1; then
    echo "aether --bundle of the contract fixture failed" >&2
    cat $OUT/aether_bundle_pre_write.err >&2
    rm -rf "$BUNDLE_DIR"
    exit 1
fi
(cd "$BUNDLE_DIR" && ./pre) >/dev/null 2>$OUT/aether_bundle_pre.err || true
rm -rf "$BUNDLE_DIR"
if ! grep -q "^$(basename "$CONTRACT_FAIL_PRE_FIXTURE"):[0-9]*: \[CON-001\] Aether @pre failed in inc: " $OUT/aether_bundle_pre.err; then
    echo "a bundled program's run-time error has no file:line: prefix" >&2
    cat $OUT/aether_bundle_pre.err >&2
    exit 1
fi

# Bundled fixtures that once differed from a run from source: a list holding a
# character of a Text (a list of Texts only by a type node the bytecode left
# out), a type with methods declared inside a function (a method loaded before
# the function it is declared in), and a stop inside an imported file (named
# the main file). Each runs from a directory without its sources.
FX_DIR="$SCRIPT_DIR/fx"
for fx in lower/text_list_one_character_pass basic/nested_type_beside_methods_pass; do
    BUNDLE_DIR="$(mktemp -d)"
    if ! "$AETHER_BIN" --bundle "$FX_DIR/$fx.aether" -o "$BUNDLE_DIR/b" >$OUT/aether_bundle_fx.err 2>&1 ||
       ! (cd "$BUNDLE_DIR" && ./b) >$OUT/aether_bundle_fx.out 2>&1 ||
       ! cmp -s "$FX_DIR/$fx.out" $OUT/aether_bundle_fx.out; then
        echo "bundled $fx differs from its expected output" >&2
        cat $OUT/aether_bundle_fx.err $OUT/aether_bundle_fx.out >&2
        rm -rf "$BUNDLE_DIR"
        exit 1
    fi
    rm -rf "$BUNDLE_DIR"
done
BUNDLE_DIR="$(mktemp -d)"
mkdir -p "$BUNDLE_DIR/src"
cp "$FX_DIR/imports/module_stop_names_its_file_fail.aether" "$BUNDLE_DIR/src/"
while read -r fx_src fx_dst; do
    cp "$FX_DIR/imports/$fx_src" "$BUNDLE_DIR/src/$fx_dst"
done < "$FX_DIR/imports/module_stop_names_its_file_fail.files"
(cd "$BUNDLE_DIR/src" && "$AETHER_BIN" --bundle module_stop_names_its_file_fail.aether -o "$BUNDLE_DIR/b") >$OUT/aether_bundle_fx.err 2>&1
rm -rf "$BUNDLE_DIR/src"
(cd "$BUNDLE_DIR" && ./b) >/dev/null 2>$OUT/aether_bundle_fx.err || true
rm -rf "$BUNDLE_DIR"
if ! grep -q "^stops_inside.aether:8: \[ARR-003\]" $OUT/aether_bundle_fx.err; then
    echo "a stop inside an imported file of a bundle does not name that file" >&2
    cat $OUT/aether_bundle_fx.err >&2
    exit 1
fi

# Data-driven fixtures (tests/fx/, tools/run_fixtures.py): run here as well so
# a caller that execs this script by path (the umbrella's
# Tests/run_aether_tests.sh) covers them too. The runner keeps going and lists
# every failing fixture. AETHER_RUN_SH_FIXTURES=0 skips it (CTest runs the same
# fixtures as aether_fixtures_*).
if [ "${AETHER_RUN_SH_FIXTURES:-1}" != "0" ]; then
    if command -v python3 >/dev/null 2>&1; then
        python3 "$SCRIPT_DIR/../tools/run_fixtures.py" --aether "$AETHER_BIN"
    else
        echo "[skip] tests/fx fixtures (no python3)"
    fi
fi

echo "aether smoke tests passed"
