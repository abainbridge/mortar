// Own header
#include "check_program.h"

#include "common.h"
#include "parser.h"
#include "stack_frame.h"


static void *report_error(char const *msg, ast_node_t const *bad_node) {
    Token const *bad_token = &bad_node->token;
    fwrite(msg, strlen(msg), 1, stdout);
    printf("'%.*s'. line=%d column=%d\n",
        (int)bad_token->text.len, bad_token->text.data,
        bad_token->line, bad_token->column);

    char const *start_of_line = bad_token->text.data - bad_token->column + 1;
    char const *end_of_line = strchr(bad_token->text.data, '\n');
    if (!end_of_line)
        puts(start_of_line);
    else
        fwrite(start_of_line, end_of_line - start_of_line + 1, 1, stdout);
    for (int i = 1; i < bad_token->column; i++)
        putchar(' ');
    puts("^");

    return NULL;
}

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
        if (!types_are_compatible(left_type, right_type))
            return report_error("Assignment LHS and RHS types mismatch ", node);
        return left_type;
    case NODE_BINARY_OP:
        left_type = check_types(node->binary_op.left);
        right_type = check_types(node->binary_op.right);
        if (!left_type || !right_type) return NULL;
        if (!types_are_compatible(left_type, right_type))
            return report_error("LHS and RHS types mismatch for operator ", node);
        return left_type;
    case NODE_COMPARE:
        left_type = check_types(node->compare_op.left);
        right_type = check_types(node->compare_op.right);
        if (!left_type || !right_type) return NULL;
        if (!types_are_compatible(left_type, right_type))
            return report_error("Compare LHS and RHS types mismatch ", node);
        return left_type;
    case NODE_UNARY_OP:
        right_type = check_types(node->unary_op.operand);
        if (right_type->num_bytes > sizeof(u64) || right_type->element_type)
            return report_error("Incompatible type for unary operator ", node);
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
        ASSERT(node->func_call.callee->node_type == NODE_IDENTIFIER); // Parser guarantees this
//         for (unsigned i = 0; i < node->func_call.parameters.num_items; i++)
//             free_ast(node->func_call.parameters.data[i]);
//         ast_darray_free(&node->func_call.parameters);
    case NODE_VARIABLE_DECLARATION:
        if (node->var_decl.assignment) {
            right_type = check_types(node->var_decl.assignment);
            if (!right_type) return NULL;
            if (!types_are_compatible(&node->var_decl.type_info, right_type))
                return report_error("Incompatible initialization type", node);
        }
        return &g_type_void;
    case NODE_WHILE:
    case NODE_EMPTY:
        return &g_type_void;
    case NODE_ARRAY_SUBSCRIPT:
        left_type = check_types(node->array_subscript.target);
        if (!left_type->element_type)
            return report_error("Attempting to get array item of something that isn't an array ", node);
        right_type = check_types(node->array_subscript.index_expr);
        if (right_type->element_type || right_type->num_bytes > sizeof(u64))
            return report_error("Non-integer array index ", node);
        return left_type->element_type;
    case NODE_MEMBER_EXPR:
        return &g_type_void;
    default:
        printf("check_types unknown node type %d\n", node->node_type);
        ASSERT(0);
    }
}

