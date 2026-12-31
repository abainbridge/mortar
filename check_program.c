// Own header
#include "check_program.h"

#include "common.h"
#include "parser.h"
#include "stack_frame.h"

#include <stdarg.h>


type_info_t const *check_types(ast_node_t *node);


static void *report_error(char const *msg, ast_node_t const *bad_node, ...) {
    Token const *bad_token = &bad_node->token;

    va_list args;
    va_start(args, bad_node);
    vprintf(msg, args);
    va_end(args);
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

// end must actually point 1 after the last char of the fmt string.
static char const *get_next_fmt_specifier(char const *start, char const *end) {
    while (1) {
        char const *c = memchr(start, '%', end - start);
        if (!c) return NULL;
        c++;
        if (c >= end) return NULL;
        if (*c != '%') return c;
        c++;
    }
}

static type_info_t const *check_function(ast_node_t *node) {
    strview_t *func_name = &node->token.text;
    ast_node_t *callee = node->func_call.callee;
    type_info_t const *left_type;
    if (callee->node_type != NODE_IDENTIFIER) {
        ASSERT(callee->node_type == NODE_MEMBER_EXPR);
        left_type = check_types(callee->member_expr.target);
        if (!left_type) return NULL;
        string_set(&callee->member_expr.fullname, left_type->name->data, left_type->name->len);
        string_append_multiple(&callee->member_expr.fullname, ".", 1);
        string_append_multiple(&callee->member_expr.fullname, node->token.text.data, node->token.text.len);
        func_name = (strview_t *)&callee->member_expr.fullname;
    }

    type_info_func_t *tif = types_get_func_type(func_name);
    if (!tif) {
        if (callee->node_type == NODE_IDENTIFIER) {
            return report_error("Unknown function ", node);
        }
        else {
            return report_error("Unknown method of type " SV_FMT ", ", node,
                SV_ARG(*(left_type->name)));
        }
    }
    ast_darray_t *params = &node->func_call.parameters;
    if (tif->is_var_args) {
        if (params->num_items < 1)
            return report_error("Expected format string as first arg for call of ", node);
        if (params->data[0]->node_type != NODE_STRING_LITERAL)
            return report_error("Not a format string as first arg for call of ", node);
        char const *fmt_parse_point = params->data[0]->token.text.data;
        char const *end_of_fmt = fmt_parse_point + params->data[0]->token.text.len;
        for (unsigned i = 1; i < params->num_items; i++) {
            char const *fmt_specifier = get_next_fmt_specifier(fmt_parse_point, end_of_fmt);
            if (!fmt_specifier)
                return report_error("Too many args for format string. ", params->data[i]);
            type_info_t const *param_type_given = check_types(params->data[i]);
            switch (*fmt_specifier) {
            case 'c':
            case 'd':
                if (param_type_given->kind != TY_INT) {
                    return report_error("Wrong arg type. Expected integer, got "
                        SV_FMT ". ", params->data[i], SV_ARG(*param_type_given->name));
                }
                break;
            case 's':
                if (param_type_given->kind != TY_STRING) {
                    return report_error("Wrong arg type. Expected string, got "
                        SV_FMT ". ", params->data[i], SV_ARG(*param_type_given->name));
                }
                break;
            }
            fmt_parse_point = fmt_specifier + 1;
        }
    }
    else {
        if (params->num_items != tif->num_params) {
            return report_error("Expected %d args, found %d. ",
                node, tif->num_params, params->num_items);
        }
        for (unsigned i = 0; i < params->num_items; i++) {
            type_info_t const *param_type = check_types(params->data[i]);
            ASSERT(param_type);
            if (!types_are_compatible(param_type, tif->params[i])) {
                return report_error("Func call parameter type mismatch. ",
                    params->data[i]);
            }
        }
    }

    return tif->return_type;
}

type_info_t const *check_types(ast_node_t *node) {
    type_info_t const *left_type, *right_type;

    switch (node->node_type) {
    case NODE_NUMBER:
        return &g_type_integer_literal;
    case NODE_IDENTIFIER: {
        ast_node_t *var_decl_node = scope_block_find_var_decl(&node->token.text);
        if (!var_decl_node)
            return report_error("Unknown identifier ", node);
        return var_decl_node->var_decl.type_info;
    }
    case NODE_STRING_LITERAL:
        return &g_type_string_literal;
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
        if (right_type->num_bytes > sizeof(u64) || right_type->array_element_type)
            return report_error("Incompatible type for unary operator ", node);
        return right_type;
    case NODE_BLOCK: {
        if (!scope_block_add(node))
            return report_error("Too many nested scope blocks. ", node);
        for (unsigned i = 0; i < node->block.statements.num_items; i++) {
            if (!check_types(node->block.statements.data[i])) {
                return NULL;
            }
        }
        scope_block_remove();
        return &g_type_void;
    }
    case NODE_FUNCTION_CALL:
        return check_function(node);
    case NODE_VARIABLE_DECLARATION: {
        if (scope_block_find_var_decl(&node->token.text))
            return report_error("Duplicate declaration of variable ", node);
        ast_node_t *scope_node = g_scope_blocks[g_num_scope_blocks - 1];
        ast_darray_append(&scope_node->block.var_decls, node);
        if (node->var_decl.assignment) {
            right_type = check_types(node->var_decl.assignment);
            if (!right_type) return NULL;
            if (!types_are_compatible(node->var_decl.type_info, right_type))
                return report_error("Incompatible initialization type ", node);
        }
        return &g_type_void;
    }
    case NODE_WHILE:
        if (!check_types(node->while_loop.condition_expr)) return NULL;
        return check_types(node->while_loop.block);
    case NODE_EMPTY:
        return &g_type_void;
    case NODE_ARRAY_SUBSCRIPT:
        left_type = check_types(node->array_subscript.target);
        if (!left_type->array_element_type)
            return report_error("Attempting to get array item of something that isn't an array ", node);
        right_type = check_types(node->array_subscript.index_expr);
        if (right_type->array_element_type || right_type->num_bytes > sizeof(u64))
            return report_error("Non-integer array index ", node);
        return left_type->array_element_type;
    case NODE_MEMBER_EXPR:
        return &g_type_void;
    default:
        printf("check_types unknown node type %d\n", node->node_type);
        ASSERT(0);
    }
}

bool check_program(ast_node_t *ast) {
    g_num_scope_blocks = 0;
    return !!check_types(ast);
}
