// Own header
#include "check_program.h"

#include "common.h"
#include "parser.h"
#include "stack_frame.h"

type_info_t const *check_types(ast_node_t *node) {
    type_info_t const *left_type, *right_type;

    switch (node->node_type) {
    case NODE_NUMBER:
        return &g_type_integer_literal;
    case NODE_IDENTIFIER:
        return sframe_get_variable(&node->token.text)->type_info;
    case NODE_STRING_LITERAL:
        return &g_string_literal_type;
    case NODE_ASSIGNMENT:
        left_type = check_types(node->assignment.left);
        right_type = check_types(node->assignment.right);
        if (!left_type || !right_type) return NULL;
        if (!types_are_compatible(left_type, right_type)) {
            printf("Assignment LHS and RHS types mismatch\n");
            return NULL;
        }
        return left_type;
    case NODE_BINARY_OP:
        left_type = check_types(node->binary_op.left);
        right_type = check_types(node->binary_op.right);
        if (!left_type || !right_type) return NULL;
        if (!types_are_compatible(left_type, right_type)) {
            printf("Binary op LHS and RHS types mismatch\n");
            return NULL;
        }
        return left_type;
    case NODE_COMPARE:
        left_type = check_types(node->compare_op.left);
        right_type = check_types(node->compare_op.right);
        if (!left_type || !right_type) return NULL;
        if (!types_are_compatible(left_type, right_type)) {
            printf("Compare LHS and RHS types mismatch\n");
            return NULL;
        }
        return left_type;
    case NODE_UNARY_OP:
        right_type = check_types(node->unary_op.operand);
        if (right_type->num_bytes > sizeof(u64) || right_type->element_type) {
            printf("Incompatible type for '" SV_FMT "' operator", SV_ARG(node->token.text));
            return NULL;
        }
        return right_type;
    case NODE_BLOCK: {
            for (unsigned i = 0; i < node->block.statements.num_items; i++) {
                if (!check_types(node->block.statements.data[i])) {
                    return NULL;
                }
            }
            return &g_type_void;
        }
    case NODE_FUNCTION_CALL:
        return &g_type_void;
//         free_ast(node->func_call.callee);
//         for (unsigned i = 0; i < node->func_call.parameters.num_items; i++)
//             free_ast(node->func_call.parameters.data[i]);
//         ast_darray_free(&node->func_call.parameters);
    case NODE_VARIABLE_DECLARATION:
        if (node->var_decl.assignment) {
            right_type = check_types(node->var_decl.assignment);
            if (!right_type) return NULL;
            if (!types_are_compatible(&node->var_decl.type_info, right_type)) {
                printf("Incompatible initialization type\n");
                return NULL;
            }
        }
        return &g_type_void;
    case NODE_WHILE:
    case NODE_EMPTY:
        return &g_type_void;
    case NODE_ARRAY_SUBSCRIPT:
        left_type = check_types(node->array_subscript.target);
        if (!left_type->element_type) {
            printf("Attempting to get array item of something that isn't an array\n");
            return NULL;
        }
        right_type = check_types(node->array_subscript.index_expr);
        if (right_type->element_type || right_type->num_bytes > sizeof(u64)) {
            printf("Non-integer array index\n");
            return NULL;
        }
        return left_type->element_type;
    case NODE_MEMBER_EXPR:
        return &g_type_void;
    default:
        printf("check_types unknown node type %d\n", node->node_type);
        ASSERT(0);
    }
}

