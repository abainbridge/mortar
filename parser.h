// A Recursive Descent Parser. Produces an Abstract Syntax Tree from a stream
// of tokens.

#pragma once

// Headers from this project
#include "darray.h"
#include "tokenizer.h"
#include "types.h"

typedef enum {
    NODE_NUMBER = 0,
    NODE_IDENTIFIER,
    NODE_ASSIGNMENT = 2,
    NODE_BINARY_OP,
    NODE_COMPARE = 4,
    NODE_UNARY_OP,
    NODE_BLOCK = 6,
    NODE_STRING_LITERAL,
    NODE_FUNCTION_CALL = 8,
    NODE_VARIABLE_DECLARATION,
    NODE_WHILE = 10,
    NODE_EMPTY, // Used for empty body of a while statement etc.
    NODE_ARRAY_SUBSCRIPT = 12,
    NODE_MEMBER_EXPR
} ast_node_type_t;

typedef struct _ast_node_t ast_node_t;

// Define ast_darray_t and string_t
DARRAY_DEFINE(ast_darray, ast_node_t *)
DARRAY_DEFINE(string, char)

typedef struct _ast_node_t {
    ast_node_type_t node_type;

    union {
        struct {
            int int_value;
        } number;

        struct {
            struct _ast_node_t *left;
            struct _ast_node_t *right;
        } assignment;

        struct {
            struct _ast_node_t *left;
            struct _ast_node_t *right;
        } binary_op;

        struct {
            struct _ast_node_t *left;
            struct _ast_node_t *right;
        } compare_op;

        struct {
            struct _ast_node_t *operand;
        } unary_op;

        struct {
            ast_darray_t statements; // Array stores pointers to ast_node_ts
            ast_darray_t var_decls;
        } block;

        struct {
            struct _ast_node_t *callee; // Either an identifier or a member expression.
            ast_darray_t parameters; // Array stores pointers to ast_node_ts
        } func_call;

        struct {
            type_info_t const *type_info; // Owned by types module.
            struct _ast_node_t *assignment; // NULL if no assignment
        } var_decl;

        struct {
            struct _ast_node_t *condition_expr;
            struct _ast_node_t *block;
        } while_loop;

        struct {
            struct _ast_node_t *target; // Something that evaluates to an array.
            struct _ast_node_t *index_expr;
        } array_subscript;

        struct {
            struct _ast_node_t *target; // Object whose member we're referring to.
            // Method name is in token.
            string_t fullname; // ie "object.method". Is populated at semantic analysis time.
        } member_expr;
    };

    Token token; // The token most closely associated with this node.
} ast_node_t;


ast_node_t *parser_parse(char const *source_code);
void parser_free(ast_node_t *ast);
void parser_print_ast_node(ast_node_t *node, int indent_level);
