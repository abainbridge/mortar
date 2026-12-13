// Dynamic Array
//
// Automatically grow as more data is added by doubling when full.
//
// Initialize as all zeroes for an empty array, or with darray_init() for
// initial content.

#pragma once

#include <stdlib.h>


// This is the one built-in to the Mortar language. It is used called by the
// generated code.
typedef struct {
    void *data;         // The array. NULL if num_items is 0.
    unsigned num_items;
} darray_t;

void darray_append(darray_t *arr, void *item, unsigned item_num_bytes);
void darray_free(darray_t *arr);


// *************************
// ast_node_t typed wrappers
// *************************

typedef struct _ast_node_t ast_node_t;

// This one is used in the parser.
typedef struct {
    ast_node_t **data;
    unsigned num_items;
} ast_darray_t;


void ast_darray_append(ast_darray_t *arr, ast_node_t *element);
void ast_darray_free(ast_darray_t *arr);
