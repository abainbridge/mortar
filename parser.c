// Own header
#include "parser.h"

// This project's headers
#include "common.h"
#include "stack_frame.h"
#include "tokenizer.h"
#include "types.h"

// Standard headers
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static ast_node_t *parse_statement(void);
static ast_node_t *parse_expression(void);
static ast_node_t *parse_block(void);
static void free_ast(ast_node_t *);


// ### Error handling ###
//
// When the parser encounters an error it:
// * Stops parsing.
// * Reports the error to the user.
// * Leaves the AST in a consistent state - all AstNodes will be valid, but some
//   will probably have null pointers because of the incomplete parsing.
// * Frees any AstNodes it was in the middle of creating and hadn't been added to
//   the AST.
//
// Doing this requires the call stack of parser to unwind, with each function
// propagating the error state to its caller.
//
// The tokenizer reports errors too. So there's a lot of error checking to do.
//
// The rules for writing a parser function are:
// 1. Every time you call another parse function or get next token, check for error.
// 2. On error free everything you allocated and return null.
// 3. Each parser function consumes all its tokens. ie current_token is left
//    holding the token the next parser function will consume.


// ***************************************************************************
// Helper functions
// ***************************************************************************

static void *report_error(char const *msg, Token const *bad_token) {
    // Slight hack to improve error messages in the case of getting EOF.
    if (bad_token->tok_type == TOKEN_EOF) {
        msg = "Unexpected End of File after. ";
        bad_token = &prev_token;
    }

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

static ast_node_t *create_ast_node(ast_node_type_t type, Token const *token) {
    ast_node_t *node = calloc(1, sizeof(ast_node_t));
    node->node_type = type;
    node->token = *token;
    return node;
}

// The body of if, while, etc can be a statement or a block. We represent both
// with a darray of ast_node_t for convenience. This function handles that.
static ast_node_t *parse_statement_or_block(void) {
    ast_node_t *node; // VS 2013 insists I put this here.

    if (current_token.tok_type == TOKEN_LBRACE)
        return parse_block();

    node = create_ast_node(NODE_BLOCK, &current_token);
    ast_darray_append(&node->block.statements, parse_statement());
    return node;
}


// ***************************************************************************
// Parser functions that correspond to a grammar rule and AstNodeType
// ***************************************************************************

static ast_node_t *parse_func_call(ast_node_t *callee) {
    ast_node_t *rv = NULL;

    if (callee->node_type != NODE_IDENTIFIER && callee->node_type != NODE_MEMBER_EXPR)
        ABORT("Bad callee type");

    rv = create_ast_node(NODE_FUNCTION_CALL, &current_token);
    rv->func_call.callee = callee;

    while (current_token.tok_type != TOKEN_RPAREN) {
        ast_node_t *expr = parse_expression();
        if (!expr) goto error;
        ast_darray_append(&rv->func_call.parameters, expr);

        if (current_token.tok_type == TOKEN_COMMA) {
            if (!tokenizer_next_token()) goto error;
        }
    }

    return rv;

error:
    free_ast(rv);
    return NULL;
}

static ast_node_t *parse_primary(void) {
    ast_node_t *rv = NULL;

    if (current_token.tok_type == TOKEN_LPAREN) {
        if (!tokenizer_next_token()) goto error;
        rv = parse_expression();
        if (!rv) goto error;
        if (current_token.tok_type != TOKEN_RPAREN) {
            report_error("Expected ). Got ", &current_token);
            goto error;
        }
        if (!tokenizer_next_token()) goto error;
    }
    else if (current_token.tok_type == TOKEN_IDENTIFIER) {
        rv = create_ast_node(NODE_IDENTIFIER, &current_token);
        if (!tokenizer_next_token()) goto error;
    }
    else if (current_token.tok_type == TOKEN_NUMBER) {
        rv = create_ast_node(NODE_NUMBER, &current_token);
        if (!strview_to_int(&current_token.text, &rv->number.int_value)) {
            report_error("Expected number. Got ", &current_token);
            goto error;
        }
        if (!tokenizer_next_token()) goto error;
    }
    else if (current_token.tok_type == TOKEN_STRING) {
        rv = create_ast_node(NODE_STRING_LITERAL, &current_token);
        if (!tokenizer_next_token()) goto error;
    }
    else {
        return report_error("Expected identifier or literal. Got ", &current_token);
    }

    return rv;

error:
    free_ast(rv);
    return NULL;
}

static ast_node_t *parse_postfix(void) {
    ast_node_t *expr = parse_primary();
    ast_node_t *tmp = NULL;

    while (1) {
        if (current_token.tok_type == TOKEN_LBRACKET) {
            // Array subscript
            if (!tokenizer_next_token()) goto error;
            tmp = create_ast_node(NODE_ARRAY_SUBSCRIPT, &current_token);
            tmp->array_subscript.target = expr;
            tmp->array_subscript.index_expr = parse_expression();
            if (current_token.tok_type != TOKEN_RBRACKET) goto error;
        }
        else if (current_token.tok_type == TOKEN_LPAREN) {
            // Function call
            if (expr->node_type != NODE_IDENTIFIER && expr->node_type != NODE_MEMBER_EXPR) {
                report_error("Expected function name before (. Got ", &expr->token);
                goto error;
            }
            if (!tokenizer_next_token()) goto error;
            tmp = parse_func_call(expr);
        }
        else if (current_token.tok_type == TOKEN_DOT) {
            // Struct member
            if (!tokenizer_next_token()) goto error;
            if (current_token.tok_type != TOKEN_IDENTIFIER) {
                report_error("Expected identifier after '.'. Got ", &current_token);
                goto error;
            }
            tmp = create_ast_node(NODE_MEMBER_EXPR, &current_token);
            tmp->member_expr.target = expr;
        }
        else {
            break;
        }

        if (!tokenizer_next_token()) goto error;
        expr = tmp;
        tmp = NULL;
    }

    return expr;

error:
    free_ast(expr);
    free_ast(tmp);
    return NULL;
}

static ast_node_t *parse_unary_expression(void) {
    ast_node_t *rv = NULL;

    if (current_token.tok_type == TOKEN_EXCLAMATION || current_token.tok_type == TOKEN_MINUS) {
        rv = create_ast_node(NODE_UNARY_OP, &current_token);
        if (!tokenizer_next_token()) goto error;
        rv->unary_op.operand = parse_postfix();
        return rv;
    }

    return parse_postfix();

error:
    free_ast(rv);
    return NULL;
}

static ast_node_t *parse_add_expression(void) {
    ast_node_t *right = NULL;
    ast_node_t *left = parse_unary_expression();
    ast_node_t *equals = NULL;
    if (!left) goto error;

    if (current_token.tok_type == TOKEN_PLUS || current_token.tok_type == TOKEN_MINUS) {
        equals = create_ast_node(NODE_BINARY_OP, &current_token);
        equals->binary_op.left = left;

        if (!tokenizer_next_token()) goto error;
        right = parse_add_expression();
        if (!right) goto error;

        equals->binary_op.right = right;
        return equals;
    }

    return left;

error:
    free_ast(left);
    free_ast(right);
    if (equals) {
        equals->binary_op.left = equals->binary_op.right = NULL;
        free_ast(equals);
    }
    return NULL;
}

static ast_node_t *parse_compare_expression(void) {
    ast_node_t *right = NULL;
    ast_node_t *left = parse_add_expression();
    if (!left) goto error;

    if (current_token.tok_type == TOKEN_COMPARISON) {
        ast_node_t *comparsion; // VS2013 insists I have to put this up here.

        comparsion = create_ast_node(NODE_COMPARE, &current_token);
        comparsion->compare_op.left = left;

        if (!tokenizer_next_token()) goto error;
        right = parse_compare_expression();
        if (!right) goto error;

        comparsion->compare_op.right = right;
        return comparsion;
    }

    return left;

error:
    free_ast(left);
    free_ast(right);
    return NULL;
}

static ast_node_t *parse_assignment(ast_node_t *left) {
    ast_node_t *right = NULL;
    if (left->node_type == NODE_IDENTIFIER) {
        if (!sframe_get_variable(&left->token.text)) {
            report_error("Unknown identifier ", &left->token);
            goto error;
        }
    }
    else if (left->node_type == NODE_ARRAY_SUBSCRIPT) {
        if (!sframe_get_variable(&left->array_subscript.target->token.text)) {
            report_error("Unknown array ", &left->token);
            goto error;
        }
    }
    else
        return report_error("LHS of assignment must be a variable or array subscript.", &left->token);

    ASSERT(current_token.tok_type == TOKEN_ASSIGN);
    Token assign_token = current_token;

    ast_node_t *assignment = NULL;
    if (!tokenizer_next_token()) goto error;

    right = parse_expression();
    if (!right) goto error;

    if (current_token.tok_type != TOKEN_SEMICOLON) {
        report_error("Expected semicolon. Got ", &current_token);
        goto error;
    }
    if (!tokenizer_next_token()) goto error;

    assignment = create_ast_node(NODE_ASSIGNMENT, &assign_token);
    assignment->assignment.left = left;
    assignment->assignment.right = right;
    return assignment;

error:
    free_ast(left);
    free_ast(right);
    return NULL;
}

static ast_node_t *parse_expression(void) {
    return parse_compare_expression();
}

static ast_node_t *parse_variable_declaration(type_info_t const *obj_type) {
    ast_node_t *node = NULL;

    // Get type modifiers, eg array brackets
    type_info_t declaration_type = *obj_type;
    if (!tokenizer_next_token()) return NULL;
    if (current_token.tok_type == TOKEN_LBRACKET) {
        if (!tokenizer_next_token()) return NULL;
        if (current_token.tok_type != TOKEN_RBRACKET) {
            return report_error("Expected ]. Got ", &current_token);
        }

        if (!tokenizer_next_token()) return NULL;
        declaration_type = types_array_of(obj_type);
    }

    if (current_token.tok_type != TOKEN_IDENTIFIER)
        return report_error("Expected variable name. Got ", &current_token);

    if (sframe_get_variable(&current_token.text))
        return report_error("Duplicate declaration of variable ", &current_token);

    node = create_ast_node(NODE_VARIABLE_DECLARATION, &current_token);
    node->var_decl.type_info = declaration_type;

    // Store the variable and type
    sframe_add_variable(&node->token.text, &node->var_decl.type_info);

    if (!tokenizer_next_token())
        goto error;

    if (current_token.tok_type == TOKEN_ASSIGN) {
        ast_node_t *left = create_ast_node(NODE_IDENTIFIER, &prev_token);
        node->var_decl.assignment = parse_assignment(left);
    }
    else {
        if (current_token.tok_type != TOKEN_SEMICOLON) {
            report_error("Expected semicolon after variable declaration. Got ", &current_token);
            goto error;
        }

        if (!tokenizer_next_token())
            goto error;
    }

    return node;

error:
    free_ast(node);
    return NULL;
}

static ast_node_t *parse_while_statement(void) {
    ASSERT(current_token.tok_type == TOKEN_WHILE);

    ast_node_t *node = create_ast_node(NODE_WHILE, &current_token);
    if (!tokenizer_next_token()) goto error;

    if (current_token.tok_type != TOKEN_LPAREN) {
        report_error("Expected ( Got ", &current_token);
        goto error;
    }
    if (!tokenizer_next_token()) goto error;

    node->while_loop.condition_expr = parse_expression();
    if (!node->while_loop.condition_expr) goto error;

    if (current_token.tok_type != TOKEN_RPAREN) {
        report_error("Expected ) Got ", &current_token);
        goto error;
    }

    if (!tokenizer_next_token()) goto error;
    node->while_loop.block = parse_statement_or_block();
    if (!node->while_loop.block) goto error;

    return node;

error:
    free_ast(node);
    return NULL;
}

static bool expression_is_lvalue(ast_node_t *expr) {
    if (expr->node_type == NODE_IDENTIFIER || expr->node_type == NODE_ARRAY_SUBSCRIPT)
        return true;
    return false;
}

static ast_node_t *parse_statement(void) {
    if (current_token.tok_type == TOKEN_LBRACE)
        return parse_block();

    if (current_token.tok_type == TOKEN_WHILE)
        return parse_while_statement();

    if (current_token.tok_type == TOKEN_SEMICOLON) {
        if (!tokenizer_next_token()) goto error;
        return create_ast_node(NODE_EMPTY, &current_token);
    }

    if (current_token.tok_type == TOKEN_IDENTIFIER) {
        type_info_t *this_type = types_get_obj_type(&current_token.text);
        if (this_type) {
            return parse_variable_declaration(this_type);
        }
    }

    ast_node_t *expr = parse_expression();
    if (!expr) return NULL;
    if (expression_is_lvalue(expr) && current_token.tok_type == TOKEN_ASSIGN)
        return parse_assignment(expr);

    if (current_token.tok_type == TOKEN_SEMICOLON) {
        if (!tokenizer_next_token()) goto error;
        return expr;
    }

    report_error("Expected ; after expression. Got ", &current_token);

error:
    free_ast(expr);
    return NULL;
}

static ast_node_t *parse_block(void) {
    ast_node_t *block = NULL;

    if (current_token.tok_type != TOKEN_LBRACE)
        return report_error("Expected { Got ", &current_token);

    if (!tokenizer_next_token()) return NULL;

    block = create_ast_node(NODE_BLOCK, &current_token);
    while (current_token.tok_type != TOKEN_RBRACE) {
        ast_node_t *node = parse_statement();
        if (!node) goto error;

        ast_darray_append(&block->block.statements, node);
    }

    if (!tokenizer_next_token()) goto error;

    return block;

error:
    free_ast(block);
    return NULL;
}

static void free_ast(ast_node_t *node) {
    if (!node) return;

    switch (node->node_type) {
    case NODE_NUMBER:
    case NODE_IDENTIFIER:
    case NODE_STRING_LITERAL:
    case NODE_EMPTY:
        // No dynamic memory
        break;
    case NODE_ASSIGNMENT:
        free_ast(node->assignment.left);
        free_ast(node->assignment.right);
        break;
    case NODE_BINARY_OP:
        free_ast(node->binary_op.left);
        free_ast(node->binary_op.right);
        break;
    case NODE_COMPARE:
        free_ast(node->compare_op.left);
        free_ast(node->compare_op.right);
        break;
    case NODE_UNARY_OP:
        free_ast(node->unary_op.operand);
        break;
    case NODE_BLOCK: {
            for (unsigned i = 0; i < node->block.statements.num_items; i++)
                free_ast(node->block.statements.data[i]);
            ast_darray_free(&node->block.statements);
            break;
        }
    case NODE_FUNCTION_CALL:
        free_ast(node->func_call.callee);
        for (unsigned i = 0; i < node->func_call.parameters.num_items; i++)
            free_ast(node->func_call.parameters.data[i]);
        ast_darray_free(&node->func_call.parameters);
        break;
    case NODE_VARIABLE_DECLARATION:
        free_ast(node->var_decl.assignment);
        break;
    case NODE_WHILE:
        free_ast(node->while_loop.block);
        free_ast(node->while_loop.condition_expr);
        break;
    case NODE_ARRAY_SUBSCRIPT:
        free_ast(node->array_subscript.index_expr);
        free_ast(node->array_subscript.target);
        break;
    case NODE_MEMBER_EXPR:
        free_ast(node->member_expr.target);
        break;
    default:
        printf("Don't know how to free node type %d\n", node->node_type);
        ASSERT(0);
    }

    free(node);
}


// ***************************************************************************
// Public functions
// ***************************************************************************

ast_node_t *parser_parse(char const *source_code) {
    sframe_init();
    types_init();
    tokenizer_init(source_code);
    return parse_block();
}

void parser_free(ast_node_t *node) {
    types_free();
    free_ast(node);
}

static void print_ast_indent(int indent_level) {
    for (int i = 0; i < indent_level; i++) {
        printf("  ");
    }
}

void parser_print_ast_node(ast_node_t *node, int indent_level) {
    if (!node) {
        return;
    }

    print_ast_indent(indent_level);
    switch (node->node_type) {
    case NODE_NUMBER:
        printf("NUMBER: %d\n", node->number.int_value);
        break;
    case NODE_IDENTIFIER:
        printf("IDENTIFIER: %.*s\n", (int)node->token.text.len, node->token.text.data);
        break;
    case NODE_ASSIGNMENT:
        printf("ASSIGNMENT:\n");
        print_ast_indent(indent_level + 1);
        printf("LHS:\n");
        parser_print_ast_node(node->assignment.left, indent_level + 2);
        print_ast_indent(indent_level + 1);
        printf("RHS:\n");
        parser_print_ast_node(node->assignment.right, indent_level + 2);
        break;
    case NODE_BINARY_OP:
        printf("BINARY_OP: ");
        switch (node->token.tok_type) {
        case TOKEN_PLUS: printf("+\n"); break;
        case TOKEN_MINUS: printf("-\n"); break;
        case TOKEN_MULTIPLY: printf("*\n"); break;
        case TOKEN_DIVIDE: printf("/\n"); break;
        default: printf("UNKNOWN_OP\n"); break;
        }
        print_ast_indent(indent_level + 1);
        printf("Left:\n");
        parser_print_ast_node(node->binary_op.left, indent_level + 2);
        print_ast_indent(indent_level + 1);
        printf("Right:\n");
        parser_print_ast_node(node->binary_op.right, indent_level + 2);
        break;
    case NODE_COMPARE:
        printf("COMPARE: " SV_FMT "\n", SV_ARG(node->token.text));
        print_ast_indent(indent_level + 1);
        printf("Left:\n");
        parser_print_ast_node(node->binary_op.left, indent_level + 2);
        print_ast_indent(indent_level + 1);
        printf("Right:\n");
        parser_print_ast_node(node->binary_op.right, indent_level + 2);
        break;
    case NODE_UNARY_OP:
        printf("UNARY_OP: %c\n", node->token.tok_type);
        parser_print_ast_node(node->unary_op.operand, indent_level + 2);
        break;
    case NODE_BLOCK: {
            printf("Block of %d statements\n", node->block.statements.num_items);
            for (unsigned i = 0; i < node->block.statements.num_items; i++) {
                parser_print_ast_node(node->block.statements.data[i], indent_level + 2);
            }
            break;
        }
    case NODE_STRING_LITERAL:
        printf("STRING: " SV_FMT "\n", SV_ARG(node->token.text));
        break;
    case NODE_FUNCTION_CALL:
        printf("FUNCTION_CALL:\n");
        print_ast_indent(indent_level + 1);
        printf("CALLEE:\n");
        parser_print_ast_node(node->func_call.callee, indent_level + 2);
        print_ast_indent(indent_level + 1);
        printf("PARAMETERS:\n");
        for (unsigned i = 0; i < node->func_call.parameters.num_items; i++)
            parser_print_ast_node(node->func_call.parameters.data[i], indent_level + 2);
        break;
    case NODE_VARIABLE_DECLARATION:
        if (node->var_decl.type_info.element_type) {
            printf("VARIABLE DECL: " SV_FMT ", array, item num_bytes=%u\n",
                SV_ARG(node->token.text),
                node->var_decl.type_info.element_type->num_bytes);
        }
        else {
            printf("VARIABLE DECL: " SV_FMT ", num_bytes=%u\n",
                SV_ARG(node->token.text),
                node->var_decl.type_info.num_bytes);
        }
        if (node->var_decl.assignment)
            parser_print_ast_node(node->var_decl.assignment, indent_level + 2);
        break;
    case NODE_WHILE:
        printf("WHILE LOOP:\n");
        parser_print_ast_node(node->while_loop.condition_expr, indent_level + 2);
        parser_print_ast_node(node->while_loop.block, indent_level + 2);
        break;
    case NODE_EMPTY:
        break;
    case NODE_ARRAY_SUBSCRIPT:
        printf("ARRAY SUBSCRIPT:\n");
        parser_print_ast_node(node->array_subscript.target, indent_level + 2);
        parser_print_ast_node(node->array_subscript.index_expr, indent_level + 2);
        break;
    case NODE_MEMBER_EXPR:
        printf("MEMBER EXPR:\n");
        parser_print_ast_node(node->member_expr.target, indent_level + 2);
        print_ast_indent(indent_level + 2);
        printf("TARGET: " SV_FMT "\n", SV_ARG(node->token.text));
        break;

    default:
        printf("Don't know how to print node type %d\n", node->node_type);
        ASSERT(0);
    }
}
